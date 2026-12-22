/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 swtdr34mz (GARGOYLE) */
/* The dungeon, drawn pixel by pixel into one picture of 1280 x 800. No JUCE in here.
 * A room is a painted picture read as a box in one-point perspective: walls, floor and ceiling have a place in space, so the
 * camera can look around and walk through the door into the next room. Each torch lights the walls by itself (distance, the
 * stones' relief), the monster's own light comes on top, the floor mirrors a little of it all. Where a pixel comes from is
 * worked out once and kept until the camera moves; a frame then is a look-up and three lights, about a millisecond.
 * The monsters are puppets: parts of the picture turn about their joints. */
#pragma once
#include "../dsp/Params.h"
#include <array>
#include <cstdint>
#include <cstring>
#include <vector>

namespace dg
{
using u8 = uint8_t; using u32 = uint32_t;
struct Tex { int w = 0, h = 0; std::vector<u32> p; bool ok() const { return w > 0; } u32 at(int x, int y) const { return p[(size_t)(y * w + x)]; } };

enum { ORC, DRAGON, SHRINE, SKELETON, SLIME, BEHOLDER, TREASURE, OCTOPUS, NROOM };
struct Room { const char *place, *what; int first; float cr, cg, cb; };   /* first: its four knobs; c: the light of what lives there */
inline const Room ROOMS[NROOM] = {
    {"ORC CHAMBER", "CHIPS", gg::RUNE, .30f, .75f, .25f}, {"DRAGON'S LAIR", "HALL", gg::HALL, 1.0f, .30f, .08f}, {"ANCIENT SHRINE", "ECHO", gg::ECHO, .25f, .60f, 1.2f}, {"SKELETON HALL", "GROOVE", gg::STYLE, .55f, .55f, .45f},
    {"SLIME PIT", "FILTER", gg::TORCH, .30f, 1.0f, .12f}, {"BEHOLDER ROOM", "MOTION", gg::CREEP, .65f, .28f, 1.1f}, {"TREASURE VAULT", "SPELL", gg::SIGIL, 1.1f, .78f, .22f}, {"OCTOPUS POOL", "BASS", gg::DEPTHS, .15f, .65f, 1.0f}};
struct Geo { const char *name; int d[4], m[4], foot; };
inline const Geo GEO[NROOM] = {
#include "Geo.inc"
};
#include "Fonts.inc"
inline const char *const OMEN_NAME[4] = {"OMEN I", "OMEN II", "OMEN III", "OMEN IV"};
inline const float OMEN_RGB[4][3] = {{1.0f, .42f, 1.25f}, {.40f, 1.2f, .55f}, {1.3f, .85f, .30f}, {.45f, .85f, 1.35f}};
enum View { MAIN, ROOMV, MODUL, SNAPS };

struct Flame { float x, y, rx, ry; };
struct Art {                                   /* one room at one size */
    Tex bg, mon; float vx, vy, hw, ht, hb, foot, mx, my, zm, zl, zr, gap, k;
    std::vector<Flame> fl;
    std::vector<u8> L[3];                      /* torch left, torch right, the monster's light; 128 = 1 */
    std::vector<u32> work;
};

struct State {                                 /* what a frame is drawn from */
    double t = 0;
    float val[gg::NP] = {};
    float level = 0, low = 0, high = 0, ghost = 0, arp = 0, duck = 0, gate = 0, omen[4] = {};
    float actNote = 0, actThump = 0, actTick = 0;  /* 1 at the event, falling */
    float spec[20] = {};
    float mx = 0, my = 0;                      /* the mouse, -1 .. 1 */
    View view = MAIN; int room = 0, omenSel = 0;
    int walkTo = -1; float walk = 0;
    float splash = 0;                          /* > 0: the title picture, 1 .. 0 */
    int hot = -1;                              /* the knob under the hand */
    int hotButton = -1;
    bool snapHas[8] = {}; int snapNow = -1; std::string snapName[8];
    std::string preset;
    bool still = false;
};

class Dungeon
{
public:
    static constexpr int W = 1280, H = 800;
    struct R { int x, y, w, h; bool has(float a, float b) const { return a >= x && b >= y && a < x + w && b < y + h; } };
    std::vector<u32> px = std::vector<u32>((size_t)(W * H));      /* the picture, 0xffRRGGBB */

    /* the pictures by name; called once */
    template <class Load> void load(Load get)
    {
        main = get("main"); splash = get("splash"); knobS = get("knob"); knobB = get("knob_big"); embS = get("emblem"); embB = get("emblem_big"); orb = get("orbbig"); tag = get("tag");
        f[0] = get("font_small"); f[1] = get("font_mid"); f[2] = get("font_big"); f[3] = get("font_name");
        for (int i = 0; i < NROOM; ++i) { Tex b = get(GEO[i].name), m = get((std::string("m_") + GEO[i].name).c_str()); build(full[i], b, m, i, 1.0f); build(small[i], b, m, i, .66f); }
        panel.resize((size_t)(W * H)); lit.resize((size_t)(W * 216));
        for (int y = 0; y < 216; ++y) for (int x = 0; x < W; ++x) { const float a = std::hypot((float)(x - 58), (float)(y - 92)), b = std::hypot((float)(x - 1220), (float)(y - 92)); lit[(size_t)(y * W + x)] = {(u8)(110 * std::exp(-a / 95)), (u8)(110 * std::exp(-b / 95))}; }
        dirty = true;
    }

    /* ----------------------------------------------------------------------------------------------- where things are --- */
    static R cell(int i) { return {157 + (i % 4) * 248, 172 + (i / 4) * 289, 244, 288}; }
    static R picture(int i) { const R c = cell(i); return {c.x + 12, c.y + 38, 225, 142}; }
    static R knobArea(int i, int k) { const R c = cell(i); return {c.x + 11 + k * 57, c.y + 186, 56, 90}; }
    static R roomPicture() { return {169, 210, 968, 398}; }
    static R roomKnob(int k) { return {180 + k * 240, 616, 226, 122}; }
    static R nav(int i) { static const int Y[6] = {221, 268, 315, 359, 400, 442}, H[6] = {41, 39, 36, 35, 35, 31}; return {16, Y[i], 118, H[i]}; }   /* the painted frames */
    static int navMid(int i) { static const int M[6] = {244, 285, 328, 371, 413, 455}; return M[i]; }
    static R master() { return {18, 512, 116, 172}; }
    static R wrath() { return {1164, 218, 106, 214}; }
    static R dice() { return {1166, 441, 98, 38}; }
    static R mode() { return {1164, 508, 102, 38}; }
    static R tempo() { return {1164, 548, 102, 34}; }
    static R split() { return {1164, 582, 102, 34}; }
    static R bar(int i) { static const R B[4] = {{170, 757, 232, 34}, {410, 757, 232, 34}, {650, 757, 246, 34}, {904, 757, 232, 34}}; return B[i]; }   /* preset, chip A, QUEST, chip B */
    static R arrow(int s) { return s < 0 ? R{169, 380, 44, 60} : R{1093, 380, 44, 60}; }

    void touch() { dirty = true; }
    bool all = true;                           /* the whole picture changed in the last frame (else: header, pictures, right side) */

    void frame(const State &s)
    {
        ++frames;
        if (s.splash > 0) { title(s); all = wasTitle = true; return; }
        all = changed(s) || dirty || wasTitle; dirty = wasTitle = false;
        if (all) { drawPanel(s); std::memcpy(px.data(), panel.data(), px.size() * 4); }
        else for (int y = 232; y < 748; ++y) std::memcpy(&px[(size_t)(y * W + 1165)], &panel[(size_t)(y * W + 1165)], 105 * 4);
        header(s);
        const auto turnOf = [&](int i) { return all || ((i + i / 4 + frames) & 1); };
        if (s.view == MAIN) { for (int i = 0; i < NROOM; ++i) if (turnOf(i)) thumb(i, i, picture(i), s, nullptr); }
        else if (s.view == MODUL) {
            for (int i = 4; i < 8; ++i) { const R r = picture(i); for (int y = 0; y < r.h; ++y) std::memcpy(&px[(size_t)((r.y + y) * W + r.x)], &panel[(size_t)((r.y + y) * W + r.x)], (size_t)r.w * 4); }
            for (int i = 0; i < 4; ++i) if (turnOf(i)) thumb(8 + i, SHRINE, picture(i), s, OMEN_RGB[i], s.omen[i]);
            scopes(s);
        }
        else if (s.view == SNAPS) { for (int i = 0; i < 8; ++i) if (turnOf(i)) thumb(12 + i, TREASURE, picture(i), s, nullptr, 0, s.snapHas[i] ? 1 : -1); }
        else big(s);
        side(s);
    }

private:
    Tex main, splash, knobS, knobB, embS, embB, orb, tag, f[4];
    Art full[NROOM], small[NROOM];
    std::vector<u32> panel;
    struct Two { u8 a, b; }; std::vector<Two> lit;
    bool dirty = true, wasTitle = false;
    State last;
    int frames = 0;
    struct Map {                               /* where each pixel of a view comes from */
        int w = 0, h = 0, room = -1; float sx = 9, sy = 9; std::vector<u32> idx, ref; std::vector<u8> shade, rs, fog;
    };
    Map maps[20], bigMap;
    std::vector<u32> sprite[20]; int spriteAt[20] = {};
    std::vector<u32> bigBuf, bigSprite;
    float scope[4][225] = {}; int scopeW = 0;

    static int cl(int v) { return v < 0 ? 0 : v > 255 ? 255 : v; }
    static float fl(float v) { return v < 0 ? 0 : v > 1 ? 1 : v; }
    static float hash(int a) { unsigned x = (unsigned)a * 2654435761u; x ^= x >> 15; x *= 2246822519u; x ^= x >> 13; return (float)(x & 0xffff) / 65535.0f; }
    static float noise(float x) { const int i = (int)std::floor(x); float u = x - (float)i; u = u * u * (3 - 2 * u); return hash(i) + (hash(i + 1) - hash(i)) * u; }
    /* a torch: its own restless light */
    static float flick(double t, int k) { const float a = (float)std::fmod(t, 1000.0) * 7.0f + (float)k * 137.3f; return .80f + .34f * (noise(a) * .6f + noise(a * 2.3f + 9) * .4f) - .16f * (noise(a * .31f + 50) > .82f ? 1.0f : 0.0f) * noise(a * 3); }

