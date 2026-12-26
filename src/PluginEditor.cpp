/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (UNFASSBAR M) */
/* What the panel's parts do: the fonts, the controls (knobs, encoders, keys), the display and what it shows, the
 * mode keys' pages, the sounds (the list, stepping, STORE, COMPARE), the window (its size kept), the zoom. */
#include "PluginEditor.h"
#include "SwtdGesture.h"
#include "SwtdMidiLearn.h"
#include "SwtdPresets.h"
#include "PatchFolderIO.h"
#include "BinaryData.h"
#include "Art.h"
#include <cmath>
#include <complex>

using namespace um_ui;
using juce::Colour;

namespace {
constexpr float PI = 3.14159265f;
float physScale(juce::Graphics &g) { return juce::jlimit(1.0f, 3.0f, std::ceil(g.getInternalContext().getPhysicalPixelScaleFactor() * 2.0f) / 2.0f); }
/* the display's colours: white on black, the red of the panel's print for what moves */
const Colour D_BG(0xff05070b), D_INK(0xffe9eef7), D_DIM(0xff7d8796), D_FAINT(0xff2a313c), D_RED(0xffff4b3a), D_BLUE(0xff7fb4ff);
bool isTime(int p)
{
    return p == P_FE_DELAY || p == P_FE_A || p == P_FE_D || p == P_FE_R || p == P_AE_A || p == P_AE_D || p == P_AE_R ||
           (p >= P_WE_T1 && p < P_WE_T1 + UM_NWENV) || (p >= P_FR_T1 && p < P_FR_T1 + UM_NFENV);
}
} // namespace

/* ------------------------------------------------------------------------------------ fonts --- */
static Fonts *fonts = nullptr;
Fonts &Fonts::get()
{
    if (fonts == nullptr) {
        fonts = new Fonts();
        fonts->label = juce::Typeface::createSystemTypefaceFor(BinaryData::PoppinsMedium_ttf, BinaryData::PoppinsMedium_ttfSize);
        fonts->title = juce::Typeface::createSystemTypefaceFor(BinaryData::PoppinsBold_ttf, BinaryData::PoppinsBold_ttfSize);
        fonts->ui = juce::Typeface::createSystemTypefaceFor(BinaryData::BarlowCondensedSemiBold_ttf, BinaryData::BarlowCondensedSemiBold_ttfSize);
        fonts->mono = juce::Typeface::createSystemTypefaceFor(BinaryData::AnonymousProBold_ttf, BinaryData::AnonymousProBold_ttfSize);
    }
    return *fonts;
}
void Fonts::release() { delete fonts; fonts = nullptr; }
UiResources::~UiResources() { Fonts::release(); um_art::releaseCaches(); }
juce::Font Fonts::print(float h) const { return juce::Font(juce::FontOptions(label).withHeight(h)).withExtraKerningFactor(0.02f); }
juce::Font Fonts::heading(float h) const { return juce::Font(juce::FontOptions(title).withHeight(h)).withExtraKerningFactor(0.04f); }
juce::Font Fonts::text(float h) const { return juce::Font(juce::FontOptions(ui).withHeight(h)).withExtraKerningFactor(0.02f); }

/* ---------------------------------------------------------------------------------- control --- */
Control::Control(Shell &s, std::function<int()> t, juce::String l) : label(std::move(l)), target(std::move(t)), shell(s) {}

float Control::value() const { int i = index(); return i >= 0 ? shell.proc.value(i) : 0.0f; }
float Control::norm() const
{
    int i = index();
    if (i < 0) return 0.5f;
    float lo = um_param_min(i), hi = um_param_max(i);
    return hi > lo ? (value() - lo) / (hi - lo) : 0.0f;
}
void Control::setValue(float v)
{
    int i = index();
    if (i < 0) return;
    shell.proc.setValue(i, v);
    shell.touched(i);
}
void Control::setNorm(float f)
{
    int i = index();
    if (i < 0) return;
    f = juce::jlimit(0.0f, 1.0f, f);
    float lo = um_param_min(i), hi = um_param_max(i);
    setValue(lo + f * (hi - lo));
}
bool Control::hostMenu(const juce::MouseEvent &e)
{
    menuClick = e.mods.isPopupMenu();
    if (!menuClick) return false;
    shell.showHostMenu(index());
    return true;
}
void Control::begin() { int i = index(); if (i >= 0) { swtd::gestureBegin(shell.proc.param(i)); shell.touched(i); } }
void Control::end() { int i = index(); if (i >= 0) swtd::gestureEnd(shell.proc.param(i)); }
bool Control::changed()
{
    float v = value();
    int i = index();
    if (v == drawn && i == drawnIndex) return false;
    drawn = v; drawnIndex = i;
    return true;
}
void Control::resetToDefault()
{
    int i = index();
    if (i < 0) return;
    auto *p = shell.proc.param(i);
    begin();
    setValue(p->convertFrom0to1(p->getDefaultValue()));
    end();
}

juce::String um_ui::bakeText(int w, int h, const std::vector<Bake> &parts)
{
    juce::String t; t << "{ \"w\": " << w << ", \"h\": " << h << ", \"parts\": [";
    for (size_t i = 0; i < parts.size(); i++) {
        auto &p = parts[i];
        auto n = [](float x) { return juce::String(juce::roundToInt(x * 10.0f) / 10.0, 1); };
        t << (i ? ",\n" : "\n") << "  [\"" << p.type << "\", " << n(p.r.getX()) << ", " << n(p.r.getY()) << ", " << n(p.r.getWidth()) << ", " << n(p.r.getHeight()) << "]";
    }
    return t + "\n] }\n";
}

/* ------------------------------------------------------------------------------------- knob --- */
Knob::Knob(Shell &s, std::function<int()> t, juce::String l, KnobKind k) : Control(s, std::move(t), std::move(l)), kind(k) {}

bool Knob::hitTest(int x, int y)
{
    juce::Point<float> q((float)x, (float)y);
    const float d = q.getDistanceFrom(getLocalBounds().toFloat().getCentre());
    return d < R() + 3.0f && d >= holeR;
}

/* a line milled into the cap, from near its edge over the chamfer, filled with paint: the wall nearer the lamp in
   shadow, the far one catching it; the paint a little darker where it runs over the edge */
static void capLine(juce::Graphics &g, juce::Point<float> c, float a, float r0, float r1, float w, Colour paint, bool dark)
{
    const float sx = std::sin(a), sy = -std::cos(a);
    auto at = [&](float rr) { return juce::Point<float>(c.x + sx * rr, c.y + sy * rr); };
    auto bar = [&](float wd, juce::Point<float> o) { juce::Path p; p.startNewSubPath(at(r0) + o); p.lineTo(at(r1) + o); juce::Path q; juce::PathStrokeType(wd, juce::PathStrokeType::curved, juce::PathStrokeType::butt).createStrokedPath(q, p); q.addEllipse(juce::Rectangle<float>(wd, wd).withCentre(at(r0) + o)); return q; };
    g.setColour(juce::Colours::black.withAlpha(dark ? 0.75f : 0.45f)); g.fillPath(bar(w + 1.1f, { -0.25f, -0.35f }), juce::AffineTransform());
    g.setColour(juce::Colours::white.withAlpha(dark ? 0.20f : 0.85f)); g.fillPath(bar(w + 0.5f, { 0.35f, 0.5f }));
    const auto a0 = at(r0), a1 = at(r1);
    juce::ColourGradient gr(paint, a0.x, a0.y, paint.darker(dark ? 0.45f : 0.0f), a1.x, a1.y, false);
    gr.addColour(0.80, paint);
    g.setGradientFill(gr); g.fillPath(bar(w, {}));
}
void Knob::paint(juce::Graphics &g)
{
    const auto c = getLocalBounds().toFloat().getCentre();
    const float a = (-0.75f + 1.5f * norm()) * PI, r = R();
    const bool silver = kind == KN_SILVER || kind == KN_CUTOFF;
    if (kind == KN_RING) capLine(g, c, a, r * 0.80f, r * 0.985f, 3.6f, Colour(0xffeceef1), true);
    else capLine(g, c, a, r * (r < 40 ? 0.56f : 0.66f), r * 0.985f, r < 40 ? 3.2f : 3.8f, silver ? Colour(0xff17181b) : Colour(0xffeceef1), !silver);
}
void Knob::mouseDown(const juce::MouseEvent &e)
{
    if (index() < 0) return;
    if (hostMenu(e)) return;
    startV = norm(); begin();
}
void Knob::mouseDrag(const juce::MouseEvent &e)
{
    if (index() < 0 || menuClick) return;
    float range = e.mods.isShiftDown() ? 1400.0f : 300.0f;
    int i = index();
    if (um_param_info(i)->kind == PK_CHOICE) range = juce::jmax(range * 0.5f, um_param_max(i) * 22.0f);
    setNorm(startV + (float)(e.getDistanceFromDragStartX() - e.getDistanceFromDragStartY()) / range);
}
void Knob::mouseUp(const juce::MouseEvent &) { if (index() >= 0 && !menuClick) end(); menuClick = false; }
void Knob::mouseDoubleClick(const juce::MouseEvent &e) { if (!e.mods.isPopupMenu()) resetToDefault(); }
void Knob::mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &w)
{
    int i = index();
    if (i < 0 || w.deltaY == 0) return;
    begin(); setValue(value() + ((float) swtd::wheelSteps(this, w)) * (std::abs(w.deltaY) > 0.3f ? 3.0f : 1.0f)); end();
}

