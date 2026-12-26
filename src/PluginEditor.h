/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (UNFASSBAR M) */
/* UNFASSBAR M's face: the desktop synth as it stands (2100 x 1320 units, scaled to the window): blue powder-coated
 * steel, its sections printed on in dark ink with thick white frames - the two wavetable oscillators on the left (each
 * with its double knob: the black ring the wavetable, the red cap the start wave), the mixer and the arpeggiator beside
 * them, the display with its eight mode keys over it and its four silver encoders under it, the sound section on the
 * right; the filter (the big silver cutoff), the VCA, glide and the output under the display; the LFOs and the envelopes
 * along the bottom (SELECT chooses what the eight knobs reach: the table printed over them says it). The knobs, keys and
 * LEDs are 3D models rendered under one lamp (tools/parts, res/parts).
 *
 * It works the hardware's way: a mode key puts its section's pages in the display (again: the next page), the PAGE
 * encoder steps through them, the four encoders edit the four values shown. Every knob: drag (Shift: fine),
 * double-click (its default), the wheel; right-click: the host's own menu for it (MIDI learn, automation). A section's
 * name: click it (a magnifier shows under the mouse), it comes up as large as the window allows, sharp; the X, ESC, a
 * click beside it or on its name again: back. FADERS swaps the panel for a fader page with every parameter at once. */
#pragma once
#include "TipsText.h"
#include "ManualText.h"
#include "PluginProcessor.h"
#include "SectionZoom.h"
#include "SwtdWelcome.h"
#include <thread>
#include <atomic>
#include <functional>
#include "../common/SwtdGrip.h"

juce::String umValueText(int i, float v);

namespace um_ui {

struct Fonts {
    juce::Typeface::Ptr label, title, ui, mono;
    static Fonts &get();
    static void release();
    juce::Font print(float h) const;       /* the panel's print */
    juce::Font heading(float h) const;     /* the sections' names */
    juce::Font text(float h) const;        /* the display, the popups */
};

struct UiResources { UiResources() = default; ~UiResources(); };

class Shell;

/* the display's sections (the mode keys), the graphics a page shows */
enum Sect { S_NONE, S_ARP, S_LFO, S_ENV, S_OSC, S_WAVE, S_MIX, S_VCF, S_VCA, NSECT };
enum Graph { G_NONE, G_WAVE1, G_WAVE2, G_ENV_VCF, G_ENV_VCA, G_ENV_WAVE, G_ENV_FREE, G_LFO1, G_LFO2, G_VCF, G_ARP, G_VOICES, G_MIX };
struct Page { juce::String title; int p[4]; Graph graph; };
/* the LFOs' ASSIGN pages: four places an LFO can move, each a stand-in for a source, a control and an amount */
enum { AS_PITCH, AS_WAVE, AS_CUTOFF, AS_PAN, NASSIGN };
static constexpr int assignId(int lfo, int dest) { return -100 - lfo * NASSIGN - dest; }
static constexpr bool isAssign(int p) { return p <= -100 && p > -100 - 2 * NASSIGN; }

/* a control: the parameter it moves is asked for when it is used (SELECT chooses it for the envelopes' knobs) */
class Control : public juce::Component
{
public:
    Control(Shell &s, std::function<int()> target, juce::String label);
    int index() const { return target(); }
    float value() const;
    float norm() const;
    void setValue(float v);
    void setNorm(float f);
    void begin();
    void end();
    bool changed();
    void resetToDefault();
    juce::String label;
    std::function<int()> target;
protected:
    bool hostMenu(const juce::MouseEvent &e);
    bool menuClick = false;
    Shell &shell;
    float drawn = -1000.0f;
    int drawnIndex = -2;
};

/* what a knob is made of: big and small black caps, the small silver ones, the big silver cutoff, the wavetable's black
   ring, the red cap in it. Its body is in the panel's photograph (it stands still under the lamp, seen from above); the
   knob draws its line, which turns. */
enum KnobKind { KN_BIG, KN_SMALL, KN_SILVER, KN_CUTOFF, KN_RING, KN_RED, NKINDS };
constexpr float KNOB_R[NKINDS] = { 48, 33, 33, 68, 76, 49 };
/* one thing of the 3D scene, as the plugin lays it out (for tools/parts/render_panel.py) */
struct Bake { juce::String type; juce::Rectangle<float> r; };
juce::String bakeText(int w, int h, const std::vector<Bake> &parts);
class Knob : public Control
{
public:
    Knob(Shell &s, std::function<int()> t, juce::String label, KnobKind k);
    void paint(juce::Graphics &) override;
    void mouseDown(const juce::MouseEvent &) override;
    void mouseDrag(const juce::MouseEvent &) override;
    void mouseUp(const juce::MouseEvent &) override;
    void mouseDoubleClick(const juce::MouseEvent &) override;
    void mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &) override;
    bool hitTest(int x, int y) override;
    float R() const { return KNOB_R[kind]; }
    juce::Point<float> centre() const { return getBounds().toFloat().getCentre(); }   /* (its top's middle) */
    KnobKind kind;
    float holeR = 0;                         /* (the ring: the red cap in its middle) */
private:
    float startV = 0;
};

