/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 swtdr34mz (GARGOYLE) */
/* The sixteen sound chips as band-limited tables. Each chip's own wave (its pulse, its 4-bit steps, its FM with the
 * hardware's coarse levels, its polynomial counters ...) is worked out once at high resolution, for 8 places of RUNE and
 * 5 depths of BITS, taken apart into harmonics and put together again for every octave without anything above the hearing
 * range: the chip's character stays, the scratch of aliasing never gets in. Bits crushed this way are harmonics of
 * the note itself, so even 1 bit stays in tune. Built once per process, about 21 MB. */
#pragma once
#include "Params.h"
#include <complex>
#include <cstdint>
#include <vector>

namespace gg
{
class ChipTables
{
public:
    static constexpr int NF = 8, NB = 5, NM = 9, TOP = 512, FULL = 4096;
    /* level m holds 512 >> m harmonics in a cycle of size(m) samples (and one more for the interpolation) */
    static constexpr int size(int m) { return std::max(64, FULL >> m); }
    static constexpr int harmonics(int m) { return TOP >> m; }
    const float *at(int chip, int f, int b, int m) const { return data.data() + (size_t)((chip * NF + f) * NB + b) * stride + off[m]; }

    ChipTables()
    {
        for (int m = 0; m < NM; ++m) { off[m] = stride; stride += (size_t)size(m) + 1; }
        data.resize((size_t)(NCHIP * NF * NB) * stride);
        for (int i = 0; i < FULL; ++i) tw[(size_t)i] = std::polar(1.0f, -6.28318530718f * (float)i / FULL);
        std::vector<float> w(FULL), q(FULL);
        std::vector<std::complex<float>> s(FULL), h(FULL);
        for (int c = 0; c < NCHIP; ++c)
            for (int f = 0; f < NF; ++f) {
                wave(c, (float)f / (NF - 1), w);
                float mean = 0, pk = 1e-6f;
                for (float x : w) mean += x;
                mean /= FULL;
                for (auto &x : w) { x -= mean; pk = std::max(pk, std::fabs(x)); }
                for (auto &x : w) x /= pk;
                for (int b = 0; b < NB; ++b) {
                    crush(w, b, q);
                    for (int i = 0; i < FULL; ++i) s[(size_t)i] = q[(size_t)i];
                    fft(s, FULL, false);
                    s[0] = 0;
                    /* smooth: the same wave with its upper harmonics let go; and a loudness everybody shares */
                    double e = 0;
                    for (int k = 1; k <= TOP; ++k) {
                        float g = b == 0 ? 1.0f / (1.0f + std::pow((float)k / 7.0f, 2.2f)) : 1.0f / std::sqrt(1.0f + std::pow((float)k / 70.0f, 2.0f));
                        s[(size_t)k] *= g;
                        const float hz = 110.0f * (float)k, low = hz * hz / (hz * hz + 90.0f * 90.0f), up = 1.0f + .4f * hz * hz / (hz * hz + 1800.0f * 1800.0f);
                        e += std::norm(s[(size_t)k]) * low * low * up * up;
                    }
                    const float gain = (float)(0.36 / std::sqrt(std::max(e * 2.0, 1e-12)));
                    for (int m = 0; m < NM; ++m) {
                        const int n = size(m), nh = harmonics(m);
                        std::fill(h.begin(), h.begin() + n, 0.0f);
                        for (int k = 1; k <= nh; ++k) {          /* (the last ones fade: no ringing edge) */
                            const float t = (float)k / (float)nh, fade = nh < 8 || t < .75f ? 1.0f : .5f + .5f * std::cos(3.14159f * (t - .75f) * 4.0f);
                            h[(size_t)k] = s[(size_t)k] * gain * std::max(fade, .02f);
                            h[(size_t)(n - k)] = std::conj(h[(size_t)k]);
                        }
                        fft(h, n, true);
                        float *o = data.data() + (size_t)((c * NF + f) * NB + b) * stride + off[m];
                        for (int i = 0; i < n; ++i) o[i] = h[(size_t)i].real();
                        o[n] = o[0];
                    }
                }
            }
    }

private:
    std::vector<float> data;
    size_t off[NM] = {}, stride = 0;
    std::complex<float> tw[FULL];

