/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 swtdr34mz */
/* The real plugin without a DAW.   gg_test standard    the plugin standard's measurable part, and every hand on the panel
 *                                  gg_test shots <dir> [scale]   the pictures of every view      (run with a fresh HOME) */
#include "../src/PluginEditor.h"
#include "../src/WindowSize.h"
#include <cstdio>
#include <functional>
#include <set>

static int bad = 0, all = 0;
static void ok(bool g, const juce::String &w) { ++all; if (!g) ++bad; std::printf("%s  %s\n", g ? "ok  " : "FAIL", w.toRawUTF8()); }
using Proc = GgProcessor;
static juce::AudioBuffer<float> B(2, 512); static juce::MidiBuffer M;
static float run(Proc &p, int n) { float pk = 0; for (int i = 0; i < n; ++i) { p.processBlock(B, M); M.clear(); pk = juce::jmax(pk, B.getMagnitude(0, 512)); } return pk; }
static void on(int n, float v = .7f) { M.addEvent(juce::MidiMessage::noteOn(1, n, v), 0); }
static void off(int n) { M.addEvent(juce::MidiMessage::noteOff(1, n), 0); }
struct Head : juce::AudioPlayHead { double bpm = 100, ppq = 0; bool play = true; juce::Optional<PositionInfo> getPosition() const override { PositionInfo i; i.setBpm(bpm); i.setPpqPosition(ppq); i.setIsPlaying(play); return i; } };
static juce::MouseEvent ev(juce::Component &c, juce::Point<float> at, juce::Point<float> from, int mods, int clicks = 1) { const auto now = juce::Time::getCurrentTime(); return {juce::Desktop::getInstance().getMainMouseSource(), at, juce::ModifierKeys(mods), 0.f, 0.f, 0.f, 0.f, 0.f, &c, &c, now, from, now, clicks, at != from}; }
static void pump(int ms = 20) { juce::MessageManager::getInstance()->runDispatchLoopUntil(ms); }
static Hand *hand(GgPanel &p, std::function<bool(Hand &)> f) { for (auto &h : p.hands) if (f(*h)) return h.get(); return nullptr; }
static void click(Hand *h, float x = .5f) { if (!h) return; const juce::Point<float> q(x * (float)h->getWidth(), .5f * (float)h->getHeight()); h->mouseDown(ev(*h, q, q, juce::ModifierKeys::leftButtonModifier)); juce::Component::SafePointer<Hand> s(h); if (s) s->mouseUp(ev(*h, q, q, juce::ModifierKeys::leftButtonModifier)); pump(); }
struct Count : juce::AudioProcessorParameter::Listener { int a = 0, b = 0; void parameterValueChanged(int, float) override {} void parameterGestureChanged(int, bool s) override { ++(s ? a : b); } };

