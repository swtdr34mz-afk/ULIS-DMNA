/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (ULIS-DMNA) */
#include "PluginEditor.h"
#include "SwtdGesture.h"
#include "SwtdMidiLearn.h"
#include "SwtdPresets.h"
#include "BinaryData.h"
#include "Art.h"
#include <cmath>
#include <mutex>
#include "../common/SwtdPicture.h"

using namespace ud_ui;
using juce::Colour;

namespace {
constexpr float PI = 3.14159265f;
const Colour C_PRINT(0xffe9e6df), C_DIM(0xffa9a59d);
const char *const PANEL_NAME = "HERRIN";                          /* (the name on the panel) */
const char *const PANEL_TAGLINE = "TWIN-ENGINE  8-VOICE  BINAURAL  POLYSYNTH";
juce::Image *leatherImg = nullptr;           /* (the hide: drawn once, kept while the plugin is loaded) */
juce::Image *faceImg = nullptr;              /* (the panel's face, the same in every window) */
std::mutex leatherLock;
std::thread *warmThread = nullptr;           /* (the background thread drawing the hide, while it runs) */
juce::Image makeLeather(const std::atomic<bool> *stop)
{
    /* where hands rest: the front edge, under the faders, around TAP, PLAY MODE, the menu buttons, CUTOFF */
    std::vector<juce::Rectangle<float>> wear = {
        { 60, 946, 1900, 30 }, { 820, 830, 70, 70 }, { 1190, 840, 64, 64 }, { 52, 640, 680, 50 }, { 1244, 134, 76, 76 },
        { 1866, 242, 72, 72 }, { 1380, 660, 200, 40 }, { 1760, 660, 200, 40 }, { 70, 830, 140, 60 } };
    return ud_art::leather(ud_ui::Panel::W, ud_ui::Panel::H, 0x1EA7u, wear, stop);
}
}

/* ------------------------------------------------------------------------------------ fonts --- */
static Fonts *fonts = nullptr;
Fonts &Fonts::get()
{
    if (fonts == nullptr) {
        fonts = new Fonts();
        fonts->semi = juce::Typeface::createSystemTypefaceFor(BinaryData::FiraSansSemiBold_ttf, BinaryData::FiraSansSemiBold_ttfSize);
        fonts->bold = juce::Typeface::createSystemTypefaceFor(BinaryData::FiraSansBold_ttf, BinaryData::FiraSansBold_ttfSize);
        fonts->mono = juce::Typeface::createSystemTypefaceFor(BinaryData::AnonymousProBold_ttf, BinaryData::AnonymousProBold_ttfSize);
    }
    return *fonts;
}
void Fonts::release() { delete fonts; fonts = nullptr; }
UiResources::UiResources()
{
    warm = std::thread([this] {
        auto img = makeLeather(&stop);
        if (img.isValid()) { std::lock_guard<std::mutex> l(leatherLock); if (leatherImg == nullptr) leatherImg = new juce::Image(img); }
    });
    warmThread = &warm;
}
UiResources::~UiResources()
{
    stop = true;
    if (warm.joinable()) warm.join();
    warmThread = nullptr;
    Fonts::release(); ud_art::releaseCaches();
    delete leatherImg; leatherImg = nullptr;
    delete faceImg; faceImg = nullptr;
}
const juce::Image &UiResources::leather()
{
    if (warmThread != nullptr && warmThread->joinable()) warmThread->join();
    std::lock_guard<std::mutex> l(leatherLock);
    if (leatherImg == nullptr) leatherImg = new juce::Image(makeLeather(nullptr));
    return *leatherImg;
}
juce::Image &UiResources::face()
{
    if (faceImg == nullptr) faceImg = new juce::Image();
    return *faceImg;
}
juce::Font Fonts::label(float h) const { return juce::Font(juce::FontOptions(semi).withHeight(h)).withExtraKerningFactor(0.05f); }
juce::Font Fonts::heading(float h) const { return juce::Font(juce::FontOptions(semi).withHeight(h)).withExtraKerningFactor(0.18f); }
juce::Font Fonts::vfd(float h) const { return juce::Font(juce::FontOptions(mono).withHeight(h)).withExtraKerningFactor(0.06f); }

static juce::uint32 hashOf(const juce::String &s, int x, int y) { return (juce::uint32)(s.hashCode() ^ (x * 31 + y * 7919)) * 2654435761u; }

/* ---------------------------------------------------------------------------------- control --- */
Control::Control(Panel &p, std::function<int()> t, juce::String l) : label(std::move(l)), target(std::move(t)), panel(p) {}
float Control::value() const { return panel.proc.value(index()); }
void Control::setValue(float v)
{
    panel.proc.setValue(index(), v);
    panel.touched(index());
}
bool Control::hostMenu(const juce::MouseEvent &e)
{
    menuClick = e.mods.isPopupMenu();
    if (!menuClick) return false;
    /* the host's own menu for this parameter: MIDI learn, automation */
    swtd::MidiLearn::showMenuFor(*this, panel.proc.param(index()));   /* MIDI Learn / Forget MIDI, then the host's menu */
    return true;
}
void Control::begin() { swtd::gestureBegin(panel.proc.param(index())); panel.touched(index()); }
void Control::end() { swtd::gestureEnd(panel.proc.param(index())); }
bool Control::changed()
{
    float v = value();
    if (v == drawn && index() == drawnIndex) return false;
    drawn = v; drawnIndex = index();
    return true;
}

/* a display slot's name and kind: a performance's parameter, or the instrument's VOICE LIMIT */
static const char *labelOf(int i) { return i == UdProcessor::P_VLIMIT ? "VOICE LIMIT" : ud_param_label(i); }
static int kindOf(int i) { return i == UdProcessor::P_VLIMIT ? (int)PK_CHOICE : (int)ud_param_info(i)->kind; }
static float norm(int i, float v) { float m = ud_param_max(i); return m > 0 ? v / m : 0.0f; }

/* ------------------------------------------------------------------------------------- knob --- */
Knob::Knob(Panel &p, std::function<int()> t, juce::String l, float d) : Control(p, std::move(t), std::move(l)), diameter(d) {}

void Knob::paint(juce::Graphics &g)
{
    /* the pointer: a white line on the top (the body is in the panel's face) */
    float R = diameter * 0.5f, cx = (float)getWidth() * 0.5f, cy = (float)getHeight() * 0.5f - 2.0f;
    float a = -0.75f * PI + 1.5f * PI * norm(index(), value());
    float sx = std::sin(a), sy = -std::cos(a), r0 = R * 0.24f, r1 = R * 0.72f;
    juce::uint32 h = hashOf(label, getX(), getY());
    float wear = (float)((h >> 8) & 255) / 255.0f;
    float w = diameter > 55 ? 2.4f : 1.9f;
    /* the pointer: a white line filled into a groove in the top; the groove's lit and shaded edges */
    g.setColour(Colour(0xff050505));
    g.drawLine(cx + sx * (r0 - 0.4f), cy + sy * (r0 - 0.4f), cx + sx * (r1 + 0.4f), cy + sy * (r1 + 0.4f), w + 1.1f);
    juce::Colour paint = Colour(0xfff4f3ee).interpolatedWith(Colour(0xffd8d3c5), wear * 0.5f);
    g.setColour(paint);
    g.drawLine(cx + sx * r0, cy + sy * r0, cx + sx * r1, cy + sy * r1, w);
    g.setColour(Colour(0x40ffffff));
    g.drawLine(cx + sx * r0 - sy * w * 0.25f, cy + sy * r0 + sx * w * 0.25f, cx + sx * r1 - sy * w * 0.25f, cy + sy * r1 + sx * w * 0.25f, w * 0.35f);
    if (wear > 0.6f) {                                    /* (the paint rubbed a little thin near the tip) */
        g.setColour(Colour(0xff2a2a2a).withAlpha(0.35f));
        g.fillEllipse(cx + sx * (r1 - 1.6f) - 0.5f, cy + sy * (r1 - 1.6f) - 0.5f, 1.0f, 1.0f);
    }
}
void Knob::mouseDown(const juce::MouseEvent &e) { dragged = false; if (hostMenu(e)) return; startV = value(); begin(); }
void Knob::mouseDrag(const juce::MouseEvent &e)
{
    if (menuClick || e.mods.isPopupMenu()) return;
    if (std::abs(e.getDistanceFromDragStartY()) > 2) dragged = true;
    float range = ud_param_max(index());
    float sens = e.mods.isShiftDown() ? 900.0f : 220.0f;
    if (ud_param_info(index())->kind == PK_CHOICE) sens = 28.0f * range;
    float v = startV - (float)e.getDistanceFromDragStartY() / sens * range;
    if (ud_param_info(index())->kind == PK_CHOICE) v = std::round(v);
    setValue(v);
}
void Knob::mouseUp(const juce::MouseEvent &)
{
    if (!menuClick) { end(); if (!dragged && onClick) onClick(); }
    menuClick = false;
}
void Knob::mouseDoubleClick(const juce::MouseEvent &e)
{
    if (e.mods.isPopupMenu() || rotary) return;
    auto *p = panel.proc.param(index());
    begin(); p->setValueNotifyingHost(p->getDefaultValue()); end();
}
void Knob::mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &w)
{
    if (ud_param_info(index())->kind == PK_CHOICE) {
        if (w.deltaY != 0) { begin(); setValue(value() + ((float) swtd::wheelSteps(this, w))); end(); }
        return;
    }
    begin(); setValue(value() + w.deltaY * 0.05f); end();
}

