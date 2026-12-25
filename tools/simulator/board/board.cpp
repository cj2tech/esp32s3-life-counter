// The board, on a PC: screen, touch, speaker, battery, saved data and radio for
// the firmware in src/. simulator.py builds it together with src/ into one
// library, calls the sim_...() functions at the end and shows the picture.
// What src/ needs is declared in the project's own headers (hal/screen.h,
// game/storage.h, net/link.h, net/wlan.h, net/update.h) and in this folder.
#include <Arduino.h>
#include <chrono>
#include <condition_variable>
#include <deque>
#include <mutex>
#include <random>
#include <string>
#include <thread>
#include <vector>
#include <lvgl.h>
#include "driver/i2s_std.h"
#include "es8311.h"
#include "game/storage.h"
#include "hal/screen.h"
#include "net/link.h"
#include "net/update.h"
#include "net/wlan.h"
#include "version.h"

#ifdef _WIN32
#define EXPORT extern "C" __declspec(dllexport)
#else
#define EXPORT extern "C" __attribute__((visibility("default")))
#endif

static constexpr int W = 320, H = 480;

static std::string s_dir;                  // saved data goes here
static int         s_board = 1;
static uint32_t    s_battery_mv = 4000;
static bool        s_usb = false, s_restart = false;

// ---------------------------------------------------------------- time, log, tasks

static const auto s_start = std::chrono::steady_clock::now();
HWCDC Serial;

uint32_t micros() { return (uint32_t)std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - s_start).count(); }
uint32_t millis() { return (uint32_t)std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - s_start).count(); }
void delay(uint32_t ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); }
void vTaskDelay(TickType_t ticks) { delay(ticks); }

void HWCDC::printf(const char *f, ...)
{
    va_list a;
    va_start(a, f);
    vprintf(f, a);
    va_end(a);
    fflush(stdout);
}

BaseType_t xTaskCreatePinnedToCore(void (*fn)(void *), const char *, uint32_t, void *arg, int, TaskHandle_t *out, int)
{
    std::thread(fn, arg).detach();
    if (out) *out = nullptr;
    return pdPASS;
}

struct Queue {
    std::mutex m;
    std::condition_variable changed;
    std::deque<std::vector<uint8_t>> items;
    uint32_t length, size;
};

template <class Ready> static bool wait_for(Queue *q, std::unique_lock<std::mutex> &l, TickType_t wait, Ready ready)
{
    if (wait == portMAX_DELAY) { q->changed.wait(l, ready); return true; }
    return q->changed.wait_for(l, std::chrono::milliseconds(wait), ready);
}

QueueHandle_t xQueueCreate(uint32_t length, uint32_t size)
{
    Queue *q = new Queue;
    q->length = length;
    q->size = size;
    return q;
}
BaseType_t xQueueSend(QueueHandle_t q, const void *item, TickType_t wait)
{
    std::unique_lock<std::mutex> l(q->m);
    if (!wait_for(q, l, wait, [q] { return q->items.size() < q->length; })) return pdFALSE;
    q->items.emplace_back((const uint8_t *)item, (const uint8_t *)item + q->size);
    q->changed.notify_all();
    return pdTRUE;
}
BaseType_t xQueueReceive(QueueHandle_t q, void *item, TickType_t wait)
{
    std::unique_lock<std::mutex> l(q->m);
    if (!wait_for(q, l, wait, [q] { return !q->items.empty(); })) return pdFALSE;
    memcpy(item, q->items.front().data(), q->size);
    q->items.pop_front();
    q->changed.notify_all();
    return pdTRUE;
}
BaseType_t xQueueReset(QueueHandle_t q) { std::lock_guard<std::mutex> l(q->m); q->items.clear(); return pdTRUE; }
uint32_t uxQueueMessagesWaiting(QueueHandle_t q) { std::lock_guard<std::mutex> l(q->m); return (uint32_t)q->items.size(); }

// ---------------------------------------------------------------- screen and touch

static std::recursive_mutex s_lvgl;        // LVGL is only used by whoever holds it, like on the board
static uint16_t   s_picture[W * H];
static bool       s_changed = false;
static int        s_brightness = 100;
struct Touch { int x, y; bool down; };
static std::deque<Touch> s_touches;        // so a quick click is never missed
static Touch      s_touch = {0, 0, false};

