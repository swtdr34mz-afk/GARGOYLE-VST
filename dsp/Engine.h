/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 swtdr34mz (GARGOYLE) */
/* GARGOYLE's sound. Two chips (Chips.h) a voice, QUEST between them; HORDE: their detuned copies; SIGIL: the chip's
 * arpeggio, MELT lets its steps flow into each other until they stand as a chord; TORCH: a ladder of two state variable
 * filters; WEIGHT: a soft drive inside each voice (chords never grind against each other). Then an echo that turns to fog,
 * a hall, GHOSTS (quiet notes out of the held chord, octaves above, that rise and sink by themselves), a GROOVE of dungeon
 * noises with a pump, four OMEN LFOs.
 * What keeps it clear: only the lowest note owns the bass (one SUB, mono), every other voice gives way below it; echo and
 * hall get nothing under 170 Hz and step back while the dry sound is loud; the lows stay in the middle.
 * What keeps it kind to the ears: band-limited waves, a guard on the highs, no DC, a limiter that looks ahead at -3 dBFS. */
#pragma once
#include "Chips.h"
#include "swtd_hall.h"
#include <array>
#include <cstring>
#include <memory>

namespace gg
{
constexpr float PI2 = 6.28318530718f;
inline float smooth01(float x) { x = std::clamp(x, 0.0f, 1.0f); return x * x * (3 - 2 * x); }
inline float drive(float x) { return x / std::sqrt(1.0f + x * x); }

struct Rng {
    uint32_t s = 0x9E3779B9u;
    float uni() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return (float)(s >> 8) / 16777216.0f; }
    float bi() { return uni() * 2 - 1; }
};

/* a value that wanders: two slow sines that never meet again */
struct Wander {
    float a = 0, b = 0, fa = .1f, fb = .17f;
    void seed(Rng &r, float hz) { a = r.uni(); b = r.uni(); fa = hz * (.7f + .6f * r.uni()); fb = hz * 1.618f * (.7f + .6f * r.uni()); }
    float step(float dt) { a += fa * dt; b += fb * dt; a -= std::floor(a); b -= std::floor(b); return .6f * std::sin(PI2 * a) + .4f * std::sin(PI2 * b); }
};

struct Svf {                                            /* two channels, topology-preserving */
    float z1[2] = {}, z2[2] = {};
    float lp(int c, float x, float g, float k, float h) { const float hp = (x - (k + g) * z1[c] - z2[c]) * h, bp = g * hp + z1[c], l = g * bp + z2[c]; z1[c] = g * hp + bp; z2[c] = g * bp + l; return l; }
    float hp(int c, float x, float g, float k, float h) { const float p = (x - (k + g) * z1[c] - z2[c]) * h, bp = g * p + z1[c], l = g * bp + z2[c]; z1[c] = g * p + bp; z2[c] = g * bp + l; return p; }
    float bp(int c, float x, float g, float k, float h) { const float p = (x - (k + g) * z1[c] - z2[c]) * h, b = g * p + z1[c], l = g * b + z2[c]; z1[c] = g * p + b; z2[c] = g * b + l; return b; }
};

class Engine
{
public:
    static constexpr int NV = 8, B = 32, MAXT = 12, MAXU = 4, NG = 5;
    struct Transport { bool playing = false; double ppq = 0; double bpm = 0; };   /* bpm 0: the TEMPO knob */

    explicit Engine(const ChipTables &t, uint32_t seed = 0) : tab(t) { rng.s ^= seed; for (int i = 0; i < NP; ++i) want[i] = cur[i] = INFO[i].def; }

    /* ------------------------------------------------ what the dungeon sees (written after each block, read loosely) */
    struct View {
        float level = 0, low = 0, high = 0, gate = 0, sub = 0, duck = 0, ghost = 0, arp = 0;
        float omen[NOMEN] = {};
        int thump = 0, tick = 0, tone = 0, notes = 0, voices = 0;
    } view;

    void prepare(double rate)
    {
        sr = (float)rate; isr = 1.0f / sr;
        ecN = (int)(sr * 6.2f) + 8;
        for (auto &e : ec) e.assign((size_t)ecN, 0.0f);
        static const int D[4] = {331, 557, 811, 1153};
        for (int c = 0; c < 2; ++c) for (int i = 0; i < 4; ++i) df[c][i].assign((size_t)((float)(D[i] + c * 37) * sr / 44100.0f) + 2, 0.0f);
        hall.prepare(sr, 1.6f);
        laN = std::max(16, (int)std::lround(.0015f * sr));
        for (auto *v : {&laL, &laR}) v->assign((size_t)laN, 0.0f);
        laG.assign((size_t)laN, 1.0f); laQ.assign((size_t)laN + 2, {});
        reset();
    }
    int accidents = 0;                                   /* broken numbers caught (the tests want none) */
    int latency() const { return laN - 1; }

    void reset()
    {
        for (auto &v : vs) { v = Voice(); for (auto &l : v.o) for (auto &t : l) for (auto &o : t) { o.ph = rng.uni(); o.w.seed(rng, .11f); } v.wf.seed(rng, .07f); v.wp.seed(rng, .05f); v.wr.seed(rng, .04f); }
        for (auto &g : gh) g = Ghost();
        for (auto &e : ec) std::fill(e.begin(), e.end(), 0.0f);
        for (auto &c : df) for (auto &d : c) std::fill(d.begin(), d.end(), 0.0f);
        hall.clear();
        if (leaving) std::copy(next, next + NP, want);
        leaving = false; door = 1; ecAge = ecN;
        heldN = physN = 0; last = -1; ecW = 0; std::memset(dfW, 0, sizeof dfW);
        std::fill(laL.begin(), laL.end(), 0.0f); std::fill(laR.begin(), laR.end(), 0.0f); std::fill(laG.begin(), laG.end(), 1.0f);
        laH = laT = 0; laAt = 0; laClock = 0; laSum = laN; limG = 1;
        sendHp = wetHp = Svf(); bassS = Svf(); tickF = Svf(); broken = false;
        for (float *p : {dcX, dcY, hfL, ecLp, ecHp}) p[0] = p[1] = 0;
        hfE = 0; hfG = 1; dryE = 0; subE = 0; subPh = 0; quiet = 1 << 30;
        th = {}; tk = {}; to = {}; thA = tkA = toA = tkX = tkP = pumpS = 0;
        /* (everything that remembers: whatever broke must not come back) */
        for (int i = 0; i < NOMEN; ++i) { chaosY[i] = .31f + .13f * (float)i; omX[i] = chaosY[i]; omV[i] = omS[i] = omT[i] = chaosT[i] = 0; omPh[i] = 0; }
        polyG = 1; breathMod = bw0 = 1; tuneMod = pressS = press = bendS = bendTo = cutS = 0; arpPh = 0; portS = -12; subF = 40; hallT = 3; ecD = ecNew = 0; ecX = 1; fzS = 0; g0v = -1; grStep = -1; ghWait = 0;
        std::copy(want, want + NP, cur);
    }
    void set(int p, float v) { (leaving ? next : want)[p] = v; }
    /* another preset: call it before its knobs come in. The old sound goes in 40 ms with its own knobs, echo, hall and ghosts are
       emptied, and the keys still down begin again in the new sound */
    void change() { if (idle() || on(FREEZE)) return;   /* (FREEZE: the frozen drone stays on purpose) */
        if (!leaving) { std::copy(want, want + NP, next); leaving = true; } }
    float get(int p) const { return want[p]; }

