/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (PILSNER-23) */
#include "Params.h"
#include <cmath>
#include <cstdio>

namespace pl
{
const char *const CH_NAME[NCH] = {"BD", "BASS", "SNARE", "HATS"};
const char *const CH_SHORT[NCH] = {"BD", "BS", "SD", "HH"};
const int CH_NOTE[NCH] = {36, 37, 38, 39};
const int CH_GM[NCH] = {36, 41, 38, 42};

const float LEN_BEATS[NLEN] = {1, 2, 3, 4, 5, 6, 7, 8, 12, 16};
const char *const LEN_NAME[NLEN] = {"1", "2", "3", "4", "5", "6", "7", "8", "12", "16"};
const float WR_RATE_BEATS[NWRRATE] = {0.125f, 0.25f, 1.0f / 6.0f, 0.5f, 1.0f / 3.0f, 1.0f, 2.0f, 4.0f};
const char *const WR_RATE_NAME[NWRRATE] = {"1/32", "1/16", "1/16T", "1/8", "1/8T", "1/4", "1/2", "1/1"};

namespace
{
const char *const C_OFFON[] = {"OFF", "ON"};
const char *const C_HHMODE[] = {"HAT", "CYMB"};
const char *const C_QUANT[] = {"OFF", "1/16", "1/32"};
const char *const C_LFO[] = {"TRI", "SQR", "RND"};
const char *const C_BITS[] = {"8", "16"};
} // namespace

const ParamDef PARAMS[NPARAM] = {
    {"bd_tune", "BD Tune", "TUNE", 0.35f, K_PCT, 0, nullptr},
    {"bd_punch", "BD Punch", "PUNCH", 0.50f, K_PCT, 0, nullptr},
    {"bd_click", "BD Click", "CLICK", 0.30f, K_PCT, 0, nullptr},
    {"bd_drive", "BD Drive", "DRIVE", 0.25f, K_PCT, 0, nullptr},
    {"bd_fm", "BD FM Amount", "FM", 0.5f, K_BIPOLAR, 0, nullptr},
    {"bd_send", "BD FX Send", "FX SEND", 0.05f, K_PCT, 0, nullptr},
    {"bs_tune", "Bass Tune", "TUNE", 0.30f, K_PCT, 0, nullptr},
    {"bs_wave", "Bass Wave", "WAVE", 0.55f, K_PCT, 0, nullptr},
    {"bs_cutoff", "Bass Cutoff", "CUTOFF", 0.45f, K_PCT, 0, nullptr},
    {"bs_res", "Bass Resonance", "RESONANCE", 0.35f, K_PCT, 0, nullptr},
    {"bs_fm", "Bass FM Amount", "FM", 0.5f, K_BIPOLAR, 0, nullptr},
    {"bs_send", "Bass FX Send", "FX SEND", 0.10f, K_PCT, 0, nullptr},
    {"sd_tune", "Snare Tune", "TUNE", 0.45f, K_PCT, 0, nullptr},
    {"sd_tone", "Snare Tone", "TONE", 0.50f, K_PCT, 0, nullptr},
    {"sd_snap", "Snare Snap", "SNAP", 0.55f, K_PCT, 0, nullptr},
    {"sd_rattle", "Snare Rattle", "RATTLE", 0.40f, K_PCT, 0, nullptr},
    {"sd_fm", "Snare FM Amount", "FM", 0.5f, K_BIPOLAR, 0, nullptr},
    {"sd_send", "Snare FX Send", "FX SEND", 0.20f, K_PCT, 0, nullptr},
    {"hh_tune", "Hats Tune", "TUNE", 0.50f, K_PCT, 0, nullptr},
    {"hh_metal", "Hats Metal", "METAL", 0.55f, K_PCT, 0, nullptr},
    {"hh_color", "Hats Color", "COLOR", 0.55f, K_PCT, 0, nullptr},
    {"hh_mode", "Hats Mode", "HAT / CYMB", 0.0f, K_CHOICE, 2, C_HHMODE},
    {"hh_fm", "Hats FM Amount", "FM", 0.5f, K_BIPOLAR, 0, nullptr},
    {"hh_send", "Hats FX Send", "FX SEND", 0.15f, K_PCT, 0, nullptr},
    {"sh1_decay", "BD Shaper Decay", "DECAY", 0.55f, K_PCT, 0, nullptr},
    {"sh1_sustain", "BD Shaper Sustain", "SUSTAIN", 0.0f, K_PCT, 0, nullptr},
    {"sh1_cycle", "BD Shaper Cycle", "CYCLE", 0.0f, K_ONOFF, 2, C_OFFON},
    {"sh2_decay", "Bass Shaper Decay", "DECAY", 0.40f, K_PCT, 0, nullptr},
    {"sh2_sustain", "Bass Shaper Sustain", "SUSTAIN", 0.0f, K_PCT, 0, nullptr},
    {"sh2_cycle", "Bass Shaper Cycle", "CYCLE", 0.0f, K_ONOFF, 2, C_OFFON},
    {"sh3_decay", "Snare Shaper Decay", "DECAY", 0.45f, K_PCT, 0, nullptr},
    {"sh3_sustain", "Snare Shaper Sustain", "SUSTAIN", 0.0f, K_PCT, 0, nullptr},
    {"sh3_cycle", "Snare Shaper Cycle", "CYCLE", 0.0f, K_ONOFF, 2, C_OFFON},
    {"sh4_decay", "Hats Shaper Decay", "DECAY", 0.36f, K_PCT, 0, nullptr},
    {"sh4_sustain", "Hats Shaper Sustain", "SUSTAIN", 0.0f, K_PCT, 0, nullptr},
    {"sh4_cycle", "Hats Shaper Cycle", "CYCLE", 0.0f, K_ONOFF, 2, C_OFFON},
    {"bd_level", "BD Level", "LEVEL", 0.80f, K_PCT, 0, nullptr},
    {"bs_level", "Bass Level", "LEVEL", 0.65f, K_PCT, 0, nullptr},
    {"sd_level", "Snare Level", "LEVEL", 0.65f, K_PCT, 0, nullptr},
    {"hh_level", "Hats Level", "LEVEL", 0.55f, K_PCT, 0, nullptr},
    {"lp1_len", "Loop 1 Length", "LOOP BEATS", 3.0f / 9.0f, K_LEN, NLEN, LEN_NAME},
    {"lp2_len", "Loop 2 Length", "LOOP BEATS", 3.0f / 9.0f, K_LEN, NLEN, LEN_NAME},
    {"lp3_len", "Loop 3 Length", "LOOP BEATS", 3.0f / 9.0f, K_LEN, NLEN, LEN_NAME},
    {"lp4_len", "Loop 4 Length", "LOOP BEATS", 3.0f / 9.0f, K_LEN, NLEN, LEN_NAME},
    {"tempo", "Tempo", "TEMPO", 0.4f, K_BPM, 0, nullptr},
    {"quant", "Loop Quantize", "QUANTIZE", 0.0f, K_CHOICE, 3, C_QUANT},
    {"wr_rate", "Wirrwarr Rate", "RATE", 1.0f / 7.0f, K_CHOICE, NWRRATE, WR_RATE_NAME},
    {"wr_chaos", "Wirrwarr Chaos", "CHAOS", 0.25f, K_PCT, 0, nullptr},
    {"wr_bits", "Wirrwarr Length", "BITS", 0.0f, K_CHOICE, 2, C_BITS},
    {"lfo_rate", "LFO Rate", "RATE", 0.35f, K_PCT, 0, nullptr},
    {"lfo_shape", "LFO Shape", "SHAPE", 0.0f, K_CHOICE, 3, C_LFO},
    {"rev_size", "Room Size", "ROOM", 0.55f, K_PCT, 0, nullptr},
    {"rev_mix", "Room Level", "ROOM LVL", 0.35f, K_PCT, 0, nullptr},
    {"dly_time", "Echo Time", "ECHO TIME", 0.45f, K_TIME, 0, nullptr},
    {"dly_fdbk", "Echo Feedback", "FEEDBACK", 0.35f, K_PCT, 0, nullptr},
    {"dly_mix", "Echo Level", "ECHO LVL", 0.25f, K_PCT, 0, nullptr},
    {"drive", "Master Drive", "DRIVE", 0.15f, K_PCT, 0, nullptr},
    {"volume", "Master Volume", "VOLUME", 0.75f, K_PCT, 0, nullptr},
};

float decaySeconds(float v) { return 0.006f * std::pow(4.0f / 0.006f, v); }
float delaySeconds(float v) { return 0.02f * std::pow(60.0f, v); }
float lfoHz(float v) { return 0.05f * std::pow(800.0f, v); }

void paramText(int p, float v, char *out, int n)
{
    const ParamDef &d = PARAMS[p];
    switch (d.kind) {
    case K_CHOICE:
    case K_ONOFF:
        std::snprintf(out, (size_t)n, "%s", d.choices[stepOf(p, v)]);
        return;
    case K_LEN:
        std::snprintf(out, (size_t)n, "%s beats", LEN_NAME[stepOf(p, v)]);
        return;
    case K_BPM:
        std::snprintf(out, (size_t)n, "%.1f BPM", bpmOf(v));
        return;
    case K_TIME:
        std::snprintf(out, (size_t)n, "%d ms", (int)std::lround(delaySeconds(v) * 1000.0f));
        return;
    case K_BIPOLAR:
        std::snprintf(out, (size_t)n, "%+d", (int)std::lround((v * 2.0f - 1.0f) * 100.0f));
        return;
    case K_PCT:
    default:
        if (p == P_SH1_DECAY || p == P_SH2_DECAY || p == P_SH3_DECAY || p == P_SH4_DECAY) {
            float s = decaySeconds(v);
            if (s < 1.0f)
                std::snprintf(out, (size_t)n, "%d ms", (int)std::lround(s * 1000.0f));
            else
                std::snprintf(out, (size_t)n, "%.2f s", s);
            return;
        }
        if (p == P_LFO_RATE) {
            std::snprintf(out, (size_t)n, "%.2f Hz", lfoHz(v));
            return;
        }
        std::snprintf(out, (size_t)n, "%d %%", (int)std::lround(v * 100.0f));
        return;
    }
}
} // namespace pl