static void flush(lv_disp_drv_t *drv, const lv_area_t *a, lv_color_t *c)
{
    for (int y = a->y1; y <= a->y2; y++)
        for (int x = a->x1; x <= a->x2; x++, c++)
            s_picture[y * W + x] = LV_COLOR_16_SWAP ? (uint16_t)(c->full >> 8 | c->full << 8) : (uint16_t)c->full;
    s_changed = true;
    lv_disp_flush_ready(drv);
}

static void read_touch(lv_indev_drv_t *, lv_indev_data_t *d)
{
    if (!s_touches.empty()) { s_touch = s_touches.front(); s_touches.pop_front(); }
    d->point.x = (lv_coord_t)s_touch.x;
    d->point.y = (lv_coord_t)s_touch.y;
    d->state = s_touch.down ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
    d->continue_reading = !s_touches.empty();
}

lv_disp_t *screen_init(int)
{
    std::lock_guard<std::recursive_mutex> l(s_lvgl);
    lv_init();
    static lv_color_t pixels[W * H];
    static lv_disp_draw_buf_t buf;
    static lv_disp_drv_t disp;
    static lv_indev_drv_t touch;
    lv_disp_draw_buf_init(&buf, pixels, nullptr, W * H);
    lv_disp_drv_init(&disp);
    disp.hor_res = W;
    disp.ver_res = H;
    disp.flush_cb = flush;
    disp.draw_buf = &buf;
    lv_disp_t *d = lv_disp_drv_register(&disp);
    lv_indev_drv_init(&touch);
    touch.type = LV_INDEV_TYPE_POINTER;
    touch.read_cb = read_touch;
    touch.scroll_limit = 8;                // the same feel as lib/board_bsp/src/lv_port.c
    touch.scroll_throw = 6;
    lv_indev_drv_register(&touch);
    return d;
}
void screen_touch_init() {}   // screen_init has done it
bool screen_lock(uint32_t) { s_lvgl.lock(); return true; }
void screen_unlock() { s_lvgl.unlock(); }
void screen_set_brightness(int percent) { s_brightness = percent; }

// ---------------------------------------------------------------- speaker

static std::mutex s_sound;
static std::condition_variable s_played;
static std::deque<int16_t> s_samples;
static uint32_t s_rate = 32000;
static int      s_volume = 70;

int i2s_new_channel(const i2s_chan_config_t *, i2s_chan_handle_t *tx, i2s_chan_handle_t *) { *tx = (i2s_chan_handle_t)&s_samples; return 0; }
int i2s_channel_init_std_mode(i2s_chan_handle_t, const i2s_std_config_t *cfg) { s_rate = cfg->clk_cfg.sample_rate_hz; return 0; }
int i2s_channel_enable(i2s_chan_handle_t) { return 0; }
int i2s_channel_write(i2s_chan_handle_t, const void *data, size_t bytes, size_t *written, uint32_t)
{
    const int16_t *p = (const int16_t *)data;
    std::unique_lock<std::mutex> l(s_sound);
    s_played.wait(l, [] { return s_samples.size() < s_rate / 16; });   // full: wait, like the board does
    for (size_t i = 0; i < bytes / 4; i++) s_samples.push_back(p[2 * i]);   // both sides are the same
    if (written) *written = bytes;
    return 0;
}
es8311_handle_t es8311_create(void *, int) { return (es8311_handle_t)&s_volume; }
int es8311_voice_volume_set(es8311_handle_t, int volume, int *) { s_volume = volume; return 0; }

// ---------------------------------------------------------------- battery

uint32_t analogReadMilliVolts(int) { return s_battery_mv / 2; }   // the board halves it too
bool HWCDC::isPlugged() { return s_usb; }

// ---------------------------------------------------------------- saved data: one file per key

static std::string path(const char *key) { return s_dir + "/" + key + ".bin"; }

