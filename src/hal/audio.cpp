#include "audio.h"
#include <Arduino.h>
#include <math.h>
#include "driver/i2s_std.h"
#include "freertos/queue.h"
#include "board_pins.h"
#include "es8311.h"
#include "coin_sound.h"
#include "bell_sound.h"
#include "phone_sound.h"
#include "esp_bsp.h"

static const char *TAG = "audio";

static constexpr uint32_t SAMPLE_RATE = 32000;   // the coin rings up to 11.7 kHz
static constexpr uint32_t MCLK_MULT   = 384;     // ES8311 coeff table entry used by vendor demo

enum Voice : uint8_t { V_SINE, V_HORN, V_BELL, V_TRI, V_PULSE, V_SAW, V_PLUCK, V_GLASS, V_SWEEP, V_BOX,
                       V_ORGAN, V_GHOST, V_BUBBLE, V_FLUTE, V_WOOD, V_PENCIL, V_CLANK, V_RUMBLE, V_SQUARE,
                       V_COIN,     // the whole coin toss (coin_sound.h), freq and ms unused
                       V_DEATH,    // the two bell tolls (bell_sound.h), freq and ms unused
                       V_CLIP };   // a recorded clip: freq = Clip, ms unused
enum Clip : uint16_t { CLIP_TAP = 1, CLIP_UP, CLIP_DOWN, CLIP_RING, CLIP_BOOT };   // phone_sound.h
struct Note { uint16_t freq; uint16_t ms; uint8_t voice; };   // voice: Voice

static i2s_chan_handle_t s_tx = nullptr;
static es8311_handle_t   s_codec = nullptr;
static QueueHandle_t     s_queue = nullptr;
static volatile int      s_volume = 70;
static volatile uint8_t  s_style = 0;   // theme: picks the voice and tunes of UI sounds

static bool codec_init()
{
    if (bsp_i2c_init() != ESP_OK) return false;
    s_codec = es8311_create(bsp_i2c_get_bus(), ES8311_I2C_ADDR);
    if (!s_codec) { ESP_LOGE(TAG, "ES8311 not found on I2C"); return false; }

    const es8311_clock_config_t clk = {
        .mclk_inverted = false,
        .sclk_inverted = false,
        .mclk_from_mclk_pin = true,
        .mclk_frequency = (int)(SAMPLE_RATE * MCLK_MULT),
        .sample_frequency = (int)SAMPLE_RATE,
    };
    if (es8311_init(s_codec, &clk, ES8311_RESOLUTION_16, ES8311_RESOLUTION_16) != ESP_OK) return false;
    es8311_sample_frequency_config(s_codec, SAMPLE_RATE * MCLK_MULT, SAMPLE_RATE);
    es8311_voice_volume_set(s_codec, s_volume, nullptr);
    return true;
}

static bool i2s_init()
{
    i2s_chan_config_t chan_cfg = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0, I2S_ROLE_MASTER);
    chan_cfg.dma_frame_num = 480;  // twice the default: same buffering time as at 16 kHz
    chan_cfg.dma_desc_num = 8;     // ~120 ms queued: rides out a busy moment without a gap
    chan_cfg.auto_clear = true;   // output silence when we stop writing
    if (i2s_new_channel(&chan_cfg, &s_tx, nullptr) != ESP_OK) return false;

    i2s_std_config_t std_cfg = {
        .clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(SAMPLE_RATE),
        .slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO),
        .gpio_cfg = {
            .mclk = (gpio_num_t)PIN_I2S_MCLK,
            .bclk = (gpio_num_t)PIN_I2S_BCLK,
            .ws   = (gpio_num_t)PIN_I2S_WS,
            .dout = (gpio_num_t)PIN_I2S_DOUT,
            .din  = I2S_GPIO_UNUSED,
            .invert_flags = { .mclk_inv = false, .bclk_inv = false, .ws_inv = false },
        },
    };
    std_cfg.clk_cfg.mclk_multiple = I2S_MCLK_MULTIPLE_384;
    if (i2s_channel_init_std_mode(s_tx, &std_cfg) != ESP_OK) return false;
    return i2s_channel_enable(s_tx) == ESP_OK;
}

