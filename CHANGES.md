# UNFASSBAR M – changes

The newest first. Pull requests put their notes under "## Unreleased", each point on one line (the notes go into the
Discord post as they are; `[minor]` / `[major]` on a line for a bigger version step, `<!-- no-announce -->` for no
post), and leave VERSION alone. After the merge into main the release is made by itself (auto-release.yml): it
raises the version, renames "## Unreleased" to it, builds the downloads into the release, and the website and the
Discord post follow.

## Unreleased

## 2.3
- Fix: when a DAW resets all controllers (CC 121) the sustain pedal is up again, no note stays held. <!-- no-announce -->

## 2.2
- The filter envelope now opens the filter all the way: with CUTOFF closed and the envelope amount at its end it used to stop short of the top, and from an open filter downwards it stopped short of closed. The lower half of the amount knob is as before, the upper half reaches further. Your projects and presets sound as they did. <!-- no-announce -->

## 2.1
- LFOs: a new ASSIGN key on each. It opens a page in the display with everything that LFO can move - pitch, wave, cutoff, pan - one knob each. Turn it and you hear it at once.
- New VOICE LIMIT (VCA key, page Voices / CPU, or on the FADERS page): never more voices than you allow, down to one. 4 instead of 16 takes less than a third of the CPU.
- The Voices / CPU page shows how many voices play right now.

## 2.0
- MPE: the slide (CC 74) no longer shuts the filter on controllers that start it at 0 (like the Osmose). New MPE SLIDE menu: UP ONLY (new default), AROUND KNOB (the old way, kept by older projects) or OFF, plus its depth. <!-- no-announce -->

## 1.9
- Windows: dragging the window's corner is smooth again. One picture is stretched, and drawn sharp the moment you stop. <!-- no-announce -->

## 1.8
- Windows: the open window needs less CPU while knobs move, by automation or MIDI. It looks the same as before. <!-- no-announce -->
- While you drag the window's corner the panel is only stretched, and drawn sharp again the moment you stop. <!-- no-announce -->

