# PILSNER-23 – changes

The newest first. To release a new version: raise the number in VERSION and put its notes here under
"## <the new number>". After the merge into main the release is made by itself (auto-release.yml), the
downloads are built into it, and the website and the Discord post follow.

## 0.1.1
- Fixed: the plugin could crash when the DAW unloads it (reported in Nuendo 15 on Windows 10) - the fonts and the switches' pictures are now let go with the last open window instead of living until the library is unloaded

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
