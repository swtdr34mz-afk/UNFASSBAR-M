/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (UNFASSBAR M) */
/* The panel: the desktop synth's top, every section where it stands, in blue powder-coated steel with a metallic
 * flake in it, the print white, the name and WAVETABLE SYNTHESIZER in red. The coat, the print, the frames, the knobs'
 * scales, the screws and the wear are one picture (made again only when the window grows; under a section zoom the
 * section is made again on its own, sharp); the knobs, the keys, the encoders and the display are drawn as they
 * change. The lamp hangs over the top right: its reflection shows in the coat only where the coat is smooth. */
#include "PluginEditor.h"
#include "BinaryData.h"
#include "Art.h"
#include <cmath>
#include <algorithm>
#include <cstdlib>

/* the panel's print, larger than set: readable on a 1080p screen (the window at ~67 %) */
static constexpr float PANEL_PRINT = 1.45f;

using namespace um_ui;
using juce::Colour;

namespace {
constexpr float PI = 3.14159265f;
/* (a trial: the colours can come from the environment - UM_COAT, UM_INK, UM_RED as hex) */
Colour envColour(const char *n, juce::uint32 d) { auto *e = std::getenv(n); return e ? Colour((juce::uint32)std::strtoul(e, nullptr, 16)) : Colour(d); }
const Colour C_COAT = envColour("UM_COAT", 0xff2a5f9e), C_INK = envColour("UM_INK", 0xfff1f3f7), C_INK2 = C_INK.withAlpha(0.75f),
             C_RED = envColour("UM_RED", 0xffe8392a), C_LINE = C_INK.withAlpha(0.78f);
constexpr float KB = 92.0f, KM = 74.0f, KS = 62.0f;   /* the knobs: big, middle, small */
juce::Image *coatImg = nullptr;
float coatScale = 0;
} // namespace

void um_ui::releasePanelImages() { delete coatImg; coatImg = nullptr; coatScale = 0; }

PanelView::PanelView(Shell &s) : display(s), shell(s)
{
    setSize((int)W, (int)H);
    build();
    /* PHONE: the phone remote's QR code, in the header left of the swtdr34mz plaque */
    phone = shell.proc.remote.makeButton(juce::Colour(0xffe2e8f2), juce::Colour(0xff17233a));
    phone->setBounds(2200, 78, 116, 28);
    addAndMakeVisible(*phone);
    tag = juce::ImageCache::getFromMemory(BinaryData::swtdr34mztag_png, BinaryData::swtdr34mztag_pngSize);
}
PanelView::~PanelView()
{
    abortUpgrade.store(true);
    if (upgrader.joinable()) upgrader.join();
    delete upgraded.exchange(nullptr);
}

Knob *PanelView::knob(std::function<int()> t, const juce::String &label, float x, float y, float d, int steps, bool centre)
{
    auto *k = new Knob(shell, std::move(t), label, d);
    owned.emplace_back(k); addAndMakeVisible(k); controls.push_back(k);
    int size = (int)(d + um_art::KNOB3D_PAD);
    k->setBounds((int)std::lround(x - (float)size * 0.5f), (int)std::lround(y - (float)size * 0.5f), size, size);
    scales.push_back({ { x, y }, d * 0.5f + 12.0f, steps, centre });
    if (label.isNotEmpty()) text(x, y + d * 0.5f + 34.0f, label, 19.0f, C_INK);
    return k;
}

/* an oscillator's wavetable knob: the black ring (the wavetable), the red dial in it (the start wave) */
void PanelView::dual(int o, float x, float y)
{
    const float D = 168.0f, d = 94.0f;
    auto *ring = new Knob(shell, [o] { return P_OSC(o, OP_WT); }, "wavetable", D, 1);
    ring->hole = d + 6.0f;
    owned.emplace_back(ring); addAndMakeVisible(ring); controls.push_back(ring);
    int size = (int)(D + um_art::KNOB3D_PAD);
    ring->setBounds((int)std::lround(x - (float)size * 0.5f), (int)std::lround(y - (float)size * 0.5f), size, size);
    auto *dial = new Knob(shell, [o] { return P_OSC(o, OP_WAVE); }, "wave", d, 2);
    dial->lift = um_art::knobLift(D, 1, false);
    owned.emplace_back(dial); addAndMakeVisible(dial); controls.push_back(dial);
    int s2 = (int)(d + um_art::KNOB3D_PAD + 2.0f * dial->lift);
    dial->setBounds((int)std::lround(x - (float)s2 * 0.5f), (int)std::lround(y - (float)s2 * 0.5f), s2, s2);
    scales.push_back({ { x, y }, D * 0.5f + 12.0f, 25, false });
    text(x, y + D * 0.5f + 40.0f, "wavetable", 19.0f, C_INK);
    text(x, y + D * 0.5f + 64.0f, "wave", 19.0f, Colour(0xffff7a68));
}

