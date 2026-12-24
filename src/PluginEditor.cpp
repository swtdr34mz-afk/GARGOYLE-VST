/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 swtdr34mz */
#include "PluginEditor.h"
#include "BinaryData.h"
#include "SwtdGesture.h"
#include "SwtdPresets.h"
#include "WindowSize.h"
#include "../common/SwtdPicture.h"

using D = dg::Dungeon;
namespace {
constexpr int HZ = 24;
std::atomic<bool> titleShown{false};                      /* the title picture: once, when the host has just started */
dg::Tex art(const char *name)
{
    const auto want = juce::String(name) + ".png";
    for (int i = 0; i < BinaryData::namedResourceListSize; ++i)
        if (want == BinaryData::originalFilenames[i]) {
            int n = 0; const char *d = BinaryData::getNamedResource(BinaryData::namedResourceList[i], n);
            auto im = swtd::soft(juce::ImageFileFormat::loadFrom(d, (size_t)n));
            im = juce::SoftwareImageType().convert(im).convertedToFormat(juce::Image::ARGB);
            dg::Tex t; t.w = im.getWidth(); t.h = im.getHeight(); t.p.resize((size_t)(t.w * t.h));
            const juce::Image::BitmapData b(im, juce::Image::BitmapData::readOnly);
            for (int y = 0; y < t.h; ++y) for (int x = 0; x < t.w; ++x) t.p[(size_t)(y * t.w + x)] = b.getPixelColour(x, y).getARGB();
            return t;
        }
    jassertfalse; return {};
}
}

/* --------------------------------------------------------------------------------------------------------- the hands --- */
Hand::~Hand() { if (held) swtd::gestureEnd(panel.proc.param(param)); }   /* (gone in the middle of a drag) */
void Hand::mouseEnter(const juce::MouseEvent &) { if (param >= 0) panel.st.hot = param; panel.st.hotButton = id; }
void Hand::mouseExit(const juce::MouseEvent &) { if (held) return; if (panel.st.hot == param) panel.st.hot = -1; if (panel.st.hotButton == id) panel.st.hotButton = -1; }
void Hand::mouseDown(const juce::MouseEvent &e)
{
    menu = e.mods.isPopupMenu(); if (panel.st.splash > 0) { panel.mouseDown(e); menu = true; panel.woke = juce::Time::getMillisecondCounter(); return; }
    if (menu) { if (param >= 0) swtd::MidiLearn::showMenuFor(*this, panel.proc.param(param)); return; }
    if (kind == PRESS) { panel.press(id, &e); return; }
    if (kind == TOGGLE) { panel.proc.setValue(param, panel.proc.value(param) > .5f ? 0.0f : 1.0f); return; }
    if (kind == PICK) {
        const float x = e.position.x / (float)getWidth();
        if (x < .14f) panel.stepList(param, -1); else if (x > .86f) panel.stepList(param, 1);
        else {
            juce::PopupMenu m; const int now = gg::pick(panel.proc.value(param), gg::INFO[param].steps); const bool chip = param == gg::CHIP_A || param == gg::CHIP_B;
            for (int i = 0; i < gg::INFO[param].steps; ++i) m.addItem(i + 1, juce::String(gg::text(param, gg::ch(i, gg::INFO[param].steps))) + (chip ? "   -   " + juce::String(gg::CHIPS[i].sub) : juce::String()), true, i == now);
            juce::Component::SafePointer<GgPanel> pn(&panel); const int p = param;
            m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this).withMaximumNumColumns(1), [pn, p](int r) { if (pn != nullptr && r > 0) pn->proc.setValue(p, gg::ch(r - 1, gg::INFO[p].steps)); });
        }
        return;
    }
    held = true; start = panel.proc.value(param); acc = start; lastD = 0;
    swtd::gestureBegin(panel.proc.param(param));
    if (kind == SLIDE) mouseDrag(e);
}
void Hand::mouseDrag(const juce::MouseEvent &e)
{
    if (!held || menu) return;
    const float k = (float)panel.getWidth() / D::W; auto *q = panel.proc.param(param); float v;
    if (kind == SLIDE) v = (e.position.x / k - 20.0f) / (float)(at.w - 40);
    else { const float d = ((float)-e.getDistanceFromDragStartY() + .35f * (float)e.getDistanceFromDragStartX()) / k, st = (float)gg::INFO[param].steps; acc += (d - lastD) / (st > 0 ? juce::jlimit(110.0f, 260.0f, st * 14.0f) : 190.0f) * (e.mods.isShiftDown() ? .2f : 1.0f); lastD = d; acc = juce::jlimit(-.05f, 1.05f, acc); v = acc; }
    v = q->convertTo0to1(q->convertFrom0to1(juce::jlimit(0.0f, 1.0f, v)));
    if (std::abs(v - q->getValue()) > 1e-6f) q->setValueNotifyingHost(v);
}
void Hand::mouseUp(const juce::MouseEvent &e)
{
    if (held) { held = false; swtd::gestureEnd(panel.proc.param(param)); if (!getLocalBounds().contains(e.getPosition())) mouseExit(e); }
    menu = false;
}
void Hand::mouseDoubleClick(const juce::MouseEvent &e) { if (juce::Time::getMillisecondCounter() - panel.woke > 700 && !e.mods.isPopupMenu() && (kind == KNOB || kind == SLIDE)) panel.proc.setValue(param, gg::INFO[param].def); }
void Hand::mouseWheelMove(const juce::MouseEvent &e, const juce::MouseWheelDetails &w)
{
    if (param < 0 || kind == TOGGLE) return;
    const int s = swtd::wheelSteps(this, w); if (!s) return;
    if (gg::INFO[param].steps) { panel.stepList(param, s); return; }
    auto *q = panel.proc.param(param); swtd::gestureTouch(&panel, q); q->setValueNotifyingHost(juce::jlimit(0.0f, 1.0f, q->getValue() + (float)s * (e.mods.isShiftDown() ? .004f : .02f)));
}

