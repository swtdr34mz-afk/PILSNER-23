# PILSNER-23 – changes

The newest first. Pull requests put their notes under "## Unreleased", each point on one line (the notes go into the
Discord post as they are; `[minor]` / `[major]` on a line for a bigger version step, `<!-- no-announce -->` for no
post), and leave VERSION alone. After the merge into main the release is made by itself (auto-release.yml): it
raises the version, renames "## Unreleased" to it, builds the downloads into the release, and the website and the
Discord post follow.

## Unreleased

## 2.3
- **STEMS**: one click and every drum is a WAV of its own, plus the whole mix, all the same length from the first beat on. They land in Documents/swtdr34mz/PILSNER-23/Stems <!-- no-announce -->

## 2.2
- Windows: the open window needs less CPU while knobs move, by automation or MIDI. It looks the same as before. <!-- no-announce -->
- While you drag the window's corner one picture is stretched, and drawn sharp again the moment you stop. <!-- no-announce -->

## 2.1
- UNDO and REDO in the top bar, for loops, cables and presets (Ctrl/Cmd + Z, with Shift to go forward). <!-- no-announce -->
- In D4WN, BEAT shows the four loops as steps: each hit keeps its loudness and its own timing, and the cables play along. <!-- no-announce -->

## 2.0
- The classic red panel is back, and it is the one you see when you open the plugin
- The new panel stays as an option: flip the CLASSIC / NEW toggle at the bottom right. Your choice is remembered, and sound, patches and presets are the same on both
- Everything fixed in 1.9 works on both panels: cleaner automation moves, cables that keep their colour, safe menus
- Fix: the classic panel prints the MIDI notes that really play the channels (36, 41, 38, 42, or the old map if you chose it)

## 1.9
- New look: the panel is laid out like the real thing now - four colours to choose from (SETUP, COLOUR: graphite, dark green, mint, white), a black printed frame, white-capped and black pointer knobs, steel pins, toggles and touch plates, all modelled in 3D and rendered under one lamp
- The patch pins sit right beside what they belong to: an arrow into a pin is an input, an arrow out of it an output. All your patches and presets stay as they were
- New: all four loops in one window - hits, play heads and lengths at a glance
- Fix: no more crash on a mono track
- Fix: closing the window while a menu or the SAVE window is open is safe
- Fix: the mouse wheel sends the DAW one clean automation move, SHIFT in the middle of a drag no longer makes the knob jump, a cable keeps its colour when you move it
- New: SETUP, CABLES: see-through cables, for a free view of the knobs under them

## 1.8
- The toggle switches are rebuilt as real 3D models: up, down and middle now read at a glance. <!-- no-announce -->

## 1.7
- Fix: TEMPO works while your DAW is stopped; while it plays, the DAW's tempo counts. <!-- no-announce -->
- The window opens a little smaller the first time, so it fits into small screens and FL Studio's frame. <!-- no-announce -->