Button *PanelView::button(const juce::String &name, float x, float y, const juce::String &label, std::function<void()> press,
                          std::function<float()> lit)
{
    auto *b = new Button(name);
    owned.emplace_back(b); addAndMakeVisible(b); buttons.push_back(b);
    b->setBounds((int)std::lround(x - 40), (int)std::lround(y - 38), 80, 76);
    b->onPress = std::move(press);
    b->lit = std::move(lit);
    if (label.isNotEmpty()) text(x, y + 56.0f, label, 18.0f, C_INK);
    return b;
}

Encoder *PanelView::encoder(float x, float y, float d, std::function<void(int, bool)> step)
{
    auto *e = new Encoder(shell, d, std::move(step));
    owned.emplace_back(e); addAndMakeVisible(e); encoders.push_back(e);
    int size = (int)(d + um_art::KNOB3D_PAD);
    e->setBounds((int)std::lround(x - (float)size * 0.5f), (int)std::lround(y - (float)size * 0.5f), size, size);
    return e;
}

void PanelView::section(juce::Rectangle<float> r, const juce::String &name)
{
    frames.push_back({ r, 0 });
    if (name.isNotEmpty()) {
        const float size = 26.0f;
        auto tab = szoom::tabFor(name, Fonts::get().heading(24.0f), r.getX() + 41.0f, r.getY() - 7.0f, 34.0f);
        sections.push_back({ r, tab, name });
    }
}

std::vector<szoom::Section> PanelView::zoomSections() const
{
    std::vector<szoom::Section> v;
    for (auto &x : sections) v.push_back({ x.r, x.title });
    return v;
}

juce::Rectangle<float> PanelView::sectionArea(const juce::String &name) const
{
    for (auto &x : sections) if (x.name.equalsIgnoreCase(name)) return x.r;
    return {};
}