    /* ------------------------------------------------------------------------------------------------- the keys --- */
    void noteOn(int n, float vel)
    {
        quiet = 0;
        ++view.notes;
        const bool hold = on(HOLD);
        if (hold && physN == 0) letGo();                 /* a new chord takes the old one's place */
        for (int i = 0; i < physN; ++i) if (phys[i] == n) { for (; i + 1 < physN; ++i) phys[i] = phys[i + 1]; --physN; break; }
        if (physN < 32) phys[physN++] = n;
        start(n, vel);
        last = n;
    }
    void noteOff(int n)
    {
        for (int i = 0; i < physN; ++i) if (phys[i] == n) { for (; i + 1 < physN; ++i) phys[i] = phys[i + 1]; --physN; break; }
        if (sustain || on(HOLD)) return;
        stop(n);
    }
    void pedal(bool d) { sustain = d; if (!d && !on(HOLD)) releaseUnheld(); }
    void allOff() { physN = 0; sustain = false; letGo(); }
    void pressure(float p) { press = p; }
    void bend(float semis) { bendTo = semis; }
    void cc74(float v) { cutCc = v; }                    /* -1 .. 1 round the TORCH knob */
    void setHold(bool h)                                 /* the torch in the panel: on without a key, the drone starts by itself */
    {
        if (leaving) return;                             /* (it is asked again with every block) */
        if (h && !holdWas && physN == 0 && !sounding()) start(last >= 0 ? last : 36, .7f), quiet = 0, ++view.notes;
        if (!h && holdWas && !sustain) releaseUnheld();
        holdWas = h;
    }
    bool sounding() const { for (auto &v : vs) if (v.gate) return true; return false; }
    bool idle() const { return quiet > (int)(sr * 1.5f) && !sounding(); }

    /* ------------------------------------------------------------------------------------------------- the sound --- */
    void render(float *L, float *R, int n, const Transport &tr)
    {
        if (idle() && !on(HOLD) && !(tr.playing && pick(want[STYLE], NSTYLE) > 0)) { std::memset(L, 0, sizeof(float) * (size_t)n); std::memset(R, 0, sizeof(float) * (size_t)n); idleView(); std::copy(want, want + NP, cur); return; }
        Transport t = tr;
        const double bpm = tr.bpm > 0 ? tr.bpm : (double)tempoBpm(want[TEMPO]);
        for (int at = 0; at < n;) {
            const int m = std::min(B, n - at);
            block(L + at, R + at, m, t, (float)bpm);
            if (leaving || door < 1) {
                const float st = isr / (leaving ? -.04f : .012f);
                for (int i = 0; i < m; ++i) { door = std::clamp(door + st, 0.0f, 1.0f); const float g = smooth01(door); L[at + i] *= g; R[at + i] *= g; }
                if (leaving && door <= 0) arrive();
            }
            t.ppq += (double)m * bpm / 60.0 / (double)sr;
            at += m;
        }
    }

private:
    bool leaving = false; float door = 1, next[NP] = {}; int ecAge = 0;   /* ecAge: how much of the echo's memory is of now */
    void arrive()
    {
        leaving = false; std::copy(next, next + NP, want);
        int nt[NV]; float vl[NV]; int k = 0;
        for (int round = 0; round < NV; ++round) { Voice *o = nullptr; for (auto &v : vs) if (v.gate && (!o || v.age < o->age)) o = &v; if (!o) break; nt[k] = o->note; vl[k++] = o->vel; o->gate = false; }
        for (auto &v : vs) { v.used = v.gate = false; v.amp = v.env = 0; }
        for (auto &g : gh) g.t = 1;
        for (auto &c : df) for (auto &d : c) std::fill(d.begin(), d.end(), 0.0f);
        hall.clear(); ecAge = 0; ecD = ecNew = 0; ecX = 1; hallT = decaySec(want[DECAY]); g0v = -1; g0w = want[WIDTH];
        sendHp = wetHp = Svf(); bassS = Svf(); tickF = Svf(); th = {}; tk = {}; to = {}; thA = tkA = toA = pumpS = 0;
        for (float *p : {dcX, dcY, hfL, ecLp, ecHp}) p[0] = p[1] = 0;
        hfE = 0; hfG = 1; dryE = 0; subE = 0; polyG = 1; ghWait = .5f;
        std::copy(want, want + NP, cur); chip[0] = chip[1] = -1; chipG = 1;
        if (k) last = -1;
        for (int i = 0; i < k; ++i) { start(nt[i], vl[i]); last = nt[i]; }   /* (no glide out of the old sound) */
    }
    struct Osc { float ph = 0, inc = 0, gL = 0, gR = 0; Wander w; };
    struct Voice {
        bool gate = false, used = false;
        int note = 0; uint32_t age = 0;
        float env = 0, vel = .7f, pitch = 0, hpG = 0;
        float layer[2] = {-1, -1}, amp = 0, g = 0, k = 1, rune[2] = {0, 0}, bits = -1, dr = 0;
        Osc o[2][MAXT][MAXU];
        float pL = -1, pR = -1;                /* WANDER's place left to right */
        Svf f1, f2, hp;
        Wander wf, wp, wr;
        bool fresh = true;
    };
    struct Ghost { float ph = 0, inc = 0, t = 1, dur = 1, amp = 0, pan = 0; int chip = 0; };   /* (it keeps the chip it was born with) */
    struct Hit { float e = 0, d = 0, ph = 0, f = 0, f0 = 0, s = 0; int chip = 0; };

    const ChipTables &tab;
    float sr = 48000, isr = 1 / 48000.0f, want[NP], cur[NP], eff[NP] = {};
    std::array<Voice, NV> vs;
    std::array<Ghost, NG> gh;
    int phys[32] = {}, physN = 0, heldN = 0, last = -1;
    uint32_t clock = 0;
    bool sustain = false, holdWas = false;
    float press = 0, pressS = 0, bendTo = 0, bendS = 0, cutCc = 0, cutS = 0;
    Rng rng;
    float arpPh = 0, polyG = 1, subPh = 0, subF = 40, subE = 0, subA = 0;
    std::vector<float> ec[2], df[2][4];
    int ecN = 0, ecW = 0, dfW[2][4] = {};
    float ecD = 0, ecNew = 0, ecX = 1, ecLp[2] = {}, ecHp[2] = {}, dryE = 0, hallT = 3;
    swtd::Hall hall;
    Svf sendHp, wetHp, bassS, tickF;
    float omPh[NOMEN] = {}, omV[NOMEN] = {}, omS[NOMEN] = {}, omT[NOMEN] = {}, omX[NOMEN] = {.1f, .37f, .52f, .71f};
    int omC[NOMEN] = {-1, -1, -1, -1};
    float tuneMod = 0, breathMod = 0;
    double grPos = 0; int grStep = -1; float pumpS = 0;
    Hit th, tk, to;
    float ghWait = 0;
    std::vector<float> laL, laR, laG; std::vector<std::pair<float, int64_t>> laQ;
    int laN = 64, laAt = 0; size_t laH = 0, laT = 0; int64_t laClock = 0; double laSum = 64; float limG = 1;
    float dcX[2] = {}, dcY[2] = {}, hfL[2] = {}, hfE = 0, hfG = 1;
    int quiet = 1 << 30;
   
