/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (UNFASSBAR M) */
/* The fader page (as on JD-NEIN and SCHULTZ): FADERS swaps the panel for it, at the same size, PANEL swaps back.
 * Every parameter straight to hand, no pages - faders for values (drag, Shift: fine, double-click: its default, the
 * wheel), LEDs for a few choices (a click), small windows for long lists (a click: the list; the wheel: the next).
 * Right-click: the host's menu. The sections flow into as many rows as the width needs, each row spread to fill it.
 * The panel and the fader page always show the same values. */
#include "PluginEditor.h"
#include "SwtdGesture.h"
#include "Art.h"
#include <cmath>

using namespace um_ui;
using juce::Colour;

namespace {
/* the same blue steel as the panel, a little darker (a second unit beside it), the same white print */
const Colour C_COAT(0xff27588f), C_INK(0xfff1f3f7), C_LED(0xffff3b22), C_LINE(0xc8e9edf5), C_SCR(0xffe9eef7);
constexpr float FW = 58.0f, LW = 108.0f, SW = 150.0f;   /* a fader's column, an LED list's, a window's */
constexpr float SIDE = 40.0f, UTOP = 10.0f, HEADH = 130.0f, BOTTOM = 26.0f;
juce::uint32 hashOf(const juce::String &s, int x, int y) { return (juce::uint32)s.hashCode() * 2654435761u ^ (juce::uint32)(x * 73856093 ^ y * 19349663); }
}

/* --------------------------------------------------------------------------------- controls --- */
void PFader::paint(juce::Graphics &g)
{
    auto t = track();
    float y = t.getBottom() - norm() * t.getHeight();
    float sc = juce::jlimit(1.0f, 3.0f, std::ceil(g.getInternalContext().getPhysicalPixelScaleFactor() * 2.0f) / 2.0f);
    const juce::uint32 hs = hashOf(label, getX(), getY());
    if (bare) {
        /* the stem without its cap: a flat steel tab, a bit of grime at its foot */
        juce::Rectangle<float> st(t.getCentreX() - 4.5f, y - 13.0f, 9.0f, 26.0f);
        g.setColour(Colour(0x55000000)); g.fillRoundedRectangle(st.translated(1.6f, 2.2f).expanded(1.0f), 1.5f);
        juce::ColourGradient m(Colour(0xff6c6f72), st.getX(), 0, Colour(0xff2a2c2e), st.getRight(), 0, false);
        m.addColour(0.35, Colour(0xffc9cdd0)); m.addColour(0.55, Colour(0xff8d9195));
        g.setGradientFill(m); g.fillRoundedRectangle(st, 1.2f);
        g.setColour(Colour(0x60000000)); g.drawRoundedRectangle(st, 1.2f, 0.8f);
        g.setColour(Colour(0x40281e0a)); g.fillRect(st.getX() + 1.0f, st.getBottom() - 5.0f, st.getWidth() - 2.0f, 4.0f);
        return;
    }
    /* no two caps sit quite the same: a hair to one side, one or two a little tilted */
    const float jx = ((float)(hs % 7u) - 3.0f) * 0.25f, tilt = (hs % 9u == 0) ? ((hs >> 8) % 2u ? 0.03f : -0.025f) : 0.0f;
    auto img = um_art::cap(hs, sc, (float)getX() + t.getCentreX(), (float)getY() + t.getCentreY());
    juce::Rectangle<float> cr(t.getCentreX() - um_art::CAP_CX + jx, y - um_art::CAP_CY, um_art::CAP_W, um_art::CAP_H);
    juce::Graphics::ScopedSaveState ss(g);
    if (tilt != 0.0f) g.addTransform(juce::AffineTransform::rotation(tilt, cr.getCentreX(), cr.getCentreY()));
    g.setOpacity(1.0f);   /* (an image takes the last colour's alpha: the part must not be see-through) */
    g.drawImage(img, cr, juce::RectanglePlacement::stretchToFit);
    if (hs % 4u == 1u) {
        juce::ColourGradient p(Colour(0x1cffffff), cr.getCentreX(), cr.getY() + 18.0f, Colour(0x00ffffff), cr.getCentreX() + 12.0f, cr.getY() + 18.0f, true);
        g.setGradientFill(p); g.fillEllipse(cr.getCentreX() - 12.0f, cr.getY() + 13.0f, 24.0f, 10.0f);
    }
}
void PFader::mouseDown(const juce::MouseEvent &e) { if (hostMenu(e)) return; startV = norm(); begin(); }
void PFader::mouseDrag(const juce::MouseEvent &e)
{
    if (menuClick) return;
    float sens = track().getHeight() * (e.mods.isShiftDown() ? 5.0f : 1.0f);
    setNorm(startV - (float)e.getDistanceFromDragStartY() / sens);
}
void PFader::mouseUp(const juce::MouseEvent &) { if (!menuClick) end(); menuClick = false; }
void PFader::mouseDoubleClick(const juce::MouseEvent &e) { if (!e.mods.isPopupMenu()) resetToDefault(); }
void PFader::mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &w)
{
    if (w.deltaY == 0.0f) return;
    begin(); setValue(value() + ((float) swtd::wheelSteps(this, w))); end();
}