/* ----------------------------------------------------------------------------------- layout --- */
void PanelView::build()
{
    auto &S = shell;
    auto &P = S.proc;
    auto onoff = [&P](int p) { return [&P, p] { return P.value(p) > 0.5f ? 1.0f : 0.0f; }; };
    auto toggle = [&S, &P](int p) { return [&S, &P, p] { P.setValueGesture(p, P.value(p) > 0.5f ? 0.0f : 1.0f); S.touched(p); }; };
    auto blink = [] { return ((juce::Time::getMillisecondCounter() / 300) & 1) ? 1.0f : 0.45f; };

    /* ---------------------------------------------------------------- the top: the name */
    text(66, 118, "///", 100.0f, C_RED, 0, 2, -0.02f);   /* our own mark (the SWTDR34MZ tag), no maker's model letter */
    text(178, 76, "U N F A S S B A R", 30.0f, C_INK, 0, 1, 0.0f);
    text(178, 110, "w a v e t a b l e   s y n t h e s i z e r", 19.0f, C_INK, 0, 0, 0.0f);

    /* ---------------------------------------------------------------- the sound */
    section({ 50, 160, 250, 470 }, "SOUND");
    encoder(175, 300, 118, [&S](int d, bool) { S.stepPatch(d); });
    text(175, 410, "sound", 19.0f, C_INK);
    button("store", 112, 462, "store", [&S] { S.startWrite(); }, [] { return 0.0f; });
    button("compare", 238, 462, "compare", [&S, &P] { P.toggleCompare(); S.lastTouched = -1; }, [&P] { return P.comparing ? 1.0f : 0.0f; });
    button("faders", 112, 552, {}, [&S] { S.setPalette(true); }, [] { return 0.0f; });
    text(112, 607, "faders", 18.0f, C_INK);
    button("panic", 238, 552, {}, [&P, &S] { P.panicRequest.store(1); S.say("All notes off", {}); }, [] { return 0.0f; });
    text(238, 607, "panic", 18.0f, C_INK);

    /* ---------------------------------------------------------------- the display, the mode keys, its encoders */
    section({ 300, 160, 900, 470 }, "DISPLAY");
    {
        const char *names[8] = { "arp", "lfo", "env", "osc", "wave", "mix", "vcf", "vca" };
        const Sect ss[8] = { S_ARP, S_LFO, S_ENV, S_OSC, S_WAVE, S_MIX, S_VCF, S_VCA };
        for (int k = 0; k < 8; k++) {
            /* (the row flush with the display's window on the right: the last key's collar ends where the bezel does) */
            const float right = 330.0f + 740.0f - Button::KW * 0.5f - 3.0f;
            float x = right - (float)(7 - k) * 77.0f;
            Sect s = ss[k];
            auto *b = button(juce::String("mode ") + names[k], x, 220, {}, [&S, s] { S.openSect(s); }, [&S, s] { return S.sect == s ? 1.0f : 0.0f; });
            b->ledColour = Colour(0xfff4f6ff);
            text(x, 188, names[k], 17.0f, C_INK);
        }
    }
    addAndMakeVisible(display);
    display.setBounds(340, 282, 720, 258);
    frames.push_back({ { 330, 272, 740, 278 }, 1 });
    for (int k = 0; k < 4; k++) {
        auto *e = encoder(430.0f + (float)k * 180.0f, 586, 54, [&S, k](int d, bool fine) { S.encoderStep(k, d, fine); });
        e->param = [&S, k] { return S.encoderParam(k); };
    }
    encoder(1132, 330, 72, [&S](int d, bool) { S.stepPage(d); });
    text(1132, 410, "page", 19.0f, C_INK);
    button("exit", 1132, 486, "exit", [&S] { S.closeSect(); S.lastTouched = -1; }, [] { return 0.0f; });

    /* ---------------------------------------------------------------- the oscillators */
    for (int o = 0; o < 2; o++) {
        float x0 = 1200.0f + (float)o * 470.0f;
        section({ x0, 160, 470, 470 }, "OSCILLATOR " + juce::String(o + 1));
        dual(o, x0 + 150, 330);
        knob([o] { return P_OSC(o, OP_OCT); }, "octave", x0 + 305, 262, KS, 7, true);
        knob([o] { return P_OSC(o, OP_SEMI); }, "semitone", x0 + 405, 262, KS, 11, true);
        knob([o] { return P_OSC(o, OP_DETUNE); }, "detune", x0 + 305, 420, KS, 11, true);
        knob([o] { return P_OSC(o, OP_ENVAMT); }, "env amt", x0 + 405, 420, KS, 11, true);
        if (o == 0) {
            auto *b = button("osc mode", x0 + 360, 536, {}, [&S, &P] {
                P.setValueGesture(P_OSCMODE, P.value(P_OSCMODE) > 0.5f ? 0.0f : 1.0f); S.touched(P_OSCMODE);
            }, [&P] { return P.value(P_OSCMODE) > 0.5f ? 1.0f : 0.0f; });
            b->param = [] { return P_OSCMODE; };
            text(x0 + 360, 592, "modern", 17.0f, C_INK);
        } else {
            auto *b = button("sync", x0 + 360, 536, {}, toggle(P_SYNC), [&P] {
                return P.value(P_SYNC) > 0.5f ? ((int)P.value(P_OSCMODE) == MODE_MODERN ? 1.0f : 0.3f) : 0.0f; });
            b->param = [] { return P_SYNC; };
            text(x0 + 360, 592, "sync", 17.0f, C_INK);
        }
    }

    /* ---------------------------------------------------------------- the LFOs */
    section({ 2140, 160, 410, 470 }, "LFO");
    for (int l = 0; l < 2; l++) {
        float y = 280.0f + (float)l * 200.0f;
        text(2180, y - 10, juce::String(l + 1), 26.0f, C_INK, 0, 1);
        knob([l] { return P_LFO(l, 0); }, "rate", 2290, y, KM);
        knob([l] { return P_LFO(l, 1); }, "shape", 2450, y, KM, 5);
    }

    /* ---------------------------------------------------------------- the mixer */
    section({ 50, 680, 420, 510 }, "MIX");
    knob([] { return P_MIX_O1; }, "osc 1", 160, 820, KM);
    knob([] { return P_MIX_O2; }, "osc 2", 360, 820, KM);
    knob([] { return P_MIX_NOISE; }, "noise", 160, 1040, KM);
    knob([] { return P_MIX_RING; }, "ring mod", 360, 1040, KM);

    /* ---------------------------------------------------------------- the filter */
    section({ 470, 680, 560, 510 }, "ANALOG FILTER");
    knob([] { return P_CUTOFF; }, "cutoff", 640, 900, 150.0f);
    knob([] { return P_RES; }, "resonance", 850, 820, KM);
    knob([] { return P_F_ENVAMT; }, "env amt", 960, 820, KS, 11, true);
    knob([] { return P_F_VELO; }, "velocity", 850, 1040, KS, 11, true);
    knob([] { return P_F_KEY; }, "keytrack", 960, 1040, KS, 11, true);

    /* ---------------------------------------------------------------- the envelopes */
    section({ 1030, 680, 850, 510 }, "ENVELOPES");
    {
        button("env select", 1110, 800, "select", [&S] { S.envSel = (S.envSel + 1) % 4; }, [] { return 0.0f; });
        /* its four LEDs (a click on one picks it too) */
        const char *leds[4] = { "vcf / vca", "wave 1-4", "wave 5-8", "free" };
        for (int k = 0; k < 4; k++) {
            float x = 1240.0f + (float)k * 140.0f;
            auto *b = button(juce::String("env led ") + leds[k], x, 800, {}, [&S, k] { S.envSel = k; }, [&S, k] { return S.envSel == k ? 1.0f : 0.0f; });
            b->ledOnly = true;
            text(x, 832, leds[k], 18.0f, C_INK);
        }
        text(1270, 902, "vcf  /  time", 17.0f, C_INK2);
        text(1650, 902, "vca  /  level", 17.0f, C_INK2);
        const char *al[4] = { "attack", "decay", "sustain", "release" };
        for (int row = 0; row < 2; row++)
            for (int k = 0; k < 4; k++) {
                float x = (row == 0 ? 1100.0f : 1480.0f) + (float)k * 92.0f;
                knob([&S, row, k] { return S.envKnob(row, k); }, al[k], x, 1010, KS);
                text(x, 1092, juce::String(k + 1) + " | " + juce::String(k + 5), 15.0f, C_INK2);
            }
    }

    /* ---------------------------------------------------------------- the VCA, glide, master volume */
    section({ 1880, 680, 420, 510 }, "VCA");
    knob([] { return P_A_ENVAMT; }, "env amt", 1960, 820, KS);
    knob([] { return P_A_VELO; }, "velocity", 2070, 820, KS, 11, true);
    knob([] { return P_VOLUME; }, "master", 2210, 860, KB);
    {
        auto *b = button("glide", 1960, 1030, "glide", toggle(P_GLIDE), onoff(P_GLIDE));
        b->param = [] { return P_GLIDE; };
    }
    knob([] { return P_GLIDE_RATE; }, "glide rate", 2070, 1030, KS);
    knob([] { return P_PAN; }, "pan", 2210, 1050, KS, 11, true);

    /* ---------------------------------------------------------------- the arpeggiator */
    section({ 2300, 680, 250, 510 }, "ARP");
    knob([] { return P_AR_BPM; }, "speed", 2370, 820, KS);
    knob([] { return P_AR_PATTERN; }, "pattern", 2484, 820, KS, 17);
    {
        auto *b = button("arp play", 2370, 1030, "play", [&S, &P] {
            int m = (int)P.value(P_AR_MODE);
            P.setValueGesture(P_AR_MODE, m == AM_OFF ? (float)AM_NORMAL : (float)AM_OFF); S.touched(P_AR_MODE);
        }, [&P, blink] { int m = (int)P.value(P_AR_MODE); return m == AM_OFF ? 0.0f : (P.arpStep.load() >= 0 ? blink() : 1.0f); });
        b->param = [] { return P_AR_MODE; };
        auto *h = button("arp hold", 2484, 1030, "hold", [&S, &P] {
            int m = (int)P.value(P_AR_MODE);
            P.setValueGesture(P_AR_MODE, m == AM_HOLD ? (float)AM_NORMAL : (float)AM_HOLD); S.touched(P_AR_MODE);
        }, [&P] { return (int)P.value(P_AR_MODE) == AM_HOLD ? 1.0f : 0.0f; });
        h->param = [] { return P_AR_MODE; };
    }
}