bool storage_begin() { return true; }
bool storage_load(const char *key, void *buf, size_t len)
{
    FILE *f = fopen(path(key).c_str(), "rb");
    if (!f) return false;
    std::vector<uint8_t> v(len + 1);
    bool ok = fread(v.data(), 1, len + 1, f) == len;
    fclose(f);
    if (ok) memcpy(buf, v.data(), len);
    return ok;
}
bool storage_save(const char *key, const void *buf, size_t len)
{
    if (s_restart) return true;            // the board would be off by now
    FILE *f = fopen(path(key).c_str(), "wb");
    if (!f) return false;
    bool ok = fwrite(buf, 1, len, f) == len;
    fclose(f);
    FILE *list = fopen(path("keys").c_str(), "a+b");   // storage_erase() needs the names
    if (list) {
        char line[64];
        bool known = false;
        rewind(list);
        while (fgets(line, sizeof line, list)) { line[strcspn(line, "\n")] = 0; known |= !strcmp(line, key); }
        fseek(list, 0, SEEK_END);
        if (!known) fprintf(list, "%s\n", key);
        fclose(list);
    }
    return ok;
}
bool storage_erase()
{
    FILE *list = fopen(path("keys").c_str(), "rb");
    char line[64];
    while (list && fgets(line, sizeof line, list)) { line[strcspn(line, "\n")] = 0; remove(path(line).c_str()); }
    if (list) fclose(list);
    remove(path("keys").c_str());
    return true;
}
void     storage_restart() { s_restart = true; }
uint32_t storage_random() { static std::random_device r; return r(); }
uint32_t storage_millis() { return millis(); }

// ---------------------------------------------------------------- linked boards: other simulator windows

typedef std::vector<uint8_t> Packet;
static std::mutex s_radio;
static std::deque<Packet> s_out, s_in;     // simulator.py carries them; first byte = channel
static bool s_link = false, s_joined = false, s_scanning = false;
static int  s_channel = 1;

bool link_hw_begin() { std::lock_guard<std::mutex> l(s_radio); s_in.clear(); return s_link = true; }
void link_hw_end() { s_link = false; }
bool link_hw_send(const void *data, int len)
{
    if (!s_link || s_scanning) return false;
    Packet p(1, (uint8_t)s_channel);
    p.insert(p.end(), (const uint8_t *)data, (const uint8_t *)data + len);
    std::lock_guard<std::mutex> l(s_radio);
    s_out.push_back(p);
    return true;
}
int link_hw_recv(void *buf, int max)
{
    std::lock_guard<std::mutex> l(s_radio);
    while (!s_in.empty()) {
        Packet p = s_in.front();
        s_in.pop_front();
        if (!s_link || s_scanning || p[0] != s_channel) continue;      // on another channel: not heard
        int n = min((int)p.size() - 1, max);
        memcpy(buf, p.data() + 1, n);
        return n;
    }
    return 0;
}
void     link_hw_flush() {}
int      link_hw_channel() { return s_channel; }
bool     link_hw_set_channel(int ch) { if (s_joined || s_scanning) return false; s_channel = ch; return true; }
uint32_t link_hw_id() { return 0x1000 + s_board; }

// ---------------------------------------------------------------- Wi-Fi: made-up networks, the password is goblin123

static const WlanNet NETS[] = {{"Home Network", -48, 6, {1}, true, true},
                               {"Card Shop Guest", -61, 11, {2}, false, true},
                               {"Upstairs Game Room", -72, 3, {3}, true, true},
                               {"Office", -74, 1, {4}, true, false}};
static uint32_t s_scan_at, s_join_at;
static int      s_scan_ch, s_join_ch;
static WlanHw   s_join = WlanHw::Working;

static bool in_scan(const WlanNet &n) { return !s_scan_ch || n.channel == s_scan_ch; }

bool wlan_hw_radio(uint8_t, bool) { return true; }
bool wlan_hw_begin() { return true; }
void wlan_hw_end() { s_joined = s_scanning = false; s_join_at = 0; }
int  wlan_hw_channel() { return s_channel; }
bool wlan_hw_scan_start(int ch) { if (s_scanning) return false; s_scan_ch = ch; s_scan_at = millis(); return s_scanning = true; }
int  wlan_hw_scan_poll()
{
    if (millis() - s_scan_at < (s_scan_ch ? 120u : 1500u)) return -1;
    s_scanning = false;
    int n = 0;
    for (const WlanNet &w : NETS) n += in_scan(w);
    return n;
}
bool wlan_hw_scan_get(int i, WlanNet *out)
{
    for (const WlanNet &w : NETS)
        if (in_scan(w) && i-- == 0) { *out = w; return true; }
    return false;
}
void wlan_hw_scan_free() { s_scanning = false; }
void wlan_hw_connect(const char *ssid, const char *pass, int, const uint8_t *)
{
    s_join = WlanHw::NotFound;
    for (const WlanNet &w : NETS)
        if (!strcmp(w.ssid, ssid)) {
            s_join = !w.secure || !strcmp(pass, "goblin123") ? WlanHw::Connected : WlanHw::WrongPassword;
            s_join_ch = w.channel;
        }
    s_joined = false;
    s_join_at = millis() | 1;
}
void   wlan_hw_disconnect() { s_join_at = 0; s_joined = false; }
WlanHw wlan_hw_state()
{
    if (!s_join_at || millis() - s_join_at < 1200) return WlanHw::Working;
    if (s_join == WlanHw::Connected && !s_joined) { s_joined = true; s_channel = s_join_ch; }
    return s_join;
}
int  wlan_hw_rssi() { return -50; }
void wlan_hw_ip(char *buf, int n) { snprintf(buf, n, "192.168.1.42"); }