void PLeds::paint(juce::Graphics &g)
{
    int sel = (int)std::lround(value());
    g.setFont(Fonts::get().print(16.0f));
    for (int i = 0; i < names.size(); i++) {
        float y = 10.0f + ROW * (float)i;
        um_art::led(g, { 9.0f, y }, 4.2f, C_LED, i == sel ? 1.0f : 0.0f);
        g.setColour(i == sel ? C_INK : C_INK.withAlpha(0.62f));
        g.drawText(names[i], juce::Rectangle<float>(21.0f, y - 10.0f, (float)getWidth() - 21.0f, 20.0f), juce::Justification::centredLeft);
    }
}
void PLeds::mouseDown(const juce::MouseEvent &e)
{
    if (hostMenu(e)) return;
    int i = juce::jlimit(0, names.size() - 1, (int)(e.position.y / ROW));
    begin(); setValue((float)i); end();
    repaint();
}

void PSelect::paint(juce::Graphics &g)
{
    /* a small screen, set into the steel (its bezel black, a hair of light along its lower edge) */
    auto r = getLocalBounds().toFloat().reduced(3.0f);
    g.setColour(Colour(0x55000000)); g.fillRoundedRectangle(r.expanded(2.5f).translated(0, -0.8f), 4.0f);
    g.setColour(Colour(0x40ffffff)); g.drawLine(r.getX() + 3, r.getBottom() + 2.6f, r.getRight() - 3, r.getBottom() + 2.6f, 0.8f);
    g.setColour(Colour(0xff030406)); g.fillRoundedRectangle(r, 3.0f);
    juce::String t = index() >= 0 ? umValueText(index(), value()) : juce::String();
    g.setFont(Fonts::get().text(21.0f));
    g.setColour(C_SCR); g.drawFittedText(t, r.reduced(9, 0).toNearestInt(), juce::Justification::centredLeft, 1, 0.7f);
    juce::Path p; float x = r.getRight() - 12, y = r.getCentreY();
    p.addTriangle(x - 4, y - 2, x + 4, y - 2, x, y + 3);
    g.setColour(C_SCR.withAlpha(0.45f)); g.fillPath(p);
    juce::ColourGradient refl(Colour(0x14ffffff), r.getX(), r.getY(), Colour(0x00ffffff), r.getX(), r.getCentreY(), false);
    g.setGradientFill(refl); g.fillRoundedRectangle(r.reduced(2.0f), 2.0f);
}
void PSelect::mouseDown(const juce::MouseEvent &e)
{
    if (hostMenu(e)) return;
    int p = index();
    if (p < 0) return;
    juce::PopupMenu m;
    int cur = (int)std::lround(value()), lo = (int)um_param_min(p), hi = (int)um_param_max(p);
    for (int i = lo; i <= hi; i++) m.addItem(i - lo + 1, umValueText(p, (float)i), true, i == cur);
    juce::Component::SafePointer<PSelect> self(this);
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this), [self, lo](int r) {
        if (r <= 0 || !self) return;
        self->begin(); self->setValue((float)(r - 1 + lo)); self->end();
        self->repaint();
    });
}
void PSelect::mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &w)
{
    if (w.deltaY == 0.0f) return;
    begin(); setValue(value() + (w.deltaY > 0 ? -1.0f : 1.0f)); end();
    repaint();
}

