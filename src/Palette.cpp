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
#include "../common/SwtdPicture.h"

using namespace um_ui;
using juce::Colour;

namespace {
/* the same blue steel as the panel, a little darker (a second unit beside it), the same white print */
const Colour C_COAT(0xff0f3f7e), C_INK(0xfff1f3f7), C_LED(0xffff3b22), C_LINE(0xc8e9edf5), C_SCR(0xffe9eef7);
constexpr float FW = 58.0f, LW = 108.0f, SW = 150.0f;   /* a fader's column, an LED list's, a window's */
constexpr float PAD = 24.0f;                /* (room between a section's frame and its first and last column) */
constexpr float SIDE = 40.0f, UTOP = 10.0f, HEADH = 130.0f, BOTTOM = 26.0f;
juce::String titled(const juce::String &s)
{
    if (s == "s&h" || s == "vcm") return s.toUpperCase();
    juce::String o; bool up = true;
    for (auto c : s) { o += up ? juce::String::charToString(juce::CharacterFunctions::toUpperCase(c)) : juce::String::charToString(c); up = c == ' '; }
    return o.replace("Pm ", "PM ").replace("Wm ", "WM ").replace("Asic", "ASIC");
}
juce::uint32 hashOf(const juce::String &s, int x, int y) { return (juce::uint32)s.hashCode() * 2654435761u ^ (juce::uint32)(x * 73856093 ^ y * 19349663); }
}

