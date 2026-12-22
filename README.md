# PILSNER-23

An organismic, semi-modular drum machine in the spirit of the SOMA Laboratory **Pulsar-23**, as a **VST3** for
Windows, the Mac and Linux, an **AU** for the Mac, an **LV2** for Linux and a **standalone app**. By **swtdr34mz**.

Unofficial: not made, endorsed or supported by SOMA Laboratory. Its own sounds, its own circuits in code.

![PILSNER-23](docs/panel.png)

## Download

[Releases](https://github.com/swtdr34mz-afk/PILSNER-23/releases/latest): `PILSNER-23-<version>-Windows.zip` (the
VST3), `PILSNER-23-<version>-macOS.pkg` (the installer: VST3, AU, app) or `.zip`, `PILSNER-23-<version>-Linux.tar.gz`
(VST3, LV2, app).

**Windows:** the folder `PILSNER-23.vst3` into `C:\Program Files\Common Files\VST3\`.
**Mac:** double-click the `.pkg` - it puts everything in place, no Terminal step. The first time, macOS asks once:
System Settings -> Privacy & Security -> Open Anyway.
**Linux:** the `.vst3` into `~/.vst3/`, the `.lv2` into `~/.lv2/`.

Join the Discord for bugs and wishes. Support: [ko-fi.com/swtdr34mz](https://ko-fi.com/swtdr34mz)

## The channels

| Channel | Controls |
|---|---|
| BD | Tune, Punch (the pitch sweep), Click, Drive, FM (±), FX Send |
| BASS | Tune, Wave (sine - triangle - saw - square), Cutoff, Resonance, FM (±), FX Send |
| SNARE | Tune (two heads), Tone (heads / snares), Snap (the snares' colour), Rattle (their length), FM (±), FX Send |
| HATS | Tune, Metal (noise - six square waves), Color, HAT / CYMB, FM (±), FX Send |

Each channel has its **shaper**: Decay, **Sustain** (above zero the channel never falls silent - a drone, a noise
bed) and **Cycle** (it triggers itself again and again). Its **Level**, its looper's **Loop Beats** (1 ... 16), REC
and CLEAR, and a pad to play it (harder nearer its top; a steel plate, **HIT**, on the new panel).

## The loopers

Four of them, one per channel. There is no step grid: press REC and play the pad (or MIDI notes 36, 41, 38, 42: BD, BASS, SNARE, HATS) - the
hits are kept where you played them and come round again every loop. Each looper its own length, so a 5-beat loop
drifts against a 4-beat one. QUANTIZE (OFF, 1/16, 1/32) pulls new hits onto a grid. The strip under
each pad (the LOOPS window on the new panel) shows its beats, its hits, where it is. They run on the DAW's transport; with the DAW stopped (and in the
standalone app) on their own clock - RUN (REC starts it, too).

## The patch field

Drag from one post to another to patch - an **output** (its name in a box) to an **input**. On the new panel the pins sit
beside what they belong to: an arrow leaves an output and points into an input (MOD at FM, CUTOFF and COLOR). Any output into any number of inputs, any number of cables into an input (they add up).

- **Inputs:** TRIG (each channel; with nothing in it, it plays its looper), FM (each channel's pitch, by its FM
  knob), REC (records into the looper - patch WIRRWARR in and let it write the groove), CUTOFF (the bass), COLOR
  (the hats), CLOCK IN (WIRRWARR's clock; with nothing in it, its RATE).
- **Outputs:** each channel's OUT (its sound - audio-rate FM), ENV (its shaper) and LOOP (its looper's hits); the
  clock: 1/32, 1/16, 1/8, 1/8T, 1/4, 1/2, BAR; WIRRWARR: GATE A, GATE B, CV A, CV B; the LFO.

Pulling a cable's end off an input takes it away (or to another input). Double-click a post: everything on it is
unplugged; right-click: its cables, one by one. UNPLUG ALL clears the field.

- **Two panels:** the toggle at the bottom right goes from the CLASSIC panel to the NEW one, laid out like the real thing, and back (SETUP, PANEL, too). The choice is kept.
- **Colour, cables:** on the new panel, SETUP has the case's colour (DARK GREEN, GRAPHITE, MINT, WHITE) and see-through cables.
- **Tooltips:** hold the mouse over a control: its name and one line on what it does. The **?** opens the manual and switches the tooltips off and on (for all swtdr34mz plugins).

**WIRRWARR** is a shift register (8 or 16 bits) that repeats its pattern - and with CHAOS turned up, forgets a bit
of it now and then. **LFO**: triangle, square or random steps, 0.05 ... 40 Hz.

## Out

A room (ROOM, ROOM LVL) and a ping-pong echo (ECHO TIME, whose changes glide like tape, FEEDBACK, ECHO LVL), fed by
each channel's FX SEND; DRIVE and VOLUME.

## Presets

The bar above the panel: **◀ ▶** step through the presets, a click on the name lists them all, **SAVE** keeps the
knobs, the cables and the loops as your own (in `Documents/swtdr34mz/PILSNER-23/Presets`, as `.pilsner` files), **A- / A+**
make the window smaller or larger (it keeps its size, also after closing). Eight factory presets: FRISCH GEZAPFT,
SCHAUMKRONE, ORGANISMUS, KELLERBIER DRONE, BROKEN BREAKS, HOPFEN UND MALZ, FASS OHNE BODEN, LEERES GLAS (empty).

A click on a section's name zooms it in (the X or ESC goes back). A right click on any knob or switch opens the
DAW's menu for it (MIDI learn, automation).

## Building

```
cmake -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build --config Release
```

JUCE 8 comes from GitHub. The engine's tests and the demo, without JUCE:
`cmake -S tests -B build-tests && cmake --build build-tests && build-tests/engine_tests`.

License: MPL-2.0.
