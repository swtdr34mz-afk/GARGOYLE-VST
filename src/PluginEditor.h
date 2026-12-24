/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 swtdr34mz */
/* The window: the dungeon (Dungeon.h) draws one picture, twenty-odd times a second and only what moves; over it lie the hands, one
 * unseen component for each control, so the host's menus, the tooltips and typed values find their parameter. */
#pragma once
#include "Dungeon.h"
#include "PluginProcessor.h"
#include "SwtdHelp.h"
#include "SwtdWelcome.h"
#include "TipsText.h"
#include "../common/SwtdPicture.h"

class GgPanel;
/* a control: a parameter to drag, or something to press */
class Hand : public juce::Component
{
public:
    enum Kind { KNOB, SLIDE, PICK, TOGGLE, PRESS };
    Hand(GgPanel &pn, dg::Dungeon::R r, Kind k, int param, int id, juce::String label) : panel(pn), at(r), kind(k), param(param), id(id) { setName(label); setTitle(label); setMouseCursor(k == KNOB ? juce::MouseCursor::UpDownResizeCursor : juce::MouseCursor::PointingHandCursor); }
    ~Hand() override;
    void mouseDown(const juce::MouseEvent &) override;
    void mouseDrag(const juce::MouseEvent &) override;
    void mouseUp(const juce::MouseEvent &) override;
    void mouseDoubleClick(const juce::MouseEvent &) override;
    void mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &) override;
    void mouseEnter(const juce::MouseEvent &) override;
    void mouseExit(const juce::MouseEvent &) override;
    GgPanel &panel; const dg::Dungeon::R at; const Kind kind; const int param, id;
private:
    float start = 0, acc = 0, lastD = 0; bool held = false, menu = false;
};

class GgPanel : public juce::Component, private juce::Timer
{
public:
    explicit GgPanel(GgProcessor &);
    ~GgPanel() override;
    juce::uint32 woke = 0;                                  /* when a click sent the title away */
    void paint(juce::Graphics &) override;
    void resized() override { place(); }
    void mouseDown(const juce::MouseEvent &) override { if (st.splash > 0) st.splash = std::min(st.splash, .36f); }
    void tick(double dt);                                /* one frame (the timer's; the tests' too) */
    void press(int id, const juce::MouseEvent *e = nullptr);
    void show(int view, int room);
    void walk(int to);
    void presetMenu(juce::Component &);
    void stepPreset(int d);
    void stepList(int p, int d);
    GgProcessor &proc;
    dg::State st;
    std::vector<std::unique_ptr<Hand>> hands;
    const juce::Image &picture() const { return img; }
private:
    void timerCallback() override;
    void build();
    void place();
    void refresh();
    dg::Dungeon dun;
    juce::Image img{juce::Image::ARGB, dg::Dungeon::W, dg::Dungeon::H, true, juce::SoftwareImageType()}, img2;
    void blit(dg::Dungeon::R);
    double t = 0, lastMs = 0; int notes = 0, thump = 0, tickN = 0; float want[20]{}; int frameNo = 0; bool two = false;
    std::unique_ptr<juce::FileChooser> chooser;
    friend class Hand;
};

class GgEditor : public juce::AudioProcessorEditor
{
public:
    explicit GgEditor(GgProcessor &);
    ~GgEditor() override;
    void resized() override;
    void paint(juce::Graphics &g) override { g.fillAll(juce::Colours::black); }
    GgPanel &getPanel() { return panel; }
    swtd::Tips &getTips() { return tips; }
    swtd::HelpButton &getHelp() { return help; }
private:
    GgProcessor &proc;
    GgPanel panel;
    bool ready = false;
    swtd::Tips tips{this, "gargoyle-vst", kTips};
    swtd::ValueEntry values{this, tips};
    swtd::HelpButton help{"gargoyle-vst"};
    std::unique_ptr<welcome::Card> card;
    swtd::SoftWindow softWindow{*this};          /* Windows: drawn in software (SwtdPicture.h) */
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(GgEditor)
};
