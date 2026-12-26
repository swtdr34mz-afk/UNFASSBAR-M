/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (UNFASSBAR M) */
/* The panel: its layout, and its picture - a photograph of a 3D scene seen straight from above, built from this very
 * layout (um_render --bake writes the print and the parts' places, tools/parts/render_panel.py renders them into
 * res/baked/panel.jpg; ui_test fails when the layout has changed and the photograph has not). On it, drawn as they
 * change: the knobs' lines, the keys' names and light, the LEDs, the display. */
#include "PluginEditor.h"
#include "BinaryData.h"
#include "Art.h"
#include <cmath>
#include <algorithm>
#include <cstdlib>
#include "../common/SwtdPicture.h"

using namespace um_ui;
using juce::Colour;

namespace {
/* (a trial: the colours can come from the environment - UM_COAT, UM_INK, UM_RED as hex) */
Colour envColour(const char *n, juce::uint32 d) { auto *e = std::getenv(n); return e ? Colour((juce::uint32)std::strtoul(e, nullptr, 16)) : Colour(d); }
const Colour C_COAT = envColour("UM_COAT", 0xff0f3f7e), C_INK = envColour("UM_INK", 0xfff1f3f7), C_INK2 = C_INK.withAlpha(0.8f),
             C_RED = envColour("UM_RED", 0xffe2202c), C_DARK = envColour("UM_DARK", 0xff232427);
constexpr float LABEL = 25.0f;               /* the knobs' names */
constexpr float LINE = 3.6f;                 /* a section's frame */
} // namespace

PanelView::PanelView(Shell &s) : display(s), shell(s)
{
    setSize((int)W, (int)H);
    build();
    /* PHONE: the phone remote's QR code, in the header beside the ? */
    phone = shell.proc.remote.makeButton(juce::Colour(0xffe2e8f2), juce::Colour(0xff17233a));
    phone->setBounds(1540, 50, 142, 34);
    addAndMakeVisible(*phone);
    tag = swtd::soft(juce::ImageCache::getFromMemory(BinaryData::swtdr34mztag_png, BinaryData::swtdr34mztag_pngSize));
}
PanelView::~PanelView() = default;

/* x, y: the middle of its cap. Its name under its foot; a bipolar one: - and + either side of it */
Knob *PanelView::knob(std::function<int()> t, const juce::String &label, float x, float y, KnobKind kind, bool bipolar)
{
    Knob *k = kind == KN_RED ? new Dial(shell, std::move(t), label, kind) : new Knob(shell, std::move(t), label, kind);
    owned.emplace_back(k); addAndMakeVisible(k); controls.push_back(k);
    const float R = KNOB_R[kind];
    k->setBounds(juce::Rectangle<float>(2 * R + 8, 2 * R + 8).withCentre({ x, y }).toNearestInt());
    if (label.isNotEmpty()) text(x, y + R + 31.0f, label, LABEL, C_INK);
    if (bipolar) {
        const float dx = R + 11.0f, yy = y + R + 6.0f;
        rule(x - dx - 5, yy, x - dx + 5, yy);
        rule(x + dx - 5, yy, x + dx + 5, yy); rule(x + dx, yy - 5, x + dx, yy + 5);
    }
    return k;
}

/* an oscillator's wavetable knob: the black ring (the wavetable), the red cap standing in it (the start wave) */
void PanelView::dual(int o, float x, float y)
{
    auto *ring = knob([o] { return P_OSC(o, OP_WT); }, "wavetable", x, y, KN_RING);
    texts.pop_back();
    auto *dial = knob([o] { return P_OSC(o, OP_WAVE); }, "wave", x, y, KN_RED);
    texts.pop_back();
    ring->holeR = dial->R() + 3.0f;
    icons.push_back({ { x - 50.0f, y + 103.0f }, true }); icons.push_back({ { x + 56.0f, y + 103.0f }, false });
    text(x - 50.0f, y + 139.0f, "Wavetable", LABEL, C_INK);
    text(x + 56.0f, y + 139.0f, "Wave", LABEL, C_INK);
}