/* the red cap that stands on the wavetable knob's ring (a kind of its own: it lies on another knob on purpose) */
class Dial : public Knob { public: using Knob::Knob; };

/* an encoder: endless, it steps */
class Encoder : public juce::Component
{
public:
    Encoder(Shell &s, KnobKind k, std::function<void(int, bool)> step) : kind(k), shell(s), onStep(std::move(step)) {}
    void paint(juce::Graphics &) override;
    void mouseDown(const juce::MouseEvent &) override;
    void mouseDrag(const juce::MouseEvent &) override;
    void mouseUp(const juce::MouseEvent &) override { grip.letGo(); }
    void mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &) override;
    bool hitTest(int x, int y) override { return getLocalBounds().getCentre().getDistanceFrom({ x, y }) < (int)KNOB_R[kind] + 4; }
    float angle = 0.4f;
    KnobKind kind;
    juce::Point<float> centre() const { return getBounds().toFloat().getCentre(); }
    std::function<int()> param;              /* (the parameter it edits now: for the host's menu on a right-click) */
private:
    Shell &shell;
    float acc = 0, lastY = 0;
    swtd::Grip grip;
    std::function<void(int, bool)> onStep;
    void step(int d, bool fine);
};

/* a key: black silicone, its name cut into it; lit, the light comes through the name and out of the gap round it. Room round it for its glow (KM), a
   click only on the cap */
class Button : public juce::Component
{
public:
    explicit Button(juce::String name) : name(std::move(name)), seed((juce::uint32)this->name.hashCode()) {}
    std::function<void()> onPress;
    std::function<float()> lit;              /* 0..1 */
    std::function<int()> param;              /* for the host's menu on a right-click (-1: none) */
    void paint(juce::Graphics &) override;
    void mouseDown(const juce::MouseEvent &) override;
    void mouseUp(const juce::MouseEvent &) override;
    bool refresh();
    bool hitTest(int x, int y) override;
    juce::Point<float> centre() const { return getBounds().toFloat().getCentre(); }
    juce::String name, legend;
    bool down = false, ledOnly = false;      /* (ledOnly: just the LED, no key) */
    float shown = -1;
    juce::uint32 seed;
    static constexpr float KW = 76.0f, KH = 34.0f, KM = 24.0f, FRAME = 1.8f;   /* (FRAME: the gap round the cap) */
};

/* the name a part's tooltip goes by */
juce::String tipName(const juce::Component &);

/* the display: a graphic screen - the page (its title, a picture of what it edits, its four values over the four
   encoders), or the sound (its name, both oscillators' wavetables with the wave each plays now) */
class Display : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit Display(Shell &s) : shell(s) {}
    void paint(juce::Graphics &) override;
    void mouseDown(const juce::MouseEvent &) override;
    void mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &) override;
    bool refresh();
    bool compact = false;                    /* (the fader page's: the name and the last value only) */
private:
    Shell &shell;
    juce::String state;
    void wavetable(juce::Graphics &, juce::Rectangle<float>, int osc, bool live);
    void envelope(juce::Graphics &, juce::Rectangle<float>, Graph);
    void lfo(juce::Graphics &, juce::Rectangle<float>, int l);
    void filter(juce::Graphics &, juce::Rectangle<float>);
    void arp(juce::Graphics &, juce::Rectangle<float>);
};

