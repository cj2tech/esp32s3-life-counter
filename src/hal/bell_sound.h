#pragma once
// Death bell: two slow tolls of a big bell, for a player who is out of the
// game (the user picked this one). Plain C++, no tables: each partial is a
// rotating vector that shrinks a little every sample, so it costs a few
// multiplications instead of sinf() and expf() calls.
#include <math.h>
#include <stdint.h>

class BellSound {
public:
    explicit BellSound(uint32_t rate) : rate_(rate), first_(rate * 7 / 10), second_(rate * 3 / 2) { strike(); }
    uint32_t length() const { return first_ + second_; }   // samples

    float next()   // about -1.2 .. 1.2
    {
        if (k_ == first_ && !again_) { again_ = true; strike(); }
        const uint32_t n = again_ ? second_ : first_;
        const uint32_t fade_in = rate_ / 533, fade_out = rate_ / 10;
        float env = 0;
        if (k_ < n) env = k_ < fade_in ? (float)k_ / fade_in : n - k_ < fade_out ? (float)(n - k_) / fade_out : 1.0f;
        float v = 0;
        for (Partial &p : p_) {
            v += p.s;
            const float s = (p.s * p.c + p.q * p.d);
            p.q = p.q * p.c - p.s * p.d;
            p.s = s;
        }
        k_++;
        return v * env * (1.0f / 3.0f);
    }

private:
    struct Partial { float s, q, c, d; };   // s: the output, q: a quarter turn ahead, c/d: the step
    void strike()
    {
        // pitch (times 220 Hz), loudness, seconds to fade: the low ones ring longest
        static const float P[7][3] = {{0.5f, 0.5f, 0.9f}, {1, 1, 0.7f}, {1.2f, 0.6f, 0.5f}, {1.5f, 0.4f, 0.4f},
                                      {2, 0.7f, 0.35f}, {2.74f, 0.3f, 0.18f}, {3.76f, 0.2f, 0.1f}};
        for (int i = 0; i < 7; i++) {
            const float w = 2.0f * 3.14159265f * 220.0f * P[i][0] / rate_, r = expf(-1.0f / (P[i][2] * rate_));
            p_[i] = {0, P[i][1], r * cosf(w), r * sinf(w)};
        }
        k_ = 0;
    }
    uint32_t rate_, first_, second_, k_ = 0;
    bool     again_ = false;
    Partial  p_[7];
};