Button *PanelView::button(const juce::String &name, float x, float y, const juce::String &legend, std::function<void()> press,
                          std::function<float()> lit)
{
    auto *b = new Button(name);
    owned.emplace_back(b); addAndMakeVisible(b); buttons.push_back(b);
    b->setBounds(juce::Rectangle<float>(Button::KW + 2 * Button::KM, Button::KH + 2 * Button::KM).withCentre({ x, y }).toNearestInt());
    b->onPress = std::move(press);
    b->lit = std::move(lit);
    b->legend = legend;
    return b;
}
Button *PanelView::led(const juce::String &name, float x, float y, std::function<void()> press, std::function<float()> lit)
{
    auto *b = button(name, x, y, {}, std::move(press), std::move(lit));
    b->ledOnly = true;
    b->setBounds(juce::Rectangle<float>(44, 44).withCentre({ x, y }).toNearestInt());
    return b;
}

Encoder *PanelView::encoder(float x, float y, KnobKind kind, std::function<void(int, bool)> step)
{
    auto *e = new Encoder(shell, kind, std::move(step));
    owned.emplace_back(e); addAndMakeVisible(e); encoders.push_back(e);
    const float R = KNOB_R[kind];
    e->angle = (float)(((juce::uint32)(x * 73.0f) ^ (juce::uint32)(y * 1931.0f)) % 628u) * 0.01f;       /* (left where the last turn left it) */
    e->setBounds(juce::Rectangle<float>(2 * R + 8, 2 * R + 8).withCentre({ x, y }).toNearestInt());
    return e;
}

static juce::Font titleFont() { return Fonts::get().text(29.0f).withExtraKerningFactor(0.07f); }

void PanelView::section(juce::Rectangle<float> r, const juce::String &name, bool dark)
{
    float tw = juce::GlyphArrangement::getStringWidth(titleFont(), name);
    sections.push_back({ r, { r.getX() + 9.0f, r.getY() + 6.0f, tw + 14.0f, 36.0f }, name, dark });
}

std::vector<szoom::Section> PanelView::zoomSections() const
{
    std::vector<szoom::Section> v;
    for (auto &x : sections) v.push_back({ x.r.expanded(6.0f), x.title });
    return v;
}

