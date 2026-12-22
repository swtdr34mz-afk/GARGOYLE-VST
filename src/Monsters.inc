    /* ================================================================================ the monsters, cut into limbs ===
     * (a part of Dungeon.h) Every monster is a puppet of rigid parts (head, jaw, wing, sword arm ...) that turn about their joints,
     * eleven pictures a second like a sprite. Each keeps its own time; the music only moves the one whose room it belongs to. */
    struct Joint { float px, py, hold; int n; float x[12], y[12]; };   /* the pivot, how much of the body stays under it, the outline */
    static const std::vector<Joint> &limbs(int room)
    {
        static const std::vector<Joint> L[NROOM] = {
            /* ORC: 1 head, 2 sword arm, 3 shield, 4 left pad, 5 right pad */
            {{85, 66, 9, 8, {54, 118, 118, 103, 98, 72, 67, 54}, {18, 18, 40, 46, 69, 69, 46, 40}},
             {51, 70, 6, 9, {0, 40, 40, 56, 57, 48, 40, 40, 0}, {0, 0, 62, 64, 74, 87, 88, 108, 108}},
             {112, 80, 0, 8, {108, 116, 128, 146, 159, 159, 140, 110}, {80, 66, 59, 59, 78, 108, 126, 118}},
             {60, 56, 4, 6, {40, 64, 64, 60, 46, 40}, {44, 44, 60, 66, 66, 60}},
             {106, 58, 3, 7, {103, 114, 130, 130, 114, 110, 101}, {44, 44, 50, 60, 66, 69, 69}}},
            /* DRAGON: 1 head and neck, 2 jaw, 3 wing, 4 arm, 5 tail */
            {{60, 44, 11, 11, {0, 38, 66, 66, 60, 60, 54, 50, 36, 0, 0}, {0, 0, 0, 24, 33, 50, 50, 52, 46, 60, 0}},
             {47, 49, 4, 8, {14, 30, 38, 50, 50, 40, 32, 14}, {58, 48, 46, 50, 56, 60, 72, 72}},
             {83, 55, 6, 10, {74, 98, 152, 152, 116, 100, 94, 90, 80, 74}, {12, 0, 0, 82, 78, 62, 69, 62, 60, 50}},
             {48, 75, 4, 6, {24, 52, 52, 42, 40, 24}, {70, 70, 84, 92, 101, 101}},
             {109, 104, 6, 6, {109, 140, 140, 124, 109, 109}, {84, 84, 118, 118, 118, 84}}},
            {}, /* SHRINE */
            /* SKELETON: 1 skull, 2 jaw, 3 upper sword arm, 4 forearm and sword, 5 shield arm */
            {{73, 48, 2, 8, {56, 92, 92, 84, 84, 64, 64, 56}, {6, 6, 36, 40, 42, 42, 36, 36}},
             {74, 40, 0, 4, {62, 84, 84, 62}, {42, 42, 48, 48}},
             {53, 50, 5, 6, {47, 57, 57, 52, 44, 44}, {52, 50, 60, 76, 76, 60}},
             {47, 75, 3, 8, {12, 38, 38, 44, 51, 51, 38, 12}, {6, 6, 68, 72, 72, 82, 98, 98}},
             {99, 54, 3, 9, {98, 106, 118, 136, 136, 118, 104, 92, 92}, {54, 56, 54, 62, 100, 114, 112, 98, 70}}},
            {}, {}, {}, {}};
        return L[room];
    }
    static void cut(Art &a, int room)
    {
        const auto &J = limbs(room); a.part.assign(a.mon.p.size(), 0);
        for (int y = 0; y < a.mon.h; ++y) for (int x = 0; x < a.mon.w; ++x) {
            const float u = ((float)x + .5f) / a.k, v = ((float)y + .5f) / a.k;
            for (size_t i = 0; i < J.size(); ++i) {
                const Joint &j = J[i]; bool in = false;
                for (int p = 0, q = j.n - 1; p < j.n; q = p++) if ((j.y[p] > v) != (j.y[q] > v) && u < (j.x[q] - j.x[p]) * (v - j.y[p]) / (j.y[q] - j.y[p]) + j.x[p]) in = !in;
                if (in) a.part[(size_t)(y * a.mon.w + x)] = (u8)(i + 1);
            }
        }
    }
    struct Turn { float a = 0, dx = 0, dy = 0, sx = 1, sy = 1; };
    /* limb i (1 ..) over what is there */
    static void limb(const Art &a, int room, int i, const Turn &t, std::vector<u32> &out)
    {
        const Joint &j = limbs(room)[(size_t)(i - 1)]; const int w = a.mon.w, h = a.mon.h; const float k = 1 / a.k, c = std::cos(-t.a), s = std::sin(-t.a);
        float r = 0; for (int p = 0; p < j.n; ++p) r = std::max(r, std::hypot(j.x[p] - j.px, j.y[p] - j.py)); r = (r + 2) * std::max(1.0f, std::max(t.sx, t.sy));
        for (int y = std::max(0, (int)((j.py + t.dy - r) * a.k)); y < std::min(h, (int)((j.py + t.dy + r) * a.k) + 1); ++y) for (int x = std::max(0, (int)((j.px + t.dx - r) * a.k)); x < std::min(w, (int)((j.px + t.dx + r) * a.k) + 1); ++x) {
            const float X = ((float)x + .5f) * k - j.px - t.dx, Y = ((float)y + .5f) * k - j.py - t.dy;
            const int u = (int)std::floor((j.px + (c * X - s * Y) / t.sx) * a.k), v = (int)std::floor((j.py + (s * X + c * Y) / t.sy) * a.k);
            if (u < 0 || v < 0 || u >= w || v >= h) continue; const size_t o = (size_t)(v * w + u); if (a.part[o] != i) continue;
            const u32 p = a.mon.p[o]; if (p >> 24 > 127) out[(size_t)(y * w + x)] = p;
        }
    }
    /* limb i hangs on limb j's turn */
    static Turn hang(int room, int i, int j, const Turn &t, float own)
    {
        const Joint &I = limbs(room)[(size_t)(i - 1)], &J = limbs(room)[(size_t)(j - 1)]; const float x = I.px - J.px, y = I.py - J.py, c = std::cos(t.a), s = std::sin(t.a);
        return {t.a + own, t.dx + c * x - s * y - x, t.dy + s * x + c * y - y, 1, 1};
    }
    static float ease(float x) { x = fl(x); return x * x * (3 - 2 * x); }
    /* something it does now and then: once in every `every` seconds, `dur` long, at a moment of its own; 0 .. 1 while it happens, else -1 */
    static float now(float T, float every, float dur, int k) { const float n = std::floor(T / every), at = n * every + hash((int)n * 13 + k) * (every - dur), p = (T - at) / dur; return p >= 0 && p < 1 ? p : -1; }
    static float hump(float p, float in, float outAt) { return p < 0 ? 0 : p < in ? ease(p / in) : p > outAt ? ease((1 - p) / (1 - outAt)) : 1; }
    static float clockOf(const State &s) { return std::floor((float)std::fmod(s.t, 3600.0) * 11) / 11; }
    static float breathOfFire(const State &s) { const float p = now(clockOf(s), 9.5f, 3.0f, 3); return std::max(p > .30f ? hump((p - .30f) / .70f, .12f, .75f) : 0.0f, s.poke); }
    /* a slow wandering value, 0 .. 1: rests, then goes to another place */
    static float glance(float T, float every, int k) { const float n = std::floor(T / every); const float a = hash((int)n * 7 + k), b = hash((int)n * 7 + 7 + k); return a + (b - a) * ease((T / every - n) * 5); }

    void pose(int room, const Art &a, const State &s, std::vector<u32> &out, int chest)
    {
        const int w = a.mon.w, h = a.mon.h; out.assign((size_t)(w * h), 0); const float k = 1 / a.k, T = clockOf(s), T2 = (float)std::fmod(s.t, 3600.0), P = s.poke;
        const bool blink = now(T, 4.3f, .24f, room * 7 + 1) >= 0;
        /* the body: every pixel asks where it comes from */
        const auto body = [&](auto place) {
            const auto &J = limbs(room);
            for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) {
                float u = ((float)x + .5f) * k, v = ((float)y + .5f) * k; place(u, v);
                const int iu = (int)std::floor(u * a.k), iv = (int)std::floor(v * a.k); if (iu < 0 || iv < 0 || iu >= w || iv >= h) continue;
                const size_t o = (size_t)(iv * w + iu); if (const int id = a.part[o]) { const Joint &j = J[(size_t)(id - 1)]; if (std::hypot(u - j.px, v - j.py) > j.hold) continue; }
                out[(size_t)(y * w + x)] = a.mon.p[o];
            }
        };
        const auto still = [](float &, float &) {};
        const auto swell = [](float &u, float &v, float cx, float cy, float r, float by) { const float d = std::hypot(u - cx, v - cy) / r; if (d < 1) { const float f = 1 - by * (1 - d * d); u = cx + (u - cx) * f; v = cy + (v - cy) * f; } };
        /* a square dot on the monster */
        const auto dot = [&](float u, float v, float r, u32 c) { for (int y = std::max(0, (int)((v - r) * a.k)); y < std::min(h, (int)std::ceil((v + r) * a.k)); ++y) for (int x = std::max(0, (int)((u - r) * a.k)); x < std::min(w, (int)std::ceil((u + r) * a.k)); ++x) { u32 &q = out[(size_t)(y * w + x)]; if (q >> 24 > 127) q = c; } };
        const auto lid = [&](float x0, float y0, float x1, float y1, u32 c) { for (int y = std::max(0, (int)(y0 * a.k)); y <= std::min(h - 1, (int)(y1 * a.k)); ++y) for (int x = std::max(0, (int)(x0 * a.k)); x <= std::min(w - 1, (int)(x1 * a.k)); ++x) if (out[(size_t)(y * w + x)] >> 24 > 127) out[(size_t)(y * w + x)] = c; };
        const auto light = [](u32 c, int e) { return 0xff000000u | (u32)cl((int)(c >> 16 & 255) + e) << 16 | (u32)cl((int)(c >> 8 & 255) + e) << 8 | (u32)cl((int)(c & 255) + e * 3 / 4); };

        switch (room) {
        case ORC: {   /* stands guard: breathes, and every few seconds tightens his muscles */
            const float b = .5f - .5f * std::cos(T * 1.75f), f = std::max(hump(now(T, 7.5f, 2.2f, 11), .18f, .78f), P), tr = f > .9f ? (std::fmod(T * 11, 2.0f) < 1 ? .5f : -.5f) : 0, up = std::round(b * 2) + f;
            body([&](float &u, float &v) { if (v < 92 && v > 60) v += up * (92 - v) / 32; swell(u, v, 83, 74, 27, .05f * b + .10f * f); swell(u, v, 49, 70, 10, .22f * f); swell(u, v, 58, 109, 15, .12f * f); swell(u, v, 107, 122, 10, .12f * f); });
            limb(a, room, 5, {.05f * f, tr, -up * 1.1f, 1 + .16f * f, 1 + .16f * f}, out);
            limb(a, room, 3, {-.05f * f, -3 * f + tr, -up * .8f - 1.5f * f, 1, 1}, out);
            limb(a, room, 2, {-.16f * f + .015f * b, tr, -up * .7f, 1, 1}, out);
            limb(a, room, 4, {-.06f * f, tr, -up * 1.1f, 1 + .12f * f, 1 + .12f * f}, out);
            const float hy = -std::round(b * 1.5f) + 2 * f; limb(a, room, 1, {0, tr, hy, 1, 1}, out);
            if (blink && f < .1f) { lid(72, 38 + hy, 80, 43 + hy, 0xff3f7a1a); lid(89, 38 + hy, 97, 43 + hy, 0xff3f7a1a); }
            break; }
        case DRAGON: {   /* the head goes up and down, the wing beats, and now and then it spits fire */
            const float p = now(T, 9.5f, 3.0f, 3), draw = p >= 0 && p < .34f ? hump(p / .34f, .5f, .8f) : 0, fire = breathOfFire(s);
            const float nod = .10f * std::sin(T * 1.05f) + .05f * std::sin(T * .47f + 1) + .17f * draw - .09f * fire, hy = 1.5f * std::sin(T * 1.05f + .5f) - 3 * draw + 1.5f * fire;
            const float q = now(T, 5.2f, 2.1f, 5), beat = q >= 0 ? std::fabs(std::sin(q * 9.4248f)) * hump(q, .1f, .85f) : 0, lazy = .5f + .5f * std::sin(T * 1.25f), rise = -2 * beat, br = .5f + .5f * std::sin(T * 1.5f);
            limb(a, room, 5, {.13f * std::sin(T * .9f) + .05f * std::sin(T * 2.1f), 0, rise * .3f, 1, 1}, out);
            limb(a, room, 3, {.06f * lazy - .20f * beat, 0, rise, 1 - .05f * beat, 1 - .10f * lazy - .62f * beat}, out);
            body([&](float &u, float &v) { v -= rise * std::clamp((105 - v) / 50, 0.0f, 1.0f); swell(u, v, 58, 70, 16, .07f * br + .16f * draw); });
            limb(a, room, 4, {.10f * std::sin(T * 1.3f + 2), 0, rise, 1, 1}, out);
            const Turn head{nod, 0, hy + rise, 1, 1};
            limb(a, room, 2, hang(room, 2, 1, head, -.05f + .06f * std::sin(T * .8f) - .26f * std::max(fire, draw * .5f)), out);
            limb(a, room, 1, head, out);
            break; }
        case SHRINE:   /* light turns in the ball, the stand is stone */
            body(still);
            for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) {
                const float u = ((float)x + .5f) * k - 46, v = ((float)y + .5f) * k - 35, d = std::hypot(u, v); if (d > 19) continue; u32 &c = out[(size_t)(y * w + x)]; if (c >> 24 < 128) continue;
                const float an = std::atan2(v, u) + d * .20f, g = std::sin(an * 2 - T * 1.5f) * .6f + std::sin(an * 3 + T * .9f + d * .3f) * .4f; const int e = g > .55f ? 46 : g > .2f ? 20 : g < -.5f ? -24 : 0; if (e) c = light(c, e);
            }
            break;
        case SKELETON: {   /* loose in its joints; the GROOVE swings its sword */
            const float hit = std::max(s.actThump, P), lift = hump(now(T, 6.5f, 1.7f, 21), .35f, .6f), cha = now(T, 5.1f, 1.1f, 23) >= 0 && std::fmod(T * 11, 2.0f) < 1 ? 2.0f : 0.0f, tilt = (glance(T, 2.3f, 3) - .5f) * .30f;
            const float bx = std::round(1.3f * std::sin(T * 1.1f)), by = std::round(.8f + .8f * std::sin(T * 2.2f)) + 2 * hit;
            body([&](float &u, float &v) { const float g = v < 104 ? 1 : v < 122 ? (122 - v) / 18 : 0; u -= bx * g; v -= by * g; });
            limb(a, room, 5, {-.05f * std::sin(T * 1.1f + 1) + .20f * s.actTick - .10f * lift, bx - 2 * s.actTick, by - 3 * s.actTick, 1, 1}, out);
            const Turn arm{.05f * std::sin(T * 1.1f) - .20f * lift + .24f * hit, bx, by, 1, 1};
            limb(a, room, 3, arm, out); limb(a, room, 4, hang(room, 4, 3, arm, .05f * std::sin(T * .7f) + .34f * lift - .62f * hit), out);
            limb(a, room, 2, {0, bx + tilt * 3, by + cha + 2 * hit, 1, 1}, out); limb(a, room, 1, {tilt, bx, by - (cha > 0 ? .8f : 0), 1, 1}, out);
            break; }
        case SLIME: {   /* heavy and wet: it sinks and rises on its foot, lumps slide down inside it, drops run, bubbles burst */
            const float sq = .5f + .5f * std::sin(T * .85f), sy = 1.02f - .075f * sq * sq - .12f * P + .03f * s.high; float amt[3], at[3];
            for (int i = 0; i < 3; ++i) { const float per = 4.2f + 1.3f * (float)i, z = std::fmod(T + 1.7f * (float)i, per) / per; at[i] = 6 + 96 * z * z * (.6f + .4f * z); amt[i] = std::sin(3.1416f * z) * (.075f + .02f * (float)i); }
            body([&](float &u, float &v) {
                const float V = 100 - (100 - v) / sy, q = std::clamp((100 - V) / 95, 0.0f, 1.0f); float wide = 1 + (1 / sy - 1) * (.35f + 1.1f * (1 - q));
                for (int i = 0; i < 3; ++i) { const float z = (V - at[i]) / 11; wide += amt[i] * std::exp(-z * z) * ((u < 80) == (i != 1) ? 1.0f : .25f); }
                u = 80 + (u - 80) / wide; v = V;
            });
            static const float D[5][5] = {{64, 24, 34, 82, 1.0f}, {96, 22, 126, 84, 1.3f}, {66, 58, 50, 96, .8f}, {97, 60, 116, 94, 1.1f}, {78, 10, 60, 60, 1.6f}};
            for (int i = 0; i < 5; ++i) {                 /* drops: swell, let go, run along the folds with a wet trail */
                const float z = std::fmod(T / (3.4f * D[i][4]) + hash(i), 1.0f), e = z < .25f ? 0 : (z - .25f) / .75f, g = e * e * .7f + e * .3f, x = D[i][0] + (D[i][2] - D[i][0]) * std::pow(g, 1.35f), y = 100 - (100 - (D[i][1] + (D[i][3] - D[i][1]) * g)) * sy, r = z < .25f ? .8f + 5 * z : 2.0f;
                if (e > .97f) { dot(x - 5, y + 1, 1, 0xffb8f040); dot(x + 5, y + 1, 1, 0xffb8f040); continue; }
                for (int j = 1; j < 5; ++j) if (e > .04f * (float)j) dot(x + (float)j * .4f * (i & 1 ? -1.0f : 1.0f), y - 2.2f * (float)j, 1.2f, 0xff2f9a14);
                dot(x, y, r + .8f, 0xff1e6a0c); dot(x, y, r, 0xff8ee020); dot(x - .6f, y - .8f, .8f, 0xfff4ffb0);
            }
            for (int i = 0; i < 4; ++i) {                 /* bubbles */
                const float per = 2.6f + .9f * (float)i, t0 = T / per + hash(i + 30), n = std::floor(t0), z = t0 - n, x = 44 + 74 * hash((int)n * 7 + i), y = 100 - (100 - (72 + 20 * hash((int)n * 5 + i))) * sy;
                if (z < .62f) { const float r = 1 + 6 * z; const int R = (int)std::ceil(r); for (int j = -R; j <= R; ++j) for (int q = -R; q <= R; ++q) { const float d = std::hypot((float)q, (float)j); if (d <= r) dot(x + (float)q, y + (float)j, .55f, d > r - 1.1f ? 0xffa8ec30 : 0xff3aa018); } dot(x - r * .4f, y - r * .4f, .9f, 0xfff8ffc8); }
                else if (z < .74f) for (int q = 0; q < 6; ++q) { const float an = (float)q * 1.047f + .4f, r = 4 + (z - .62f) * 45; dot(x + std::cos(an) * r, y + std::sin(an) * r * .8f - 1, .9f, 0xffd0ff60); }
            }
            break; }
        case BEHOLDER: {   /* its eyes on stalks drift, the great eye looks about, or at the mouse */
            const float lx = std::clamp(s.mx * .7f + (glance(T, 2.1f, 1) - .5f) * 1.3f, -1.0f, 1.0f), ly = std::clamp(s.my * .7f + glance(T, 2.1f, 90) - .5f, -1.0f, 1.0f), jaw = .22f * s.level;
            body([&](float &u, float &v) {
                const float dx = u - 72, dy = v - 78, d = std::hypot(dx, dy);
                if (d > 42) { const float g = std::min(1.0f, (d - 42) / 26), an = std::atan2(dy, dx); u += std::sin(T2 * 1.1f + an * 2) * 2.6f * g; v += std::cos(T2 * .9f + an * 2 + 1) * 2.2f * g; return; }
                const float e = std::hypot(u - 72, v - 74); if (e < 21) { const float g = std::min(1.0f, (1 - e / 21) * 2); u -= lx * 7 * g; v -= ly * 5 * g; }
                if (v > 90) v = 90 + (v - 90) / (1 + jaw);
            });
            if (blink || P > .5f) for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) { const float u = ((float)x + .5f) * k - 72, v = ((float)y + .5f) * k - 70, d = std::hypot(u, v); if (d < 19) out[(size_t)(y * w + x)] = std::fabs(v - 1) < 1.3f ? 0xff180a2c : v < 0 ? (d > 16 ? 0xff4a2c86 : 0xff7a50b8) : 0xff5a3a98; }
            break; }
        case TREASURE: {   /* the chest stands still; the gold glitters, colours running through it as in the old palettes */
            body(still); if (chest < 0) break; const float rate = s.val[gg::SIGIL] > .01f ? 1.6f : 1.0f;
            for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) {
                u32 &c = out[(size_t)(y * w + x)]; const int r = (int)(c >> 16 & 255), g = (int)(c >> 8 & 255), b = (int)(c & 255); if (c >> 24 < 128 || r < 140 || g < 80 || b > 150) continue;
                const float u = ((float)x + .5f) * k, v = ((float)y + .5f) * k; const int cx = (int)(u / 3), cy = (int)(v / 3);
                const float run = std::sin((u * .55f + v) * .085f - T * 1.7f * rate), tw = std::sin(T * (1.5f + 3 * hash(cx * 71 + cy * 13)) + 6.28f * hash(cx * 7 + cy * 131));
                int e = run > .93f ? 60 : run > .80f ? 28 : 0; if (v > 24 && v < 56 && u > 44 && u < 132) e += tw > .90f ? 80 : tw > .6f ? 26 : tw < -.7f ? -34 : 0; if (e) c = light(c, e);
            }
            break; }
        case OCTOPUS: {   /* the arms curl from the root to the tip, each in its own time; the head only breathes */
            const float hb = std::round(1.2f * std::sin(T * 1.2f));
            body([&](float &u, float &v) {
                if (v < 82 && (u < 40 || u > 96)) {       /* the two raised arms: the root sways, the bend runs outwards, the tip rolls in and out */
                    const bool L = u < 68; const float bx = L ? 42.0f : 94.0f, by = 74, d = std::hypot(u - bx, v - by), sg = L ? 1.0f : -1.0f, g = std::clamp((L ? 41 - u : u - 95) / 12, 0.0f, 1.0f), ph = T2 * (L ? 1.55f : 1.27f) + (L ? 0.0f : 2.1f);
                    const float a1 = (.13f * std::sin(ph) + .12f * std::sin(ph - d * .055f) + .30f * P) * g * std::min(1.0f, d / 24) * sg, x = u - bx, y = v - by; u = bx + x + a1 * y; v = by + y - a1 * x;
                    const float tx = L ? 18.0f : 117.0f, r = std::hypot(u - tx, v - 43); if (r < 24) { const float a2 = .5f * std::sin(ph * 1.3f + 1) * (1 - r / 24) * sg, X = u - tx, Y = v - 43; u = tx + X * std::cos(a2) - Y * std::sin(a2); v = 43 + X * std::sin(a2) + Y * std::cos(a2); }
                } else if (v > 74) {                      /* the four in the water */
                    static const float C[4] = {36, 58, 77, 100}; const float g = std::min(1.0f, (v - 74) / 30); float m = 0, ws = 0;
                    for (int i = 0; i < 4; ++i) { const float z = (u - C[i]) / 11, q = std::exp(-z * z) + 1e-4f; m += q * std::sin(T2 * (1.1f + .23f * (float)i) + 1.9f * (float)i - g * 1.6f); ws += q; }
                    v += std::sin(T2 * 1.3f + u * .08f) * 2 * g; u += m / ws * 6.5f * g;
                } else v += hb;
            });
            if (blink) { lid(46, 32 - hb, 61, 48 - hb, 0xff2c7a10); lid(74, 32 - hb, 88, 48 - hb, 0xff2c7a10); }
            break; }
        }
    }