## 1.6
- Sound: cleaner hats (the metal's overtones no longer fold back as a hiss that ignores TUNE) and a cleaner master DRIVE, both at the same level as before. <!-- no-announce -->

## 1.5
- The save window closes after SAVE: it no longer stays on screen

## 1.4
- The toggle switches show their position clearly: the lever leans further over, and the name of the selected setting lights up beside it (LFO SHAPE, QUANTIZE, BITS, HAT / CYMB, CYCLE)

## 1.3
- Preset 7 (FASS OHNE BODEN) no longer loops kick and snare on its own - it plays from its loops now, and stops when the song stops

## 1.2
- Fix: knobs and the mouse wheel send the DAW one clean automation move each (no stuck touch, no jagged curve); trackpad scrolling no longer races; the phone remote keeps the order of quick moves. <!-- no-announce -->

## 1.1
- Fix: the window opens again at once - the drawn panel stays ready while the plugin is loaded instead of being drawn anew every time <!-- no-announce -->

## 1.0
- Version 1.0: version numbers are now the same scheme across all plugins. <!-- no-announce -->
- Windows: no longer needs the Visual C++ runtime installed – fixes the plugin not showing up in some DAWs (e.g. Ableton Live on Windows 10). <!-- no-announce -->

## 0.3.9
- Look: the Ko-fi cup has a rim now. <!-- no-announce -->

## 0.3.8
- New: a small Ko-fi button beside the ? (and "Support me on Ko-fi" in its menu). <!-- no-announce -->
- New: the Mac app has its own icon. <!-- no-announce -->
- Fix: built with JUCE 8.0.15 (window under Wine). <!-- no-announce -->

## 0.3.7
- Fix: presets you moved or deleted (e.g. the Legacy folder) no longer come back on the next start or update. <!-- no-announce -->

## 0.3.6
- SWTD Link: in the D4WN DAW the step rack names its lanes after the four channels, locks their own knobs per lane and switches the machine to DAW mode <!-- no-announce -->

## 0.3.5
- Fixed: old hover-tip texts could stay on screen over the panel after the tip faded out (Windows, e.g. Studio One) until the window was resized. <!-- no-announce -->

## 0.3.4
- HiDPI screens (Cubase on Windows at 150 % or 200 %): the window fits the screen, resize corner included <!-- no-announce -->

## 0.3.3
- Your own files (presets, settings) now live together in one main folder, Documents/swtdr34mz/<plugin>, instead of a folder per plugin directly in Documents. An existing folder moves in by itself on the first start. <!-- no-announce -->

## 0.3.2
- New: the manual is now inside the plugin. "?" → Manual opens it right on the panel, no internet needed (Esc or X closes it). The online manual with pictures is still one click away. <!-- no-announce -->

## 0.3.1
- Mac: the standalone app no longer crashes when you press "Bluetooth MIDI" in the Audio/MIDI settings - macOS now asks once for Bluetooth access and Bluetooth MIDI devices work <!-- no-announce -->

## 0.3.0
 New: individual outputs - BD, BASS, SNARE and HATS each get a stereo output of their own (switch them on in your DAW). And SETUP in the top bar: MODE DAWLESS (the loops play) or DAW (they stay quiet, your DAW plays the channels by MIDI notes), OUTS MIX or SPLIT (a channel with its own output plays only there; the echo and reverb stay on the main out), MIDI notes in the General MIDI map (36, 41, 38, 42; older projects keep 36-39). (Thanks Manu Mistral and Mywpmusic for the ideas!)

## 0.2.7
- New: Cmd/Ctrl-click a knob and type its value (Enter sets it, Esc or a click elsewhere cancels).
- Fix: no more click when you turn a knob fast or a preset/automation jumps it - every knob now glides over a few milliseconds (drive, levels, room and delay amount, master).

## 0.2.6
<!-- no-announce -->
- Mac installer: the VST3 now goes into /Library/Audio/Plug-Ins/VST3/SWTDR34MZ (same as P0RT4L); an older copy right in VST3 is removed, so the DAW does not list it twice.

## 0.2.5
- Fix: the window opens at the size you left it at again. The screen check from the last update shrank it too eagerly; now it only steps in when the window really would not fit on your screen. (Thanks Mywpmusic for the report!)

## 0.2.4
- Fix: the window no longer opens larger than your screen. A fresh install (or a size kept from a bigger screen) now opens at most about 86 % of the screen wide and 78 % high, so the title bar and the resize corner stay in reach - e.g. in Cubase. (Thanks jptoojptoo for the report!)

## 0.2.3
<!-- no-announce -->
- The line under the panel's name now reads ORGANISMIC DRUM MACHINE.

## 0.2.2
- Larger print on the panel and the patch bay, the small print most of all: easier to read, also on a 1080p screen.

## 0.2.1
- The light now falls on the panel: a broad pool from the upper left, darker towards the lower right, the lamp's reflection in the enamel
- New knobs as on the original: a black knurled skirt, a white cap, the white pointer down to the edge
- New patch pins: ribbed stainless steel, standing up out of the panel, each with its long shadow
- New cables: thin glossy wires, alligator clips in soft tapered PVC boots with steel jaws, soft shadows

## 0.2.0
New: TOOLTIPS. Hold the mouse over any knob, fader or button: its name and one line on what it does (the same words as in the new manual). New: the ? button: it opens the manual, and switches the tooltips off and on again (for all swtdr34mz plugins at once).

## 0.1.1
- Resizing the window and the section zoom are smooth now: while the window moves, the panel's pictures are only stretched, and they are made sharp again the moment it rests - using all of the computer's cores (before, every frame of a resize redrew the whole panel pixel by pixel and the window stuttered)
- Closing FL Studio (or any host) with PILSNER-23 loaded no longer hangs: the fonts are let go when the last window closes, not when the host unloads the plugin

## 0.1.0
The first release. An organismic, semi-modular drum machine in the spirit of the SOMA Pulsar-23:
- Four channels - BD, BASS, SNARE, HATS/CYMBAL - each with its shaper: decay, sustain (turn it up and the drum becomes a drone) and cycle (it triggers itself)
- Four loopers instead of a step sequencer: hit REC, play the pads (or MIDI notes 36-39), the hits stay where you played them. Each loop its own length (1-16 beats), so they drift against each other; quantize off, 1/16 or 1/32
- The patch field: drag cables with alligator clips between brass and nickel posts. Triggers, FM, cutoff, color, REC inputs; clock divisions, envelopes, loops, the channels' sound, WIRRWARR and the LFO as outputs
- WIRRWARR: a shift register that slowly forgets its pattern (chaos), two gates, two stepped CVs
- Room and ping-pong echo with sends, drive, volume
- The panel in deep red enamel, black print, a slate-grey frame and a black patch field
- 8 factory presets and your own (knobs, cables and loops in one), the section zoom, the window keeps its size
- Right-click any knob or switch for MIDI learn
- VST3 for Windows, VST3/AU/Standalone (with installer) for the Mac, VST3/LV2/Standalone for Linux
