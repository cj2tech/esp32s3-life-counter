#pragma once
// Speaker output: what the firmware writes here is played by the PC.
#include <stddef.h>
#include <stdint.h>
typedef struct I2s *i2s_chan_handle_t;
typedef int gpio_num_t;
#define I2S_GPIO_UNUSED (-1)
enum { I2S_NUM_0, I2S_NUM_1 };
enum { I2S_ROLE_MASTER };
enum { I2S_DATA_BIT_WIDTH_16BIT = 16 };
enum { I2S_SLOT_MODE_MONO = 1, I2S_SLOT_MODE_STEREO };
enum { I2S_MCLK_MULTIPLE_256 = 256, I2S_MCLK_MULTIPLE_384 = 384 };
struct i2s_chan_config_t { int id, role, dma_desc_num, dma_frame_num; bool auto_clear; };
struct i2s_std_clk_config_t { uint32_t sample_rate_hz; int mclk_multiple; };
struct i2s_std_slot_config_t { int bits, mode; };
struct i2s_std_gpio_config_t {
    gpio_num_t mclk, bclk, ws, dout, din;
    struct { bool mclk_inv, bclk_inv, ws_inv; } invert_flags;
};
struct i2s_std_config_t { i2s_std_clk_config_t clk_cfg; i2s_std_slot_config_t slot_cfg; i2s_std_gpio_config_t gpio_cfg; };
#define I2S_CHANNEL_DEFAULT_CONFIG(id, role) {id, role, 6, 240, false}
#define I2S_STD_CLK_DEFAULT_CONFIG(rate) {(uint32_t)(rate), 256}
#define I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(bits, mode) {bits, mode}
int i2s_new_channel(const i2s_chan_config_t *cfg, i2s_chan_handle_t *tx, i2s_chan_handle_t *rx);
int i2s_channel_init_std_mode(i2s_chan_handle_t h, const i2s_std_config_t *cfg);
int i2s_channel_enable(i2s_chan_handle_t h);
int i2s_channel_write(i2s_chan_handle_t h, const void *data, size_t bytes, size_t *written, uint32_t wait);