    bool on(int p) const { return want[p] > .5f; }
    int mode() const { return pick(want[MODE], 3); }

    void letGo() { for (auto &v : vs) v.gate = false; }
    void releaseUnheld() { for (auto &v : vs) if (v.gate) { bool h = false; for (int i = 0; i < physN; ++i) h |= phys[i] == v.note; if (!h) v.gate = false; }
        if (mode() == 0 && physN) start(phys[physN - 1], .7f); }
    void stop(int n)
    {
        for (auto &v : vs) if (v.gate && v.note == n) {
            if (mode() == 0 && physN) { v.note = phys[physN - 1]; last = v.note; return; }    /* DRONE: back to the key still down */
            v.gate = false;
        }
    }
    void start(int n, float vel)
    {
        Voice *v = nullptr;
        if (mode() == 0) {                               /* DRONE: one voice, it glides on */
            for (auto &x : vs) if (x.gate) { if (!v) v = &x; else x.gate = false; }
            if (v) { v->note = n; v->vel = vel; v->age = ++clock; return; }
        }
        for (auto &x : vs) if (x.used && x.note == n) { v = &x; break; }
        if (!v) for (auto &x : vs) if (!x.used) { v = &x; break; }
        if (!v) {                                        /* all busy: the quietest released one, else the oldest but the lowest */
            float q = 1e9f;
            for (auto &x : vs) if (!x.gate && x.env * x.amp < q) { q = x.env * x.amp; v = &x; }
            if (!v) { int lo = 999; for (auto &x : vs) lo = std::min(lo, x.note); uint32_t a = ~0u; for (auto &x : vs) if (x.note != lo && x.age < a) { a = x.age; v = &x; } if (!v) v = &vs[0]; }
        }
        const float from = last >= 0 && cur[CREEP] > .005f ? (v->used ? v->pitch : (float)last) : (float)n;
        if (!v->used) { v->fresh = true; v->env = 0; v->f1 = v->f2 = v->hp = Svf(); v->pitch = from; }
        v->used = v->gate = true; v->note = n; v->vel = vel; v->age = ++clock;
        if (cur[CREEP] <= .005f) v->pitch = v->fresh ? (float)n : v->pitch;
    }

    float omenShape(int i, int s, float ph, int cyc)
    {
        if (cyc != omC[i]) { omC[i] = cyc; omS[i] = omT[i]; omT[i] = rng.bi(); }
        switch (s) {
        case 0: return std::sin(PI2 * ph);
        case 1: return ph < .5f ? 4 * ph - 1 : 3 - 4 * ph;
        case 2: { const float x = ph < .85f ? ph / .85f : 1 - (ph - .85f) / .15f; return 2 * x * x - 1; }
        case 3: { const float x = ph < .1f ? ph / .1f : 1 - (ph - .1f) / .9f; return 2 * x * x - 1; }
        case 4: return std::clamp(std::sin(PI2 * ph) * 6.0f, -1.0f, 1.0f);
        case 5: { const float x = ph * 6, k = std::floor(x), u = smooth01((x - k) * 5); static const float S[7] = {-1, -.2f, .4f, 1, .2f, -.5f, -1}; return S[(int)k % 6] + (S[(int)k % 6 + 1] - S[(int)k % 6]) * u; }
        case 6: return omS[i] + (omT[i] - omS[i]) * smooth01(ph * 6);
        case 7: return omS[i] + (omT[i] - omS[i]) * smooth01(ph);
        case 8: { auto b = [](float x, float w) { return std::exp(-x * x / (w * w)); }; return -1 + 2 * std::min(1.0f, b(ph - .12f, .05f) + .7f * b(ph - .34f, .06f)); }
        default: { return omX[i] * 2 - 1; }
        }
    }

    void idleView() { view.level *= .9f; view.low *= .9f; view.high *= .9f; view.gate = 0; view.sub = 0; view.duck = 0; view.ghost *= .9f; view.voices = 0; }

    float read(const float *t, int n, float ph) const { const float x = ph * (float)n; const int i = (int)x; return t[i] + (t[i + 1] - t[i]) * (x - (float)i); }

