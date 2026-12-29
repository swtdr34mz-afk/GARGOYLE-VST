/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 swtdr34mz */
#include "PluginProcessor.h"
#include "SwtdFolder.h"
#include "SwtdGesture.h"
#include <map>

namespace {
juce::String longName(int p)
{
    if (p >= gg::OMEN) { static const char *const N[] = {"OMEN I ", "OMEN II ", "OMEN III ", "OMEN IV "}; return juce::String(N[(p - gg::OMEN) / 4]) + gg::INFO[p].name; }
    if (p == gg::GLEVEL) return "GROOVE LEVEL";
    if (p == gg::VOLUME) return "MASTER VOLUME";
    return gg::INFO[p].name;
}
/* typed text to a value: a list's word (or its number), else the place whose own text shows that number */
float parse(int p, const juce::String &t0)
{
    const auto t = t0.trim().toUpperCase();
    const int st = gg::INFO[p].steps, n = st ? st : 2001;
    for (int i = 0; i < n; ++i) if (juce::String(gg::text(p, (float)i / (float)(n - 1))) == t) return (float)i / (float)(n - 1);
    auto num = [](const juce::String &s) { double x = s.getDoubleValue(); if (s.contains("K")) x *= 1000; else if (s.contains("MS")) x *= .001; return x; };
    if (st) return juce::jlimit(0.0f, 1.0f, (float)(t.getIntValue() - 1) / (float)(st - 1));
    if (p == gg::TORCH && num(t) > 0) return juce::jlimit(0.0f, 1.0f, (float)(std::log(num(t) / gg::torchHz(0)) / std::log(gg::torchHz(1) / gg::torchHz(0))));
    const double want = num(t); double best = 1e18; float at = gg::INFO[p].def, first = at;
    for (int i = 0; i < n; ++i) { const float v = (float)i / (float)(n - 1); const juce::String s(gg::text(p, v)); if (!s.containsAnyOf("0123456789")) continue; const double d = std::abs(num(s) - want); if (d < best - 1e-9) { best = d; at = first = v; } else if (d < best + 1e-9) at = v; }
    return .5f * (first + at);   /* (the middle of the places that read the same) */
}
juce::AudioProcessorValueTreeState::ParameterLayout layout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    for (int p = 0; p < gg::NP; ++p) {
        const auto &i = gg::INFO[p];
        juce::NormalisableRange<float> r(0.0f, 1.0f, i.steps ? 1.0f / (float)(i.steps - 1) : 0.0f);
        l.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID(i.id, 1), longName(p), r, i.def,
            juce::AudioParameterFloatAttributes().withStringFromValueFunction([p](float v, int) { return juce::String(gg::text(p, v)); }).withValueFromStringFunction([p](const juce::String &t) { return parse(p, t); })));
    }
    return l;
}
/* ------------------------------------------------------------------------------- INIT and the three SIGNATURE sounds --- */
using Set = std::map<int, float>;
const std::pair<const char *, Set> FACTORY[4] = {
    {"INIT", {}},
    /* sus chords out of an old cartridge: two chips breathing against each other, the arpeggio half melted, a wide slow echo */
    {"SIGNATURE POLY", {{gg::CHIP_A, gg::ch(0, 16)}, {gg::CHIP_B, gg::ch(9, 16)}, {gg::QUEST, .42f}, {gg::RUNE, .30f}, {gg::MIRROR, .45f}, {gg::HORDE, .55f}, {gg::SIGIL, gg::ch(2, 12)}, {gg::OCTAVES, .5f}, {gg::SPEED, .52f}, {gg::MELT, .52f},
        {gg::TORCH, .66f}, {gg::FLAME, .22f}, {gg::AWAKEN, .30f}, {gg::SLUMBER, .50f}, {gg::DEPTHS, .18f}, {gg::PORTAL, gg::ch(6, 9)}, {gg::WEIGHT, .30f}, {gg::WIDTH, .8f}, {gg::ECHO, .46f}, {gg::TIME, gg::ch(5, 9)}, {gg::HAUNT, .48f}, {gg::FOG, .60f},
        {gg::HALL, .40f}, {gg::DECAY, .42f}, {gg::GHOSTS, .30f}, {gg::OMEN, gg::ch(2, 20)}, {gg::OMEN + 1, gg::ch(7, 10)}, {gg::OMEN + 2, .30f}, {gg::OMEN + 3, gg::ch(1, 12)}}},
    /* a choir of 8-bit voices over Mega Drive brass, opening like a gate over half a minute */
    {"SIGNATURE PAD", {{gg::CHIP_A, gg::ch(15, 16)}, {gg::CHIP_B, gg::ch(4, 16)}, {gg::QUEST, .38f}, {gg::RUNE, .28f}, {gg::MIRROR, .30f}, {gg::HORDE, .72f}, {gg::BITS, .16f}, {gg::TORCH, .60f}, {gg::FLAME, .10f}, {gg::AWAKEN, .68f}, {gg::SLUMBER, .62f},
        {gg::DEPTHS, .30f}, {gg::PORTAL, gg::ch(2, 9)}, {gg::WEIGHT, .34f}, {gg::WIDTH, .85f}, {gg::ECHO, .28f}, {gg::HAUNT, .45f}, {gg::FOG, .85f}, {gg::HALL, .54f}, {gg::DECAY, .50f}, {gg::GHOSTS, .55f}, {gg::MOON, .42f}, {gg::WANDER, .55f},
        {gg::OMEN, gg::ch(1, 20)}, {gg::OMEN + 1, 0}, {gg::OMEN + 2, .55f}, {gg::OMEN + 3, gg::ch(1, 12)}, {gg::OMEN + 4, gg::ch(2, 20)}, {gg::OMEN + 5, gg::ch(7, 10)}, {gg::OMEN + 6, .35f}, {gg::OMEN + 7, 0}}},
    /* one key: Atari poly growl on a 1-bit floor, a heartbeat that pulls everything down */
    {"SIGNATURE BASS", {{gg::MODE, 0}, {gg::CHIP_A, gg::ch(5, 16)}, {gg::CHIP_B, gg::ch(10, 16)}, {gg::QUEST, .45f}, {gg::RUNE, .34f}, {gg::MIRROR, .45f}, {gg::HORDE, .38f}, {gg::BITS, .35f}, {gg::DENSITY, .45f}, {gg::PUMP, .62f}, {gg::GLEVEL, .62f},
        {gg::TORCH, .56f}, {gg::FLAME, .34f}, {gg::AWAKEN, .28f}, {gg::SLUMBER, .45f}, {gg::DEPTHS, .52f}, {gg::PORTAL, gg::ch(4, 9)}, {gg::WEIGHT, .58f}, {gg::WIDTH, .55f}, {gg::ECHO, .22f}, {gg::HALL, .26f}, {gg::DECAY, .30f}, {gg::GHOSTS, .12f}, {gg::CREEP, .42f},
        {gg::OMEN, gg::ch(12, 20)}, {gg::OMEN + 1, gg::ch(2, 10)}, {gg::OMEN + 2, .42f}, {gg::OMEN + 3, 0}}}};
} // namespace