    static Tex scaled(const Tex &s, float k)
    {
        if (k == 1) return s;
        Tex d; d.w = (int)std::lround((float)s.w * k); d.h = (int)std::lround((float)s.h * k); d.p.resize((size_t)(d.w * d.h));
        for (int y = 0; y < d.h; ++y) for (int x = 0; x < d.w; ++x) {      /* area; the colour weighted by its cover */
            const float x0 = (float)x / k, x1 = std::min((float)s.w, (float)(x + 1) / k), y0 = (float)y / k, y1 = std::min((float)s.h, (float)(y + 1) / k); float c[4] = {}, ws = 0;
            for (int j = (int)y0; j < std::min(s.h, (int)std::ceil(y1)); ++j) for (int i = (int)x0; i < std::min(s.w, (int)std::ceil(x1)); ++i) { const float w = (std::min(x1, (float)i + 1) - std::max(x0, (float)i)) * (std::min(y1, (float)j + 1) - std::max(y0, (float)j)); const u32 p = s.at(i, j); const float a = (float)(p >> 24) * w; c[0] += (float)(p & 255) * a; c[1] += (float)(p >> 8 & 255) * a; c[2] += (float)(p >> 16 & 255) * a; c[3] += a; ws += w; }
            const u32 A = c[3] / ws > 127 ? 255u : 0u; if (c[3] > 0) for (int q = 0; q < 3; ++q) c[q] /= c[3];
            d.p[(size_t)(y * d.w + x)] = A << 24 | (u32)c[2] << 16 | (u32)c[1] << 8 | (u32)c[0];
        }
        return d;
    }

    void build(Art &a, const Tex &bg, const Tex &mon, int i, float k)
    {
        const Geo &g = GEO[i];
        a.k = k; a.bg = scaled(bg, k); a.mon = scaled(mon, k); a.work = a.bg.p;
        const float l = (float)g.d[0], r = (float)g.d[1], t = (float)g.d[2], b = (float)g.d[3];
        a.vx = (l + r) / 2 * k; a.vy = (t + (b - t) * .56f) * k; a.hw = (r - l) / 2 * k; a.ht = a.vy - t * k; a.hb = b * k - a.vy; a.foot = (float)g.foot * k; a.mx = (float)g.m[0] * k; a.my = (float)g.m[1] * k;
        a.zm = std::min(.95f, a.hb / (a.foot - a.vy));
        static const Flame F[NROOM][2] = {{{27, 108, 17, 36}, {330, 110, 17, 36}}, {{55, 164, 26, 58}, {305, 164, 26, 58}}, {{46, 161, 13, 25}, {313, 161, 13, 25}}, {{26, 108, 16, 36}, {334, 118, 14, 32}},
                                          {{28, 121, 14, 29}, {322, 125, 14, 29}}, {{-20, 100, 0, 0}, {373, 100, 0, 0}}, {{27, 111, 18, 39}, {328, 108, 18, 40}}, {{38, 123, 15, 31}, {336, 116, 14, 32}}};
        a.fl.clear(); for (auto &q : F[i]) a.fl.push_back({q.x * k, q.y * k, q.rx * k, q.ry * k});
        const float w = (float)a.bg.w; a.zl = a.hw / (a.vx - 2); a.zr = a.hw / (w - a.vx - 3);
        float gp = .03f; for (auto &q : a.fl) if (q.rx > 0) gp = std::max(gp, a.hw / std::max(14.0f, std::fabs(q.x - a.vx) - q.rx - 3)); a.gap = gp > .04f ? std::min(.8f, gp) - std::max(a.zl, a.zr) : .03f;
        /* the lights: where a stone lies in space, how it faces the flame */
        const int bw = a.bg.w, bh = a.bg.h; std::vector<float> lu((size_t)(bw * bh)), bl;
        for (size_t q = 0; q < lu.size(); ++q) { const u32 p = a.bg.p[q]; lu[q] = (float)((p & 255) + (p >> 8 & 255) + (p >> 16 & 255)) / 765.0f; }
        auto world = [&](float x, float y, float *P, int *kind) { const float dx = (x - a.vx) / a.hw, dy = (y - a.vy) / (y < a.vy ? a.ht : a.hb), m = std::max({std::fabs(dx), std::fabs(dy), 1.0f}), z = 1 / m; P[0] = dx * z; P[1] = dy * z * .66f; P[2] = z * 2.6f; if (kind) *kind = std::fabs(dx) >= std::fabs(dy) ? 0 : dy > 0 ? 1 : 2; };
        float LP[3][3]; for (int q = 0; q < 2; ++q) { world(a.fl[(size_t)q].x, a.fl[(size_t)q].y, LP[q], nullptr); LP[q][0] *= .80f; } 
        LP[2][0] = 0; LP[2][1] = .15f; LP[2][2] = a.zm * 2.6f - .1f;
        for (auto &v : a.L) v.assign((size_t)(bw * bh), 0);
        for (int y = 0; y < bh; ++y) for (int x = 0; x < bw; ++x) {
            float P[3]; int kd; world((float)x, (float)y, P, &kd);
            const auto at = [&](int i2, int j2) { return lu[(size_t)(std::clamp(j2, 0, bh - 1) * bw + std::clamp(i2, 0, bw - 1))]; };
            const float gx = std::clamp((at(x + 1, y) - at(x - 1, y)) * 2.6f, -.9f, .9f), gy = std::clamp((at(x, y + 1) - at(x, y - 1)) * 2.6f, -.9f, .9f), sgn = P[0] > 0 ? 1.0f : -1.0f;
            float n[3] = {0, 0, 0}; if (kd == 0) { n[0] = -sgn; n[1] = -gy; n[2] = gx * sgn; } else if (kd == 1) { n[1] = -1; n[0] = -gx; n[2] = gy; } else { n[1] = 1; n[0] = -gx; n[2] = -gy; }
            for (int q = 0; q < 3; ++q) {
                if (q < 2 && a.fl[(size_t)q].rx <= 0) { LP[q][0] = q ? .7f : -.7f; LP[q][1] = -.5f; LP[q][2] = .9f; }
                const float d[3] = {LP[q][0] - P[0], LP[q][1] - P[1], LP[q][2] - P[2]}, dd = d[0] * d[0] + d[1] * d[1] + d[2] * d[2] + .02f, nl = (d[0] * n[0] + d[1] * n[1] + d[2] * n[2]) / std::sqrt(dd * (1 + gx * gx + gy * gy));
                float v = (.30f + .85f * std::max(0.0f, nl)) / (1 + 2.1f * dd) * 1.55f;
                if (q < 2) { const auto &F0 = a.fl[(size_t)q]; const float ex = ((float)x - F0.x) / std::max(1.0f, F0.rx * 1.05f), ey = ((float)y - F0.y) / std::max(1.0f, F0.ry * 1.1f); if (F0.rx > 0 && ex * ex + ey * ey < 1) { const u32 p = a.bg.at(x, y); const int hot = (int)(p >> 16 & 255) - (int)(p & 255); if (hot > 70) v = 1.7f; } }
                a.L[q][(size_t)(y * bw + x)] = (u8)std::clamp(v * 128.0f, 0.0f, 255.0f);
            }
        }
    }

    /* ---- the flames and the lava move inside the picture itself */
    void burn(Art &a, int room, double t)
    {
        const int w = a.bg.w, h = a.bg.h; const float T = (float)std::fmod(t, 600.0);
        for (size_t q = 0; q < a.fl.size(); ++q) {
            const Flame &F = a.fl[q]; if (F.rx <= 0) continue;
            const int x0 = std::max(0, (int)(F.x - F.rx)), x1 = std::min(w - 1, (int)(F.x + F.rx)), y0 = std::max(0, (int)(F.y - F.ry * 1.15f)), y1 = std::min(h - 1, (int)(F.y + F.ry * (room == DRAGON ? 1.0f : .42f)));
            for (int y = y0; y <= y1; ++y) {
                const float u = 1 - (float)(y - y0) / (float)(y1 - y0 + 1), yy = (float)y / a.k;
                const float sh = room == DRAGON ? 0 : (std::sin(yy * .17f + T * 8.5f + F.x) * 1.7f + std::sin(yy * .09f - T * 13.0f + (float)q) * 2.1f) * u * a.k, st = room == DRAGON ? 0 : (noise(T * 6 + (float)q * 31) - .5f) * .28f * u * F.ry;
                for (int x = x0; x <= x1; ++x) {
                    const size_t o = (size_t)(y * w + x);
                    if (room == DRAGON) {                /* lava runs down inside its own bed */
                        const u32 p = a.bg.p[o]; if ((int)(p >> 16 & 255) < 150 || (int)(p & 255) > 110) continue;
                        const int hh = std::max(1, y1 - y0), sy = y0 + ((y - y0 - (int)(T * 11 * a.k)) % hh + hh) % hh; const u32 c = a.bg.at(x, sy); a.work[o] = (int)(c >> 16 & 255) > 140 && (int)(c & 255) < 120 ? c : p; continue;
                    }
                    const float ex = ((float)x - F.x) / F.rx, e = 1 - ex * ex; const int sx = std::clamp((int)((float)x + sh * e + .5f), 0, w - 1), sy = std::clamp((int)((float)y + st * e + .5f), 0, h - 1); a.work[o] = a.bg.at(sx, sy);
                }
            }
        }
    }