    void block(float *L, float *R, int n, const Transport &tr, float bpm)
    {
        const float dt = (float)n * isr;
        /* ---- the knobs glide (CREEP slows them too, so a snapshot melts into the next) */
        const float cr = want[CREEP], ks = 1 - std::exp(-dt / (.02f + 2.5f * cr * cr * cr));
        for (int p = 0; p < NP; ++p) cur[p] = INFO[p].steps ? want[p] : cur[p] + (want[p] - cur[p]) * (p == VOLUME || p == WRATH ? 1 - std::exp(-dt / .02f) : ks);
        std::copy(cur, cur + NP, eff);
        pressS += (press - pressS) * (1 - std::exp(-dt / .03f));
        bendS += (bendTo - bendS) * (1 - std::exp(-dt / .008f));
        cutS += (cutCc - cutS) * (1 - std::exp(-dt / .02f));
        /* ---- OMEN */
        tuneMod = 0; float breath = 0;
        for (int i = 0; i < NOMEN; ++i) {
            const int o = OMEN + 4 * i;
            const Rate &r = RATES[pick(want[o], NRATE)];
            const float hz = r.beats > 0 ? bpm / 60.0f / r.beats : r.hz;
            if (r.beats > 0 && tr.playing) { const double c = tr.ppq / (double)r.beats; const float ph = (float)(c - std::floor(c)); float d = ph - omPh[i]; d -= std::round(d); omPh[i] += d * (1 - std::exp(-dt / .01f)) + hz * dt * .0f; }
            else omPh[i] += hz * dt;
            const float fl = std::floor(omPh[i]); omPh[i] -= fl; if (fl != 0) ++cyc[i];
            { float &x = omX[i]; chaosT[i] += hz * dt * 4; if (chaosT[i] >= 1) { chaosT[i] -= 1; chaosY[i] = std::clamp(3.83f * chaosY[i] * (1 - chaosY[i]) + .002f * rng.uni(), .02f, .98f); } x += (chaosY[i] - x) * (1 - std::exp(-dt * hz * 6)); }
            const float v = omenShape(i, pick(want[o + 1], NSHAPE), omPh[i], cyc[i]);
            omV[i] += (v - omV[i]) * (1 - std::exp(-dt / .004f));
            const float a = omV[i] * cur[o + 2];
            view.omen[i] = omV[i];
            const int pt = pick(want[o + 3], NPATH), pp = PATH_P[pt];
            if (pp >= 0) eff[pp] = std::clamp(eff[pp] + a * .5f, 0.0f, 1.0f);
            else if (pp == -1) tuneMod += a * a * (a < 0 ? -1.0f : 1.0f) * 2.0f;
            else breath += .5f * (a - cur[o + 2]);         /* only downwards: it never gets louder */
        }
        breathMod += (std::clamp(1.0f + breath, .02f, 1.0f) - breathMod);
        /* ---- WRATH: everything a little angrier, no louder */
        const float w = cur[WRATH];
        auto up = [&](int p, float a) { eff[p] = std::clamp(eff[p] + a * w, 0.0f, 1.0f); };
        up(TORCH, .20f); up(WEIGHT, .60f); up(BITS, .35f); up(HORDE, .35f); up(FLAME, .15f); up(DEPTHS, .10f); up(WANDER, .2f); up(RUNE, .25f); up(MIRROR, .25f);
        eff[TORCH] = std::clamp(eff[TORCH] + cutS * .35f + pressS * cur[TOUCH] * .22f, 0.0f, 1.0f);

        /* ---- GROOVE */
        const int style = pick(want[STYLE], NSTYLE);
        const bool any = sounding();
        if (tr.playing) grPos = tr.ppq * 4.0; else grPos += (double)(bpm / 60.0f * 4 * dt);
        const int step = (int)std::floor(grPos);
        int lowest = 999; for (auto &v : vs) if (v.gate) lowest = std::min(lowest, v.note);
        if (style > 0 && (any || tr.playing) && step != grStep) hitStep(style, ((step % 16) + 16) % 16, lowest < 999 ? lowest : (last >= 0 ? last : 36));
        grStep = step;

        /* ---- the voices */
        float mix[2][B] = {}, dry[2][B];
        const float at = attackSec(cur[AWAKEN]), rl = releaseSec(cur[SLUMBER]);
        const float kA = 1 - std::exp(-dt * 2.2f / at), kR = std::exp(-dt * 4.6f / rl);
        const float gl = creepSec(cur[CREEP]), kG = gl <= 0 ? 1.0f : 1 - std::exp(-dt * 3.0f / gl);
        const Sigil &sg = SIGILS[pick(want[SIGIL], NSIGIL)];
        const int oct = 1 + pick(want[OCTAVES], 3), nt = std::min(MAXT, sg.n == 1 && oct == 1 ? 1 : sg.n * oct), nu = nt == 1 ? MAXU : nt <= 3 ? 2 : 1;
        arpPh += speedHz(cur[SPEED]) * dt / (float)nt; arpPh -= std::floor(arpPh);
        view.arp = arpPh;
        float tw[MAXT] = {}, tsum = 0;
        for (int i = 0; i < nt; ++i) {
            if (nt == 1) { tw[0] = 1; tsum = 1; break; }
            float d = std::fabs(arpPh * (float)nt - (float)i); d = std::min(d, (float)nt - d);
            const float mel = eff[MELT], e = std::max(mel * .6f + .02f, .006f * speedHz(cur[SPEED])), h = .5f + mel * mel * (float)nt * .5f;
            tw[i] = std::max(smooth01((h + e - d) / (2 * e)), smooth01((mel - .8f) * 5));
            tsum += tw[i] * tw[i];
        }
        for (int i = 0; i < nt; ++i) tw[i] /= std::sqrt(std::max(.5f, tsum));
        const int portal = PORTALS[pick(want[PORTAL], NPORTAL)];
        portS += ((float)portal - portS) * (1 - std::exp(-dt / .04f));
        const float tune = (cur[TUNE] - .5f) * 2.0f + tuneMod + bendS;
        const float ho = eff[HORDE], wa = eff[WANDER], spread = eff[WIDTH];
        float e2 = 0; int nv = 0; float lowP = 999; Voice *lowV = nullptr;
        for (auto &v : vs) if (v.used) {
            v.env = v.gate ? v.env + (1.02f - v.env) * kA : v.env * kR;
            if (v.env > 1) v.env = 1;
            if (!v.gate && v.env < 2e-4f && v.amp < 2e-4f) { v.used = false; v.amp = 0; continue; }
            v.pitch += ((float)v.note - v.pitch) * kG;
            e2 += v.env * v.env; ++nv;
            if (v.pitch < lowP && (v.gate || v.env > .25f)) { lowP = v.pitch; lowV = &v; }
        }
        view.voices = nv;
        polyG += (1.0f / std::sqrt(std::max(1.0f, e2)) - polyG) * (1 - std::exp(-dt / .05f));
        const float bitsNow = bitsLevel(eff[BITS]), qa = std::cos(eff[QUEST] * PI2 / 4), qb = std::sin(eff[QUEST] * PI2 / 4);
        const int cA = pick(want[CHIP_A], NCHIP), cB = pick(want[CHIP_B], NCHIP), sp = splitNote(want[SPLIT]);
        chipFade(cA, cB, dt);
        for (auto &v : vs) if (v.used) voice(v, n, dt, mix, tw, nt, nu, sg, tune, ho, wa, spread, bitsNow, qa, qb, sp, &v == lowV);

        /* ---- the one SUB: a rounded sine an octave under the lowest note's, always between 32 and 65 Hz */
        {
            float f = 440.0f * std::exp2((((lowV ? lowP : 0) + tune) - 69) / 12);
            if (lowV) { while (f > 65.5f) f *= .5f; while (f < 32.0f) f *= 2; subF += (f - subF) * (subE < .001f ? 1.0f : 1 - std::exp(-dt / .03f)); }
            const float tg = lowV ? lowV->env * eff[DEPTHS] : 0;
            const float s0 = subE; subE += (tg - subE) * (1 - std::exp(-dt / .04f));
            for (int i = 0; i < n; ++i) {
                subPh += subF * isr; subPh -= std::floor(subPh);
                const float s = std::sin(PI2 * subPh), x = drive(s * 1.3f) * 1.15f;
                subBuf[i] = x * .34f * (s0 + (subE - s0) * ((float)i + 1) / (float)n);
            }
            view.sub = subE;
        }
        /* ---- groove, pump */
        float gdry[2][B] = {}, gsend[B] = {}, duck[B];
        groove(style, n, gdry, gsend, duck);
        const float bre = breathMod, lvl = std::pow(10.0f, -.05f * 4.0f * w);
        for (int i = 0; i < n; ++i) {
            const float g = duck[i] * (bw0 + (bre - bw0) * ((float)i + 1) / (float)n) * lvl;
            for (int c = 0; c < 2; ++c) dry[c][i] = mix[c][i] * g;
            subBuf[i] *= g;
        }
        bw0 = bre;
        effects(L, R, n, dt, bpm, dry, gdry, gsend);
        view.gate = any ? 1.0f : 0.0f;
    }
    int cyc[NOMEN] = {}; float chaosT[NOMEN] = {}, chaosY[NOMEN] = {.31f, .52f, .63f, .74f};
    float portS = -12, bw0 = 1, subBuf[B] = {};
    int chip[2] = {-1, -1}; float chipG = 1; int chipNext[2] = {-1, -1};

