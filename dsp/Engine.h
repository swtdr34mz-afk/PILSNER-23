/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (PILSNER-23) */
/* PILSNER-23's engine, without JUCE: the four drum channels, each driven by its shaper; the four loopers (they record
 * the hits as played, not on a grid - each its own length, so they drift against each other); the clock and its seven
 * divisions; WIRRWARR, a shift register that slowly forgets its pattern (chaos); the LFO; room and echo; and the patch
 * field joining it all: any output to any input, as many cables as wanted (up to MAXCABLE).
 *
 * The patch field, every sample: the outputs' values (gates 0/1, CVs -1..1, the channels' sound as it was a sample
 * ago), then each input the sum of what is patched into it. A trigger input fires on a rising edge (above 0.5). An
 * input with nothing patched into it takes its normal: TRIG n the looper n, WIRRWARR's clock its RATE. */
#pragma once
#include "Params.h"
#include "../common/SwtdLead.h"
#include <array>
#include <atomic>
#include <cstdint>
#include <vector>

namespace pl
{
/* the patch field's outputs */
enum Src {
    S_CLK32, S_CLK16, S_CLK8, S_CLK8T, S_CLK4, S_CLK2, S_CLK1,
    S_LOOP1, S_LOOP2, S_LOOP3, S_LOOP4,
    S_ENV1, S_ENV2, S_ENV3, S_ENV4,
    S_OUT_BD, S_OUT_BS, S_OUT_SD, S_OUT_HH,
    S_WR_G1, S_WR_G2, S_WR_CV1, S_WR_CV2,
    S_LFO,
    NSRC
};
/* and its inputs */
enum Dst {
    D_TRIG1, D_TRIG2, D_TRIG3, D_TRIG4,
    D_FM1, D_FM2, D_FM3, D_FM4,
    D_REC1, D_REC2, D_REC3, D_REC4,
    D_CUT_BS, D_COLOR_HH,
    D_WR_CLK,
    NDST
};
extern const char *const SRC_NAME[NSRC];
extern const char *const DST_NAME[NDST];
bool dstIsTrigger(int d);

constexpr int MAXCABLE = 32;
struct Cable {
    int8_t src = -1, dst = -1;
    uint8_t colour = 0;
};
struct Patch {
    int n = 0;
    Cable c[MAXCABLE];
    bool add(int src, int dst, int colour);
    void removeAt(int i);
    int countInto(int dst) const;
    void clear() { n = 0; }
};

/* a looper: its hits, as beats into the loop */
constexpr int MAXHIT = 96;
struct Loop {
    int n = 0;
    float pos[MAXHIT];
    float vel[MAXHIT];
    void clear() { n = 0; }
    bool add(float p, float v);
};

/* a loop on a host's grid of sixteenths: the step a hit is shown on (one a hair early belongs to the step it aims at), the
 * loudest hit on a step (0: none), 1..127 */
int loopStep(float pos, int steps);
int loopVel(const Loop &l, int step, int steps);

struct Transport {
    bool playing = false;
    double ppq = 0.0;     /* in beats, at the block's first sample */
    double bpm = 120.0;
};

class Engine
{
public:
    void prepare(float sampleRate);
    void setParam(int p, float v) { paramT[p] = v; }
    float getParam(int p) const { return paramT[p]; }
    void process(float *L, float *R, int n, const Transport &t);
    /* OUTS: a channel's own output (mono, after VOLUME), or null; sepOnly: such a channel leaves the main mix (SPLIT,
       its sends stay: the echo and the reverb on the main out); sepAt: where in sep[] this process call starts */
    float *sep[NCH] = {};
    bool sepOnly = false;
    int sepAt = 0, sepPos = 0;

    /* a hit from the pads or MIDI: the channel plays; while its REC is on, the looper keeps it */
    void hit(int ch, float vel);
    void setPatch(const Patch &p) { patch = p; }
    const Patch &getPatch() const { return patch; }
    Loop loops[NCH];
    bool rec[NCH] = {};

    /* A HOST LEADS (D4WN's BEAT, SWTD Link): it says with a note when a hit of a loop plays; its loudness and its place
       between the steps come from here, and the cables see the loops as ever. The host's pattern 0 is the panel's loops,
       1-15 are its own variations of them (more). beats: the note's place in the song. false: no hit there */
    static constexpr int NSET = 16;
    Loop more[NSET - 1][NCH];
    Loop &loopOf(int set, int c) { return set == 0 ? loops[c] : more[set - 1][c]; }
    bool led = false;
    bool hostHit(int ch, int set, double beats, const float *par);
    std::atomic<uint32_t> fired[NCH] = {};   /* the loops' hits so far (for the tests) */