static float noise()   // white noise, -1..1
{
    static uint32_t r = 0x1234567;
    r ^= r << 13; r ^= r >> 17; r ^= r << 5;
    return (float)(int32_t)r / 2147483648.0f;
}

static void play_note(const Note &n)
{
    static int16_t buf[256 * 2];                     // 256 stereo frames
    const uint32_t total = (uint32_t)SAMPLE_RATE * n.ms / 1000;
    const uint32_t fade = SAMPLE_RATE / 200;         // 5 ms fade in/out, avoids pops
    const bool held = n.ms >= 250;
    float amp = 6000.0f;   // voices with overtones play a bit quieter
    if (n.voice == V_SINE || n.voice == V_TRI) amp = 9000.0f;
    else if (n.voice == V_PULSE) amp = 5000.0f;
    else if (n.voice == V_SAW) amp = 5500.0f;
    else if (n.voice == V_PLUCK || n.voice == V_BOX) amp = 7500.0f;
    else if (n.voice == V_GLASS || n.voice == V_SWEEP) amp = 7000.0f;
    else if (n.voice == V_SQUARE) amp = 4500.0f;
    else if (n.voice == V_RUMBLE) amp = 6500.0f;
    else if (n.voice == V_GHOST || n.voice == V_BUBBLE || n.voice == V_FLUTE || n.voice == V_WOOD) amp = 8500.0f;
    const bool long_tail = held && (n.voice == V_HORN || n.voice == V_SAW || n.voice == V_SINE || n.voice == V_TRI
                                   || n.voice == V_ORGAN || n.voice == V_GHOST || n.voice == V_FLUTE);
    const uint32_t fade_out = long_tail ? SAMPLE_RATE / 25 : fade;   // held notes: 40 ms tail
    const float w = 2.0f * (float)M_PI * n.freq / SAMPLE_RATE;
    float phase = 0, phase2 = 0;   // phase2: the detuned second saw
    float hiss = 0;                // smoothed noise (flute, pencil, rumble)

    for (uint32_t done = 0; done < total;) {
        uint32_t frames = min<uint32_t>(256, total - done);
        for (uint32_t i = 0; i < frames; i++) {
            uint32_t k = done + i;
            float env = 1.0f;
            if (k < fade) env = (float)k / fade;
            else if (total - k < fade_out) env = (float)(total - k) / fade_out;
            float v = 0;
            if (n.freq && n.voice == V_BELL) {
                // Bell: sine plus its octave, struck then dying away
                float t = (float)k / SAMPLE_RATE;
                phase += w;
                v = (sinf(phase) + 0.4f * sinf(2 * phase)) * expf(-t / (held ? 0.18f : 0.09f));
            } else if (n.freq && n.voice == V_HORN) {
                // Cartoon horn: quick slide up into the note, vibrato once held,
                // sine plus odd harmonics for a brassy buzz.
                float t = (float)k / SAMPLE_RATE;
                float f = 1.0f - 0.06f * expf(-t / 0.012f);
                if (held && t > 0.08f) f *= 1.0f + 0.012f * sinf(2.0f * (float)M_PI * 7.0f * t);
                phase += w * f;
                v = sinf(phase) + 0.35f * sinf(3 * phase) + 0.15f * sinf(5 * phase);
            } else if (n.freq && n.voice == V_TRI) {
                // Triangle: soft, hollow 8-bit home computer tone
                phase += w;
                float x = phase / (2.0f * (float)M_PI);   // 0..1
                v = x < 0.25f ? 4 * x : x < 0.75f ? 2 - 4 * x : 4 * x - 4;
            } else if (n.freq && n.voice == V_PULSE) {
                // 25% pulse wave: chiptune
                phase += w;
                v = phase < 0.5f * (float)M_PI ? 1.0f : -1.0f;
            } else if (n.freq && n.voice == V_SAW) {
                // Synth: two slightly detuned band-limited saws, vibrato when held
                float t = (float)k / SAMPLE_RATE;
                float fm = held && t > 0.1f ? 1.0f + 0.01f * sinf(2.0f * (float)M_PI * 5.0f * t) : 1.0f;
                phase += w * fm;
                phase2 += w * fm * 1.006f;
                if (phase2 > 2.0f * (float)M_PI) phase2 -= 2.0f * (float)M_PI;
                v = 0;
                for (int h = 1; h <= 6; h++) v += (sinf(h * phase) + sinf(h * phase2)) / h;
                v *= 0.35f;
            } else if (n.freq && n.voice == V_PLUCK) {
                // Harp: a few harmonics, plucked then dying away
                float t = (float)k / SAMPLE_RATE;
                phase += w;
                v = (sinf(phase) + 0.5f * sinf(2 * phase) + 0.25f * sinf(3 * phase)) * expf(-t / (held ? 0.35f : 0.12f));
            } else if (n.freq && n.voice == V_GLASS) {
                // Glass: clear tone plus a high off-key partial, ringing out
                float t = (float)k / SAMPLE_RATE;
                phase += w;
                phase2 += w * 2.76f;
                if (phase2 > 2.0f * (float)M_PI) phase2 -= 2.0f * (float)M_PI;
                v = (sinf(phase) + 0.45f * sinf(phase2) * expf(-t / 0.05f)) * expf(-t / (held ? 0.4f : 0.15f));
            } else if (n.freq && n.voice == V_SWEEP) {
                // Smooth sweep: glides up into the note, soft second harmonic
                float t = (float)k / SAMPLE_RATE;
                phase += w * (1.0f - 0.25f * expf(-t / 0.015f));
                v = sinf(phase) + 0.3f * sinf(2 * phase);
            } else if (n.freq && n.voice == V_BOX) {
                // Music box: bright tine, quick decay
                float t = (float)k / SAMPLE_RATE;
                phase += w;
                v = (sinf(phase) + 0.25f * sinf(4 * phase)) * expf(-t / (held ? 0.25f : 0.08f));
            } else if (n.freq && n.voice == V_ORGAN) {
                // Pipe organ: stacked octaves and a fifth, slow to speak
                float t = (float)k / SAMPLE_RATE;
                phase += w;
                v = (sinf(phase) + 0.6f * sinf(2 * phase) + 0.35f * sinf(3 * phase) + 0.3f * sinf(4 * phase) + 0.15f * sinf(8 * phase))
                    * (1 - expf(-t / 0.012f));
            } else if (n.freq && n.voice == V_GHOST) {
                // Ghostly wail: slides up from below, wide slow wobble
                float t = (float)k / SAMPLE_RATE;
                float f = 1.0f - 0.12f * expf(-t / 0.04f);
                if (held) f *= 1.0f + 0.022f * sinf(2.0f * (float)M_PI * 5.5f * t);
                phase += w * f;
                v = sinf(phase) + 0.2f * sinf(2 * phase) + 0.12f * sinf(3 * phase);
            } else if (n.freq && n.voice == V_BUBBLE) {
                // Water drop: a short tone that shoots upward
                float t = (float)k / SAMPLE_RATE;
                phase += w * (0.7f + 9.0f * t);
                v = 1.3f * sinf(phase) * expf(-t / (held ? 0.12f : 0.035f));
            } else if (n.freq && n.voice == V_FLUTE) {
                // Wooden flute: soft tone, a little breath, gentle vibrato
                float t = (float)k / SAMPLE_RATE;
                float f = held && t > 0.12f ? 1.0f + 0.006f * sinf(2.0f * (float)M_PI * 5.0f * t) : 1.0f;
                phase += w * f;
                hiss += 0.25f * (noise() - hiss);
                v = (sinf(phase) + 0.18f * sinf(2 * phase) + 0.08f * sinf(3 * phase) + 0.22f * hiss) * (1 - expf(-t / 0.018f));
            } else if (n.freq && n.voice == V_WOOD) {
                // Wood block: hollow knock
                float t = (float)k / SAMPLE_RATE;
                phase += w;
                v = (sinf(phase) + 0.6f * sinf(w * 2.42f * k) * expf(-t / 0.008f)) * expf(-t / 0.028f) * 1.2f;
            } else if (n.voice == V_PENCIL) {
                // Pencil stroke on paper: grainy noise that swells and stops
                float t = (float)k / total;
                float x = noise();
                hiss += 0.35f * (x - hiss);
                v = 1.6f * (x - hiss) * sinf((float)M_PI * sqrtf(t)) * (0.65f + 0.35f * sinf(2.0f * (float)M_PI * 55.0f * k / SAMPLE_RATE));
            } else if (n.freq && n.voice == V_CLANK) {
                // Struck metal: partials that don't line up, the high ones die first
                float t = (float)k / SAMPLE_RATE, x = w * k;
                const float d = held ? 0.32f : 0.05f;
                v = sinf(x) * expf(-t / d) + 0.7f * sinf(1.51f * x) * expf(-t / (d * 0.7f)) + 0.6f * sinf(2.32f * x) * expf(-t / (d * 0.5f))
                    + 0.4f * sinf(3.87f * x) * expf(-t / (d * 0.25f));
            } else if (n.freq && n.voice == V_RUMBLE) {
                // Eruption: an overdriven low tone with crackling noise, falling away
                float t = (float)k / SAMPLE_RATE;
                phase += w * (1.0f + 0.5f * expf(-t / 0.02f));
                hiss += 0.12f * (noise() - hiss);
                v = sinf(phase) + 0.5f * sinf(2 * phase) + 1.6f * hiss;
                v = 1.4f * tanhf(2.2f * v) * expf(-t / (held ? 0.30f : 0.07f));
            } else if (n.freq && n.voice == V_SQUARE) {
                // Pocket game: plain square wave that fades like the old sound chip, in steps
                float t = (float)k / SAMPLE_RATE;
                phase += w;
                float vol = held ? (float)(15 - min<int>(15, (int)(t / 0.035f))) / 15 : 1.0f;
                v = phase < (float)M_PI ? vol : -vol;
            } else if (n.freq) {
                phase += w;
                v = sinf(phase);
            }
            if (phase > 2.0f * (float)M_PI) phase -= 2.0f * (float)M_PI;
            if (v > 3.5f) v = 3.5f; else if (v < -3.5f) v = -3.5f;   // keep within int16
            int16_t s = (int16_t)(v * amp * env);
            buf[2 * i] = buf[2 * i + 1] = s;
        }
        size_t written;
        i2s_channel_write(s_tx, buf, frames * 4, &written, portMAX_DELAY);
        done += frames;
    }
}