/* --------------------------------------------------------------------------------------------------------- the panel --- */
GgPanel::GgPanel(GgProcessor &p) : proc(p)
{
    setOpaque(true);
    dun.load(art);
    st.view = (dg::View)proc.uiView; st.room = proc.uiRoom;
    if (!titleShown.exchange(true) && std::getenv("GG_NOTITLE") == nullptr) st.splash = 1;
    notes = proc.seen.notes.load(); thump = proc.seen.thump.load(); tickN = proc.seen.tick.load();
    build(); tick(0); startTimerHz(HZ);
}
void GgPanel::build()
{
    if (st.hot >= 0 || st.hotButton >= 0) st.hot = st.hotButton = -1;
    hands.clear();
    auto add = [&](D::R r, Hand::Kind k, int param, int id, const juce::String &label) { hands.push_back(std::make_unique<Hand>(*this, r, k, param, id, label)); addAndMakeVisible(*hands.back()); };
    static const char *const N[4] = {"MAIN", "ROOMS", "MODULATION", "SNAPSHOTS"};
    for (int i = 0; i < 4; ++i) add(D::nav(i), Hand::PRESS, -1, i, N[i]);
    add(D::nav(4), Hand::TOGGLE, gg::HOLD, 4, "HOLD"); add(D::nav(5), Hand::TOGGLE, gg::FREEZE, 5, "FREEZE");
    add(D::master(), Hand::KNOB, gg::VOLUME, -1, "MASTER"); add(D::wrath(), Hand::KNOB, gg::WRATH, -1, "WRATH"); add(D::dice(), Hand::PRESS, -1, 20, "RANDOMIZE");
    add(D::mode(), Hand::PRESS, gg::MODE, 21, "MODE"); add(D::tempo(), Hand::KNOB, gg::TEMPO, -1, "TEMPO"); add(D::split(), Hand::KNOB, gg::SPLIT, -1, "SPLIT");
    add(D::bar(0), Hand::PRESS, -1, 30, "PRESET"); add(D::bar(1), Hand::PICK, gg::CHIP_A, -1, "CHIP A"); add(D::bar(2), Hand::SLIDE, gg::QUEST, -1, "QUEST"); add(D::bar(3), Hand::PICK, gg::CHIP_B, -1, "CHIP B");
    if (st.view == dg::ROOMV) {
        add(D::roomPicture(), Hand::PRESS, -1, 102, "ROOM"); add(D::arrow(-1), Hand::PRESS, -1, 100, "WALK"); add(D::arrow(1), Hand::PRESS, -1, 101, "WALK");
        for (int k = 0; k < 4; ++k) { const int p = dg::ROOMS[st.walkTo >= 0 ? st.walkTo : st.room].first + k; add(D::roomKnob(k), Hand::KNOB, p, -1, gg::INFO[p].name); }
    } else for (int i = 0; i < 8; ++i) {
        if (st.view == dg::MAIN) { add(D::picture(i), Hand::PRESS, -1, 60 + i, dg::ROOMS[i].place); for (int k = 0; k < 4; ++k) { const int p = dg::ROOMS[i].first + k; add(D::knobArea(i, k), Hand::KNOB, p, -1, gg::INFO[p].name); } }
        else if (st.view == dg::MODUL && i < 4) for (int k = 0; k < 4; ++k) { const int p = gg::OMEN + 4 * i + k; add(D::knobArea(i, k), Hand::KNOB, p, -1, juce::String("OMEN ") + gg::INFO[p].name); }
        else if (st.view == dg::SNAPS) for (int b = 0; b < 2; ++b) add(D::snapButton(i, b), Hand::PRESS, -1, 40 + 2 * i + b, b ? "SAVE" : "LOAD");
    }
    place(); dun.touch();
}
void GgPanel::place()
{
    const float k = (float)getWidth() / D::W;
    for (auto &h : hands) h->setBounds(juce::Rectangle<float>((float)h->at.x * k, (float)h->at.y * k, (float)h->at.w * k, (float)h->at.h * k).toNearestInt());
}
void GgPanel::show(int view, int room)
{
    st.view = (dg::View)view; st.room = room; st.walkTo = -1; st.walk = view == dg::ROOMV ? -1.0f : 0.0f; proc.uiView = view; proc.uiRoom = room;
    juce::Component::SafePointer<GgPanel> self(this);     /* (the pressed hand itself goes: after its click) */
    juce::MessageManager::callAsync([self] { if (self != nullptr) self->build(); });
}
void GgPanel::walk(int to)
{
    if (st.walkTo >= 0 || to == st.room) return;
    st.walkTo = to; st.walk = 0;                          /* (the knobs are the next room's from the first step on, as drawn) */
    juce::Component::SafePointer<GgPanel> self(this); juce::MessageManager::callAsync([self] { if (self != nullptr) self->build(); });
}
void GgPanel::press(int id, const juce::MouseEvent *e)
{
    if (id >= 0 && id < 4) { if (id != st.view) show(id, st.room); }
    else if (id == 20) proc.randomize();
    else if (id == 21) stepList(gg::MODE, 1);
    else if (id == 30) { const float x = e ? e->position.x / (float)juce::jmax(1, e->eventComponent->getWidth()) : .5f; if (x < .14f) stepPreset(-1); else if (x > .86f) stepPreset(1); else if (e) presetMenu(*e->eventComponent); }
    else if (id >= 40 && id < 56) { if ((id - 40) & 1) proc.snapSave((id - 40) / 2); else proc.snapLoad((id - 40) / 2); }
    else if (id >= 60 && id < 68) show(dg::ROOMV, id - 60);
    else if (id == 100 || id == 101) walk((st.room + (id == 100 ? 7 : 1)) % 8);
    else if (id == 102) st.poke = 1;                    /* poke the monster */
}
void GgPanel::stepList(int p, int d)
{
    const int n = gg::INFO[p].steps; int i = gg::pick(proc.value(p), n) + d;
    i = p == gg::CHIP_A || p == gg::CHIP_B || p == gg::MODE ? ((i % n) + n) % n : juce::jlimit(0, n - 1, i);
    proc.setValue(p, gg::ch(i, n));
}
void GgPanel::stepPreset(int d)
{
    const auto list = swtd::presets::scan(GgProcessor::presetFolder(), "*.gargoyle"); const int n = 4 + (int)list.size(); int now = 0; const auto nm = proc.presetName();
    for (int i = 0; i < n; ++i) if (nm == (i < 4 ? proc.getProgramName(i) : list[(size_t)(i - 4)].file.getFileNameWithoutExtension().toUpperCase())) now = i;
    now = ((now + d) % n + n) % n; if (now < 4) proc.applyFactory(now); else proc.loadPreset(list[(size_t)(now - 4)].file);
}
void GgPanel::presetMenu(juce::Component &by)
{
    juce::PopupMenu m; const auto nm = proc.presetName();
    for (int i = 0; i < 4; ++i) m.addItem(1 + i, proc.getProgramName(i), true, nm == proc.getProgramName(i));
    const auto list = swtd::presets::scan(GgProcessor::presetFolder(), "*.gargoyle"); juce::String cat = "\n";
    for (size_t i = 0; i < list.size(); ++i) { if (list[i].category != cat) { cat = list[i].category; m.addSectionHeader(cat.isEmpty() ? "My presets" : cat); } m.addItem(100 + (int)i, list[i].file.getFileNameWithoutExtension(), true, nm == list[i].file.getFileNameWithoutExtension().toUpperCase()); }
    m.addSeparator(); m.addItem(10, "Save preset..."); m.addItem(11, "Import presets..."); m.addItem(12, "Open the preset folder");
    juce::Component::SafePointer<GgPanel> self(this);
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(by), [self, list](int r) {
        if (self == nullptr || r <= 0) return;
        auto &p = self->proc;
        if (r <= 4) p.applyFactory(r - 1);
        else if (r >= 100) p.loadPreset(list[(size_t)(r - 100)].file);
        else if (r == 12) GgProcessor::presetFolder().revealToUser();
        else if (r == 10) { self->chooser = std::make_unique<juce::FileChooser>("Save preset", GgProcessor::presetFolder().getChildFile("My drone.gargoyle"), "*.gargoyle"); self->chooser->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting, [self](const juce::FileChooser &c) { if (self != nullptr && c.getResult() != juce::File()) self->proc.savePreset(c.getResult().withFileExtension("gargoyle")); }); }
        else { self->chooser = std::make_unique<juce::FileChooser>("Import presets", juce::File::getSpecialLocation(juce::File::userHomeDirectory), "*.gargoyle"); self->chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::canSelectMultipleItems, [self](const juce::FileChooser &c) { if (self == nullptr) return; juce::File last; for (auto &f : c.getResults()) { auto to = GgProcessor::presetFolder().getNonexistentChildFile(f.getFileNameWithoutExtension(), ".gargoyle"); if (f.copyFileTo(to)) last = to; } if (last != juce::File()) self->proc.loadPreset(last); }); }
    });
}
void GgPanel::refresh()
{
    for (int p = 0; p < gg::NP; ++p) st.val[p] = proc.value(p);
    const auto &s = proc.seen; st.level = s.level.load(); st.low = s.low.load(); st.high = s.high.load(); st.ghost = s.ghost.load(); st.arp = s.arp.load(); st.duck = s.duck.load(); for (int i = 0; i < 4; ++i) st.omen[i] = s.omen[i].load();
    st.preset = proc.presetName().toStdString(); for (int i = 0; i < 8; ++i) { st.snapHas[i] = proc.snaps[(size_t)i].has; st.snapName[i] = proc.snaps[(size_t)i].name.toStdString(); } st.snapNow = proc.snapNow;
    if (int n = s.notes.load(); n != notes) { notes = n; st.actNote = 1; } if (int n = s.thump.load(); n != thump) { thump = n; st.actThump = 1; } if (int n = s.tick.load(); n != tickN) { tickN = n; st.actTick = 1; }
    if (++frameNo % 2 == 0) {                             /* the spectrum: twenty bands, 45 Hz .. 9 kHz */
        constexpr int N = 1024; float x[N]; const int at = proc.ringAt.load(); float pk = 0; for (int i = 0; i < N; ++i) { x[i] = proc.ring[(size_t)((at - N + i) & (GgProcessor::RING - 1))].load(std::memory_order_relaxed) * (.5f - .5f * std::cos(gg::PI2 * (float)i / N)); pk = std::max(pk, std::fabs(x[i])); }
        const double sr = proc.getSampleRate() > 0 ? proc.getSampleRate() : 48000;
        for (int b = 0; b < 20; ++b) { if (pk < 1e-4f) { want[b] = 0; continue; } const float f = 45 * std::pow(200.0f, (float)b / 19), c = 2 * std::cos(gg::PI2 * f / (float)sr); float a = 0, q = 0; for (float v : x) { const float z = v + c * a - q; q = a; a = z; } const float m = std::sqrt(std::max(0.0f, a * a + q * q - c * a * q)) / (N * .25f); want[b] = juce::jlimit(0.0f, 1.0f, (20 * std::log10(m + 1e-6f) + 66 + (float)b * .9f) / 52); }
    }
    for (int b = 0; b < 20; ++b) st.spec[b] += (want[b] - st.spec[b]) * (want[b] > st.spec[b] ? .6f : .16f);
}
void GgPanel::tick(double dt)
{
    t += dt; st.t = t; const float d = (float)dt;
    st.actNote *= std::exp(-d * 3.2f); st.poke *= std::exp(-d * 1.8f); st.actThump *= std::exp(-d * 6); st.actTick *= std::exp(-d * 9);
    refresh();
    if (st.splash > 0) { st.splash -= d / 3.8f; if (st.splash <= 0) { st.splash = 0; dun.touch(); } }
    if (st.walkTo >= 0) { st.walk += d / 1.6f; if (st.walk >= 1) { st.room = st.walkTo; proc.uiRoom = st.room; st.walkTo = -1; st.walk = -1; } }
    else if (st.walk < 0) st.walk = std::min(0.0f, st.walk + d * 2.6f);
    if (isShowing()) { const auto m = getMouseXYRelative().toFloat(); const float mx = juce::jlimit(-1.0f, 1.0f, m.x / (float)juce::jmax(1, getWidth()) * 2 - 1), my = juce::jlimit(-1.0f, 1.0f, m.y / (float)juce::jmax(1, getHeight()) * 2 - 1); st.mx += (mx - st.mx) * std::min(1.0f, d * 5); st.my += (my - st.my) * std::min(1.0f, d * 5); }
    dun.frame(st);
    if (dun.all) blit({0, 0, D::W, D::H});
    else {
        blit({0, 0, 340, 210}); blit({940, 0, 340, 232}); blit({1165, 232, 105, 516});
        if (st.view == dg::ROOMV) blit(D::roomPicture()); else for (int i = 0; i < 8; ++i) blit(D::picture(i));
    }
}
/* the picture's part r into the image (and its doubled twin for large windows), then on screen */
void GgPanel::blit(D::R r)
{
    {
        const juce::Image::BitmapData b(img, r.x, r.y, r.w, r.h, juce::Image::BitmapData::writeOnly);
        for (int y = 0; y < r.h; ++y) std::memcpy(b.getLinePointer(y), &dun.px[(size_t)((r.y + y) * D::W + r.x)], (size_t)r.w * 4);
    }
    if (two) {
        if (img2.isNull()) { img2 = juce::Image(juce::Image::ARGB, D::W * 2, D::H * 2, true, juce::SoftwareImageType()); r = {0, 0, D::W, D::H}; }
        const juce::Image::BitmapData b(img2, r.x * 2, r.y * 2, r.w * 2, r.h * 2, juce::Image::BitmapData::writeOnly);
        for (int y = 0; y < r.h; ++y) { auto *o = (uint32_t *)b.getLinePointer(y * 2); const uint32_t *q = &dun.px[(size_t)((r.y + y) * D::W + r.x)]; for (int x = 0; x < r.w; ++x) o[2 * x] = o[2 * x + 1] = q[x]; std::memcpy(b.getLinePointer(y * 2 + 1), o, (size_t)r.w * 8); }
    }
    const float k = (float)getWidth() / D::W; repaint(juce::Rectangle<float>((float)r.x * k, (float)r.y * k, (float)r.w * k, (float)r.h * k).getSmallestIntegerContainer());
}
void GgPanel::paint(juce::Graphics &g)
{
    const float k = (float)getWidth() / D::W, real = k * g.getInternalContext().getPhysicalPixelScaleFactor();
    const bool big = real > 1.12f; if (big != two) { two = big; if (!two) img2 = {}; else { juce::Component::SafePointer<GgPanel> s(this); juce::MessageManager::callAsync([s] { if (s != nullptr) s->dun.touch(); }); } }
    const bool even = std::fabs(real - std::round(real)) < .004f;
    g.setImageResamplingQuality(even ? juce::Graphics::lowResamplingQuality : real < 1 ? juce::Graphics::highResamplingQuality : juce::Graphics::mediumResamplingQuality);
    if (two && img2.isValid()) g.drawImageTransformed(img2, juce::AffineTransform::scale(k * .5f)); else g.drawImageTransformed(img, juce::AffineTransform::scale(k));
}
void GgPanel::timerCallback()
{
    const double now = juce::Time::getMillisecondCounterHiRes(), dt = lastMs > 0 ? juce::jlimit(0.0, .1, (now - lastMs) * .001) : 0; lastMs = now;
    if (isShowing()) tick(dt);
}