/* ----------------------------------------------------------------------------------- layout --- */
Palette::Palette(Shell &s) : display(s), back("panel"), shell(s)
{
    display.compact = true;
    addAndMakeVisible(display);
    back.onPress = [&s] { s.setPalette(false); };
    back.lit = [] { return 0.0f; };
    addAndMakeVisible(back);
}

void Palette::layout(float width, float height)
{
    ctrls.clear(); bands.clear(); labels.clear(); slots.clear();
    bg = {}; bgScale = 0;
    w = width; h = height;
    head = { SIDE, UTOP + 14.0f, w - 2 * SIDE, HEADH - 12.0f };
    {
        const float vw = 560.0f, vh = 96.0f;
        display.setBounds((int)std::lround(head.getCentreX() - vw * 0.5f), (int)std::lround(head.getCentreY() - vh * 0.5f), (int)vw, (int)vh);
        float bx = head.getRight() - 90.0f, by = head.getCentreY() - 10.0f;
        back.setBounds((int)(bx - 40), (int)(by - 38), 80, 76);
    }
    struct Col { int kind; int p; juce::String l; juce::StringArray names; int p2; juce::String l2; };
    auto F = [](int p, const char *l) { return Col{ 0, p, l, {}, -1, {} }; };
    auto L = [](int p, const char *l, juce::StringArray n) { return Col{ 1, p, l, std::move(n), -1, {} }; };
    auto Sl = [](int p, const char *l, int p2 = -1, const char *l2 = "") { return Col{ 2, p, l, {}, p2, l2 }; };
    struct Sec { juce::String title; std::vector<Col> cols; float width() const {
        float x = 16.0f; for (auto &c : cols) x += c.kind == 0 ? FW : c.kind == 1 ? LW : SW; return x; } };
    std::vector<Sec> secs;
    const juce::StringArray OFFON{ "off", "on" };
    for (int o = 0; o < 2; o++) {
        Sec s{ "OSC " + juce::String(o + 1), { Sl(P_OSC(o, OP_WT), "wavetable", P_OSC(o, OP_PM_SRC), "pitch mod"), F(P_OSC(o, OP_WAVE), "wave"),
               F(P_OSC(o, OP_OCT), "octave"), F(P_OSC(o, OP_SEMI), "semi"), F(P_OSC(o, OP_DETUNE), "detune"), F(P_OSC(o, OP_BEND), "bend"),
               F(P_OSC(o, OP_PM_AMT), "pm amt"), Sl(P_OSC(o, OP_PM_CTRL), "pm control", P_OSC(o, OP_WM_SRC), "wave mod"),
               F(P_OSC(o, OP_WM_AMT), "wm amt"), Sl(P_OSC(o, OP_WM_CTRL), "wm control"), F(P_OSC(o, OP_ENVAMT), "env amt"),
               F(P_OSC(o, OP_ENVVELO), "env velo"), F(P_OSC(o, OP_KTRACK), "keytrack"), F(P_OSC(o, OP_PHASE), "phase") } };
        if (o == 1) s.cols.push_back(L(P_SYNC, "sync", OFFON));
        secs.push_back(s);
    }
    secs.push_back({ "OSC MODE / VOICE", { L(P_OSCMODE, "mode", { "classic", "modern" }), L(P_ASICBUG, "asic bug", OFFON),
                     L(P_PLAYMODE, "play", { "poly", "mono retrig", "mono legato", "unison" }), F(P_UNI_DETUNE, "uni det"), L(P_GLIDE, "glide", OFFON),
                     F(P_GLIDE_RATE, "glide") } });
    secs.push_back({ "MIX", { F(P_MIX_O1, "osc 1"), F(P_MIX_O2, "osc 2"), F(P_MIX_NOISE, "noise"), F(P_MIX_RING, "ring") } });
    secs.push_back({ "ANALOG FILTER", { F(P_CUTOFF, "cutoff"), F(P_RES, "reso"), F(P_F_ENVAMT, "env amt"), F(P_F_VELO, "velocity"),
                     F(P_F_KEY, "keytrack"), Sl(P_F_MSRC, "mod source", P_F_MCTRL, "mod control"), F(P_F_MAMT, "mod amt") } });
    secs.push_back({ "DIGITAL FILTER", { L(P_DF_TYPE, "type", { "off", "low", "band", "high" }), F(P_DF_CUTOFF, "cutoff"),
                     F(P_DF_RES, "reso"), Sl(P_DF_MSRC, "mod source"), F(P_DF_MAMT, "mod amt") } });
    secs.push_back({ "VCF ENV", { F(P_FE_DELAY, "delay"), F(P_FE_A, "attack"), F(P_FE_D, "decay"), F(P_FE_S, "sustain"), F(P_FE_R, "release") } });
    secs.push_back({ "VCA ENV", { F(P_AE_A, "attack"), F(P_AE_D, "decay"), F(P_AE_S, "sustain"), F(P_AE_R, "release") } });
    secs.push_back({ "VCA", { F(P_A_ENVAMT, "env amt"), F(P_A_VELO, "velocity"), F(P_PAN, "pan"), Sl(P_PAN_MSRC, "pan mod"),
                     F(P_PAN_MAMT, "pan amt"), F(P_VOLUME, "master") } });
    {
        Sec s{ "WAVE ENVELOPE", {} };
        static const char *const T[8] = { "time 1", "time 2", "time 3", "time 4", "time 5", "time 6", "time 7", "time 8" };
        static const char *const Lv[8] = { "level 1", "level 2", "level 3", "level 4", "level 5", "level 6", "level 7", "level 8" };
        for (int k = 0; k < UM_NWENV; k++) { s.cols.push_back(F(P_WE_T1 + k, T[k])); s.cols.push_back(F(P_WE_L1 + k, Lv[k])); }
        s.cols.push_back(Sl(P_WE_KEYOFF, "key off", P_WE_LOOPSTART, "loop start"));
        s.cols.push_back(L(P_WE_LOOP, "loop", OFFON));
        secs.push_back(s);
    }
    {
        Sec s{ "FREE ENVELOPE", {} };
        static const char *const T[4] = { "time 1", "time 2", "time 3", "time 4" };
        static const char *const Lv[4] = { "level 1", "level 2", "level 3", "level 4" };
        for (int k = 0; k < UM_NFENV; k++) { s.cols.push_back(F(P_FR_T1 + k, T[k])); s.cols.push_back(F(P_FR_L1 + k, Lv[k])); }
        s.cols.push_back(L(P_FR_LOOP, "loop", { "off", "loop", "rel loop" }));
        secs.push_back(s);
    }
    for (int l = 0; l < 2; l++)
        secs.push_back({ "LFO " + juce::String(l + 1), { F(P_LFO(l, 0), "rate"), L(P_LFO(l, 1), "shape", { "sine", "triangle", "pulse", "random", "s&h" }),
                         Sl(P_LFO(l, 2), "clock"), F(P_LFO(l, 3), "delay"), F(P_LFO(l, 4), "symmetry"),
                         F(P_LFO(l, 5), "humanize"), L(P_LFO(l, 6), "sync", OFFON) } });
    secs.push_back({ "ARP", { L(P_AR_MODE, "mode", { "off", "normal", "one shot", "hold" }), Sl(P_AR_SYNC, "clock source", P_AR_CLOCK, "clock"),
                     F(P_AR_BPM, "speed"), Sl(P_AR_PATTERN, "pattern", P_AR_DIR, "direction"), F(P_AR_RANGE, "range") } });
    secs.push_back({ "GLOBAL", { L(P_VOICES, "voices", { "8", "16" }), L(P_QUALITY, "quality", { "eco 2x", "high 4x", "ultra 8x" }), F(P_VCM, "vcm") } });

    /* the sections into rows (as wide as the window lets them), each row spread to fill its width */
    const float avail = w - 2 * SIDE;
    std::vector<std::vector<size_t>> rows(1);
    float used = 0;
    for (size_t i = 0; i < secs.size(); i++) {
        float sw = secs[i].width();
        if (!rows.back().empty() && used + sw > avail) { rows.emplace_back(); used = 0; }
        used += sw;
        rows.back().push_back(i);
    }
    float y = head.getBottom() + 8.0f;
    const float rowH = (h - BOTTOM - y) / (float)rows.size();
    const float fh = juce::jlimit(90.0f, 170.0f, rowH - 96.0f);
    for (auto &row : rows) {
        float total = 0;
        for (auto i : row) total += secs[i].width();
        float stretch = avail / total;
        float x = SIDE;
        for (auto i : row) {
            auto &sc = secs[i];
            float sw = sc.width() * stretch;
            bands.push_back({ { x, y, sw, rowH }, sc.title });
            float cx = x + 8.0f * stretch, cy = y + 46.0f;
            for (auto &c : sc.cols) {
                float cw = (c.kind == 0 ? FW : c.kind == 1 ? LW : SW) * stretch;
                if (c.kind == 0) {
                    auto f = std::make_unique<PFader>(shell, [p = c.p] { return p; }, c.l);
                    /* two caps went missing over the years */
                    f->bare = (sc.title == "OSC 2" && c.l == "phase") || (sc.title == "WAVE ENVELOPE" && c.l == "time 7");
                    f->setBounds((int)std::lround(cx + cw * 0.5f - FW * 0.5f), (int)cy, (int)FW, (int)fh);
                    slots.push_back(f->track().translated((float)f->getX(), (float)f->getY()).expanded(0.0f, 6.0f));
                    labels.push_back({ { cx + cw * 0.5f, cy + fh + 30.0f }, c.l });
                    addAndMakeVisible(*f); ctrls.push_back(std::move(f));
                } else if (c.kind == 1) {
                    auto l = std::make_unique<PLeds>(shell, c.p, c.l, c.names);
                    l->setBounds((int)(cx + 4), (int)(cy + 26), (int)(cw - 6), (int)(PLeds::ROW * (float)c.names.size()) + 4);
                    labels.push_back({ { cx + cw * 0.5f, cy + 14.0f }, c.l });
                    addAndMakeVisible(*l); ctrls.push_back(std::move(l));
                } else {
                    auto s1 = std::make_unique<PSelect>(shell, [p = c.p] { return p; }, c.l);
                    s1->setBounds((int)(cx + 6), (int)(cy + 24), (int)(cw - 14), 40);
                    labels.push_back({ { cx + cw * 0.5f, cy + 14.0f }, c.l });
                    addAndMakeVisible(*s1); ctrls.push_back(std::move(s1));
                    if (c.p2 >= 0) {
                        auto s2 = std::make_unique<PSelect>(shell, [p = c.p2] { return p; }, c.l2);
                        s2->setBounds((int)(cx + 6), (int)(cy + 108), (int)(cw - 14), 40);
                        labels.push_back({ { cx + cw * 0.5f, cy + 98.0f }, c.l2 });
                        addAndMakeVisible(*s2); ctrls.push_back(std::move(s2));
                    }
                }
                cx += cw;
            }
            x += sw;
        }
        y += rowH;
    }
    setSize((int)w, (int)h);
}