/* ---------------------------------------------------------------------------------- encoder --- */
void Encoder::paint(juce::Graphics &g)
{
    /* endless: a dimple drilled into the cap instead of a line, so that its turning shows */
    const auto c = getLocalBounds().toFloat().getCentre();
    const float R = KNOB_R[kind], rr = R > 40 ? 5.2f : 3.8f;
    const bool silver = kind == KN_SILVER;
    juce::Point<float> d(c.x + std::sin(angle) * R * 0.70f, c.y - std::cos(angle) * R * 0.70f);
    juce::ColourGradient dim(silver ? Colour(0xff3c3e43) : Colour(0xff040405), d.x - rr * 0.6f, d.y - rr * 0.7f, silver ? Colour(0xffd9dbde) : Colour(0xff4b4c50), d.x + rr * 0.7f, d.y + rr * 0.8f, false);
    g.setGradientFill(dim); g.fillEllipse(d.x - rr, d.y - rr, rr * 2, rr * 2);
    g.setColour(juce::Colours::black.withAlpha(0.35f)); g.drawEllipse(d.x - rr, d.y - rr, rr * 2, rr * 2, 0.7f);
}
void Encoder::step(int d, bool fine) { angle += (float)d * 0.21f; repaint(); if (onStep) onStep(d, fine); }
void Encoder::mouseDown(const juce::MouseEvent &e)
{
    if (e.mods.isPopupMenu()) { if (param) shell.showHostMenu(param()); return; }
    acc = 0; lastY = 0;
    if (const int p = param ? param() : -1; p >= 0) grip.take(shell.proc.param(p));   /* (one gesture from the press to the release) */
}
void Encoder::mouseDrag(const juce::MouseEvent &e)
{
    if (e.mods.isPopupMenu()) return;
    float y = (float)(e.getDistanceFromDragStartX() - e.getDistanceFromDragStartY());
    acc += y - lastY; lastY = y;
    const float det = e.mods.isShiftDown() ? 26.0f : 7.0f;
    while (acc >= det) { acc -= det; step(1, e.mods.isShiftDown()); }
    while (acc <= -det) { acc += det; step(-1, e.mods.isShiftDown()); }
}
void Encoder::mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &w) 
{
    const int n = swtd::wheelSteps(this, w);
    if (n == 0) return;
    if (const int p = param ? param() : -1; p >= 0) swtd::gestureTouch(this, shell.proc.param(p));
    step(n, false);
}

