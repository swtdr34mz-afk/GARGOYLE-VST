/* SPDX-License-Identifier: GPL-3.0-only
 * The engine without a plugin: tests with numbers, and sounds to listen to.   engine_test [folder for the WAVs] */
#include "Engine.h"
#include <chrono>
#include <functional>
#include <map>
using namespace gg;
static int bad = 0;
static void ok(bool g, const std::string &w) { std::printf("%s  %s\n", g ? "ok  " : "FAIL", w.c_str()); if (!g) ++bad; }
static float SR = 48000;
struct Ev { double t; int n; float v; };            /* v 0: off; n < 0: parameter -n-1 = v */
static std::vector<float> run(Engine &e, double sec, std::vector<Ev> ev, double bpm = 90, bool play = false)
{
    std::vector<float> o((size_t)(sec * SR) * 2); std::vector<float> l(512), r(512);
    size_t k = 0; Engine::Transport t; t.bpm = bpm; t.playing = play;
    const int N = (int)(sec * SR);
    for (int i = 0; i < N;) {
        while (k < ev.size() && ev[k].t * SR <= i) { auto &x = ev[k++]; if (x.n < 0) { if (-x.n - 1 == HOLD) { e.set(HOLD, x.v); e.setHold(x.v > .5f); } else e.set(-x.n - 1, x.v); } else if (x.v > 0) e.noteOn(x.n, x.v); else e.noteOff(x.n); }
        int m = std::min(N - i, 64 + (i * 7) % 400); if (k < ev.size()) m = std::min(m, std::max(1, (int)(ev[k].t * SR) - i + 1));
        t.ppq = (double)i / SR * bpm / 60; e.render(l.data(), r.data(), m, t);
        for (int j = 0; j < m; ++j) { o[(size_t)(i + j) * 2] = l[(size_t)j]; o[(size_t)(i + j) * 2 + 1] = r[(size_t)j]; }
        i += m;
    }
    return o;
}
static void wav(const std::string &f, const std::vector<float> &x)
{
    FILE *h = std::fopen(f.c_str(), "wb"); if (!h) return;
    auto u4 = [&](uint32_t v) { std::fwrite(&v, 4, 1, h); }; auto u2 = [&](uint16_t v) { std::fwrite(&v, 2, 1, h); };
    std::fwrite("RIFF", 1, 4, h); u4((uint32_t)(36 + x.size() * 2)); std::fwrite("WAVEfmt ", 1, 8, h); u4(16); u2(1); u2(2); u4((uint32_t)SR); u4((uint32_t)SR * 4); u2(4); u2(16); std::fwrite("data", 1, 4, h); u4((uint32_t)x.size() * 2);
    for (float v : x) { const int16_t s = (int16_t)std::lround(std::clamp(v, -1.0f, 1.0f) * 32767); std::fwrite(&s, 2, 1, h); }
    std::fclose(h);
}
struct M { float peak = 0, rms = 0, dc = 0, hi = 0, jump = 0; bool fin = true; };
static M meas(const std::vector<float> &x, double a = 0, double b = 1e9)
{
    M m; double e = 0, d = 0, h = 0; size_t n = 0; float lp = 0, p1 = 0, p2 = 0; const float k = 1 - std::exp(-PI2 * 5000 / SR);
    for (size_t i = (size_t)(a * SR) * 2; i < std::min(x.size(), (size_t)(std::min(b, 1e5) * SR) * 2); i += 2) { const float v = x[i]; m.fin &= std::isfinite(v) && std::isfinite(x[i + 1]); m.peak = std::max({m.peak, std::fabs(v), std::fabs(x[i + 1])}); e += v * v; d += v; lp += (v - lp) * k; h += (v - lp) * (v - lp); if (n > 2) m.jump = std::max(m.jump, std::fabs(v - 2 * p1 + p2)); p2 = p1; p1 = v; ++n; }
    n = std::max<size_t>(n, 1); m.rms = (float)std::sqrt(e / n); m.dc = (float)(d / n); m.hi = (float)std::sqrt(h / std::max(e, 1e-20)); return m;
}
static float db(float x) { return 20 * std::log10(std::max(x, 1e-9f)); }
/* the energy that is no harmonic of f (a Hann window, whole 2^15 samples) */
static float junk(const std::vector<float> &x, double at, float f, float upto)
{
    const int N = 1 << 15; std::vector<std::complex<double>> a((size_t)N); const size_t s = (size_t)(at * SR);
    for (int i = 0; i < N; ++i) a[(size_t)i] = (double)x[(s + (size_t)i) * 2] * (.5 - .5 * std::cos(2 * M_PI * i / N));
    for (int i = 1, j = 0; i < N; ++i) { int b = N >> 1; for (; j & b; b >>= 1) j ^= b; j ^= b; if (i < j) std::swap(a[(size_t)i], a[(size_t)j]); }
    for (int len = 2; len <= N; len <<= 1) { const auto wl = std::polar(1.0, -2 * M_PI / len); for (int i = 0; i < N; i += len) { std::complex<double> w = 1; for (int k = 0; k < len / 2; ++k) { auto u = a[(size_t)(i + k)], v = a[(size_t)(i + k + len / 2)] * w; a[(size_t)(i + k)] = u + v; a[(size_t)(i + k + len / 2)] = u - v; w *= wl; } } }
    double in = 0, out = 0; for (int k = 8; k < N / 2; ++k) { const double hz = k * (double)SR / N, e = std::norm(a[(size_t)k]); if (hz > upto) break; const double h = hz / f, d = std::fabs(h - std::round(h)) * f; (d < 30 && h > .5 ? in : out) += e; }
    return (float)(10 * std::log10(std::max(out, 1e-20) / std::max(in, 1e-20)));
}