    /* another chip: out, change, in (12 ms), never a click */
    void chipFade(int a, int b, float dt)
    {
        if (chip[0] < 0) { chip[0] = a; chip[1] = b; }
        if (a != chip[0] || b != chip[1]) { chipG -= dt / .012f; if (chipG <= -2) { chipG = 0;   /* (silent for 24 ms: the layers' own ramps are down too) */ chip[0] = a; chip[1] = b; } }
        else chipG = std::min(1.0f, chipG + dt / .02f);
    }

    void voice(Voice &v, int n, float dt, float mix[2][B], const float *tw, int nt, int nu, const Sigil &sg, float tune, float ho, float wa, float spread,
               float bits, float qa, float qb, int sp, bool lowest)
    {
        float buf[2][B] = {};
        const bool split = mode() == 2;
        const float la[2] = {split ? (v.note >= sp ? 1.0f : 0.0f) : qa, split ? (v.note < sp ? 1.0f : 0.0f) : qb};
        const float wr = v.wr.step(dt) * wa * .10f;
        float l0[2], r0[2], r1[2];
        const float cg = smooth01(chipG);
        for (int l = 0; l < 2; ++l) {
            const float t = la[l] * cg;
            if (v.fresh) v.layer[l] = t, v.rune[l] = std::clamp(eff[l ? MIRROR : RUNE] + wr, 0.0f, 1.0f);
            l0[l] = v.layer[l]; v.layer[l] += (t - v.layer[l]) * std::min(1.0f, 1 - std::exp(-dt / .004f)); if (t == 0 && v.layer[l] < 1e-4f) v.layer[l] = 0;
            r0[l] = v.rune[l]; r1[l] = v.rune[l] = std::clamp(eff[l ? MIRROR : RUNE] + wr, 0.0f, 1.0f);
        }
        if (v.bits < 0) v.bits = bits;
        const float b0 = v.bits, b1 = v.bits = bits, in = 1.0f / (float)n;
        const float base = v.pitch + tune;
        float fmax = 0;
        for (int l = 0; l < 2; ++l) {
            if (l0[l] <= 0 && v.layer[l] <= 0) continue;
            for (int t = 0; t < MAXT; ++t)
                for (int u = 0; u < MAXU; ++u) {
                    Osc &o = v.o[l][t][u];
                    float tgL = 0, tgR = 0;
                    if (t < nt && u < nu) {
                        const int st = sg.t[t % sg.n] + 12 * (t / sg.n);
                        const float a = u == 0 ? 1.0f : smooth01(ho * 3.4f - (float)(u - 1) * .8f), side = u == 0 ? (l ? .22f : -.22f) : (u & 1 ? 1.0f : -1.0f) * (l ? -.8f : .8f) * (u == 3 ? .45f : 1.0f);
                        float g = tw[t] * a / std::sqrt(1 + (float)(nu - 1) * smooth01(ho * 1.6f) * .8f);
                        const float ts = nt > 1 ? ((float)t / (float)(nt - 1) - .5f) * 1.1f : 0;
                        const float pan = std::clamp((side + ts) * spread, -.95f, .95f);
                        const float drift = o.w.step(dt) * (wa * 9.0f + ho * 3.0f) + (u ? (u & 1 ? 1.0f : -1.0f) * (u == 3 ? 1.7f : 1.0f) * (1.5f + 15.0f * ho * ho) * (l ? .8f : 1.0f) : 0);
                        const float f = 440.0f * std::exp2((base + (float)st + (l ? portS : 0) - 69 + drift * .01f) / 12);
                        o.inc = std::min(f, sr * .24f) * isr;
                        fmax = std::max(fmax, f);
                        tgL = g * std::cos((pan + 1) * PI2 / 8) * 1.414f; tgR = g * std::sin((pan + 1) * PI2 / 8) * 1.414f;
                    }
                    if (v.fresh) o.gL = tgL, o.gR = tgR;
                    if (tgL + tgR < 1e-4f && o.gL + o.gR < 1e-4f) { o.gL = tgL; o.gR = tgR; continue; }
                    const float dL = (tgL - o.gL) * in, dR = (tgR - o.gR) * in, dl = (v.layer[l] - l0[l]) * in, dr = (r1[l] - r0[l]) * in * (ChipTables::NF - 1), db = (b1 - b0) * in;
                    int m = 0; const float cap = std::min(13500.0f, sr * .42f), fo = o.inc * sr;
                    while (m < ChipTables::NM - 1 && (float)ChipTables::harmonics(m) * fo > cap) ++m;
                    const int sz = ChipTables::size(m);
                    float gL = o.gL, gR = o.gR, lay = l0[l], ru = r0[l] * (ChipTables::NF - 1), bi = b0, ph = o.ph;
                    int lf = -1, lb = -1; const float *T[4] = {};
                    for (int i = 0; i < n; ++i) {
                        ph += o.inc; ph -= (float)(int)ph;
                        gL += dL; gR += dR; lay += dl; ru += dr; bi += db;
                        const int fi = std::clamp((int)ru, 0, ChipTables::NF - 2), bj = std::clamp((int)bi, 0, ChipTables::NB - 2);
                        if (fi != lf || bj != lb) { lf = fi; lb = bj; for (int q = 0; q < 4; ++q) T[q] = tab.at(chip[l], fi + (q & 1), bj + (q >> 1), m); }
                        const float ff = ru - (float)fi, bf = bi - (float)bj, x = ph * (float)sz; const int k = (int)x; const float fr = x - (float)k;
                        auto rd = [&](const float *t) { return t[k] + (t[k + 1] - t[k]) * fr; };
                        const float a = rd(T[0]), b = rd(T[1]), c = rd(T[2]), d = rd(T[3]);
                        const float p = a + (b - a) * ff, r = c + (d - c) * ff, y = (p + (r - p) * bf) * lay;
                        buf[0][i] += y * gL; buf[1][i] += y * gR;
                    }
                    o.ph = ph; o.gL = tgL; o.gR = tgR;
                }
        }
        /* the filter: TORCH, a little key tracking, the envelope opens it, WANDER breathes in it */
        const float vt = 1 - eff[TOUCH] * (1 - v.vel);
        const float oc = (v.pitch - 48) / 12 * .35f + (v.env - 1) * 1.6f + v.wf.step(dt) * wa * .8f + (v.vel - .7f) * eff[TOUCH] * 2.0f;
        const float fc = std::clamp(torchHz(eff[TORCH]) * std::exp2(oc), 40.0f, std::min(15000.0f, sr * .4f));
        const float g1 = std::tan(PI2 / 2 * fc * isr), k1 = 1.75f - 1.35f * eff[FLAME];
        const float wd = eff[WEIGHT], dr1 = .55f + 3.2f * wd * wd;
        /* below the lowest note's own: everyone else gives way; the lowest leaves its cellar to the SUB */
        const float hpHz = lowest ? 28.0f + 34.0f * eff[DEPTHS] : 150.0f, hg = std::tan(PI2 / 2 * hpHz * isr);
        const float am = v.env * v.env * (3 - 2 * v.env) * vt * polyG * .62f;
        if (v.fresh) { v.g = g1; v.k = k1; v.hpG = hg; v.dr = dr1; v.amp = am; v.fresh = false; v.amp = 0; }
        const float g0 = v.g, k0 = v.k, a0 = v.amp, d0 = v.dr; v.hpG += (hg - v.hpG) * (1 - std::exp(-dt / .06f));
        const float pan = v.wp.step(dt) * wa * .35f * spread, L1 = 1 - std::max(0.0f, pan), R1 = 1 + std::min(0.0f, pan), L0 = v.pL < 0 ? L1 : v.pL, R0 = v.pL < 0 ? R1 : v.pR; v.pL = L1; v.pR = R1;
        const float h3 = 1 / (1 + 1.4f * v.hpG + v.hpG * v.hpG);
        for (int i = 0; i < n; ++i) {
            const float u = ((float)i + 1) * in, gg = g0 + (g1 - g0) * u, kk = k0 + (k1 - k0) * u, a = a0 + (am - a0) * u, d = d0 + (dr1 - d0) * u;
            const float ga = gg * 2.4f, ha = 1 / (1 + 1.85f * ga + ga * ga), hb = 1 / (1 + kk * gg + gg * gg);
            const float pL = L0 + (L1 - L0) * u, pR = R0 + (R1 - R0) * u;
            for (int c = 0; c < 2; ++c) {
                float x = v.f1.lp(c, buf[c][i], ga, 1.85f, ha);
                x = v.f2.lp(c, x, gg, kk, hb);
                x = drive(x * d) / (d * .62f + .38f);
                x = v.hp.hp(c, x, v.hpG, 1.4f, h3);
                mix[c][i] += x * a * (c ? pR : pL);
            }
        }
        v.g = g1; v.k = k1; v.amp = am; v.dr = dr1;
    }

