/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (UNFASSBAR M) */
/* UNFASSBAR M's face: the desktop synth as it stands (2600 x 1240 units, scaled to the window), in its blue metal:
 * the sound section (the big encoder, STORE, COMPARE, FADERS), the display with its eight mode keys above it and its
 * four encoders under it, the two wavetable oscillators (each with its double knob: the black ring the wavetable,
 * the red dial the start wave), the LFOs; under them the mixer, the analogue filter, the envelopes (SELECT chooses
 * what the two rows of four knobs reach: the VCF and VCA ADSRs, the WAVE envelope's points 1-4 or 5-8, the FREE
 * envelope), the VCA with glide and the master volume, the arpeggiator.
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

void releasePanelImages();
struct UiResources { UiResources() = default; ~UiResources(); };

class Shell;

/* the display's sections (the mode keys), the graphics a page shows */
enum Sect { S_NONE, S_ARP, S_LFO, S_ENV, S_OSC, S_WAVE, S_MIX, S_VCF, S_VCA, NSECT };
enum Graph { G_NONE, G_WAVE1, G_WAVE2, G_ENV_VCF, G_ENV_VCA, G_ENV_WAVE, G_ENV_FREE, G_LFO1, G_LFO2, G_VCF, G_ARP, G_MIX };
struct Page { juce::String title; int p[4]; Graph graph; };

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

/* a knob: black (0), the wavetable knob's black ring (1, its hole for the red dial), the red dial (2) */
class Knob : public Control
{
public:
    Knob(Shell &s, std::function<int()> t, juce::String label, float d, int style = 0);
    void paint(juce::Graphics &) override;
    void mouseDown(const juce::MouseEvent &) override;
    void mouseDrag(const juce::MouseEvent &) override;
    void mouseUp(const juce::MouseEvent &) override;
    void mouseDoubleClick(const juce::MouseEvent &) override;
    void mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &) override;
    bool hitTest(int x, int y) override;
    float diameter, hole = 0, lift = 0;   /* (lift: the red dial stands on the ring) */
    int style;
private:
    float startV = 0;
    juce::uint32 seed;
};

/* an encoder: endless, it steps */
class Encoder : public juce::Component
{
public:
    Encoder(Shell &s, float d, std::function<void(int, bool)> step) : shell(s), diameter(d), onStep(std::move(step)) {}
    void paint(juce::Graphics &) override;
    void mouseDown(const juce::MouseEvent &) override;
    void mouseDrag(const juce::MouseEvent &) override;
    void mouseUp(const juce::MouseEvent &) override { grip.letGo(); }
    void mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &) override;
    bool hitTest(int x, int y) override { return getLocalBounds().getCentre().getDistanceFrom({ x, y }) < (int)(diameter * 0.5f) + 8; }
    float angle = 0.4f;
    std::function<int()> param;              /* (the parameter it edits now: for the host's menu on a right-click) */
private:
    Shell &shell;
    float diameter, acc = 0, lastY = 0;
    swtd::Grip grip;
    std::function<void(int, bool)> onStep;
    void step(int d, bool fine);
};

/* a key with its LED above it */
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
    juce::String name;
    bool down = false, ledLeft = false, ledOnly = false;   /* (ledOnly: just the LED, no key) */
    juce::Colour ledColour{ 0xffff3020 };
    float shown = -1;
    juce::uint32 seed;
    static constexpr float KW = 46.0f, KH = 30.0f;
};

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
    void renderFaceNow(float scale);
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
    static constexpr float W = 2600.0f, H = 1240.0f;
private:
    Shell &shell;
    std::vector<std::unique_ptr<juce::Component>> owned;
    struct Text { juce::Point<float> at; juce::String s; float size; int just; juce::Colour c; int font; float kern; };
    std::vector<Text> texts;
    struct Frame { juce::Rectangle<float> r; int kind; };    /* 0: a section, 1: the display's window, 2: a printed box */
    std::vector<Frame> frames;
    struct Scale { juce::Point<float> c; float r; int steps; bool centre; };
    std::vector<Scale> scales;
    struct Section { juce::Rectangle<float> r, title; juce::String name; };
    std::vector<Section> sections;
    juce::Image face, tag;
    float faceScale = 0;
    std::thread upgrader;
    std::atomic<bool> abortUpgrade{ false };
    std::atomic<juce::Image *> upgraded{ nullptr };
    float upgradedScale = 0;
    void takeUpgrade();
    bool upgrading = false;
    Knob *knob(std::function<int()> t, const juce::String &label, float x, float y, float d, int steps = 11, bool centre = false);
    void dual(int osc, float x, float y);
    Button *button(const juce::String &name, float x, float y, const juce::String &label, std::function<void()> press,
                   std::function<float()> lit);
    Encoder *encoder(float x, float y, float d, std::function<void(int, bool)> step);
    void text(float x, float y, juce::String s, float size, juce::Colour c, int just = 1, int font = 0, float kern = 0.02f)
    { texts.push_back({ { x, y }, std::move(s), size, just, c, font, kern }); }
    void section(juce::Rectangle<float> r, const juce::String &name);
    void build();
    void composeFace(float s);
    void startUpgrade(float s);
    void paintFace(juce::Graphics &, const juce::Image &coat, juce::Rectangle<float> coatArea);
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
    juce::Rectangle<float> track() const { return { (float)getWidth() * 0.5f - 2.5f, 16.0f, 5.0f, (float)getHeight() - 32.0f }; }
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
    Display display;
    Button back;                             /* PANEL: the panel again */
private:
    Shell &shell;
    float w = 0, h = 0;
    juce::Rectangle<float> head;
    std::vector<std::unique_ptr<Control>> ctrls;
    struct Band { juce::Rectangle<float> r; juce::String title; };
    std::vector<Band> bands;
    struct Label { juce::Point<float> at; juce::String s; };
    std::vector<Label> labels;
    std::vector<juce::Rectangle<float>> slots;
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
    szoom::Driver zoom{ *this, panel, PanelView::W, PanelView::H, juce::Colour(0xffe8392a), juce::Colour(0xff1d4a80), &panel.sharp };
    std::unique_ptr<juce::TextEditor> nameEntry;
private:
    void timerCallback() override;
};

} // namespace um_ui

class UmEditor : public juce::AudioProcessorEditor
{
public:
    explicit UmEditor(UmProcessor &);
    ~UmEditor() override;
    void placeHelp();
    void resized() override;
    void paint(juce::Graphics &g) override { g.fillAll(juce::Colour(0xff0b0b0d)); }
    um_ui::Shell &getShell() { return shell; }
    void fitLayout();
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
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(UmEditor)
};