juce::Rectangle<float> PanelView::sectionArea(const juce::String &name) const
{
    for (auto &x : sections) if (x.name.equalsIgnoreCase(name)) return x.r.expanded(6.0f);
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
    auto off = [] { return 0.0f; };

    /* ---------------------------------------------------------------- the top: the name */
    text(46, 100, "///", 88.0f, C_RED, 0, 2, -0.02f);   /* our own mark (the SWTDR34MZ tag), no maker's model letter */
    text(158, 72, "UNFASSBAR", 45.0f, C_INK, 0, 2, 0.16f);
    text(160, 100, "WAVETABLE SYNTHESIZER", 25.0f, Colour(0xffee3a40), 0, 0, 0.16f);

    /* the grid: three rows (the display's, the filter's; the envelopes' along the bottom), 10 between the frames */
    const float T = 130, M = 595, B = 900, LEFT = 40, RIGHT = 2060, G = 10;

    /* ---------------------------------------------------------------- the oscillators */
    for (int o = 0; o < 2; o++) {
        const float y0 = o == 0 ? T : 515.0f, x0 = LEFT;
        section({ x0, y0, 500, 375 }, "OSCILLATOR " + juce::String(o + 1));
        knob([o] { return P_OSC(o, OP_OCT); }, "Octave", x0 + 86, y0 + 116, KN_BIG);
        knob([o] { return P_OSC(o, OP_SEMI); }, "Semitone", x0 + 86, y0 + 266, KN_SMALL);
        dual(o, x0 + 250, y0 + 142);
        knob([o] { return P_OSC(o, OP_DETUNE); }, "Detune", x0 + 414, y0 + 116, KN_BIG, true);
        knob([o] { return P_OSC(o, OP_ENVAMT); }, "Env Amt", x0 + 414, y0 + 266, KN_SMALL, true);
        if (o == 0) {
            auto *b = button("osc mode", x0 + 250, y0 + 332, "MODERN", [&S, &P] {
                P.setValueGesture(P_OSCMODE, P.value(P_OSCMODE) > 0.5f ? 0.0f : 1.0f); S.touched(P_OSCMODE);
            }, onoff(P_OSCMODE));
            b->param = [] { return P_OSCMODE; };
        } else {
            auto *b = button("sync", x0 + 250, y0 + 332, "SYNC", toggle(P_SYNC), [&P] {
                return P.value(P_SYNC) > 0.5f ? ((int)P.value(P_OSCMODE) == MODE_MODERN ? 1.0f : 0.35f) : 0.0f; });
            b->param = [] { return P_SYNC; };
        }
    }

    /* ---------------------------------------------------------------- the mixer */
    section({ 550, T, 150, 760 }, "MIX");
    knob([] { return P_MIX_O1; }, "Osc 1", 625, 230, KN_SMALL);
    knob([] { return P_MIX_O2; }, "Osc 2", 625, 390, KN_SMALL);
    knob([] { return P_MIX_NOISE; }, "Noise", 625, 558, KN_SMALL);
    rule(572, 678, 678, 678);
    knob([] { return P_MIX_RING; }, "Ring Mod", 625, 762, KN_SMALL);

    /* ---------------------------------------------------------------- the arpeggiator */
    section({ 710, T, 150, M - T - G }, "ARP");
    knob([] { return P_AR_BPM; }, "Speed", 785, 230, KN_SMALL);
    knob([] { return P_AR_PATTERN; }, "Pattern", 785, 366, KN_SMALL);
    {
        auto *b = button("arp play", 785, 490, "PLAY", [&S, &P] {
            int m = (int)P.value(P_AR_MODE);
            P.setValueGesture(P_AR_MODE, m == AM_OFF ? (float)AM_NORMAL : (float)AM_OFF); S.touched(P_AR_MODE);
        }, [&P, blink] { int m = (int)P.value(P_AR_MODE); return m == AM_OFF ? 0.0f : (P.arpStep.load() >= 0 ? blink() : 1.0f); });
        b->param = [] { return P_AR_MODE; };
        auto *h = button("arp hold", 785, 546, "HOLD", [&S, &P] {
            int m = (int)P.value(P_AR_MODE);
            /* (off again: as it was before HOLD - an arp that was not playing stops) */
            if (m != AM_HOLD) S.arpBeforeHold = m;
            P.setValueGesture(P_AR_MODE, m == AM_HOLD ? (float)S.arpBeforeHold : (float)AM_HOLD); S.touched(P_AR_MODE);
        }, [&P] { return (int)P.value(P_AR_MODE) == AM_HOLD ? 1.0f : 0.0f; });
        h->param = [] { return P_AR_MODE; };
    }

    /* ---------------------------------------------------------------- the display, the mode keys, its encoders */
    section({ 870, T, 880, M - T - G }, "DISPLAY", false);
    window = { 1030, 220, 700, 266 };
    {
        const char *names[8] = { "ARP", "LFO", "ENV", "OSC", "WAVE", "MIX", "VCF", "VCA" };
        const Sect ss[8] = { S_ARP, S_LFO, S_ENV, S_OSC, S_WAVE, S_MIX, S_VCF, S_VCA };
        /* (the row flush with the display's window on both sides) */
        const float kw = Button::KW + 2 * Button::FRAME, x0 = window.getX() + kw * 0.5f, step = (window.getWidth() - kw) / 7.0f;
        for (int k = 0; k < 8; k++) {
            Sect s = ss[k];
            button(juce::String("mode ") + names[k], x0 + (float)k * step, 183, names[k], [&S, s] { S.openSect(s); }, [&S, s] { return S.sect == s ? 1.0f : 0.0f; });
        }
    }
    addAndMakeVisible(display);
    display.setBounds(window.reduced(10.0f, 9.0f).toNearestInt());
    for (int k = 0; k < 4; k++) {
        auto d = display.getBounds().toFloat();
        auto *e = encoder(d.getX() + d.getWidth() * ((float)k + 0.5f) / 4.0f, 528, KN_SILVER, [&S, k](int st, bool fine) { S.encoderStep(k, st, fine); });
        e->param = [&S, k] { return S.encoderParam(k); };
    }
    encoder(950, 292, KN_BIG, [&S](int d, bool) { S.stepPage(d); })->setName("page");
    text(950, 292 + 79, "Page", LABEL, C_INK);
    button("exit", 950, 440, "EXIT", [&S] { S.closeSect(); S.lastTouched = -1; }, off);

    /* ---------------------------------------------------------------- the sound */
    section({ 1760, T, 300, M - T - G }, "SOUND", false);
    encoder(1910, 244, KN_BIG, [&S](int d, bool) { S.stepPatch(d); })->setName("sound");
    text(1910, 244 + 79, "Sound", LABEL, C_INK);
    button("previous", 1852, 382, "<", [&S] { S.stepPatch(-1); }, off);
    button("next", 1968, 382, ">", [&S] { S.stepPatch(1); }, off);
    button("store", 1852, 464, "STORE", [&S] { S.startWrite(); }, off);
    button("compare", 1968, 464, "COMPARE", [&S, &P] { P.toggleCompare(); S.lastTouched = -1; }, [&P] { return P.comparing ? 1.0f : 0.0f; });
    button("faders", 1852, 526, "FADERS", [&S] { S.setPalette(true); }, off);
    button("panic", 1968, 526, "PANIC", [&P, &S] { P.panicRequest.store(1); S.say("All notes off", {}); }, off);

    /* ---------------------------------------------------------------- the filter */
    const float Y1 = 676, Y2 = 798;
    section({ 710, M, 600, B - M - G }, "ANALOG FILTER");
    knob([] { return P_CUTOFF; }, "Cutoff", 850, 734, KN_CUTOFF);
    knob([] { return P_RES; }, "Resonance", 1050, Y1, KN_SMALL);
    knob([] { return P_F_ENVAMT; }, "Env Amt", 1206, Y1, KN_SMALL, true);
    knob([] { return P_F_VELO; }, "Velocity", 1050, Y2, KN_SMALL, true);
    knob([] { return P_F_KEY; }, "Keytrack", 1206, Y2, KN_SMALL, true);

    /* ---------------------------------------------------------------- the VCA, glide, the output */
    section({ 1320, M, 210, B - M - G }, "VCA");
    knob([] { return P_A_ENVAMT; }, "Env Amt", 1425, Y1, KN_SMALL);
    knob([] { return P_A_VELO; }, "Velocity", 1425, Y2, KN_SMALL, true);
    section({ 1540, M, 210, B - M - G }, "GLIDE");
    knob([] { return P_GLIDE_RATE; }, "Glide Rate", 1645, 708, KN_SMALL);
    texts.back().s = "Rate";
    {
        auto *b = button("glide", 1645, 836, "ACTIVE", toggle(P_GLIDE), onoff(P_GLIDE));
        b->param = [] { return P_GLIDE; };
    }
    section({ 1760, M, 300, B - M - G }, "OUTPUT", false);
    knob([] { return P_VOLUME; }, "Master", 1838, 738, KN_SILVER);
    knob([] { return P_PAN; }, "Pan", 1982, 738, KN_SMALL, true);

    /* ---------------------------------------------------------------- the LFOs */
    for (int l = 0; l < 2; l++) {
        const float x0 = LEFT + 255.0f * (float)l;
        section({ x0, B, 245, H - 40 - B }, "LFO " + juce::String(l + 1));
        knob([l] { return P_LFO(l, 1); }, "Shape", x0 + 174, B + 104, KN_SMALL);
        /* ASSIGN: what this LFO moves, in the display (pressed again: back) */
        button("lfo assign " + juce::String(l + 1), x0 + 84, B + 104, "ASSIGN", [&S, l] { S.openAssign(l); }, [&S, l] { return S.assignShown() == l ? 1.0f : 0.0f; });
        knob([l] { return P_LFO(l, 0); }, "Rate", x0 + 84, B + 252, KN_BIG);
        led("lfo led " + juce::String(l + 1), x0 + 174, B + 252, {}, [&P, l] { return juce::jlimit(0.0f, 1.0f, std::round((0.5f + 0.5f * P.lfoShown[l].load()) * 12.0f) / 12.0f); });
    }

    /* ---------------------------------------------------------------- the envelopes */
    section({ 550, B, RIGHT - 550, H - 40 - B }, "ENVELOPES");
    {
        /* what the eight knobs reach: a table over them, a row each, its LED in front (a click on it picks the row) */
        const float gx[2] = { 846, 1514 }, step = 146, rows[4] = { 982, 1027, 1072, 1207 }, KY = 1143;
        const char *names[4] = { "Wave 1-4", "Wave 5-8", "Free", "VCF / VCA" };
        const int sel[4] = { 1, 2, 3, 0 };
        for (int q = 0; q < 4; q++) {
            const int k = sel[q];
            led(juce::String("env led ") + names[q], 588, rows[q] - 8, [&S, k] { S.envSel = k; }, [&S, k] { return S.envSel == k ? 1.0f : 0.0f; });
            text(612, rows[q], names[q], LABEL, C_INK, 0);
            if (q < 3)
                for (int side = 0; side < 2; side++)
                    for (int c = 0; c < 4; c++)
                        text(gx[side] + step * (float)c, rows[q], (side ? "Level " : "Time ") + juce::String(c + 1 + (q == 1 ? 4 : 0)), 23.0f, C_INK2);
        }
        for (float y : { 996.0f, 1041.0f }) for (int side = 0; side < 2; side++) rule(gx[side] - 52, y, gx[side] + step * 3 + 52, y);
        rule(1399, 962, 1399, 1252);
        button("env select", 660, KY, "SELECT", [&S] { S.envSel = (S.envSel + 1) % 4; }, off);
        const char *al[4] = { "Attack", "Decay", "Sustain", "Release" };
        for (int row = 0; row < 2; row++) {
            for (int k = 0; k < 4; k++) knob([&S, row, k] { return S.envKnob(row, k); }, al[k], gx[row] + (float)k * step, KY, KN_SMALL);
            /* the ADSRs' names under their four */
            const float mid = gx[row] + step * 1.5f, y = 1250;
            text(mid, y, row ? "VCA" : "VCF", LABEL, C_INK, 1, 0, 0.08f);
            rule(gx[row] - 34, y - 8, mid - 32, y - 8); rule(mid + 32, y - 8, gx[row] + step * 3 + 34, y - 8);
        }
    }
}