    /* ---------------------------------------------------------------------------------------------- GROOVE --- */
    struct Pat { const char *thump, *tick, *tone; float thF, thD, tkHz, tkF, tkQ, tkD, toR, toD; };
    static const Pat &pat(int s)
    {
        /* 1..9: how early DENSITY lets a hit in (9 always, 1 only at the top) */
        static const Pat Q[NSTYLE] = {
            {"", "", "", 0, 0, 0, 0, 0, 0, 0, 0},
            {"9..7....9..7..2.", "............1...", "................", 46, .20f, 900, 500, 1, .05f, 4, .5f},            /* HEARTBEAT */
            {"9.......7.....2.", "..8...3...8...4.", "................", 58, .10f, 2600, 900, .8f, .05f, 4, .3f},            /* FOOTSTEPS */
            {"................", ".1....3......2..", "9..4..7...5..8.3", 50, .1f, 5200, 2400, .5f, .02f, 6, .22f},            /* DRIPS */
            {"9...............", "8.5.3.8..4.6.2.5", "..2.......3.....", 52, .16f, 7800, 2900, .35f, .07f, 7.12f, .35f},       /* CHAINS */
            {"6.......5.......", "9...7...9...7...", "................", 44, .22f, 700, 420, .7f, .22f, 4, .3f},              /* WINGS */
            {"9..6..8...9..4..", "..3...5...3...5.", "......2.......4.", 62, .24f, 1800, 1100, .7f, .06f, 3, .4f},           /* RITUAL */
            {"9...............", "................", "9.....3...6.....", 45, .35f, 900, 500, 1, .05f, 2.76f, 1.9f},           /* BELL */
            {"8.....4.........", "9.4.63.58.4.6.35", "...2.......2....", 60, .06f, 4600, 1900, .3f, .025f, 9, .06f},         /* BONES */
            {"9.........5.....", "7...............", "................", 36, .9f, 420, 160, .9f, .7f, 2, .5f},                 /* RUMBLE */
            {"7...............", "96483759648375.4", "................", 48, .12f, 3300, 1300, .9f, .035f, 4, .3f}};           /* TORCH */
        return Q[s];
    }
    void hitStep(int s, int i, int root)
    {
        const Pat &p = pat(s);
        const float d = cur[DENSITY] * 9.4f;
        auto go = [&](const char *q) { const int c = q[i] - '0'; return c > 0 && (float)(10 - c) <= d + .7f && rng.uni() < .9f + .1f * (c > 7); };
        const float hum = .82f + .18f * rng.uni();
        if (*p.thump && go(p.thump)) { float f = 440 * std::exp2(((float)root - 69) / 12); while (f > p.thF * 1.42f) f *= .5f; while (f < p.thF * .71f) f *= 2; th.f0 = f; th.f = 1; th.e = 1; th.d = hum; th.s = p.thD; ++view.thump; }
        if (*p.tick && go(p.tick)) { tk.e = 1; tk.d = hum * (.6f + .4f * rng.uni()); tk.s = p.tkD * (.8f + .4f * rng.uni()); tk.f0 = p.tkHz * (.85f + .3f * rng.uni()); ++view.tick; }
        if (*p.tone && go(p.tone)) { static const float N[3] = {1, 1.5f, 2}; float f = 440 * std::exp2(((float)root - 69) / 12) * p.toR * N[(int)(rng.uni() * 2.99f)]; while (f > 1500) f *= .5f; while (f < 260) f *= 2; to.f0 = f; if (toA < 1e-3f) to.chip = std::max(0, chip[0]); to.e = 1; to.d = hum; to.s = p.toD; ++view.tone; }
    }
    void groove(int s, int n, float d[2][B], float *send, float *duck)
    {
        const Pat &p = pat(s);
        const float lv = cur[GLEVEL] * cur[GLEVEL] * 1.1f, pd = cur[PUMP];
        const float gF = std::tan(PI2 / 2 * std::max(60.0f, p.tkF) * isr), kF = .5f + p.tkQ, hF = 1 / (1 + kF * gF + gF * gF);
        const float *tn = tab.at(to.chip, 1, 0, 7);
        for (int i = 0; i < n; ++i) {
            float x = 0, y = 0, z = 0;
            if (th.e > 1e-4f) { th.e *= 1 - isr / std::max(.02f, th.s) * 2.2f; th.f *= 1 - isr / .018f; th.ph += th.f0 * (1 + 2.4f * th.f) * isr; th.ph -= std::floor(th.ph);
                const float q = std::sin(PI2 * th.ph), st = std::round(q * 7.5f) / 7.5f; thA += (th.e * th.d - thA) * std::min(1.0f, isr / .0012f); x = (.86f * q + .14f * st) * thA; } else thA *= .999f;
            if (tk.e > 1e-4f) { tk.e *= 1 - isr / tk.s * 2.2f; tk.ph += tk.f0 * isr; if (tk.ph >= 1) { tk.ph -= 1; const unsigned b = ((lf >> 0) ^ (lf >> 1)) & 1u; lf = (lf >> 1) | (b << 14); tkT = (lf & 1) ? 1.0f : -1.0f; }
                tkA += (tk.e * tk.d - tkA) * std::min(1.0f, isr / .0012f); } else tkA *= .999f;
            tkX += (tkT - tkX) * std::min(1.0f, 9000 * isr * 3.0f);
            y = tickF.bp(0, tkX * tkA, gF, kF, hF) * 1.3f;
            if (to.e > 1e-4f) { to.e *= 1 - isr / to.s * 2.2f; to.ph += to.f0 * isr; to.ph -= std::floor(to.ph); toA += (to.e * to.d - toA) * std::min(1.0f, isr / .002f); z = read(tn, ChipTables::size(7), to.ph) * toA * .5f; } else toA *= .999f;
            x *= lv * .55f; y *= lv * .5f; z *= lv * .55f;
            const float pn = .3f * (view.tick & 1 ? 1.0f : -1.0f);
            tkP += (pn - tkP) * isr / .01f;
            d[0][i] = x + y * (1 - tkP) + z * .8f; d[1][i] = x + y * (1 + tkP) + z;
            send[i] = y * .7f + z + x * .12f;
            const float dk = (s ? std::max(thA, 0.0f) : 0) * pd;
            pumpS += (dk - pumpS) * std::min(1.0f, isr / (dk > pumpS ? .004f : .11f));
            duck[i] = 1 - .82f * pumpS;
        }
        view.duck = pumpS;
    }
    float thA = 0, tkA = 0, toA = 0, tkT = 0, tkX = 0, tkP = 0; unsigned lf = 1;

