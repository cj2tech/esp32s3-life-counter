// Wi-Fi: see wlan.h for the idea.
#include "wlan.h"
#include "link.h"
#include "../game/storage.h"
#include <stdio.h>
#include <string.h>

// Saved with the other settings (storage namespace "mtg"), so a factory reset erases it too.
struct SavedNet { char ssid[WLAN_SSID_LEN]; char pass[WLAN_PASS_LEN]; uint8_t hidden; };
struct Store {
    uint32_t magic;
    uint8_t  on;
    uint8_t  count;
    SavedNet net[WLAN_MAX_SAVED];    // last used first
};
static constexpr uint32_t STORE_MAGIC = 0x574C4E31;   // "WLN1"
static constexpr uint32_t CONNECT_MS = 15000, RETRY_GAP_MS = 400;
static constexpr uint32_t RECONNECT_MIN_MS = 5000, RECONNECT_MAX_MS = 300000;
static constexpr int      TRIES = 2;     // the first try often fails for no real reason

static Store      s_st;
static WlanStatus s_status = WlanStatus::Off;
static WlanError  s_error = WlanError::None;
static uint8_t    s_events = 0;
static bool       s_paused = false;     // wlan_pause()
static bool       s_hw = false;          // our radio is running
static char       s_ssid[WLAN_SSID_LEN], s_pass[WLAN_PASS_LEN];
static bool       s_hidden, s_user;      // s_user: asked for on screen (errors are shown)
static int        s_tries;
static uint32_t   s_try_start, s_next_try;   // s_next_try: 0 = trying now
static bool       s_scan_part;           // the list is from one channel only
static bool       s_scan_want, s_scanning, s_scan_done, s_scan_auto;
static uint32_t   s_auto_at, s_auto_wait = RECONNECT_MIN_MS;   // next look for a saved network
static uint8_t    s_ch;                  // channel and access point of the network being joined (0 = not known)
static uint8_t    s_bssid[6];
static uint8_t    s_home_ch;             // channel the saved network was last seen on
static uint8_t    s_want_ch;             // see wlan_want_channel()
static int        s_rule;                // link_wifi_rule() at the last tick
static uint32_t   s_off_since;           // connected, but off the table's channel since (0 = no)
static uint8_t    s_bad;                 // bit per saved network whose password was refused
static WlanNet    s_found[WLAN_MAX_FOUND];
static int        s_found_n = 0;

static uint32_t now() { return storage_millis(); }
static bool due(uint32_t t) { return (int32_t)(now() - t) >= 0; }

static void set_status(WlanStatus st)
{
    if (st != s_status) { s_status = st; s_events |= WLAN_EV_STATUS; }
}

static void save() { storage_save("wifi", &s_st, sizeof(s_st)); }

static int saved_index(const char *ssid)
{
    for (int i = 0; i < s_st.count; i++) if (!strcmp(s_st.net[i].ssid, ssid)) return i;
    return -1;
}

static void copy(char *dst, const char *src, int n) { strncpy(dst, src, n - 1); dst[n - 1] = 0; }

static void remove_saved(int i)
{
    for (int k = i; k + 1 < s_st.count; k++) s_st.net[k] = s_st.net[k + 1];
    memset(&s_st.net[--s_st.count], 0, sizeof(SavedNet));
    s_bad = 0;
}

// The network that just connected goes to the front of the list.
static void remember()
{
    int i = saved_index(s_ssid);
    if (i == 0 && !strcmp(s_st.net[0].pass, s_pass) && s_st.net[0].hidden == s_hidden) return;   // no needless flash write
    if (i >= 0) remove_saved(i);
    else if (s_st.count == WLAN_MAX_SAVED) remove_saved(WLAN_MAX_SAVED - 1);
    for (int k = s_st.count; k > 0; k--) s_st.net[k] = s_st.net[k - 1];
    SavedNet &n = s_st.net[0];
    memset(&n, 0, sizeof n);
    copy(n.ssid, s_ssid, sizeof n.ssid);
    copy(n.pass, s_pass, sizeof n.pass);
    n.hidden = s_hidden;
    s_st.count++;
    s_bad = 0;
    save();
    for (int k = 0; k < s_found_n; k++) s_found[k].saved = saved_index(s_found[k].ssid) >= 0;
    s_events |= WLAN_EV_FOUND;
}

static void stop_scan()
{
    if (s_scanning) { wlan_hw_scan_free(); s_scanning = false; s_events |= WLAN_EV_FOUND; }
    s_scan_want = s_scan_auto = false;
}

static void stop_hw()
{
    stop_scan();
    if (s_hw) wlan_hw_end();
    s_hw = false;
}

static void look_soon(uint32_t ms) { s_auto_at = now() + ms; }