/* --------------------------------------------------------------------------------- the face --- */
juce::Font PanelView::fontFor(const Text &t) const
{
    auto &F = Fonts::get();
    return (t.font == 2 ? F.heading(t.size) : F.text(t.size)).withExtraKerningFactor(t.kern);
}

/* the steel's colours and the silkscreen on it, flat (the light comes in the 3D scene) */
void PanelView::paintPrint(juce::Graphics &g) const
{
    g.fillAll(C_COAT);
    for (auto &x : sections) {
        if (x.dark) { g.setColour(C_DARK); g.fillRoundedRectangle(x.r, 3.0f); }
        g.setColour(C_INK); g.drawRoundedRectangle(x.r.reduced(LINE * 0.5f), 2.5f, LINE);
        g.setFont(titleFont());
        const auto q = x.title.reduced(7.0f, 0.0f);
        g.drawSingleLineText(x.name, (int)std::lround(q.getX()), (int)std::lround(q.getY() + 28.0f));
        g.fillRect(q.getX(), q.getBottom() - 2.4f, q.getWidth(), 2.4f);
    }
    g.setColour(C_INK);
    for (auto &l : rules) g.drawLine({ l.a, l.b }, 2.4f);
    for (auto &i : icons) {
        /* (the ring turned: the wavetable; the cap turned: the wave) */
        const auto c = i.c;
        if (i.ring) g.drawEllipse(c.x - 7.0f, c.y - 7.0f, 14.0f, 14.0f, 5.0f);
        else { g.fillEllipse(c.x - 5.0f, c.y - 5.0f, 10.0f, 10.0f); g.drawEllipse(c.x - 8.6f, c.y - 8.6f, 17.2f, 17.2f, 1.8f); }
        g.fillRect(c.x - 1.1f, c.y + (i.ring ? 8.0f : 5.0f), 2.2f, i.ring ? 6.0f : 9.0f);
    }
    for (auto &t : texts) {
        auto font = fontFor(t);
        float w = juce::GlyphArrangement::getStringWidth(font, t.s);
        juce::GlyphArrangement ga;
        ga.addLineOfText(font, t.s, t.just == 1 ? t.at.x - w * 0.5f : t.just == 2 ? t.at.x - w : t.at.x, t.at.y);
        g.setColour(t.c); ga.draw(g);
    }
}