    /* ------------------------------------------------------------------------------- echo, hall, the way out --- */
    void effects(float *L, float *R, int n, float dt, float bpm, float dry[2][B], float gd[2][B], const float *gs)
    {
        const bool fz = on(FREEZE);
        fzS += ((fz ? 1.0f : 0.0f) - fzS) * (1 - std::exp(-dt / .05f));
        const float td = std::clamp(TIMES[pick(want[TIME], NTIME)].beats * 60.0f / bpm * sr, 32.0f, (float)ecN - 4);
        if (ecD <= 0) ecD = ecNew = td;
        if (ecX >= 1 && std::fabs(td - ecD) > 1) { ecNew = td; ecX = 0; }
        const float ew = eff[ECHO] * eff[ECHO] * 1.1f, hw = eff[HALL] * eff[HALL] * 1.5f, fb = std::min(.985f, eff[HAUNT] * 1.02f), fog = eff[FOG];
        const float t60 = decaySec(cur[DECAY]) ; hallT += ((fz ? 400.0f : t60) - hallT) * (1 - std::exp(-dt / .1f));
        const float damp = std::exp2(std::log2(moonHz(cur[MOON])) * (1 - fzS) + std::log2(16000.0f) * fzS);
        const float sHp = std::tan(PI2 / 2 * 170 * isr), sH = 1 / (1 + 1.4f * sHp + sHp * sHp);
        const float lpK = 1 - std::exp(-PI2 * (6500.0f - 4600.0f * fog) * isr), hpK = 1 - std::exp(-PI2 * 160 * isr);
        const float bG = std::tan(PI2 / 2 * 130 * isr), bH = 1 / (1 + 1.414f * bG + bG * bG);
        const float vol = std::pow(10.0f, volumeDb(cur[VOLUME]) * .05f);
        const float kE = 1 - std::exp(-isr / .12f);
        const float ghA = eff[GHOSTS];
        ghosts(dt, ghA);
        if (g0v < 0) { g0v = vol; g0e = ew; g0h = hw; g0f = fb; g0g = fog; }
        const float in = 1.0f / (float)n;
        const float hfK = 1 - std::exp(-PI2 * 4200 * isr), hfA = 1 - std::exp(-isr / .002f), hfR = 1 - std::exp(-isr / .15f), dcR = 1 - PI2 * 6 * isr, rel = 1 - std::exp(-isr / .14f);
        const int df0[4] = {(int)df[0][0].size(), (int)df[0][1].size(), (int)df[0][2].size(), (int)df[0][3].size()}, df1[4] = {(int)df[1][0].size(), (int)df[1][1].size(), (int)df[1][2].size(), (int)df[1][3].size()};
        float pk = 0, hiS = 0, loS = 0;
        const float *tg[NG]; for (int i = 0; i < NG; ++i) tg[i] = tab.at(gh[i].chip, 1, 0, 6);
        for (int i = 0; i < n; ++i) {
            const float u = ((float)i + 1) * in, V = g0v + (vol - g0v) * u, EW = g0e + (ew - g0e) * u, HW = g0h + (hw - g0h) * u, FB = (g0f + (fb - g0f) * u) * (1 - fzS) + .9995f * fzS, FO = g0g + (fog - g0g) * u;
            float gL = 0, gR = 0;
            for (int q = 0; q < NG; ++q) if (auto &g = gh[q]; g.t < 1) { g.t += isr / g.dur; g.ph += g.inc; g.ph -= (float)(int)g.ph; const float s = std::sin(PI2 / 2 * std::min(1.0f, g.t)), x = read(tg[q], ChipTables::size(6), g.ph) * g.amp * s * s; gL += x * (1 - g.pan); gR += x * (1 + g.pan); }
            float d[2] = {dry[0][i], dry[1][i]};
            const float dm = std::max(std::fabs(d[0]), std::fabs(d[1])); dryE += (dm - dryE) * kE;
            const float open = 1 - fzS;
            const float s0 = sendHp.hp(0, d[0] + gL + gs[i] * .6f, sHp, 1.4f, sH) * open, s1 = sendHp.hp(1, d[1] + gR + gs[i] * .6f, sHp, 1.4f, sH) * open;
            /* the echo: two taps change places when TIME moves (no pitch whine); ping-pong; FOG smears every repeat */
            auto tap = [&](int c, float D) { if (D >= (float)ecAge - 1) return 0.0f; float x = (float)ecW - D; if (x < 0) x += (float)ecN; int a = (int)x; if (a >= ecN) { a = 0; x = 0; }   /* (a hair under zero rounds up to the end) */
                const int b = a + 1 >= ecN ? 0 : a + 1; const float f = x - (float)a; return ec[c][(size_t)a] + (ec[c][(size_t)b] - ec[c][(size_t)a]) * f; };
            float e0 = tap(0, ecD), e1 = tap(1, ecD);
            if (ecX < 1) { const float q = smooth01(ecX); e0 += (tap(0, ecNew) - e0) * q; e1 += (tap(1, ecNew) - e1) * q; ecX += isr / .08f; if (ecX >= 1) { ecD = ecNew; ecX = 1; } }
            float r[2] = {e0, e1};
            for (int c = 0; c < 2; ++c) {
                float x = r[c];
                for (int q = 0; q < 4; ++q) { auto &b = df[c][q]; int &w = dfW[c][q]; const float y = b[(size_t)w], z = x + .58f * y; b[(size_t)w] = z; if (++w >= (c ? df1[q] : df0[q])) w = 0; x = y - .58f * z; }
                r[c] += (x - r[c]) * FO * .95f;
                const float lk = lpK + (1 - lpK) * fzS, hk = hpK * (1 - fzS);
                ecLp[c] += (r[c] - ecLp[c]) * lk; r[c] = ecLp[c]; ecHp[c] += (r[c] - ecHp[c]) * hk; r[c] -= ecHp[c];
            }
            /* (the loop bends softly: endless echoes get dense, never loud) */
            ec[0][(size_t)ecW] = 1.5f * drive((s0 + (r[1]) * FB) * .6667f) ; ec[1][(size_t)ecW] = 1.5f * drive((s1 + (r[0]) * FB) * .6667f);
            if (fzS > .5f) { ec[0][(size_t)ecW] = s0 + r[1] * FB; ec[1][(size_t)ecW] = s1 + r[0] * FB; }
            if (++ecW >= ecN) ecW = 0;
            if (ecAge < ecN) ++ecAge;
            float yl, yr;
            hall.run((.5f * (s0 + s1) + .28f * (e0 + e1) * EW * open + .4f * (gL + gR) * open) * .8f, hallT, damp, yl, yr, 1.5f, .03f);
            /* the wet steps back under a loud dry sound */
            const float room = 1 / (1 + 1.1f * dryE);
            float wl = (e0 * EW + yl * HW) * room, wr = (e1 * EW + yr * HW) * room;
            wl = wetHp.hp(0, wl, sHp, 1.4f, sH); wr = wetHp.hp(1, wr, sHp, 1.4f, sH);
            float x[2] = {d[0] + wl + gd[0][i] + gL * .25f, d[1] + wr + gd[1][i] + gR * .25f};
            {   /* the lows in the middle */
                const float sd = .5f * (x[0] - x[1]), md = .5f * (x[0] + x[1]), sl = bassS.lp(0, sd, bG, 1.414f, bH);
                const float s2 = (sd - sl) * (.35f + 1.05f * (g0w + (eff[WIDTH] - g0w) * u));
                x[0] = md + s2 + subBuf[i]; x[1] = md - s2 + subBuf[i];
            }
            float hf[2];
            for (int c = 0; c < 2; ++c) {
                x[c] *= V * .80f;
                if (!std::isfinite(x[c])) { x[c] = 0; broken = true; }
                const float y = x[c] - dcX[c] + dcR * dcY[c]; dcX[c] = x[c]; dcY[c] = y; x[c] = y;
                hfL[c] += (y - hfL[c]) * hfK; hf[c] = y - hfL[c];
            }
            const float hl = std::max(std::fabs(hf[0]), std::fabs(hf[1])); hfE += (hl - hfE) * (hl > hfE ? hfA : hfR);
            const float hg = hfE > .11f ? std::sqrt(.11f / hfE) * (.11f / hfE > .5f ? 1.0f : std::sqrt(.22f / hfE)) : 1.0f; hfG += (hg - hfG) * (hg < hfG ? hfA : hfR);
            for (int c = 0; c < 2; ++c) x[c] = hfL[c] + hf[c] * hfG;
            const float a = std::max(std::fabs(x[0]), std::fabs(x[1])); pk = std::max(pk, a);
            hiS += hl; loS += std::fabs(subBuf[i]);
            limit(x, a, rel);
            L[i] = x[0]; R[i] = x[1];
        }
        g0v = vol; g0e = ew; g0h = hw; g0f = fb; g0g = fog; g0w = eff[WIDTH];
        hall.flush();
        quiet = pk < 1e-5f && !sounding() ? std::min(quiet + n, 1 << 29) : 0;
        const float kv = 1 - std::exp(-dt / .05f);
        view.level += (std::min(1.0f, pk * 1.6f) - view.level) * (pk * 1.6f > view.level ? .5f : kv);
        view.high += (std::min(1.0f, hiS * in * 14) - view.high) * kv; view.low += (std::min(1.0f, loS * in * 6) - view.low) * kv;
        float gs2 = 0; for (auto &g : gh) if (g.t < 1) gs2 = std::max(gs2, g.amp * std::sin(PI2 / 2 * g.t)); view.ghost = std::min(1.0f, gs2 * 9);
        if (broken) { ++accidents; reset(); }
    }
    float fzS = 0, g0v = -1, g0e = 0, g0h = 0, g0f = 0, g0g = 0, g0w = .6f; bool broken = false;