/* the panel */
class PanelView : public juce::Component
{
public:
    std::unique_ptr<juce::Component> phone;   /* PHONE: the phone remote's QR code */
    explicit PanelView(Shell &s);
    ~PanelView() override;
    void paint(juce::Graphics &) override;
    void renderFaceNow(float scale) { composeFace(scale); }
    void paintPrint(juce::Graphics &) const;     /* (for the 3D scene: the steel's colours and the print, flat) */
    std::vector<Bake> bakeParts() const;
    std::vector<szoom::Section> zoomSections() const;
    juce::Rectangle<float> sectionArea(const juce::String &name) const;
    /* (for the layout test: every part's box as seen, the sections' frames) */
    std::vector<std::pair<juce::String, juce::Rectangle<float>>> layoutBoxes() const;
    std::vector<std::pair<juce::String, juce::Rectangle<float>>> sectionFrames() const;
    void tick();
    Display display;
    std::vector<Control *> controls;
    std::vector<Button *> buttons;
    std::vector<Encoder *> encoders;
    szoom::Sharp sharp;                      /* (the section zoom: the shown section drawn sharp) */
    static constexpr float W = 2100.0f, H = 1320.0f;
private:
    Shell &shell;
    std::vector<std::unique_ptr<juce::Component>> owned;
    struct Text { juce::Point<float> at; juce::String s; float size; int just; juce::Colour c; int font; float kern; };
    std::vector<Text> texts;
    juce::Rectangle<float> window;           /* the display's bezel */
    struct Rule { juce::Point<float> a, b; };                /* a printed line */
    std::vector<Rule> rules;
    struct Section { juce::Rectangle<float> r, title; juce::String name; bool dark; };
    struct Icon { juce::Point<float> c; bool ring; };
    std::vector<Icon> icons;                 /* (the wavetable knob's two little pictures) */
    std::vector<Section> sections;
    juce::Image face, tag;
    float faceScale = 0, wantScale = 0;
    juce::uint32 wantAt = 0;
    Knob *knob(std::function<int()> t, const juce::String &label, float x, float y, KnobKind k, bool bipolar = false);
    void dual(int osc, float x, float y);
    Button *button(const juce::String &name, float x, float y, const juce::String &legend, std::function<void()> press,
                   std::function<float()> lit);
    Button *led(const juce::String &name, float x, float y, std::function<void()> press, std::function<float()> lit);
    Encoder *encoder(float x, float y, KnobKind k, std::function<void(int, bool)> step);
    juce::Font fontFor(const Text &t) const;
    void text(float x, float y, juce::String s, float size, juce::Colour c, int just = 1, int font = 0, float kern = 0.02f)
    { texts.push_back({ { x, y }, std::move(s), size, just, c, font, kern }); }
    void rule(float x0, float y0, float x1, float y1) { rules.push_back({ { x0, y0 }, { x1, y1 } }); }
    void section(juce::Rectangle<float> r, const juce::String &name, bool dark = true);
    void build();
    void composeFace(float s);
    void paintFace(juce::Graphics &);
};

/* ---------------------------------------------------------------- the fader page (as on JD-NEIN, SCHULTZ) --- */
/* FADERS swaps the panel for it, at the panel's own size (the window does not grow), PANEL swaps back: every
   parameter at once - faders for values, LEDs for a few choices, small windows for long lists */
class PFader : public Control
{
public:
    PFader(Shell &s, std::function<int()> t, juce::String l) : Control(s, std::move(t), std::move(l)) {}
    void paint(juce::Graphics &) override;
    void mouseDown(const juce::MouseEvent &) override;
    void mouseDrag(const juce::MouseEvent &) override;
    void mouseUp(const juce::MouseEvent &) override;
    void mouseDoubleClick(const juce::MouseEvent &) override;
    void mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &) override;
    static constexpr int MX = 22, MY = 34;   /* (room round the column for the cap's shadow: it runs out inside; not clickable) */
    bool hitTest(int x, int y) override { return getLocalBounds().reduced(MX, MY).contains(x, y); }
    juce::Rectangle<float> track() const { return { (float)getWidth() * 0.5f - 2.5f, 16.0f + MY, 5.0f, (float)getHeight() - 32.0f - 2 * MY }; }
    bool bare = false;                       /* (its cap lost long ago: the bare metal stem) */
private:
    float startV = 0;
};

class PLeds : public Control
{
public:
    PLeds(Shell &s, int p, juce::String l, juce::StringArray n) : Control(s, [p] { return p; }, std::move(l)), names(std::move(n)) {}
    void paint(juce::Graphics &) override;
    void mouseDown(const juce::MouseEvent &) override;
    juce::StringArray names;
    static constexpr float ROW = 21.0f;
};

class PSelect : public Control
{
public:
    PSelect(Shell &s, std::function<int()> t, juce::String l) : Control(s, std::move(t), std::move(l)) {}
    void paint(juce::Graphics &) override;
    void mouseDown(const juce::MouseEvent &) override;
    void mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &) override;
};

