#pragma once
#include <math.h>
#include <stdint.h>

// Coin toss sound (rebuilt from the user's MP3, shortened): a flick, a thin ring while the
// coin is in the air, then the landing and ever quicker bounces. Three metal rings, each
// a pair of close tones so they shimmer, struck by the HITS below. The rings go up to
// 11.7 kHz, so it needs a sample rate of 32 kHz.
class CoinSound {
public:
    static constexpr int   LAND_MS = 650;     // first touch of the table, for the animation
    static constexpr float LENGTH  = 1.40f;   // s

    explicit CoinSound(uint32_t rate) : sr(rate)
    {
        static const float FREQ[3] = {5345.0f, 9055.0f, 11690.0f}, SPLIT[3] = {54.0f, 38.0f, 60.0f};
        static const float TAU[3]  = {0.180f, 0.028f, 0.045f};
        for (int i = 0; i < 3; i++) {
            osc[i][0].set(FREQ[i], 0, sr);
            osc[i][1].set(FREQ[i] + SPLIT[i], 1, sr);
            decay[i] = expf(-1.0f / (TAU[i] * sr));
        }
        air_fast  = expf(-1.0f / (0.12f * sr));
        air_slow  = expf(-1.0f / (0.9f * sr));
        click_dec = expf(-1.0f / (0.0022f * sr));
        end_dec   = expf(-1.0f / (0.045f * sr));
    }

    uint32_t length() const { return (uint32_t)(LENGTH * sr); }

    float next()   // one sample, about -1..1
    {
        if (hit < NUM_HITS && k >= (uint32_t)(HITS[hit].ms * sr / 1000)) strike(HITS[hit++]);
        k++;
        if (hit == 1) {   // in the air: the low ring dies fast at first, then hangs on
            fast *= air_fast;
            slow *= air_slow;
            env[0] = fast + slow;
        } else {
            env[0] *= decay[0];
        }
        env[1] *= decay[1];
        env[2] *= decay[2];
        float v = 0;
        for (int i = 0; i < 3; i++) v += env[i] * (0.62f * osc[i][0].next() + 0.38f * osc[i][1].next());
        seed = seed * 1664525u + 1013904223u;
        float n0 = (float)(int32_t)seed / 2147483648.0f;
        v += click * (n0 + n1 + n2 + n3 + n4);   // short soft burst of noise: the contact itself
        n4 = n3;
        n3 = n2;
        n2 = n1;
        n1 = n0;
        click *= click_dec;
        if (k > (uint32_t)(1.20f * sr)) end *= end_dec;
        return v * end * GAIN;
    }

private:
    struct Osc {   // sine without sinf(): y[n] = 2 cos(w) y[n-1] - y[n-2]
        float c, y1, y2;
        void set(float f, float phase, uint32_t rate)
        {
            float w = 2.0f * (float)M_PI * f / rate;
            c = 2.0f * cosf(w);
            y1 = sinf(phase - w);
            y2 = sinf(phase - 2 * w);
        }
        float next() { float y = c * y1 - y2; y2 = y1; y1 = y; return y; }
    };
    struct Hit { uint16_t ms; float ring[3], click; };
    static constexpr int NUM_HITS = 15;
    static constexpr float GAIN = 1.4f;
    static const Hit HITS[NUM_HITS];

    void strike(const Hit &h)
    {
        for (int i = 0; i < 3; i++) if (h.ring[i] > env[i]) env[i] = h.ring[i];
        fast = env[0] * 0.75f;
        slow = env[0] * 0.25f;
        click = h.click * 0.64f;
    }

    uint32_t sr, k = 0, seed = 1;
    int   hit = 0;
    Osc   osc[3][2];
    float env[3] = {}, decay[3];
    float fast = 0, slow = 0, air_fast, air_slow;
    float click = 0, click_dec, n1 = 0, n2 = 0, n3 = 0, n4 = 0, end = 1, end_dec;
};

inline const CoinSound::Hit CoinSound::HITS[CoinSound::NUM_HITS] = {
    {0,       {0.050f, 0.140f, 0.012f}, 0.021f},
    {LAND_MS, {0.170f, 0.270f, 0.100f}, 0.084f},
    {730,     {0.110f, 0.540f, 0.100f}, 0.044f},
    {861,     {0.090f, 0.270f, 0.030f}, 0.033f},
    {940,     {0.050f, 0.110f, 0.020f}, 0.039f},
    {959,     {0.060f, 0.450f, 0.034f}, 0.017f},
    {1008,    {0.036f, 0.043f, 0.030f}, 0.028f},
    {1045,    {0.040f, 0.027f, 0.034f}, 0.016f},
    {1064,    {0.045f, 0.043f, 0.067f}, 0.014f},
    {1085,    {0.048f, 0.018f, 0.046f}, 0.007f},
    {1101,    {0.026f, 0.052f, 0.020f}, 0.005f},
    {1118,    {0.026f, 0.067f, 0.100f}, 0.005f},
    {1139,    {0.036f, 0.030f, 0.046f}, 0.004f},
    {1148,    {0.020f, 0.028f, 0.040f}, 0.006f},
    {1174,    {0.012f, 0.018f, 0.034f}, 0.002f},
};