    /* ---- one pixel's place: the ray meets a wall, the floor, the ceiling or the door */
    void look(Map &m, const Art &a, const Art *nx, int w, int h, float cx, float cy, float k, float sx, float sy, float c, float far, int room)
    {
        if (m.w == w && m.h == h && m.room == room && c == 0 && std::fabs(m.sx - sx) < .0015f && std::fabs(m.sy - sy) < .0015f) return;
        m.w = w; m.h = h; m.room = c == 0 ? room : -1; m.sx = sx; m.sy = sy; const size_t n = (size_t)(w * h); m.idx.resize(n); m.ref.resize(n); m.shade.resize(n); m.rs.resize(n); m.fog.resize(n);
        const float wet = room == OCTOPUS ? .62f : room == SLIME ? .42f : room == SHRINE ? .34f : room == DRAGON ? .30f : .24f;
        for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) {
            const size_t o = (size_t)(y * w + x); const Art *q = &a; float dx = ((float)x + .5f - cx) / (a.hw * k), dyp = (float)y + .5f - cy, dy = dyp / ((dyp < 0 ? a.ht : a.hb) * k);
            auto meet = [&](float &z) { const float zx = dx > 1e-6f ? (1 - sx) / dx : dx < -1e-6f ? (-1 - sx) / dx : 1e9f, zy = dy > 1e-6f ? (1 - sy) / dy : dy < -1e-6f ? (-1 - sy) / dy : 1e9f; z = std::min(zx, zy); return zx < zy; };
            float z; bool side = meet(z); float zs = z + c, sh = 1; bool nxt = false;
            m.ref[o] = ~0u; m.rs[o] = 0;
            if (zs >= 1) { if (!nx) { m.idx[o] = ~0u; m.shade[o] = 0; m.fog[o] = 255; continue; } q = nx; nxt = true; dx = ((float)x + .5f - cx) / (nx->hw * k); dy = dyp / ((dyp < 0 ? nx->ht : nx->hb) * k); side = meet(z); const float zn = std::max(nx->zl, nx->zr); zs = std::max(zn, z + c - 1 + zn); sh = far; if (zs >= 1) { m.idx[o] = ~0u; m.shade[o] = 0; m.fog[o] = 255; continue; } }
            auto rim = [&](float Y) { return Y > 0 ? q->hb / ((float)q->bg.h - 2 - q->vy) : q->ht / (q->vy - 2); };   /* where the painted floor and ceiling end */
            auto src = [&](float X, float Y, float zz) {
                const bool lev = std::fabs(Y) > .9995f; const float zn = lev ? rim(Y) : X < 0 ? q->zl : q->zr; float zq = zz; if (zq < zn) zq = std::min(.97f, 2 * zn - zq + (lev ? 0 : q->gap));   /* (floor and ceiling go on without a joint) */
               
                int u = (int)(q->vx + X / zq * q->hw), v = (int)(q->vy + Y / zq * (Y < 0 ? q->ht : q->hb)); const int W0 = q->bg.w, H0 = q->bg.h; if (u < 0) u = -u; if (v < 0) v = -v; if (u >= W0) u = 2 * W0 - 2 - u; if (v >= H0) v = 2 * H0 - 2 - v; return (u32)(std::clamp(v, 0, H0 - 1) * W0 + std::clamp(u, 0, W0 - 1)); };
            const float X = sx + dx * z, Y = sy + dy * z, zn = !side ? rim(Y) : X < 0 ? q->zl : q->zr;
            m.idx[o] = src(X, Y, zs) | (nxt ? 0x80000000u : 0);
            if (zs < zn) { const float q2 = zs / zn; sh *= .06f + (side ? .80f : .94f) * q2 * q2 * q2; }   /* (behind the painter's shoulder: into the dark) */
            if (side) sh *= .16f + .84f * std::min(1.0f, std::fabs(zs / zn - 1) / .07f);   /* a deep joint where the painting ends */
            if (zs > .80f) sh *= 1 - (zs - .80f) * 3.2f;
            m.fog[o] = (u8)(std::clamp((zs - .35f) * 1.2f, 0.0f, 1.0f) * 255);
            m.shade[o] = (u8)(std::clamp(sh, 0.0f, 1.0f) * 255);
            if (!side && dy > 0) {                   /* the floor: the ray goes on, upwards */
                const float ax = dx > 0 ? (1 - X) / std::max(dx, 1e-5f) : (-1 - X) / std::min(dx, -1e-5f), ay = 1.9f / dy, ad = 1.0f - zs, s = std::min(ax, ay); const float fres = .55f + .9f * std::clamp(zs - .4f, 0.0f, .5f);
                if (s < ad) { m.ref[o] = src(X + dx * s, Y - dy * s, zs + s); m.rs[o] = (u8)(wet * fres * 255); } else m.rs[o] = (u8)(wet * .35f * 255);
            }
        }
    }

    /* ---- a joint: the part within an ellipse turns about its pivot */
    struct J { float px, py, cx, cy, rx, ry, a; };
    static void turn(float &u, float &v, const J &j, float ang) { const float dx = (u - j.cx) / j.rx, dy = (v - j.cy) / j.ry, d = dx * dx + dy * dy; if (d >= 1.7f) return; const float w = d < .7f ? 1 : 1.7f - d, a = -ang * w, x = u - j.px, y = v - j.py; u = j.px + x - a * y; v = j.py + y + a * x; }