    void fft(std::vector<std::complex<float>> &a, int n, bool inv) const
    {
        for (int i = 1, j = 0; i < n; ++i) {
            int bit = n >> 1;
            for (; j & bit; bit >>= 1) j ^= bit;
            j ^= bit;
            if (i < j) std::swap(a[(size_t)i], a[(size_t)j]);
        }
        for (int len = 2; len <= n; len <<= 1) {
            const int step = FULL / len;
            for (int i = 0; i < n; i += len)
                for (int k = 0; k < len / 2; ++k) {
                    auto t = tw[k * step];
                    if (inv) t = std::conj(t);
                    const auto u = a[(size_t)(i + k)], v = a[(size_t)(i + k + len / 2)] * t;
                    a[(size_t)(i + k)] = u + v;
                    a[(size_t)(i + k + len / 2)] = u - v;
                }
        }
    }
    static void crush(const std::vector<float> &w, int b, std::vector<float> &q)
    {
        if (b <= 1) { q = w; return; }
        const int steps = b == 2 ? 32 : b == 3 ? 24 : 16, hold = FULL / steps;
        const float lv = b == 2 ? 3.5f : b == 3 ? 1.5f : .5f;
        for (int i = 0; i < FULL; ++i) {
            const int j = std::min(FULL - 1, (i * steps / FULL) * hold + hold / 2);
            const float x = std::clamp(w[(size_t)j] * (b == 4 ? 1.0f : 1.15f), -1.0f, 1.0f);
            q[(size_t)i] = b == 4 ? (x >= 0 ? .8f : -.8f) : std::round((x + 1.0f) * lv) / lv - 1.0f;
        }
    }
    static float quant(float x, float levels) { return std::round(x * levels) / levels; }
    static float tri(float p) { p -= std::floor(p); return p < .5f ? 4 * p - 1 : 3 - 4 * p; }