/* ---------------------------------------------------------------------------------- encoder --- */
Encoder::Encoder(Panel &p, int w, float d) : diameter(d), panel(p), which(w) {}
void Encoder::paint(juce::Graphics &g)
{
    float R = diameter * 0.5f, cx = (float)getWidth() * 0.5f, cy = (float)getHeight() * 0.5f - 2.0f;
    float sx = std::sin(angle), sy = -std::cos(angle);
    g.setColour(Colour(0x80000000));
    g.drawLine(cx + sx * R * 0.3f + 0.4f, cy + sy * R * 0.3f + 0.6f, cx + sx * R * 0.76f + 0.4f, cy + sy * R * 0.76f + 0.6f, 2.4f);
    g.setColour(Colour(0xfff2f0ea));
    g.drawLine(cx + sx * R * 0.3f, cy + sy * R * 0.3f, cx + sx * R * 0.76f, cy + sy * R * 0.76f, 1.9f);
}
void Encoder::mouseDown(const juce::MouseEvent &e) { lastY = (float)e.y; acc = 0; dragged = false; }
void Encoder::mouseDrag(const juce::MouseEvent &e)
{
    float dy = lastY - (float)e.y;
    lastY = (float)e.y;
    if (std::abs(dy) > 0) dragged = true;
    acc += dy;
    int steps = 0;
    while (acc >= 9.0f) { steps++; acc -= 9.0f; }
    while (acc <= -9.0f) { steps--; acc += 9.0f; }
    angle += dy * 0.035f;
    panel.encoder(which, steps, dy / (e.mods.isShiftDown() ? 900.0f : 240.0f));
    repaint();
}
void Encoder::mouseUp(const juce::MouseEvent &) {}
void Encoder::mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &w)
{
    int s = swtd::wheelSteps(this, w);
    angle += (float)s * 0.3f;
    panel.encoder(which, s, w.deltaY * 0.05f);
    repaint();
}

/* ------------------------------------------------------------------------------------ fader --- */
Fader::Fader(Panel &p, std::function<int()> t, juce::String l) : Control(p, std::move(t), std::move(l)), variant(hashOf(label, 0, 0)) {}
juce::Rectangle<float> Fader::track() const { return { (float)getWidth() * 0.5f - 2.0f, 16.0f, 4.0f, (float)getHeight() - 32.0f }; }
void Fader::paint(juce::Graphics &g)
{
    auto t = track();
    float y = t.getBottom() - norm(index(), value()) * t.getHeight();
    auto cap = ud_art::faderCap(variant + (juce::uint32)getX());
    g.setOpacity(1.0f);
    g.drawImage(cap, juce::Rectangle<float>(t.getCentreX() - 22.0f, y - 18.0f + 1.0f, 44.0f, 36.0f), juce::RectanglePlacement::stretchToFit);
}
void Fader::mouseDown(const juce::MouseEvent &e) { if (hostMenu(e)) return; startV = value(); begin(); }
void Fader::mouseDrag(const juce::MouseEvent &e)
{
    if (menuClick || e.mods.isPopupMenu()) return;
    float sens = track().getHeight() * (e.mods.isShiftDown() ? 4.0f : 1.0f);
    setValue(startV - (float)e.getDistanceFromDragStartY() / sens);
}
void Fader::mouseUp(const juce::MouseEvent &) { if (!menuClick) end(); menuClick = false; }
void Fader::mouseDoubleClick(const juce::MouseEvent &e)
{
    if (e.mods.isPopupMenu()) return;
    auto *p = panel.proc.param(index());
    begin(); p->setValueNotifyingHost(p->getDefaultValue()); end();
}
void Fader::mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &w) { begin(); setValue(value() + w.deltaY * 0.05f); end(); }

/* ----------------------------------------------------------------------------------- toggle --- */
/* the print's size: the panel's small legends up by a third, the larger ones a little (the panel is mostly shown at
 * well under its own size, where the old 7 to 10 point print was a few pixels high) */
static float printSize(float s) { return s < 12.0f ? juce::jmin(15.5f, s * 1.5f) : s * 1.2f; }   /* (readable on a 1080p screen, ~86 %) */

Toggle::Toggle(Panel &p, std::function<int()> t, int n, bool v) : Control(p, std::move(t), {}), positions(n), vertical(v) {}
void Toggle::paint(juce::Graphics &g)
{
    /* a real miniature toggle, modelled as a solid (common/SwtdToggle.h) */
    const auto variant = (int)((((juce::uint32)getX() * 73856093u) ^ ((juce::uint32)getY() * 19349663u)) >> 7);
    sheet->load(BinaryData::toggledark_png, BinaryData::toggledark_pngSize);
    sheet->draw(g, getLocalBounds().toFloat().getCentre(), SIZE, swtd::ToggleSheet::way(current(), positions, vertical), variant);
}
juce::Rectangle<int> Toggle::hitBox() const { return getLocalBounds().withSizeKeepingCentre(vertical ? 28 : 72, vertical ? 60 : 26); }
bool Toggle::hitTest(int x, int y) { return hitBox().contains(x, y); }
int Toggle::current() const
{
    int v = (int)std::lround(value());
    return juce::jlimit(0, positions - 1, unmap ? unmap(v) : v);
}
void Toggle::throwTo(int pos)
{
    pos = juce::jlimit(0, positions - 1, pos);
    if (pos == current()) return;
    int v = map ? map(pos) : pos;
    begin(); setValue((float)v); end();
    repaint();
}
/* a click always moves the lever: on the other side it jumps there, on the lever itself it flips over
   (3 positions: from the middle toward the half clicked, from an end back to the middle); a drag and the wheel throw
   it too (SUPER GEMEIN's fix) */
void Toggle::mouseDown(const juce::MouseEvent &e)
{
    dragFrom = -1;
    if (hostMenu(e)) return;
    const auto h = hitBox();
    const float f = vertical ? (float)(e.y - h.getY()) / (float)h.getHeight() : (float)(e.x - h.getX()) / (float)h.getWidth();
    int pos = juce::jlimit(0, positions - 1, (int)(f * (float)positions));
    const int cur = current();
    if (pos == cur)
        pos = positions == 2 ? 1 - cur : cur == 1 ? (f < 0.5f ? 0 : 2) : 1;
    dragFrom = pos;
    throwTo(pos);
}
void Toggle::mouseDrag(const juce::MouseEvent &e)
{
    if (dragFrom < 0) return;
    const int d = vertical ? e.getDistanceFromDragStartY() : e.getDistanceFromDragStartX();
    if (std::abs(d) >= 10) throwTo(dragFrom + (d > 0 ? 1 : -1) * (positions == 2 ? 1 : 1 + std::abs(d) / 30));
}
void Toggle::mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &w)
{
    if (std::abs(w.deltaY) < 0.01f) return;
    throwTo(current() + ((-swtd::wheelSteps(this, w))));
}

/* ----------------------------------------------------------------------------------- button --- */
Button::Button(Panel &p, Style s, juce::String l) : Control(p, [] { return 0; }, std::move(l)), style(s) {}
void Button::paint(juce::Graphics &g)
{
    auto b = getLocalBounds().toFloat().reduced(4.0f).translated(0, down ? 1.0f : 0.0f);
    bool on = lit && lit();
    juce::uint32 v = hashOf(label, getX(), getY());
    if (style == RED) {
        /* the red module buttons: translucent red, lit from inside when chosen */
        ud_art::rubberButton(g, b, on ? Colour(0xffe0261b) : Colour(0xff6e1611), down, v);
        if (on) {
            juce::ColourGradient glow(Colour(0x90ff7a5a), b.getCentreX(), b.getCentreY() - 2, Colour(0x00ff3020), b.getRight(), b.getBottom(), true);
            g.setGradientFill(glow); g.fillRoundedRectangle(b.reduced(2.0f), 3.0f);
        }
        ud_art::led(g, b.getCentre(), 3.2f, Colour(0xffff3b22), on ? 1.0f : 0.15f);
    } else {
        ud_art::rubberButton(g, b, Colour(0xff28282a), down, v);
        if (hasLed) ud_art::led(g, { b.getCentreX(), b.getCentreY() }, 2.6f, Colour(0xffff2a1e), ledLevel ? ledLevel() : on ? 1.0f : 0.0f);
    }
    if (capText.isNotEmpty()) {
        g.setFont(Fonts::get().label(11.0f));
        g.setColour(C_PRINT.withAlpha(0.8f));
        g.drawText(capText, b.withTrimmedBottom(b.getHeight() * 0.5f), juce::Justification::centred);
    }
}
void Button::mouseDown(const juce::MouseEvent &e)
{
    if (e.mods.isPopupMenu()) return;
    down = true;
    if (onPress) onPress();
    repaint();
}
void Button::mouseUp(const juce::MouseEvent &) { down = false; repaint(); }

/* a lamp on the panel */
namespace {
class Led : public juce::Component
{
public:
    Led(std::function<float()> l, Colour c, float r) : level(std::move(l)), col(c), rad(r) { setInterceptsMouseClicks(false, false); }
    void paint(juce::Graphics &g) override { ud_art::led(g, getLocalBounds().toFloat().getCentre(), rad, col, juce::jlimit(0.0f, 1.0f, level())); }
    std::function<float()> level;
    Colour col;
    float rad, shown = -1;
};
}

/* ---------------------------------------------------------------------------------- display --- */
juce::String Display::shows() const
{
    auto &P = panel.proc;
    const int prog = P.currentPatch();
    const auto pages = panel.pages(panel.menu);
    const int pg = juce::jlimit(0, (int)pages.size() - 1, panel.page[panel.menu]);
    juce::String t;
    t << panel.vfd.toString() << '|' << panel.sel() << '|' << panel.menu << '|' << pg << '|' << prog << '|' << P.getProgramName(prog);
    auto value = [&](int i) { if (i >= 0) t << '|' << i << '=' << P.valueText(i, P.value(i)) << '/' << (int)std::lround(norm(i, P.value(i)) * 32.0f); };
    if (panel.lastTouched >= 0 && juce::Time::getMillisecondCounter() - panel.touchedAt < 1600) { t << "|t"; value(panel.lastTouched); }
    else for (auto *s : { &pages[(size_t)pg].b, &pages[(size_t)pg].c, &pages[(size_t)pg].d }) value(panel.slotParam(*s));
    return t;
}

/* the VFD: on top the module, the menu and its page, the performance; below the three columns B, C, D, each its
 * name, its value and a bar of dots (the saved value marked). Moving a control shows it large for a moment. */