std::vector<Bake> PanelView::bakeParts() const
{
    static const char *const K[NKINDS] = { "big", "small", "silver", "cutoff", "ring", "red" };
    std::vector<Bake> v;
    auto round = [](juce::Point<float> c, float R) { return juce::Rectangle<float>(2 * R, 2 * R).withCentre(c); };
    for (auto *e : encoders) v.push_back({ K[e->kind], round(e->centre(), KNOB_R[e->kind]) });
    for (auto *q : controls) if (auto *k = dynamic_cast<const Knob *>(q)) v.push_back({ K[k->kind], round(k->centre(), k->R()) });
    for (auto *b : buttons) v.push_back({ b->ledOnly ? "led" : "key", b->ledOnly ? round(b->centre(), 6.0f) : juce::Rectangle<float>(Button::KW, Button::KH).withCentre(b->centre()) });
    v.push_back({ "window", window });
    return v;
}

void PanelView::composeFace(float s)
{
    faceScale = s;
    face = swtd::picture(juce::Image::RGB, (int)std::lround(W * s), (int)std::lround(H * s), true);
    juce::Graphics fg(face);
    fg.addTransform(juce::AffineTransform::scale(s));
    paintFace(fg);
}

void PanelView::paintFace(juce::Graphics &g)
{
    um_art::baked(g, um_art::PANEL, { 0, 0, W, H });
    if (tag.isValid()) um_art::sticker(g, juce::Rectangle<float>(300, 58).withCentre({ 1900, 67 }), tag);
    /* the version, small, at the panel's foot */
    g.setFont(Fonts::get().text(17.0f));
    g.setColour(C_INK.withAlpha(0.55f));
    g.drawText("v" + juce::String(JucePlugin_VersionString), juce::Rectangle<float>(W - 160, H - 36, 120, 20), juce::Justification::centredRight, false);
}