GgProcessor::GgProcessor() : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true)), apvts(*this, nullptr, "GARGOYLE", layout())
{
    for (int p = 0; p < gg::NP; ++p) { params[(size_t)p] = apvts.getParameter(gg::INFO[p].id); raw[(size_t)p] = apvts.getRawParameterValue(gg::INFO[p].id); }
    eng = std::make_unique<gg::Engine>(*chips);
}
bool GgProcessor::isBusesLayoutSupported(const BusesLayout &l) const { return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo() || l.getMainOutputChannelSet() == juce::AudioChannelSet::mono(); }
void GgProcessor::prepareToPlay(double rate, int)
{
    for (int p = 0; p < gg::NP; ++p) eng->set(p, value(p));
    eng->prepare(rate);
    setLatencySamples(eng->latency());
    ready = true;
}
void GgProcessor::setValue(int p, float v)
{
    auto *q = param(p); v = juce::jlimit(0.0f, 1.0f, v);
    if (std::abs(q->getValue() - v) < 1e-6f) return;
    swtd::gestureBegin(q); q->setValueNotifyingHost(v); swtd::gestureEnd(q);
}

void GgProcessor::processBlock(juce::AudioBuffer<float> &buf, juce::MidiBuffer &midi)
{
    juce::ScopedNoDenormals nd;
    const int N = buf.getNumSamples(), ch = buf.getNumChannels();
    if (!ready || ch < 1) { buf.clear(); midi.clear(); return; }
    if (resetReq.exchange(false)) eng->reset();
    if (changeReq.exchange(false)) eng->change();        /* (before the new knobs) */
    for (int p = 0; p < gg::NP; ++p) eng->set(p, value(p));
    eng->setHold(value(gg::HOLD) > .5f);
    gg::Engine::Transport tr;
    if (wrapperType != wrapperType_Standalone) if (auto *ph = getPlayHead()) if (auto pos = ph->getPosition()) {
        if (auto b = pos->getBpm()) tr.bpm = juce::jlimit(20.0, 400.0, *b);
        if (auto q = pos->getPpqPosition()) { tr.ppq = *q; tr.playing = pos->getIsPlaying(); }
    }
    const double beat = (tr.bpm > 0 ? tr.bpm : (double)gg::tempoBpm(value(gg::TEMPO))) / 60.0 / getSampleRate();
    float *L = buf.getWritePointer(0), *R = ch > 1 ? buf.getWritePointer(1) : nullptr;
    int at = 0;
    const auto to = [&](int end) {
        while (at < end) { const int m = R ? end - at : juce::jmin(512, end - at); eng->render(L + at, R ? R + at : mono, m, tr); if (!R) for (int i = 0; i < m; ++i) L[at + i] = .5f * (L[at + i] + mono[i]); tr.ppq += beat * m; at += m; }
    };
    for (const auto meta : midi) {
        if (meta.numBytes > 3) continue;                  /* (SysEx: not ours, and a copy would ask for memory) */
        const auto m = meta.getMessage();
        if (midiLearn.handle(m, *this, false)) continue;
        to(juce::jlimit(0, N, meta.samplePosition));
        if (m.isNoteOn()) eng->noteOn(m.getNoteNumber(), m.getFloatVelocity());
        else if (m.isNoteOff()) eng->noteOff(m.getNoteNumber());
        else if (m.isPitchWheel()) eng->bend((float)(m.getPitchWheelValue() - 8192) / 8192.0f * 2.0f);
        else if (m.isChannelPressure()) eng->pressure((float)m.getChannelPressureValue() / 127.0f);
        else if (m.isAftertouch()) eng->pressure((float)m.getAfterTouchValue() / 127.0f);
        else if (m.isController() && m.getControllerNumber() == 74) eng->cc74((float)(m.getControllerValue() - 64) / 64.0f);
        else if (m.isSustainPedalOn()) eng->pedal(true);
        else if (m.isSustainPedalOff() || m.isResetAllControllers()) eng->pedal(false);
        else if (m.isAllSoundOff()) eng->reset();
        else if (m.isAllNotesOff()) eng->allOff();
    }
    midi.clear();
    to(N);
    for (int c = 2; c < ch; ++c) buf.clear(c, 0, N);
    const auto &v = eng->view; const auto rl = std::memory_order_relaxed;
    seen.level.store(v.level, rl); seen.low.store(v.low, rl); seen.high.store(v.high, rl); seen.ghost.store(v.ghost, rl); seen.arp.store(v.arp, rl); seen.duck.store(v.duck, rl); seen.voices.store(v.voices, rl);
    for (int i = 0; i < 4; ++i) seen.omen[i].store(v.omen[i], rl);
    seen.notes.store(v.notes, rl); seen.thump.store(v.thump, rl); seen.tick.store(v.tick, rl); seen.tone.store(v.tone, rl);
    int w = ringAt.load(rl); for (int i = 0; i < N; ++i) { ring[(size_t)w].store(L[i], rl); w = (w + 1) & (RING - 1); } ringAt.store(w, rl);
}

