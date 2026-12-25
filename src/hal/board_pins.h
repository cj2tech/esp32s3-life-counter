// Pin map for the LCDwiki 3.5" ESP32-S3 display (ST77922 IPS, 320x480).
// Source: vendor IO table + demo code in "3.5inch ESP32-S3 Display.zip".
#pragma once

// LCD (QSPI) and backlight: defined in lib/board_bsp/src/esp_bsp.h
//   CS 10, CLK 12, D0 11, D1 13, D2 14, D3 9, TE 42, BL 41 (PWM), RST = chip EN
// Touch (built into the ST77922, I2C): SDA 38, SCL 39, RST 48, INT 47

// Shared I2C bus (touch + ES8311 codec)
#define PIN_I2C_SDA      38
#define PIN_I2C_SCL      39

// Audio: ES8311 codec -> FM8002E amp -> speaker
#define PIN_I2S_MCLK     17
#define PIN_I2S_BCLK     18
#define PIN_I2S_WS       21
#define PIN_I2S_DOUT     15   // ESP32 -> codec (speaker)
#define PIN_I2S_DIN      16   // codec -> ESP32 (microphone, unused for now)
#define PIN_AMP_EN        1   // LOW = amplifier on
#define ES8311_I2C_ADDR  0x18

// Battery: 1/2 divider into ADC1_CH7
#define PIN_BAT_ADC       8

// Misc
#define PIN_WS2812       40   // WS2812
#define PIN_BOOT_BTN      0

// SD card (SDMMC 4-bit), unused for now
#define PIN_SD_CLK        5
#define PIN_SD_CMD        4
#define PIN_SD_D0         6
#define PIN_SD_D1         7
#define PIN_SD_D2         2
#define PIN_SD_D3         3
