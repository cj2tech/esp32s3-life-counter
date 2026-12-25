// Wi-Fi radio on the board (net/wlan.h), using the Arduino core's WiFi.
#ifdef ARDUINO
#include "wlan.h"
#include <Arduino.h>
#include <WiFi.h>
#include <esp_wifi.h>
#include <string.h>

// Set by the network event task, read in the LVGL task.
static volatile bool    s_ip = false;
static volatile uint8_t s_reason = 0;      // why the connection ended (0 = it hasn't)

static void on_event(arduino_event_id_t id, arduino_event_info_t info)
{
    if (id == ARDUINO_EVENT_WIFI_STA_GOT_IP) { s_reason = 0; s_ip = true; }
    else if (id == ARDUINO_EVENT_WIFI_STA_LOST_IP) s_ip = false;
    else if (id == ARDUINO_EVENT_WIFI_STA_DISCONNECTED) {
        uint8_t r = info.wifi_sta_disconnected.reason;
        s_ip = false;
        if (r != WIFI_REASON_ASSOC_LEAVE) s_reason = r ? r : WIFI_REASON_UNSPECIFIED;   // that one is us leaving
    }
}

// The link and Wi-Fi share the radio: it is on while either needs it.
bool wlan_hw_radio(uint8_t who, bool on)
{
    static uint8_t users = 0;
    uint8_t before = users;
    users = on ? (users | who) : (users & (uint8_t)~who);
    if (users && !before) {
        static bool hooked = false;
        if (!hooked) { WiFi.onEvent(on_event); hooked = true; }
        WiFi.persistent(false);            // passwords are saved by wlan.cpp only, so a factory reset gets them all
        if (!WiFi.mode(WIFI_STA)) { Serial.println("[wifi] radio failed"); users = 0; return false; }
        WiFi.setAutoReconnect(false);      // wlan.cpp decides when to reconnect
    }
    // Linked: always awake, or packets from other boards get lost. Else sleep between packets (battery).
    WiFi.setSleep(users & (WLAN_R_LINK | WLAN_R_UPDATE) ? WIFI_PS_NONE : WIFI_PS_MIN_MODEM);
    if (!users && before) WiFi.mode(WIFI_OFF);
    if (who == WLAN_R_UPDATE && on && !(before & who))
        Serial.printf("[update] has the radio, %u KB of internal memory free, %u in one piece, stack %u\n", (unsigned)(ESP.getFreeHeap() / 1024),
                      (unsigned)(ESP.getMaxAllocHeap() / 1024), (unsigned)uxTaskGetStackHighWaterMark(nullptr));
    return true;
}

bool wlan_hw_begin()
{
    if (!wlan_hw_radio(WLAN_R_WIFI, true)) return false;
    WiFi.setMinSecurity(WIFI_AUTH_WPA_PSK);
    s_ip = false;
    s_reason = 0;
    Serial.printf("[wifi] on, %u KB of internal memory free\n", (unsigned)(ESP.getFreeHeap() / 1024));
    return true;
}

void wlan_hw_end()
{
    wlan_hw_scan_free();
    wlan_hw_disconnect();
    wlan_hw_radio(WLAN_R_WIFI, false);
    s_reason = 0;
    Serial.println("[wifi] off");
}

int wlan_hw_channel()
{
    uint8_t ch = 0;
    wifi_second_chan_t second;
    return esp_wifi_get_channel(&ch, &second) == ESP_OK ? ch : 0;
}

bool wlan_hw_scan_start(int channel)
{
    return WiFi.scanNetworks(true, false, false, 120, (uint8_t)channel) == WIFI_SCAN_RUNNING;   // 120 ms per channel: short gaps for linked boards
}

int wlan_hw_scan_poll()
{
    int n = WiFi.scanComplete();
    return n == WIFI_SCAN_RUNNING ? -1 : n < 0 ? -2 : n;
}

bool wlan_hw_scan_get(int i, WlanNet *out)
{
    memset(out, 0, sizeof *out);
    strncpy(out->ssid, WiFi.SSID(i).c_str(), sizeof(out->ssid) - 1);
    out->rssi = (int8_t)WiFi.RSSI(i);
    out->channel = (uint8_t)WiFi.channel(i);
    WiFi.BSSID(i, out->bssid);
    wifi_auth_mode_t a = WiFi.encryptionType(i);
    out->secure = a != WIFI_AUTH_OPEN && a != WIFI_AUTH_OWE;
    out->supported = a == WIFI_AUTH_OPEN || a == WIFI_AUTH_OWE || a == WIFI_AUTH_WPA_PSK || a == WIFI_AUTH_WPA2_PSK ||
                     a == WIFI_AUTH_WPA_WPA2_PSK || a == WIFI_AUTH_WPA3_PSK || a == WIFI_AUTH_WPA2_WPA3_PSK;
    return true;
}

void wlan_hw_scan_free()
{
    if (WiFi.scanComplete() == WIFI_SCAN_RUNNING) esp_wifi_scan_stop();
    WiFi.scanDelete();
}

void wlan_hw_connect(const char *ssid, const char *pass, int channel, const uint8_t *bssid)
{
    s_ip = false;
    s_reason = 0;
    Serial.println("[wifi] connecting");   // no name or password in the log
    // Known access point: straight to its channel. Else check them all and take the strongest.
    WiFi.setScanMethod(channel ? WIFI_FAST_SCAN : WIFI_ALL_CHANNEL_SCAN);
    WiFi.begin(ssid, pass[0] ? pass : nullptr, channel, bssid);
}

void wlan_hw_disconnect()
{
    esp_wifi_disconnect();                 // also ends an attempt still under way (WiFi.disconnect() does not)
    s_ip = false;
}

WlanHw wlan_hw_state()
{
    if (s_ip) return WlanHw::Connected;
    switch (s_reason) {
    case 0: return WlanHw::Working;
    case WIFI_REASON_AUTH_FAIL:
    case WIFI_REASON_MIC_FAILURE:
    case WIFI_REASON_4WAY_HANDSHAKE_TIMEOUT:
    case WIFI_REASON_HANDSHAKE_TIMEOUT: return WlanHw::WrongPassword;
    case WIFI_REASON_NO_AP_FOUND:
    case WIFI_REASON_NO_AP_FOUND_W_COMPATIBLE_SECURITY:
    case WIFI_REASON_NO_AP_FOUND_IN_AUTHMODE_THRESHOLD:
    case WIFI_REASON_NO_AP_FOUND_IN_RSSI_THRESHOLD: return WlanHw::NotFound;
    default: return WlanHw::Lost;
    }
}

int wlan_hw_rssi() { return WiFi.RSSI(); }
void wlan_hw_ip(char *buf, int n) { snprintf(buf, n, "%s", WiFi.localIP().toString().c_str()); }
#endif