/* ------------------------------------------------------------------------------------------------------- presets --- */
int GgProcessor::getNumPrograms() { return 4; }
const juce::String GgProcessor::getProgramName(int i) { return FACTORY[juce::jlimit(0, 3, i)].first; }
void GgProcessor::setCurrentProgram(int i) { applyFactory(i); }
void GgProcessor::applyAll(const std::array<float, gg::NP> &v) { for (int p = 0; p < gg::NP; ++p) if (!keeps(p)) setValue(p, v[(size_t)p]); }
void GgProcessor::applyFactory(int i)
{
    i = juce::jlimit(0, 3, i); program.store(i);
    std::array<float, gg::NP> v; for (int p = 0; p < gg::NP; ++p) v[(size_t)p] = gg::INFO[p].def;
    for (auto &s : FACTORY[i].second) v[(size_t)s.first] = s.second;
    changeReq.store(true); applyAll(v); setName(FACTORY[i].first); snapNow = -1;
}
juce::File GgProcessor::presetFolder() { auto d = swtd::folder::of("GARGOYLE").getChildFile("Presets"); d.createDirectory(); return d; }
bool GgProcessor::savePreset(const juce::File &f)
{
    juce::XmlElement x("GARGOYLE_PRESET"); x.setAttribute("version", 1);
    for (int p = 0; p < gg::NP; ++p) if (!keeps(p)) x.setAttribute(gg::INFO[p].id, (double)value(p));
    if (!x.writeTo(f)) return false;
    setName(f.getFileNameWithoutExtension().toUpperCase()); return true;
}
bool GgProcessor::loadPreset(const juce::File &f)
{
    if (f.getSize() > 65536) return false;
    auto x = juce::XmlDocument::parse(f); if (x == nullptr || !x->hasTagName("GARGOYLE_PRESET")) return false;
    std::array<float, gg::NP> v; for (int p = 0; p < gg::NP; ++p) { const double d = x->getDoubleAttribute(gg::INFO[p].id, (double)gg::INFO[p].def); v[(size_t)p] = std::isfinite(d) ? juce::jlimit(0.0f, 1.0f, (float)d) : gg::INFO[p].def; }
    changeReq.store(true); applyAll(v); setName(f.getFileNameWithoutExtension().toUpperCase()); snapNow = -1; return true;
}
void GgProcessor::snapSave(int i)
{
    auto &s = snaps[(size_t)i]; s.has = true; for (int p = 0; p < gg::NP; ++p) s.v[(size_t)p] = value(p);
    s.name = gg::CHIPS[gg::pick(value(gg::QUEST) > .5f ? value(gg::CHIP_B) : value(gg::CHIP_A), gg::NCHIP)].name; snapNow = i;
    updateHostDisplay(ChangeDetails().withNonParameterStateChanged(true));
}
void GgProcessor::snapLoad(int i) { if (snaps[(size_t)i].has) { applyAll(snaps[(size_t)i].v); snapNow = i; } }

