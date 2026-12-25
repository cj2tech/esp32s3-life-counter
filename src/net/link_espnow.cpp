// ESP-NOW radio for the board link (net/link.h). Wi-Fi runs in station mode,
// connected to a network (net/wlan.h) or not; every packet is a broadcast on
// the channel the radio is on.
#ifdef ARDUINO
#include "link.h"
#include "wlan.h"
#include <Arduino.h>
#include <esp_now.h>
#include <esp_wifi.h>
#include <string.h>

static const uint8_t BROADCAST[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};

struct Packet { uint8_t len; uint8_t data[250]; };
static QueueHandle_t s_rx;

// Runs in the Wi-Fi task: only copy the packet into the queue.
static void on_recv(const esp_now_recv_info_t *, const uint8_t *data, int len)
{
    if (!s_rx || len <= 0 || len > 250) return;
    Packet p;
    p.len = (uint8_t)len;
    memcpy(p.data, data, len);
    xQueueSend(s_rx, &p, 0);   // queue full: drop it (the host sends again)
}

bool link_hw_begin()
{
    if (!s_rx) s_rx = xQueueCreate(40, sizeof(Packet));
    if (!wlan_hw_radio(WLAN_R_LINK, true)) return false;
    if (esp_now_init() != ESP_OK) {
        Serial.println("[link] esp_now_init failed");
        wlan_hw_radio(WLAN_R_LINK, false);
        return false;
    }
    esp_now_register_recv_cb(on_recv);
    esp_now_peer_info_t peer{};
    memcpy(peer.peer_addr, BROADCAST, 6);
    peer.channel = 0;          // whichever channel the radio is on
    peer.ifidx = WIFI_IF_STA;
    peer.encrypt = false;
    if (!esp_now_is_peer_exist(BROADCAST)) esp_now_add_peer(&peer);
    Serial.printf("[link] radio on, id %08lx\n", (unsigned long)link_hw_id());
    return true;
}

void link_hw_end()
{
    link_hw_flush();           // the goodbye still has to go out
    esp_now_unregister_recv_cb();
    esp_now_deinit();
    wlan_hw_radio(WLAN_R_LINK, false);
    if (s_rx) xQueueReset(s_rx);
    Serial.println("[link] radio off");
}

bool link_hw_send(const void *data, int len)
{
    for (int tries = 0; tries < 6; tries++) {   // a burst (a game copy is 8 packets) can fill the send queue
        esp_err_t r = esp_now_send(BROADCAST, (const uint8_t *)data, len);
        if (r == ESP_OK) return true;
        if (r != ESP_ERR_ESPNOW_NO_MEM) return false;
        delay(2);
    }
    return false;
}

void link_hw_flush() { delay(20); }

int link_hw_channel()
{
    uint8_t ch = 0;
    wifi_second_chan_t second;
    return esp_wifi_get_channel(&ch, &second) == ESP_OK ? ch : 0;
}

bool link_hw_set_channel(int ch) { return esp_wifi_set_channel((uint8_t)ch, WIFI_SECOND_CHAN_NONE) == ESP_OK; }

int link_hw_recv(void *buf, int max)
{
    Packet p;
    if (!s_rx || xQueueReceive(s_rx, &p, 0) != pdTRUE) return 0;
    int n = p.len < max ? p.len : max;
    memcpy(buf, p.data, n);
    return n;
}

uint32_t link_hw_id()
{
    uint64_t mac = ESP.getEfuseMac();   // unique per chip
    return (uint32_t)(mac ^ (mac >> 32)) | 1;
}
#endif