// ---------------------------------------------------------------- connecting

// Joined to a table on another channel: ask the host (through link.cpp) to
// move the table, and give it a moment.
static constexpr uint32_t ASK_MS = 4000;
static void failed(WlanError e);

static void try_now()
{
    if (s_rule > 0 && s_ch != s_rule) {
        s_want_ch = s_ch;
        if (s_ch && now() - s_try_start < ASK_MS) return;
        s_tries = TRIES;
        failed(WlanError::OtherChannel);
        return;
    }
    s_want_ch = 0;
    s_tries++;
    if (s_tries > 1 && s_rule == 0) s_ch = 0;   // maybe it moved: look for it on all channels
    if (s_ch) link_table_move(s_ch);
    s_next_try = 0;
    s_try_start = now();
    wlan_hw_connect(s_ssid, s_pass, s_ch, s_ch ? s_bssid : nullptr);
}

static void start(const char *ssid, const char *pass, bool hidden, bool user)
{
    stop_scan();
    char p[WLAN_PASS_LEN];
    copy(p, pass, sizeof p);         // pass may point into the saved list
    copy(s_ssid, ssid, sizeof s_ssid);
    copy(s_pass, p, sizeof s_pass);
    s_hidden = hidden;
    s_user = user;
    s_ch = 0;
    for (int i = 0; i < s_found_n; i++)
        if (!strcmp(s_found[i].ssid, s_ssid)) { s_ch = s_found[i].channel; memcpy(s_bssid, s_found[i].bssid, 6); }
    s_want_ch = 0;
    s_try_start = now();
    s_tries = 0;
    s_error = WlanError::None;
    s_status = WlanStatus::Connecting;
    s_events |= WLAN_EV_STATUS;
    wlan_hw_disconnect();
    s_next_try = now() + 100;
    if (!s_next_try) s_next_try = 1;
}

static void failed(WlanError e)
{
    wlan_hw_disconnect();
    if (s_tries < TRIES) {
        s_next_try = now() + RETRY_GAP_MS;
        if (!s_next_try) s_next_try = 1;
        return;
    }
    int i = saved_index(s_ssid);
    if (e == WlanError::WrongPassword && i >= 0) s_bad |= (uint8_t)(1 << i);   // don't keep trying it
    bool wait = e == WlanError::OtherChannel && i >= 0;   // saved: connects once it can
    if (wait) { s_home_ch = s_ch; s_want_ch = s_ch; }
    if ((s_user && !wait) || e == WlanError::WrongPassword) s_error = e;
    else s_ssid[0] = 0;
    memset(s_pass, 0, sizeof s_pass);
    set_status(wait ? WlanStatus::Paused : WlanStatus::Idle);
    look_soon(s_auto_wait);
}

static void connecting_tick()
{
    if (s_next_try) { if (due(s_next_try)) try_now(); return; }
    switch (wlan_hw_state()) {
    case WlanHw::Connected:
        s_auto_wait = RECONNECT_MIN_MS;
        s_home_ch = (uint8_t)wlan_hw_channel();
        s_off_since = 0;
        remember();
        set_status(WlanStatus::Connected);
        break;
    case WlanHw::WrongPassword: failed(WlanError::WrongPassword); break;
    case WlanHw::NotFound:      failed(WlanError::NotFound); break;
    case WlanHw::Lost:          failed(WlanError::Failed); break;
    case WlanHw::Working:
        if (now() - s_try_start > CONNECT_MS) { s_tries = TRIES; failed(WlanError::Failed); }
        break;
    }
}

// ---------------------------------------------------------------- scanning

static void add_found(const WlanNet &n)
{
    int i = 0;
    while (i < s_found_n && strcmp(s_found[i].ssid, n.ssid)) i++;
    if (i < s_found_n) {             // same name again (a mesh, or 2.4 GHz twice): keep the strongest
        // At a table: an access point on its channel beats a stronger one elsewhere.
        bool a = s_rule > 0 && n.channel == s_rule, b = s_rule > 0 && s_found[i].channel == s_rule;
        if (a != b ? b : n.rssi <= s_found[i].rssi) return;
        for (; i + 1 < s_found_n; i++) s_found[i] = s_found[i + 1];
    } else {
        if (s_found_n == WLAN_MAX_FOUND) {   // full: the weakest one that isn't saved goes
            static_assert(WLAN_MAX_FOUND > WLAN_MAX_SAVED, "a full list must have one that isn't saved");
            while (saved_index(s_found[--i].ssid) >= 0) {}
            if (saved_index(n.ssid) < 0 && n.rssi <= s_found[i].rssi) return;
            for (; i + 1 < s_found_n; i++) s_found[i] = s_found[i + 1];
        } else s_found_n++;
    }
    for (; i > 0 && s_found[i - 1].rssi < n.rssi; i--) s_found[i] = s_found[i - 1];
    s_found[i] = n;
    s_found[i].saved = saved_index(n.ssid) >= 0;
}

