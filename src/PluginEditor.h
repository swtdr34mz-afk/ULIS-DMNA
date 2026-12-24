/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (ULIS-DMNA) */
/* HERRIN's panel: the sound's way from left to right along the top (OSC, MOD, INPUT, VCF, MIXER), below it the desk
 * one plays from (the VFD, its encoders A..D, the pages, the red module buttons, the banks, the tempo), LFO 1, ENV 1 and
 * ENV 2 on faders, and PLAY (the play modes, MANUAL, HOLD, the arpeggiator). One set of controls for both modules: the red buttons choose which one
 * they play with. All of it in black leather with red saddle stitching. Drawn at 2000 x 1000, scaled to the window. */
#pragma once
#include "TipsText.h"
#include "ManualText.h"
#include <atomic>
#include <thread>
#include "PluginProcessor.h"
#include "SectionZoom.h"
#include "SwtdWelcome.h"
#include "../common/SwtdToggle.h"
#include "../common/SwtdPicture.h"

juce::String udValueText(int i, float v);

namespace ud_ui {

struct Fonts {
    juce::Typeface::Ptr semi, bold, mono;
    static Fonts &get();
    static void release();
    juce::Font label(float h) const;
    juce::Font heading(float h) const;
    juce::Font vfd(float h) const;
};

/* what all the windows share: the fonts, the hide and the panel's face. Held by the plugin as well, so they are
 * drawn once (the hide on a background thread as soon as the plugin is loaded) and kept while it is loaded:
 * opening the window again costs nothing */
struct UiResources {
    UiResources();
    ~UiResources();
    static const juce::Image &leather();     /* (waits for the background thread if it is still at work) */
    static juce::Image &face();              /* (empty until the first window draws it) */
private:
    std::thread warm;
    std::atomic<bool> stop{ false };
};

class Panel;

/* a control on the panel: the parameter it moves is found when it is used (the module the red buttons chose, and
 * with SHIFT its second function) */
class Control : public juce::Component
{
public:
    Control(Panel &p, std::function<int()> target, juce::String label);
    int index() const { return target(); }
    float value() const;
    void setValue(float v);
    void begin();
    void end();
    bool changed();
    juce::String label;
    std::function<int()> target;
protected:
    bool hostMenu(const juce::MouseEvent &e);
    bool menuClick = false;
    Panel &panel;
    float drawn = -100.0f;
    int drawnIndex = -1;
};

class Knob : public Control
{
public:
    Knob(Panel &p, std::function<int()> t, juce::String label, float diameter);
    void paint(juce::Graphics &) override;
    void mouseDown(const juce::MouseEvent &) override;
    void mouseDrag(const juce::MouseEvent &) override;
    void mouseUp(const juce::MouseEvent &) override;
    void mouseDoubleClick(const juce::MouseEvent &) override;
    void mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &) override;
    float diameter;
    bool rotary = false;                     /* a waveform selector: steps */
    std::function<void()> onClick;           /* (PLAY MODE: a click switches the module) */
private:
    float startV = 0;
    bool dragged = false;
};

/* an endless encoder (A..D): it turns, the display says what it moves */
class Encoder : public juce::Component
{
public:
    Encoder(Panel &p, int which, float diameter);
    void paint(juce::Graphics &) override;
    void mouseDown(const juce::MouseEvent &) override;
    void mouseDrag(const juce::MouseEvent &) override;
    void mouseUp(const juce::MouseEvent &) override;
    void mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &) override;
    float diameter, angle = 0.0f;
private:
    Panel &panel;
    int which;
    float lastY = 0, acc = 0;
    bool dragged = false;
};

class Fader : public Control
{
public:
    Fader(Panel &p, std::function<int()> t, juce::String label);
    void paint(juce::Graphics &) override;
    void mouseDown(const juce::MouseEvent &) override;
    void mouseDrag(const juce::MouseEvent &) override;
    void mouseUp(const juce::MouseEvent &) override;
    void mouseDoubleClick(const juce::MouseEvent &) override;
    void mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &) override;
    juce::Rectangle<float> track() const;
private:
    float startV = 0;
    juce::uint32 variant;
};

/* a bat toggle in its well: 2 or 3 positions, across or up-down */
class Toggle : public Control
{
public:
    Toggle(Panel &p, std::function<int()> t, int positions, bool vertical);
    void paint(juce::Graphics &) override;
    void mouseDown(const juce::MouseEvent &) override;
    void mouseDrag(const juce::MouseEvent &) override;
    void mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &) override;
    int positions;
    bool vertical;
    std::function<int(int)> map;             /* position -> value (a toggle over part of a choice) */
    std::function<int(int)> unmap;
private:
    static constexpr float SIZE = 1.15f;
    bool hitTest(int x, int y) override;
    juce::Rectangle<int> hitBox() const;     /* (where a click counts: the switch without its shadow) */
    juce::SharedResourcePointer<swtd::ToggleSheet> sheet;
    int current() const;
    void throwTo(int pos);
    int dragFrom = -1;                       /* (the position when the press began; -1: no drag) */
};