void Display::paint(juce::Graphics &g)
{
    auto r = getLocalBounds().toFloat();
    ud_art::vfdGlass(g, r.reduced(6.0f));
    auto &P = panel.proc;
    auto in = r.reduced(22.0f, 18.0f);
    auto c = panel.vfd;
    auto &F = Fonts::get();
    static const char *const MENUS[5] = { "PERF/PATCH", "VOICE/VCF", "MOD", "ARP/SEQ", "FX/EQ" };
    auto pages = panel.pages(panel.menu);
    int pg = juce::jlimit(0, (int)pages.size() - 1, panel.page[panel.menu]);
    const Page &page = pages[(size_t)pg];
    /* the top line: the module (inverse), the menu, the page; the performance at the right */
    auto top = in.removeFromTop(26.0f);
    juce::String mod = "PART " + juce::String(panel.sel() + 1);
    g.setFont(F.vfd(21.0f));
    float mw = juce::GlyphArrangement::getStringWidth(F.vfd(17.0f), mod) * 1.15f + 26.0f;
    auto tag = top.removeFromLeft(mw);
    g.setColour(c.withAlpha(0.85f)); g.fillRoundedRectangle(tag.reduced(0, 1), 3.0f);
    g.setColour(Colour(0xff031210)); g.drawText(mod, tag, juce::Justification::centred);
    top.removeFromLeft(10);
    int prog = P.currentPatch();
    juce::String pr = juce::String(prog + 1).paddedLeft('0', 3) + ":" + P.getProgramName(prog);
    g.setFont(F.vfd(15.0f));
    ud_art::glowText(g, juce::String(MENUS[panel.menu]) + "  " + page.title + "  " + juce::String(pg + 1) + "/" + juce::String((int)pages.size()),
                     top.withTrimmedRight(230), c, juce::Justification::left, 1.0f);
    ud_art::glowText(g, pr.toUpperCase(), top.removeFromRight(220), c.withAlpha(0.9f), juce::Justification::right, 1.0f);
    in.removeFromTop(12.0f);
    g.setColour(c.withAlpha(0.25f)); g.drawHorizontalLine((int)in.getY(), in.getX(), in.getRight());
    in.removeFromTop(14.0f);
    bool spy = panel.lastTouched >= 0 && juce::Time::getMillisecondCounter() - panel.touchedAt < 1600;
    if (spy) {
        int i = panel.lastTouched;
        juce::String nm = labelOf(i), val = P.valueText(i, P.value(i));
        if (i < UD_NPARAM && ud_param_part(i) >= 0) nm = "PART " + juce::String(ud_param_part(i) + 1) + "  " + nm;
        g.setFont(F.vfd(22.0f));
        ud_art::glowText(g, nm.toUpperCase(), in.removeFromTop(30.0f), c, juce::Justification::left, 1.2f);
        g.setFont(F.vfd(32.0f));
        auto line = in.removeFromTop(40.0f);
        ud_art::glowText(g, val.toUpperCase(), line, c, juce::Justification::left, 1.4f);
        if (kindOf(i) != PK_CHOICE && kindOf(i) != PK_SWITCH) {
            auto bar = line.withTrimmedLeft(300).reduced(0, 9);
            int n = 32, on = (int)std::lround(norm(i, P.value(i)) * (float)n);
            for (int k = 0; k < n; k++) {
                auto cell = juce::Rectangle<float>(bar.getX() + bar.getWidth() * (float)k / (float)n, bar.getY(), bar.getWidth() / (float)n - 2.0f, bar.getHeight());
                g.setColour(c.withAlpha(k < on ? 0.95f : 0.12f)); g.fillRect(cell);
            }
        }
    } else {
        const Slot *s3[3] = { &page.b, &page.c, &page.d };
        float cw = in.getWidth() / 3.0f;
        for (int k = 0; k < 3; k++) {
            auto col = juce::Rectangle<float>(in.getX() + cw * (float)k, in.getY(), cw - 12.0f, in.getHeight());
            g.setColour(c.withAlpha(0.5f));
            g.setFont(F.vfd(12.0f));
            g.drawText(juce::String::charToString((juce::juce_wchar)('B' + k)), col.removeFromLeft(14.0f).withHeight(14.0f), juce::Justification::left);
            int pi = panel.slotParam(*s3[k]);
            if (s3[k]->kind == Slot::PROGRAM) {
                g.setFont(F.vfd(14.5f));
                ud_art::glowText(g, "PERFORMANCE", col.removeFromTop(19.0f), c.withAlpha(0.8f), juce::Justification::left, 0.6f);
                juce::String nm = P.getProgramName(prog).toUpperCase();
                g.setFont(F.vfd(nm.length() > 11 ? 16.0f : 21.0f));
                ud_art::glowText(g, nm, col.removeFromTop(28.0f).withRight(in.getX() + cw * 2.0f - 20.0f), c, juce::Justification::left, 1.0f);
                continue;
            }
            if (pi < 0) continue;
            g.setFont(F.vfd(14.5f));
            ud_art::glowText(g, juce::String(labelOf(pi)).toUpperCase(), col.removeFromTop(19.0f), c.withAlpha(0.8f), juce::Justification::left, 0.6f);
            g.setFont(F.vfd(21.0f));
            ud_art::glowText(g, P.valueText(pi, P.value(pi)).toUpperCase(), col.removeFromTop(28.0f), c, juce::Justification::left, 1.0f);
            auto kind = kindOf(pi);
            if (kind == PK_KNOB || kind == PK_BIPOLAR) {
                auto bar = col.removeFromTop(12.0f).withTrimmedTop(3.0f);
                int n = 16, on = (int)std::lround(norm(pi, P.value(pi)) * (float)n);
                for (int q = 0; q < n; q++) {
                    auto cell = juce::Rectangle<float>(bar.getX() + bar.getWidth() * (float)q / (float)n, bar.getY(), bar.getWidth() / (float)n - 2.0f, bar.getHeight());
                    g.setColour(c.withAlpha(q < on ? 0.9f : 0.12f)); g.fillRect(cell);
                }
            }
        }
    }
    ud_art::vfdReflection(g, r.reduced(6.0f));
}


/* ------------------------------------------------------------------------------------ menus --- */
static Slot L() { Slot s; s.kind = Slot::GLOBAL; s.id = UdProcessor::P_VLIMIT; return s; }
static Slot M(int p) { Slot s; s.kind = Slot::MODULE; s.id = p; return s; }
static Slot G(int p) { Slot s; s.kind = Slot::GLOBAL; s.id = p; return s; }
static Slot N() { return {}; }
static Slot PROG() { Slot s; s.kind = Slot::PROGRAM; return s; }
static Slot VTYPE() { Slot s; s.kind = Slot::VCFTYPE; return s; }

std::vector<Page> Panel::pages(int m) const
{
    switch (m) {
    case 0: return { { "PERFORMANCE", PROG(), G(P_PLAYMODE), G(P_SPLIT) }, { "GLOBAL", G(P_OCTAVE), G(P_TRANSPOSE), G(P_QUALITY) },
                     { "TEMPO", G(P_TEMPO), N(), G(P_VOLUME) } };
    case 1: return { { "VOICE", M(MP_V_MODE), M(MP_V_UNI), M(MP_V_BIN) }, { "VOICES", L(), M(MP_V_VAR), M(MP_V_PAN) },
                     { "VCF PATH", M(MP_ROUTE), VTYPE(), M(MP_RESTYPE) }, { "VCF MOD", M(MP_F_ENV), M(MP_F_LFO), M(MP_F_OSC2) },
                     { "PORTAMENTO", M(MP_PORTA), N(), N() }, { "LFO 1", M(MP_L1_SYNC), M(MP_L1_PHASE), M(MP_L1_DELAY) },
                     { "RNDMZR FIFTHS", N(), G(P_RND_5UP), G(P_RND_5DN) }, { "RNDMZR OCTAVE", N(), G(P_RND_8UP), G(P_RND_8DN) },
                     { "RNDMZR ULIS", N(), G(P_RND_ULIS), N() }, { "SPLIT", G(P_SPLIT), N(), N() } };
    case 2: {
        std::vector<Page> v;
        for (int s = 0; s < UD_NSLOT; s++) v.push_back({ "MATRIX " + juce::String(s + 1), M(MX_SRC(s)), M(MX_DST(s)), M(MX_AMT(s)) });
        v.push_back({ "LFO 2", M(MP_L2_TRIG), M(MP_L2_WAVE), M(MP_L2_SYNC) });
        v.push_back({ "LFO 2", N(), M(MP_L2_DELAY), M(MP_L2_RATE) });
        v.push_back({ "AT+MW", N(), M(MP_L2_RATEMOD), M(MP_L2_PITCH) });
        v.push_back({ "AT+MW", N(), M(MP_L2_VCF), M(MP_L2_VCA) });
        v.push_back({ "ENV 3", M(MP_E3_MODE), M(MP_E3_A), M(MP_E3_D) });
        v.push_back({ "ENV 3", N(), M(MP_E3_S), M(MP_E3_R) });
        v.push_back({ "VELOCITY", M(MP_VEL_VCA), M(MP_VEL_FENV), N() });
        v.push_back({ "BENDER", N(), M(MP_BEND_PITCH), M(MP_BEND_VCF) });
        return v;
    }
    case 3: return { { "ARP MODE", M(MP_A_MODE), M(MP_A_RANGE), M(MP_A_DIV) }, { "ARP SWING", M(MP_A_SWING), M(MP_A_GATE), N() },
                     { "TEMPO", G(P_TEMPO), N(), N() } };
    default: return { { "DRIVER", M(MP_DRV_ON), M(MP_DRV_TONE), M(MP_DRV_DRIVE) }, { "DRIVER", M(MP_DRV_MODE), N(), M(MP_DRV_MIX) },
                      { "CHORUS", M(MP_CH_ON), M(MP_CH_RATE), M(MP_CH_DEPTH) }, { "CHORUS", M(MP_CH_DELAY), M(MP_CH_MIX), N() },
                      { "EQ LOW", N(), N(), M(MP_EQ_LOW) }, { "EQ MID", M(MP_EQ_MIDF), M(MP_EQ_BW), M(MP_EQ_MID) },
                      { "EQ HIGH", N(), N(), M(MP_EQ_HIGH) }, { "DELAY", G(P_DL_DIV), G(P_DL_FB), G(P_FX_BAL) },
                      { "DELAY", G(P_DL_MODE), G(P_DL_DAMP), G(P_FX_BAL) }, { "REVERB", G(P_RV_SIZE), G(P_RV_DAMP), G(P_FX_BAL) },
                      { "REVERB", G(P_RV_LOWCUT), G(P_RV_PRE), G(P_RV_WIDTH) } };
    }
}