    static void wave(int c, float t, std::vector<float> &w)
    {
        constexpr float TP = 6.28318530718f;
        const int N = FULL;
        auto each = [&](auto fn) { for (int i = 0; i < N; ++i) w[(size_t)i] = fn(((float)i + .5f) / (float)N); };
        auto lerp = [](float a, float b, float x) { return a + (b - a) * x; };
        /* a shift register's bits as a wave */
        auto lfsr = [&](int len, int tapA, int tapB, int n) {
            std::vector<float> v;
            unsigned r = 1;
            for (int i = 0; i < n; ++i) { v.push_back((r & 1) ? 1.0f : -1.0f); const unsigned x = ((r >> tapA) ^ (r >> tapB)) & 1u; r = (r >> 1) | (x << (len - 1)); }
            return v;
        };
        auto play = [&](const std::vector<float> &v, float p) { return v[std::min(v.size() - 1, (size_t)(p * (float)v.size()))]; };
        switch (c) {
        case 0: { const float d = lerp(.5f, .09f, t); each([&](float p) { return p < d ? 1.0f : -1.0f; }); break; }
        case 1: each([&](float p) {                          /* 32 steps of 4 bits */
                const float q = std::floor(p * 32.0f) / 32.0f + 1 / 64.0f, a = std::sin(TP * q), b = .7f * a + .45f * std::sin(TP * 2 * q) + .25f * std::sin(TP * 3 * q),
                            d = .6f * a + .3f * std::sin(TP * 3 * q + .4f) + .35f * std::sin(TP * 5 * q) + .3f * std::sin(TP * 8 * q);
                const float x = t < .5f ? lerp(a, b, t * 2) : lerp(b, d, t * 2 - 1);
                return quant(std::clamp(x * .8f, -1.0f, 1.0f), 7.5f); }); break;
        case 2: { const float d = lerp(.5f, 1 / 16.0f, std::sqrt(t)); each([&](float p) { return (p < d ? 1.0f : -1.0f) + .5f * (std::fmod(p * 2, 1.0f) < .5f ? 1.0f : -1.0f) * (1 - t); }); break; }
        case 3: { const float ix = .15f + 2.6f * t; each([&](float p) {   /* 1 <- 2 <- 3, and a second pair an octave up; 9 bits */
                const float m3 = std::sin(TP * 3 * p), m2 = std::sin(TP * p + ix * .5f * m3), a = std::sin(TP * p + ix * m2), b = std::sin(TP * 2 * p + ix * .6f * std::sin(TP * 7 * p) * t);
                return quant(.75f * a + .3f * b, 128.0f); }); break; }
        case 4: { const float fb = .2f + 1.25f * t; float y1 = 0, y2 = 0;
                for (int r = 0; r < 2; ++r) for (int i = 0; i < N; ++i) { const float p = (float)i / N, m = std::sin(TP * p + fb * .5f * (y1 + y2)); y2 = y1; y1 = m; w[(size_t)i] = quant(std::sin(TP * p + (.4f + 1.5f * t) * m), 128.0f); }
                break; }
        case 5: { const auto v4 = lfsr(4, 0, 1, 15), v5 = lfsr(5, 0, 2, 31); each([&](float p) { const float a = play(v4, p), b = play(v5, p), s = p < .5f ? 1.0f : -1.0f; return t < .5f ? lerp(s, .6f * s + .7f * a, t * 2) : lerp(.6f * s + .7f * a, .5f * s + .8f * b, t * 2 - 1); }); break; }
        case 6: each([&](float p) {                          /* 31 steps: 18 high 13 low, then ever finer divisions */
                const int k = std::min(30, (int)(p * 31)); const float a = k < 18 ? 1.0f : -1.0f, b = (k % 15) < 7 ? 1.0f : -1.0f, d = (k * 7 % 31) < 13 ? 1.0f : -1.0f;
                return t < .5f ? lerp(a, .5f * a + .6f * b, t * 2) : lerp(.5f * a + .6f * b, .5f * a + .3f * b + .6f * d, t * 2 - 1); }); break;
        case 7: { const float r = 1 + std::round(t * 7); each([&](float p) {   /* 16 levels, a logarithmic DAC */
                const float e = .5f + .5f * tri(p * r), l = std::pow(2.0f, (std::floor(e * 15.99f) - 15) / 2.0f); return (l * 2 - .5f) * (p < .5f ? 1.0f : -.6f); }); break; }
        case 8: { const float ix = 3.4f * t; each([&](float p) { return quant(std::sin(TP * p + ix * std::sin(TP * 2 * p) * (1 - .3f * t) + .8f * t * std::sin(TP * 9 * p)), 256.0f); }); break; }
        case 9: each([&](float p) {
                const float s = std::sin(TP * p), hs = s > 0 ? s : 0, as = std::fabs(std::sin(TP * p)) * 2 - 1, dbl = p < .5f ? std::sin(TP * 2 * p) : 0;
                const float a = t < .5f ? lerp(s, hs * 1.5f - .4f, t * 2) : lerp(hs * 1.5f - .4f, .5f * as + .9f * dbl, t * 2 - 1);
                return a + .35f * t * std::sin(TP * 3 * p + 1.8f * t * dbl); }); break;
        case 10: { const int n = 1 + (int)std::round(t * 7); each([&](float p) {   /* a sine as one bit: n pulses in each half */
                const float h = std::fmod(p * 2, 1.0f), s = p < .5f ? 1.0f : -1.0f; if (n == 1) return h > .12f && h < .88f ? s : -s * .0f - 1.0f * (h <= .12f || h >= .88f) * s * .2f;
                const float x = h * (float)n, k = std::floor(x), duty = std::sin(3.14159f * (k + .5f) / (float)n); return std::fabs(x - k - .5f) * 2 < duty ? s : -s * .3f; }); break; }
        case 11: { const float r = 1 + std::round(t * 7); each([&](float p) { const float m = std::fmod(p * r, 1.0f) < .5f ? 1.0f : -1.0f; return quant(tri(p + .25f) * (r > 1 ? m : 1.0f) + .25f * tri(p), 128.0f); }); break; }
        case 12: { const float r = 1.0f + 4.2f * t; each([&](float p) { const float q = std::fmod(p * r, 1.0f); return 1.0f - 2.0f * q; }); break; }
        case 13: { const float g = 1 + 2.6f * t; each([&](float p) { const float q = std::floor(p * 32) / 32 + 1 / 64.0f; float x = tri(q + .25f) * g; x = tri((x + 1) * .25f); return quant(x, 7.5f); }); break; }
        case 14: { const auto v = lfsr(7, 0, 1, 93); each([&](float p) { return play(v, p); }); /* the short loop, 93 steps; RUNE opens it */
                const std::vector<float> u = w;
                const int n = (int)lerp(520, 24, std::sqrt(t));
                double run = 0; for (int i = 0; i < n; ++i) run += u[(size_t)i];
                for (int i = 0; i < N; ++i) { w[(size_t)i] = (float)(run / n); run += u[(size_t)((i + n) % N)] - u[(size_t)i]; }
                each([&, i = 0](float p) mutable { return w[(size_t)i++] + .22f * (1 - .5f * t) * std::sin(TP * p); }); break; }
        default: {                                           /* a sung vowel on 8 bits: five sets of formants, at A2 */
                static const float F[5][3] = {{300, 700, 2300}, {430, 850, 2450}, {700, 1150, 2600}, {520, 1700, 2500}, {300, 2100, 2900}};
                const float x = t * 4; const int a = std::min(3, (int)x); const float u = x - (float)a;
                std::vector<float> am(64), ph(64);
                for (int k = 1; k < 64; ++k) { const float hz = 150.0f * (float)k; float s = 0; for (int f = 0; f < 3; ++f) { const float fc = lerp(F[a][f], F[a + 1][f], u), bw = 90.0f + 60.0f * (float)f, d = (hz - fc) / bw; s += (f == 0 ? 1.0f : f == 1 ? .55f : .16f) / (1 + d * d); }
                    am[(size_t)k] = (s + (k == 1 ? .35f : .015f)) / std::sqrt((float)k); ph[(size_t)k] = 2.4f * (float)(k * k % 11); }
                each([&](float p) { float y = 0; for (int k = 1; k < 48; ++k) y += am[(size_t)k] * std::sin(TP * (float)k * p + ph[(size_t)k]); return quant(y, 40.0f); }); }
        }
    }
};
} // namespace gg
