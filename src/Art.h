/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (UNFASSBAR M) */
/* The pictures: the whole panel and the whole fader page as photographs of a 3D scene, seen straight from above
 * (tools/parts/render_panel.py builds it from the plugin's own layout: the powder-coated steel, the print, every knob,
 * key and slot, one studio light), and the few parts that change or move (the LEDs, the fader caps), each with its
 * shadow in the picture's alpha. What is drawn by code on top: the display behind its glass, the knobs' lines, the
 * keys' names and light, the maker's sticker. */
#pragma once
#include <juce_graphics/juce_graphics.h>
#include <vector>

namespace um_art {

void releaseCaches();

enum PartId { PANEL, FADERS, LED0, LED1, CAP0, CAP1, CAP2, CAP3, GLASS_PANEL, GLASS_FADERS, NPARTS };
/* c: the part's middle, width: the picture's width in units; at: where in the picture c lies */
void part(juce::Graphics &g, PartId id, juce::Point<float> c, float width, float at = 0.5f, float alpha = 1.0f, float turn = 0.0f);
/* a whole page's photograph into r */
void baked(juce::Graphics &g, PartId id, juce::Rectangle<float> r);
/* the display behind its glass: what the glass throws back (rendered in the same scene as the panel: the lamp over it, whose
   sheen runs on in the coat round it), the bezel's shadow, dust and a hair on it */
void glass(juce::Graphics &g, juce::Rectangle<float> r, bool faders);
/* the maker's tag as a worn vinyl sticker, a hair askew, one corner lifting */
void sticker(juce::Graphics &g, juce::Rectangle<float> st, const juce::Image &tag);

} // namespace um_art
