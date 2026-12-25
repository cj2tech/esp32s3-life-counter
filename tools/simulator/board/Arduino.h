#pragma once
// Stands in for the Arduino core when the firmware is built for a PC: just the
// parts src/ uses outside its "#ifdef ARDUINO" files. Missing something after a
// firmware change? Add it here (declaration) and in board.cpp.
#include <algorithm>
#include <math.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

using std::max;
using std::min;
#define constrain(v, lo, hi) ((v) < (lo) ? (lo) : (v) > (hi) ? (hi) : (v))
#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

uint32_t millis();
uint32_t micros();
void     delay(uint32_t ms);

enum { LOW, HIGH };
enum { INPUT, OUTPUT, INPUT_PULLUP };
inline void pinMode(int, int) {}
inline void digitalWrite(int, int) {}
inline int  digitalRead(int) { return HIGH; }

enum { ADC_11db };
inline void analogSetPinAttenuation(int, int) {}
uint32_t analogReadMilliVolts(int pin);

struct HWCDC {
    static bool isPlugged();
    void begin(unsigned long) {}
    void print(const char *s) { printf("%s", s); fflush(stdout); }
    void println(const char *s = "") { printf("%s\n", s); fflush(stdout); }
    void printf(const char *f, ...) __attribute__((format(printf, 2, 3)));
};
extern HWCDC Serial;

typedef int esp_err_t;
#define ESP_OK 0
#define ESP_LOGE(tag, f, ...) Serial.printf("[%s] " f "\n", tag, ##__VA_ARGS__)
#define ESP_LOGW ESP_LOGE
#define ESP_LOGI ESP_LOGE
#define ESP_LOGD(tag, f, ...)

#include "freertos/queue.h"