// Joins the strongest saved network that was found; a hidden one can't be
// seen, so without any match the last used hidden one is simply tried.
static void join_saved()
{
    s_want_ch = 0;
    for (int i = 0; i < s_found_n; i++) {
        int k = saved_index(s_found[i].ssid);
        if (k < 0 || (s_bad & (1 << k)) || !s_found[i].supported) continue;
        start(s_st.net[k].ssid, s_st.net[k].pass, s_st.net[k].hidden, false);
        return;
    }
    for (int k = 0; k < s_st.count; k++)
        if (s_st.net[k].hidden && !(s_bad & (1 << k))) {
            if (s_rule > 0) break;   // can't tell which channel it is on
            start(s_st.net[k].ssid, s_st.net[k].pass, true, false);
            return;
        }
    if (s_rule > 0 && s_home_ch && s_home_ch != s_rule) {   // not here because the table is elsewhere
        s_want_ch = s_home_ch;
        set_status(WlanStatus::Paused);
    }
}

static void scan_tick()
{
    if (s_scanning) {
        int n = wlan_hw_scan_poll();
        if (n == -1) return;
        s_scanning = false;
        s_scan_part = s_scan_auto && s_rule > 0;
        if (n >= 0) {
            s_found_n = 0;
            WlanNet w;
            for (int i = 0; i < n; i++) if (wlan_hw_scan_get(i, &w) && w.ssid[0]) add_found(w);
            s_scan_done = !s_scan_part;
        }
        wlan_hw_scan_free();
        s_events |= WLAN_EV_FOUND;
        bool join = s_scan_auto && (s_status == WlanStatus::Idle || s_status == WlanStatus::Paused) && n >= 0;
        s_scan_auto = false;
        if (join) join_saved();
        return;
    }
    if (s_scan_want) {
        s_scan_want = false;
        s_scanning = wlan_hw_scan_start(s_scan_auto && s_rule > 0 ? s_rule : 0);   // at a table: a quick look on its channel only
        s_events |= WLAN_EV_FOUND;
    }
}

// Not connected: now and then look for a saved network, less and less often
// (5 s up to 5 min) to save battery.
static void auto_tick()
{
    if (!s_st.count || s_scanning || !due(s_auto_at)) return;
    s_scan_want = s_scan_auto = true;
    look_soon(s_auto_wait);
    s_auto_wait = s_auto_wait * 2 > RECONNECT_MAX_MS ? RECONNECT_MAX_MS : s_auto_wait * 2;
}

// ---------------------------------------------------------------- public

void wlan_init()
{
    if (!storage_load("wifi", &s_st, sizeof(s_st)) || s_st.magic != STORE_MAGIC || s_st.count > WLAN_MAX_SAVED) {
        memset(&s_st, 0, sizeof(s_st));
        s_st.magic = STORE_MAGIC;
    }
    if (s_st.on) { set_status(WlanStatus::Idle); look_soon(2000); }
}

void wlan_tick()
{
    if (!s_st.on || s_paused) return;
    int rule = link_wifi_rule();
    if (rule != s_rule) {            // joined, left, or the table moved: see what is possible now
        s_rule = rule;
        s_auto_wait = RECONNECT_MIN_MS;
        if (s_status != WlanStatus::Connecting) look_soon(300);
        if (s_status == WlanStatus::Paused && rule != LINK_CH_NONE) set_status(WlanStatus::Idle);
    }
    if (rule == LINK_CH_NONE) {      // every channel is being tried
        if (s_status == WlanStatus::Paused) return;
        stop_scan();
        if (s_hw) wlan_hw_disconnect();
        s_ssid[0] = 0;
        s_error = WlanError::None;
        s_want_ch = 0;
        set_status(WlanStatus::Paused);
        return;
    }
    if (!s_hw) {
        if (!due(s_auto_at)) return;
        s_hw = wlan_hw_begin();
        if (!s_hw) { look_soon(RECONNECT_MIN_MS); return; }
        s_auto_wait = RECONNECT_MIN_MS;
        set_status(WlanStatus::Idle);
        look_soon(0);
    }
    switch (s_status) {
    case WlanStatus::Connecting: connecting_tick(); break;
    case WlanStatus::Connected:
        // Joined to a table on another channel: the table goes first. Routers
        // change channel now and then; the host then follows within a moment.
        if (rule > 0 && !s_scanning && wlan_hw_channel() != rule) { if (!s_off_since) s_off_since = now() | 1; }
        else s_off_since = 0;
        if (s_off_since && now() - s_off_since > 1500) {
            s_off_since = 0;
            s_home_ch = (uint8_t)wlan_hw_channel();
            stop_scan();
            wlan_hw_disconnect();
            s_ssid[0] = 0;
            s_want_ch = s_home_ch;
            set_status(WlanStatus::Paused);
            break;
        }
        if (wlan_hw_state() != WlanHw::Connected) {      // out of range, or the router restarted
            wlan_hw_disconnect();
            stop_scan();
            s_ssid[0] = 0;
            set_status(WlanStatus::Idle);
            look_soon(1000);
            break;
        }
        scan_tick();
        break;
    case WlanStatus::Paused:         // the table is on another channel; look again now and then
    case WlanStatus::Idle:
        auto_tick();
        scan_tick();
        break;
    default: break;
    }
}

