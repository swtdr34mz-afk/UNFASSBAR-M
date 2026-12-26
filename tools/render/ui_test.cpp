/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (UNFASSBAR M) */
/* The panel's workings without a DAW: the window's size kept (closed and opened again, with the project); the
 * section zoom; FADERS and back; the mode keys' pages and the encoders; SELECT for the envelope knobs; COMPARE; a new
 * sound keeps the instrument's settings.        um_ui_test                                                          */
#include "../../src/PluginEditor.h"
#include <cstdio>

static int fails = 0;
static void check(bool ok, const char *what) { std::printf("  [%s] %s\n", ok ? " ok " : "FAIL", what); if (!ok) fails++; }

int main()
{
    juce::ScopedJuceInitialiser_GUI gui;
    const int W = (int)UmEditor::REF, H = (int)std::lround(UmEditor::REF * um_ui::PanelView::H / um_ui::PanelView::W);
    (void)H;
    juce::MemoryBlock state;
    {
        UmProcessor proc;
        proc.uiPalette.store(0);
        { UmEditor ed(proc); ed.setSize(W * 6 / 10, H * 6 / 10); }
        { UmEditor ed(proc); check(std::abs(ed.getWidth() - W * 6 / 10) <= 2, "opened again: the size it was left at (60 %)"); }
        { UmEditor ed(proc); ed.setSize(W / 2, H / 2); }
        proc.getStateInformation(state);
    }
    {
        /* a project saved by 0.1.x: its sound comes back sounding as it did */
        UmProcessor a;
        juce::MemoryBlock st;
        a.getStateInformation(st);
        auto xml = juce::AudioProcessor::getXmlFromBinary(st.getData(), (int)st.getSize());
        xml->removeAttribute("soundVersion");
        auto set = [&](int p, double v) { for (auto *e : xml->getChildWithTagNameIterator("PARAM")) if (e->getStringAttribute("id") == um_param_info(p)->id) e->setAttribute("value", v); };
        set(P_CUTOFF, 100); set(P_PLAYMODE, 2); set(P_LFO(0, 1), 3); set(P_LFO(1, 1), 5);
        juce::MemoryBlock old;
        juce::AudioProcessor::copyXmlToBinary(*xml, old);
        UmProcessor b;
        b.setStateInformation(old.getData(), (int)old.getSize());
        check((int)b.value(P_CUTOFF) == 78 && (int)b.value(P_PLAYMODE) == PM_UNISON && (int)b.value(P_LFO(0, 1)) == LS_TRI &&
              (int)b.value(P_LFO(0, 4)) == -64 && (int)b.value(P_LFO(1, 1)) == LS_SH, "a 0.1.x project: cutoff, play mode and LFO shapes carried over");
        juce::MemoryBlock now;
        b.getStateInformation(now);
        UmProcessor c;
        c.setStateInformation(now.getData(), (int)now.getSize());
        check((int)c.value(P_CUTOFF) == 78, "saved again: not converted twice");
    }
    {
        UmProcessor proc;
        { UmEditor ed(proc); check(std::abs(ed.getWidth() - W / 2) <= 2, "a new instance: the size the last one closed at (50 %)"); }
        proc.setStateInformation(state.getData(), (int)state.getSize());
        UmEditor ed(proc);
        check(std::abs(ed.getWidth() - W / 2) <= 2, "a project loaded: its size (50 %)");
        auto &sh = ed.getShell();
        auto secs = sh.panel.zoomSections();
        check(secs.size() >= 10, "the sections can be zoomed");
        swtd::HelpSettings::setZoom(true);   /* (off by default: the ? menu turns it on) */
        sh.refreshZoom();
        sh.zoom.zoomTo(3);
        check(sh.zoom.zoomedSection() == 3, "a section zoomed");
        sh.zoom.zoomTo(3);
        check(sh.zoom.zoomedSection() == -1, "its name again: back");
        int w0 = ed.getWidth();
        sh.setPalette(true);
        check(ed.getWidth() == w0 && sh.palette.isVisible() && !sh.panel.isVisible(), "FADERS: the fader page in the panel's place, the same size");
        proc.setValue(P_CUTOFF, 33);
        check((int)proc.value(P_CUTOFF) == 33, "the fader page and the panel: one value");
        sh.setPalette(false);
        check(sh.panel.isVisible() && !sh.palette.isVisible(), "PANEL: the panel again");
    }
    {
        UmProcessor proc;
        UmEditor ed(proc);
        auto &sh = ed.getShell();
        sh.openSect(um_ui::S_WAVE);
        check(sh.currentPage() != nullptr && sh.encoderParam(0) == P_OSC(0, OP_WT), "WAVE: the first page, the first encoder the wavetable");
        int before = (int)proc.value(P_OSC(0, OP_WT));
        sh.encoderStep(0, 1, false);
        check((int)proc.value(P_OSC(0, OP_WT)) == before + 1, "the encoder steps the wavetable");
        sh.openSect(um_ui::S_WAVE);
        check(sh.page == 1 && sh.encoderParam(0) == P_OSC(0, OP_ENVAMT), "WAVE again: the next page (the wave envelope)");
        sh.stepPage(1); sh.stepPage(1);
        check(sh.encoderParam(0) == P_OSC(1, OP_WT), "PAGE: on to WAVE 2");
        sh.openSect(um_ui::S_ENV);
        check(sh.pages(um_ui::S_ENV).size() >= 9, "ENV: its pages (VCF, VCA, the wave envelope's, the free envelope's)");
        sh.envSel = 0;
        check(sh.envKnob(0, 0) == P_FE_A && sh.envKnob(1, 3) == P_AE_R, "SELECT vcf/vca: the knobs the ADSRs");
        sh.envSel = 2;
        check(sh.envKnob(0, 0) == P_WE_T1 + 4 && sh.envKnob(1, 3) == P_WE_L1 + 7, "SELECT wave 5-8: times and levels 5..8");
        sh.envSel = 3;
        check(sh.envKnob(1, 1) == P_FR_L1 + 1, "SELECT free: the free envelope's levels");
        float lv = proc.value(P_MIX_O1);
        proc.setValue(P_MIX_O1, 10);
        check(proc.edited(), "an edit: the sound is marked");
        proc.toggleCompare();
        check(std::abs(proc.value(P_MIX_O1) - lv) < 0.5f, "COMPARE: the sound as stored");
        proc.toggleCompare();
        check((int)proc.value(P_MIX_O1) == 10, "COMPARE again: the edit back");
        proc.setValue(P_VOICES, V_16);
        int p0 = proc.getCurrentProgram();
        sh.stepPatch(1);
        check(proc.getCurrentProgram() == p0 + 1, "the next sound");
        check((int)proc.value(P_VOICES) == V_16, "a new sound keeps the 16 voices");
        check(proc.getName() == "UNFASSBAR M", "the plugin's name");
    }
    {
        /* the layout: no part lies on another, none crosses a section's frame or the panel's edge */
        UmProcessor proc;
        UmEditor ed(proc);
        auto &pv = ed.getShell().panel;
        auto boxes = pv.layoutBoxes();
        auto frames = pv.sectionFrames();
        int clashes = 0;
        for (size_t i = 0; i < boxes.size(); i++)
            for (size_t j = i + 1; j < boxes.size(); j++) {
                auto a = boxes[i].second.reduced(1.0f), b = boxes[j].second.reduced(1.0f);
                if (!a.intersects(b) || (boxes[i].first == "line" && boxes[j].first == "line")) continue;   /* (a + is two lines) */
                std::printf("      overlap: %s / %s\n", boxes[i].first.toRawUTF8(), boxes[j].first.toRawUTF8());
                clashes++;
            }
        for (auto &bx : boxes) {
            if (bx.first.startsWith("plate")) continue;
            auto r = bx.second;
            if (!juce::Rectangle<float>(0, 0, um_ui::PanelView::W, um_ui::PanelView::H).reduced(36.0f).contains(r)) {
                std::printf("      at the panel's edge: %s\n", bx.first.toRawUTF8()); clashes++; continue;
            }
            for (auto &f : frames) {
                /* inside a frame, or clear of it - never across its line */
                auto in = f.second.reduced(3.0f), out = f.second.expanded(3.0f);
                if (r.intersects(out) && !in.contains(r)) { std::printf("      across the frame of %s: %s\n", f.first.toRawUTF8(), bx.first.toRawUTF8()); clashes++; }
            }
        }
        check(clashes == 0, "the layout: nothing on anything else, nothing across a frame");
        /* lines that belong together: the mode keys' row ends flush with the display's window */
        float keysRight = 0, windowRight = 0, keysLeft = 1.0e6f, windowLeft = 0;
        for (auto &bx : boxes) {
            if (bx.first.startsWith("key mode")) { keysRight = juce::jmax(keysRight, bx.second.getRight()); keysLeft = juce::jmin(keysLeft, bx.second.getX()); }
            if (bx.first == "display window") { windowRight = bx.second.getRight(); windowLeft = bx.second.getX(); }
        }
        check(std::abs(keysRight - windowRight) <= 1.5f && std::abs(keysLeft - windowLeft) <= 1.5f, "the mode keys flush with the display's edges");
        /* the edges of what a click reaches: 2 inside each edge of a key or a knob's cap it is that part, nothing else */
        int missed = 0;
        auto hits = [&](juce::Component *want, juce::Point<float> at) {
            auto *got = pv.getComponentAt(at.toInt());
            if (got != want) { std::printf("      a click at %d, %d misses its part\n", (int)at.x, (int)at.y); missed++; }
        };
        for (auto *b : pv.buttons) {
            auto r = b->ledOnly ? juce::Rectangle<float>(16, 16).withCentre(b->centre()) : juce::Rectangle<float>(um_ui::Button::KW, um_ui::Button::KH).withCentre(b->centre()).reduced(2.0f);
            for (auto q : { r.getTopLeft(), r.getTopRight(), r.getBottomLeft(), r.getBottomRight(), r.getCentre() }) hits(b, q);
        }
        for (auto *c : pv.controls)
            if (auto *k = dynamic_cast<um_ui::Knob *>(c)) {
                const float d = k->R() - 2.0f;
                for (auto q : { juce::Point<float>(-d, 0), juce::Point<float>(d, 0), juce::Point<float>(0, d) }) hits(k, k->centre() + q);
            }
        check(missed == 0, "the edges of every key and knob reach it");
    }
    {
        /* ASSIGN: from a fresh start, one key and one turn and the LFO moves it - no wheel needed */
        UmProcessor proc;
        UmEditor ed(proc);
        auto &sh = ed.getShell();
        auto key = [&](const char *n) { for (auto *b : sh.panel.buttons) if (b->name == n) return b; return (um_ui::Button *)nullptr; };
        for (int l = 0; l < 2; l++) {
            auto *b = key(l ? "lfo assign 2" : "lfo assign 1");
            check(b != nullptr, "an ASSIGN key per LFO");
            if (!b) break;
            b->onPress();
            check(sh.assignShown() == l && b->lit() > 0.5f, "ASSIGN opens its page and lights up");
            const int src[4] = { P_OSC1 + OP_PM_SRC, P_OSC1 + OP_WM_SRC, P_F_MSRC, P_PAN_MSRC }, amt[4] = { P_OSC1 + OP_PM_AMT, P_OSC1 + OP_WM_AMT, P_F_MAMT, P_PAN_MAMT };
            for (int k = 0; k < 4; k++) {
                const int before = sh.assigned(sh.encoderParam(k)).amount;
                sh.encoderStep(k, 5, false);
                check((int)proc.value(src[k]) == MS_LFO1 + l && (int)proc.value(amt[k]) == before + 5, "a turn assigns this LFO");
            }
            check((int)proc.value(P_OSC2 + OP_PM_SRC) == MS_LFO1 + l && (int)proc.value(P_OSC2 + OP_WM_SRC) == MS_LFO1 + l, "both oscillators");
            check((int)proc.value(P_OSC1 + OP_PM_CTRL) == MC_MAX, "heard without the wheel");
            b->onPress();
            check(sh.assignShown() < 0, "ASSIGN again: back");
        }
    }
    {
        /* tooltips: every part on both pages has a line of its own (not a guess from its last word) */
        UmProcessor proc;
        UmEditor ed(proc);
        auto &sh = ed.getShell();
        int without = 0, seen = 0;
        std::function<void(juce::Component &)> walk = [&](juce::Component &c) {
            using namespace um_ui;
            if (dynamic_cast<Control *>(&c) || dynamic_cast<Encoder *>(&c) || dynamic_cast<Button *>(&c) || dynamic_cast<Display *>(&c)) {
                const auto n = tipName(c);
                auto *b = dynamic_cast<Button *>(&c);
                if (n.isEmpty()) { if (!(b && b->name.startsWith("lfo led")) && !dynamic_cast<Encoder *>(&c)) { std::printf("      no name: %s\n", b ? b->name.toRawUTF8() : "?"); without++; } }
                else {
                    seen++;
                    const auto t = ed.tipLine(n);
                    if (std::getenv("TIPS")) std::printf("      %s: %s\n", n.toRawUTF8(), t.toRawUTF8());
                    if (t.length() < 5) { std::printf("      no line: %s\n", n.toRawUTF8()); without++; }
                }
            }
            for (auto *k : c.getChildren()) walk(*k);
        };
        walk(sh.panel); walk(sh.palette);
        for (int k = 1; k < 4; k++) { sh.envSel = k; walk(sh.panel); }
        for (int k = 1; k < um_ui::NSECT; k++) { sh.openSect((um_ui::Sect)k); for (int q = 0; q < 12; q++) { walk(sh.panel); sh.stepPage(1); } }
        check(without == 0 && seen > 200, "every part has its tooltip");
    }
    {
        /* the photographs are of this layout: change it and they must be taken again (tools/parts/render_panel.py) */
        UmProcessor proc;
        UmEditor ed(proc);
        auto &sh = ed.getShell();
        const juce::File dir = juce::File(__FILE__).getParentDirectory().getSiblingFile("parts/layout");
        auto same = [&](const char *f, const juce::String &t) { return dir.getChildFile(f).loadFileAsString().removeCharacters("\r") == t; };
        check(same("panel.json", um_ui::bakeText((int)um_ui::PanelView::W, (int)um_ui::PanelView::H, sh.panel.bakeParts())), "the panel's photograph shows this layout");
        check(same("faders.json", um_ui::bakeText((int)um_ui::Palette::W, (int)std::lround(um_ui::Palette::H), sh.palette.bakeParts())), "the fader page's photograph shows this layout");
    }
    std::printf(fails ? "%d FAILED\n" : "all ok\n", fails);
    return fails ? 1 : 0;
}