    void pose(int room, const Art &a, const State &s, std::vector<u32> &out, float omen, int chest)
    {
        const int w = a.mon.w, h = a.mon.h; out.resize((size_t)(w * h)); const float k = 1 / a.k, T = (float)std::fmod(s.t, 3600.0) + (float)room * 1.7f, act = s.actNote, lv = s.level, H0 = (float)h * k;
        const float sw = std::sin(T * 1.3f), s2 = std::sin(T * 1.9f + 1), s3 = std::sin(T * .9f + 2), breath = 1 + .012f * std::sin(T * 1.6f) + .03f * lv + .02f * s.low;
        const float blink = std::max(0.0f, 1 - std::fabs(std::fmod(T, 5.3f) - 5.0f) * 7);
        float row1[260]; for (int y = 0; y < h && y < 260; ++y) { const float v = (float)y * k; row1[y] = std::sin(v * .11f + T * 2.3f); }
        float col[260]; for (int x = 0; x < w && x < 260; ++x) col[x] = std::sin((float)x * k * .085f + T * 2.0f);
        for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) {
            float u = ((float)x + .5f) * k, v = ((float)y + .5f) * k;
            v = H0 - (H0 - v) / breath;
            switch (room) {
            case ORC: turn(u, v, {52, 72, 26, 56, 34, 64, 0}, .07f * sw + .42f * act); turn(u, v, {85, 66, 85, 40, 32, 28, 0}, .045f * s2 - .05f * act); turn(u, v, {112, 78, 134, 92, 30, 42, 0}, .05f * s3 - .12f * act); break;
            case DRAGON: turn(u, v, {52, 62, 20, 34, 36, 34, 0}, .06f * sw + .16f * act + .04f * s.ghost * s2); turn(u, v, {96, 64, 122, 32, 42, 44, 0}, .10f * std::sin(T * 2.1f) * (1 + lv) + .22f * act); turn(u, v, {116, 104, 140, 110, 22, 22, 0}, .13f * s2); break;
            case SHRINE: { const float d = std::hypot(u - 46, v - 35); if (d < 25) { u += std::sin(v * .28f + T * 3.0f) * 2.6f * (1 - d / 25); v += std::sin(u * .22f - T * 2.2f) * 2.0f * (1 - d / 25); } else if (v > 60) v = ((float)y + .5f) * k; break; }
            case SKELETON: turn(u, v, {50, 62, 22, 44, 28, 52, 0}, .06f * sw + .75f * s.actThump + .30f * act); turn(u, v, {74, 44, 74, 24, 22, 21, 0}, .07f * s2 + .16f * s.actTick); turn(u, v, {94, 70, 116, 82, 26, 32, 0}, .06f * s3 - .22f * s.actThump); break;
            case SLIME: { const float e = std::clamp(1.2f - v / H0 * .9f, .15f, 1.0f); u += row1[std::min(y, 259)] * (3.2f + 5 * lv) * e; v += col[std::min(x, 259)] * (2.2f + 4 * lv) * e; break; }
            case BEHOLDER: { const float dx = u - 72, dy = v - 78, d2 = dx * dx + dy * dy, d = std::sqrt(d2); if (d > 40) { const float w1 = std::min(1.0f, (d - 40) / 22), an = std::atan2(dy, dx); u += std::sin(T * 2.1f + an * 4) * 4.5f * w1; v += std::cos(T * 1.7f + an * 3) * 4.0f * w1; }
                             else { const float ex = u - 72, ey = v - 74, e = std::hypot(ex, ey); if (e < 21) { const float g = 1 - e / 21; u -= s.mx * 7 * std::min(1.0f, g * 2); v -= s.my * 5 * std::min(1.0f, g * 2); } if (blink > 0 && e < 22) v = 74 + (v - 74) * (1 + blink * 3) - (blink > .5f ? 30 * (blink - .5f) : 0); if (v > 90) v = 90 + (v - 90) / (1 + .25f * act + .2f * lv); } break; }
            case TREASURE: if (chest < 0) break; { const float open = 4 * act + 2.5f * (s.val[gg::SIGIL] > .01f ? std::fabs(std::sin(s.arp * 9.42f)) : 0) + sw * .8f; if (v < 44) { v += open; if (v > 44) { out[(size_t)(y * w + x)] = 0; continue; } } break; }
            case OCTOPUS: { const float dx = u - 68, w1 = std::clamp((std::fabs(dx) - 20) / 34, 0.0f, 1.0f); v += col[std::min(x, 259)] * 6.0f * w1 + sw * 2.5f; u += row1[std::min(y, 259)] * 3.5f * (v > 55 ? std::min(1.0f, (v - 55) / 25) : w1); break; }
            }
            const int iu = (int)(u * a.k), iv = (int)(v * a.k); u32 p = iu >= 0 && iv >= 0 && iu < w && iv < h ? a.mon.at(iu, iv) : 0;
            out[(size_t)(y * w + x)] = p;
        }
        (void)omen;
    }

    static u32 dither(int r, int g, int b, int x, int y)
    {   /* five bits a colour with the old ordered pattern: soft light on a small palette */
        static const int8_t D[4][4] = {{-4, 0, -3, 1}, {2, -2, 3, -1}, {-3, 1, -4, 0}, {3, -1, 2, -2}}; const int d = D[y & 3][x & 3];
        r = cl(r + d) & 0xF8; g = cl(g + d) & 0xF8; b = cl(b + d) & 0xF8; return 0xff000000u | (u32)(r | r >> 5) << 16 | (u32)(g | g >> 5) << 8 | (u32)(b | b >> 5);
    }

    /* ---- a view of a room into out (w x h) */
    void render(u32 *out, int stride, Map &m, Art &a, Art *nx, int room, const State &s, const std::vector<u32> *spr, const float *rgb, float own, float back, float monG, float cx, float cy, float k, float c)
    {
        const int w = m.w, h = m.h; const Room &rm = ROOMS[room];
        const float cr = rgb ? rgb[0] : rm.cr, cg = rgb ? rgb[1] : rm.cg, cb = rgb ? rgb[2] : rm.cb;
        float f0 = flick(s.t, room * 2 + 1), f1 = flick(s.t, room * 2 + 2); if (a.fl[0].rx <= 0) f0 = f1 = .55f + .05f * std::sin((float)std::fmod(s.t, 600.0) * .7f);
        const float tor = rgb ? .6f : .92f, w0[3] = {1.0f, .74f, .44f}, blue[3] = {.52f, .60f, .85f}; const bool dark = a.fl[0].rx <= 0;
        const bool ice = s.val[gg::FREEZE] > .5f;
        int A[3], B[3], C[3]; const float amb[3] = {.36f, .37f, .46f}, cc[3] = {cr, cg, cb};
        for (int q = 0; q < 3; ++q) { A[q] = (int)(256 * (amb[q] * (rgb ? .5f + .5f * rgb[q] : 1))); const float wq = dark ? blue[q] : w0[q] * .75f + .25f; B[q] = (int)(2 * 256 * f0 * tor * wq * (rgb ? .4f + .6f * rgb[q] : 1)); C[q] = (int)(2 * 256 * f1 * tor * wq * (rgb ? .4f + .6f * rgb[q] : 1)); }
        int M[3]; for (int q = 0; q < 3; ++q) M[q] = (int)(2 * 256 * own * cc[q]);
        const int fogR = (int)(cr * 15 * (1 + own)), fogG = (int)(cg * 15 * (1 + own)), fogB = (int)(cb * 15 * (1 + own));
        const float T = (float)std::fmod(s.t, 600.0); const bool water = room == OCTOPUS || room == SLIME; int rip[400];
        for (int y = 0; y < h && y < 400; ++y) { const float v = (float)(y - (int)cy) / k; rip[y] = (int)std::lround(std::sin(v * (room == SLIME ? .22f : .42f) + T * (room == SLIME ? 1.4f : 3.2f)) * (room == SLIME ? 1.4f : 1.9f) + std::sin(v * .17f - T * 2.1f) * 1.2f); }
        for (int y = 0; y < h; ++y) {
            u32 *o = out + y * stride;
            for (int x = 0; x < w; ++x) {
                size_t i = (size_t)(y * w + x);
                if (m.rs[i] && water) { const int nxx = std::clamp(x + rip[std::min(y, 399)], 0, w - 1); const size_t j = (size_t)(y * w + nxx); if (m.rs[j]) i = j; }
                u32 id = m.idx[i]; if (id == ~0u) { o[x] = dither(fogR * 2 / 5, fogG * 2 / 5, fogB * 2 / 5, x, y); continue; }
                const Art &t = id & 0x80000000u && nx ? *nx : a; id &= 0x7fffffffu;
                const u32 p = t.work[id]; const int l0 = t.L[0][id], l1 = t.L[1][id], l2 = t.L[2][id], sh = m.shade[i], fg = m.fog[i];
                int r = (int)(p >> 16 & 255), g = (int)(p >> 8 & 255), b = (int)(p & 255);
                r = (r * (A[0] + ((l0 * B[0] + l1 * C[0] + l2 * M[0]) >> 8))) >> 8; g = (g * (A[1] + ((l0 * B[1] + l1 * C[1] + l2 * M[1]) >> 8))) >> 8; b = (b * (A[2] + ((l0 * B[2] + l1 * C[2] + l2 * M[2]) >> 8))) >> 8;
                if (m.rs[i]) {                           /* the wet floor: what stands above it, upside down */
                    const u32 ri = m.ref[i]; const int rs = m.rs[i]; int q[3] = {0, 0, 0};
                    if (ri != ~0u) { const u32 e = t.work[ri]; const int e0 = t.L[0][ri], e1 = t.L[1][ri]; q[0] = ((int)(e >> 16 & 255) * (A[0] + ((e0 * B[0] + e1 * C[0]) >> 8))) >> 8; q[1] = ((int)(e >> 8 & 255) * (A[1] + ((e0 * B[1] + e1 * C[1]) >> 8))) >> 8; q[2] = ((int)(e & 255) * (A[2] + ((e0 * B[2] + e1 * C[2]) >> 8))) >> 8; }
                    if (spr) {                           /* the monster in it */
                        const float mz = a.zm + back - c, fy = cy + a.hb * k * 1.0f / std::max(.1f, mz), my = 2 * fy - (float)y; const int su = (int)((((float)(x + (water ? rip[std::min(y, 399)] : 0)) + .5f - cx - (-m.sx * (1 - mz)) * a.hw * k / mz) / k * mz / a.zm + a.vx) - a.mx), sv = (int)(a.foot - ((fy - my)) / k * mz / a.zm - a.my);
                        if (su >= 0 && sv >= 0 && su < a.mon.w && sv < a.mon.h) { const u32 e = (*spr)[(size_t)(sv * a.mon.w + su)]; if (e >> 24 > 127) { q[0] = (int)((float)(e >> 16 & 255) * monG); q[1] = (int)((float)(e >> 8 & 255) * monG); q[2] = (int)((float)(e & 255) * monG); } }
                    }
                    r += (q[0] * rs) >> 8; g += (q[1] * rs) >> 8; b += (q[2] * rs) >> 8;
                }
                r = ((r * sh) >> 8) + ((fogR * fg) >> 8); g = ((g * sh) >> 8) + ((fogG * fg) >> 8); b = ((b * sh) >> 8) + ((fogB * fg) >> 8);
                if (ice) { const int l = (r + g + b) / 3; r = (l * 9 + r) / 16; g = (l * 14 + g) / 16; b = std::min(255, l * 22 / 16 + 6); }
                o[x] = dither(r, g, b, x, y);
            }
        }
        /* the monster itself */
        if (spr && monG > .01f) {
            const float mz = a.zm + back - c; if (mz > .15f) {
                const float sc = k * a.zm / mz, X0 = cx + (-m.sx * (1 - mz)) * a.hw * k / mz + (a.mx - a.vx) * sc, fy = cy + a.hb * k / mz, Y0 = fy - (a.foot - a.my) * sc;
                const float glow = .62f + .30f * (f0 + f1) * .5f + .35f * own; const int mr = (int)(256 * monG * (glow + .10f * cr)), mg = (int)(256 * monG * (glow + .10f * cg)), mb = (int)(256 * monG * (glow + .10f * cb));
                const float bob = room == BEHOLDER ? std::sin(T * 1.4f) * 4 * k : 0;
                for (int y = std::max(0, (int)(Y0 + bob)); y < std::min(h, (int)(Y0 + bob + (float)a.mon.h * sc) + 1); ++y) for (int x = std::max(0, (int)X0); x < std::min(w, (int)(X0 + (float)a.mon.w * sc) + 1); ++x) {
                    const int su = (int)(((float)x + .5f - X0) / sc), sv = (int)(((float)y + .5f - Y0 - bob) / sc); if (su < 0 || sv < 0 || su >= a.mon.w || sv >= a.mon.h) continue;
                    const u32 e = (*spr)[(size_t)(sv * a.mon.w + su)]; if (e >> 24 < 128) continue; int r = (int)(e >> 16 & 255), g = (int)(e >> 8 & 255), b = (int)(e & 255); if (rgb && b > r + 24) { const int l = b, w = r; r = cl(w + (int)((float)(l - w) * std::min(1.0f, rgb[0] * .8f))); g = cl(w + (int)((float)(l - w) * std::min(1.0f, rgb[1] * .8f))); b = cl(w + (int)((float)(l - w) * std::min(1.0f, rgb[2] * .8f))); }
                    r = r * mr >> 8; g = g * mg >> 8; b = b * mb >> 8;
                    if (ice) { const int l = (r + g + b) / 3; r = (l * 9 + r) / 16; g = (l * 14 + g) / 16; b = std::min(255, l * 22 / 16 + 6); }
                    out[y * stride + x] = dither(r, g, b, x, y);
                }
                motes(out, stride, w, h, room, s, X0, Y0, sc, a, own, k, cy, cc);
            }
        }
    }
    static void add(u32 &p, int r, int g, int b) { p = 0xff000000u | (u32)cl((int)(p >> 16 & 255) + r) << 16 | (u32)cl((int)(p >> 8 & 255) + g) << 8 | (u32)cl((int)(p & 255) + b); }
    /* a soft light, added */
    static void glow(u32 *o, int st, int w, int h, float x, float y, float r, float cr, float cg, float cb)
    {
        for (int j = std::max(0, (int)(y - r)); j <= std::min(h - 1, (int)(y + r)); ++j) for (int i = std::max(0, (int)(x - r)); i <= std::min(w - 1, (int)(x + r)); ++i) { const float d = ((float)(i) - x) * ((float)i - x) + ((float)j - y) * ((float)j - y), q = 1 - d / (r * r); if (q <= 0) continue; const float e = q * q * 255 + (((i + j) & 1) ? 1.5f : -1.5f); add(o[j * st + i], (int)(cr * e), (int)(cg * e), (int)(cb * e)); }
    }
    /* what floats in the air: embers, drips, bubbles, gold, the ghosts of CATHEDRAL ... */
    void motes(u32 *o, int st, int w, int h, int room, const State &s, float X0, float Y0, float sc, const Art &a, float own, float k, float cy, const float *lc)
    {
        const float T = (float)std::fmod(s.t, 3600.0), z = std::max(1.0f, k * a.k * 1.0f), S = sc * a.k; const int d = z > .9f && w > 300 ? 2 : 1;
        auto dot = [&](float x, float y, int r, int g, int b) { for (int j = 0; j < d; ++j) for (int i = 0; i < d; ++i) { const int xx = (int)x + i, yy = (int)y + j; if (xx >= 0 && yy >= 0 && xx < w && yy < h) add(o[yy * st + xx], r, g, b); } };
        switch (room) {
        case ORC: for (int i = 0; i < 7; ++i) { const float l = std::fmod(T * (.25f + .2f * hash(i)) + hash(i + 40), 1.0f), sd = i & 1 ? 1.0f : -1.0f; dot((float)w * .5f + sd * (float)w * (.30f + .05f * hash(i + 9)) + std::sin(T * 2 + (float)i) * 4, (float)h * (.42f - l * .42f), (int)(230 * (1 - l)), (int)(110 * (1 - l)), 20); } break;
        case DRAGON: for (int i = 0; i < 16; ++i) { const float l = std::fmod(T * (.2f + .25f * hash(i)) + hash(i + 70), 1.0f); dot((float)w * hash(i + 3 + (int)(T * .2f)) + std::sin(T + (float)i) * 6, (float)h * (1 - l), (int)(255 * (1 - l)), (int)(100 * (1 - l)), 10); }
            { const float e = std::max(s.actNote * .9f, s.ghost * .6f); if (e > .05f) for (int i = 0; i < 26; ++i) { const float l = std::fmod(T * 2.2f + hash(i), 1.0f), y = (hash(i + 20) - .5f) * l * 34; const float gx = X0 + (4 - l * 46) * S, gy = Y0 + (50 + y + l * 10) * S; glow(o, st, w, h, gx, gy, (2.0f + 6 * l) * S + 1, .55f * e * (1 - l), .26f * e * (1 - l), .05f * e); } } break;
        case SHRINE: glow(o, st, w, h, X0 + 46 * S, Y0 + 35 * S, (34 + 16 * own) * S, (.14f + .28f * own) * lc[0], (.14f + .28f * own) * lc[1], (.14f + .28f * own) * lc[2]); break;
        case SKELETON: for (int i = 0; i < 5; ++i) { const float l = std::fmod(T * .09f + hash(i + 5), 1.0f); dot((float)w * (hash(i) + .04f * std::sin(T * .7f + (float)i)), (float)h * l, 34, 30, 26); }
            if (s.actThump > .03f) glow(o, st, w, h, X0 + 74 * S, Y0 + 26 * S, 20 * S, .35f * s.actThump, .05f, 0); break;
        case SLIME: for (int i = 0; i < 6; ++i) { const float per = 1.7f + 2 * hash(i), l = std::fmod(T / per + hash(i + 9), 1.0f), x = (float)w * (.2f + .6f * hash(i * 7 + (int)(T / per + hash(i + 9)))); dot(x, (float)h * l * l * .92f, 60, 170, 30); dot(x, (float)h * l * l * .92f - (float)d, 30, 100, 14); } break;
        case BEHOLDER: glow(o, st, w, h, X0 + 72 * S, Y0 + 74 * S + (std::sin(T * 1.4f) * 4 * k), (24 + 10 * s.level) * S, .16f + .25f * s.level, .10f + .16f * s.level, .02f); break;
        case TREASURE: if (own > 0) { const float e = .35f + own; for (int i = 0; i < 12; ++i) { const float l = std::fmod(T * (.5f + .3f * hash(i)) + hash(i + 11), 1.0f), a1 = std::sin(l * 3.1416f) * e; const int q = (int)(T * (.5f + .3f * hash(i)) + hash(i + 11)); const float x = X0 + (20 + 106 * hash(i * 31 + q)) * S, y = Y0 + (38 + 80 * hash(i * 17 + q) * hash(i + q)) * S; dot(x, y, (int)(230 * a1), (int)(200 * a1), (int)(120 * a1)); if (a1 > .55f) { dot(x - (float)d, y, 90, 74, 30); dot(x + (float)d, y, 90, 74, 30); dot(x, y - (float)d, 90, 74, 30); dot(x, y + (float)d, 90, 74, 30); } }
            glow(o, st, w, h, X0 + 73 * S, Y0 + 60 * S, 44 * S, .12f * e, .08f * e, .01f); } break;
        case OCTOPUS: for (int i = 0; i < 9; ++i) { const float l = std::fmod(T * (.18f + .2f * hash(i)) + hash(i), 1.0f); dot((float)w * hash(i + 60 + (int)(T * .3f)), cy + (float)h * (.18f + .32f * (1 - l)), 20, (int)(90 * l), (int)(130 * l)); }
            glow(o, st, w, h, X0 + 57 * S, Y0 + 40 * S, 7 * S, .35f + .5f * s.low, .02f, 0); glow(o, st, w, h, X0 + 80 * S, Y0 + 40 * S, 7 * S, .35f + .5f * s.low, .02f, 0); break;
        default: break;
        }
    }

    float ownLight(int room, const State &s) const
    {
        const float T = (float)std::fmod(s.t, 600.0);
        switch (room) {
        case ORC: return .15f + .5f * s.actNote;
        case DRAGON: return .45f + .12f * std::sin(T * 2.3f) + .5f * s.level + .8f * s.actNote;
        case SHRINE: return .55f + .22f * std::sin(T * 1.5f) + .7f * s.level;
        case SKELETON: return .10f + .8f * s.actThump;
        case SLIME: return .35f + .15f * std::sin(T * 1.1f) + .5f * s.high;
        case BEHOLDER: return .35f + .15f * std::sin(T * .8f) + .6f * s.level;
        case TREASURE: return .55f + .10f * std::sin(T * 1.3f) + .5f * s.actNote;
        default: return .40f + .18f * std::sin(T * .9f) + .7f * s.low;
        }
    }

    /* ---- a room in its frame: a little different camera for each */
    void thumb(int slot, int room, R r, const State &s, const float *rgb, float omen = 0, int chest = 0)
    {
        static const float CAM[NROOM][3] = {{0, .02f, 1.0f}, {.10f, -.02f, .97f}, {-.12f, .06f, 1.02f}, {.14f, .02f, .98f}, {0, .10f, 1.06f}, {-.05f, -.10f, 1.02f}, {.06f, .08f, 1.10f}, {0, .14f, 1.04f}};
        Art &a = small[room]; Map &m = maps[slot]; const float *c = CAM[room]; const float lx = std::round(s.mx * 24) / 24, ly = std::round(s.my * 16) / 16;
        const float cx = (float)r.w * .5f, cy = (float)r.h * .47f - c[1] * 14;
        look(m, a, nullptr, r.w, r.h, cx, cy, c[2], c[0] + lx * .05f, c[1] * .5f + ly * .03f, 0, 1, room + 100 * slot);
        burn(a, room, s.t);
        pose(room, a, s, sprite[slot], omen, chest);
        float own = rgb ? .55f + .75f * std::fabs(omen) * (.3f + s.val[gg::OMEN + 4 * (slot - 8) + 2]) : ownLight(room, s);
        if (chest < 0) own = -.25f;
        const float w = s.val[gg::WRATH];
        render(px.data() + r.y * W + r.x, W, m, a, nullptr, room, s, &sprite[slot], rgb, own * (1 + .5f * w), room == DRAGON ? -.22f * w : -.05f * w, chest < 0 ? .22f : 1, cx, cy, c[2], 0);
    }

    void big(const State &s)
    {
        const R p = roomPicture(); const int w = p.w / 2, h = p.h / 2; bigBuf.resize((size_t)(w * h));
        Art &a = full[s.room]; Art *n = s.walkTo >= 0 ? &full[s.walkTo] : nullptr; float c = 0, far = 1, back = -.10f * s.val[gg::WRATH], g = 1, bob = 0;
        if (n) { const float q = fl((s.walk - .15f) / .85f), e = q * q * (3 - 2 * q); c = e * (1 - std::max(n->zl, n->zr)); g = fl(1 - s.walk / .15f); back += s.walk * 1.2f; far = .10f + .90f * std::pow(e, 1.5f); bob = -std::fabs(std::sin(q * 9.42f)) * 4; burn(*n, s.walkTo, s.t); }
        else if (s.walk < 0) { g = fl(1 + s.walk); back += .35f * (1 - g); }
        const float cx = (float)w * .5f, cy = (float)h * .49f + bob, k = .74f;
        look(bigMap, a, n, w, h, cx, cy, k, s.mx * .13f, s.my * .07f + .03f, c, far, s.room);
        burn(a, s.room, s.t); pose(s.room, a, s, bigSprite, 0, 0);
        render(bigBuf.data(), w, bigMap, a, n, s.room, s, &bigSprite, nullptr, ownLight(s.room, s), back, g, cx, cy, k, c);
        for (int y = 0; y < h; ++y) { u32 *o = px.data() + (p.y + y * 2) * W + p.x; const u32 *q = &bigBuf[(size_t)(y * w)]; for (int x = 0; x < w; ++x) o[x * 2] = o[x * 2 + 1] = q[x]; std::memcpy(o + W, o, (size_t)p.w * 4); }
        if (!n) for (int d : {-1, 1}) { const R q = arrow(d); textTo(px.data(), d < 0 ? "<" : ">", q.x + q.w / 2, q.y + 44, 2, s.hotButton == (d < 0 ? 100 : 101) ? 0xffffd27a : 0xff9a9cb8, 1, true); }
    }

    void scopes(const State &s)
    {
        for (int i = 0; i < 4; ++i) scope[i][scopeW] = s.omen[i];
        scopeW = (scopeW + 1) % 225;
        for (int i = 0; i < 4; ++i) {
            const R r = picture(4 + i); const float pw = s.val[gg::OMEN + 4 * i + 2]; const float *c = OMEN_RGB[i]; int ly = -1, lastY = 0;
            for (int x = 0; x < r.w; ++x) {
                if (x % 28 == 0) for (int y = 2; y < r.h; y += 4) px[(size_t)((r.y + y) * W + r.x + x)] = 0xff1e1e2a;
                if (x % 4 == 0) px[(size_t)((r.y + r.h / 2) * W + r.x + x)] = 0xff2c2c3c;
                const int y = r.h / 2 - (int)(scope[i][(scopeW + x + 13) % 225] * (float)(r.h / 2 - 10)); const int a = ly < 0 ? y : std::min(ly, y), b = ly < 0 ? y : std::max(ly, y); ly = y;
                if (x > r.w - 14) { ly = lastY; continue; }
                lastY = y; const float e = (.35f + .65f * pw) * (.35f + .65f * (float)x / (float)r.w);
                for (int q = a; q <= b + 1; ++q) if (q >= 0 && q < r.h) px[(size_t)((r.y + q) * W + r.x + x)] = 0xff000000u | (u32)cl((int)(190 * c[0] * e)) << 16 | (u32)cl((int)(190 * c[1] * e)) << 8 | (u32)cl((int)(190 * c[2] * e));
            }
            glow(px.data() + r.y * W + r.x, W, r.w, r.h, (float)r.w - 14, (float)ly, 10, c[0] * .6f, c[1] * .6f, c[2] * .6f);
        }
    }

    /* ---- the header: two torches, two gargoyles that are not quite made of stone */
    void header(const State &s)
    {
        const float T = (float)std::fmod(s.t, 3600.0), fa = flick(s.t, 91), fb = flick(s.t, 92); const int A = (int)(256 * (fa - .92f) * 2.4f), B = (int)(256 * (fb - .92f) * 2.4f);
        const float wg = .030f * std::sin(T * .8f) + .05f * s.actNote + .02f * s.level;
        for (int y = 0; y < 210; ++y) for (int part = 0; part < 2; ++part) for (int x = part ? 940 : 0; x < (part ? W : 340); ++x) {
            int sx = x, sy = y; const float X = part ? (float)(W - 1 - x) : (float)x;
            { const float ex = (X - 58) / 34, ey = ((float)y - 92) / 44; const float e = 1 - ex * ex - ey * ey; if (e > 0 && y < 133) { const float u = fl((133 - (float)y) / 75); sx += (int)std::lround((std::sin((float)y * .13f + T * 8.7f + (float)part * 2) * 2.2f + std::sin((float)y * .07f - T * 13) * 2.4f) * u * e); sy += (int)std::lround((noise(T * 6 + (float)part * 9) - .4f) * 12 * u * e); } }
            { const float ex = (X - 162) / 56, ey = ((float)y - 72) / 60; const float e = 1 - ex * ex - ey * ey; if (e > 0) { const float an = wg * std::min(1.0f, e * 1.8f), dx = X - 208, dy = (float)y - 92; const float mx = -an * dy, my = an * dx; sx += (int)std::lround(part ? -mx : mx); sy += (int)std::lround(my); } }
            { const float ex = (X - 268) / 30, ey = ((float)y - 78) / 34; const float e = 1 - ex * ex - ey * ey; if (e > 0) sy += (int)std::lround(std::sin(T * 1.1f + (float)part) * 1.4f * std::min(1.0f, e * 2)); }
            sx = std::clamp(sx, 0, W - 1); sy = std::clamp(sy, 0, 209);
            const u32 p = panel[(size_t)(sy * W + sx)]; const Two l = lit[(size_t)(y * W + x)]; const int k = 256 + ((l.a * A + l.b * B) >> 7);
            px[(size_t)(y * W + x)] = 0xff000000u | (u32)cl((int)(p >> 16 & 255) * k >> 8) << 16 | (u32)cl((int)(p >> 8 & 255) * k >> 8) << 8 | (u32)cl((int)(p & 255) * (256 + (k - 256) / 2) >> 8);
        }
        const float eye = .25f + .10f * std::sin(T * 1.7f) + .8f * s.level + .5f * s.actNote; const float ey = 80 + std::sin(T * 1.1f) * 1.0f;
        glow(px.data(), W, W, 210, 263, ey, 9 + 7 * s.level, .7f * eye, .06f * eye, 0); glow(px.data(), W, W, 210, 1005, ey, 9 + 7 * s.level, .7f * eye, .06f * eye, 0);
        for (int i = 0; i < 14; ++i) { const float l = std::fmod(T * (.22f + .2f * hash(i)) + hash(i + 40), 1.0f); const int x = (int)((i & 1 ? 58.0f : 1220.0f) + (hash(i + 7) - .5f) * 40 + std::sin(T * 1.7f + (float)i) * 7), y = (int)(74 - l * 74); if (y >= 0) { add(px[(size_t)(y * W + x)], (int)(240 * (1 - l)), (int)(120 * (1 - l)), 10); add(px[(size_t)(y * W + x + 1)], (int)(120 * (1 - l)), (int)(50 * (1 - l)), 0); } }
    }

    /* ---- what lives in the side panels: WRATH's ball, the spectrum */
    void side(const State &s)
    {
        const float w = s.val[gg::WRATH], T = (float)std::fmod(s.t, 600.0), pu = .5f + .5f * std::sin(T * (1.6f + w * 6));
        const int ox = 1217 - orb.w / 2, oy = 280; for (int y = 0; y < orb.h; ++y) for (int x = 0; x < orb.w; ++x) {
            const float dx = (float)x - 39, dy = (float)y - 31, d = std::sqrt(dx * dx + dy * dy); int sx = x, sy = y; if (d < 24) { sx = std::clamp((int)((float)x + std::sin((float)y * .3f + T * (2 + 5 * w)) * 2 * (1 - d / 24) + .5f), 0, orb.w - 1); sy = std::clamp((int)((float)y + std::sin((float)x * .25f - T * 2) * 1.6f * (1 - d / 24) + .5f), 0, orb.h - 1); }
            u32 p = orb.at(sx, sy); int r = (int)(p >> 16 & 255), g = (int)(p >> 8 & 255), b = (int)(p & 255); if (r + g + b < 50) continue; if (y < 58) { const int r2 = std::min(255, b + 20), g2 = (g * 2) / 5, b2 = r / 2; r += (int)((float)(r2 - r) * w); g += (int)((float)(g2 - g) * w); b += (int)((float)(b2 - b) * w); }
            const float gn = .8f + .3f * pu * (.4f + w); px[(size_t)((oy + y) * W + ox + x)] = 0xff000000u | (u32)cl((int)((float)r * gn)) << 16 | (u32)cl((int)((float)g * gn)) << 8 | (u32)cl((int)((float)b * gn));
        }
        glow(px.data() + 256 * W + 1165, W, 104, 130, 52, 55, 40 + 10 * w, (.05f + .30f * w) * (.5f + pu * .5f), .04f + .05f * pu * (1 - w), .16f * (1 - w));
        for (int i = 0; i < 20; ++i) { const int h = (int)(4 + 82 * fl(s.spec[i])), x = 1175 + i * 4 + (i > 0 ? i / 5 : 0); for (int y = 0; y < h; ++y) { if ((y % 4) == 3) continue; const float q = (float)y / 86; const u32 c = 0xff000000u | (u32)cl((int)(210 + 45 * q)) << 16 | (u32)cl((int)(90 + 130 * q)) << 8 | (u32)cl((int)(8 + 60 * q * q)); for (int k = 0; k < 3; ++k) px[(size_t)((741 - y) * W + x + k)] = c; } }
    }

    /* ---------------------------------------------------------------------------------------------- the still parts --- */
    bool changed(const State &s)
    {
        bool c = s.view != last.view || s.room != last.room || s.walkTo != last.walkTo || s.hot != last.hot || s.hotButton != last.hotButton || s.preset != last.preset || s.snapNow != last.snapNow;
        for (int i = 0; i < gg::NP && !c; ++i) c = s.val[i] != last.val[i];
        for (int i = 0; i < 8 && !c; ++i) c = s.snapHas[i] != last.snapHas[i] || s.snapName[i] != last.snapName[i];
        if (c || dirty) last = s;
        return c;
    }
    int textW(const std::string &t, int font) const { int w = 0; for (char c : t) if (c >= 32 && c < 127) w += wd(font)[c - 32][1]; return w; }
    static const short (*wd(int font))[2] { return font == 0 ? kF_small : font == 1 ? kF_mid : font == 2 ? kF_big : kF_name; }
    /* font 0 small, 1 middle, 2 big; al 0 left, 1 middle, 2 right; y: the base line */
    void textTo(u32 *o, const std::string &t, int x, int y, int font, u32 col, int al = 0, bool shadow = false) const
    {
        if (shadow) textTo(o, t, x + 2, y + 2, font, 0xff000000, al);
        const Tex &g = f[font]; const int asc = g.h - 6; if (al) x -= al == 1 ? textW(t, font) / 2 : textW(t, font);
        for (char ch : t) { if (ch < 32 || ch > 126) continue; const short *q = wd(font)[ch - 32]; for (int j = 0; j < g.h; ++j) for (int i = 0; i < q[1] + 1; ++i) { const int sx = q[0] + i; const int a = sx < g.w ? (int)(g.at(sx, j) & 255) : 0; if (a > 8) { const int X = x + i, Y = y - asc + j; if (X >= 0 && Y >= 0 && X < W && Y < H) { u32 &p = o[Y * W + X]; auto mx = [&](int sh) { const int A = (int)(p >> sh & 255), B = (int)(col >> sh & 255); return (u32)(A + (B - A) * a / 255); }; p = 0xff000000u | mx(16) << 16 | mx(8) << 8 | mx(0); } } } x += q[1]; }
    }
    void text(const std::string &t, int x, int y, int font, u32 col, int al = 0) { textTo(panel.data(), t, x, y, font, 0xff000000, al); textTo(panel.data(), t, x, y, font, col, al); }
    /* the largest font that fits */
    void fit(const std::string &t, int x, int y, int room, u32 col, int al = 1) { text(t, x, y, textW(t, 1) <= room ? 1 : 0, col, al); }

    /* the value round a knob: thirteen blocks, like a game's energy bar */
    void blocks(int x, int y, float r, float v, bool mid, bool list, u32 col, bool hot, int size)
    {
        const float at = v * 12;
        for (int i = 0; i < 13; ++i) {
            const float a = (-225 + 270 * (float)i / 12) * .01745329f; const int bx = (int)std::lround(((float)x + std::cos(a) * r) / 2) * 2, by = (int)std::lround(((float)y + std::sin(a) * r) / 2) * 2;
            const bool on = list ? std::fabs((float)i - at) < .55f : mid ? (at >= 6 ? (float)i >= 6 && (float)i <= at + .3f : (float)i <= 6 && (float)i >= at - .3f) : (float)i <= at + .3f && v > .004f;
            u32 c = on ? col : 0xff2a2832u; if (on && hot) c = 0xffffffffu;
            for (int j = -size; j < size; ++j) for (int q = -size; q < size; ++q) { const bool lo = on && (j == size - 1 || q == size - 1); u32 k = c; if (lo) k = 0xff000000u | (c >> 16 & 255) * 5 / 8 << 16 | (c >> 8 & 255) * 5 / 8 << 8 | (c & 255) * 5 / 8; panel[(size_t)((by + j) * W + bx + q)] = k; }
        }
    }
    void lay(const Tex &t, int sx, int sy, int S, int x, int y)
    {
        for (int j = 0; j < S; ++j) for (int i = 0; i < S; ++i) { const u32 c = t.at(sx + i, sy + j); const int a = (int)(c >> 24); if (!a) continue; u32 &p = panel[(size_t)((y - S / 2 + j) * W + x - S / 2 + i)]; auto mx = [&](int sh) { const int A = (int)(p >> sh & 255), B = (int)(c >> sh & 255); return (u32)(A + (B - A) * a / 255); }; p = 0xff000000u | mx(16) << 16 | mx(8) << 8 | mx(0); }
    }
    /* a knob: its room's stone ring turned to the value, its room's picture upright in the middle */
    void cap(bool large, int x, int y, float v, int kind)
    {
        const Tex &t = large ? knobB : knobS, &e = large ? embB : embS; const int S = t.h / 13, n = t.w / S;
        lay(t, std::clamp((int)std::lround(v * (float)(n - 1)), 0, n - 1) * S, kind * S, S, x, y); lay(e, kind * e.h, 0, e.h, x, y);
    }
    static int kindOf(int p) { if (p >= gg::OMEN) return 8 + (p - gg::OMEN) / 4; for (int i = 0; i < NROOM; ++i) if (p >= ROOMS[i].first && p < ROOMS[i].first + 4) return i; return 12; }
    static u32 colourOf(int k) { static const u32 C[13] = {0xffffb83a, 0xffff7a3a, 0xff6ab4ff, 0xffe8dcb0, 0xff9ce04c, 0xffb88cf4, 0xffffc030, 0xff58ccc8, 0xffd48cf4, 0xff78dc88, 0xfff0c050, 0xff84c4f4, 0xffffa030}; return C[k]; }
    static bool bip(int p) { return p == gg::TUNE || p == gg::PORTAL; }
    void knob(int p, R r, const State &s, bool large)
    {
        const bool hot = s.hot == p; const float v = s.val[p]; const int st = gg::INFO[p].steps, x = r.x + r.w / 2; const std::string nm = gg::INFO[p].name, tx = gg::text(p, v);
        if (large) { const int y = r.y + 62, kx = r.x + 74, kd = kindOf(p); blocks(kx, y, 52, v, bip(p), st > 0, colourOf(kd), hot, 3); cap(true, kx, y, v, kd); text(nm, kx + 68, y - 4, 1, hot ? 0xffffe2a0 : 0xffe2e0ea); text(tx, kx + 68, y + 20, 1, hot ? 0xffffffff : 0xffffb45a); return; }
        const int y = r.y + 46; text(nm, x, r.y + 13, 3, hot ? 0xffffe2a0 : 0xffe2e0ea, 1); cap(false, x, y, v, kindOf(p)); text(tx, x, r.y + 88, textW(tx, 3) <= r.w - 1 ? 3 : 0, hot ? 0xffffffff : 0xffffb45a, 1);
    }
    void frameButton(R r, const std::string &t, bool on, bool hot, int font = 1, int mid = 0, bool edge = false)
    {   /* the panel's own frame, glowing when on, its light brightest in the middle */
        if (!mid) mid = r.y + r.h / 2;
        for (int y = r.y - 1; y < r.y + r.h + 3; ++y) for (int x = r.x; x < r.x + r.w; ++x) { u32 &p = panel[(size_t)(y * W + x)]; const int l = (int)((p >> 16 & 255) + (p >> 8 & 255) + (p & 255)) / 3; if (on) p = l > 34 ? 0xff000000u | (u32)cl(l * 2 + 40) << 16 | (u32)cl(l + 10) << 8 | (u32)(l / 6) : [&] { const float dx = std::fabs((float)(x - r.x - r.w / 2)) / (float)r.w * 2, dy = std::fabs((float)(y - mid)) / (float)r.h * 2; const int g = (int)(62 * std::max(0.0f, 1 - dx * dx * .75f - dy * dy * .6f)); return 0xff000000u | (u32)(16 + l / 2 + g) << 16 | (u32)(8 + l / 3 + g * 2 / 5) << 8 | (u32)(6 + g / 10); }(); else if (hot) add(p, 14, 13, 18); }
        if (edge) for (int y = r.y - 1; y < r.y + r.h + 3; ++y) for (int x = r.x; x < r.x + r.w; ++x) { const int d = std::min({y - r.y + 1, r.y + r.h + 2 - y, x - r.x, r.x + r.w - 1 - x}); if (d < 2) panel[(size_t)(y * W + x)] = d ? 0xff8a4c12u : 0xff2a1606u; }
        text(t, r.x + r.w / 2, mid + 7, font, on ? 0xffffb82e : hot ? 0xffffffff : 0xffdcdae6, 1);
    }
    void drawPanel(const State &s)
    {
        panel = main.p; for (auto &p : panel) p |= 0xff000000u;
        /* left: the views, two switches, the master */
        static const char *const N[6] = {"MAIN", "ROOMS", "MODULATION", "SNAPSHOTS", "HOLD", "FREEZE"};
        const bool on[6] = {s.view == MAIN, s.view == ROOMV, s.view == MODUL, s.view == SNAPS, s.val[gg::HOLD] > .5f, s.val[gg::FREEZE] > .5f};
        for (int i = 0; i < 6; ++i) frameButton(nav(i), N[i], on[i], s.hotButton == i, 1, navMid(i));
        { const bool h = s.hot == gg::VOLUME; const int x = 75, y = 594; text("MASTER", x, 537, 1, 0xffe2e0ea, 1); blocks(x, y, 52, s.val[gg::VOLUME], false, false, colourOf(12), h, 3); cap(true, x, y, s.val[gg::VOLUME], 12); text(gg::text(gg::VOLUME, s.val[gg::VOLUME]), x, 671, 1, h ? 0xffffffff : 0xffffb45a, 1); }
        for (int y = 0; y < tag.h; ++y) for (int x = 0; x < tag.w; ++x) { const u32 c = tag.at(x, y); const int a = (int)(c >> 24); if (!a) continue; u32 &p = panel[(size_t)((743 - tag.h / 2 + y) * W + 75 - tag.w / 2 + x)]; const int v = 176 * a / 255; p = 0xff000000u | (u32)std::max(v, (int)(p >> 16 & 255)) << 16 | (u32)std::max(v, (int)(p >> 8 & 255)) << 8 | (u32)std::max(v * 26 / 25, (int)(p & 255)); }
        /* right */
        { const bool h = s.hot == gg::WRATH; text("WRATH", 1217, 243, 1, h ? 0xffffe2a0 : 0xffe2e0ea, 1); text(gg::text(gg::WRATH, s.val[gg::WRATH]), 1217, 402, 1, s.val[gg::WRATH] > .5f ? 0xffff6a3a : h ? 0xffffffff : 0xffffb45a, 1);
            for (int i = 0; i < 90; ++i) for (int j = 0; j < 5; ++j) panel[(size_t)((414 + j) * W + 1172 + i)] = i <= (int)(s.val[gg::WRATH] * 90) && s.val[gg::WRATH] > .003f ? (j == 0 ? 0xffffa050 : 0xffe05a1c) : 0xff24222a; }
        text("RANDOMIZE", dice().x + dice().w / 2, dice().y + 26, 1, s.hotButton == 20 ? 0xffffffff : 0xffffe2a0, 1);
        frameButton({mode().x + 3, mode().y + 3, mode().w - 8, 30}, gg::text(gg::MODE, s.val[gg::MODE]), true, s.hotButton == 21, 1, 0, true);
        auto line = [&](const char *n, int p, R r) { const bool h = s.hot == p; text(n, r.x + 5, r.y + 23, 0, h ? 0xffffe2a0 : 0xffb4b2c4); text(gg::text(p, s.val[p]), r.x + r.w - 6, r.y + 24, 3, h ? 0xffffffff : 0xffffb45a, 2); };
        line("TEMPO", gg::TEMPO, tempo()); line("SPLIT", gg::SPLIT, split());
        /* the bar: preset, the two chips, QUEST between them */
        auto pickr = [&](R r, const std::string &a, const std::string &b, bool h, const char *k) { text("<", r.x + 9, r.y + 24, 1, 0xffff9a30, 1); text(">", r.x + r.w - 9, r.y + 24, 1, 0xffff9a30, 1); const int x = r.x + r.w / 2; fit(a, x, r.y + (b.empty() ? 24 : 17), r.w - 60, h ? 0xffffffff : 0xffffe2a0); if (!b.empty()) text(b, x, r.y + 30, 0, 0xffa4a2ba, 1); if (k) text(k, r.x + 26, r.y + 24, 1, 0xff8c8aa2, 1); };
        pickr(bar(0), s.preset.empty() ? "INIT" : s.preset, "PRESET", s.hotButton == 30, nullptr);
        const int ca = gg::pick(s.val[gg::CHIP_A], gg::NCHIP), cb = gg::pick(s.val[gg::CHIP_B], gg::NCHIP);
        pickr(bar(1), gg::CHIPS[ca].name, gg::CHIPS[ca].sub, s.hot == gg::CHIP_A, "A"); pickr(bar(3), gg::CHIPS[cb].name, gg::CHIPS[cb].sub, s.hot == gg::CHIP_B, "B");
        { const R r = bar(2); const float q = s.val[gg::QUEST]; const int x0 = r.x + 20, w = r.w - 40, hx = x0 + (int)(q * (float)w); const bool h = s.hot == gg::QUEST; text("A", r.x + 6, r.y + 28, 1, 0xff8c8aa2, 1); text("B", r.x + r.w - 6, r.y + 28, 1, 0xff8c8aa2, 1); text("QUEST", r.x + r.w / 2, r.y + 11, 0, h ? 0xffffe2a0 : 0xffb4b2c4, 1);
            for (int i = 0; i < w; ++i) for (int j = 0; j < 4; ++j) panel[(size_t)((r.y + 20 + j) * W + x0 + i)] = i <= hx - x0 ? (j ? 0xffd8701cu : 0xffffa048u) : (j ? 0xff24222au : 0xff17161cu);
            for (int j = -6; j < 10; ++j) for (int i = -5; i <= 5; ++i) { const bool e = j == -6 || i == -5, d = j == 9 || i == 5; panel[(size_t)((r.y + 20 + j) * W + hx + i)] = i == 0 ? 0xffffa030u : e ? 0xffb8b6c4u : d ? 0xff1a1920u : 0xff5c5a68u; } }
        if (s.view == ROOMV) { drawRoomPanel(s); return; }
        for (int i = 0; i < 8; ++i) {
            const R c = cell(i); const int x = c.x + c.w / 2; std::string t, w; int first = -1;
            if (s.view == MAIN) { t = ROOMS[i].place; w = ROOMS[i].what; first = ROOMS[i].first; }
            else if (s.view == MODUL) { t = OMEN_NAME[i % 4]; if (i < 4) { first = gg::OMEN + 4 * i; w = "LFO"; } else t += " MOVES " + gg::text(gg::OMEN + 4 * (i - 4) + 3, s.val[gg::OMEN + 4 * (i - 4) + 3]); }
            else { t = "SNAPSHOT " + std::to_string(i + 1); }
            if (w.empty()) fit(t, x, c.y + 28, 190, 0xffe8e6f0); else { const int a = textW(t, 1), b = textW(w, 0), x0 = x - (a + 8 + b) / 2; text(t, x0, c.y + 28, 1, 0xffe8e6f0); text(w, x0 + a + 8, c.y + 27, 0, 0xffff9a30); }
            if (first >= 0) for (int k = 0; k < 4; ++k) knob(first + k, knobArea(i, k), s, false);
            else if (s.view == MODUL) { const int o = gg::OMEN + 4 * (i - 4); const bool z = s.val[o + 2] < .005f; text(gg::text(o + 1, s.val[o + 1]), x, c.y + 212, 1, 0xffffb45a, 1); const std::string rt = gg::text(o, s.val[o]); text(rt.find("HZ") == std::string::npos ? "EVERY " + rt : rt, x, c.y + 236, 1, 0xffd8d6e2, 1); text(z ? "ASLEEP: TURN POWER UP" : "AWAKE", x, c.y + 260, 3, z ? 0xff8c8aa2 : 0xffff9a30, 1); }
            else { text(s.snapHas[i] ? s.snapName[i] : "EMPTY", x, c.y + 208, 1, s.snapHas[i] ? (s.snapNow == i ? 0xffffc040 : 0xffe2e0ea) : 0xff7c7a90, 1); for (int b = 0; b < 2; ++b) { const R q = snapButton(i, b); const bool h = s.hotButton == 40 + i * 2 + b, en = b == 1 || s.snapHas[i]; for (int y = 0; y < q.h; ++y) for (int xx = 0; xx < q.w; ++xx) { const bool e = y < 2 || xx < 2, d = y >= q.h - 2 || xx >= q.w - 2; panel[(size_t)((q.y + y) * W + q.x + xx)] = e ? 0xff76748au : d ? 0xff1c1b22u : h && en ? 0xff413f4cu : 0xff2a2932u; } text(b ? "SAVE" : "LOAD", q.x + q.w / 2, q.y + 22, 1, en ? 0xffe8e6f0 : 0xff5c5a6a, 1); } }
        }
    }