/* --------------------------------------------------------------------------------- the face --- */
static juce::Image makeCoat(float s, const std::atomic<bool> *abort, juce::Rectangle<float> part = {})
{
    /* where hands go: the cutoff, the wavetable knobs, the sound encoder, the display's encoders - a little polish
       there, fingerprints beside them (never on a knob: the knobs are drawn over the coat) */
    std::vector<juce::Rectangle<float>> wear = { { 560, 800, 180, 200 }, { 1260, 240, 200, 200 }, { 110, 230, 140, 140 }, { 380, 570, 640, 60 },
                                                 { 1720, 240, 200, 200 } };
    std::vector<um_art::Print> prints = { { { 735, 1000 }, 8.5f, 0.4f, 11 }, { { 1470, 360 }, 8.0f, -0.3f, 12 }, { { 255, 330 }, 8.0f, 1.2f, 13 },
                                          { { 1110, 615 }, 8.5f, 0.1f, 14 }, { { 2300, 930 }, 8.0f, -0.6f, 16 }, { { 1930, 400 }, 9.0f, 0.8f, 15 } };
    return um_art::paint((int)PanelView::W, (int)PanelView::H, s, C_COAT, 0x3A7u, um_art::LAMP, wear, prints, abort, 0.8f, 0.3f, part);
}

