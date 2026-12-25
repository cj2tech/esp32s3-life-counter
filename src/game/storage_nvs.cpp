#ifdef ARDUINO
#include "storage.h"
#include <Arduino.h>
#include <Preferences.h>
#include "../hal/screen.h"
#include <esp_random.h>

static Preferences s_prefs;
static bool s_open = false;

bool storage_begin()
{
    if (!s_open) s_open = s_prefs.begin("mtg", false);
    return s_open;
}

bool storage_load(const char *key, void *buf, size_t len)
{
    if (!s_open || !s_prefs.isKey(key)) return false;
    if (s_prefs.getBytesLength(key) != len) return false;
    return s_prefs.getBytes(key, buf, len) == len;
}

bool storage_save(const char *key, const void *buf, size_t len)
{
    if (!s_open) return false;
    return s_prefs.putBytes(key, buf, len) == len;
}

bool storage_erase() { return s_open && s_prefs.clear(); }
void storage_restart()
{
    screen_black();
    ESP.restart();
}

uint32_t storage_random() { return esp_random(); }
uint32_t storage_millis() { return millis(); }
#endif