/* RANDOMIZE: a new drone each time, but one that stays an instrument (the bass kept, no shrill corner, no wall of noise) */
void GgProcessor::randomize()
{
    juce::Random r; auto u = [&](float a, float b) { return a + (b - a) * r.nextFloat(); }; auto li = [&](int n, int from = 0) { return gg::ch(from + r.nextInt(n - from), n); };
    std::array<float, gg::NP> v; for (int p = 0; p < gg::NP; ++p) v[(size_t)p] = value(p);
    auto s = [&](int p, float x) { v[(size_t)p] = x; };
    const int a = r.nextInt(gg::NCHIP); s(gg::CHIP_A, gg::ch(a, gg::NCHIP)); s(gg::CHIP_B, gg::ch((a + 1 + r.nextInt(gg::NCHIP - 1)) % gg::NCHIP, gg::NCHIP)); s(gg::QUEST, u(.15f, .7f));
    s(gg::RUNE, u(.05f, .85f)); s(gg::MIRROR, u(.05f, .85f)); s(gg::HORDE, u(.2f, .85f)); s(gg::BITS, r.nextFloat() < .75f ? u(.05f, .35f) : u(.4f, .9f));
    s(gg::SIGIL, r.nextFloat() < .45f ? 0.0f : li(gg::NSIGIL, 1)); s(gg::SPEED, u(.1f, .8f)); s(gg::MELT, u(.25f, 1)); s(gg::OCTAVES, r.nextFloat() < .7f ? 0.0f : .5f);
    s(gg::TORCH, u(.46f, .74f)); s(gg::FLAME, u(0, .4f)); s(gg::AWAKEN, u(.2f, .7f)); s(gg::SLUMBER, u(.4f, .8f));
    s(gg::DEPTHS, u(.1f, .5f)); s(gg::PORTAL, gg::ch(1 + r.nextInt(6), gg::NPORTAL)); s(gg::WEIGHT, u(.1f, .6f)); s(gg::WIDTH, u(.45f, .9f));
    s(gg::ECHO, u(0, .5f)); s(gg::TIME, li(gg::NTIME, 2)); s(gg::HAUNT, u(.3f, .75f)); s(gg::FOG, u(.2f, 1)); s(gg::HALL, u(.15f, .6f)); s(gg::DECAY, u(.35f, .8f)); s(gg::GHOSTS, u(0, .6f)); s(gg::MOON, u(.25f, .65f));
    s(gg::WANDER, u(.15f, .7f));
    for (int i = 0; i < gg::NOMEN; ++i) { const int o = gg::OMEN + 4 * i; s(o, li(14)); s(o + 1, li(gg::NSHAPE)); s(o + 2, r.nextFloat() < .5f ? u(.1f, .45f) : 0.0f); int pt = r.nextInt(gg::NPATH); if (pt == 7) pt = 0; s(o + 3, gg::ch(pt, gg::NPATH)); }
    changeReq.store(true); applyAll(v); setName("RANDOM"); snapNow = -1;
}