/* ----------------------------------------------------------------------------------- button --- */
bool Button::hitTest(int x, int y)
{
    auto c = getLocalBounds().toFloat().getCentre();
    if (ledOnly) return getLocalBounds().contains(x, y);
    return juce::Rectangle<float>(KW + 2 * FRAME, KH + 2 * FRAME).withCentre(c).contains((float)x, (float)y);
}
/* a soft light: the shape drawn again and again, each time wider and fainter */
static void bloom(juce::Graphics &g, const juce::Path &p, Colour c, float reach, float strength)
{
    for (int k = 7; k >= 1; k--) {
        const float t = (float)k / 7.0f;
        g.setColour(c.withAlpha(strength * (1.0f - t) * (1.0f - t) * 0.5f + strength * 0.02f));
        g.strokePath(p, juce::PathStrokeType(reach * 2.0f * t, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
}
void Button::paint(juce::Graphics &g)
{
    const auto c = getLocalBounds().toFloat().getCentre();
    const float l = lit ? lit() : 0.0f;
    shown = l;
    const Colour glow(0xffff3418);
    if (ledOnly) {
        if (l > 0.01f) {
            const float q = (float)getWidth() * 0.5f - 1.0f;
            juce::ColourGradient h(glow.withAlpha(0.50f * l), c.x, c.y, glow.withAlpha(0.0f), c.x + q, c.y, true);
            h.addColour(0.30, glow.withAlpha(0.24f * l)); h.addColour(0.62, glow.withAlpha(0.06f * l));
            g.setGradientFill(h); g.fillEllipse(c.x - q, c.y - q, q * 2, q * 2);
            um_art::part(g, um_art::LED1, c, 30.0f, 0.5f, l);
        }
        return;
    }
    const auto cap = juce::Rectangle<float>(KW, KH).withCentre(c);
    juce::Path key; key.addRoundedRectangle(cap, 6.0f);
    if (l > 0.01f) {
        {   /* the lamp under it shines out of the gap onto the steel (never over the cap) */
            juce::Graphics::ScopedSaveState ss(g);
            juce::Path out; out.addRectangle(getLocalBounds().toFloat()); out.addPath(key); out.setUsingNonZeroWinding(false);
            g.reduceClipRegion(out);
            bloom(g, key, glow, 19.0f, 0.34f * l);
            g.setColour(Colour(0xffff6a48).withAlpha(0.85f * l)); g.strokePath(key, juce::PathStrokeType(2.6f));
        }
        /* and a breath of it through the silicone, most in the middle */
        juce::Graphics::ScopedSaveState ss(g);
        g.reduceClipRegion(key);
        g.addTransform(juce::AffineTransform::scale(1.0f, 0.50f, c.x, c.y));
        juce::ColourGradient in(glow.withAlpha(0.42f * l), c.x, c.y, glow.withAlpha(0.07f * l), c.x + KW * 0.56f, c.y, true);
        in.addColour(0.5, glow.withAlpha(0.22f * l));
        g.setGradientFill(in); g.fillEllipse(juce::Rectangle<float>(KW * 1.3f, KW * 1.3f).withCentre(c));
    }
    if (down) {   /* (pressed: the cap in the steel's shadow) */
        juce::Graphics::ScopedSaveState ss(g);
        g.reduceClipRegion(key);
        g.setColour(juce::Colours::black.withAlpha(0.30f)); g.fillPath(key);
        g.setGradientFill(juce::ColourGradient(juce::Colours::black.withAlpha(0.55f), 0, cap.getY(), juce::Colours::transparentBlack, 0, cap.getY() + 9.0f, false)); g.fillPath(key);
    }
    /* its name */
    juce::Path t;
    if (legend == "<" || legend == ">") {
        const float d = legend == "<" ? -1.0f : 1.0f;
        juce::Path q; q.startNewSubPath(c.x - 11.0f * d, c.y); q.lineTo(c.x + 10.0f * d, c.y); q.startNewSubPath(c.x + 4.0f * d, c.y - 6.5f); q.lineTo(c.x + 11.0f * d, c.y); q.lineTo(c.x + 4.0f * d, c.y + 6.5f);
        juce::PathStrokeType(2.4f, juce::PathStrokeType::mitered, juce::PathStrokeType::butt).createStrokedPath(t, q);
    } else {
        auto f = Fonts::get().text(21.0f).withExtraKerningFactor(0.05f);
        const float tw = juce::GlyphArrangement::getStringWidth(f, legend);
        if (tw > KW - 12.0f) f = f.withHorizontalScale((KW - 12.0f) / tw);
        juce::GlyphArrangement ga;
        ga.addLineOfText(f, legend, 0, 0);
        ga.createPath(t);
        auto b = t.getBounds();
        t.applyTransform(juce::AffineTransform::translation(c.x - b.getCentreX(), c.y - b.getCentreY()));
    }
    if (l > 0.01f) bloom(g, t, glow, 7.0f, 0.55f * l);
    g.setColour(Colour(0xffd3d5d9).interpolatedWith(Colour(0xfffff3ec), l)); g.fillPath(t);
}
bool Button::refresh()
{
    float l = lit ? lit() : 0.0f;
    if (std::abs(l - shown) < 0.01f) return false;
    repaint();
    return true;
}
void Button::mouseDown(const juce::MouseEvent &e)
{
    if (e.mods.isPopupMenu()) {
        if (param && param() >= 0)
            if (auto *sh = findParentComponentOfClass<Shell>()) sh->showHostMenu(param());
        return;
    }
    down = true; repaint();
    if (onPress) onPress();
}
void Button::mouseUp(const juce::MouseEvent &) { down = false; repaint(); }

/* a part's full name: what its tooltip is headed with and looked up by (tools/manuals: M['unfassbar-m']['tips']) */
juce::String um_ui::tipName(const juce::Component &c)
{
    auto ofParam = [](int i) { return i >= 0 ? juce::String(um_param_info(i)->name) : juce::String(); };
    if (auto *k = dynamic_cast<const Control *>(&c)) return ofParam(k->index());
    if (auto *e = dynamic_cast<const Encoder *>(&c); e && e->param && isAssign(e->param())) {
        static const char *const N[NASSIGN] = { "PITCH", "WAVE", "CUTOFF", "PAN" };
        return "LFO TO " + juce::String(N[(-100 - e->param()) % NASSIGN]);
    }
    if (auto *e = dynamic_cast<const Encoder *>(&c)) return e->param ? ofParam(e->param()) : e->getName().toUpperCase();
    if (dynamic_cast<const Display *>(&c)) return "DISPLAY";
    if (auto *b = dynamic_cast<const Button *>(&c)) {
        const auto n = b->name;
        if (n.startsWith("arp ") || !b->param) {
            if (n.startsWith("lfo assign")) return "LFO " + n.getLastCharacters(1) + " ASSIGN";
            if (n.startsWith("mode ")) return n.substring(5) + " PAGES";
            if (n.startsWith("lfo led")) return {};                  /* (only blinks) */
            return n.replace("env led ", "").replace(" / ", " + ").replace("env select", "select").toUpperCase();
        }
        return ofParam(b->param());
    }
    return {};
}

/* ---------------------------------------------------------------------------------- display --- */
static juce::String shortVal(int p, float v) { return p >= 0 ? umValueText(p, v) : juce::String(); }
/* the arp's own tempo while the host's rules: turning SPEED changes nothing - the display says why */
static bool speedByHost(UmProcessor &P, int p) { return p == P_AR_BPM && (int)P.value(P_AR_SYNC) == AS_HOST; }

bool Display::refresh()
{
    auto &S = shell;
    auto &P = S.proc;
    juce::uint32 now = juce::Time::getMillisecondCounter();
    juce::String s;
    s << (int)S.sect << ":" << S.page << ":" << P.currentPatch() << ":" << (P.edited() ? 1 : 0) << (P.comparing ? 1 : 0);
    if (S.message.isNotEmpty() && now - S.messageAt < 1900) s << "|m" << S.message << S.message2;
    if (S.lastTouched >= 0 && now - S.touchedAt < 1600) s << "|t" << S.lastTouched << "=" << P.value(S.lastTouched);
    if (auto *pg = S.currentPage()) for (int k = 0; k < 4; k++) { if (pg->p[k] >= 0) s << "," << P.value(pg->p[k]); else if (isAssign(pg->p[k])) { auto a = S.assigned(pg->p[k]); s << "," << a.text << a.note; } }
    for (int k = 0; k < 2; k++) s << ";" << P.value(P_OSC(k, OP_WT)) << "/" << P.value(P_OSC(k, OP_WAVE)) << "/" << (int)std::lround(P.waveShown[k].load() * 4.0f);
    s << ";" << P.value(P_OSCMODE) << ";" << P.value(P_CUTOFF) << ";" << P.voices.load() << ";" << P.arpStep.load();
    if (S.sect == S_LFO || S.sect == S_ENV || S.sect == S_VCF || S.sect == S_ARP)
        for (int k = 0; k < UM_NPARAM; k++) if ((k >= P_DF_TYPE && k <= P_FR_LOOP) || (k >= P_L1_RATE && k <= P_AR_RANGE) || (k >= P_CUTOFF && k <= P_F_KEY)) s << "." << P.value(k);
    if (S.sect == S_LFO) for (int k = 0; k < 2; k++) s << "~" << (int)std::lround(P.lfoShown[k].load() * 20.0f);
    if (s == state) return false;
    state = s;
    repaint();
    return true;
}

void Display::wavetable(juce::Graphics &g, juce::Rectangle<float> r, int osc, bool live)
{
    auto &P = shell.proc;
    int t = (int)P.value(P_OSC(osc, OP_WT)), w = (int)P.value(P_OSC(osc, OP_WAVE));
    bool classic = (int)P.value(P_OSCMODE) == MODE_CLASSIC;
    float now = live && P.voices.load() > 0 ? P.waveShown[osc].load() : (float)w;
    float wave[UM_WAVELEN];
    const int NP = 64;
    if (w >= 61) {   /* a fixed wave: drawn large */
        um_table_wave(t, w, classic ? 1 : 0, wave);
        juce::Path p;
        for (int i = 0; i <= NP; i++) {
            float y = wave[(i * UM_WAVELEN / NP) % UM_WAVELEN];
            juce::Point<float> q(r.getX() + r.getWidth() * (float)i / NP, r.getCentreY() - y * r.getHeight() * 0.4f);
            if (i == 0) p.startNewSubPath(q); else p.lineTo(q);
        }
        g.setColour(D_RED); g.strokePath(p, juce::PathStrokeType(2.2f));
        return;
    }
    /* the table in depth: the first wave at the front, the last at the back; the one playing in red */
    const float dx = r.getWidth() * 0.28f, dy = r.getHeight() * 0.42f;
    const float ww = r.getWidth() - dx, hh = r.getHeight() - dy;
    auto line = [&](int wi, float k) {
        um_table_wave(t, wi, classic ? 1 : 0, wave);
        float ox = r.getX() + dx * k, oy = r.getBottom() - hh * 0.5f - dy * k;
        juce::Path p;
        for (int i = 0; i <= NP; i++) {
            float y = wave[(i * UM_WAVELEN / NP) % UM_WAVELEN];
            juce::Point<float> q(ox + ww * (float)i / NP, oy - y * hh * 0.42f);
            if (i == 0) p.startNewSubPath(q); else p.lineTo(q);
        }
        return p;
    };
    for (int wi = 60; wi >= 0; wi -= 3) {
        float k = (float)wi / 60.0f;
        g.setColour(D_INK.withAlpha(0.18f + 0.35f * (1.0f - k)));
        g.strokePath(line(wi, k), juce::PathStrokeType(1.0f));
    }
    int cur = (int)juce::jlimit(0.0f, 60.0f, classic ? std::floor(now) : std::round(now));
    g.setColour(D_RED.withAlpha(0.35f)); g.strokePath(line(cur, (float)cur / 60.0f), juce::PathStrokeType(5.0f));
    g.setColour(D_RED); g.strokePath(line(cur, (float)cur / 60.0f), juce::PathStrokeType(2.0f));
    /* the start wave: a thin mark on the table's edge */
    float kw = (float)w / 60.0f;
    g.setColour(D_BLUE.withAlpha(0.8f));
    g.fillEllipse(r.getX() + dx * kw - 3.0f, r.getBottom() - hh * 0.5f - dy * kw - 3.0f, 6.0f, 6.0f);
}

void Display::envelope(juce::Graphics &g, juce::Rectangle<float> r, Graph gr)
{
    auto &P = shell.proc;
    auto v = [&P](int p) { return P.value(p); };
    auto tx = [](float t) { return 0.15f + std::sqrt(t / 127.0f); };   /* (a phase's width: by the root of its time) */
    std::vector<juce::Point<float>> pts;
    std::vector<int> marks;
    bool bip = false;
    if (gr == G_ENV_VCF || gr == G_ENV_VCA) {
        int b = gr == G_ENV_VCF ? P_FE_A : P_AE_A;
        float x = 0;
        pts.push_back({ x, 0 });
        x += tx(v(b)); pts.push_back({ x, 1 });
        x += tx(v(b + 1)); pts.push_back({ x, v(b + 2) / 127.0f });
        x += 0.6f; pts.push_back({ x, v(b + 2) / 127.0f }); marks.push_back(3);
        x += tx(v(b + 3)); pts.push_back({ x, 0 });
    } else if (gr == G_ENV_WAVE) {
        float x = 0;
        pts.push_back({ 0, 0 });
        for (int k = 0; k < UM_NWENV; k++) { x += tx(v(P_WE_T1 + k)) * 0.6f; pts.push_back({ x, v(P_WE_L1 + k) / 127.0f }); }
        marks.push_back((int)v(P_WE_KEYOFF) + 1);
        if (v(P_WE_LOOP) > 0.5f) marks.push_back(-((int)v(P_WE_LOOPSTART) + 1));
    } else {
        bip = true;
        float x = 0;
        pts.push_back({ 0, 0 });
        for (int k = 0; k < UM_NFENV; k++) { x += tx(v(P_FR_T1 + k)); pts.push_back({ x, v(P_FR_L1 + k) / 64.0f }); if (k == 2) { x += 0.5f; pts.push_back({ x, v(P_FR_L1 + k) / 64.0f }); } }
        marks.push_back(4);
    }
    float maxx = pts.back().x > 0 ? pts.back().x : 1;
    auto at = [&](juce::Point<float> p) {
        float y = bip ? r.getCentreY() - p.y * r.getHeight() * 0.45f : r.getBottom() - p.y * r.getHeight() * 0.92f;
        return juce::Point<float>(r.getX() + p.x / maxx * r.getWidth(), y);
    };
    g.setColour(D_FAINT);
    if (bip) g.drawLine(r.getX(), r.getCentreY(), r.getRight(), r.getCentreY(), 1.0f);
    else g.drawLine(r.getX(), r.getBottom(), r.getRight(), r.getBottom(), 1.0f);
    juce::Path p, fill;
    for (size_t i = 0; i < pts.size(); i++) { auto q = at(pts[i]); if (i == 0) p.startNewSubPath(q); else p.lineTo(q); }
    fill = p;
    fill.lineTo(at({ pts.back().x, 0 })); fill.lineTo(at({ 0, 0 })); fill.closeSubPath();
    g.setColour(D_RED.withAlpha(0.12f)); g.fillPath(fill);
    g.setColour(D_INK); g.strokePath(p, juce::PathStrokeType(2.2f));
    g.setFont(Fonts::get().text(17.0f));
    for (int m : marks) {
        int k = std::abs(m);
        if (k < 0 || k >= (int)pts.size()) continue;
        auto q = at(pts[(size_t)k]);
        g.setColour(m > 0 ? D_RED : D_BLUE);
        float dash[2] = { 4.0f, 4.0f };
        g.drawDashedLine(juce::Line<float>(q.x, r.getY(), q.x, r.getBottom()), dash, 2, 1.2f);
        g.drawText(m > 0 ? (gr == G_ENV_WAVE ? "key off" : "release") : "loop", juce::Rectangle<float>(q.x + 4, r.getY(), 80, 18), juce::Justification::centredLeft);
    }
    for (size_t i = 1; i < pts.size(); i++) { auto q = at(pts[i]); g.setColour(D_INK); g.fillEllipse(q.x - 3, q.y - 3, 6, 6); }
}

void Display::lfo(juce::Graphics &g, juce::Rectangle<float> r, int l)
{
    auto &P = shell.proc;
    int sh = (int)P.value(P_LFO(l, 1));
    const float sp = juce::jlimit(0.03f, 0.97f, 0.5f + P.value(P_LFO(l, 4)) / 128.0f);   /* SYMMETRY */
    juce::Path p;
    juce::Random rnd(77);
    float sv = 0;
    for (int i = 0; i <= 200; i++) {
        float ph = (float)i / 100.0f, f = ph - std::floor(ph), y;
        switch (sh) {
        case LS_SINE: y = std::sin(2 * PI * f); break;
        case LS_TRI: y = f < sp ? -1.0f + 2.0f * f / sp : 1.0f - 2.0f * (f - sp) / (1.0f - sp); break;
        case LS_PULSE: y = f < sp ? 1.0f : -1.0f; break;
        case LS_RANDOM: y = std::sin(ph * 5.1f) * 0.6f + std::sin(ph * 11.3f + 1.0f) * 0.3f; break;
        default: if (i % 25 == 0) sv = rnd.nextFloat() * 2.0f - 1.0f; y = sv; break;
        }
        juce::Point<float> q(r.getX() + r.getWidth() * (float)i / 200.0f, r.getCentreY() - y * r.getHeight() * 0.42f);
        if (i == 0) p.startNewSubPath(q); else p.lineTo(q);
    }
    g.setColour(D_FAINT); g.drawLine(r.getX(), r.getCentreY(), r.getRight(), r.getCentreY(), 1.0f);
    g.setColour(D_INK); g.strokePath(p, juce::PathStrokeType(2.0f));
    float now = P.lfoShown[l].load();
    g.setColour(D_RED); g.fillEllipse(r.getRight() - 18.0f, r.getCentreY() - now * r.getHeight() * 0.42f - 6.0f, 12.0f, 12.0f);
}

void Display::filter(juce::Graphics &g, juce::Rectangle<float> r)
{
    auto &P = shell.proc;
    float fc = 440.0f * std::pow(2.0f, (P.value(P_CUTOFF) + 34.0f - 69.0f) / 12.0f);
    float k = 4.0f * 1.66f * P.value(P_RES) / 127.0f * 0.9f;
    juce::Path p;
    for (int i = 0; i <= 160; i++) {
        float f = 20.0f * std::pow(1000.0f, (float)i / 160.0f);
        float w = f / fc;
        /* a four-pole ladder: (1 + jw)^4 + k */
        std::complex<float> s(1.0f, w), d = s * s * s * s + std::complex<float>(k, 0);
        float mag = (1.0f + k) / std::abs(d);
        float db = 20.0f * std::log10(juce::jmax(mag, 1e-4f));
        float y = r.getY() + r.getHeight() * (0.3f - db / 60.0f);
        juce::Point<float> q(r.getX() + r.getWidth() * (float)i / 160.0f, juce::jlimit(r.getY(), r.getBottom(), y));
        if (i == 0) p.startNewSubPath(q); else p.lineTo(q);
    }
    g.setColour(D_FAINT);
    for (float f : { 100.0f, 1000.0f, 10000.0f }) { float x = r.getX() + r.getWidth() * std::log(f / 20.0f) / std::log(1000.0f); g.drawLine(x, r.getY(), x, r.getBottom(), 1.0f); }
    g.setColour(D_INK); g.strokePath(p, juce::PathStrokeType(2.2f));
}

void Display::arp(juce::Graphics &g, juce::Rectangle<float> r)
{
    static const uint16_t PAT[UM_NPATTERN] = { 0xFFFF, 0x5555, 0xDDDD, 0x6DB6, 0xB6DB, 0x7777, 0x9249, 0xAAAB, 0x3333, 0xEEEE, 0xF5F5,
                                               0x8989, 0xB5AD, 0x5B5B, 0x1111, 0xFDBF, 0x6969 };
    auto &P = shell.proc;
    uint16_t pat = PAT[(int)P.value(P_AR_PATTERN)];
    int step = P.arpStep.load();
    float cw = r.getWidth() / 16.0f;
    for (int k = 0; k < 16; k++) {
        auto c = juce::Rectangle<float>(r.getX() + cw * (float)k, r.getY() + r.getHeight() * 0.2f, cw, r.getHeight() * 0.6f).reduced(4.0f);
        bool on = (pat >> k) & 1;
        g.setColour(k == step ? D_RED : on ? D_INK : D_FAINT);
        if (on) g.fillRoundedRectangle(c, 3.0f); else g.drawRoundedRectangle(c, 3.0f, 1.2f);
    }
}

void Display::paint(juce::Graphics &g)
{
    auto &S = shell;
    auto &P = S.proc;
    auto &F = Fonts::get();
    auto r = getLocalBounds().toFloat();
    g.setColour(D_BG); g.fillRect(r);
    const float sx = r.getWidth() / 720.0f;           /* (drawn for 720 units wide; the fader page's is smaller) */
    {
    juce::Graphics::ScopedSaveState ss(g);
    g.addTransform(juce::AffineTransform::scale(sx));
    const float W = 720.0f, H = r.getHeight() / sx;
    juce::uint32 now = juce::Time::getMillisecondCounter();
    const Page *pg = S.currentPage();
    int prog = P.currentPatch();
    juce::String pname = P.getProgramName(prog);
    /* the top line: where it is, the sound */
    g.setFont(F.text(24.0f));
    g.setColour(D_INK);
    g.drawText(pg ? pg->title : juce::String("SINGLE"), juce::Rectangle<float>(16, 6, 330, 30), juce::Justification::centredLeft);
    g.setColour(D_DIM);
    juce::String right = S.programNumber(prog) + "  " + pname + (P.edited() ? "*" : "") + (P.comparing ? "  COMPARE" : "");
    g.drawText(right, juce::Rectangle<float>(330, 6, W - 346, 30), juce::Justification::centredRight);
    g.setColour(D_FAINT); g.fillRect(12.0f, 40.0f, W - 24.0f, 1.2f);
    auto body = juce::Rectangle<float>(20, 52, W - 40, H - 52 - (compact ? 10 : 84));
    const int pv[4] = { pg ? pg->p[0] : P_OSC(0, OP_WT), pg ? pg->p[1] : P_OSC(1, OP_WT), pg ? pg->p[2] : P_OSCMODE, pg ? pg->p[3] : P_CUTOFF };
    if (compact) {
        /* (the fader page: the sound, or the last value touched) */
        if (S.lastTouched >= 0 && now - S.touchedAt < 2200) {
            g.setColour(D_DIM); g.setFont(F.text(26.0f));
            g.drawText(um_param_info(S.lastTouched)->name, body.removeFromTop(body.getHeight() * 0.42f), juce::Justification::centredLeft);
            g.setColour(D_INK); g.setFont(F.text(40.0f));
            g.drawText(speedByHost(P, S.lastTouched) ? juce::String("Set by the host") : umValueText(S.lastTouched, P.value(S.lastTouched)), body, juce::Justification::centredLeft);
        } else {
            g.setColour(D_INK); g.setFont(F.text(44.0f));
            g.drawText(pname, body.removeFromTop(body.getHeight() * 0.62f), juce::Justification::centredLeft);
            g.setColour(D_DIM); g.setFont(F.text(22.0f));
            g.drawText(P.programCategory(prog) + "   " + juce::String(P.voices.load()) + " voices playing", body, juce::Justification::centredLeft);
        }
    } else if (!pg) {
        /* the sound: its name, both wavetables, the wave each one plays */
        auto left = body.removeFromLeft(body.getWidth() * 0.44f);
        g.setColour(D_INK); g.setFont(F.text(46.0f));
        g.drawFittedText(pname, left.removeFromTop(left.getHeight() * 0.5f).toNearestInt(), juce::Justification::bottomLeft, 2, 0.8f);
        g.setColour(D_DIM); g.setFont(F.text(22.0f));
        g.drawText(P.programCategory(prog).toUpperCase() + "   " + ((int)P.value(P_OSCMODE) == MODE_MODERN ? "MODERN" : "CLASSIC"), left.removeFromTop(34), juce::Justification::centredLeft);
        if ((int)P.value(P_AR_MODE) != AM_OFF) { g.setColour(D_RED); g.drawText("ARP " + umValueText(P_AR_MODE, P.value(P_AR_MODE)).toUpperCase(), left.removeFromTop(30), juce::Justification::centredLeft); }
        for (int o = 0; o < 2; o++) {
            auto cell = body.removeFromLeft(body.getWidth() * (o == 0 ? 0.5f : 1.0f)).reduced(8, 4);
            g.setColour(D_DIM); g.setFont(F.text(18.0f));
            g.drawText("OSC " + juce::String(o + 1), cell.removeFromTop(20), juce::Justification::centredLeft);
            wavetable(g, cell, o, true);
        }
    } else {
        switch (pg->graph) {
        case G_WAVE1: case G_WAVE2: wavetable(g, body.reduced(60, 6), pg->graph == G_WAVE2 ? 1 : 0, true); break;
        case G_ENV_VCF: case G_ENV_VCA: case G_ENV_WAVE: case G_ENV_FREE: envelope(g, body.reduced(10, 8), pg->graph); break;
        case G_LFO1: case G_LFO2: lfo(g, body.reduced(20, 10), pg->graph == G_LFO2 ? 1 : 0); break;
        case G_VCF: filter(g, body.reduced(10, 6)); break;
        case G_VOICES: {   /* the voices there are, those playing now lit */
            const int n = juce::jmin((int)P.value(P_VOICES) == V_16 ? 16 : 8, (int)std::lround(P.value(P_VLIMIT))), on = P.voices.load();
            const float cw = body.getWidth() / 16.0f;
            for (int k = 0; k < 16; k++) {
                auto c = juce::Rectangle<float>(body.getX() + cw * (float)k, body.getCentreY() - 24.0f, cw, 48.0f).reduced(5.0f, 0.0f);
                g.setColour(k < on ? D_RED : k < n ? D_INK.withAlpha(0.75f) : D_FAINT);
                if (k < n || k < on) g.fillRoundedRectangle(c, 3.0f); else g.drawRoundedRectangle(c, 3.0f, 1.2f);
            }
            break;
        }
        case G_ARP: arp(g, body.reduced(10, 10)); break;
        case G_MIX: {
            const int mp[4] = { P_MIX_O1, P_MIX_O2, P_MIX_NOISE, P_MIX_RING };
            for (int k = 0; k < 4; k++) {
                auto c = juce::Rectangle<float>(body.getX() + body.getWidth() * (float)k / 4.0f, body.getY(), body.getWidth() / 4.0f, body.getHeight()).reduced(34, 8);
                float f = P.value(mp[k]) / 127.0f;
                g.setColour(D_FAINT); g.drawRect(c, 1.2f);
                g.setColour(k == 3 && (int)P.value(P_OSCMODE) == MODE_CLASSIC ? D_DIM.withAlpha(0.4f) : D_INK);
                g.fillRect(c.withTop(c.getBottom() - c.getHeight() * f).reduced(3, 0));
                g.setColour(D_RED.withAlpha(0.6f)); float y75 = c.getBottom() - c.getHeight() * 75.0f / 127.0f; g.drawLine(c.getX() - 6, y75, c.getRight() + 6, y75, 1.0f);
            }
            break;
        }
        default: break;
        }
    }
    if (!compact) {
        /* the four values, each over its encoder */
        g.setColour(D_FAINT); g.fillRect(12.0f, H - 82.0f, W - 24.0f, 1.2f);
        for (int k = 0; k < 4; k++) {
            auto c = juce::Rectangle<float>(W * (float)k / 4.0f, H - 78.0f, W / 4.0f, 74.0f).reduced(10, 2);
            int p = pv[k];
            if (k) { g.setColour(D_FAINT); g.fillRect(c.getX() - 10.0f, c.getY() + 8.0f, 1.2f, c.getHeight() - 16.0f); }
            if (isAssign(p)) {
                static const char *const N[NASSIGN] = { "Pitch", "Wave", "Cutoff", "Pan" };
                const auto a = S.assigned(p);
                g.setColour(D_DIM); g.setFont(F.text(20.0f));
                g.drawFittedText(juce::String(N[k]) + (a.note.isEmpty() ? juce::String() : " (" + a.note + ")"), c.removeFromTop(26).toNearestInt(), juce::Justification::centred, 1, 0.7f);
                g.setColour(a.amount ? D_INK : D_DIM); g.setFont(F.text(30.0f));
                g.drawText(a.text, c, juce::Justification::centred);
                continue;
            }
            if (p < 0) continue;
            bool hot = p == S.lastTouched && now - S.touchedAt < 1600;
            g.setColour(hot ? D_RED : D_DIM); g.setFont(F.text(20.0f));
            g.drawText(um_param_info(p)->display, c.removeFromTop(26), juce::Justification::centred);
            g.setColour(D_INK); g.setFont(F.text(30.0f));
            g.drawFittedText(speedByHost(P, p) ? juce::String("Host") : shortVal(p, P.value(p)), c.toNearestInt(), juce::Justification::centred, 1, 0.7f);
        }
        /* a knob on the panel turned that the page does not show: its value over the picture for a moment */
        bool onPage = false;
        for (int k = 0; k < 4; k++) if (pv[k] == S.lastTouched) onPage = true;
        if (S.lastTouched >= 0 && now - S.touchedAt < 1600 && !onPage) {
            auto box = juce::Rectangle<float>(W * 0.18f, 70, W * 0.64f, 120);
            g.setColour(D_BG.withAlpha(0.92f)); g.fillRoundedRectangle(box, 6.0f);
            g.setColour(D_INK.withAlpha(0.6f)); g.drawRoundedRectangle(box, 6.0f, 1.4f);
            g.setColour(D_DIM); g.setFont(F.text(24.0f));
            g.drawText(um_param_info(S.lastTouched)->name, box.removeFromTop(48).reduced(14, 0), juce::Justification::centred);
            g.setColour(D_INK); g.setFont(F.text(46.0f));
            g.drawText(speedByHost(P, S.lastTouched) ? juce::String("Set by the host") : umValueText(S.lastTouched, P.value(S.lastTouched)), box.reduced(14, 0), juce::Justification::centred);
        }
    }
    if (S.message.isNotEmpty() && now - S.messageAt < 1900) {
        auto box = juce::Rectangle<float>(W * 0.12f, 64, W * 0.76f, 130);
        g.setColour(D_BG.withAlpha(0.95f)); g.fillRoundedRectangle(box, 6.0f);
        g.setColour(D_RED); g.drawRoundedRectangle(box, 6.0f, 1.6f);
        g.setColour(D_INK); g.setFont(F.text(34.0f));
        g.drawText(S.message, box.removeFromTop(70).reduced(14, 0), juce::Justification::centredBottom);
        g.setColour(D_DIM); g.setFont(F.text(22.0f));
        g.drawText(S.message2, box.reduced(14, 4), juce::Justification::centredTop);
    }
    }
    um_art::glass(g, r, compact);
}

void Display::mouseDown(const juce::MouseEvent &e)
{
    if (e.mods.isPopupMenu()) return;
    shell.choosePatch(this);
}
void Display::mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &w)
{
    if (w.deltaY == 0) return;
    if (shell.sect != S_NONE) shell.stepPage((-swtd::wheelSteps(this, w)));
    else shell.stepPatch((-swtd::wheelSteps(this, w)));
}

/* ------------------------------------------------------------------------------------ shell --- */
Shell::Shell(UmProcessor &p) : proc(p), palette(*this), panel(*this)
{
    addChildComponent(palette);
    addAndMakeVisible(panel);
    palette.layout(Palette::W, Palette::H);
    palette.setTransform(juce::AffineTransform::scale(PanelView::W / Palette::W));
    palette.setVisible(paletteOpen());
    panel.setVisible(!paletteOpen());
    refreshZoom();
    setSize(layoutW(), layoutH());
    zoom.resized();
    startTimerHz(30);
}

void Shell::refreshZoom() { zoom.setSections(swtd::HelpSettings::zoom() ? panel.zoomSections() : std::vector<szoom::Section>()); }

void Shell::setPalette(bool open)
{
    zoom.zoomTo(-1);
    proc.uiPalette.store(open ? 1 : 0);
    palette.setVisible(open);
    panel.setVisible(!open);
    resized();
    if (onLayout) onLayout();
}

void Shell::resized()
{
    panel.setBounds(panel.getBounds().withSize((int)PanelView::W, (int)PanelView::H));
    palette.setBounds(0, 0, (int)std::ceil(Palette::W), (int)std::ceil(Palette::H));
    zoom.resized();
}
Shell::~Shell() { stopTimer(); }

int Shell::envKnob(int row, int k) const
{
    switch (envSel) {
    case 0: return (row == 0 ? P_FE_A : P_AE_A) + k;
    case 1: return (row == 0 ? P_WE_T1 : P_WE_L1) + k;
    case 2: return (row == 0 ? P_WE_T1 : P_WE_L1) + 4 + k;
    default: return (row == 0 ? P_FR_T1 : P_FR_L1) + k;
    }
}

void Shell::touched(int i) { lastTouched = i; touchedAt = juce::Time::getMillisecondCounter(); message.clear(); }

void Shell::showHostMenu(int i)
{
    if (i < 0) return;
    swtd::MidiLearn::showMenuFor(*this, proc.param(i));   /* MIDI Learn / Forget MIDI, then the host's menu */
}

juce::String Shell::programNumber(int prog) const
{
    if (prog < UM_NPRESETS) return "A" + juce::String(prog).paddedLeft('0', 3);
    return "U" + juce::String(prog - UM_NPRESETS + 1).paddedLeft('0', 3);
}

void Shell::choosePatch(juce::Component *near)
{
    juce::PopupMenu m;
    juce::StringArray cats;
    for (int i = 0; i < UM_NPRESETS; i++) cats.addIfNotAlreadyThere(UM_PRESETS[i].category);
    int cur = proc.currentPatch();
    for (auto &c : cats) {
        juce::PopupMenu sub;
        for (int i = 0; i < UM_NPRESETS; i++)
            if (c == UM_PRESETS[i].category) sub.addItem(i + 1, programNumber(i) + "  " + UM_PRESETS[i].name, true, i == cur);
        m.addSubMenu(c, sub);
    }
    if (!proc.userPresets.empty()) {
        juce::PopupMenu sub;
        swtd::presets::addGrouped(sub, proc.userCategories, cur - UM_NPRESETS, [&](juce::PopupMenu &t, int i) {
            t.addItem(UM_NPRESETS + i + 1, programNumber(UM_NPRESETS + i) + "  " + proc.userPresets[(size_t)i].name, true, UM_NPRESETS + i == cur);
        });
        m.addSubMenu("USER", sub);
    }
    m.addSeparator();
    m.addItem(900001, "Open preset folder");
    m.addItem(900002, "Import presets... (.unfassbar files or a .zip)");
    m.addSeparator();
    m.addItem(900000, "MPE (each note its own bend, pressure, slide)", true, proc.mpeOn.load());
    proc.mpeSlide.addTo(m, 900100, proc.mpeOn.load());
    juce::Component::SafePointer<Shell> self(this);
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(near), [self](int r) {
        if (self == nullptr || r <= 0) return;
        if (r == 900000) { self->proc.mpeOn = !self->proc.mpeOn.load(); return; }
        if (self->proc.mpeSlide.handle(r, 900100)) return;
        if (r == 900001) { pfio::open(self->proc.presetFolder()); return; }
        if (r == 900002) {
            auto *pr = &self->proc;
            pfio::choose(*self, pr->presetFolder(), ".unfassbar", "preset", [pr] { pr->loadUserPresets(); });
            return;
        }
        self->proc.loadPatch(r - 1);
        self->lastTouched = -1;
    });
}

void Shell::stepPatch(int d)
{
    int n = proc.numPatches();
    proc.loadPatch(((proc.currentPatch() + d) % n + n) % n);
    lastTouched = -1;
}

void Shell::startWrite()
{
    if (!nameEntry) {
        nameEntry = std::make_unique<juce::TextEditor>();
        nameEntry->setFont(Fonts::get().text(44.0f));
        nameEntry->setColour(juce::TextEditor::backgroundColourId, Colour(0xf005070b));
        nameEntry->setColour(juce::TextEditor::outlineColourId, Colour(0xff3a4050));
        nameEntry->setColour(juce::TextEditor::focusedOutlineColourId, Colour(0xffff4b3a));
        nameEntry->setColour(juce::TextEditor::textColourId, Colour(0xffe9eef7));
        nameEntry->setInputRestrictions(16);
        nameEntry->setTextToShowWhenEmpty("sound name  (enter: store)", Colour(0xff6c7280));
        nameEntry->setJustification(juce::Justification::centredLeft);
        addChildComponent(*nameEntry);
        nameEntry->onReturnKey = [this] {
            auto name = nameEntry->getText();
            nameEntry->setVisible(false);
            int r = proc.savePreset(name);
            say(r >= 0 ? "Sound stored" : "Not stored", r >= 0 ? name.trim().toUpperCase() + "  " + programNumber(r) : juce::String());
        };
        nameEntry->onEscapeKey = [this] { nameEntry->setVisible(false); };
        nameEntry->onFocusLost = [this] { nameEntry->setVisible(false); };
    }
    auto *d = paletteOpen() ? &palette.display : &panel.display;
    auto b = getLocalArea(d, d->getLocalBounds());
    nameEntry->setBounds(juce::Rectangle<int>(b.getX(), b.getBottom() + 14, b.getWidth(), 76).constrainedWithin(getLocalBounds()));
    juce::String nm = proc.getProgramName(proc.currentPatch());
    nameEntry->setText(nm == "INIT SOUND" ? "" : nm, false);
    nameEntry->setVisible(true);
    nameEntry->toFront(true);
    nameEntry->grabKeyboardFocus();
    nameEntry->selectAll();
}

/* ------------------------------------------------------------------------------------ pages --- */
std::vector<Page> Shell::pages(Sect s) const
{
    std::vector<Page> v;
    auto add = [&v](juce::String t, int a, int b, int c, int d, Graph g) { v.push_back({ std::move(t), { a, b, c, d }, g }); };
    switch (s) {
    case S_OSC:
        for (int o = 0; o < 2; o++) {
            juce::String n = "OSC" + juce::String(o + 1);
            add(n + " > Tune", P_OSC(o, OP_OCT), P_OSC(o, OP_SEMI), P_OSC(o, OP_DETUNE), P_OSC(o, OP_BEND), o ? G_WAVE2 : G_WAVE1);
            add(n + " > Pitch Mod", P_OSC(o, OP_PM_SRC), P_OSC(o, OP_PM_CTRL), P_OSC(o, OP_PM_AMT), -1, o ? G_WAVE2 : G_WAVE1);
        }
        add("OSC > Tweaks", P_OSCMODE, P_SYNC, P_ASICBUG, -1, G_WAVE1);
        add("OSC > Voice", P_PLAYMODE, P_UNI_DETUNE, P_GLIDE, P_GLIDE_RATE, G_WAVE1);
        break;
    case S_WAVE:
        for (int o = 0; o < 2; o++) {
            juce::String n = "WAVE" + juce::String(o + 1);
            Graph g = o ? G_WAVE2 : G_WAVE1;
            add(n + " > Wave", P_OSC(o, OP_WT), P_OSC(o, OP_WAVE), P_OSC(o, OP_PHASE), -1, g);
            add(n + " > Wave Env", P_OSC(o, OP_ENVAMT), P_OSC(o, OP_ENVVELO), P_OSC(o, OP_KTRACK), -1, g);
            add(n + " > Wave Mod", P_OSC(o, OP_WM_SRC), P_OSC(o, OP_WM_CTRL), P_OSC(o, OP_WM_AMT), -1, g);
        }
        break;
    case S_LFO:
        for (int l = 0; l < 2; l++) {
            add("LFO" + juce::String(l + 1), P_LFO(l, 0), P_LFO(l, 1), P_LFO(l, 2), P_LFO(l, 3), l ? G_LFO2 : G_LFO1);
            add("LFO" + juce::String(l + 1) + " > Assign", assignId(l, AS_PITCH), assignId(l, AS_WAVE), assignId(l, AS_CUTOFF), assignId(l, AS_PAN), l ? G_LFO2 : G_LFO1);
            add("LFO" + juce::String(l + 1) + " > Shape", P_LFO(l, 4), P_LFO(l, 5), P_LFO(l, 6), -1, l ? G_LFO2 : G_LFO1);
        }
        break;
    case S_ENV:
        add("ENV > VCF", P_FE_A, P_FE_D, P_FE_S, P_FE_R, G_ENV_VCF);
        add("ENV > VCF Delay", P_FE_DELAY, -1, -1, -1, G_ENV_VCF);
        add("ENV > VCA", P_AE_A, P_AE_D, P_AE_S, P_AE_R, G_ENV_VCA);
        add("ENV > Wave Time 1-4", P_WE_T1, P_WE_T1 + 1, P_WE_T1 + 2, P_WE_T1 + 3, G_ENV_WAVE);
        add("ENV > Wave Level 1-4", P_WE_L1, P_WE_L1 + 1, P_WE_L1 + 2, P_WE_L1 + 3, G_ENV_WAVE);
        add("ENV > Wave Time 5-8", P_WE_T1 + 4, P_WE_T1 + 5, P_WE_T1 + 6, P_WE_T1 + 7, G_ENV_WAVE);
        add("ENV > Wave Level 5-8", P_WE_L1 + 4, P_WE_L1 + 5, P_WE_L1 + 6, P_WE_L1 + 7, G_ENV_WAVE);
        add("ENV > Wave Loop", P_WE_KEYOFF, P_WE_LOOPSTART, P_WE_LOOP, -1, G_ENV_WAVE);
        add("ENV > Free Time", P_FR_T1, P_FR_T1 + 1, P_FR_T1 + 2, P_FR_T1 + 3, G_ENV_FREE);
        add("ENV > Free Level", P_FR_L1, P_FR_L1 + 1, P_FR_L1 + 2, P_FR_L1 + 3, G_ENV_FREE);
        add("ENV > Free Loop", P_FR_LOOP, -1, -1, -1, G_ENV_FREE);
        break;
    case S_MIX: add("MIX", P_MIX_O1, P_MIX_O2, P_MIX_NOISE, P_MIX_RING, G_MIX); break;
    case S_VCF:
        add("VCF > Main", P_CUTOFF, P_RES, P_F_ENVAMT, P_F_VELO, G_VCF);
        add("VCF > Mod", P_F_KEY, P_F_MSRC, P_F_MCTRL, P_F_MAMT, G_VCF);
        add("VCF > Digital", P_DF_TYPE, P_DF_CUTOFF, P_DF_RES, -1, G_VCF);
        add("VCF > Digital Mod", P_DF_MSRC, P_DF_MAMT, -1, -1, G_VCF);
        break;
    case S_VCA:
        add("VCA > Main", P_A_ENVAMT, P_A_VELO, P_PAN, -1, G_ENV_VCA);
        add("VCA > Pan Mod", P_PAN_MSRC, P_PAN_MAMT, -1, -1, G_ENV_VCA);
        add("VCA > Voices / CPU", P_VOICES, P_VLIMIT, P_QUALITY, -1, G_VOICES);
        add("VCA > Global", P_VOLUME, P_VCM, -1, -1, G_NONE);
        break;
    case S_ARP:
        add("ARP > Main", P_AR_MODE, P_AR_SYNC, P_AR_BPM, P_AR_CLOCK, G_ARP);
        add("ARP > Pattern", P_AR_PATTERN, P_AR_DIR, P_AR_RANGE, -1, G_ARP);
        break;
    default: break;
    }
    return v;
}

const Page *Shell::currentPage() const
{
    static thread_local std::vector<Page> cache;
    if (sect == S_NONE) return nullptr;
    cache = pages(sect);
    if (cache.empty()) return nullptr;
    return &cache[(size_t)juce::jlimit(0, (int)cache.size() - 1, page)];
}

void Shell::openSect(Sect s)
{
    message.clear();
    int n = (int)pages(s).size();
    if (sect == s) page = (page + 1) % juce::jmax(1, n);
    else { sect = s; page = 0; }
    lastTouched = -1;
}

void Shell::stepPage(int d)
{
    if (sect == S_NONE) { openSect(d > 0 ? S_OSC : S_VCA); return; }
    int n = (int)pages(sect).size();
    page += d;
    if (page >= n || page < 0) {   /* (past a section's last page: the next section's first) */
        int s = (int)sect + (page >= n ? 1 : -1);
        if (s <= (int)S_NONE) s = (int)NSECT - 1;
        if (s >= (int)NSECT) s = (int)S_NONE + 1;
        sect = (Sect)s;
        page = d > 0 ? 0 : (int)pages(sect).size() - 1;
    }
}

int Shell::encoderParam(int which) const
{
    if (const Page *pg = currentPage()) return pg->p[which & 3];
    const int home[4] = { P_OSC(0, OP_WT), P_OSC(1, OP_WT), P_OSCMODE, P_CUTOFF };
    return home[which & 3];
}

void Shell::encoderStep(int which, int d, bool fine)
{
    int p = encoderParam(which);
    if (isAssign(p)) { assignStep(p, d); return; }
    if (p < 0) return;
    float v = proc.value(p);
    int span = (int)(um_param_max(p) - um_param_min(p));
    float stepv = (um_param_info(p)->kind == PK_CHOICE || fine || span <= 24) ? 1.0f : (isTime(p) || span > 127 ? 2.0f : 1.0f);
    proc.setValueGesture(p, v + (float)d * stepv);
    touched(p);
}

/* ---- ASSIGN: the engine's places choose their source each (as the hardware does); these pages turn that round */
struct AssignSlot { int src, ctl, amt; };        /* (ctl: -1, the pan has none) */
static int assignSlots(int dest, AssignSlot *s)
{
    switch (dest) {
    case AS_PITCH: for (int o = 0; o < 2; o++) s[o] = { P_OSC(o, OP_PM_SRC), P_OSC(o, OP_PM_CTRL), P_OSC(o, OP_PM_AMT) }; return 2;
    case AS_WAVE:  for (int o = 0; o < 2; o++) s[o] = { P_OSC(o, OP_WM_SRC), P_OSC(o, OP_WM_CTRL), P_OSC(o, OP_WM_AMT) }; return 2;
    case AS_CUTOFF: s[0] = { P_F_MSRC, P_F_MCTRL, P_F_MAMT }; return 1;
    default: s[0] = { P_PAN_MSRC, -1, P_PAN_MAMT }; return 1;
    }
}
Shell::Assigned Shell::assigned(int id) const
{
    const int k = -100 - id, me = MS_LFO1 + k / NASSIGN;
    AssignSlot s[2];
    const int n = assignSlots(k % NASSIGN, s);
    Assigned a;
    a.text = "Off";
    for (int i = 0; i < n; i++) {
        const int amt = (int)std::lround(proc.value(s[i].amt));
        if ((int)proc.value(s[i].src) != me || amt == 0) continue;
        a.amount = amt; a.text = (amt > 0 ? "+" : "") + juce::String(amt);
        if (s[i].ctl >= 0 && (int)proc.value(s[i].ctl) != MC_MAX) a.note = umValueText(s[i].ctl, proc.value(s[i].ctl));
        return a;
    }
    for (int i = 0; i < n; i++)                  /* (something else moves it: said, so that it is not taken over unseen) */
        if ((int)proc.value(s[i].src) != MS_OFF && std::lround(proc.value(s[i].amt)) != 0) a.note = umValueText(s[i].src, proc.value(s[i].src));
    return a;
}
void Shell::assignStep(int id, int d)
{
    const int k = -100 - id, me = MS_LFO1 + k / NASSIGN;
    AssignSlot s[2];
    const int n = assignSlots(k % NASSIGN, s);
    const float v = (float)juce::jlimit(-64, 63, assigned(id).amount + d);
    auto put = [this](int p, float x) { if (p >= 0 && std::abs(proc.value(p) - x) > 0.25f) proc.setValueGesture(p, x); };
    auto taken = [&](int i) { const int q = (int)proc.value(s[i].src); return q != me && q != MS_OFF && std::lround(proc.value(s[i].amt)) != 0; };
    bool all = true;
    for (int i = 0; i < n; i++) if (!taken(i)) all = false;
    for (int i = 0; i < n; i++) {
        if (taken(i) && !all) continue;          /* (one oscillator's place is something else's: only the free one) */
        put(s[i].amt, v);                        /* (the amount first: nothing jumps when the source changes) */
        put(s[i].ctl, (float)MC_MAX);            /* (heard at once, not only with the wheel up) */
        put(s[i].src, (float)me);
    }
    lastTouched = -1; message.clear();
}
int Shell::assignShown() const
{
    const Page *pg = currentPage();
    return pg && isAssign(pg->p[0]) ? (-100 - pg->p[0]) / NASSIGN : -1;
}
void Shell::openAssign(int lfo)
{
    if (assignShown() == lfo) { closeSect(); return; }
    message.clear(); lastTouched = -1;
    sect = S_LFO;
    const auto v = pages(S_LFO);
    for (int i = 0; i < (int)v.size(); i++) if (v[(size_t)i].p[0] == assignId(lfo, 0)) page = i;
}

void Shell::timerCallback() { if (int p = watch.poll(proc); p >= 0 && p < UM_NPARAM) touched(p); if (palette.isVisible()) palette.tick(); else panel.tick(); }

/* ----------------------------------------------------------------------------------- editor --- */
UmEditor::UmEditor(UmProcessor &p) : AudioProcessorEditor(&p), proc(p), shell(p)
{
    addAndMakeVisible(shell);
    setResizable(true, true);
    shell.onLayout = [this] { fitLayout(); };
    fitLayout();
    help.withManual(kManual, juce::String::fromUTF8("UNFASSBAR M"));
    addAndMakeVisible(help);
    help.withZoom();
    help.onChange = [this] { shell.refreshZoom(); };
    placeHelp();
    swtd::fitToScreen(*this);   /* never larger than the screen it opens on */
    tips.setFinder([this](juce::Component &c, juce::Point<int> pt) -> swtd::Found {
        juce::ignoreUnused(pt);
        swtd::Found f;
        if (auto *k = dynamic_cast<um_ui::Control *>(&c)) { int i = k->index(); if (i >= 0 && i < (int)proc.getParameters().size()) f.param = proc.param(i); }   /* (typing a value goes by it) */
        f.label = um_ui::tipName(c);
        return f;
    });
    if (welcome::pending("UNFASSBAR M")) {
        welcome::Card::Info wi;
        wi.plugin = "UNFASSBAR M";
        wi.title = "UNFASSBAR M";
        wi.glow = juce::Colour(0xff2fe3ff);
        for (int i = 1; i < UM_NPRESETS && i <= 3; i++)
            { juce::String n(UM_PRESETS[i].name); wi.signature.add(n.startsWith("SIG ") ? n.substring(4) : n); }
        welcomeCard = std::make_unique<welcome::Card>(wi);
        welcomeCard->onClose = [sp = juce::Component::SafePointer<UmEditor>(this)] {
            if (sp != nullptr)
                sp->welcomeCard.reset();
        };
        addAndMakeVisible(*welcomeCard);
        welcomeCard->setBounds(getLocalBounds());
    }
}

/* the window at the size kept for it */
void UmEditor::fitLayout()
{
    const float W = (float)shell.layoutW(), H = (float)shell.layoutH();
    float s = juce::jlimit(0.25f, 1.2f, proc.uiScale.load()) * REF / W;
    /* (never bigger than the screen) */
    if (auto *d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
        s = juce::jmin(s, (float)d->userArea.getHeight() * 0.9f / H, (float)d->userArea.getWidth() * 0.95f / W);
    s = juce::jmax(0.25f * REF / W, s);
    ready = false;
    getConstrainer()->setFixedAspectRatio((double)W / H);
    setResizeLimits((int)(REF * 0.25f), (int)(REF * 0.25f * H / W), (int)(REF * 1.2f), (int)(REF * 1.2f * H / W));
    ready = true;
    setSize((int)std::lround(W * s), (int)std::lround(H * s));
    resized();
}

UmEditor::~UmEditor() { UmProcessor::rememberUi(proc.uiScale.load(), proc.uiPalette.load()); }

/* the "?": right beside the PHONE button, the same place in every plugin */
void UmEditor::placeHelp() { help.place(1454.0f / (float)shell.layoutW(), 67.0f / (float)shell.layoutH(), 36.0f / (float)shell.layoutW()); }   /* ? + Ko-fi left of PHONE, on its line */

void UmEditor::resized()
{
    if (welcomeCard != nullptr)
        welcomeCard->setBounds(getLocalBounds());
    placeHelp();
    float s = (float)getWidth() / (float)shell.layoutW();
    shell.setTransform(juce::AffineTransform::scale(s));
    if (ready) proc.uiScale.store((float)getWidth() / REF);
}