void PanelView::composeFace(float s)
{
    faceScale = s;
    face = juce::Image(juce::Image::ARGB, (int)std::lround(W * s), (int)std::lround(H * s), true);
    juce::Graphics fg(face);
    fg.addTransform(juce::AffineTransform::scale(s));
    paintFace(fg, *coatImg, { 0, 0, W, H });
}

void PanelView::renderFaceNow(float s)
{
    if (coatImg == nullptr || coatScale < s - 0.01f) { delete coatImg; coatImg = new juce::Image(makeCoat(s, nullptr)); coatScale = s; }
    composeFace(s);
}

void PanelView::startUpgrade(float s)
{
    if (upgrader.joinable()) upgrader.join();
    delete upgraded.exchange(nullptr);
    upgrading = true;
    upgradedScale = s;
    upgrader = std::thread([this, s] {
        auto *im = new juce::Image(makeCoat(s, &abortUpgrade));
        if (abortUpgrade.load() || !im->isValid()) { delete im; return; }
        delete upgraded.exchange(im);
    });
}

void PanelView::takeUpgrade()
{
    auto *im = upgraded.exchange(nullptr);
    if (im == nullptr) return;
    if (upgrader.joinable()) upgrader.join();
    if (upgradedScale > coatScale) { delete coatImg; coatImg = new juce::Image(*im); coatScale = upgradedScale; }
    delete im;
    upgrading = false;
    composeFace(coatScale);
    repaint();
}

