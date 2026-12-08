/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (PILSNER-23) */
/* PILSNER-23's parameters: every knob and switch on the panel - the four drum channels (BD, BASS, SNARE, HATS), each
 * with its shaper (the envelope that can hold a sustain: the drum becomes a drone) and its looper's length; the clock,
 * WIRRWARR (the shift-register chaos generator), the LFO, the effects and the master. Values are 0..1 as the host
 * sees them; paramText() shows them as the panel would. */
#pragma once
#include <cstdint>

namespace pl
{
/* the four channels: also the four loopers, the four pads, MIDI notes 36..39 */
enum Ch { CH_BD, CH_BASS, CH_SD, CH_HH, NCH };
extern const char *const CH_NAME[NCH];
extern const char *const CH_SHORT[NCH];
extern const int CH_NOTE[NCH];
extern const int CH_GM[NCH];             /* the General MIDI drum notes: kick, low tom (the bass), snare, closed hat */

enum Param {
    /* BD: a sine with a pitch sweep, its click and drive */
    P_BD_TUNE, P_BD_PUNCH, P_BD_CLICK, P_BD_DRIVE, P_BD_FM, P_BD_SEND,
    /* BASS: a morphing oscillator into a resonant low-pass */
    P_BS_TUNE, P_BS_WAVE, P_BS_CUTOFF, P_BS_RES, P_BS_FM, P_BS_SEND,
    /* SNARE: two tuned heads, the snares (noise) */
    P_SD_TUNE, P_SD_TONE, P_SD_SNAP, P_SD_RATTLE, P_SD_FM, P_SD_SEND,
    /* HATS / CYMBAL: six square waves and noise, high-passed */
    P_HH_TUNE, P_HH_METAL, P_HH_COLOR, P_HH_MODE, P_HH_FM, P_HH_SEND,
    /* the four shapers: decay, sustain (above 0 the channel drones), cycle (it triggers itself again) */
    P_SH1_DECAY, P_SH1_SUSTAIN, P_SH1_CYCLE,
    P_SH2_DECAY, P_SH2_SUSTAIN, P_SH2_CYCLE,
    P_SH3_DECAY, P_SH3_SUSTAIN, P_SH3_CYCLE,
    P_SH4_DECAY, P_SH4_SUSTAIN, P_SH4_CYCLE,
    /* the levels, the loopers' lengths */
    P_BD_LEVEL, P_BS_LEVEL, P_SD_LEVEL, P_HH_LEVEL,
    P_LP1_LEN, P_LP2_LEN, P_LP3_LEN, P_LP4_LEN,
    /* CLOCK: the tempo (without the host), the loopers' quantize */
    P_TEMPO, P_QUANT,
    /* WIRRWARR: its clock, chaos, length; the LFO */
    P_WR_RATE, P_WR_CHAOS, P_WR_BITS, P_LFO_RATE, P_LFO_SHAPE,
    /* the effects: the room, the echo; the master */
    P_REV_SIZE, P_REV_MIX, P_DLY_TIME, P_DLY_FDBK, P_DLY_MIX, P_DRIVE, P_VOLUME,
    NPARAM
};
constexpr int NSOUNDPARAM = P_TEMPO;     /* (the presets' sound: everything before the tempo, and the rest but the tempo) */

enum Kind : uint8_t { K_PCT, K_BIPOLAR, K_CHOICE, K_ONOFF, K_BPM, K_LEN, K_TIME };

struct ParamDef {
    const char *id;       /* the host's id (stable: saved projects) */
    const char *name;     /* the host's name */
    const char *label;    /* the panel's legend */
    float def;            /* 0..1 */
    Kind kind;
    int steps;            /* choices / switches: the number of values; 0 continuous */
    const char *const *choices;
};
extern const ParamDef PARAMS[NPARAM];

/* the switches */
enum HhMode { HH_HAT, HH_CYMBAL };
enum Quant { Q_OFF, Q_16, Q_32 };
enum LfoShape { LFO_TRI, LFO_SQR, LFO_RND };
enum WrBits { WR_8, WR_16 };

/* the loopers' lengths, in beats */
constexpr int NLEN = 10;
extern const float LEN_BEATS[NLEN];
extern const char *const LEN_NAME[NLEN];
/* WIRRWARR's clock: a division of the beat */
constexpr int NWRRATE = 8;
extern const float WR_RATE_BEATS[NWRRATE];
extern const char *const WR_RATE_NAME[NWRRATE];

void paramText(int p, float v, char *out, int n);
inline int stepOf(int p, float v)
{
    int s = PARAMS[p].steps;
    int i = (int)(v * (float)(s - 1) + 0.5f);
    return i < 0 ? 0 : (i > s - 1 ? s - 1 : i);
}
inline float valueOf(int p, int step)
{
    int s = PARAMS[p].steps;
    return s > 1 ? (float)step / (float)(s - 1) : 0.0f;
}
inline float bpmOf(float v) { return 40.0f + 200.0f * v; }
inline float bpmToValue(float b) { return (b - 40.0f) / 200.0f; }
/* the shaper's decay, 6 ms .. 4 s */
float decaySeconds(float v);
/* the echo's time, 20 ms .. 1.2 s */
float delaySeconds(float v);
/* the LFO, 0.05 .. 40 Hz */
float lfoHz(float v);
} // namespace pl