int main(int argc, char **argv)
{
    const std::string out = argc > 1 ? argv[1] : "";
    auto t0 = std::chrono::steady_clock::now();
    auto tab = std::make_unique<ChipTables>();
    std::printf("the chips: %.0f ms\n", std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count());
    uint32_t seed = 0; auto fresh = [&] { auto e = std::make_unique<Engine>(*tab, seed); e->prepare(SR); return e; };
    auto P_ = [](int p) { return -p - 1; };
    {   auto e = fresh(); auto x = run(*e, 2, {}); ok(meas(x).peak == 0, "just opened: silence"); }
    /* every chip: as loud as the others, in tune, nothing beside its harmonics */
    float lo = 99, hi = -99; float worst = -200; std::string who;
    for (int c = 0; c < NCHIP; ++c) for (float r : {0.0f, .5f, 1.0f}) {
        auto e = fresh(); for (int p : {QUEST, HORDE, WANDER, ECHO, HALL, GHOSTS, DEPTHS, WEIGHT, PUMP, TOUCH, CREEP, FLAME}) e->set(p, 0); e->set(CHIP_A, ch(c, NCHIP)); e->set(RUNE, r); e->set(TORCH, .8f); e->set(AWAKEN, 0); e->reset();
        auto x = run(*e, 1.6, {{0, 57, .7f}}); const M m = meas(x, .5, 1.5); const float l = db(m.rms); lo = std::min(lo, l); hi = std::max(hi, l);
        const float j = junk(x, .6, 220, 16000); if (c == 14) ok(j < -45, "WIND OF ABYSS (noise) beside its harmonics " + std::to_string(j)); else if (j > worst) { worst = j; who = std::string(CHIPS[c].name) + " " + std::to_string(r); }
        if (out == "-v") std::printf("  %-15s RUNE %.1f  %6.1f dB  highs %4.0f %%  beside %6.1f dB\n", CHIPS[c].name, r, l, m.hi * 100, j);
    }
    ok(hi - lo < 10, "the chips' loudness within " + std::to_string(hi - lo) + " dB"); ok(worst < -50, "beside the harmonics: at most " + std::to_string(worst) + " dB (" + who + ")");
    {   auto e = fresh(); for (int p : {QUEST, HORDE, WANDER, ECHO, HALL, GHOSTS, DEPTHS, TOUCH, CREEP}) e->set(p, 0); e->set(BITS, 1); e->set(TORCH, 1); e->set(WEIGHT, 1); e->set(AWAKEN, 0); e->reset(); auto x = run(*e, 1.6, {{0, 81, .7f}}); const float j = junk(x, .6, 880, 16000); ok(j < -45, "1 BIT, WEIGHT full, a high note: beside the harmonics " + std::to_string(j) + " dB"); }
    /* the bass: one note or eight, about the same amount below 100 Hz */
    auto lows = [&](std::vector<int> ns) { auto e = fresh(); e->set(AWAKEN, .2f); e->reset(); std::vector<Ev> v; for (int n : ns) v.push_back({0, n, .7f}); auto x = run(*e, 6, v); float a = 0, b = 0; double s = 0; const float k = 1 - std::exp(-PI2 * 100 / SR); for (size_t i = (size_t)(3 * SR) * 2; i < x.size(); i += 2) { a += (x[i] - a) * k; b += (a - b) * k; s += b * b; } return db((float)std::sqrt(s / (3 * SR))); };
    const float b1 = lows({36}), b4 = lows({36, 43, 48, 51}), b8 = lows({24, 26, 28, 31, 33, 36, 38, 40});
    ok(b4 - b1 < 2.5f && b8 - b1 < 4.0f, "the lows: one note " + std::to_string(b1) + ", a chord " + std::to_string(b4) + ", eight low keys " + std::to_string(b8) + " dB");
    /* clicks: every knob jumps while a smooth sound plays; the second difference stays small */
    {   std::string w; float most = 0;
        for (uint32_t s0 : {0u, 0x1234567u, 0x7654321u, 0x0F0F0F0Fu}) for (int p = 0; p < NP; ++p) {   /* (four times: other places of every slow wave) */
            if (p == VOLUME) continue;
            seed = s0;
            auto e = fresh(); e->set(CREEP, 0); e->set(TORCH, p == TORCH ? .0f : .35f); e->set(WANDER, 0); e->set(BITS, 0); e->set(AWAKEN, .2f); e->set(FOG, .5f); if (p >= OMEN) { e->set(OMEN + ((p - OMEN) & ~3) + 2, .6f); } e->reset();
            const float d = INFO[p].def; auto x = run(*e, 5, {{0, 48, .7f}, {2, P_(p), 1}, {2.8, P_(p), 0}, {3.6, P_(p), d}}, 90);
            const M a = meas(x, 1.2, 1.95); float s = 0; for (double t : {1.98, 2.78, 3.58}) s = std::max(s, meas(x, t, t + .06).jump);
            const float rel = s / std::max({a.jump, meas(x, 2.2, 2.7).jump, meas(x, 3.0, 3.5).jump, meas(x, 3.8, 4.4).jump, 1e-4f}); if (rel > most) { most = rel; w = INFO[p].id; }
            if (rel > 2.5f) std::printf("      %s: %.1f x\n", INFO[p].id, rel); }
        seed = 0;
        ok(most < 3, "a jump on any knob: no click (most " + std::to_string(most) + " x, " + w + ")"); }
    /* wild: random everything, every rate */
    for (float sr : {44100.f, 48000.f, 96000.f, 192000.f}) { SR = sr; Rng r; r.s = 77; auto e = fresh(); std::vector<Ev> v; for (int i = 0; i < 260; ++i) { const double t = i * .1; if (r.uni() < .5f) v.push_back({t, -(int)(r.uni() * (NP - .01f)) - 1, r.uni()}); else v.push_back({t, 12 + (int)(r.uni() * 90), r.uni() < .6f ? .2f + .8f * r.uni() : 0}); } auto x = run(*e, 26, v, 60 + 100 * r.uni(), r.uni() < .5f); const M m = meas(x); ok(m.fin && m.peak <= .7081f && std::fabs(m.dc) < .004f, "wild at " + std::to_string((int)sr) + ": finite, peak " + std::to_string(db(m.peak)) + " dB, highs " + std::to_string((int)(m.hi * 100)) + " %"); }
    SR = 48000;
    {   auto e = fresh(); for (int p = 0; p < NP; ++p) if (!INFO[p].steps && p != VOLUME) e->set(p, 1); e->set(HOLD, 0); e->set(STYLE, ch(4, NSTYLE)); e->set(SIGIL, ch(8, NSIGIL)); e->reset(); std::vector<Ev> v; for (int i = 0; i < 8; ++i) v.push_back({i * .05, 60 + 4 * i, 1}); auto x = run(*e, 14, v); const M m = meas(x, 6, 14); ok(m.peak <= .7081f && m.hi < .5f, "everything full, eight high keys: highs only " + std::to_string((int)(m.hi * 100)) + " %"); }
    {   auto e = fresh(); e->set(SLUMBER, 1); e->set(AWAKEN, 0); e->set(HALL, 0); e->set(ECHO, 0); e->reset(); auto x = run(*e, 3, {{0, 48, .8f}, {1, 48, 0}}); ok(meas(x, 2, 2.2).rms > .3f * meas(x, .8, 1).rms, "SLUMBER full: a second after the key it still sounds"); }
    {   auto e = fresh(); e->set(FREEZE, 0); auto x = run(*e, 40, {{0, 48, .8f}, {1, 48, 0}}); ok(meas(x, 38, 40).peak == 0 && e->idle(), "after the last tail: silence, at rest"); }
    {   auto e = fresh(); auto x = run(*e, 30, {{0, 48, .8f}, {4, P_(FREEZE), 1}, {4.5, 48, 0}}); const float a = db(meas(x, 9, 11).rms), b = db(meas(x, 27, 30).rms); ok(std::fabs(a - b) < 10 && b > -60, "FREEZE holds: " + std::to_string(a) + " .. " + std::to_string(b) + " dB"); }
    {   auto e = fresh(); auto x = run(*e, 4, {{0, P_(HOLD), 1}}); ok(meas(x, 2, 4).rms > .01f, "HOLD without a key: the drone starts"); auto y = run(*e, 30, {{0, P_(HOLD), 0}}); ok(meas(y, 28, 30).peak < 1e-4f, "HOLD off: it ends"); }
    {   /* an hour of an open project in pieces: every shape and path, all knobs wandering */
        int acc = 0; bool fin = true; float quiet = 1; Rng r; r.s = 5;
        for (int k = 0; k < 24; ++k) { auto e = fresh(); for (int i = 0; i < NOMEN; ++i) { e->set(OMEN + 4 * i, r.uni()); e->set(OMEN + 4 * i + 1, ch((k + i * 3) % NSHAPE, NSHAPE)); e->set(OMEN + 4 * i + 2, r.uni()); e->set(OMEN + 4 * i + 3, ch((k * 5 + i) % NPATH, NPATH)); } e->reset(); std::vector<Ev> v = {{0, 40, .8f}, {0, 52, .8f}}; for (int i = 0; i < 60; ++i) v.push_back({1 + i * 1.4, -(int)(r.uni() * (OMEN - .01f)) - 1, r.uni()}); v.push_back({85.5, P_(VOLUME), .7f}); v.push_back({85.5, P_(HOLD), 0}); v.push_back({85.5, P_(AWAKEN), 0}); v.push_back({85.6, 60, .9f}); auto x = run(*e, 90, v); const M m = meas(x); fin &= m.fin; acc += e->accidents; quiet = std::min(quiet, meas(x, 87, 90).rms); }
        ok(fin && acc == 0 && quiet > 1e-4f, "36 minutes of wandering knobs: nothing breaks (" + std::to_string(acc) + "), it still sounds (" + std::to_string(db(quiet)) + " dB)"); }
    /* the load */
    for (int k = 0; k < 2; ++k) { auto e = fresh(); if (k) { e->set(HORDE, 1); e->set(SIGIL, ch(4, NSIGIL)); e->set(OCTAVES, .5f); e->set(MELT, 1); e->set(QUEST, .5f); e->set(STYLE, ch(4, NSTYLE)); e->reset(); }
        std::vector<Ev> v; for (int i = 0; i < 8; ++i) v.push_back({0, 40 + 3 * i, .8f}); run(*e, 1, v); t0 = std::chrono::steady_clock::now(); run(*e, 10, {}); const double c = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count() * 10; ok(std::getenv("GG_NOLOAD") || c < (k ? 25 : 14), std::string(k ? "eight voices, everything on: " : "eight voices: ") + std::to_string(c) + " % of a core"); }
    if (!out.empty() && out != "-v") {
        auto demo = [&](const char *name, std::map<int, float> set, std::vector<Ev> ev, double sec, double bpm = 80) { auto e = fresh(); for (auto &s : set) e->set(s.first, s.second); e->reset(); auto x = run(*e, sec, ev, bpm); const M m = meas(x, 2); std::printf("%-10s rms %.1f dB  peak %.1f  highs %d %%\n", name, db(m.rms), db(m.peak), (int)(m.hi * 100)); wav(out + "/" + name + ".wav", x); };
        std::vector<Ev> cm = {{0, 36, .7f}, {.4, 48, .6f}, {.8, 55, .6f}, {1.2, 63, .6f}, {14, 36, 0}, {14, 48, 0}, {14, 55, 0}, {14, 63, 0}};
        demo("init", {}, cm, 24);
        demo("melt", {{SIGIL, ch(4, NSIGIL)}, {SPEED, .75f}, {MELT, .1f}, {CHIP_A, ch(0, NCHIP)}, {TORCH, .6f}}, {{0, 45, .7f}, {3, P_(MELT), .5f}, {6, P_(MELT), 1}, {9, P_(SPEED), .3f}, {16, 45, 0}}, 24);
        demo("wrath", {{CHIP_A, ch(4, NCHIP)}, {CHIP_B, ch(5, NCHIP)}}, {{0, 33, .8f}, {5, P_(WRATH), .5f}, {9, P_(WRATH), 1}, {15, 33, 0}}, 20);
    }
    std::printf("engine: %s\n", bad ? "FAILED" : "passed");
    return bad ? 1 : 0;
}