    void ghosts(float dt, float a)
    {
        ghWait -= dt;
        if (a < .01f || ghWait > 0 || !sounding()) return;
        ghWait = (2.6f - 2.0f * a) * (.6f + .8f * rng.uni());
        int cand[NV], k = 0; for (auto &v : vs) if (v.gate) cand[k++] = v.note;
        if (!k) return;                                                      /* (only tails left: nobody to call) */
        for (auto &g : gh) if (g.t >= 1) {
            float m = (float)cand[std::min(k - 1, (int)(rng.uni() * (float)k))];
            if (k == 1 && rng.uni() < .35f) m += 7;                          /* a single note: its fifth as well */
            while (m < 60) m += 12;
            if (rng.uni() < .5f) m += 12;
            while (m > 86) m -= 12;
            const float f = 440 * std::exp2((m - 69 + (cur[TUNE] - .5f) * 2) / 12 + rng.bi() * .002f);
            g.inc = f * isr; g.chip = std::max(0, chip[0]); g.ph = 0; g.t = 0; g.dur = 3.0f + 5.0f * rng.uni(); g.pan = rng.bi() * .8f; g.amp = a * .13f * std::sqrt(400.0f / std::max(300.0f, f));
            break;
        }
    }

    void limit(float x[2], float a, float rel)
    {
        constexpr float CEIL = .7079f;
        const float w = a > CEIL ? CEIL / a : 1.0f; const size_t cap = laQ.size();
        while (laH != laT && laQ[(laT + cap - 1) % cap].first >= w) laT = (laT + cap - 1) % cap;
        laQ[laT] = {w, laClock}; laT = (laT + 1) % cap;
        while (laQ[laH].second <= laClock - laN) laH = (laH + 1) % cap;
        const float low = laQ[laH].first; limG = low < limG ? low : limG + (low - limG) * rel;
        laSum += (double)limG - (double)laG[(size_t)laAt]; laG[(size_t)laAt] = limG; laL[(size_t)laAt] = x[0]; laR[(size_t)laAt] = x[1];
        if (++laAt == laN) { laAt = 0; laSum = 0; for (float g : laG) laSum += g; }
        ++laClock;
        const float g = (float)(laSum / laN);
        x[0] = std::clamp(laL[(size_t)laAt] * g, -CEIL, CEIL); x[1] = std::clamp(laR[(size_t)laAt] * g, -CEIL, CEIL);
    }
};
} // namespace gg