void PanelView::paintFace(juce::Graphics &g, const juce::Image &coat, juce::Rectangle<float> coatArea)
{
    auto &F = Fonts::get();
    g.fillAll(Colour(0xff0a0a0c));
    juce::Path shape;
    shape.addRoundedRectangle(3.0f, 3.0f, W - 6.0f, H - 8.0f, 18.0f);
    {
        juce::Graphics::ScopedSaveState ss(g);
        g.reduceClipRegion(shape);
        g.drawImage(coat, coatArea, juce::RectanglePlacement::stretchToFit);
        /* the steel folded over at the edges: a band of light along the top, the bottom fold in shadow */
        juce::ColourGradient top(Colour(0x40ffffff), 0, 4, Colour(0x00ffffff), 0, 26, false);
        g.setGradientFill(top); g.fillRect(0.0f, 0.0f, W, 26.0f);
        juce::ColourGradient bot(Colour(0x00000000), 0, H - 34, Colour(0x70000000), 0, H - 4, false);
        g.setGradientFill(bot); g.fillRect(0.0f, H - 34.0f, W, 34.0f);
        juce::ColourGradient lft(Colour(0x30000000), 3, 0, Colour(0x00000000), 24, 0, false);
        g.setGradientFill(lft); g.fillRect(0.0f, 0.0f, 24.0f, H);
        juce::ColourGradient rgt(Colour(0x00000000), W - 24, 0, Colour(0x38000000), W - 3, 0, false);
        g.setGradientFill(rgt); g.fillRect(W - 24.0f, 0.0f, 24.0f, H);
    }
    g.setColour(Colour(0x66ffffff)); g.drawLine(24, 4.2f, W - 24, 4.2f, 1.2f);
    g.setColour(Colour(0xa0000000)); g.strokePath(shape, juce::PathStrokeType(2.0f));

    /* the display's window: a black bezel set in */
    for (auto &f : frames)
        if (f.kind == 1) {
            um_art::recess(g, f.r, 6.0f, 6.0f);
            g.setColour(Colour(0xff030406)); g.fillRoundedRectangle(f.r, 6.0f);
            g.setColour(Colour(0x34ffffff)); g.drawRoundedRectangle(f.r.expanded(1.0f), 7.0f, 0.9f);
        }
    /* the style: a double white frame round the whole top (a thick line, a thin one inside it), a broad white band
       between the two rows with a thin line either side; the sections framed in thick white, their names on white
       plates in the coat's blue */
    {
        auto outer = juce::Rectangle<float>(20, 20, W - 40, H - 44);
        g.setColour(Colour(0x40000000)); g.drawRoundedRectangle(outer.translated(0.8f, 1.2f), 16.0f, 7.0f);
        g.setColour(C_INK); g.drawRoundedRectangle(outer, 16.0f, 7.0f);
        g.setColour(C_INK.withAlpha(0.85f)); g.drawRoundedRectangle(outer.reduced(12.0f), 10.0f, 1.8f);
        for (float y : { 642.0f, 666.0f }) {
            g.setColour(Colour(0x30000000)); g.drawLine(40, y + 1.0f, W - 40, y + 1.0f, 2.0f);
            g.setColour(C_INK.withAlpha(0.85f)); g.drawLine(40, y, W - 40, y, 1.8f);
        }
        g.setColour(Colour(0x35000000)); g.fillRect(32.0f, 649.0f, W - 64, 12.0f);
        g.setColour(C_INK); g.fillRect(32.0f, 648.0f, W - 64, 11.0f);
    }
    for (auto &x : sections) {
        auto r = x.r.reduced(10.0f);
        g.setColour(Colour(0x38000000)); g.drawRoundedRectangle(r.translated(0.8f, 1.2f), 12.0f, 4.0f);
        g.setColour(C_INK); g.drawRoundedRectangle(r, 12.0f, 4.0f);
        auto f = F.heading(24.0f);
        float tw = juce::GlyphArrangement::getStringWidth(f, x.name);
        auto plate = juce::Rectangle<float>(r.getX() + 16.0f, r.getY() - 17.0f, tw + 30.0f, 34.0f);
        g.setColour(Colour(0x40000000)); g.fillRoundedRectangle(plate.translated(0.8f, 1.4f), 17.0f);
        g.setColour(C_INK); g.fillRoundedRectangle(plate, 17.0f);
        g.setFont(f);
        g.setColour(C_COAT.darker(0.25f));
        g.drawSingleLineText(x.name, (int)std::lround(plate.getX() + 15.0f), (int)std::lround(plate.getCentreY() + 8.5f));
    }
    /* the knobs' scales: white ticks round them (a longer one at the middle of a bipolar knob, at each end) */
    for (auto &s : scales)
        for (int q = 0; q < s.steps; q++) {
            float t = s.steps > 1 ? (float)q / (float)(s.steps - 1) : 0.5f;
            float a = (-0.75f + 1.5f * t) * PI;
            bool big = q == 0 || q == s.steps - 1 || (s.centre && q == s.steps / 2);
            float r0 = s.r - (big ? 2.0f : 0.0f), r1 = s.r + (big ? 9.0f : 6.0f);
            float sx = std::sin(a), sy = -std::cos(a);
            g.setColour(Colour(0x30000000)); g.drawLine(s.c.x + sx * r0 + 0.5f, s.c.y + sy * r0 + 0.7f, s.c.x + sx * r1 + 0.5f, s.c.y + sy * r1 + 0.7f, big ? 2.6f : 2.0f);
            g.setColour(C_INK.withAlpha(0.92f)); g.drawLine(s.c.x + sx * r0, s.c.y + sy * r0, s.c.x + sx * r1, s.c.y + sy * r1, big ? 2.2f : 1.6f);
        }
    /* the print: white (and red) on the blue, a hair of shadow */
    for (auto &t : texts) {
        auto font = t.font == 2 ? F.heading(t.size).withExtraKerningFactor(t.kern) : t.font == 1 ? F.heading(t.size) : F.print(t.size * PANEL_PRINT);
        font = font.withExtraKerningFactor(t.kern);
        float w = juce::GlyphArrangement::getStringWidth(font, t.s);
        if (t.just == 1 && t.font == 0) {
            /* (a centred name no wider than the room to its neighbours on its line and to its section's frame:
               squeezed a little, never into them) */
            float room = 1.0e6f;
            for (auto &o : texts)
                if (&o != &t && o.just == 1 && std::abs(o.at.y - t.at.y) < 4.0f && std::abs(o.at.x - t.at.x) > 1.0f)
                    room = std::min(room, std::abs(o.at.x - t.at.x) - 8.0f);
            const juce::Rectangle<float> *in = nullptr;
            for (auto &fr : frames)
                if (fr.kind == 0 && fr.r.contains(t.at) && (in == nullptr || fr.r.getWidth() < in->getWidth())) in = &fr.r;
            if (in != nullptr) room = std::min(room, 2.0f * std::min(t.at.x - in->getX(), in->getRight() - t.at.x) - 8.0f);
            if (w > room && room > 10.0f) { font = font.withHorizontalScale(juce::jmax(0.65f, room / w)); w = juce::GlyphArrangement::getStringWidth(font, t.s); }
        }
        float x = t.just == 1 ? t.at.x - w * 0.5f : t.just == 2 ? t.at.x - w : t.at.x;
        g.setFont(font);
        g.setColour(Colour(0x38000000));
        g.drawSingleLineText(t.s, (int)std::lround(x + 0.6f), (int)std::lround(t.at.y + 0.9f));
        g.setColour(t.c);
        g.drawSingleLineText(t.s, (int)std::lround(x), (int)std::lround(t.at.y));
    }
    /* the oscillator mode's second LED's word, the envelope keys' row line */
    /* the screws at the corners (one a little turned, one scratched round by a screwdriver that slipped) */
    const juce::Point<float> sc[4] = { { W * 0.5f - 300, 12 }, { W * 0.5f + 300, 12 }, { W * 0.5f - 300, H - 13 }, { W * 0.5f + 300, H - 13 } };
    for (int k = 0; k < 4; k++) um_art::screw(g, sc[k], 6.0f, 0x5C40u + (juce::uint32)k, true);
    um_art::scratch(g, { W - 58, 40 }, 2.6f, 18, 0.3f, 0.5f, 0x71u);
    um_art::scratch(g, { 16, H - 60 }, -1.2f, 14, 0.2f, 0.35f, 0x72u);
    /* years of use: a scratch across the bottom edge, the coat chipped at two corners down to the steel */
    um_art::scratch(g, { 1380, H - 40 }, 0.03f, 46, 0.1f, 0.35f, 0x73u);
    um_art::scratch(g, { 2380, 650 }, -0.4f, 26, -0.2f, 0.3f, 0x74u);
    um_art::scratch(g, { 520, 150 }, 0.1f, 22, 0.2f, 0.25f, 0x75u);
    um_art::chip(g, { W - 54, H - 44, 30, 20 }, 3, 0xC21u);
    um_art::chip(g, { 6, 6, 24, 18 }, 0, 0xC22u);
    /* the brand's plaque, top right */
    if (tag.isValid()) {
        float pw = 170.0f, ph = pw * (float)tag.getHeight() / (float)juce::jmax(1, tag.getWidth());
        auto r = juce::Rectangle<float>(pw, ph).withCentre({ W - 170.0f, 92.0f });
        um_art::recess(g, r.expanded(3), 3.0f, 3.0f);
        g.setColour(Colour(0xff050506)); g.fillRoundedRectangle(r.expanded(3), 3.0f);
        g.drawImage(tag, r);
        g.setColour(Colour(0x16ffffff)); g.fillRect(r.withHeight(r.getHeight() * 0.3f));
    }
    /* the version, small, under the plaque */
    g.setFont(F.print(15.0f));
    g.setColour(C_INK2.withAlpha(0.8f));
    juce::String ver = "v" + juce::String(JucePlugin_VersionString);
    g.drawSingleLineText(ver, (int)(W - 170.0f - juce::GlyphArrangement::getStringWidth(F.print(15.0f), ver) * 0.5f), 140);
}