bool wlan_enabled() { return s_st.on; }

void wlan_enable(bool on)
{
    if (on == (bool)s_st.on) return;
    s_st.on = on;
    save();
    s_error = WlanError::None;
    s_ssid[0] = 0;
    s_bad = 0;
    s_found_n = 0;
    s_scan_done = false;
    s_want_ch = s_home_ch = 0;
    if (on) {
        s_auto_wait = RECONNECT_MIN_MS;
        look_soon(0);
        set_status(WlanStatus::Idle);
    } else {
        stop_hw();
        set_status(WlanStatus::Off);
    }
}

void wlan_pause(bool on)
{
    if (on == s_paused) return;
    s_paused = on;
    if (!s_st.on) return;
    if (on) {
        stop_hw();
        s_ssid[0] = 0;
        s_error = WlanError::None;
        s_want_ch = 0;
    } else {
        s_auto_wait = RECONNECT_MIN_MS;
        look_soon(0);
    }
    set_status(on ? WlanStatus::Paused : WlanStatus::Idle);
}

bool wlan_radio_busy()
{
    return s_scanning || s_status == WlanStatus::Connected || (s_status == WlanStatus::Connecting && !s_next_try);
}
int wlan_want_channel() { return s_want_ch; }

WlanStatus  wlan_status() { return s_status; }
WlanError   wlan_error() { return s_error; }
const char *wlan_ssid() { return s_ssid; }
int         wlan_rssi() { return s_status == WlanStatus::Connected ? wlan_hw_rssi() : -100; }
int         wlan_bars(int rssi) { return rssi >= -55 ? 4 : rssi >= -67 ? 3 : rssi >= -78 ? 2 : 1; }

void wlan_ip(char *buf, int n)
{
    buf[0] = 0;
    if (s_status == WlanStatus::Connected) wlan_hw_ip(buf, n);
}

void wlan_scan() { if (s_st.on && !s_scanning && s_status != WlanStatus::Connecting && s_rule != LINK_CH_NONE) s_scan_want = true; }
bool wlan_scanning() { return s_scanning || s_scan_want; }
bool wlan_scan_done() { return s_scan_done; }
int  wlan_found_count() { return s_found_n; }
const WlanNet *wlan_found(int i) { return i >= 0 && i < s_found_n ? &s_found[i] : nullptr; }

bool wlan_is_saved(const char *ssid) { return saved_index(ssid) >= 0; }

void wlan_connect(const char *ssid, const char *pass, bool hidden)
{
    if (!s_st.on || !s_hw || s_paused || s_rule == LINK_CH_NONE) return;
    int i = saved_index(ssid);
    if (!pass) {
        if (i >= 0) { pass = s_st.net[i].pass; hidden = s_st.net[i].hidden; }
        else pass = "";
    }
    start(ssid, pass, hidden, true);
}

void wlan_forget(const char *ssid)
{
    char name[WLAN_SSID_LEN];
    copy(name, ssid, sizeof name);   // ssid may point into the lists changed here
    int i = saved_index(name);
    if (i >= 0) { remove_saved(i); save(); }
    s_home_ch = s_want_ch = 0;
    if (s_status == WlanStatus::Paused && s_rule != LINK_CH_NONE) set_status(WlanStatus::Idle);
    if (!strcmp(name, s_ssid)) {
        if (s_status == WlanStatus::Connected || s_status == WlanStatus::Connecting) {
            wlan_hw_disconnect();
            set_status(WlanStatus::Idle);
        }
        s_ssid[0] = 0;
        s_error = WlanError::None;
        s_auto_wait = RECONNECT_MIN_MS;
        look_soon(RECONNECT_MIN_MS);
    }
    for (int k = 0; k < s_found_n; k++) s_found[k].saved = saved_index(s_found[k].ssid) >= 0;
    s_events |= WLAN_EV_STATUS | WLAN_EV_FOUND;
}

uint8_t wlan_take_events()
{
    uint8_t e = s_events;
    s_events = 0;
    return e;
}