// Long sounds (coin toss, death bell: about 2 s): any newer sound cuts them
// short instead of waiting behind them.
template <class Sound> static void play_long(float amp)
{
    static int16_t buf[256 * 2];
    Sound snd(SAMPLE_RATE);
    const uint32_t total = snd.length();
    for (uint32_t done = 0; done < total; done += 256) {
        const bool cut = uxQueueMessagesWaiting(s_queue) > 0;
        for (int i = 0; i < 256; i++) {
            float v = snd.next() * amp;
            if (cut) v *= (float)(255 - i) / 255;   // 8 ms fade, avoids a pop
            buf[2 * i] = buf[2 * i + 1] = (int16_t)v;
        }
        size_t written;
        i2s_channel_write(s_tx, buf, sizeof(buf), &written, portMAX_DELAY);
        if (cut) return;
    }
}

// Code Rain's phone tones: they carry their own fades, so play them as they are.
static void play_clip(uint16_t clip)
{
    static int16_t buf[256 * 2];
    const int16_t *src;
    uint32_t total;
    switch (clip) {
        case CLIP_TAP:  src = PHONE_TAP;  total = sizeof(PHONE_TAP) / 2;  break;
        case CLIP_UP:   src = PHONE_UP;   total = sizeof(PHONE_UP) / 2;   break;
        case CLIP_DOWN: src = PHONE_DOWN; total = sizeof(PHONE_DOWN) / 2; break;
        case CLIP_RING: src = PHONE_RING; total = sizeof(PHONE_RING) / 2; break;
        case CLIP_BOOT: src = PHONE_BOOT; total = sizeof(PHONE_BOOT) / 2; break;
        default: return;
    }
    for (uint32_t done = 0; done < total;) {
        const uint32_t frames = min<uint32_t>(256, total - done);
        for (uint32_t i = 0; i < frames; i++) buf[2 * i] = buf[2 * i + 1] = src[done + i];
        size_t written;
        i2s_channel_write(s_tx, buf, frames * 4, &written, portMAX_DELAY);
        done += frames;
    }
}