/* a rubber button: a switch, or an action; its LED (or, the red ones, its own light) */
class Button : public Control
{
public:
    enum Style { GREY, RED, WIDE };
    Button(Panel &p, Style s, juce::String label);
    std::function<void()> onPress;
    std::function<bool()> lit;
    std::function<float()> ledLevel;
    void paint(juce::Graphics &) override;
    void mouseDown(const juce::MouseEvent &) override;
    void mouseUp(const juce::MouseEvent &) override;
    Style style;
    bool hasLed = true, down = false;
    juce::String capText;                    /* printed on the cap (1..8) */
    /* whether it would look different from the last time asked (its lamp in 40 steps) */
    bool looksNew() { const int k = (lit && lit() ? 1000 : 0) + (ledLevel ? (int)std::lround(ledLevel() * 40.0f) : 0); const bool n = k != look; look = k; return n; }
    int look = -1;
};

class Display : public juce::Component
{
public:
    explicit Display(Panel &p) : panel(p) {}
    void paint(juce::Graphics &) override;
    void mouseDown(const juce::MouseEvent &) override;   /* a right-click (or a click on the name): every preset */
    void mouseMove(const juce::MouseEvent &) override;
    juce::String shows() const;              /* everything it shows, as one text: painted again only when that changed */
    juce::String shown;
private:
    Panel &panel;
};

/* the display's menus: each page names what encoders B, C and D move */
struct Slot {
    enum Kind { NONE, MODULE, GLOBAL, PROGRAM, VCFTYPE } kind = NONE;
    int id = 0;
};
struct Page { juce::String title; Slot b, c, d; };

class Panel : public juce::Component, private juce::Timer
{
public:
    std::unique_ptr<juce::Component> phone;   /* PHONE: the phone remote's QR code */
    explicit Panel(UdProcessor &p);
    ~Panel() override;
    void paint(juce::Graphics &) override;
    void touched(int index);
    swtd::ParamWatch watch;  /* (controller and automation moves show in the display too) */
    UdProcessor &proc;
    int sel() const { return (int)std::lround(proc.value(P_SELECT)); }
    int mp(int p) const { return PP(sel(), p); }
    bool shift = false;
    int menu = 0, page[5] = { 0, 0, 0, 0, 0 };
    std::vector<Page> pages(int menu) const;
    int slotParam(const Slot &s) const;       /* the parameter a slot moves now (-1: none) */
    void encoder(int which, int steps, float fine);
    void stepPreset(int d);                   /* PREV / NEXT */
    void presetMenu();
    void saveDialog();                        /* every preset in a menu, by bank */
    int lastTouched = -1;
    juce::uint32 touchedAt = 0, blinkPhase = 0;
    juce::Colour red{ 0xffff2a1e }, vfd{ 0xff5ff6d6 }, print{ 0xffe9e6df };
    std::vector<double> taps;
    static constexpr int W = 2000, H = 1000;
    szoom::Sharp sharp;                      /* (the section zoom: the shown section drawn sharp) */
    std::vector<szoom::Section> zoomSections() const;
private:
    void timerCallback() override;
    std::vector<std::unique_ptr<juce::Component>> owned;
    std::vector<Control *> controls;
    std::vector<Knob *> knobs;
    std::vector<Encoder *> encoders;
    std::vector<Fader *> faders;
    std::vector<Button *> buttons;
    struct Box { juce::String title; juce::Rectangle<float> r; bool bottomTitle = false; };
    std::vector<Box> boxes;
    struct Text { juce::Point<float> at; juce::String s; float size; int just; };
    std::vector<Text> texts;
    Display display{ *this };
    juce::Image tag;
    Knob *knob(std::function<int()> t, const char *label, float x, float y, float d, const char *lo = "", const char *hi = "");
    Fader *fader(std::function<int()> t, const char *label, float x, float y, const char *alt = "");
    Toggle *toggle(std::function<int()> t, float x, float y, int n, bool vertical, std::vector<juce::String> names);
    Button *button(Button::Style s, const char *label, float x, float y, float w, float h, std::function<void()> f);
    void text(float x, float y, juce::String s, float size = 10.5f, int just = 0) { texts.push_back({ { x, y }, s, size, just }); }
    void build();
    void paintFace(juce::Graphics &);
    void paintKnobBody(juce::Graphics &, Knob &);
    std::vector<std::pair<Knob *, std::vector<juce::String>>> rotaryIcons;
    struct KnobScale { Knob *k; juce::String lo, hi; };
    std::vector<KnobScale> scales;
    juce::String alts[64];
};

} // namespace ud_ui

class UdEditor : public juce::AudioProcessorEditor
{
public:
    explicit UdEditor(UdProcessor &);
    ~UdEditor() override;
    void resized() override;
    void paint(juce::Graphics &g) override { g.fillAll(juce::Colour(0xff070606)); }
    ud_ui::Panel &getPanel() { return panel; }
private:
    UdProcessor &proc;
    juce::SharedResourcePointer<ud_ui::UiResources> resources;
    ud_ui::Panel panel;
    szoom::Driver zoom{*this, panel, (float)ud_ui::Panel::W, (float)ud_ui::Panel::H, panel.red, panel.print, &panel.sharp};   /* (the section zoom) */
    bool ready = false;
    /* tooltips (the control under the mouse: its name and the manual's line) and the ? button (SwtdHelp.h) */
    swtd::Tips tips { this, "ulis-dmna", kTips };
    swtd::ValueEntry values { this, tips };     /* Cmd/Ctrl-click a control: type its value */
    swtd::HelpButton help { "ulis-dmna" };
    std::unique_ptr<welcome::Card> welcomeCard;   /* the first start of a new player (SwtdWelcome.h) */
    swtd::SoftWindow softWindow{*this};          /* Windows: drawn in software (SwtdPicture.h) */
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(UdEditor)
};