/* -------------------------------------------------------------------------------------------------------- the window --- */
GgEditor::GgEditor(GgProcessor &p) : AudioProcessorEditor(&p), proc(p), panel(p)
{
    const double W = D::W, H = D::H; auto area = juce::Rectangle<int>(0, 0, 1920, 1080);
    if (auto *d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay()) area = d->userArea;
    const double fit = juce::jlimit(.3, 3.0, juce::jmin((area.getWidth() - 40) / W, (area.getHeight() - 90) / H));
    const double first = juce::jmin(1.0, .7 * area.getWidth() / W, .7 * area.getHeight() / H), kept = (double)proc.uiScale.load();
    const double s = juce::jlimit(.3, fit, kept > .1 ? kept : winsize::last(first));
    addAndMakeVisible(panel); addAndMakeVisible(help);
    setResizable(true, true); getConstrainer()->setFixedAspectRatio(W / H); setResizeLimits((int)(W * .3), (int)(H * .3), (int)(W * fit), (int)(H * fit));
    ready = true; setSize((int)std::lround(W * s), (int)std::lround(H * s));
    swtd::fitToScreen(*this);
    tips.setFinder([this](juce::Component &c, juce::Point<int>) { swtd::Found f; if (auto *h = dynamic_cast<Hand *>(&c)) { if (h->param >= 0) f.param = proc.param(h->param); f.label = h->getName(); } return f; });
    const bool used = GgProcessor::presetFolder().getNumberOfChildFiles(juce::File::findFiles) > 0; welcome::firstRun("GARGOYLE", used);
    if (welcome::pending("GARGOYLE") && std::getenv("GG_NOWELCOME") == nullptr) {
        card = std::make_unique<welcome::Card>(welcome::Card::Info{"GARGOYLE", "GARGOYLE", {"SIGNATURE POLY", "SIGNATURE PAD", "SIGNATURE BASS"}, juce::Colour(0xffff9a30)});
        juce::Component::SafePointer<GgEditor> self(this); card->onClose = [self] { welcome::seen("GARGOYLE"); juce::MessageManager::callAsync([self] { if (self != nullptr) self->card.reset(); }); };
        addAndMakeVisible(*card); card->setBounds(getLocalBounds());
    }
}
GgPanel::~GgPanel()
{   /* wheel gestures still waiting for their end: the host gets it now */
    stopTimer(); hands.clear();
    for (int p = 0; p < gg::NP; ++p) { auto *q = proc.param(p); bool wait = false; { const juce::SpinLock::ScopedLockType sl(swtd::gesture_detail::lock()); auto &m = swtd::gesture_detail::open(); auto i = m.find(q); if (i != m.end() && i->second.gen) { i->second.gen = 0; wait = true; } } if (wait) swtd::gestureEnd(q); }
}
GgEditor::~GgEditor() { winsize::remember((double)proc.uiScale.load()); }
void GgEditor::resized()
{
    panel.setBounds(getLocalBounds());
    help.kofiSide(1).place(1202.0f / D::W, 774.0f / D::H, 22.0f / D::W);
    if (card) card->setBounds(getLocalBounds());
    if (ready) proc.uiScale.store((float)getWidth() / (float)D::W);
}
juce::AudioProcessorEditor *GgProcessor::createEditor() { return new GgEditor(*this); }
