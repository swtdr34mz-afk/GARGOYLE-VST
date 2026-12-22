/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 swtdr34mz */
/* GARGOYLE as a plugin (VST3, AU on the Mac, LV2 on Linux) and a standalone app: the engine (dsp/Engine.h) at the host's rate, its
 * knobs as the host's parameters, eight snapshots and the presets in the project. */
#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <array>
#include <atomic>
#include <memory>
#include "../dsp/Engine.h"
#include "SwtdMidiLearn.h"

class GgProcessor : public juce::AudioProcessor, public swtd::MidiLearnHost
{
public:
    swtd::MidiLearn midiLearn;
    swtd::MidiLearn &getMidiLearn() override { return midiLearn; }

    GgProcessor();
    ~GgProcessor() override = default;
    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    void reset() override { resetReq.store(true); }
    bool isBusesLayoutSupported(const BusesLayout &) const override;
    void processBlock(juce::AudioBuffer<float> &, juce::MidiBuffer &) override;
    juce::AudioProcessorEditor *createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "GARGOYLE"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 12.0; }
    int getNumPrograms() override;
    int getCurrentProgram() override { return program.load(); }
    void setCurrentProgram(int) override;
    const juce::String getProgramName(int) override;
    void changeProgramName(int, const juce::String &) override {}
    void getStateInformation(juce::MemoryBlock &) override;
    void setStateInformation(const void *, int) override;

    juce::AudioProcessorValueTreeState apvts;
    juce::RangedAudioParameter *param(int p) const { return params[(size_t)p]; }
    float value(int p) const { return raw[(size_t)p]->load(); }
    void setValue(int p, float v);                       /* as one gesture: the host records it */

    /* presets: INIT and three SIGNATURE sounds; the player's own are files */
    static juce::File presetFolder();
    void applyFactory(int i);
    bool savePreset(const juce::File &);
    bool loadPreset(const juce::File &);
    juce::String presetName() const { const juce::ScopedLock l(nameLock); return name; }
    /* what a preset or a snapshot leaves alone: whether it sounds (HOLD, FREEZE), how loud, tempo, tuning, split */
    static bool keeps(int p) { return p == gg::HOLD || p == gg::FREEZE || p == gg::VOLUME || p == gg::TEMPO || p == gg::TUNE || p == gg::SPLIT; }
    void randomize();

    struct Snap { bool has = false; std::array<float, gg::NP> v{}; juce::String name; };
    std::array<Snap, 8> snaps;                           /* (message thread) */
    int snapNow = -1;
    void snapSave(int i);
    void snapLoad(int i);

    /* what the dungeon hears, a moment after it sounded */
    struct Seen { std::atomic<float> level{0}, low{0}, high{0}, ghost{0}, arp{0}, duck{0}; std::atomic<float> omen[4]; std::atomic<int> notes{0}, thump{0}, tick{0}, tone{0}, voices{0}; } seen;
    static constexpr int RING = 2048;
    std::array<std::atomic<float>, RING> ring{}; std::atomic<int> ringAt{0};

    std::atomic<float> uiScale{0.0f};
    int uiView = 0, uiRoom = 0;
    gg::Engine &engine() { return *eng; }

private:
    juce::SharedResourcePointer<gg::ChipTables> chips;   /* (before the engine: it reads them) */
    std::unique_ptr<gg::Engine> eng;
    std::array<juce::RangedAudioParameter *, gg::NP> params{};
    std::array<std::atomic<float> *, gg::NP> raw{};
    std::atomic<int> program{0};
    std::atomic<bool> resetReq{false}, changeReq{false};
    juce::CriticalSection nameLock;
    juce::String name{"INIT"};
    void setName(const juce::String &n) { const juce::ScopedLock l(nameLock); name = n; }
    void applyAll(const std::array<float, gg::NP> &);
    bool ready = false;
    float mono[512]{};
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(GgProcessor)
};