void PanelView::paint(juce::Graphics &g)
{
    const float density = g.getInternalContext().getPhysicalPixelScaleFactor();
    const float need = juce::jlimit(0.2f, 3.0f, sharp.fullCapped(density, W, H, 16.0f));
    if (!face.isValid()) composeFace(need);
    else if (std::abs(need - faceScale) > 0.004f && !sharp.moving && std::abs(need - wantScale) > 0.004f) {
        /* (while the window is dragged larger the picture is only stretched: made anew once it rests, in tick) */
        wantScale = need; wantAt = juce::Time::getMillisecondCounter();
    }
    g.drawImage(face, juce::Rectangle<float>(0, 0, W, H), juce::RectanglePlacement::stretchToFit);
    sharp.draw(g, density, faceScale, [this](juce::Graphics &zg, float) { paintFace(zg); });
}

std::vector<std::pair<juce::String, juce::Rectangle<float>>> PanelView::layoutBoxes() const
{
    /* what each part takes on the panel, as it is seen: a knob its cap and the wall under it, a key its cap in its
       frame, the display its window, the print its text - for the test that nothing lies on anything else */
    std::vector<std::pair<juce::String, juce::Rectangle<float>>> v;
    auto body = [](juce::Point<float> c, KnobKind k) {
        const float R = KNOB_R[k];
        return juce::Rectangle<float>(c.x - R, c.y - R, 2 * R, 2 * R);
    };
    for (auto *c : controls)
        if (auto *k = dynamic_cast<const Knob *>(c)) {
            if (k->kind == KN_RED) continue;                   /* (it stands on its ring: one part) */
            v.push_back({ "knob " + k->label, body(k->centre(), k->kind) });
        }
    for (auto *e : encoders) v.push_back({ "encoder", body(e->centre(), e->kind) });
    for (auto *b : buttons)
        v.push_back({ (b->ledOnly ? "led " : "key ") + b->name, (b->ledOnly ? juce::Rectangle<float>(12, 12)
                       : juce::Rectangle<float>(Button::KW + 2 * Button::FRAME, Button::KH + 2 * Button::FRAME)).withCentre(b->centre()) });
    v.push_back({ "display window", window });
    for (auto &t : texts) {
        float w = juce::GlyphArrangement::getStringWidth(fontFor(t), t.s);
        float x = t.just == 1 ? t.at.x - w * 0.5f : t.just == 2 ? t.at.x - w : t.at.x;
        v.push_back({ "text '" + t.s + "'", { x, t.at.y - t.size * 0.72f, w, t.size * 0.80f } });
    }
    for (auto &l : rules) v.push_back({ "line", juce::Rectangle<float>(l.a, l.b).expanded(1.5f) });
    for (auto &x : sections) v.push_back({ "plate " + x.name, x.title });
    v.push_back({ "phone", phone->getBounds().toFloat() });
    return v;
}

std::vector<std::pair<juce::String, juce::Rectangle<float>>> PanelView::sectionFrames() const
{
    std::vector<std::pair<juce::String, juce::Rectangle<float>>> v;
    for (auto &x : sections) v.push_back({ x.name, x.r });
    return v;
}

void PanelView::tick()
{
    if (wantAt != 0 && juce::Time::getMillisecondCounter() - wantAt > 150) {
        wantAt = 0;
        if (std::abs(wantScale - faceScale) > 0.004f) { composeFace(wantScale); repaint(); }
    }
    for (auto *c : controls) if (c->changed()) c->repaint();
    for (auto *b : buttons) b->refresh();
    display.refresh();
}