void Palette::paint(juce::Graphics &g)
{
    float sc = juce::jlimit(1.0f, 2.5f, std::ceil(g.getInternalContext().getPhysicalPixelScaleFactor() * 2.0f) / 2.0f);
    if (!bg.isValid() || bgScale < sc - 0.01f) {
        /* the same blue steel with its flake; where hands go to the faders, a little polish and a fingerprint or two
           (never on a cap: the caps are drawn on top) */
        std::vector<juce::Rectangle<float>> wear;
        std::vector<um_art::Print> prints;
        for (size_t k = 0; k < bands.size(); k += 3) wear.push_back(bands[k].r.reduced(bands[k].r.getWidth() * 0.3f, 60.0f));
        for (size_t k = 1; k < bands.size(); k += 4)
            prints.push_back({ { bands[k].r.getCentreX() + 30.0f, bands[k].r.getBottom() - 34.0f }, 8.5f, 0.3f * (float)k, (juce::uint32)(40 + k) });
        auto coat = um_art::paint((int)w, (int)h, sc, C_COAT, 0x7B3u, um_art::LAMP, wear, prints, nullptr, 0.8f, 0.3f);
        bg = juce::Image(juce::Image::RGB, (int)std::lround(w * sc), (int)std::lround(h * sc), false);
        juce::Graphics b(bg);
        b.addTransform(juce::AffineTransform::scale(sc));
        b.fillAll(Colour(0xff0a0a0c));
        juce::Path unit;
        unit.addRoundedRectangle(3.0f, 3.0f, w - 6.0f, h - 8.0f, 18.0f);
        {
            juce::Graphics::ScopedSaveState ss(b);
            b.reduceClipRegion(unit);
            b.drawImage(coat, { 0, 0, w, h });
            juce::ColourGradient top(Colour(0x40ffffff), 0, 4, Colour(0x00ffffff), 0, 26, false);
            b.setGradientFill(top); b.fillRect(0.0f, 0.0f, w, 26.0f);
            juce::ColourGradient bot(Colour(0x00000000), 0, h - 34, Colour(0x70000000), 0, h - 4, false);
            b.setGradientFill(bot); b.fillRect(0.0f, h - 34.0f, w, 34.0f);
        }
        b.setColour(Colour(0xa0000000)); b.strokePath(unit, juce::PathStrokeType(2.0f));
        for (auto c : { juce::Point<float>(24, 24), juce::Point<float>(w - 24, 24), juce::Point<float>(24, h - 28), juce::Point<float>(w - 24, h - 28) })
            um_art::screw(b, c, 8.0f, (juce::uint32)(c.x * 3 + c.y), true);
        /* years of use: the coat chipped at a few frame corners, a scratch here and there where a cap was pushed past */
        juce::Random rnd(0x5EEDu);
        for (size_t k = 0; k < bands.size(); k++) {
            if (k % 4 == 1) {
                const int cn = (int)((k / 4) % 4);
                auto r = bands[k].r.reduced(8.0f);
                float cw = 14.0f + 8.0f * rnd.nextFloat(), chh = 10.0f + 6.0f * rnd.nextFloat();
                juce::Rectangle<float> cr(cn & 1 ? r.getRight() - cw : r.getX(), cn & 2 ? r.getBottom() - chh : r.getY(), cw, chh);
                um_art::chip(b, cr, cn, (juce::uint32)(0xC10u + k));
            }
            if (k % 4 == 2) um_art::scratch(b, { bands[k].r.getX() + bands[k].r.getWidth() * (0.25f + 0.5f * rnd.nextFloat()), bands[k].r.getBottom() - 42.0f },
                                             -0.2f + 0.4f * rnd.nextFloat(), 18.0f + 30.0f * rnd.nextFloat(), 0.15f, 0.35f, (juce::uint32)(0x5C0u + k));
        }
        /* the style of the panel: a double white frame round it all, the sections in thick white, their names on
           white plates in the blue */
        {
            auto outer = juce::Rectangle<float>(14, 14, w - 28, h - 32);
            b.setColour(Colour(0x40000000)); b.drawRoundedRectangle(outer.translated(0.8f, 1.2f), 14.0f, 6.0f);
            b.setColour(C_INK); b.drawRoundedRectangle(outer, 14.0f, 6.0f);
            b.setColour(C_INK.withAlpha(0.85f)); b.drawRoundedRectangle(outer.reduced(10.0f), 9.0f, 1.6f);
        }
        for (auto &bd : bands) {
            auto r = bd.r.reduced(8.0f);
            b.setColour(Colour(0x38000000)); b.drawRoundedRectangle(r.translated(0.8f, 1.2f), 10.0f, 3.5f);
            b.setColour(C_INK); b.drawRoundedRectangle(r, 10.0f, 3.5f);
            auto f = Fonts::get().heading(21.0f);
            float tw = juce::GlyphArrangement::getStringWidth(f, bd.title);
            auto plate = juce::Rectangle<float>(r.getX() + 14.0f, r.getY() - 14.0f, tw + 26.0f, 28.0f);
            b.setColour(Colour(0x40000000)); b.fillRoundedRectangle(plate.translated(0.8f, 1.2f), 14.0f);
            b.setColour(C_INK); b.fillRoundedRectangle(plate, 14.0f);
            b.setFont(f);
            b.setColour(C_COAT.darker(0.3f)); b.drawSingleLineText(bd.title, (int)(plate.getX() + 13), (int)(plate.getCentreY() + 7.5f));
        }
        /* the head: the name, the display's bezel, PANEL */
        {
            auto r = head;
            b.setColour(C_INK); b.drawRoundedRectangle(r, 8.0f, 3.5f);
            b.setFont(Fonts::get().heading(84.0f));
            b.setColour(Colour(0xffe8392a)); b.drawSingleLineText("///", (int)(r.getX() + 26), (int)(r.getCentreY() + 30));
            b.setFont(Fonts::get().heading(30.0f));
            b.setColour(C_INK); b.drawSingleLineText("U N F A S S B A R", (int)(r.getX() + 110), (int)(r.getCentreY() + 2));
            b.setFont(Fonts::get().print(18.0f));
            b.setColour(C_INK); b.drawSingleLineText("f a d e r   p a g e", (int)(r.getX() + 112), (int)(r.getCentreY() + 32));
            um_art::recess(b, display.getBounds().toFloat().expanded(9.0f, 8.0f), 6.0f, 5.0f);
            b.setColour(Colour(0xff030406)); b.fillRoundedRectangle(display.getBounds().toFloat().expanded(5.0f, 4.0f), 3.0f);
            auto pf = Fonts::get().print(18.0f);
            b.setFont(pf);
            auto c = back.getBounds().toFloat().getCentre();
            float tw = juce::GlyphArrangement::getStringWidth(pf, "panel");
            b.setColour(C_INK); b.drawSingleLineText("panel", (int)std::lround(c.x - tw * 0.5f), (int)std::lround(c.y + 56.0f));
        }
        /* each fader's slot: cut into the steel, its scale printed beside it in white, rubbed thin where thumbs go */
        for (size_t k = 0; k < slots.size(); k++) {
            auto s = slots[k];
            um_art::recess(b, s.expanded(2.5f, 1.5f), 3.0f, 3.0f);
            um_art::sliderSlot(b, s);
            const float worn = 0.55f + 0.45f * rnd.nextFloat();
            for (int q = 0; q <= 10; q++) {
                float yy = s.getY() + 6.0f + (s.getHeight() - 12.0f) * (float)q / 10.0f;
                float len = (q % 5 == 0) ? 10.0f : 6.0f;
                float a = (q >= 3 && q <= 7) ? worn * (0.75f + 0.25f * rnd.nextFloat()) : 0.9f + 0.1f * rnd.nextFloat();
                b.setColour(Colour(0x30000000).withMultipliedAlpha(a)); b.drawLine(s.getX() - 6.0f - len + 0.4f, yy + 0.6f, s.getX() - 6.0f + 0.4f, yy + 0.6f, 1.4f);
                b.setColour(C_INK.withAlpha(0.85f * a)); b.drawLine(s.getX() - 6.0f - len, yy, s.getX() - 6.0f, yy, (q % 5 == 0) ? 1.8f : 1.2f);
            }
            b.setColour(Colour(0x24301e08));
            b.fillEllipse(s.getCentreX() - 4.0f, s.getBottom() - 6.0f, 8.0f, 5.0f);
        }
        auto f = Fonts::get().print(17.0f);
        b.setFont(f);
        for (auto &l : labels) {
            float tw = juce::GlyphArrangement::getStringWidth(f, l.s);
            b.setColour(Colour(0x30000000)); b.drawSingleLineText(l.s, (int)std::lround(l.at.x - tw * 0.5f + 0.5f), (int)std::lround(l.at.y + 0.7f));
            b.setColour(C_INK); b.drawSingleLineText(l.s, (int)std::lround(l.at.x - tw * 0.5f), (int)std::lround(l.at.y));
        }
        bgScale = sc;
    }
    g.drawImage(bg, { 0, 0, w, h });
}

void Palette::tick()
{
    display.refresh();
    back.refresh();
    for (auto &c : ctrls) if (c->changed()) c->repaint();
}