    /* what the panel shows */
    std::atomic<float> envNow[NCH];
    std::atomic<float> loopPhase[NCH];       /* 0..1 (-1: stopped) */
    std::atomic<float> srcNow[NSRC];
    std::atomic<uint32_t> loopFlash{0};      /* a bit per looper: a hit played since the panel last looked */

private:
    struct Due { float vel; };
    swtd::LeadGrid grid;
    swtd::LeadQueue<Due> due;
    struct Now { double at; int ch; float vel; };
    Now nows[64];
    float sr = 48000.0f, param[NPARAM] = {};
    float paramT[NPARAM] = {};   /* what the knobs ask for: param glides there, slice by slice (no click when a knob jumps) */
    void processSlice(float *Lo, float *Ro, int n, const Transport &t);
    Patch patch;
    /* the voices */
    struct Shaper {
        float env = 0.0f, rate = 0.0f;
        bool active = false;
        bool opened = false;      /* (the sustain's floor holds only once the channel was played: no preset drones by itself) */
        float level = 1.0f;
        void trigger(float vel)
        {
            env = 1.0f;
            level = vel;
            active = true;
            opened = true;
        }
    } shp[NCH];
    float out[NCH] = {}, prevOut[NCH] = {};
    float hitAge[NCH] = {1e9f, 1e9f, 1e9f, 1e9f};
    /* BD */
    double bdPh = 0.0;
    float bdClick = 0.0f;
    /* BASS */
    double bsPh = 0.0;
    float bsLp1 = 0, bsBp1 = 0, bsLp2 = 0, bsBp2 = 0;
    /* SNARE */
    double sdPh1 = 0.0, sdPh2 = 0.0;
    float sdLp = 0, sdBp = 0, sdNoiseEnv = 0;
    /* HATS */
    double hhPh[6] = {};
    float hhLp = 0, hhBp = 0, hhHp1 = 0, hhHpX = 0;
    uint32_t noise = 0x2545f491u;
    float white();
    /* the clock, the patch field */
    double lastPpq = -1.0;
    bool running = false;
    float src[NSRC] = {};
    float dstPrev[NDST] = {};
    int clkPrevIdx[7] = {};
    float clkPulse[7] = {};
    /* the loopers */
    float loopGate[NCH] = {};
    float loopVelHeld[NCH] = {0.9f, 0.9f, 0.9f, 0.9f};
    float skipCh[NCH] = {-1.0f, -1.0f, -1.0f, -1.0f};   /* a hit just recorded ahead of the loop: not played twice */
    double loopPrev[NCH] = {-1, -1, -1, -1};
    /* WIRRWARR */
    uint32_t reg = 0xa5c3u;
    long wrPrevIdx = -1;
    float wrGate[2] = {};
    uint32_t chaosRng = 0x9e3779b9u;
    void wrStep();
    /* the LFO */
    float lfoPh = 0.0f, lfoRnd = 0.0f, lfoRndTo = 0.0f;
    /* the effects */
    std::vector<float> dlyL, dlyR;
    int dlyW = 0;
    float dlyTimeS = 0.3f;
    float gRev = -1.0f, gDly = 0.0f, gDk = 1.0f, gVol = 0.0f;   /* the master's levels, glided (no click when a knob jumps) */
    struct Comb {
        std::vector<float> b;
        int i = 0;
        float lp = 0.0f;
    } combL[4], combR[4];
    struct AP {
        std::vector<float> b;
        int i = 0;
    } apL[2], apR[2];
    /* the master's two saturations (DRIVE, the ceiling) and the DC blocker between them, run 4 times oversampled: DRIVE
     * full on makes harmonics, not aliasing. Polyphase allpass half-bands: no latency worth reporting, no dulled top */
    struct Half {
        float z[2][2][3] = {};
        static float ap(float *s, float a, float x)
        {
            float y = a * (x - s[1]) + s[0];
            s[0] = x;
            s[1] = y;
            return y;
        }
        float path(int p, float x)
        {
            static const float A[2][2] = {{0.07986642623635751f, 0.5453536510711322f},
                                          {0.28382934487410993f, 0.8344118914807379f}};
            return ap(z[p][1], A[p][1], ap(z[p][0], A[p][0], x));
        }
        void up(float x, float &a, float &b) { a = path(0, x); b = path(1, x); }
        float down(float a, float b) { const float y = 0.5f * (path(0, a) + d); d = path(1, b); return y; }
        float d = 0.0f;
    };
    struct Master {
        Half u1, u2a, d1, d2;
        float dc = 0.0f, dcx = 0.0f;
        float shape(float x, float dk, float post);
        float tick(float x, float dk, float post);
    } masterL, masterR;

    void trigger(int ch, float vel);
    float voice(int ch, float fm, float cut);
};

/* the factory presets: sound, cables, loops */
struct Preset {
    const char *name;
    float tempo;
    std::vector<std::pair<int, float>> values;      /* the parameters not at their default */
    std::vector<std::array<int, 3>> cables;         /* src, dst, colour */
    std::vector<std::vector<std::pair<float, float>>> loops;   /* per channel: (beat, velocity) */
};
const std::vector<Preset> &factoryPresets();
/* the preset's parameters, all of them (0..1) */
void presetValues(const Preset &p, float *v);
} // namespace pl