/* --------------------------------------------------------------------------------------------------------- state --- */
void GgProcessor::getStateInformation(juce::MemoryBlock &out)
{
    auto st = apvts.copyState(); midiLearn.save(st, *this);
    std::unique_ptr<juce::XmlElement> x(st.createXml());
    x->setAttribute("presetName", presetName()); x->setAttribute("program", program.load()); x->setAttribute("uiView", uiView); x->setAttribute("uiRoom", uiRoom); x->setAttribute("snapNow", snapNow);
    if (uiScale.load() > 0) x->setAttribute("uiScale", (double)uiScale.load());
    for (int i = 0; i < 8; ++i) if (snaps[(size_t)i].has) { auto *e = x->createNewChildElement("SNAPSHOT"); e->setAttribute("slot", i); e->setAttribute("name", snaps[(size_t)i].name); for (int p = 0; p < gg::NP; ++p) e->setAttribute(gg::INFO[p].id, (double)snaps[(size_t)i].v[(size_t)p]); }
    copyXmlToBinary(*x, out);
}
void GgProcessor::setStateInformation(const void *d, int n)
{
    std::unique_ptr<juce::XmlElement> x(getXmlFromBinary(d, n)); if (x == nullptr || !x->hasTagName(apvts.state.getType())) return;
    setName(x->getStringAttribute("presetName", "INIT")); program.store(juce::jlimit(0, 3, x->getIntAttribute("program"))); uiView = juce::jlimit(0, 3, x->getIntAttribute("uiView")); uiRoom = juce::jlimit(0, 7, x->getIntAttribute("uiRoom")); snapNow = x->getIntAttribute("snapNow", -1); uiScale.store((float)x->getDoubleAttribute("uiScale", 0));
    for (auto &s : snaps) s = {};
    for (juce::XmlElement *e = x->getChildByName("SNAPSHOT"), *nx; e != nullptr; e = nx) { nx = e->getNextElementWithTagName("SNAPSHOT"); const int i = e->getIntAttribute("slot", -1); if (i >= 0 && i < 8) { auto &s = snaps[(size_t)i]; s.has = true; s.name = e->getStringAttribute("name"); for (int p = 0; p < gg::NP; ++p) s.v[(size_t)p] = juce::jlimit(0.0f, 1.0f, (float)e->getDoubleAttribute(gg::INFO[p].id, (double)gg::INFO[p].def)); } x->removeChildElement(e, true); }
    for (auto *a : {"presetName", "program", "uiView", "uiRoom", "snapNow", "uiScale"}) x->removeAttribute(a);
    auto st = juce::ValueTree::fromXml(*x); midiLearn.load(st, *this); apvts.replaceState(st);
}
juce::AudioProcessor *JUCE_CALLTYPE createPluginFilter() { return new GgProcessor(); }