/* --------------------------------------------------------------------------------- controls --- */
void PFader::paint(juce::Graphics &g)
{
    auto t = track();
    float y = t.getBottom() - norm() * t.getHeight();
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
    um_art::part(g, (um_art::PartId)(um_art::CAP0 + (hs >> 3) % 4u), { t.getCentreX() + jx, y }, 96.0f, 0.5f, 1.0f, tilt);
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
    g.setFont(Fonts::get().text(20.0f));
    for (int i = 0; i < names.size(); i++) {
        float y = 10.0f + ROW * (float)i;
        const juce::Point<float> c(12.0f, y);
        um_art::part(g, um_art::LED0, c, 27.0f, 0.5f);
        if (i == sel) {
            juce::ColourGradient h(C_LED.withAlpha(0.5f), c.x, c.y, C_LED.withAlpha(0.0f), c.x + 11.0f, c.y, true);
            h.addColour(0.4, C_LED.withAlpha(0.2f));
            g.setGradientFill(h); g.fillEllipse(c.x - 11.0f, c.y - 11.0f, 22.0f, 22.0f);
            um_art::part(g, um_art::LED1, c, 27.0f, 0.5f);
        }
        g.setColour(i == sel ? C_INK : C_INK.withAlpha(0.62f));
        g.drawFittedText(titled(names[i]), juce::Rectangle<float>(27.0f, y - 11.0f, (float)getWidth() - 27.0f, 22.0f).toNearestInt(), juce::Justification::centredLeft, 1, 0.7f);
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
    /* a small screen, set into the steel (its bezel is in the page's photograph) */
    auto r = getLocalBounds().toFloat().reduced(3.0f);
    g.setColour(Colour(0xc005060a)); g.fillRoundedRectangle(r, 2.5f);   /* (its screen lit: the room shows in the glass only faintly) */
    juce::String t = index() >= 0 ? umValueText(index(), value()) : juce::String();
    g.setFont(Fonts::get().text(22.0f));
    g.setColour(C_SCR); g.drawFittedText(t, r.reduced(9, 0).toNearestInt(), juce::Justification::centredLeft, 1, 0.7f);
    juce::Path p; float x = r.getRight() - 12, y = r.getCentreY();
    p.addTriangle(x - 4, y - 2, x + 4, y - 2, x, y + 3);
    g.setColour(C_SCR.withAlpha(0.45f)); g.fillPath(p);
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
    back.legend = "PANEL";
    addAndMakeVisible(back);
}

void Palette::layout(float width, float height)
{
    ctrls.clear(); bands.clear(); labels.clear(); slots.clear(); windows.clear();
    bg = {}; bgScale = 0;
    w = width; h = height;
    head = { SIDE, UTOP + 14.0f, w - 2 * SIDE, HEADH - 12.0f };
    {
        const float vw = 560.0f, vh = 96.0f;
        display.setBounds((int)std::lround(head.getCentreX() - vw * 0.5f), (int)std::lround(head.getCentreY() - vh * 0.5f), (int)vw, (int)vh);
        float bx = head.getRight() - 90.0f, by = head.getCentreY();
        back.setBounds(juce::Rectangle<float>(Button::KW + 2 * Button::KM, Button::KH + 2 * Button::KM).withCentre({ bx, by }).toNearestInt());
    }
    struct Col { int kind; int p; juce::String l; juce::StringArray names; int p2; juce::String l2; };
    auto F = [](int p, const char *l) { return Col{ 0, p, l, {}, -1, {} }; };
    auto L = [](int p, const char *l, juce::StringArray n) { return Col{ 1, p, l, std::move(n), -1, {} }; };
    auto Sl = [](int p, const char *l, int p2 = -1, const char *l2 = "") { return Col{ 2, p, l, {}, p2, l2 }; };
    struct Sec { juce::String title; std::vector<Col> cols; float width() const {
        float x = 2 * PAD; for (auto &c : cols) x += c.kind == 0 ? FW : c.kind == 1 ? LW : SW; return x; } };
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
    secs.push_back({ "GLOBAL", { L(P_VOICES, "voices", { "8", "16" }), L(P_QUALITY, "quality", { "eco 2x", "high 4x", "ultra 8x" }), F(P_VLIMIT, "limit"), F(P_VCM, "vcm") } });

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
    const float fh = juce::jlimit(90.0f, 270.0f, rowH - 114.0f);
    for (auto &row : rows) {
        float total = 0;
        for (auto i : row) total += secs[i].width();
        float stretch = avail / total;
        float x = SIDE;
        for (auto i : row) {
            auto &sc = secs[i];
            float sw = sc.width() * stretch;
            bands.push_back({ { x, y, sw, rowH }, sc.title });
            float cx = x + PAD * stretch, cy = y + 60.0f;
            for (auto &c : sc.cols) {
                float cw = (c.kind == 0 ? FW : c.kind == 1 ? LW : SW) * stretch;
                if (c.kind == 0) {
                    auto f = std::make_unique<PFader>(shell, [p = c.p] { return p; }, c.l);
                    /* two caps went missing over the years */
                    f->bare = (sc.title == "OSC 2" && c.l == "phase") || (sc.title == "WAVE ENVELOPE" && c.l == "time 7");
                    f->setBounds((int)std::lround(cx + cw * 0.5f - FW * 0.5f), (int)cy, (int)FW, (int)fh); f->setBounds(f->getBounds().expanded(PFader::MX, PFader::MY));
                    slots.push_back(f->track().translated((float)f->getX(), (float)f->getY()).expanded(0.0f, 6.0f));
                    labels.push_back({ { cx + cw * 0.5f, cy + fh + 28.0f }, c.l });
                    addAndMakeVisible(*f); ctrls.push_back(std::move(f));
                } else if (c.kind == 1) {
                    auto l = std::make_unique<PLeds>(shell, c.p, c.l, c.names);
                    l->setBounds((int)(cx + 4), (int)(cy + 26), (int)(cw - 6), (int)(PLeds::ROW * (float)c.names.size()) + 4);
                    labels.push_back({ { cx + cw * 0.5f, cy + 16.0f }, c.l });
                    addAndMakeVisible(*l); ctrls.push_back(std::move(l));
                } else {
                    auto s1 = std::make_unique<PSelect>(shell, [p = c.p] { return p; }, c.l);
                    s1->setBounds((int)(cx + 6), (int)(cy + 24), (int)(cw - 14), 40);
                    windows.push_back(s1->getBounds().toFloat().reduced(3.0f));
                    labels.push_back({ { cx + cw * 0.5f, cy + 16.0f }, c.l });
                    addAndMakeVisible(*s1); ctrls.push_back(std::move(s1));
                    if (c.p2 >= 0) {
                        auto s2 = std::make_unique<PSelect>(shell, [p = c.p2] { return p; }, c.l2);
                        s2->setBounds((int)(cx + 6), (int)(cy + 108), (int)(cw - 14), 40);
                        windows.push_back(s2->getBounds().toFloat().reduced(3.0f));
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

/* the page's colours and its print, flat (the light comes in the 3D scene, as on the panel) */
void Palette::paintPrint(juce::Graphics &b) const
{
    b.fillAll(C_COAT);
    const Colour dark(0xff232427);
    for (auto &bd : bands) {
        auto r = bd.r.reduced(6.0f);
        b.setColour(dark); b.fillRoundedRectangle(r, 3.5f);
        b.setColour(C_INK); b.drawRoundedRectangle(r.reduced(2.2f), 3.0f, 4.4f);
        auto f = Fonts::get().text(29.0f).withExtraKerningFactor(0.07f);
        const float tw = juce::GlyphArrangement::getStringWidth(f, bd.title);
        b.setFont(f); b.drawSingleLineText(bd.title, (int)(r.getX() + 16), (int)(r.getY() + 33));
        b.fillRect(r.getX() + 16.0f, r.getY() + 38.0f, tw, 2.6f);
    }
    b.setFont(Fonts::get().heading(98.0f));
    b.setColour(Colour(0xffe2202c)); b.drawSingleLineText("///", (int)(head.getX() + 8), (int)(head.getCentreY() + 34));
    b.setFont(Fonts::get().heading(50.0f).withExtraKerningFactor(0.16f));
    b.setColour(C_INK); b.drawSingleLineText("UNFASSBAR", (int)(head.getX() + 134), (int)(head.getCentreY() + 6));
    b.setFont(Fonts::get().text(28.0f).withExtraKerningFactor(0.16f));
    b.setColour(Colour(0xffee3a40)); b.drawSingleLineText("FADER PAGE", (int)(head.getX() + 136), (int)(head.getCentreY() + 37));
    b.setColour(C_INK);
    for (auto &s : slots)
        for (int q = 0; q <= 10; q++) {
            const float yy = s.getY() + 6.0f + (s.getHeight() - 12.0f) * (float)q / 10.0f, len = (q % 5 == 0) ? 10.0f : 6.0f;
            b.drawLine(s.getX() - 7.0f - len, yy, s.getX() - 7.0f, yy, (q % 5 == 0) ? 2.0f : 1.4f);
        }
    auto f = Fonts::get().text(22.0f);
    for (auto &l : labels) {
        /* (no wider than the room to its neighbours on the same line: squeezed a little, never into them) */
        float room = 1.0e6f;
        for (auto &o : labels) if (&o != &l && std::abs(o.at.y - l.at.y) < 4.0f && std::abs(o.at.x - l.at.x) > 1.0f) room = std::min(room, std::abs(o.at.x - l.at.x) - 9.0f);
        const auto t = titled(l.s);
        const float tw = juce::GlyphArrangement::getStringWidth(f, t);
        b.setFont(tw > room ? f.withHorizontalScale(juce::jmax(0.7f, room / tw)) : f);
        b.drawText(t, juce::Rectangle<float>(l.at.x - 100.0f, l.at.y - 20.0f, 200.0f, 26.0f), juce::Justification::centred, false);
    }
}

std::vector<Bake> Palette::bakeParts() const
{
    std::vector<Bake> v;
    for (auto &s : slots) v.push_back({ "slot", s });
    for (auto &s : windows) v.push_back({ "window", s.expanded(3.0f) });
    for (auto &c : ctrls) if (auto *l = dynamic_cast<PLeds *>(c.get())) v.push_back({ "text", l->getBounds().toFloat() });   /* (written by the plugin: no hair across it) */
    v.push_back({ "window", display.getBounds().toFloat().expanded(9.0f, 8.0f) });
    v.push_back({ "key", juce::Rectangle<float>(Button::KW, Button::KH).withCentre(back.getBounds().toFloat().getCentre()) });
    return v;
}

void Palette::paint(juce::Graphics &g)
{
    const float sc = juce::jlimit(0.2f, 2.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
    if (!bg.isValid() || std::abs(bgScale - sc) > 0.004f) {
        bg = swtd::picture(juce::Image::RGB, (int)std::lround(w * sc), (int)std::lround(h * sc), true);
        juce::Graphics b(bg);
        b.addTransform(juce::AffineTransform::scale(sc));
        um_art::baked(b, um_art::FADERS, { 0, 0, w, h });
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
