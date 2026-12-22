/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 swtdr34mz (GARGOYLE) */
/* GARGOYLE's knobs: one table for the engine, the host and the dungeon. Every value is 0..1 (a list: its entry spread over
 * 0..1). No JUCE in here. */
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>

namespace gg
{
enum P {
    CHIP_A, CHIP_B, QUEST, WRATH, HOLD, FREEZE,
    RUNE, MIRROR, HORDE, BITS,                 /* SUMMON */
    STYLE, DENSITY, PUMP, GLEVEL,              /* GROOVE */
    SIGIL, SPEED, MELT, OCTAVES,               /* SPELL */
    TORCH, FLAME, AWAKEN, SLUMBER,             /* RITUAL */
    DEPTHS, PORTAL, WEIGHT, WIDTH,             /* ABYSS */
    ECHO, TIME, HAUNT, FOG,                    /* ECHO */
    HALL, DECAY, GHOSTS, MOON,                 /* CATHEDRAL */
    CREEP, WANDER, TOUCH, TUNE,                /* LORE */
    MODE, TEMPO, SPLIT, VOLUME,                /* LAIR */
    OMEN,                                      /* OMEN I..IV: RATE, SHAPE, POWER, PATH each */
    NP = OMEN + 16
};
enum { NCHIP = 16, NSTYLE = 11, NSIGIL = 12, NPORTAL = 9, NTIME = 9, NRATE = 20, NSHAPE = 10, NPATH = 12, NOMEN = 4 };

struct Chip { const char *name, *sub, *rune; };
inline const Chip CHIPS[NCHIP] = {
    {"TORCHLIGHT", "NES PULSE", "the pulse's width"},
    {"CRYPT CHOIR", "GAME BOY WAVE", "4-bit waves from flute to reed"},
    {"BONE FLUTE", "MASTER SYSTEM PSG", "from square to a thin needle"},
    {"IRON GOLEM", "MEGA DRIVE FM", "how hard the four operators bend each other"},
    {"DRAGON HORN", "MEGA DRIVE BRASS", "feedback: from soft horn to roar"},
    {"POKEY CURSE", "ATARI 800 POLY", "the polynomial counters"},
    {"RUSTED GATE", "ATARI 2600 TIA", "its strange divided waves"},
    {"STONE ORGAN", "ATARI ST BUZZER", "the envelope's buzz over the square"},
    {"ADLIB HALL", "MS-DOS OPL2", "two operators, from sine to glass"},
    {"MAGE TOWER", "MS-DOS OPL3", "half and folded sines"},
    {"PC SPEAKER", "MS-DOS 1 BIT", "one bit, more and more pulses"},
    {"SID RITUAL", "C64 RING", "the ring modulator's ratio"},
    {"HYDRA", "C64 SYNC", "the hard sync's sweep"},
    {"SKELETON", "NES TRIANGLE", "the stepped triangle folds over"},
    {"WIND OF ABYSS", "NES NOISE", "from a low wind to a hiss, always in tune"},
    {"SPELLBOOK", "SOUND BLASTER VOICE", "a choir's vowels: OO, OH, AH, EH, EE"}};
inline const char *const STYLES[NSTYLE] = {"OFF", "HEARTBEAT", "FOOTSTEPS", "DRIPS", "CHAINS", "WINGS", "RITUAL", "BELL", "BONES", "RUMBLE", "TORCH"};
struct Sigil { const char *name; int n; int t[4]; };
inline const Sigil SIGILS[NSIGIL] = {
    {"OFF", 1, {0}}, {"OCTAVE", 2, {0, 12}}, {"FIFTH", 2, {0, 7}}, {"FOURTH", 2, {0, 5}}, {"MINOR", 3, {0, 3, 7}}, {"MAJOR", 3, {0, 4, 7}},
    {"SUS 2", 3, {0, 2, 7}}, {"SUS 4", 3, {0, 5, 7}}, {"MINOR 7", 4, {0, 3, 7, 10}}, {"MAJOR 7", 4, {0, 4, 7, 11}}, {"MINOR 9", 4, {0, 3, 7, 14}}, {"SIX", 4, {0, 4, 7, 9}}};
inline const int PORTALS[NPORTAL] = {-24, -19, -12, -5, 0, 7, 12, 19, 24};
struct Beat { const char *name; float beats; };
inline const Beat TIMES[NTIME] = {{"1/16", .25f}, {"1/8 T", 1.f / 3}, {"1/8", .5f}, {"1/8 D", .75f}, {"1/4", 1}, {"1/4 D", 1.5f}, {"1/2", 2}, {"1/2 D", 3}, {"1 BAR", 4}};
struct Rate { const char *name; float hz, beats; };        /* hz: free, beats: a cycle in beats */
inline const Rate RATES[NRATE] = {
    {"60 S", 1 / 60.f, 0}, {"30 S", 1 / 30.f, 0}, {"16 S", 1 / 16.f, 0}, {"8 S", 1 / 8.f, 0}, {"4 S", 1 / 4.f, 0}, {"2 S", .5f, 0}, {"1 HZ", 1, 0},
    {"2 HZ", 2, 0}, {"4 HZ", 4, 0}, {"6 HZ", 6, 0}, {"8 BARS", 0, 32}, {"4 BARS", 0, 16}, {"2 BARS", 0, 8}, {"1 BAR", 0, 4}, {"1/2", 0, 2}, {"1/4", 0, 1},
    {"1/8 D", 0, .75f}, {"1/8", 0, .5f}, {"1/8 T", 0, 1.f / 3}, {"1/16", 0, .25f}};
inline const char *const SHAPES[NSHAPE] = {"SINE", "TRIANGLE", "SWELL", "SINK", "GATE", "STAIRS", "CHANCE", "DRIFT", "HEART", "CHAOS"};
inline const char *const PATHS[NPATH] = {"TORCH", "RUNE", "MIRROR", "QUEST", "HORDE", "BITS", "MELT", "TUNE", "BREATH", "WIDTH", "ECHO", "GHOSTS"};
inline const int PATH_P[NPATH] = {TORCH, RUNE, MIRROR, QUEST, HORDE, BITS, MELT, -1, -2, WIDTH, ECHO, GHOSTS};
inline const char *const MODES[3] = {"DRONE", "POLY", "SPLIT"};

struct Info { const char *id, *name; int steps; float def; };   /* steps: 0 a value, else a list's length */
constexpr float ch(int i, int n) { return (float)i / (float)(n - 1); }
inline const Info INFO[NP] = {
    {"chip_a", "CHIP A", NCHIP, ch(1, NCHIP)}, {"chip_b", "CHIP B", NCHIP, ch(3, NCHIP)}, {"quest", "QUEST", 0, .35f}, {"wrath", "WRATH", 0, 0},
    {"hold", "HOLD", 2, 0}, {"freeze", "FREEZE", 2, 0},
    {"rune", "RUNE", 0, .40f}, {"mirror", "MIRROR", 0, .35f}, {"horde", "HORDE", 0, .45f}, {"bits", "BITS", 0, .25f},
    {"style", "STYLE", NSTYLE, 0}, {"density", "DENSITY", 0, .5f}, {"pump", "PUMP", 0, .4f}, {"groove_level", "LEVEL", 0, .6f},
    {"sigil", "SIGIL", NSIGIL, 0}, {"speed", "SPEED", 0, .35f}, {"melt", "MELT", 0, .6f}, {"octaves", "OCTAVES", 3, 0},
    {"torch", "TORCH", 0, .72f}, {"flame", "FLAME", 0, .15f}, {"awaken", "AWAKEN", 0, .45f}, {"slumber", "SLUMBER", 0, .48f},
    {"depths", "DEPTHS", 0, .3f}, {"portal", "PORTAL", NPORTAL, ch(2, NPORTAL)}, {"weight", "WEIGHT", 0, .25f}, {"width", "WIDTH", 0, .6f},
    {"echo", "ECHO", 0, .3f}, {"time", "TIME", NTIME, ch(5, NTIME)}, {"haunt", "HAUNT", 0, .42f}, {"fog", "FOG", 0, .5f},
    {"hall", "HALL", 0, .32f}, {"decay", "DECAY", 0, .38f}, {"ghosts", "GHOSTS", 0, .2f}, {"moon", "MOON", 0, .45f},
    {"creep", "CREEP", 0, .2f}, {"wander", "WANDER", 0, .35f}, {"touch", "TOUCH", 0, .4f}, {"tune", "TUNE", 0, .5f},
    {"mode", "MODE", 3, ch(1, 3)}, {"tempo", "TEMPO", 0, .3f}, {"split", "SPLIT", 0, 36.f / 72}, {"volume", "VOLUME", 0, .7f},
    {"omen1_rate", "RATE", NRATE, ch(3, NRATE)}, {"omen1_shape", "SHAPE", NSHAPE, 0}, {"omen1_power", "POWER", 0, 0}, {"omen1_path", "PATH", NPATH, 0},
    {"omen2_rate", "RATE", NRATE, ch(2, NRATE)}, {"omen2_shape", "SHAPE", NSHAPE, ch(7, NSHAPE)}, {"omen2_power", "POWER", 0, 0}, {"omen2_path", "PATH", NPATH, ch(1, NPATH)},
    {"omen3_rate", "RATE", NRATE, ch(13, NRATE)}, {"omen3_shape", "SHAPE", NSHAPE, ch(1, NSHAPE)}, {"omen3_power", "POWER", 0, 0}, {"omen3_path", "PATH", NPATH, ch(3, NPATH)},
    {"omen4_rate", "RATE", NRATE, ch(1, NRATE)}, {"omen4_shape", "SHAPE", NSHAPE, ch(9, NSHAPE)}, {"omen4_power", "POWER", 0, 0}, {"omen4_path", "PATH", NPATH, ch(11, NPATH)}};

inline int pick(float v, int n) { return std::clamp((int)std::lround(v * (float)(n - 1)), 0, n - 1); }
/* what a value means */
inline float torchHz(float v) { return 90.0f * std::pow(140.0f, v); }
inline float attackSec(float v) { return .004f * std::pow(5000.0f, v); }                 /* 4 ms .. 20 s */
inline float releaseSec(float v) { return .03f * std::pow(1000.0f, v); }                 /* 30 ms .. 30 s */
inline float creepSec(float v) { return v < .005f ? 0.0f : .01f * std::pow(800.0f, v); } /* .. 8 s */
inline float decaySec(float v) { return .8f * std::pow(50.0f, v); }                      /* .8 .. 40 s */
inline float speedHz(float v) { return .06f * std::pow(500.0f, v); }                     /* .06 .. 30 steps a second */
inline float moonHz(float v) { return 1200.0f * std::pow(7.0f, v); }
inline float tempoBpm(float v) { return 40.0f + 200.0f * v; }
inline int splitNote(float v) { return 24 + (int)std::lround(v * 72.0f); }
inline float volumeDb(float v) { return v < .005f ? -120.0f : -36.0f + 42.0f * std::pow(v, .55f); }
inline float bitsLevel(float v) { return v * 4.0f; }     /* 0 smooth, 1 as the chip, 2: 3 bits, 3: 2 bits, 4: 1 bit */

inline std::string text(int p, float v)
{
    char b[32];
    auto f = [&](const char *fmt, auto x) { std::snprintf(b, sizeof b, fmt, x); return std::string(b); };
    auto sec = [&](float s) { return s < .9995f ? f("%.0f MS", s * 1000.0f) : f(s < 9.95f ? "%.1f S" : "%.0f S", s); };
    auto hz = [&](float h) { return h < 999.5f ? f("%.0f HZ", h) : f("%.1f K", h / 1000.0f); };
    if (p >= OMEN) {
        switch ((p - OMEN) & 3) {
        case 0: return RATES[pick(v, NRATE)].name;
        case 1: return SHAPES[pick(v, NSHAPE)];
        case 2: return v < .005f ? "OFF" : f("%.0f%%", v * 100.0f);
        default: return PATHS[pick(v, NPATH)];
        }
    }
    switch (p) {
    case CHIP_A: case CHIP_B: return CHIPS[pick(v, NCHIP)].name;
    case HOLD: case FREEZE: return v > .5f ? "ON" : "OFF";
    case STYLE: return STYLES[pick(v, NSTYLE)];
    case SIGIL: return SIGILS[pick(v, NSIGIL)].name;
    case OCTAVES: return f("%d", 1 + pick(v, 3));
    case PORTAL: { int s = PORTALS[pick(v, NPORTAL)]; return s ? f("%+d ST", s) : "0"; }
    case TIME: return TIMES[pick(v, NTIME)].name;
    case MODE: return MODES[pick(v, 3)];
    case BITS: return v < .03f ? "SMOOTH" : v < .37f ? (v > .22f && v < .28f ? "CHIP" : f("%.0f%%", v * 100.0f)) : v < .62f ? "3 BIT" : v < .87f ? "2 BIT" : "1 BIT";
    case SPEED: { float h = speedHz(v); return h < 1 ? f("%.1f S", 1 / h) : f("%.1f HZ", h); }
    case TORCH: return hz(torchHz(v));
    case MOON: return hz(moonHz(v));
    case AWAKEN: return sec(attackSec(v));
    case SLUMBER: return sec(releaseSec(v));
    case CREEP: return v < .005f ? "OFF" : sec(creepSec(v));
    case DECAY: return sec(decaySec(v));
    case TUNE: { float c = (v - .5f) * 200.0f; return std::fabs(c) < .5f ? "0 CT" : f("%+.0f CT", c); }
    case TEMPO: return f("%.0f BPM", tempoBpm(v));
    case SPLIT: { static const char *const N[] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"}; int n = splitNote(v); std::snprintf(b, sizeof b, "%s%d", N[n % 12], n / 12 - 2); return b; }
    case VOLUME: return v < .005f ? "OFF" : f("%+.1f DB", volumeDb(v));
    default: return f("%.0f%%", v * 100.0f);
    }
}
} // namespace gg