static void audio_task(void *)
{
    Note n;
    for (;;) {
        if (xQueueReceive(s_queue, &n, portMAX_DELAY) != pdTRUE) continue;
        if (n.voice == V_COIN) play_long<CoinSound>(14000.0f);
        else if (n.voice == V_DEATH) play_long<BellSound>(12600.0f);
        else if (n.voice == V_CLIP) play_clip(n.freq);
        else play_note(n);
    }
}

bool audio_init()
{
    pinMode(PIN_AMP_EN, OUTPUT);
    digitalWrite(PIN_AMP_EN, HIGH);          // amp off while the clocks start

    if (!i2s_init()) { ESP_LOGE(TAG, "I2S init failed"); return false; }   // MCLK must run before codec init
    if (!codec_init()) { ESP_LOGE(TAG, "codec init failed"); return false; }

    s_queue = xQueueCreate(24, sizeof(Note));   // longest boot jingle is 10 notes
    // Priority above the LVGL task (4): a heavy redraw (Code Rain's scan lines)
    // used to starve the synth, so sounds stuttered or cut off. The task sleeps
    // while the DMA buffer is full, so the UI still gets the CPU.
    xTaskCreatePinnedToCore(audio_task, "audio", 4096, nullptr, 6, nullptr, 0);
    digitalWrite(PIN_AMP_EN, LOW);           // amp on
    ESP_LOGI(TAG, "audio ready");
    return true;
}