int Panel::slotParam(const Slot &s) const
{
    switch (s.kind) {
    case Slot::MODULE: return mp(s.id);
    case Slot::GLOBAL: return s.id;
    case Slot::VCFTYPE: {
        int rt = (int)std::lround(proc.value(mp(MP_ROUTE)));
        return mp(rt == RT_STEREO ? MP_FT_ST : rt == RT_PARALLEL ? MP_FT_PAR : MP_FT_SER);
    }
    default: return -1;
    }
}

void Panel::encoder(int which, int steps, float fine)
{
    auto pg = pages(menu);
    if (which == 0) {
        if (steps) { page[menu] = juce::jlimit(0, (int)pg.size() - 1, page[menu] + steps); lastTouched = -1; display.repaint(); }
        return;
    }
    const Page &p = pg[(size_t)juce::jlimit(0, (int)pg.size() - 1, page[menu])];
    const Slot &s = which == 1 ? p.b : which == 2 ? p.c : p.d;
    if (s.kind == Slot::PROGRAM) {
        if (steps) { int n = proc.numPatches(); proc.loadPatch(((proc.currentPatch() + steps) % n + n) % n); lastTouched = -1; }
        return;
    }
    int i = slotParam(s);
    if (i < 0) return;
    auto *pr = proc.param(i);
    auto kind = kindOf(i);
    swtd::gestureBegin(pr);
    if (kind == PK_CHOICE || kind == PK_SWITCH) { if (steps) proc.setValue(i, proc.value(i) + (float)steps); }
    else proc.setValue(i, proc.value(i) + fine);
    swtd::gestureEnd(pr);
    touched(i);
}

/* ------------------------------------------------------------------------------- the presets --- */
void Panel::stepPreset(int d)
{
    int n = proc.numPatches();
    if (n <= 0) return;
    proc.loadPatch(((proc.currentPatch() + d) % n + n) % n);
    lastTouched = -1;
    display.repaint();
    repaint();
}

/* all the presets at once: the factory ones by bank (8 each, as the buttons 1..8 and SHIFT pick them), each with
 * its kind; the user's own after them; the one playing ticked */
void Panel::presetMenu()
{
    juce::PopupMenu m;
    int cur = proc.currentPatch();
    m.addItem(10001, "SAVE CURRENT SOUND...");
    m.addItem(10002, "OPEN PRESET FOLDER");
    m.addSeparator();
    m.addSectionHeader("PRESETS");
    for (int b = 0; b * 8 < UD_NPRESETS; b++) {
        juce::PopupMenu sub;
        for (int i = b * 8; i < std::min(UD_NPRESETS, b * 8 + 8); i++)
            sub.addItem(i + 1, juce::String(i + 1).paddedLeft('0', 3) + "  " + UD_PRESETS[i].name + "   (" + UD_PRESETS[i].category + ")", true, i == cur);
        bool here = cur >= b * 8 && cur < b * 8 + 8;
        m.addSubMenu("BANK " + juce::String::charToString((juce::juce_wchar)('A' + b)) + "   " + juce::String(b * 8 + 1).paddedLeft('0', 3) + "-" +
                     juce::String(std::min(UD_NPRESETS, b * 8 + 8)).paddedLeft('0', 3), sub, true, juce::Image(), here);
    }
    if (!proc.userPresets.empty()) {
        m.addSeparator();
        m.addSectionHeader("USER");
        swtd::presets::addGrouped(m, proc.userCategories, cur - UD_NPRESETS, [&](juce::PopupMenu &t, int i) {
            int idx = UD_NPRESETS + i;
            t.addItem(idx + 1, juce::String(idx + 1).paddedLeft('0', 3) + "  " + proc.userPresets[(size_t)i].name, true, idx == cur);
        });
    }
    m.addSeparator();
    m.addItem(900000, "MPE (each note its own bend, pressure, slide)", true, proc.mpeOn.load());
    proc.mpeSlide.addTo(m, 900100, proc.mpeOn.load());
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&display).withMinimumWidth(260),
                    [this](int r) {
                        if (r <= 0) return;
                        if (r == 900000) { proc.mpeOn = !proc.mpeOn.load(); return; }
                        if (proc.mpeSlide.handle(r, 900100)) return;
                        if (r == 10001) { saveDialog(); return; }
                        if (r == 10002) { auto f = UdProcessor::presetFolder(); f.createDirectory(); f.startAsProcess(); return; }
                        proc.loadPatch(r - 1);
                        lastTouched = -1;
                        display.repaint();
                        repaint();
                    });
}

/* SAVE: the sound as it is now, under a name (the current one offered), into the user presets; the same name again
   replaces it. (Asynchronous: hosts like Ableton and Cubase do not allow a window that blocks them) */
void Panel::saveDialog()
{
    int cur = proc.currentPatch();
    juce::String name = cur < UD_NPRESETS ? juce::String(UD_PRESETS[cur].name)
                      : (cur - UD_NPRESETS < (int)proc.userPresets.size() ? proc.userPresets[(size_t)(cur - UD_NPRESETS)].name : juce::String("MY SOUND"));
    auto *w = new juce::AlertWindow("SAVE", "A name for this sound (up to 20 letters). The same name again replaces it.", juce::MessageBoxIconType::NoIcon, this);
    w->addTextEditor("name", name);
    if (auto *t = w->getTextEditor("name")) t->setInputRestrictions(20);
    w->addButton("SAVE", 1, juce::KeyPress(juce::KeyPress::returnKey));
    w->addButton("CANCEL", 0, juce::KeyPress(juce::KeyPress::escapeKey));
    juce::Component::SafePointer<Panel> safe(this);
    w->enterModalState(true, juce::ModalCallbackFunction::create([safe, w](int r) {
        if (r != 1 || safe == nullptr) return;
        if (safe->proc.savePreset(w->getTextEditorContents("name")) < 0) {
            juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon, "SAVE", "Could not save: the name is empty or the folder is not writable.");
            return;
        }
        safe->lastTouched = -1;
        safe->display.repaint();
        safe->repaint();
    }), true);
}

