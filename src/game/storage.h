#pragma once
// Small key/value blob storage. On the board this is NVS flash
// (storage_nvs.cpp); the PC simulator provides its own file-based version.
#include <stddef.h>
#include <stdint.h>

bool storage_begin();
bool storage_load(const char *key, void *buf, size_t len);   // false if missing or wrong size
bool storage_save(const char *key, const void *buf, size_t len);
uint32_t storage_random();     // hardware random number (new game ids)
uint32_t storage_millis();     // monotonic ms clock
bool storage_erase();          // factory reset: removes everything saved
void storage_restart();        // restarts the board