// ---------------------------------------------------------------- updates: GitHub "has" this same version, installing fails

static uint32_t s_job_at;
static bool     s_job = false, s_job_ok = false;
static UpdJob   s_job_state = UpdJob::None;

static bool job(bool ok) { s_job_at = millis(); s_job_ok = ok; s_job = true; s_job_state = UpdJob::Working; return true; }
bool update_hw_info(const char *) { return job(true); }
bool update_hw_install_url(const char *, uint32_t, const uint8_t[32]) { return job(false); }
bool update_hw_install_peer(const char *, const char *) { return job(false); }
bool update_hw_share(const char *, const char *, int, const char *, const char *) { return false; }
void update_hw_stop() { if (s_job) { s_job = false; s_job_state = UpdJob::Failed; } }
UpdJob update_hw_state()
{
    if (s_job && millis() - s_job_at > 800) { s_job = false; s_job_state = s_job_ok ? UpdJob::Done : UpdJob::Failed; }
    return s_job_state;
}
int         update_hw_percent() { return 0; }
int         update_hw_http() { return s_job_ok ? 200 : 0; }
const char *update_hw_text()
{
    static const std::string t = APP_VERSION "\n1000000\n" + std::string(64, '0') + "\nThe simulator can't install updates\n";
    return t.c_str();
}
void update_hw_radio_off() {}
void update_boot_ok() {}

// ---------------------------------------------------------------- called by simulator.py

void setup();
void loop();

EXPORT void sim_start(const char *dir, int board)
{
    s_dir = dir;
    s_board = board;
    setup();
    std::thread([] { for (;;) loop(); }).detach();
}
EXPORT void sim_run(void)                  // the LVGL task: call it every few ms
{
    static uint32_t last = millis();
    std::lock_guard<std::recursive_mutex> l(s_lvgl);
    uint32_t now = millis();
    lv_tick_inc(now - last);
    last = now;
    lv_timer_handler();
}
EXPORT void sim_touch(int x, int y, int down)
{
    // Moves are merged; going down and lifting are kept.
    if (!s_touches.empty() && s_touches.back().down && down && s_touches.size() > 1) s_touches.back() = {x, y, true};
    else s_touches.push_back({x, y, down != 0});
}
EXPORT const uint16_t *sim_picture(void) { if (!s_changed) return nullptr; s_changed = false; return s_picture; }
EXPORT int  sim_brightness(void) { return s_brightness; }
EXPORT int  sim_volume(void) { return s_volume; }
EXPORT int  sim_sound_rate(void) { return (int)s_rate; }
EXPORT int  sim_sound(int16_t *to, int max)
{
    std::lock_guard<std::mutex> l(s_sound);
    int n = min((int)s_samples.size(), max);
    for (int i = 0; i < n; i++) { to[i] = s_samples.front(); s_samples.pop_front(); }
    if (n) s_played.notify_all();
    return n;
}
EXPORT void sim_battery(int mv, int usb) { s_battery_mv = mv; s_usb = usb; }
EXPORT int  sim_restart(void) { return s_restart; }
EXPORT int  sim_radio_out(uint8_t *to, int max)
{
    std::lock_guard<std::mutex> l(s_radio);
    if (s_out.empty()) return 0;
    int n = min((int)s_out.front().size(), max);
    memcpy(to, s_out.front().data(), n);
    s_out.pop_front();
    return n;
}
EXPORT void sim_radio_in(const uint8_t *p, int len)
{
    std::lock_guard<std::mutex> l(s_radio);
    if (len > 1 && s_link && s_in.size() < 40) s_in.emplace_back(p, p + len);
}