class Palette : public juce::Component
{
public:
    explicit Palette(Shell &s);
    void layout(float width, float height);
    void paint(juce::Graphics &) override;
    void tick();
    void paintPrint(juce::Graphics &) const;
    std::vector<Bake> bakeParts() const;
    Display display;
    Button back;                             /* PANEL: the panel again */
    static constexpr float W = 2600.0f, H = W * PanelView::H / PanelView::W;   /* (its own units: it holds more) */
private:
    Shell &shell;
    float w = 0, h = 0;
    juce::Rectangle<float> head;
    std::vector<std::unique_ptr<Control>> ctrls;
    struct Band { juce::Rectangle<float> r; juce::String title; };
    std::vector<Band> bands;
    struct Label { juce::Point<float> at; juce::String s; };
    std::vector<Label> labels;
    std::vector<juce::Rectangle<float>> slots, windows;
    juce::Image bg;
    float bgScale = 0;
};

/* the whole window */
class Shell : public juce::Component, private juce::Timer
{
public:
    void refreshZoom();   /* Section zoom on / off (the ?): the sections' tabs shown or not */
    explicit Shell(UmProcessor &p);
    ~Shell() override;
    UmProcessor &proc;
    int layoutW() const { return (int)PanelView::W; }
    int layoutH() const { return (int)PanelView::H; }
    bool paletteOpen() const { return proc.uiPalette.load() == 1; }
    void setPalette(bool open);
    std::function<void()> onLayout;

    /* the envelopes' SELECT: 0 VCF / VCA, 1 WAVE 1-4, 2 WAVE 5-8, 3 FREE */
    int envSel = 0;
    int arpBeforeHold = 0;                   /* (HOLD off: the arp's mode as it was) */
    int envKnob(int row, int k) const;       /* the parameter a knob of the envelope section reaches (row 0 left, 1 right) */

    /* the display */
    Sect sect = S_NONE;
    int page = 0;
    std::vector<Page> pages(Sect s) const;
    const Page *currentPage() const;
    void openSect(Sect s);                   /* a mode key: its first page, or (pressed again) the next */
    void closeSect() { sect = S_NONE; page = 0; }
    void stepPage(int d);
    void encoderStep(int which, int d, bool fine);
    int encoderParam(int which) const;
    void openAssign(int lfo);
    int assignShown() const;                 /* the LFO whose ASSIGN page the display shows, -1: none */
    struct Assigned { int amount = 0; juce::String text, note; };
    Assigned assigned(int id) const;         /* how far this LFO moves that place; text: what the display says */
    void assignStep(int id, int d);
    int lastTouched = -1;
    juce::uint32 touchedAt = 0;
    juce::String message, message2;
    juce::uint32 messageAt = 0;
    void say(const juce::String &m, const juce::String &m2 = {}) { message = m; message2 = m2; messageAt = juce::Time::getMillisecondCounter(); }
    void touched(int index);
    swtd::ParamWatch watch;  /* (controller and automation moves show in the display too) */
    void showHostMenu(int param);
    void choosePatch(juce::Component *near);
    void stepPatch(int d);
    void startWrite();
    juce::String programNumber(int prog) const;

    void resized() override;

    Palette palette;                         /* (made before the panel: under it when a section is zoomed) */
    PanelView panel;
    szoom::Driver zoom{ *this, panel, PanelView::W, PanelView::H, juce::Colour(0xffe8392a), juce::Colour(0xff16254a), &panel.sharp };
    std::unique_ptr<juce::TextEditor> nameEntry;
private:
    void timerCallback() override;
};

} // namespace um_ui

class UmEditor : public juce::AudioProcessorEditor
{
public:
    juce::String tipLine(const juce::String &name) const { return tips.describe(name); }   /* (for the test) */
    explicit UmEditor(UmProcessor &);
    ~UmEditor() override;
    void placeHelp();
    void resized() override;
    void paint(juce::Graphics &g) override { g.fillAll(juce::Colour(0xff0b0b0d)); }
    um_ui::Shell &getShell() { return shell; }
    void fitLayout();
    static constexpr float REF = 2340.0f;       /* the window's width at 100 % (the kept size is a share of this) */
private:
    UmProcessor &proc;
    juce::SharedResourcePointer<um_ui::UiResources> resources;
    um_ui::Shell shell;
    bool ready = false;
    /* tooltips (the control under the mouse: its name and the manual's line) and the ? button (SwtdHelp.h) */
    swtd::Tips tips { this, "unfassbar-m", kTips };
    swtd::ValueEntry values { this, tips };     /* Cmd/Ctrl-click a control: type its value */
    swtd::HelpButton help { "unfassbar-m" };
    std::unique_ptr<welcome::Card> welcomeCard;   /* the first start of a new player (SwtdWelcome.h) */
    swtd::SoftWindow softWindow{*this};          /* Windows: drawn in software (SwtdPicture.h) */
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(UmEditor)
};
