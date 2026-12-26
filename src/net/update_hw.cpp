// The slow part of updates on the board (net/update.h): downloading, writing
// the new version to the other half of the flash, and sending ours to another
// board. Runs in a task of its own, so the screen keeps working.
#ifdef ARDUINO
#include "update.h"
#include "wlan.h"
#include <Arduino.h>
#include <WiFi.h>
#include <atomic>
#include <errno.h>
#include <esp_crt_bundle.h>
#include <esp_http_client.h>
#include <esp_image_format.h>
#include <esp_ota_ops.h>
#include <lwip/sockets.h>
#include <esp_heap_caps.h>
#include <mbedtls/platform.h>
#include <mbedtls/sha256.h>
#include <string.h>

enum class Kind : uint8_t { Info, Url, Peer, Share };
struct Job { Kind kind; char url[160]; char version[12], code[5]; uint32_t size; uint8_t sha[32]; };
static Job  s_job;                         // written while no job runs
static char s_text[2048];
static std::atomic<UpdJob> s_state{UpdJob::None};
static std::atomic<bool>   s_stop{false};
static std::atomic<int>    s_percent{0}, s_http{0};

static constexpr int PORT = 4747, BLOCK = 4096;

// The board that wants it sends an Ask, the sharing one answers GOT_IT or
// REFUSED (wrong code: it hangs up). Then come an Offer and the file.
struct __attribute__((packed)) Ask { char magic[4]; char code[4]; };
struct __attribute__((packed)) Offer { char magic[4]; char version[12]; uint32_t size; uint8_t sha[32]; };
static constexpr char MAGIC[4] = {'M', 'L', 'C', 'U'};
static constexpr uint8_t GOT_IT = 0x4B, REFUSED = 0x4E;   // GOT_IT also once it is installed
static constexpr int MAX_WRONG = 5;        // then sharing stops, so a code can't be guessed

// ---------------------------------------------------------------- writing

struct Sink {
    const esp_partition_t *part = nullptr;
    esp_ota_handle_t       h = 0;
    mbedtls_sha256_context sha;
    uint32_t               size = 0, got = 0;
    bool                   open = false;

    bool begin(uint32_t bytes)
    {
        part = esp_ota_get_next_update_partition(nullptr);
        if (!part || !bytes || bytes > part->size) { Serial.println("[update] no room"); return false; }
        esp_err_t e = esp_ota_begin(part, OTA_WITH_SEQUENTIAL_WRITES, &h);   // erases as it goes
        if (e != ESP_OK) { Serial.printf("[update] begin: %s\n", esp_err_to_name(e)); return false; }
        mbedtls_sha256_init(&sha);
        mbedtls_sha256_starts(&sha, 0);
        size = bytes;
        got = 0;
        s_percent = 0;
        return open = true;
    }
    bool write(const uint8_t *p, int n)
    {
        if (n <= 0 || got + (uint32_t)n > size) return false;
        esp_err_t e = esp_ota_write(h, p, n);
        if (e != ESP_OK) { Serial.printf("[update] write: %s\n", esp_err_to_name(e)); return false; }
        mbedtls_sha256_update(&sha, p, n);
        got += n;
        s_percent = (int)((uint64_t)got * 100 / size);
        return true;
    }
    // Only a complete file with the right checksum, that is also a proper
    // firmware for this chip, gets started.
    bool finish(const uint8_t want[32])
    {
        uint8_t is[32];
        mbedtls_sha256_finish(&sha, is);
        if (got != size || memcmp(is, want, 32)) { Serial.println("[update] the file is damaged"); return false; }
        open = false;
        esp_err_t e = esp_ota_end(h);
        if (e == ESP_OK && !s_stop) e = esp_ota_set_boot_partition(part);
        if (e != ESP_OK) Serial.printf("[update] end: %s\n", esp_err_to_name(e));
        return e == ESP_OK && !s_stop;
    }
    ~Sink() { if (open) esp_ota_abort(h); if (part && size) mbedtls_sha256_free(&sha); }
};

// ---------------------------------------------------------------- GitHub