void audio_set_volume(int percent)
{
    s_volume = constrain(percent, 0, 100);
    if (s_codec) es8311_voice_volume_set(s_codec, s_volume, nullptr);
}

int audio_get_volume() { return s_volume; }

void audio_tone(uint16_t freq_hz, uint16_t ms)
{
    if (!s_queue) return;
    Note n{freq_hz, ms, V_SINE};
    xQueueSend(s_queue, &n, 0);
}

static void voiced(uint16_t freq_hz, uint16_t ms, uint8_t voice)
{
    if (!s_queue) return;
    Note n{freq_hz, ms, voice};
    xQueueSend(s_queue, &n, 0);
}
static void horn(uint16_t freq_hz, uint16_t ms) { voiced(freq_hz, ms, V_HORN); }
static void bell(uint16_t freq_hz, uint16_t ms) { voiced(freq_hz, ms, V_BELL); }

void audio_fanfare()   // "da-da-da-DAAA": C5 C5 C5 G5 (the user picked this one)
{
    for (int i = 0; i < 3; i++) { horn(523, 100); audio_tone(0, 40); }
    horn(784, 450);
}

// ---- theme sound sets (the user approved the WAV previews 2026-12-22)
// Order matches the theme enum: Modern, Retro, Arcade, Neon Wave, Fantasy, Code Rain.
struct Tone { uint16_t f, ms; uint8_t v = 0xFF; };   // v: voice for this tone (0xFF = the set's)
struct SoundSet {
    uint8_t voice;
    Tone boot[12], click[2], up[2], down[2], alert[6];   // zero ms ends a list
    uint8_t alert_reps;
};
static const SoundSet SETS[] = {
    {V_SINE,  {{659, 120}, {784, 120}, {1047, 220}}, {{1800, 25}}, {{1320, 25}}, {{740, 25}},
              {{1760, 120}, {0, 90}}, 3},
    {V_TRI,   {{523, 70}, {659, 70}, {784, 70}, {1047, 260}}, {{1200, 20}}, {{1047, 30}}, {{523, 30}},
              {{880, 110}, {660, 110}, {0, 60}}, 3},
    {V_PULSE, {{523, 50}, {784, 50}, {1047, 50}, {1319, 50}, {1568, 50}, {0, 30}, {2093, 160}}, {{2000, 12}},
              {{1047, 15}, {1568, 20}}, {{784, 15}, {523, 20}}, {{1047, 70}, {0, 50}, {1047, 70}, {0, 140}}, 2},
    {V_SAW,   {{220, 110}, {262, 110}, {330, 110}, {440, 520}}, {{900, 20}}, {{1175, 30}}, {{587, 30}},
              {{880, 150}, {0, 80}}, 3},
    {V_PLUCK, {{587, 60}, {659, 60}, {740, 60}, {880, 60}, {988, 60}, {1175, 500}}, {{1568, 40}}, {{1175, 50}},
              {{784, 50}}, {{1319, 160}, {0, 60}}, 3},
    // Code Rain: a phone line. Keypad tones, a ring for the alert, and a boot
    // tune of three tones into a warm chord.
    {V_SINE,  {{CLIP_BOOT, 1220, V_CLIP}}, {{CLIP_TAP, 40, V_CLIP}}, {{CLIP_UP, 50, V_CLIP}}, {{CLIP_DOWN, 50, V_CLIP}},
              {{CLIP_RING, 160, V_CLIP}, {0, 60}}, 3},
    // Glass: crystal tings rising, one long ring
    {V_GLASS, {{1047, 70}, {1319, 70}, {1568, 70}, {1976, 70}, {2637, 500}}, {{3136, 15}}, {{2093, 30}}, {{1568, 30}},
              {{2637, 140}, {0, 70}}, 3},
    // Gradient: smooth gliding notes
    {V_SWEEP, {{392, 90}, {523, 90}, {659, 90}, {784, 90}, {1047, 450}}, {{1400, 18}}, {{1319, 35}}, {{659, 35}},
              {{1175, 130}, {0, 70}}, 3},
    // Bubblegum: twinkly music box
    {V_BOX,   {{1319, 70}, {1568, 70}, {2093, 70}, {2637, 70}, {2093, 70}, {2637, 70}, {3136, 450}}, {{2637, 15}},
              {{2093, 40}}, {{1568, 40}}, {{3136, 90}, {2637, 90}, {0, 120}}, 3},
    // Light: crisp, bright pure tones
    {V_SINE,  {{880, 100}, {1175, 100}, {1760, 220}}, {{2400, 15}}, {{1568, 20}}, {{988, 20}},
              {{2093, 100}, {0, 80}}, 3},
    // Dark: soft, low, muted tones
    {V_TRI,   {{330, 120}, {440, 120}, {659, 300}}, {{900, 15}}, {{784, 25}}, {{440, 25}},
              {{659, 150}, {0, 100}}, 3},
    // Stained Glass: a small church organ
    {V_ORGAN, {{392, 130}, {523, 130}, {659, 130}, {587, 130}, {784, 600}}, {{1047, 30}}, {{784, 45}}, {{523, 45}},
              {{784, 140}, {0, 40}, {1047, 200}, {0, 80}}, 2},
    // Blood Moon: a ghost in a minor key
    {V_GHOST, {{440, 150}, {523, 150}, {659, 150}, {622, 700}}, {{880, 35}}, {{784, 60}}, {{415, 60}},
              {{880, 260}, {831, 260}, {0, 60}}, 2},
    // Deep Sea: bubbles
    {V_BUBBLE, {{420, 70}, {560, 70}, {480, 60}, {700, 70}, {620, 60}, {880, 70}, {0, 30}, {1175, 300}}, {{1300, 30}}, {{1000, 60}},
               {{560, 60}}, {{900, 80}, {1200, 80}, {1500, 80}, {0, 100}}, 3},
    // Old Forest: a wooden flute, and wood blocks for the buttons
    {V_FLUTE, {{587, 140}, {698, 70}, {784, 140}, {880, 70}, {1047, 140}, {880, 550}}, {{900, 45, V_WOOD}}, {{1050, 55, V_WOOD}},
              {{620, 55, V_WOOD}}, {{1175, 120}, {1397, 120}, {0, 90}}, 3},
    // Blueprint: pencil strokes, then a clear bell when the drawing is done
    {V_PENCIL, {{1, 110}, {0, 40}, {1, 110}, {0, 40}, {1, 200}, {0, 50}, {1568, 450, V_BELL}}, {{1, 35}}, {{1, 25}, {1760, 40, V_BELL}},
               {{1, 25}, {1175, 40, V_BELL}}, {{1760, 110, V_BELL}, {1397, 110, V_BELL}, {0, 80}}, 3},
    // Artificer: hammer, gears and ringing metal
    {V_CLANK, {{700, 70}, {900, 50}, {700, 70}, {900, 50}, {1100, 50}, {1300, 50}, {523, 600}}, {{1500, 35}}, {{1250, 55}}, {{700, 55}},
              {{1047, 90}, {1319, 90}, {0, 90}}, 3},
    // Lava: an eruption
    {V_RUMBLE, {{220, 130}, {262, 130}, {330, 130}, {294, 700}}, {{520, 35}}, {{440, 60}}, {{262, 60}},
               {{440, 130}, {330, 130}, {0, 70}}, 3},
    // Handheld: a pocket game
    {V_SQUARE, {{659, 70}, {784, 70}, {988, 70}, {880, 70}, {1319, 480}}, {{1760, 14}}, {{988, 20}, {1319, 25}}, {{988, 20}, {740, 25}},
               {{1319, 60}, {988, 60}, {1319, 60}, {0, 120}}, 2},
};
static constexpr int NUM_SETS = sizeof(SETS) / sizeof(SETS[0]);

void audio_set_style(int theme) { s_style = (theme >= 0 && theme < NUM_SETS) ? theme : 0; }

static void play_list(const Tone *t, int max)
{
    const uint8_t v = SETS[s_style].voice;
    for (int i = 0; i < max && t[i].ms; i++) voiced(t[i].f, t[i].ms, !t[i].f ? V_SINE : t[i].v != 0xFF ? t[i].v : v);
}

void audio_boot()  { play_list(SETS[s_style].boot, 12); }
void audio_click() { play_list(SETS[s_style].click, 2); }
void audio_up()    { play_list(SETS[s_style].up, 2); }
void audio_down()  { play_list(SETS[s_style].down, 2); }
void audio_alert()
{
    for (int r = 0; r < SETS[s_style].alert_reps; r++) play_list(SETS[s_style].alert, 6);
}
void audio_chime() { audio_boot(); }

void audio_coin() { voiced(0, 0, V_COIN); }
void audio_out()  { voiced(0, 0, V_DEATH); }

void audio_treasure()   // bell chimes E5 B4 E5 A5 (the user picked this one)
{
    bell(659, 90);
    bell(494, 90);
    bell(659, 90);
    bell(880, 400);
}