void PanelView::paint(juce::Graphics &g)
{
    const float density = g.getInternalContext().getPhysicalPixelScaleFactor();
    const float full = sharp.fullCapped(density, W, H, 24.0f);
    const float need = juce::jlimit(1.0f, 2.5f, std::ceil(full * 2.0f) / 2.0f);
    if (!face.isValid()) {
        float s0 = juce::jmin(need, 1.0f);
        if (coatImg == nullptr || coatScale < s0 - 0.01f) { delete coatImg; coatImg = new juce::Image(makeCoat(s0, nullptr)); coatScale = s0; }
        composeFace(coatScale);
    }
    if (need > faceScale + 0.01f && !upgrading && !sharp.moving) {
        if (coatScale >= need - 0.01f) composeFace(coatScale);
        else startUpgrade(need);
    }
    g.drawImage(face, juce::Rectangle<float>(0, 0, W, H), juce::RectanglePlacement::stretchToFit);
    sharp.draw(g, density, faceScale, [this](juce::Graphics &zg, float zd) {
        auto part = sharp.r.expanded(4.0f).getIntersection({ 0, 0, W, H });
        auto coat = makeCoat(juce::jmin(zd, 3.5f), nullptr, part);
        paintFace(zg, coat, part);
    });
}

std::vector<std::pair<juce::String, juce::Rectangle<float>>> PanelView::layoutBoxes() const
{
    /* what each part takes on the panel, as it is seen: a knob its body (its top raised), a key its cap and its LED,
       the display its window, the print its text - for the test that nothing lies on anything else */
    std::vector<std::pair<juce::String, juce::Rectangle<float>>> v;
    auto &F = Fonts::get();
    for (auto *c : controls)
        if (auto *k = dynamic_cast<const Knob *>(c)) {
            if (k->style == 2) continue;                       /* (the dial sits in its ring: one part) */
            auto ctr = k->getBounds().toFloat().getCentre();
            float lift = um_art::knobLift(k->diameter, k->style, true);
            v.push_back({ "knob " + k->label, juce::Rectangle<float>(k->diameter, k->diameter + lift).withCentre({ ctr.x, ctr.y - lift * 0.5f }) });
        }
    for (auto *e : encoders) {
        auto r = e->getBounds().toFloat();
        float d = r.getWidth() - um_art::KNOB3D_PAD;
        v.push_back({ "encoder", juce::Rectangle<float>(d, d).withCentre(r.getCentre()) });
    }
    for (auto *b : buttons) {
        auto r = b->getBounds().toFloat();
        if (b->ledOnly) { v.push_back({ "led " + b->name, juce::Rectangle<float>(12, 12).withCentre(r.getCentre()) }); continue; }
        auto k = juce::Rectangle<float>(Button::KW + 7, Button::KH + 7).withCentre({ r.getCentreX(), r.getBottom() - Button::KH * 0.5f - 5.0f });
        v.push_back({ "key " + b->name, k.getUnion(juce::Rectangle<float>(12, 12).withCentre({ k.getCentreX(), k.getY() - 12.0f })) });
    }
    for (auto &f : frames) if (f.kind == 1) v.push_back({ "display window", f.r });
    for (auto &t : texts) {
        auto font = t.font >= 1 ? F.heading(t.size) : F.print(t.size * PANEL_PRINT);
        font = font.withExtraKerningFactor(t.kern);
        float w = juce::GlyphArrangement::getStringWidth(font, t.s);
        float x = t.just == 1 ? t.at.x - w * 0.5f : t.just == 2 ? t.at.x - w : t.at.x;
        v.push_back({ "text '" + t.s + "'", { x, t.at.y - t.size * 0.75f, w, t.size * 0.95f } });
    }
    for (auto &x : sections) {
        auto f = F.heading(24.0f);
        float tw = juce::GlyphArrangement::getStringWidth(f, x.name);
        auto r = x.r.reduced(10.0f);
        v.push_back({ "plate " + x.name, { r.getX() + 16.0f, r.getY() - 17.0f, tw + 30.0f, 34.0f } });
    }
    return v;
}

std::vector<std::pair<juce::String, juce::Rectangle<float>>> PanelView::sectionFrames() const
{
    std::vector<std::pair<juce::String, juce::Rectangle<float>>> v;
    for (auto &x : sections) v.push_back({ x.name, x.r.reduced(10.0f) });
    return v;
}

void PanelView::tick()
{
    takeUpgrade();
    for (auto *c : controls) if (c->changed()) c->repaint();
    for (auto *b : buttons) b->refresh();
    display.refresh();
}