public:
    static R snapButton(int i, int b) { const R c = cell(i); return {c.x + 26 + b * 100, c.y + 224, 92, 34}; }
private:
    /* one big frame out of a small one: its corners, its sides repeated */
    void drawRoomPanel(const State &s)
    {
        const R c = cell(0); const int X = 157, Y = 172, w = 988, top = 38, ph = 398, kh = 126, bot = 13;
        const auto line = [&](int sy, int dy) { const u32 *q = &main.p[(size_t)((c.y + sy) * W + c.x)]; u32 *o = &panel[(size_t)((Y + dy) * W + X)]; for (int x = 0; x < w; ++x) o[x] = 0xff000000u | (x < 100 ? q[x] : x >= w - 100 ? q[c.w - (w - x)] : q[100 + (x - 100) % 44]); };
        int d = 0; for (int y = 0; y < top; ++y) line(y, d++); for (int y = 0; y < ph; ++y) { const int q = y % 280; line(39 + (q < 140 ? q : 279 - q), d++); } for (int y = 180; y < 187; ++y) line(y, d++); for (int y = 0; y < kh; ++y) { const int q = y % 170; line(188 + (q < 85 ? q : 169 - q), d++); } for (int y = 275; y < 275 + bot; ++y) line(y, d++);
        const int rm = s.walkTo >= 0 ? s.walkTo : s.room; const std::string t = ROOMS[rm].place; const int x0 = 651 - (textW(t, 1) + 10 + textW(ROOMS[rm].what, 0)) / 2; text(t, x0, Y + 28, 1, 0xffe8e6f0); text(ROOMS[rm].what, x0 + textW(t, 1) + 10, Y + 27, 0, 0xffff9a30);
        for (int k = 0; k < 4; ++k) knob(ROOMS[rm].first + k, roomKnob(k), s, true);
    }

    /* ---- the title: its torches burn, then through the arch */
    std::vector<u8> titleL; std::vector<u32> titleB;
    void title(const State &s)
    {
        static const float F[4][4] = {{38, 164, 23, 58}, {601, 164, 23, 58}, {187, 117, 11, 30}, {454, 117, 11, 30}}; const int w = 640, h = 360; const float T = (float)std::fmod(s.t, 600.0);
        if (titleL.empty()) { titleL.resize((size_t)(w * h)); for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) { float e = 0; for (auto &q : F) e += std::exp(-std::hypot((float)x - q[0], (float)y - q[1]) / (q[2] * 3.6f)) * q[2] / 23; titleL[(size_t)(y * w + x)] = (u8)std::min(255.0f, e * 105); } titleB.resize((size_t)(w * h)); }
        const float done = 1 - s.splash, z = fl((done - .62f) / .38f), fade = fl(done * 9), f0 = flick(s.t, 91);
        for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) { float u = (float)x; for (auto &q : F) { const float d = (float)x - q[0]; if (d > -q[2] && d < q[2] && (float)y > q[1] - q[3] * .7f && (float)y < q[1] + q[3] * .42f) { const float e = 1 - std::fabs(d) / q[2], hh = (q[1] + q[3] * .42f - (float)y) / q[3]; u += (std::sin((float)y * .2f + T * 9 + q[0]) * 2.4f + std::sin((float)y * .11f - T * 14) * 2) * hh * e * q[2] / 23; } }
            const size_t o = (size_t)(y * w + x); const u32 p = splash.p[(size_t)(y * w + std::clamp((int)u, 0, w - 1))]; const float l = (.70f + (float)titleL[o] / 128.0f * f0) * fade * (1 - z * z); titleB[o] = 0xff000000u | (u32)cl((int)((float)(p >> 16 & 255) * l)) << 16 | (u32)cl((int)((float)(p >> 8 & 255) * l)) << 8 | (u32)cl((int)((float)(p & 255) * l)); }
        const float e = z * z * (3 - 2 * z), sc = 2 * (1 + (s.still ? 0 : e * e * 5)), bob = std::fabs(std::sin(z * 9)) * 10;
        for (int y = 0; y < H; ++y) { const int v = (int)std::floor(((float)y - 40 - 472 - bob) / sc + 236); u32 *o = &px[(size_t)(y * W)]; if (v < 0 || v >= h) { std::fill(o, o + W, 0xff000000u); continue; } const u32 *q = &titleB[(size_t)(v * w)]; for (int x = 0; x < W; ++x) { const int uu = (int)(((float)x - 640) / sc + 320); o[x] = uu >= 0 && uu < w ? q[uu] : 0xff000000u; } }
    }
};
} // namespace dg
