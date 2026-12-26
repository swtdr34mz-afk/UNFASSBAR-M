/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (UNFASSBAR M) */
/* The panel as a picture (for the README, the website, checking the look without a DAW):
 *   um_render out.png [sound] [scale] [view: panel, faders] [a section to zoom, or a mode key's page: osc, wave, env, ...] */
#include "../../src/PluginEditor.h"
#include <iostream>

/* um_render --bake DIR: what the 3D scene is built from - each page's print, flat, and its parts' places */
static bool bake(const juce::File &dir, const juce::String &name, int w, int h, float scale, const std::vector<um_ui::Bake> &parts, const std::function<void(juce::Graphics &)> &print)
{
    juce::Image img(juce::Image::RGB, (int)std::lround((float)w * scale), (int)std::lround((float)h * scale), true);
    { juce::Graphics g(img); g.addTransform(juce::AffineTransform::scale(scale)); print(g); }
    auto f = dir.getChildFile(name + "_print.png"); f.deleteFile();
    { juce::FileOutputStream os(f); juce::PNGImageFormat png; if (!png.writeImageToStream(img, os)) return false; }
    return dir.getChildFile(name + ".json").replaceWithText(um_ui::bakeText(w, h, parts), false, false, "\n");
}

int main(int argc, char **argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    if (argc > 2 && juce::String(argv[1]) == "--bake") {
        UmProcessor proc;
        UmEditor ed(proc);
        auto &sh = ed.getShell();
        const auto dir = juce::File::getCurrentWorkingDirectory().getChildFile(argv[2]);
        dir.createDirectory();
        return bake(dir, "panel", (int)um_ui::PanelView::W, (int)um_ui::PanelView::H, 3.0f, sh.panel.bakeParts(), [&](juce::Graphics &g) { sh.panel.paintPrint(g); }) &&
               bake(dir, "faders", (int)um_ui::Palette::W, (int)std::lround(um_ui::Palette::H), 2.4f, sh.palette.bakeParts(), [&](juce::Graphics &g) { sh.palette.paintPrint(g); }) ? 0 : 1;
    }
    juce::String out = argc > 1 ? argv[1] : "panel.png";
    int preset = argc > 2 ? juce::String(argv[2]).getIntValue() : 1;
    float scale = argc > 3 ? juce::String(argv[3]).getFloatValue() : 1.0f;
    bool whole = argc > 4 && juce::String(argv[4]) == "editor";   /* (the window itself: with the ? and Ko-fi) */
    bool faders = argc > 4 && juce::String(argv[4]) == "faders";
    juce::String extra = argc > 5 ? juce::String(argv[5]) : juce::String();
    {
        UmProcessor proc;
        proc.setCurrentProgram(preset);
        proc.uiPalette.store(faders ? 1 : 0);
        UmEditor ed(proc);
        auto &shell = ed.getShell();
        shell.setTransform({});
        shell.panel.renderFaceNow(juce::jlimit(1.0f, 2.5f, std::ceil(scale * 2.0f) / 2.0f));
        const char *keys[] = { "", "arp", "lfo", "env", "osc", "wave", "mix", "vcf", "vca" };
        bool page = false;
        for (int k = 1; k < um_ui::NSECT; k++) if (extra == keys[k]) { shell.openSect((um_ui::Sect)k); page = true; }
        if (extra.startsWith("assign")) {   /* (LFO 1's ASSIGN page, "assignset" with something on it) */
            shell.openAssign(0); page = true;
            if (extra == "assignset") { shell.encoderStep(0, 4, false); shell.encoderStep(2, 22, false); }
        }
        if (extra == "voices") { shell.openSect(um_ui::S_VCA); shell.stepPage(2); page = true; }
        if (extra.isNotEmpty() && !page) {
            auto secs = shell.panel.zoomSections();
            auto area = shell.panel.sectionArea(extra);
            for (int i = 0; i < (int)secs.size(); i++)
                if (secs[(size_t)i].area == area) shell.zoom.zoomTo(i);   /* (not on screen: at once) */
        }
        shell.panel.tick();
        shell.palette.tick();
        if (whole) { ed.setSize((int)std::lround(um_ui::PanelView::W * scale), (int)std::lround(um_ui::PanelView::H * scale)); }
        auto img = whole ? ed.createComponentSnapshot(ed.getLocalBounds(), true, 1.0f) : shell.createComponentSnapshot(shell.getLocalBounds(), true, scale);
        juce::File f = juce::File::getCurrentWorkingDirectory().getChildFile(out);
        f.deleteFile();
        juce::FileOutputStream os(f);
        juce::PNGImageFormat png;
        if (!png.writeImageToStream(img, os)) { std::cerr << "could not write " << out << "\n"; return 1; }
        std::cout << "wrote " << out << " (" << img.getWidth() << " x " << img.getHeight() << ")\n";
    }
    return 0;
}