## 1.7
- Every knob, key and fader has its own tooltip now, in plain words: the keys (STORE, COMPARE, PLAY, HOLD, SELECT, the display's row ...) had none, and some knobs' lines said next to nothing.
- ARP Speed: with the clock source on Host the display says so, instead of showing a tempo that is not used.
- Fix: COMPARE tells the host about each value it changes, and only those.
- The built-in manual follows the new panel.

## 1.6
- A completely new face: the whole synth is now a 3D scene photographed straight from above - folded steel with a real powder coat, turned and blasted aluminium caps in black, silver and wine red, silicone keys, one studio light with true shadows and reflections, a little dust and a few hairs where no cloth gets to.
- Laid out like the hardware: both oscillators on the left, the filter under the display, the envelopes along the bottom.
- The keys carry their names and light up from inside; two new arrow keys step through the sounds.
- A table over the envelope knobs shows which time or level each knob reaches.
- The fader page in the same look, with longer faders.
- Fix: HOLD switched off leaves the arpeggiator as it was before (it kept playing).
- Fix: the tooltips of the envelope knobs name what they reach in WAVE and FREE.

## 1.5
- Fix: turning the encoders under the display writes one clean automation move, from the press to the release (it was one per click). <!-- no-announce -->

## 1.4
- MIDI Learn keeps the channel: the same CC on two channels can drive two controls (CH1 CC45 and CH2 CC45); CCs learned before still answer on every channel <!-- no-announce -->
- Fix: a knob turned with the mouse wheel just before the window closes no longer loses its automation in the DAW <!-- no-announce -->

## 1.3
- Fix: knobs and the mouse wheel send the DAW one clean automation move each (no stuck touch, no jagged curve); trackpad scrolling no longer races; the phone remote keeps the order of quick moves. <!-- no-announce -->

## 1.2
- New: the preset menu opens your preset folder (Explorer, Finder or file manager) and imports presets: .unfassbar files or a .zip of them. <!-- no-announce -->

## 1.1
- Fix: the window opens again at once - the drawn panel stays ready while the plugin is loaded instead of being drawn anew every time <!-- no-announce -->

## 1.0
- Version 1.0: version numbers are now the same scheme across all plugins. <!-- no-announce -->

## 0.7
- Windows: no longer needs the Visual C++ runtime installed – fixes the plugin not showing up in some DAWs (e.g. Ableton Live on Windows 10). <!-- no-announce -->

## 0.6.16
- Sound: VCM key follow - each voice card now also has its own slight tuning scale, spot on at middle C and a few cents sharp or flat towards the ends of the keyboard, like the expo converters of real voice cards. <!-- no-announce -->

## 0.6.15
- Look: the Ko-fi cup has a rim now. <!-- no-announce -->
- New: a small Ko-fi button beside the ? (and "Support me on Ko-fi" in its menu). <!-- no-announce -->
- New: the Mac app has its own icon. <!-- no-announce -->
- Fix: built with JUCE 8.0.15 (window under Wine). <!-- no-announce -->

## 0.6.14
- Mac: the download is back (the previous version was released without it). <!-- no-announce -->

## 0.6.13
- Fix: a fast swipe on the phone remote could crash the DAW; a wrong key from one device no longer locks out your phone. <!-- no-announce -->
- Fix: program changes no longer click for a moment; MPE no longer switches itself on after a stuck note; MIDI Learn now writes clean automation; a project keeps its program by name. <!-- no-announce -->

## 0.6.12
- Fix: presets you moved or deleted (e.g. the Legacy folder) no longer come back on the next start or update. <!-- no-announce -->

## 0.6.11
- Sound: a new output stage keeps big chords clean - a limiter rides the level instead of clipping, shrill highs tamed, never past -3 dBFS. <!-- no-announce -->

## 0.6.10
- MIDI Learn in the plugin itself: right click on a control, "MIDI Learn", move a knob on your controller - works in every DAW (Ableton too) and the Standalone; "Forget MIDI" removes it; saved with the project <!-- no-announce -->

## 0.6.9
- Fixed: old hover-tip texts could stay on screen over the panel after the tip faded out (Windows, e.g. Studio One) until the window was resized. <!-- no-announce -->

## 0.6.8
- HiDPI screens (Cubase on Windows at 150 % or 200 %): the window fits the screen, resize corner included <!-- no-announce -->

## 0.6.7
- Smoother filter knobs (two smoothing stages, so DAW automation and the knob's steps glide without stairs) <!-- no-announce -->

## 0.6.6
- MPE now switches itself on as soon as an MPE controller plays (or sends its MPE message) - no setting needed. The MPE switch still forces it on. <!-- no-announce -->

## 0.6.5
- Wavetables reworked: ORGAN 1-8 are now eight different organs (drawbars pulled in turn, a walking flute, percussion, combo, church mixture, overdrive) and COMB 1-8 really sweep (moving notches and resonant peaks). PULSE 5, PULSE 8, PD 7, STACK 5, STACK 6, STACK 8 and VOX 6 got new, distinct waves. Sounds using these tables will sound different. Thanks hypr for the report!
- A new test makes sure no two wavetables sound alike and none stands still <!-- no-announce -->

## 0.6.4
- Your own files (presets, settings) now live together in one main folder, Documents/swtdr34mz/<plugin>, instead of a folder per plugin directly in Documents. An existing folder moves in by itself on the first start. <!-- no-announce -->
- Your own presets come back: sounds saved in another place (an older name of the plugin's folder, or Documents/AppData when one of them was blocked on a start) are gathered once into your presets, folders included; nothing is overwritten or deleted <!-- no-announce -->

## 0.6.3
- Mac: the standalone app no longer crashes when you press "Bluetooth MIDI" in the Audio/MIDI settings - macOS now asks once for Bluetooth access and Bluetooth MIDI devices work <!-- no-announce -->

## 0.6.2
- New: the manual is now inside the plugin. "?" → Manual opens it right on the panel, no internet needed (Esc or X closes it). The online manual with pictures is still one click away. <!-- no-announce -->

## 0.6.1
- Your own presets can live in folders now: every subfolder of your preset folder (Bass, Pluck, Pads ...) shows up as its own category in the preset menu <!-- no-announce -->

## 0.6.0
- A fresh start: the factory is now the INIT PATCH plus three SIGNATURE sounds to learn from - WELLENSALAT PAD (pad), WAVE PIANO (poly) and RESO BASS (bass). UNFASSBAR M is an instrument to learn, not a preset dispenser
- Already had UNFASSBAR M? Your own programs stay right where they are, and the old factory programs are kept for you in Programs/Legacy
- New players get a short welcome card on the first start: start from INIT, learn from the SIGNATURE sounds, share your best sound on Discord - the Preset of the Month ships in the next update

## 0.5.3
- Fix: knobs and caps are fully solid - nothing shows through them anymore.

## 0.5.2
- MPE: switch it on in the patch menu - each note its own pitch bend (48 semitones), pressure and slide (CC 74); saved with the project

## 0.5.1
- The panel and the fader page now carry our own /// mark in front of the name instead of the big red M.

## 0.5.0
- New: VCM (VCA > Global page and the FADERS page, also on the phone): every voice gets its own small, fixed character - its oscillators a few cents off, its filter a little brighter or darker, its envelopes a shade quicker or slower - like a real instrument built from voice cards. 0 = off, so existing sounds stay as they are.
- The ? now sits right beside PHONE, and Section zoom can be switched on or off there (off by default).

## 0.4.13
<!-- no-announce -->
- Mac installer: the VST3 now goes into /Library/Audio/Plug-Ins/VST3/SWTDR34MZ (same as P0RT4L); an older copy right in VST3 is removed, so the DAW does not list it twice.

## 0.4.12
- Tests: a click test (wave, the effects in and out, a cutoff jump while a chord sounds) and a NaN test with every parameter at random run on every build. <!-- no-announce -->

## 0.4.11
- Type a value: Cmd-click (Ctrl-click on Windows/Linux) a knob or fader, type the number (units as shown: k, Hz, ms, s ...) or a switch's setting, Enter. Esc or a click elsewhere closes the box.

## 0.4.10
- Fix: chord changes written in the DAW keep every note - a note shared by both chords (its new start arriving before the old end) no longer drops out of the arpeggio or gets cut.

## 0.4.9
- Tests: the amp envelope's longest release is checked on every build. <!-- no-announce -->

## 0.4.8
- Fix: your own patches stay selected. After WRITE (or loading one of yours) the panel no longer jumps back to the last factory patch, and a project or DAW preset now remembers which patch was open, yours included (Cubase). (Thanks for the reports on Discord!)

## 0.4.7
- The display now also shows what you turn on a MIDI controller (MIDI learn) or what host automation moves: name and value, just like turning a knob with the mouse.

## 0.4.6
- Fix: Phone remote times out on some Windows PCs. The QR code could carry the address of Windows' Mobile Hotspot instead of your Wi-Fi. The plugin now picks the Wi-Fi first, and a new Network button in the PHONE panel switches to the next address if your PC has several. (Thanks Mywpmusic for the report!)
- Fix: Fast swipes on the phone remote no longer make a knob jump back and forth on a busy Wi-Fi.

## 0.4.5
- Fix: the window opens at the size you left it at again. The screen check from the last update shrank it too eagerly; now it only steps in when the window really would not fit on your screen. (Thanks Mywpmusic for the report!)

## 0.4.4
- Fix: the window no longer opens larger than your screen. A fresh install (or a size kept from a bigger screen) now opens at most about 86 % of the screen wide and 78 % high, so the title bar and the resize corner stay in reach - e.g. in Cubase. (Thanks jptoojptoo for the report!)

## 0.4.3
<!-- no-announce -->
- A preset has a new name (same sound): WELLENSALAT PAD.

## 0.4.2
- Larger print on the panel, easier to read, also on a 1080p screen; long names get a little narrower instead of running into their neighbours.

## 0.4.1
<!-- no-announce -->
Fix: the phone remote connects at once - a phone browser's spare connections no longer hold it up, so no more scanning the QR code twice. The PHONE panel now says that Windows and the phone each ask once about network access.

## 0.4.0
New: TOOLTIPS. Hold the mouse over any knob, fader or button: its name and one line on what it does (the same words as in the new manual). New: the ? button: it opens the manual, and switches the tooltips off and on again (for all swtdr34mz plugins at once).

## 0.3.0
New: PHONE REMOTE. Click PHONE in the header (left of the plaque), switch it on and scan the QR code with your phone (same Wi-Fi). The phone gets the wavetables' start positions, the filters, both envelopes, the mix, the arpeggiator, glide, ALL OFF and the programs - nothing to install. Windows may ask once about network access: allow it for private networks.
New: your own phone page: tap EDIT on the phone to choose what is on it - hide controls, add any other control of the plugin, move and rename them, pick knob, fader or list and make your own tabs. Saved on this computer; DEFAULT brings the original page back.

## 0.2.1
<!-- no-announce -->
New: a Mac installer (.pkg). Double-click it and the VST3, the AU and the standalone app go into the right folders - no copying and no Terminal (xattr) step any more. The first time, macOS asks once: System Settings -> Privacy & Security -> Open Anyway. Under Customize you can leave parts out.
Based on the installer Adrian Dantas (github.com/adriandantas) built for HYDRATE - thank you!

## 0.2.0
- The sound, closer to the original (after its manual and reviews): CLASSIC oscillators now run on the old fixed 240 kHz clock with 8-bit stepped waves (the grit in the bass), MODERN is band-limited to about 18.5 kHz.
- The analogue filter on the hardware's scale: cutoff 50 is C6 (1046.5 Hz), self-oscillation starts at resonance 80 and tunes to the cutoff, the bass thins as the resonance rises, keytrack +63 follows the keys 1:1.
- The mixer saturates the filter from oscillator level 75 upwards; the ASIC bug only wraps when both levels together go past the top.
- New: the digital 12 dB filter (low / band / high pass) in front of the analogue one, with its own cutoff, resonance and modulation.
- New: the VCF envelope has a DELAY (DADSR); the VCF envelope amount now adds velocity on top.
- LFOs as on the hardware: sine, triangle, pulse, random, S&H with SYMMETRY, HUMANIZE and SYNC (off: each voice its own LFO, restarted per note).
- PLAY now has POLY, MONO RETRIG, MONO LEGATO and UNISON; the arpeggiator's direction MOVE UP replaces random.
- Projects and sounds from 0.1.x are converted when loaded and keep sounding the same.

## 0.1.1
- New look: retro blue with a bold double white frame, thick white section frames and white name plates, a white band between the rows; the M stays red.
- Photoreal knobs: solid bodies lit pixel by pixel - knurled black skirts, polished chamfers, turned aluminium caps with their bow-tie shine, a glossy red dial standing on each wavetable ring; no two alike.
- The fader page in the same style.
- Fixed: the mode keys reached into the display (and their row now ends flush with its right edge), the display's encoders sat on the frame, the faders / panic labels crossed the frame line.

## 0.1.0
- First version: a wavetable synth after a German desktop wavetable synth of 2021 (and the 1989 classic behind it), its blue metal top with every section where it stands.
- Two wavetable oscillators with the double knob (black ring: the wavetable, red dial: the start wave), octave, semitone, detune, the wave envelope's depth; pitch and wave modulation with source, control and amount.
- CLASSIC mode: 8-bit waves without anti-aliasing, the table stepped wave by wave, the ASIC bug (the sum overflowing); MODERN mode: band-limited and smooth, hard sync and ring modulation.
- 96 own wavetables in twelve families (RESO, PULSE, SYNC, VOX, ORGAN, METAL, FM, PD, FOLD, DIGITAL, STACK, COMB), 61 waves each plus triangle, square and saw.
- Mixer (osc 1, osc 2, pink noise, ring mod) driving a 24 dB ladder low-pass with saturation; self-oscillation from about 80.
- Four envelopes: VCF and VCA ADSR, the 8-point WAVE envelope with key-off point and loop, the 4-point FREE envelope (bipolar, loop and release loop).
- Two LFOs (sine, triangle, pulse, saw, random, S&H; free or clocked to the host; delay), glide, poly / mono / unison, 8 or 16 voices.
- Arpeggiator: normal, one shot, hold; 16 patterns; up, down, alt up, alt down, random and chord; 1-4 octaves; its own tempo or the host's.
- The display: a graphic screen with the eight mode keys' pages, the wavetable with the wave playing right now, the envelopes, LFOs, filter curve and arp pattern; four encoders under it.
- Section zoom (a click on a section's name), a fader page with every parameter (FADERS / PANEL), the window's size kept, STORE / COMPARE, right-click on any control for the DAW's menu (MIDI Learn), CC 74 around the cutoff.
- 35 factory sounds: pads, keys, basses, leads, arps and FX.
- VST3 for Windows, VST3 / AU / Standalone for the Mac, VST3 / LV2 / Standalone for Linux.