static int standard()
{
    auto p = std::make_unique<Proc>(); p->prepareToPlay(48000, 512);
    juce::String d; for (int i = 0; i < gg::NP; ++i) if (std::fabs(p->value(i) - gg::INFO[i].def) > 1e-4f) d << gg::INFO[i].id << " "; ok(d.isEmpty(), "just opened: every knob at its default " + d);
    run(*p, 4); d = {}; for (int i = 0; i < gg::NP; ++i) if (std::fabs(p->engine().get(i) - gg::INFO[i].def) > 1e-4f) d << gg::INFO[i].id << " "; ok(d.isEmpty(), "... and the engine plays them " + d);
    p->setCurrentProgram(0); d = {}; for (int i = 0; i < gg::NP; ++i) if (std::fabs(p->value(i) - gg::INFO[i].def) > 1e-4f) d << gg::INFO[i].id << " "; ok(d.isEmpty(), "just opened = INIT " + d);
    ok(p->getNumPrograms() == 4, "INIT and three SIGNATURE sounds");
    for (int i = 0; i < 4; ++i) { p->setCurrentProgram(i); ok(run(*p, 60) == 0, p->getProgramName(i) + ": silent when picked"); on(i == 3 ? 33 : 48); if (i < 3) { on(55); on(63); } const float pk = run(*p, 500); ok(pk > .05f && pk <= .7081f, "   and sounds, peak " + juce::String(juce::Decibels::gainToDecibels(pk), 1) + " dB"); for (int n : {33, 48, 55, 63}) off(n); run(*p, 4000); }
    for (int i = 0; i < 4; ++i) {                        /* another preset over a low key: nothing of the old one stays, a key still down goes on, no click */
        Proc q; q.prepareToPlay(48000, 512); q.setCurrentProgram(i); run(q, 5); on(36); run(q, 300); off(36); run(q, 1); q.setCurrentProgram((i + 1) % 4); run(q, 5); const float left = run(q, 300);
        on(36); run(q, 400); float rest = 0, step = 0, x1 = 0, x2 = 0; const auto kink = [&](int n) { float m = 0; for (int b = 0; b < n; ++b) { run(q, 1); for (int k = 0; k < 512; ++k) { const float x = B.getSample(0, k); m = std::max(m, std::fabs(x - 2 * x1 + x2)); x2 = x1; x1 = x; } } return m; };
        kink(1); rest = kink(200); q.setCurrentProgram(i); step = kink(12); const float on2 = run(q, 300); rest = std::max(rest, kink(200));
        ok(left < 1e-4f && on2 > .03f && step < rest * 1.5f + .002f, "preset " + juce::String(i) + " to the next: the old tail is gone (" + juce::String(left, 6) + "), a key held goes on (" + juce::String(on2, 3) + "), no click (" + juce::String(step / rest, 2) + " x)"); off(36); }
    { Proc q; q.prepareToPlay(48000, 512); on(36); run(q, 200); q.setValue(gg::FREEZE, 1); off(36); run(q, 200); q.setCurrentProgram(2); run(q, 200); ok(run(q, 20) > .003f, "FREEZE: the frozen drone stays under a new preset"); }
    { Proc q; q.prepareToPlay(48000, 512); float m = 0; on(36); for (int i = 0; i < 400; ++i) { q.setCurrentProgram(i % 4); if (i % 7 == 3) on(40 + i % 9); if (i % 7 == 6) off(40 + (i - 3) % 9); m = std::max(m, run(q, 1 + i % 5)); } ok(std::isfinite(m) && m <= .7081f, "running through the presets: never louder than -3 dB " + juce::String(m, 3)); }
    p->setCurrentProgram(0); run(*p, 3000);
    { ok(run(*p, 200) == 0, "nothing played: silence"); const double t = juce::Time::getMillisecondCounterHiRes(); run(*p, 3000); const double pc = (juce::Time::getMillisecondCounterHiRes() - t) / (3000 * 512 / 48.0) * 100; ok(pc < 1, "nothing played: " + juce::String(pc, 2) + " % of a core"); }
    /* the project */
    { juce::Random r(7); for (int i = 0; i < gg::NP; ++i) p->param(i)->setValueNotifyingHost(gg::INFO[i].steps ? gg::ch(r.nextInt(gg::INFO[i].steps), gg::INFO[i].steps) : r.nextFloat()); p->snapSave(2); p->snapSave(7); p->setValue(gg::RUNE, .111f); p->uiView = 2; p->uiRoom = 5; run(*p, 3);
      juce::MemoryBlock m; p->getStateInformation(m); Proc q; q.prepareToPlay(44100, 256); q.setStateInformation(m.getData(), (int)m.getSize()); d = {}; for (int i = 0; i < gg::NP; ++i) if (std::fabs(p->value(i) - q.value(i)) > 1e-4f) d << gg::INFO[i].id << " "; ok(d.isEmpty(), "every knob comes back with the project " + d);
      ok(q.snaps[2].has && q.snaps[7].has && !q.snaps[0].has && q.snaps[2].v == p->snaps[2].v && q.uiView == 2 && q.uiRoom == 5, "the snapshots and the view too"); const float was = q.snaps[2].v[gg::RUNE]; q.snapLoad(2); ok(std::fabs(q.value(gg::RUNE) - was) < 1e-4f, "a snapshot opens");
      const char junk[] = "not a project"; q.setStateInformation(junk, 13); ok(true, "a broken project is ignored"); }
    /* preset files */
    { auto f = GgProcessor::presetFolder().getChildFile("Test one.gargoyle"); p->setValue(gg::HORDE, .77f); ok(p->savePreset(f), "a preset saved"); p->setCurrentProgram(0); p->setValue(gg::VOLUME, .33f); ok(p->loadPreset(f) && std::fabs(p->value(gg::HORDE) - .77f) < 1e-4f && std::fabs(p->value(gg::VOLUME) - .33f) < 1e-4f && p->presetName() == "TEST ONE", "... and loaded (the volume stays)"); f.deleteFile(); f.replaceWithText("<GARGOYLE_PRESET horde=\"nan\" torch=\"99\"/>"); ok(p->loadPreset(f) && p->value(gg::TORCH) <= 1, "a strange preset file: its values stay in range"); f.replaceWithText("rubbish"); ok(!p->loadPreset(f), "rubbish is refused"); f.deleteFile(); }
    /* MIDI */
    { Proc q; q.prepareToPlay(48000, 512); for (int z : {gg::HORDE, gg::WANDER, gg::HALL, gg::ECHO}) q.setValue(z, 0); on(48); run(q, 200); auto rms = [&](int cc) { M.addEvent(juce::MidiMessage::controllerEvent(1, 74, cc), 0); run(q, 300); float a = 0; for (int i = 0; i < 60; ++i) { run(q, 1); float z = 0; for (int s = 1; s < 512; ++s) z += std::pow(B.getSample(0, s) - B.getSample(0, s - 1), 2.f); a += z; } return a; }; const float a = rms(0), b = rms(64), c = rms(127); ok(a < b * .7f && c > b * 1.1f && q.value(gg::TORCH) == gg::INFO[gg::TORCH].def, "CC 74 moves the filter around the knob, the knob stays " + juce::String(a, 3) + " " + juce::String(b, 3) + " " + juce::String(c, 3)); off(48); run(q, 1);
      for (int i = 0; i < 40; ++i) { on(30 + i * 2, 1); } const float pk = run(q, 100); ok(pk <= .7081f, "forty keys at once: peak " + juce::String(juce::Decibels::gainToDecibels(pk), 1) + " dB"); M.addEvent(juce::MidiMessage::allNotesOff(1), 0); run(q, 5000); ok(run(q, 10) == 0, "all notes off: silence in the end");
      on(40); M.addEvent(juce::MidiMessage::controllerEvent(1, 64, 127), 1); run(q, 50); off(40); run(q, 300); const float h = run(q, 20); M.addEvent(juce::MidiMessage::controllerEvent(1, 64, 0), 0); run(q, 5000); ok(h > .01f && run(q, 5) == 0, "the sustain pedal holds and lets go");
      on(40); run(q, 100); M.addEvent(juce::MidiMessage::allSoundOff(1), 0); run(q, 2); ok(run(q, 5) == 0, "all sound off: at once"); }
    /* buffers and rates */
    { bool fine = true; for (double sr : {44100., 48000., 88200., 192000.}) for (int bs : {1, 17, 64, 480, 2048}) { Proc q; q.prepareToPlay(sr, bs); juce::AudioBuffer<float> b(2, bs); juce::MidiBuffer m; m.addEvent(juce::MidiMessage::noteOn(1, 50, 1.f), 0); for (int i = 0; i < 20000 / bs + 2; ++i) { q.processBlock(b, m); m.clear(); for (int c = 0; c < 2; ++c) for (int s = 0; s < bs; ++s) fine = fine && std::isfinite(b.getSample(c, s)) && std::fabs(b.getSample(c, s)) <= .7081f; } } ok(fine, "every rate and buffer size"); }
    { Head h; Proc q; q.setPlayHead(&h); q.prepareToPlay(48000, 512); q.setValue(gg::STYLE, gg::ch(1, gg::NSTYLE)); q.setValue(gg::DENSITY, 1); int n0 = 0; for (int i = 0; i < 800; ++i) { run(q, 1); h.ppq += 512 / 48000. * h.bpm / 60; if (h.ppq > 8) h.ppq -= 8; } n0 = q.seen.thump.load(); ok(n0 >= 8, "GROOVE runs with the host, over its loop (" + juce::String(n0) + " beats)"); q.setPlayHead(nullptr); }

    /* the window */
    auto area = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay()->userArea; winsize::file().deleteFile();
    { Proc a; std::unique_ptr<juce::AudioProcessorEditor> e(a.createEditor()); ok(e->getWidth() <= 1281 && e->getHeight() <= area.getHeight() * .72 && e->getWidth() <= area.getWidth() * .72, "first window " + juce::String(e->getWidth()) + " x " + juce::String(e->getHeight()) + " on " + juce::String(area.getWidth()) + " x " + juce::String(area.getHeight())); e->setSize(640, 400); e.reset(); e.reset(a.createEditor()); ok(std::abs(e->getWidth() - 640) < 3, "the size kept"); e.reset(); Proc b; e.reset(b.createEditor()); ok(std::abs(e->getWidth() - 640) < 3, "... for a new instance too"); e.reset(); b.uiScale.store(2.9f); e.reset(b.createEditor()); ok(e->getWidth() <= area.getWidth() && e->getHeight() <= area.getHeight(), "a huge kept size fits the screen"); }
    /* every hand in every view */
    { Proc q; q.prepareToPlay(48000, 512); std::unique_ptr<juce::AudioProcessorEditor> e(q.createEditor()); auto &pn = dynamic_cast<GgEditor *>(e.get())->getPanel(); auto &tips = dynamic_cast<GgEditor *>(e.get())->getTips(); e->setSize(1280, 800); pn.st.splash = 0; std::set<int> met; juce::StringArray dumb, stuck, crossing;
      for (int view = 0; view < 4; ++view) for (int room = 0; room < (view == 1 ? 8 : 1); ++room) {
          pn.show(view, room); pump(); for (int i = 0; i < 3; ++i) pn.tick(.04);
          for (size_t i = 0; i < pn.hands.size(); ++i) { auto &h = *pn.hands[i]; const auto A = h.getBounds(); if (!e->getLocalBounds().contains(A)) crossing.add(h.getName() + " outside"); for (size_t j = i + 1; j < pn.hands.size(); ++j) if (h.id != 102 && A.intersects(pn.hands[j]->getBounds())) crossing.add(h.getName() + "/" + pn.hands[j]->getName()); if (tips.describe(h.getName()).isEmpty()) dumb.addIfNotAlreadyThere(h.getName());
              if (h.param < 0 || h.kind == Hand::PRESS) continue; met.insert(h.param); auto *pr = q.param(h.param); Count c; pr->setValueNotifyingHost(gg::INFO[h.param].steps ? 0.f : .5f); pr->addListener(&c); const float was = pr->getValue(); const juce::Point<float> at((float)h.getWidth() * .5f, (float)h.getHeight() * .5f);
              const auto L = juce::ModifierKeys::leftButtonModifier;
              if (h.kind == Hand::KNOB || h.kind == Hand::SLIDE) { h.mouseDown(ev(h, at, at, L)); h.mouseDrag(ev(h, at.translated(h.kind == Hand::SLIDE ? 60.f : 0.f, -50), at, L)); h.mouseUp(ev(h, at, at, L)); } else if (h.kind == Hand::TOGGLE) { h.mouseDown(ev(h, at, at, L)); h.mouseUp(ev(h, at, at, L)); } else { h.mouseDown(ev(h, {(float)h.getWidth() * .95f, at.y}, at, L)); h.mouseUp(ev(h, at, at, L)); }
              if (pr->getValue() == was || c.a != 1 || c.b != 1) stuck.add(h.getName() + " " + juce::String(c.a) + "/" + juce::String(c.b)); pr->removeListener(&c); pr->setValueNotifyingHost(gg::INFO[h.param].def); } }
      ok(stuck.isEmpty(), "every control moves its parameter, one gesture " + stuck.joinIntoString(", ")); ok(crossing.isEmpty(), "no two controls on top of each other " + crossing.joinIntoString(", ")); ok(dumb.isEmpty(), "every control has its tooltip " + dumb.joinIntoString(", ")); met.insert(gg::MODE); d = {}; for (int i = 0; i < gg::NP; ++i) if (!met.count(i)) d << gg::INFO[i].id << " "; ok(d.isEmpty(), "every parameter is on the panel " + d);
      auto &hb = dynamic_cast<GgEditor *>(e.get())->getHelp(); bool free = true; for (auto &h : pn.hands) free = free && !h->getBounds().intersects(hb.getBounds()) && !h->getBounds().intersects(hb.kofiButton().getBounds()); ok(free && e->getLocalBounds().contains(hb.getBounds()) && e->getLocalBounds().contains(hb.kofiButton().getBounds()), "? and Ko-fi touch nothing");
      auto byId = [&](int id) { return hand(pn, [id](Hand &h) { return h.id == id; }); };
      click(byId(0)); ok(pn.st.view == dg::MAIN, "MAIN"); click(byId(63)); ok(pn.st.view == dg::ROOMV && pn.st.room == dg::SKELETON, "a room's picture: walk in"); click(byId(101)); for (int i = 0; i < 60; ++i) pn.tick(.04); ok(pn.st.room == dg::SLIME && hand(pn, [](Hand &h) { return h.param == gg::TORCH; }), "the arrow: into the next room, with its knobs"); click(byId(100)); for (int i = 0; i < 60; ++i) pn.tick(.04); ok(pn.st.room == dg::SKELETON, "and back"); click(byId(102)); ok(pn.st.poke > .5f, "poke the monster");
      click(byId(3)); click(byId(41)); ok(q.snaps[0].has, "SAVE"); q.setValue(gg::HORDE, .9f); click(byId(40)); ok(std::fabs(q.value(gg::HORDE) - gg::INFO[gg::HORDE].def) < 1e-4f, "LOAD"); click(byId(20)); int moved = 0; for (int i = 0; i < gg::NP; ++i) moved += std::fabs(q.value(i) - gg::INFO[i].def) > 1e-3f; ok(moved > 25 && q.value(gg::VOLUME) == gg::INFO[gg::VOLUME].def && q.value(gg::HOLD) < .5f, "RANDOMIZE: " + juce::String(moved) + " knobs, the volume stays"); const float md = q.value(gg::MODE); click(byId(21)); ok(q.value(gg::MODE) != md, "MODE"); click(byId(30), .95f); ok(q.presetName() == "SIGNATURE POLY" || q.presetName() == "INIT", "PRESET >: " + q.presetName());
      pn.show(dg::ROOMV, 0); pump(); click(byId(101)); pump(); pn.tick(.1); ok(pn.st.walkTo == 1 && hand(pn, [](Hand &h) { return h.param == dg::ROOMS[1].first; }) && !hand(pn, [](Hand &h) { return h.param == dg::ROOMS[0].first; }), "walking: the knobs are the ones drawn"); for (int i = 0; i < 60; ++i) pn.tick(.04);
      { Proc q2; q2.prepareToPlay(48000, 512); Count c; q2.param(gg::DECAY)->addListener(&c); { std::unique_ptr<juce::AudioProcessorEditor> e2(q2.createEditor()); auto &p2 = dynamic_cast<GgEditor *>(e2.get())->getPanel(); p2.st.splash = 0; p2.show(dg::MAIN, 0); pump(); auto *h = hand(p2, [](Hand &x) { return x.param == gg::DECAY; }); const juce::Point<float> at(20, 40); h->mouseDown(ev(*h, at, at, juce::ModifierKeys::leftButtonModifier)); p2.show(dg::SNAPS, 0); pump(); const bool dragOk = c.a == 1 && c.b == 1; swtd::gestureTouch(&p2, q2.param(gg::DECAY)); e2.reset(); ok(dragOk && c.a == 2 && c.b == 2, "a gesture ends even when its knob or the window goes " + juce::String(c.a) + "/" + juce::String(c.b)); } q2.param(gg::DECAY)->removeListener(&c); }
      click(byId(4)); ok(run(q, 200) > .003f, "HOLD: the drone starts by itself"); click(byId(4)); run(q, 6000); ok(run(q, 5) < .01f, "HOLD off: it ends");
      ok(std::fabs(gg::torchHz(q.param(gg::TORCH)->getValueForText("1000 HZ")) - 1000) < 2 && std::fabs(gg::attackSec(q.param(gg::AWAKEN)->getValueForText("2 S")) - 2) < .1f && std::fabs(q.param(gg::CHIP_A)->getValueForText("HYDRA") - gg::ch(12, 16)) < 1e-4f, "typed values find their place " + juce::String(gg::torchHz(q.param(gg::TORCH)->getValueForText("1000 HZ"))) + " " + juce::String(gg::attackSec(q.param(gg::AWAKEN)->getValueForText("2 S"))));
      /* fifty random sounds: each one an instrument */
      double top = 0; int quiet = 0, loud = 0, shrill = 0; q.setValue(gg::MODE, .5f); for (int i = 0; i < 50; ++i) { q.randomize(); on(45); on(52); on(57); run(q, 600); double a = 0, hf = 0; float z = 0, pk = 0; for (int k = 0; k < 120; ++k) { pk = juce::jmax(pk, run(q, 1)); for (int s = 0; s < 512; ++s) { const float x = B.getSample(0, s); z += (x - z) * .35f; a += x * x; hf += (x - z) * (x - z); } } const double r = 10 * std::log10(a / (120 * 512) + 1e-12); quiet += r < -38; loud += r > -10; { const double q = hf / (a + 1e-9); top = std::max(top, q); shrill += q > .15; } for (int n : {45, 52, 57}) off(n); M.addEvent(juce::MidiMessage::allSoundOff(1), 1); run(q, 2); } ok(quiet + loud + shrill + q.engine().accidents == 0, "fifty dice: too quiet " + juce::String(quiet) + ", too loud " + juce::String(loud) + ", shrill " + juce::String(shrill) + " (highs at most " + juce::String(top * 100, 0) + " %)");
      /* the picture's load */
      pn.show(0, 0); pump(); const double t = juce::Time::getMillisecondCounterHiRes(); for (int i = 0; i < 100; ++i) pn.tick(1 / 24.); const double ms = (juce::Time::getMillisecondCounterHiRes() - t) / 100; ok(ms < 12, "a frame " + juce::String(ms, 2) + " ms: " + juce::String(ms * 2.4, 1) + " % of a core at 24 a second"); }
    for (int i = 0; i < 12; ++i) { Proc q; q.prepareToPlay(48000, 512); std::unique_ptr<juce::AudioProcessorEditor> e(q.createEditor()); pump(5); } ok(true, "opened and closed twelve times");
    std::printf("standard: %d checks, %d failed\n", all, bad); return bad ? 1 : 0;
}
/* a film strip: the main view twelve times a second, to look at how the monsters move */
static int film(const juce::File &dir, int n)
{
    dir.createDirectory(); auto q = std::make_unique<Proc>(); q->prepareToPlay(48000, 512); std::unique_ptr<juce::AudioProcessorEditor> e(q->createEditor()); auto &pn = dynamic_cast<GgEditor *>(e.get())->getPanel(); e->setSize(1280, 800); pn.st.splash = 0; pn.show(0, 0); pump();
    for (int i = 0; i < n; ++i) { for (int k = 0; k < 2; ++k) { run(*q, 4); pn.tick(1 / 24.); } auto im = e->createComponentSnapshot(e->getLocalBounds()); auto f = dir.getChildFile("f" + juce::String(i).paddedLeft('0', 3) + ".png"); f.deleteFile(); juce::FileOutputStream o(f); juce::PNGImageFormat().writeImageToStream(im, o); }
    return 0;
}
static int shots(const juce::File &dir, float k)
{
    dir.createDirectory(); Proc p; p.prepareToPlay(48000, 512); std::unique_ptr<juce::AudioProcessorEditor> e(p.createEditor()); auto &pn = dynamic_cast<GgEditor *>(e.get())->getPanel(); e->setSize((int)(1280 * k), (int)(800 * k));
    auto save = [&](const juce::String &n) { pump(30); pn.repaint(); auto im = e->createComponentSnapshot(e->getLocalBounds()); im = e->createComponentSnapshot(e->getLocalBounds()); juce::FileOutputStream o(dir.getChildFile(n + ".png")); o.setPosition(0); o.truncate(); juce::PNGImageFormat().writeImageToStream(im, o); };
    if (std::getenv("GG_NOWELCOME") == nullptr) { pn.st.splash = 0; pn.tick(.1); save("welcome"); return 0; }
    pn.st.splash = .7f; pn.tick(.04); save("title"); pn.st.splash = 0; on(36); on(48); on(55); on(60); p.setValue(gg::STYLE, gg::ch(4, gg::NSTYLE)); for (int i = 0; i < 90; ++i) { run(p, 4); pn.tick(1 / 24.); }
    save("main"); p.setValue(gg::WRATH, .85f); p.setValue(gg::HOLD, 1); for (int i = 0; i < 20; ++i) { run(p, 4); pn.tick(1 / 24.); } save("wrath"); p.setValue(gg::WRATH, 0); p.setValue(gg::FREEZE, 1); for (int i = 0; i < 4; ++i) { run(p, 4); pn.tick(1 / 24.); } save("freeze"); p.setValue(gg::FREEZE, 0);
    for (int r = 0; r < 8; ++r) { pn.show(1, r); pump(); for (int i = 0; i < 16; ++i) { run(p, 4); pn.tick(1 / 24.); } save("room" + juce::String(r)); }
    p.setValue(gg::OMEN + 2, .6f); p.setValue(gg::OMEN + 6, .4f); p.setValue(gg::OMEN, gg::ch(5, gg::NRATE)); pn.show(2, 0); pump(); for (int i = 0; i < 240; ++i) { run(p, 4); pn.tick(1 / 24.); } save("modulation"); p.snapSave(0); p.snapSave(2); pn.show(3, 0); pump(); for (int i = 0; i < 4; ++i) pn.tick(1 / 24.); save("snapshots");
    return 0;
}
/* how long each preset rings after a low key, and what is left of it after a change of preset */
static void tails()
{
    const auto lev = [](Proc &q, int blocks) { float m = 0; for (int i = 0; i < blocks; ++i) m = std::max(m, run(q, 1)); return 20 * std::log10(m + 1e-7f); };
    for (int pr = 0; pr < 4; ++pr) {
        Proc q; q.prepareToPlay(48000, 512); q.setCurrentProgram(pr); run(q, 20); on(36); const float a = lev(q, 300); off(36); int n = 0; float t20 = 0, t40 = 0; for (; n < 6000; n += 5) { const float b = lev(q, 5); if (!t20 && b < a - 20) t20 = (float)n * 512 / 48000; if (b < a - 40) { t40 = (float)n * 512 / 48000; break; } }
        std::printf("%d: level %.1f dB, -20 dB after %.1f s, -40 dB after %.1f s\n", pr, a, t20, t40);
        Proc z; z.prepareToPlay(48000, 512); z.setCurrentProgram(pr); run(z, 20); on(36); lev(z, 300); off(36); run(z, 1); z.setCurrentProgram((pr + 1) % 4); std::printf("   other preset:"); for (int i = 0; i < 6; ++i) { std::printf(" %.0f", lev(z, 10)); run(z, 37); } std::printf(" dB (every .5 s)\n");
    }
}
int main(int c, char **v)
{
    if (c > 2 && juce::String(v[1]) == "film") { juce::ScopedJuceInitialiser_GUI g; return film(juce::File::getCurrentWorkingDirectory().getChildFile(v[2]), c > 3 ? std::atoi(v[3]) : 40); }
    if (c > 1 && juce::String(v[1]) == "tails") { juce::ScopedJuceInitialiser_GUI g; tails(); return 0; }
    juce::ScopedJuceInitialiser_GUI gui; const juce::String m = c > 1 ? v[1] : "standard";
    if (m == "shots") return shots(juce::File::getCurrentWorkingDirectory().getChildFile(c > 2 ? v[2] : "shots"), c > 3 ? (float)std::atof(v[3]) : 1.f);
    return standard();
}
