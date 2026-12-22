# UNFASSBAR M - where it stands

- 22 Dec 2026: the GUI rebuilt (branch `new-gui`, label `hold` until it is approved): seen straight from above, laid out
  like the hardware, 2100 x 1320 units; the fader page 2600 x 1634 of its own units, scaled into the same place.
- Each page is one photograph of a 3D scene (`res/baked/panel.jpg`, `faders.jpg`). After any change of layout, print or
  colour take it again, or `ui_test` fails:
    1. `um_render --bake tools/parts/layout`   (the print and the parts' places, from `PanelView::build()` / `Palette::layout()`)
    2. `PPU=2 SAMPLES=96 python3 tools/parts/render_panel.py panel`, `PPU=1.6 SAMPLES=80 ... faders`   (about 15 minutes each on 2 cores;
       `sprites`: the LEDs and fader caps). A quick look: `DRAFT=1 PPU=1 SAMPLES=32`, a piece of it: `CROP=x,y,w,h`.
- No lamp mirrored across the display or the coat: tried and turned down (too much). Dust and hairs stay.
- Drawn by code on top: the knobs' lines, the keys' names and light, the display, the sticker, the lit LEDs, the fader caps.
- The window's kept size is a share of `UmEditor::REF`, not of the panel's units.
- Tests: `tools/render/ui_test.cpp` (overlaps, frames, clicks at the parts' edges, photograph = layout), StandardTest in the CI.
- Next: after the release new pictures for the website card and the manual; the tooltips "LFO RATE" / "LFO SHAPE" want better words
  (in the manual tools); ARP Speed does nothing while its clock source is HOST (as on the hardware) - say so in the display?
