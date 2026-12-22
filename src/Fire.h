/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 swtdr34mz */
/* A torch's fire as the old games drew it: a small grid, eight colours, a new picture twelve times a second. Heat climbs through the
 * grid in lumps, the flame is where enough of it is: tongues grow, split and break off by themselves. No picture is bent. */
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace dg {
class Fire
{
public:
    int w = 0, h = 0;
    void init(int W, int H, uint32_t seed) { w = W; h = H; s = seed * 7919u; v.assign((size_t)(w * h), 0); at = -1; }
    void run(double t) { const long n = (long)(t * 12); if (n != at) { at = n; draw((float)(n % 86400) / 12.0f); } }
    /* 0: no flame here, 1 .. 7 from dark red to white (x from the left, y from the lowest row up) */
    int band(int x, int y) const
    {
        const int c = v[(size_t)(y * w + x)]; static const int L[7] = {30, 62, 96, 128, 162, 200, 232};
        int b = 0; while (b < 7 && c >= L[b]) ++b; return b;
    }
    static uint32_t colour(int b) { static const uint32_t C[8] = {0, 0xff6e1206, 0xffb02a08, 0xffd8540c, 0xfff08212, 0xfffcb418, 0xffffe050, 0xfffff8d0}; return C[b]; }
    float power = 1;
private:
    std::vector<uint8_t> v; uint32_t s = 1; long at = -1;
    float lump(int x, int y, uint32_t k) const { uint32_t a = ((uint32_t)x * 374761393u) ^ ((uint32_t)y * 668265263u) ^ ((k + s) * 2246822519u); a = (a ^ (a >> 13)) * 1274126177u; return (float)((a ^ (a >> 16)) & 1023) / 1023.0f; }
    float field(float x, float y, uint32_t k) const
    {
        const float fx = std::floor(x), fy = std::floor(y); float a = x - fx, b = y - fy; a = a * a * (3 - 2 * a); b = b * b * (3 - 2 * b); const int i = (int)fx, j = (int)fy;
        const float p = lump(i, j, k), q = lump(i + 1, j, k), r = lump(i, j + 1, k), u = lump(i + 1, j + 1, k); return (p + (q - p) * a) + ((r + (u - r) * a) - (p + (q - p) * a)) * b;
    }
    void draw(float t)
    {
        const float mid = (float)(w - 1) * .5f, tall = .66f + .34f * field(t * 2.6f, 3, 5), lean = (field(t * 1.3f, 9, 6) - .5f) * .55f, S = 16.0f / (float)w;
        for (int y = 0; y < h; ++y) {
            const float up = ((float)y + .5f) / ((float)h * tall * (.6f + .4f * power));
            /* the outline: a round belly over the bowl, then a neck that thins out */
            const float belly = up < .22f ? .80f + .20f * std::sin(up / .22f * 1.5708f) : std::pow(std::max(0.0f, 1 - (up - .22f) / .98f), 1.25f);
            const float side = (lean * up * up + (field((float)y * S * .16f - t * 3.4f, 0, 7) - .5f) * .75f * std::min(1.0f, up * 1.3f)) * mid;
            for (int x = 0; x < w; ++x) {
                const float d = std::fabs((float)x - mid - side) / std::max(.6f, belly * (mid + .5f));
                const float n = field((float)x * S * .34f, (float)y * S * .21f - t * 5.2f, 1) * .65f + field((float)x * S * .72f + 40, (float)y * S * .46f - t * 7.5f, 2) * .35f;
                float e = (1 - d * d) * (1.12f - .62f * up) + (n - .52f) * (.38f + 1.15f * std::min(1.1f, up));
                if (up > 1) e -= (up - 1) * 2.2f;
                v[(size_t)(y * w + x)] = (uint8_t)std::clamp((int)(e * 255), 0, 255);
            }
        }
    }
};
} // namespace dg