static juce::Rectangle<int> nameArea(const juce::Component &c) { return { c.getWidth() - 270, 10, 260, 40 }; }
void Display::mouseDown(const juce::MouseEvent &e)
{
    if (e.mods.isPopupMenu() || nameArea(*this).contains(e.getPosition())) panel.presetMenu();
}
void Display::mouseMove(const juce::MouseEvent &e)
{
    setMouseCursor(nameArea(*this).contains(e.getPosition()) ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
}

/* ------------------------------------------------------------------------------------ panel --- */
Panel::Panel(UdProcessor &p) : proc(p)
{
    setSize(W, H);
    build();
    /* PHONE: the phone remote's QR code, on the top strip after the model line */
    phone = proc.remote.makeButton(juce::Colour(0xffe6e1d8), juce::Colour(0xff1c1b1a));
    phone->setBounds(560, 22, 104, 28);
    addAndMakeVisible(*phone);
    tag = swtd::soft(juce::ImageCache::getFromMemory(BinaryData::swtdr34mztag_png, BinaryData::swtdr34mztag_pngSize));
    startTimerHz(30);
}
Panel::~Panel() { stopTimer(); }

void Panel::touched(int i) { lastTouched = i; touchedAt = juce::Time::getMillisecondCounter(); display.repaint(); }

Knob *Panel::knob(std::function<int()> t, const char *label, float x, float y, float d, const char *lo, const char *hi)
{
    auto *k = new Knob(*this, std::move(t), label, d);
    owned.emplace_back(k); addAndMakeVisible(k); knobs.push_back(k); controls.push_back(k);
    float s = d + 20.0f;
    k->setBounds((int)std::lround(x - s * 0.5f), (int)std::lround(y - s * 0.5f), (int)s, (int)s);
    if (*lo || *hi) scales.push_back({ k, lo, hi });
    return k;
}
Fader *Panel::fader(std::function<int()> t, const char *label, float x, float y, const char *alt)
{
    auto *f = new Fader(*this, std::move(t), label);
    owned.emplace_back(f); addAndMakeVisible(f); faders.push_back(f); controls.push_back(f);
    f->setBounds((int)x - 24, (int)y, 48, 204);
    text(x, y - 12.0f, label, 12.0f, 1);
    if (*alt) text(x, y + 216.0f, alt, 10.0f, 1);
    return f;
}
Toggle *Panel::toggle(std::function<int()> t, float x, float y, int n, bool vertical, std::vector<juce::String> names)
{
    auto *tg = new Toggle(*this, std::move(t), n, vertical);
    owned.emplace_back(tg); addAndMakeVisible(tg); controls.push_back(tg);
    tg->setBounds((int)x - 36, (int)y - 36, 72, 72);                     /* (room for its shadow; a click counts in hitBox) */
    for (int i = 0; i < (int)names.size(); i++) {
        if (vertical) text(x + 21.0f, y - 22.0f + 22.0f * (float)i, names[(size_t)i], 9.5f, 0);
        else text(x - 34.0f + 68.0f * (float)i / (float)std::max(1, n - 1), y - 25.0f, names[(size_t)i], 9.5f, 1);
    }
    return tg;
}
Button *Panel::button(Button::Style s, const char *label, float x, float y, float w, float h, std::function<void()> f)
{
    auto *b = new Button(*this, s, label);
    owned.emplace_back(b); addAndMakeVisible(b); buttons.push_back(b);
    b->setBounds((int)(x - w * 0.5f), (int)(y - h * 0.5f), (int)w, (int)h);
    b->onPress = std::move(f);
    return b;
}

void Panel::build()
{
    auto M_ = [this](int p) { return [this, p] { return mp(p); }; };
    auto MS = [this](int p, int alt) { return [this, p, alt] { return mp(shift && alt >= 0 ? alt : p); }; };
    auto G_ = [](int p) { return [p] { return p; }; };
    auto led = [this](std::function<float()> l, float x, float y, float r = 3.2f) {
        auto *c = new Led(std::move(l), red, r);
        owned.emplace_back(c); addAndMakeVisible(c);
        c->setBounds((int)(x - 12), (int)(y - 12), 24, 24);
    };

    /* ------------------------------------------------------------------- the boxes --- */
    /* the sound's way from left to right along the top (OSC, MOD, INPUT, VCF, MIXER); below, the desk one plays
       from (the display, its pages, the banks, the tempo), the envelopes and the play modes */
    boxes.push_back({ "OSC", { 28, 66, 556, 360 } });
    boxes.push_back({ "MOD", { 596, 66, 404, 360 } });
    boxes.push_back({ "INPUT", { 1012, 66, 168, 360 } });
    boxes.push_back({ "VCF", { 1192, 66, 368, 360 } });
    boxes.push_back({ "MIXER", { 1572, 66, 400, 360 } });
    boxes.push_back({ "CONTROL", { 28, 438, 1032, 534 } });
    boxes.push_back({ "LFO / ENV", { 1072, 438, 900, 322 } });
    boxes.push_back({ "PLAY", { 1072, 772, 900, 200 }, true });

    /* ---------------------------------------------------------------------- OSC --- */
    for (int o = 0; o < 2; o++) {
        float x = o ? 470.0f : 142.0f;
        text(x, 100, o ? "OSC 2" : "OSC 1", 12.0f, 1);
        auto *w = knob(M_(o ? MP_O2_WAVE : MP_O1_WAVE), o ? "OSC 2" : "OSC 1", x, 196, 62);
        w->rotary = true;
        if (o) rotaryIcons.push_back({ w, { "~sin", "~saw", "~sqr", "~pls", "~tri", "~nse", "4", "5", "6", "~sqr*", "~saw*", "~sin*" } });
        else rotaryIcons.push_back({ w, { "~sin", "~saw", "~sqr", "~pls", "~tri", "~nse", "1", "2", "3", "4", "5", "6" } });
        knob(MS(o ? MP_O2_TUNE : MP_O1_TUNE, o ? MP_O2_FINE : MP_O1_FINE), "TUNE", x, 360, 46, "-", "+");
        text(x, 316, "TUNE", 11.0f, 1);
        text(x + 52, 316, "FINE", 9.0f, 1);
        led([this] { return shift ? 1.0f : 0.0f; }, x + 52, 332, 2.6f);
    }
    text(306, 302, "SYNC", 11.0f, 1);
    toggle(M_(MP_SYNC), 306, 360, 3, false, { "OFF", "2-1", "1-2" });

    /* ---------------------------------------------------------------------- MOD --- */
    {
        knob(M_(MP_DETUNE), "DETUNE", 664, 170, 46, "0", "10");
        knob(M_(MP_WAVEPWM), "WAVE / PWM", 798, 170, 46, "0", "10");
        knob(M_(MP_PITCHMOD), "PITCH MOD", 932, 170, 46, "-", "+");
        text(664, 124, "DETUNE", 11.0f, 1); text(798, 124, "WAVE / PWM", 11.0f, 1); text(932, 124, "PITCH MOD", 11.0f, 1);
        toggle(M_(MP_OSC_TGT), 664, 290, 3, false, { "1", "BOTH", "2" });
        text(664, 330, "OSC", 9.0f, 1);
        led([this] { return (int)std::lround(proc.value(mp(MP_OSC_TGT))) != TG_2 ? 1.0f : 0.0f; }, 618, 290, 2.6f);
        led([this] { return (int)std::lround(proc.value(mp(MP_OSC_TGT))) != TG_1 ? 1.0f : 0.0f; }, 710, 290, 2.6f);
        toggle(M_(MP_WM_SRC), 798, 290, 3, false, { "MAN", "ENV1", "LFO1" });
        text(798, 330, "SOURCE", 9.0f, 1);
        toggle(M_(MP_PM_SRC), 932, 290, 3, false, { "ENV1", "LFO1", "CROSS" });
        text(932, 330, "SOURCE", 9.0f, 1);
    }

    /* -------------------------------------------------------------------- INPUT --- */
    text(1096, 102, "O.DRIVE", 9.0f, 1);
    led([this] { return (proc.value(mp(MP_MX_O1)) > 0.5f || proc.value(mp(MP_MX_O2)) > 0.5f || proc.value(mp(MP_MX_EXT)) > 0.5f) ? 1.0f : 0.0f; }, 1146, 102, 2.8f);
    knob(M_(MP_MX_O1), "OSC 1", 1096, 172, 44, "0", "10");
    knob(M_(MP_MX_O2), "OSC 2", 1096, 274, 44, "0", "10");
    knob(M_(MP_MX_EXT), "EXT", 1096, 376, 44, "0", "10");
    text(1096, 130, "OSC 1", 11.0f, 1); text(1096, 232, "OSC 2", 11.0f, 1); text(1096, 334, "EXT / [1]", 11.0f, 1);

    /* ---------------------------------------------------------------------- VCF --- */
    knob(M_(MP_CUTOFF), "CUTOFF", 1280, 170, 72, "", "");
    knob(M_(MP_RES), "RESONANCE", 1472, 170, 72, "", "");
    text(1280, 106, "CUTOFF", 13.0f, 1); text(1472, 106, "RESONANCE", 13.0f, 1);
    toggle(M_(MP_KTRK), 1376, 252, 3, false, { "OFF", "HALF", "FULL" });
    text(1376, 206, "KEYTRACK", 10.0f, 1);
    /* MODULATION: the amount for the source its switch chooses */
    knob([this] { int s = (int)std::lround(proc.value(mp(MP_F_SRC))); return mp(s == FS_ENV1 ? MP_F_ENV : s == FS_LFO1 ? MP_F_LFO : MP_F_OSC2); },
         "MODULATION", 1280, 316, 46, "-", "+");
    text(1280, 272, "MODULATION", 11.0f, 1);
    toggle(M_(MP_F_SRC), 1280, 398, 3, false, { "ENV1", "LFO1", "OSC2" });
    knob(M_(MP_DELTA), "D-CUTOFF", 1472, 316, 46, "-", "+");
    text(1472, 272, juce::String::fromUTF8("\xe2\x88\x86-CUTOFF"), 11.0f, 1);
    toggle(M_(MP_ROUTE), 1472, 398, 3, false, { "ST", "PAR", "SER" });

    /* -------------------------------------------------------------------- MIXER --- */
    for (int m = 0; m < 2; m++) {
        float x = m ? 1780.0f : 1664.0f;
        auto P = [m](int p) { return [m, p] { return PP(m, p); }; };
        text(x, 100, m ? "[ 2 ]" : "[ 1 ]", 10.0f, 1);
        led([this, m] { return juce::jlimit(0.0f, 1.0f, proc.meter[m].load() * 6.0f); }, x + 36, 100, 2.6f);
        text(x, 128, "LEVEL", 11.5f, 1); knob(P(MP_LEVEL), "LEVEL", x, 174, 48, "0", "10");
        text(x, 232, "PAN", 11.5f, 1); knob(P(MP_PAN), "PAN", x, 278, 48, "L", "R");
        text(x, 336, "FX SEND", 11.5f, 1); knob(P(MP_FXSEND), "FX SEND", x, 382, 48, "0", "10");
    }
    knob(G_(P_VOLUME), "VOLUME", 1902, 278, 64, "0", "10");
    text(1902, 222, "VOLUME", 13.0f, 1);

    /* ------------------------------------------------------------------ CONTROL --- */
    addAndMakeVisible(display);
    display.setBounds(52, 466, 660, 168);
    const char *enc[4] = { "A", "B", "C", "D" };
    for (int i = 0; i < 4; i++) {
        auto *e = new Encoder(*this, i, 46);
        owned.emplace_back(e); addAndMakeVisible(e); encoders.push_back(e);
        float x = 112.0f + 130.0f * (float)i;
        e->setBounds((int)x - 33, 704 - 33, 66, 66);
        text(x - 40, 688, enc[i], 10.0f, 0);
    }
    /* PREV / NEXT: beside the encoders, under the preset's name */
    button(Button::GREY, "PREV", 594, 708, 46, 50, [this] { stepPreset(-1); })->hasLed = false;
    button(Button::GREY, "NEXT", 644, 708, 46, 50, [this] { stepPreset(1); })->hasLed = false;
    button(Button::GREY, "SAVE", 694, 708, 46, 50, [this] { saveDialog(); })->hasLed = false;
    text(594, 674, "PREV", 11.0f, 1);
    text(644, 674, "NEXT", 11.0f, 1);
    text(694, 674, "SAVE", 11.0f, 1);
    /* the pages: two columns beside the display, SHIFT the last */
    const char *menus[5] = { "PERF/PATCH", "VOICE/VCF", "MOD", "ARP/SEQ", "FX/EQ" };
    for (int i = 0; i < 6; i++) {
        float x = i % 2 ? 960.0f : 830.0f, y = 512.0f + 96.0f * (float)(i / 2);
        if (i < 5) {
            auto *b = button(Button::GREY, menus[i], x, y, 80, 54, [this, i] { if (menu == i) page[i] = (page[i] + 1) % (int)pages(i).size(); menu = i; lastTouched = -1; display.repaint(); });
            b->lit = [this, i] { return menu == i; };
            text(x, y - 40, menus[i], 11.0f, 1);
        } else {
            auto *b = button(Button::GREY, "SHIFT", x, y, 80, 54, [this] { shift = !shift; for (auto *c : controls) c->repaint(); repaint(); });
            b->ledLevel = [this] { return shift ? ((blinkPhase / 8) % 2 == 0 ? 1.0f : 0.35f) : 0.0f; };
            text(x, y - 40, "[ SHIFT ]", 11.0f, 1);
        }
    }
    /* the red module buttons; with SHIFT: SWAP, COPY */
    for (int m = 0; m < 2; m++) {
        float x = 94.0f + 82.0f * (float)m;
        auto *b = button(Button::RED, m ? "2" : "1", x, 860, 70, 60, [this, m] {
            if (shift) { if (m == 0) proc.swapModules(); else proc.copyModule(sel()); shift = false; repaint(); return; }
            proc.setValue(P_SELECT, (float)m); touched(P_SELECT);
            for (auto *c : controls) c->repaint();
        });
        b->lit = [this, m] { return sel() == m; };
        text(x, 816, m ? "[ 2 ]" : "[ 1 ]", 10.0f, 1);
        text(x, 906, m ? "[ COPY ]" : "[ SWAP ]", 9.5f, 1);
    }
    /* 1..8: the performances of the bank; with SHIFT the bank */
    for (int i = 0; i < 8; i++) {
        float x = 280.0f + 58.0f * (float)i;
        auto *b = button(Button::GREY, juce::String(i + 1).toRawUTF8(), x, 860, 54, 60, [this, i] {
            int n = proc.numPatches(), cur = proc.currentPatch();
            int target = shift ? i * 8 + cur % 8 : (cur / 8) * 8 + i;
            if (target < n) proc.loadPatch(target);
            shift = false; lastTouched = -1; repaint();
        });
        b->lit = [this, i] { int c = proc.currentPatch(); return shift ? c / 8 == i : c % 8 == i; };
        text(x, 816, juce::String(i + 1), 11.0f, 1);
        text(x, 906, "BANK " + juce::String::charToString((juce::juce_wchar)('A' + i)), 8.5f, 1);
    }
    /* TEMPO: TAP ([SPY]) and CLOCK, in the desk's corner */
    text(895, 784, "TEMPO", 12.0f, 1);
    button(Button::GREY, "TAP", 850, 860, 70, 60, [this] {
        double now = juce::Time::getMillisecondCounterHiRes() * 0.001;
        if (!taps.empty() && now - taps.back() > 2.0) taps.clear();
        taps.push_back(now);
        if (taps.size() > 4) taps.erase(taps.begin());
        if (taps.size() >= 2) {
            double bpm = 60.0 * (double)(taps.size() - 1) / (taps.back() - taps.front());
            proc.setValue(P_TEMPO, juce::jlimit(0.0f, 1.0f, (float)((bpm - 40.0) / 200.0)));
            touched(P_TEMPO);
        }
    })->hasLed = false;
    text(850, 816, "TAP", 11.0f, 1);
    text(850, 906, "[ SPY ]", 9.5f, 1);
    text(970, 816, "CLOCK", 11.0f, 1);
    knob(G_(P_TEMPO), "CLOCK", 970, 864, 50, "-", "+");
    led([this] { float bpm = proc.tempo.load(); double t = juce::Time::getMillisecondCounterHiRes() * 0.001 * bpm / 60.0; return (float)(t - std::floor(t) < 0.18 ? 1.0 : 0.0); }, 1016, 816);

    /* ----------------------------------------------------- LFO 1, ENV 1, ENV 2 --- */
    {
        const float dy = -136.0f;   /* (the row's height: as it always was) */
        toggle(M_(MP_L1_MODE), 1150, 624 + dy, 3, false, { "FREE", "ONCE", "RST" });
        text(1150, 650 + dy, "-    OSC1    OSC2", 8.0f, 1);
        auto *w = knob(M_(MP_L1_WAVE), "LFO 1", 1150, 770 + dy, 54);
        w->rotary = true;
        rotaryIcons.push_back({ w, { "~sin", "~saw", "~sh", "~sqr", "~ramp", "~nse", "~tri", "~nsin", "1", "2", "HF", "HF TRK" } });
        led([this] { return 0.5f + 0.5f * proc.lfo1[sel()].load(); }, 1092, 712, 3.0f);
        fader(M_(MP_L1_RATE), "RATE", 1250, 624 + dy);
        fader(MS(MP_L1_DELAY, MP_L1_PHASE), "DELAY", 1316, 624 + dy, "[ PHASE ]");
        fader(MS(MP_E1_A, MP_E1_H), "A", 1420, 624 + dy, "[ H ]");
        fader(MS(MP_E1_D, MP_E1_R), "D", 1490, 624 + dy, "[ R ]");
        fader(M_(MP_E1_S), "S", 1560, 624 + dy);
        toggle(M_(MP_E1_MODE), 1614, 700 + dy, 3, true, { "NORM", "INV", "LOOP" });
        led([this] { return (int)std::lround(proc.value(mp(MP_E1_MODE))) == EM_LOOP ? proc.env1[sel()].load() : 0.0f; }, 1614, 650 + dy, 2.8f);
        toggle(M_(MP_VCA_SRC), 1712, 700 + dy, 3, true, { "ENV2", "ENV3", "ON/EXT" });
        fader(M_(MP_E2_A), "A", 1800, 624 + dy);
        fader(MS(MP_E2_D, MP_E2_R), "D", 1866, 624 + dy, "[ R ]");
        fader(M_(MP_E2_S), "S", 1932, 624 + dy);
        text(1490, 740, "ENV 1 - PITCH / VCF", 11.0f, 1);
        text(1866, 740, "ENV 2 - VCA", 11.0f, 1);
        text(1196, 740, "LFO 1", 11.0f, 1);
    }

    /* --------------------------------------------- PLAY: the modes, MANUAL, HOLD, ARP --- */
    {
        auto *k = knob(G_(P_PLAYMODE), "PLAY MODE", 1222, 872, 58);
        k->rotary = true;
        k->onClick = [this] { int pm = (int)std::lround(proc.value(P_PLAYMODE)); if (pm == PLM_SINGLE || pm == PLM_DUAL) { proc.setValue(P_SELECT, (float)(1 - sel())); touched(P_SELECT); } };
        text(1222, 800, "PLAY MODE", 11.0f, 1);
        static const char *const PM[8] = { "SINGLE", "DUAL", "SPLIT", "ONE-TWO", "ROTATE", "RANDOM", "CHAOS", "CASCADE" };
        static const float LY[4] = { 932, 900, 868, 836 };
        for (int i = 0; i < 8; i++) {
            bool left = i < 4;
            float x = left ? 1160.0f : 1284.0f, y = left ? LY[i] : LY[7 - i];
            led([this, i] { return (int)std::lround(proc.value(P_PLAYMODE)) == i ? 1.0f : 0.0f; }, x, y, 3.0f);
            text(left ? x - 10.0f : x + 10.0f, y, PM[i], 9.0f, left ? 2 : 0);
        }
    }
    button(Button::GREY, "MANUAL", 1470, 872, 66, 58, [this] {
        for (int i = 0; i < MP_COUNT; i++) proc.setValue(mp(i), ud_param_info(mp(i))->def);
        touched(mp(MP_CUTOFF));
    })->hasLed = false;
    text(1470, 830, "MANUAL", 11.0f, 1);
    text(1470, 914, "[ INIT ]", 9.5f, 1);
    {
        auto *b = button(Button::GREY, "HOLD", 1552, 872, 66, 58, [this] { int i = mp(MP_A_HOLD); proc.setValue(i, proc.value(i) > 0.5f ? 0.0f : 1.0f); touched(i); });
        b->lit = [this] { return proc.value(mp(MP_A_HOLD)) > 0.5f; };
        text(1552, 830, "HOLD", 11.0f, 1);
    }
    text(1806, 800, "ARP / SEQ", 11.0f, 1);
    led([this] { return proc.value(mp(MP_A_ON)) > 0.5f ? 1.0f : 0.0f; }, 1860, 800, 3.0f);
    {
        auto *on = button(Button::WIDE, "ON", 1720, 872, 72, 58, [this] { int i = mp(MP_A_ON); proc.setValue(i, proc.value(i) > 0.5f ? 0.0f : 1.0f); touched(i); });
        on->lit = [this] { return proc.value(mp(MP_A_ON)) > 0.5f; };
        button(Button::WIDE, "MODE", 1806, 872, 72, 58, [this] { int i = mp(MP_A_MODE); proc.setValue(i, (float)(((int)std::lround(proc.value(i)) + 1) % 7)); touched(i); menu = 3; page[3] = 0; })->hasLed = false;
        button(Button::WIDE, "RANGE", 1892, 872, 72, 58, [this] { int i = mp(MP_A_RANGE); proc.setValue(i, (float)(((int)std::lround(proc.value(i)) + 1) % 4)); touched(i); menu = 3; page[3] = 0; })->hasLed = false;
        text(1720, 830, "ON", 11.0f, 1); text(1806, 830, "MODE", 11.0f, 1); text(1892, 830, "RANGE", 11.0f, 1);
    }
}

/* --------------------------------------------------------------------------- the panel's face --- */
static void waveIcon(juce::Graphics &g, const juce::String &kind, juce::Rectangle<float> r, Colour c)
{
    juce::Path p;
    float x0 = r.getX(), x1 = r.getRight(), y0 = r.getY(), y1 = r.getBottom(), ym = r.getCentreY(), w = r.getWidth();
    juce::String k = kind.substring(1).trimCharactersAtEnd("*");
    if (k == "sin" || k == "nsin") { p.startNewSubPath(x0, ym); for (int i = 1; i <= 16; i++) { float t = (float)i / 16.0f; p.lineTo(x0 + w * t, ym - std::sin(t * 2 * PI) * r.getHeight() * 0.5f); } }
    else if (k == "saw") { p.startNewSubPath(x0, y1); p.lineTo(x0 + w * 0.5f, y0); p.lineTo(x0 + w * 0.5f, y1); p.lineTo(x1, y0); }
    else if (k == "ramp") { p.startNewSubPath(x0, y0); p.lineTo(x0 + w * 0.5f, y1); p.lineTo(x0 + w * 0.5f, y0); p.lineTo(x1, y1); }
    else if (k == "sqr") { p.startNewSubPath(x0, y1); p.lineTo(x0, y0); p.lineTo(x0 + w * 0.5f, y0); p.lineTo(x0 + w * 0.5f, y1); p.lineTo(x1, y1); p.lineTo(x1, y0); }
    else if (k == "pls") { p.startNewSubPath(x0, y1); p.lineTo(x0, y0); p.lineTo(x0 + w * 0.22f, y0); p.lineTo(x0 + w * 0.22f, y1); p.lineTo(x1, y1); p.lineTo(x1, y0); }
    else if (k == "tri") { p.startNewSubPath(x0, ym); p.lineTo(x0 + w * 0.25f, y0); p.lineTo(x0 + w * 0.75f, y1); p.lineTo(x1, ym); }
    else if (k == "sh") { p.startNewSubPath(x0, ym); p.lineTo(x0 + w * 0.25f, ym); p.lineTo(x0 + w * 0.25f, y0); p.lineTo(x0 + w * 0.5f, y0); p.lineTo(x0 + w * 0.5f, y1); p.lineTo(x0 + w * 0.75f, y1); p.lineTo(x0 + w * 0.75f, ym + 1); p.lineTo(x1, ym + 1); }
    else { p.startNewSubPath(x0, ym); for (int i = 1; i <= 10; i++) p.lineTo(x0 + w * (float)i / 10.0f, ym + (float)(((i * 7919) % 9) - 4) * r.getHeight() * 0.11f); }
    g.setColour(c);
    g.strokePath(p, juce::PathStrokeType(1.1f, juce::PathStrokeType::mitered, juce::PathStrokeType::square));
    if (kind.endsWith("*")) { g.setFont(Fonts::get().label(printSize(7.0f))); g.drawText("KB OFF", juce::Rectangle<float>(r.getX() - 10, r.getBottom() + 1, w + 20, 11), juce::Justification::centred); }
}

void Panel::paintKnobBody(juce::Graphics &g, Knob &k)
{
    auto b = k.getBounds().toFloat();
    float d = k.diameter, cx = b.getCentreX(), cy = b.getCentreY() - 2.0f;
    auto img = ud_art::knob(d, hashOf(k.label, k.getX(), k.getY()));
    float size = d + 28.0f;   /* (the image is 3x: drawn into its place) */
    g.setOpacity(1.0f);       /* (drawImage takes the last colour's alpha: a translucent one let the leather through) */
    g.drawImage(img, juce::Rectangle<float>(cx - size * 0.5f, cy - size * 0.5f + 2.0f, size, size), juce::RectanglePlacement::stretchToFit);
}

void Panel::paintFace(juce::Graphics &g)
{
    auto &F = Fonts::get();
    const juce::Image &leather = UiResources::leather();
    g.drawImage(leather, juce::Rectangle<float>(0, 0, (float)W, (float)H), juce::RectanglePlacement::stretchToFit);
    /* the edge: the hide wrapped over the case, a shadow toward the rim */
    for (int i = 0; i < 18; i++) {
        g.setColour(Colour(0x0c000000));
        g.drawRoundedRectangle(juce::Rectangle<float>(0, 0, (float)W, (float)H).reduced((float)i * 0.8f), 10.0f, 1.4f);
    }
    {
        juce::Path edge; edge.addRoundedRectangle(juce::Rectangle<float>(10, 10, (float)W - 20, (float)H - 20), 9.0f);
        ud_art::seam(g, edge, 0x51u);
    }
    /* the name: stamped into the leather (blind, without ink: pressed in, its lower edges catching the light); what it is */
    {
        auto nameF = F.heading(36.0f).withExtraKerningFactor(0.20f);
        juce::GlyphArrangement ga;
        ga.addLineOfText(nameF, PANEL_NAME, 38.0f, 53.0f);
        juce::Path np; ga.createPath(np);
        g.setColour(Colour(0x40ffffff)); g.fillPath(np, juce::AffineTransform::translation(0.0f, 1.6f));   /* (the lit lower lip) */
        g.setColour(Colour(0xf0000000)); g.fillPath(np, juce::AffineTransform::translation(0.0f, -1.1f));  /* (the shaded upper wall) */
        /* the foil in the press: a light ink, a little worn and catching the lamp from the top left */
        g.setGradientFill(juce::ColourGradient(C_PRINT, 36.0f, 20.0f, C_PRINT.withMultipliedBrightness(0.78f), 300.0f, 60.0f, false));
        g.fillPath(np);
        float nw = juce::GlyphArrangement::getStringWidth(nameF, PANEL_NAME);
        g.setFont(F.heading(10.5f));
        g.setColour(C_DIM);
        g.drawText(PANEL_TAGLINE, (int)(64 + nw), 33, 420, 14, juce::Justification::left);
    }
    if (tag.isValid()) {
        float th = 15.0f, tw = th * (float)tag.getWidth() / (float)tag.getHeight();
        g.setOpacity(0.9f);
        g.drawImage(tag, juce::Rectangle<float>((float)W - 40.0f - tw, 30.0f, tw, th), juce::RectanglePlacement::centred);
        g.setOpacity(1.0f);
    }
    /* the sections: an embossed edge and its stitching, their names printed on the seam */
    juce::uint32 sd = 7;
    for (auto &b : boxes) {
        auto r = b.r;
        juce::Path p; p.addRoundedRectangle(r, 9.0f);
        g.setColour(Colour(0x60000000)); g.strokePath(p, juce::PathStrokeType(3.0f), juce::AffineTransform::translation(0, 1.5f));
        g.setColour(Colour(0x1affffff)); g.strokePath(p, juce::PathStrokeType(0.8f), juce::AffineTransform::translation(0, -0.8f));
        juce::Path s; s.addRoundedRectangle(r.reduced(5.0f), 6.0f);
        ud_art::seam(g, s, sd++);
        if (b.title.isNotEmpty()) {
            auto hf = F.heading(13.0f);
            float tw = juce::GlyphArrangement::getStringWidth(hf, b.title) + 18.0f;
            float y = b.bottomTitle ? r.getBottom() : r.getY();
            juce::Rectangle<float> lab(r.getCentreX() - tw * 0.5f, y - 9.0f, tw, 18.0f);
            /* the leather under the title (it hides the seam there) */
            g.saveState();
            g.reduceClipRegion(lab.toNearestInt());
            g.drawImage(leather, juce::Rectangle<float>(0, 0, (float)W, (float)H), juce::RectanglePlacement::stretchToFit);
            g.restoreState();
            g.setFont(hf);
            g.setColour(Colour(0x80000000)); g.drawText(b.title, lab.translated(0.5f, 1.0f), juce::Justification::centred);
            g.setColour(C_PRINT); g.drawText(b.title, lab, juce::Justification::centred);
        }
    }
    /* the dividers: LFO 1 | ENV 1 | ENV 2; OSC 1 | OSC 2; the desk's display | pages, its banks below */
    auto rule = [&g](float x0, float y0, float x1, float y1) {
        g.setColour(Colour(0xa0000000)); g.drawLine(x0, y0, x1, y1, 1.3f);
        g.setColour(Colour(0x16ffffff)); g.drawLine(x0 + (x0 == x1 ? 1.2f : 0.0f), y0 + (y0 == y1 ? 1.2f : 0.0f), x1 + (x0 == x1 ? 1.2f : 0.0f), y1 + (y0 == y1 ? 1.2f : 0.0f), 0.7f);
    };
    rule(1370, 470, 1370, 720); rule(1690, 470, 1690, 720);
    rule(306, 96, 306, 280);
    rule(744, 466, 744, 760);
    rule(52, 782, 1036, 782); rule(780, 800, 780, 940);
    rule(1376, 800, 1376, 944); rule(1640, 800, 1640, 944);
    g.drawImage(ud_art::dust(W, H, 2.0f, 0xD0A1u), juce::Rectangle<float>(0, 0, (float)W, (float)H), juce::RectanglePlacement::stretchToFit);
    /* the fader slots and their scales */
    for (auto *f : faders) {
        auto t = f->track().translated((float)f->getX(), (float)f->getY());
        ud_art::faderSlot(g, t.expanded(1.5f, 2.0f));
        for (int i = 0; i <= 10; i++) {
            float y = t.getBottom() - t.getHeight() * (float)i / 10.0f;
            bool major = i == 0 || i == 5 || i == 10;
            g.setColour(C_PRINT.withAlpha(major ? 0.85f : 0.55f));
            g.drawLine(t.getX() - (major ? 14.0f : 11.0f), y, t.getX() - 6.0f, y, major ? 1.1f : 0.8f);
            g.drawLine(t.getRight() + 6.0f, y, t.getRight() + (major ? 14.0f : 11.0f), y, major ? 1.1f : 0.8f);
        }
        g.setFont(F.label(printSize(8.5f)));
        g.setColour(C_DIM);
        g.drawText("10", juce::Rectangle<float>(t.getX() - 34, t.getY() - 7.5f, 18, 15), juce::Justification::right);
        g.drawText("0", juce::Rectangle<float>(t.getX() - 34, t.getBottom() - 7.5f, 18, 15), juce::Justification::right);
    }
    /* the knobs' scales: an arc of ticks, the ends named */
    for (auto *k : knobs) {
        auto b = k->getBounds().toFloat();
        float cx = b.getCentreX(), cy = b.getCentreY() - 2.0f, R = k->diameter * 0.5f + 7.0f;
        bool rotary = k->rotary;
        int n = rotary ? (int)ud_param_max(k->index()) : 10;
        if (k->label == "PLAY MODE" || rotary) continue;
        for (int i = 0; i <= n; i++) {
            juce::uint32 th = hashOf(k->label, k->getX() + i * 17, k->getY());
            float a = -0.75f * PI + 1.5f * PI * (float)i / (float)std::max(1, n) + ((float)(th & 255) / 255.0f - 0.5f) * 0.012f;
            bool major = rotary || i == 0 || i == 5 || i == 10;
            float r0 = R + (major ? 0.0f : 1.5f), r1 = R + (major ? 5.0f : 4.0f);
            g.setColour(C_PRINT.withAlpha(major ? 0.85f : 0.5f));
            g.drawLine(cx + std::sin(a) * r0, cy - std::cos(a) * r0, cx + std::sin(a) * r1, cy - std::cos(a) * r1, major ? 1.1f : 0.8f);
        }
    }
    for (auto &s : scales) {
        auto b = s.k->getBounds().toFloat();
        float cx = b.getCentreX(), cy = b.getCentreY() - 2.0f, R = s.k->diameter * 0.5f + 12.0f;
        g.setFont(F.label(printSize(9.5f)));
        g.setColour(C_DIM);
        float a0 = -0.75f * PI, a1 = 0.75f * PI;
        g.drawText(s.lo, juce::Rectangle<float>(cx + std::sin(a0) * R - 13, cy - std::cos(a0) * R + 2, 26, 15), juce::Justification::centred);
        g.drawText(s.hi, juce::Rectangle<float>(cx + std::sin(a1) * R - 13, cy - std::cos(a1) * R + 2, 26, 15), juce::Justification::centred);
    }
    /* the waveform selectors' positions */
    for (auto &ri : rotaryIcons) {
        auto *k = ri.first;
        auto b = k->getBounds().toFloat();
        float cx = b.getCentreX(), cy = b.getCentreY() - 2.0f, R = k->diameter * 0.5f + 24.0f;
        int n = (int)ri.second.size();
        for (int i = 0; i < n; i++) {
            float a = -0.75f * PI + 1.5f * PI * (float)i / (float)(n - 1);
            float x = cx + std::sin(a) * R, y = cy - std::cos(a) * R;
            const auto &s = ri.second[(size_t)i];
            if (s.startsWith("~")) waveIcon(g, s, juce::Rectangle<float>(x - 7, y - 4, 14, 8), C_PRINT.withAlpha(0.9f));
            else if (s.length() <= 1) {
                g.setColour(C_PRINT.withAlpha(0.85f));
                g.drawEllipse(x - 7, y - 7, 14, 14, 0.9f);
                g.setFont(F.label(printSize(8.5f)));
                g.drawText(s, juce::Rectangle<float>(x - 7, y - 7.5f, 14, 15), juce::Justification::centred);
            } else {
                g.setFont(F.label(printSize(8.5f)));
                g.setColour(C_PRINT.withAlpha(0.85f));
                g.drawText(s, juce::Rectangle<float>(x - 28, y - 7.5f, 56, 15), juce::Justification::centred);
            }
        }
    }
    for (auto *k : knobs) paintKnobBody(g, *k);
    for (auto *e : encoders) {
        auto b = e->getBounds().toFloat();
        float d = e->diameter, size = d + 28.0f;
        g.setOpacity(1.0f);
        g.drawImage(ud_art::knob(d, hashOf("enc", e->getX(), e->getY())),
                    juce::Rectangle<float>(b.getCentreX() - size * 0.5f, b.getCentreY() - 2.0f - size * 0.5f + 2.0f, size, size), juce::RectanglePlacement::stretchToFit);
    }
    /* the printed labels: a white paint, a little worn */
    for (auto &t : texts) {
        if (t.s.isEmpty()) continue;
        /* (printed larger than set: readable at the window's usual size; the small print most of all) */
        const float sz = printSize(t.size);
        auto font = t.size >= 12.0f ? F.heading(sz) : F.label(sz);
        if (t.just == 1) {
            /* a centred label as wide as the room to its neighbours on its line: a long one a little narrower */
            float room = 160.0f;
            for (auto &o : texts)
                if (&o != &t && o.just == 1 && !o.s.isEmpty() && std::abs(o.at.y - t.at.y) < 5.0f) room = juce::jmin(room, std::abs(o.at.x - t.at.x));
            room -= 6.0f;
            const float w = juce::GlyphArrangement::getStringWidth(font, t.s);
            if (w > room && room > 10.0f) font = font.withHorizontalScale(juce::jmax(0.7f, room / w));
        }
        g.setFont(font);
        auto just = t.just == 1 ? juce::Justification::centred : t.just == 2 ? juce::Justification::centredRight : juce::Justification::centredLeft;
        juce::Rectangle<float> r = t.just == 1 ? juce::Rectangle<float>(t.at.x - 80, t.at.y - 10, 160, 20)
                                 : t.just == 2 ? juce::Rectangle<float>(t.at.x - 160, t.at.y - 10, 160, 20) : juce::Rectangle<float>(t.at.x, t.at.y - 10, 160, 20);
        juce::uint32 h = hashOf(t.s, (int)t.at.x, (int)t.at.y);
        auto hj = [h](int sh) { return ((float)((h >> sh) & 255) / 255.0f) * 2.0f - 1.0f; };
        /* the print: each label a hair off its place and its angle, its ink a little thinner or fuller */
        juce::Graphics::ScopedSaveState ss(g);
        g.addTransform(juce::AffineTransform::rotation(hj(3) * 0.0025f, r.getCentreX(), r.getCentreY()).translated(hj(11) * 0.35f, hj(19) * 0.3f));
        g.setColour(Colour(0x70000000)); g.drawText(t.s, r.translated(0.4f, 0.9f), just);
        g.setColour(C_PRINT.withAlpha(0.8f + 0.18f * (float)((h >> 9) & 255) / 255.0f));
        g.drawText(t.s, r, just);
    }
}

void Panel::paint(juce::Graphics &g)
{
    auto &face = UiResources::face();
    if (!face.isValid()) {
        face = juce::Image(juce::Image::ARGB, W * 2, H * 2, true, juce::SoftwareImageType());
        juce::Graphics fg(face);
        fg.addTransform(juce::AffineTransform::scale(2.0f));
        paintFace(fg);
    }
    g.setOpacity(1.0f);
    g.drawImage(face, juce::Rectangle<float>(0, 0, (float)W, (float)H), juce::RectanglePlacement::stretchToFit);
    /* (the section zoom: the shown section drawn again, sharp at its size) */
    sharp.draw(g, g.getInternalContext().getPhysicalPixelScaleFactor(), 2.0f, [this](juce::Graphics &zg, float) { paintFace(zg); });
}

/* the section zoom's sections: the boxes, each with its name on its top (or bottom) seam */
std::vector<szoom::Section> Panel::zoomSections() const
{
    std::vector<szoom::Section> v;
    auto hf = Fonts::get().heading(13.0f);
    for (auto &b : boxes)
        if (b.title.isNotEmpty()) {
            float tw = juce::GlyphArrangement::getStringWidth(hf, b.title) + 18.0f;
            float y = b.bottomTitle ? b.r.getBottom() : b.r.getY();
            v.push_back({b.r, {b.r.getCentreX() - tw * 0.5f, y - 9.0f, tw + 14.0f, 18.0f}});
        }
    return v;
}

void Panel::timerCallback()
{
    if (int p = watch.poll(proc); p >= 0 && p < UD_NPARAM) touched(p);
    blinkPhase++;
    for (auto *c : controls) if (c->changed()) c->repaint();
    for (auto *b : buttons) if (b->looksNew()) b->repaint();
    for (auto &o : owned)
        if (auto *l = dynamic_cast<Led *>(o.get())) {
            float v = juce::jlimit(0.0f, 1.0f, l->level());
            if (std::abs(v - l->shown) > 0.02f) { l->shown = v; l->repaint(); }
        }
    if (auto now = display.shows(); now != display.shown) { display.shown = now; display.repaint(); }
}

/* ----------------------------------------------------------------------------------- editor --- */
UdEditor::UdEditor(UdProcessor &p) : AudioProcessorEditor(&p), proc(p), panel(p)
{
    /* the size: the project's (or, in a new instance, the last one used); read before the limits, which resize the
       editor on their own and would otherwise overwrite it with their minimum */
    const float s = juce::jlimit(0.4f, 1.5f, proc.uiScale.load());
    addAndMakeVisible(panel);
    zoom.setSections(panel.zoomSections());   /* (the section zoom: a click on a box's name) */
    setResizable(true, true);
    getConstrainer()->setFixedAspectRatio((double)ud_ui::Panel::W / ud_ui::Panel::H);
    setResizeLimits(ud_ui::Panel::W * 2 / 5, ud_ui::Panel::H * 2 / 5, ud_ui::Panel::W * 3 / 2, ud_ui::Panel::H * 3 / 2);
    ready = true;
    setSize((int)std::lround(ud_ui::Panel::W * s), (int)std::lround(ud_ui::Panel::H * s));
    help.withManual(kManual, juce::String::fromUTF8("HERRIN"));
    addAndMakeVisible(help);
    help.place(0.35f, 0.036f, 0.013f);   /* (right of PHONE) */
    swtd::fitToScreen(*this);   /* never larger than the screen it opens on */
    tips.setFinder([this](juce::Component &c, juce::Point<int> pt) -> swtd::Found {
        juce::ignoreUnused(c, pt);
        swtd::Found f;
        if (auto *k = dynamic_cast<ud_ui::Control *>(&c)) { int i = k->index(); if (i >= 0 && i < (int)proc.getParameters().size()) f.param = proc.param(i); f.label = k->label; }
        return f;
    });
    if (welcome::pending("HERRIN")) {
        welcome::Card::Info wi;
        wi.plugin = "HERRIN";
        wi.title = "HERRIN";
        wi.glow = juce::Colour(0xff2fe3ff);
        for (int i = 1; i < UD_NPRESETS && i <= 3; i++)
            { juce::String n(UD_PRESETS[i].name); wi.signature.add(n.startsWith("SIG ") ? n.substring(4) : n); }
        welcomeCard = std::make_unique<welcome::Card>(wi);
        welcomeCard->onClose = [sp = juce::Component::SafePointer<UdEditor>(this)] {
            if (sp != nullptr)
                sp->welcomeCard.reset();
        };
        addAndMakeVisible(*welcomeCard);
        welcomeCard->setBounds(getLocalBounds());
    }
}

UdEditor::~UdEditor() { UdProcessor::rememberScale(proc.uiScale.load()); }

void UdEditor::resized()
{
    if (welcomeCard != nullptr)
        welcomeCard->setBounds(getLocalBounds());
    help.place(0.35f, 0.036f, 0.013f);   /* (right of PHONE) */
    float s = (float)getWidth() / (float)ud_ui::Panel::W;
    zoom.resized();                          /* (the panel's scale, or the zoomed box's) */
    if (ready) proc.uiScale.store(s);
}