// A secure connection needs some 40 KB; the big pieces go to the PSRAM, since
// Wi-Fi and the screen leave little of the fast memory.
static void *tls_calloc(size_t n, size_t size)
{
    void *p = n * size >= 1024 ? heap_caps_calloc(n, size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT) : nullptr;
    return p ? p : heap_caps_calloc(n, size, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
}

static esp_http_client_handle_t http_open(const char *url)
{
    esp_http_client_config_t c = {};
    c.url = url;
    c.user_agent = "signetboard-tcg-life-counter";
    c.timeout_ms = 10000;
    c.buffer_size = BLOCK;
    c.buffer_size_tx = BLOCK;              // GitHub sends us on to a very long address
    c.disable_auto_redirect = true;
    c.crt_bundle_attach = esp_crt_bundle_attach;   // only a server that proves it is GitHub
    esp_http_client_handle_t h = esp_http_client_init(&c);
    if (!h) return nullptr;
    s_http = 0;
    for (int hop = 0; hop < 6 && !s_stop; hop++) {
        esp_err_t e = esp_http_client_open(h, 0);
        if (e != ESP_OK || esp_http_client_fetch_headers(h) < 0) { Serial.printf("[update] not reached: %s\n", esp_err_to_name(e)); break; }
        int code = esp_http_client_get_status_code(h);
        s_http = code;
        if (code == 200) return h;
        if (code != 301 && code != 302 && code != 303 && code != 307 && code != 308) { Serial.printf("[update] server says %d\n", code); break; }
        char to[8] = "";
        if (esp_http_client_set_redirection(h) != ESP_OK) break;
        char *full = (char *)malloc(BLOCK);
        if (full && esp_http_client_get_url(h, full, BLOCK) == ESP_OK) strlcpy(to, full, sizeof to);
        free(full);
        if (strncmp(to, "https:", 6)) break;
        esp_http_client_close(h);
    }
    esp_http_client_cleanup(h);
    return nullptr;
}

static void http_close(esp_http_client_handle_t h)
{
    esp_http_client_close(h);
    esp_http_client_cleanup(h);
}

static bool do_info()
{
    esp_http_client_handle_t h = http_open(s_job.url);
    if (!h) return false;
    int n = 0, r = 0;
    while (n < (int)sizeof s_text - 1 && (r = esp_http_client_read(h, s_text + n, sizeof s_text - 1 - n)) > 0) n += r;
    bool ok = r >= 0 && esp_http_client_is_complete_data_received(h);
    s_text[n] = 0;
    http_close(h);
    return ok;
}

static bool do_url(uint8_t *buf)
{
    esp_http_client_handle_t h = http_open(s_job.url);
    if (!h) return false;
    Sink out;
    bool ok = esp_http_client_get_content_length(h) == (int64_t)s_job.size && out.begin(s_job.size);
    while (ok && out.got < out.size) {
        int r = esp_http_client_read(h, (char *)buf, BLOCK);
        ok = r > 0 && !s_stop && out.write(buf, r);
    }
    http_close(h);
    return ok && out.finish(s_job.sha);
}

// ---------------------------------------------------------------- board to board

// Waits until the socket can be read (or written); false on stop or timeout.
static bool ready(int fd, bool write, int ms)
{
    uint32_t from = millis();
    while (!s_stop && (int)(millis() - from) < ms) {
        fd_set f;
        FD_ZERO(&f);
        FD_SET(fd, &f);
        timeval tv = {0, 200000};
        int r = select(fd + 1, write ? nullptr : &f, write ? &f : nullptr, nullptr, &tv);
        if (r < 0) return false;
        if (r > 0) return true;
    }
    return false;
}

static bool read_all(int fd, void *to, int n)
{
    uint8_t *p = (uint8_t *)to;
    while (n > 0) {
        if (!ready(fd, false, 15000)) return false;
        int r = recv(fd, p, n, 0);
        if (r <= 0) return false;
        p += r;
        n -= r;
    }
    return true;
}

static bool send_all(int fd, const void *from, int n)
{
    const uint8_t *p = (const uint8_t *)from;
    while (n > 0) {
        if (!ready(fd, true, 15000)) return false;
        int r = send(fd, p, n, MSG_DONTWAIT);
        if (r < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) { delay(5); continue; }
        if (r <= 0) return false;
        p += r;
        n -= r;
    }
    return true;
}

static bool receive(int fd, uint8_t *buf)
{
    Ask q;
    memcpy(q.magic, MAGIC, 4);
    memcpy(q.code, s_job.code, 4);
    uint8_t answer = 0;
    if (!send_all(fd, &q, sizeof q) || !read_all(fd, &answer, 1)) return false;
    if (answer != GOT_IT) { if (answer == REFUSED) s_http = 403; return false; }
    Offer o;
    if (!read_all(fd, &o, sizeof o) || memcmp(o.magic, MAGIC, 4) || o.version[11] || strcmp(o.version, s_job.version)) return false;
    Sink out;
    if (!out.begin(o.size)) return false;
    while (out.got < out.size) {
        int n = min<uint32_t>(BLOCK, out.size - out.got);
        if (!read_all(fd, buf, n) || !out.write(buf, n)) return false;
    }
    if (!out.finish(o.sha)) return false;
    send_all(fd, &GOT_IT, 1);
    delay(300);                            // let it get there before the network goes
    return true;
}

static bool do_peer(uint8_t *buf)
{
    sockaddr_in a = {};
    a.sin_family = AF_INET;
    a.sin_port = htons(PORT);
    a.sin_addr.s_addr = (uint32_t)WiFi.gatewayIP();
    int fd = -1;
    s_http = 0;
    for (int i = 0; i < 5 && !s_stop; i++) {
        fd = socket(AF_INET, SOCK_STREAM, 0);
        if (fd < 0) return false;
        if (!connect(fd, (sockaddr *)&a, sizeof a)) break;
        close(fd);
        fd = -1;
        delay(500);
    }
    if (fd < 0) return false;
    bool ok = receive(fd, buf);
    close(fd);
    return ok;
}

// The version that runs, exactly as it is in the flash.
static bool our_image(Offer &o, const esp_partition_t *&part, uint8_t *buf)
{
    part = esp_ota_get_running_partition();
    esp_partition_pos_t pos = {part->address, part->size};
    esp_image_metadata_t *m = (esp_image_metadata_t *)calloc(1, sizeof *m);
    if (!m) return false;
    bool ok = esp_image_verify(ESP_IMAGE_VERIFY_SILENT, &pos, m) == ESP_OK;
    memcpy(o.magic, MAGIC, 4);
    memset(o.version, 0, sizeof o.version);
    strlcpy(o.version, s_job.version, sizeof o.version);
    o.size = m->image_len;
    free(m);
    if (!ok) return false;
    mbedtls_sha256_context sha;
    mbedtls_sha256_init(&sha);
    mbedtls_sha256_starts(&sha, 0);
    for (uint32_t at = 0; ok && at < o.size; at += BLOCK) {
        int n = min<uint32_t>(BLOCK, o.size - at);
        ok = !s_stop && esp_partition_read(part, at, buf, n) == ESP_OK;
        mbedtls_sha256_update(&sha, buf, n);
    }
    mbedtls_sha256_finish(&sha, o.sha);
    mbedtls_sha256_free(&sha);
    return ok;
}

// Reads the code the other board sends and answers. False: not let in.
static bool let_in(int fd, int &wrong)
{
    Ask q;
    if (!read_all(fd, &q, sizeof q) || memcmp(q.magic, MAGIC, 4)) return false;
    bool ok = !memcmp(q.code, s_job.code, 4);
    if (!ok) { wrong++; Serial.println("[update] wrong code"); }
    if (!send_all(fd, ok ? &GOT_IT : &REFUSED, 1)) return false;
    if (!ok) delay(300);                   // let the answer get there
    return ok;
}

static bool serve(int fd, const Offer &o, const esp_partition_t *part, uint8_t *buf)
{
    s_percent = 0;
    if (!send_all(fd, &o, sizeof o)) return false;
    for (uint32_t at = 0; at < o.size; at += BLOCK) {
        int n = min<uint32_t>(BLOCK, o.size - at);
        if (esp_partition_read(part, at, buf, n) != ESP_OK || !send_all(fd, buf, n)) return false;
        s_percent = (int)((uint64_t)(at + n) * 100 / o.size);
    }
    uint8_t answer = 0;
    return read_all(fd, &answer, 1) && answer == GOT_IT;
}

static bool do_share(uint8_t *buf)
{
    Offer o;
    const esp_partition_t *part;
    if (!our_image(o, part, buf)) { Serial.println("[update] can't read our own firmware"); return false; }
    int ls = socket(AF_INET, SOCK_STREAM, 0);
    if (ls < 0) return false;
    int yes = 1;
    setsockopt(ls, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof yes);
    sockaddr_in a = {};
    a.sin_family = AF_INET;
    a.sin_port = htons(PORT);
    a.sin_addr.s_addr = htonl(INADDR_ANY);
    bool ok = false;
    if (!bind(ls, (sockaddr *)&a, sizeof a) && !listen(ls, 1)) {
        for (int wrong = 0; !s_stop && wrong < MAX_WRONG;) {
            if (!ready(ls, false, 1000)) continue;
            int fd = accept(ls, nullptr, nullptr);
            if (fd < 0) continue;
            bool in = let_in(fd, wrong);
            if (in) ok = serve(fd, o, part, buf);
            close(fd);
            if (in) break;
        }
    }
    close(ls);
    return ok;
}

// ---------------------------------------------------------------- the task

static void task(void *)
{
    uint32_t from = millis();
    bool ok = false;
    uint8_t *buf = (uint8_t *)malloc(BLOCK);
    mbedtls_platform_set_calloc_free(tls_calloc, heap_caps_free);
    if (buf) switch (s_job.kind) {
    case Kind::Info:  ok = do_info(); break;
    case Kind::Url:   ok = do_url(buf); break;
    case Kind::Peer:  ok = do_peer(buf); break;
    case Kind::Share: ok = do_share(buf); break;
    }
    free(buf);
    Serial.printf("[update] job %d %s after %lu ms\n", (int)s_job.kind, ok ? "done" : "failed", (unsigned long)(millis() - from));
    s_state = ok ? UpdJob::Done : UpdJob::Failed;
    vTaskDelete(nullptr);
}

static bool start(Kind k, int percent)
{
    s_job.kind = k;
    s_stop = false;
    s_percent = percent;
    s_state = UpdJob::Working;
    // Internal stack (it writes flash), below the screen's tasks, on the Wi-Fi core.
    if (xTaskCreatePinnedToCore(task, "update", 10240, nullptr, 2, nullptr, 0) == pdPASS) return true;
    s_state = UpdJob::Failed;
    return false;
}

static bool idle() { return s_state != UpdJob::Working; }

bool update_hw_info(const char *url)
{
    if (!idle()) return false;
    strlcpy(s_job.url, url, sizeof s_job.url);
    s_text[0] = 0;
    return start(Kind::Info, 0);
}

bool update_hw_install_url(const char *url, uint32_t size, const uint8_t sha256[32])
{
    if (!idle()) return false;
    strlcpy(s_job.url, url, sizeof s_job.url);
    s_job.size = size;
    memcpy(s_job.sha, sha256, 32);
    return start(Kind::Url, 0);
}

bool update_hw_install_peer(const char *version, const char *code)
{
    if (!idle()) return false;
    strlcpy(s_job.version, version, sizeof s_job.version);
    strlcpy(s_job.code, code, sizeof s_job.code);
    return start(Kind::Peer, -1);
}

bool update_hw_share(const char *ssid, const char *pass, int channel, const char *version, const char *code)
{
    if (!idle()) return false;
    strlcpy(s_job.version, version, sizeof s_job.version);
    strlcpy(s_job.code, code, sizeof s_job.code);
    WiFi.persistent(false);
    if (!WiFi.mode(WIFI_AP) || !WiFi.softAP(ssid, pass, channel, 0, 2)) { Serial.println("[update] can't open a network"); return false; }
    return start(Kind::Share, -1);
}

void update_hw_radio_off() { if (WiFi.getMode() & WIFI_AP) WiFi.mode(WIFI_STA); }

void        update_hw_stop() { s_stop = true; }
UpdJob      update_hw_state() { return s_state; }
int         update_hw_percent() { return s_percent; }
int         update_hw_http() { return s_http; }
const char *update_hw_text() { return s_text; }

// ---------------------------------------------------------------- a new version's first start

// The boot loader goes back to the version before if the board restarts (a
// crash, or switched off) before update_boot_ok(). The Arduino core would
// confirm it before setup() even runs; this makes it leave that to us.
extern "C" bool verifyRollbackLater() { return true; }

void update_boot_ok()
{
    esp_ota_img_states_t st;
    if (esp_ota_get_state_partition(esp_ota_get_running_partition(), &st) == ESP_OK && st == ESP_OTA_IMG_PENDING_VERIFY) {
        Serial.println("[update] the new version works, keeping it");
        esp_ota_mark_app_valid_cancel_rollback();
    }
}
#endif
