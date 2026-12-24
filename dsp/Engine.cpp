/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (PILSNER-23) */
#include "Engine.h"
#include <algorithm>
#include <cmath>

namespace pl
{
const char *const SRC_NAME[NSRC] = {"1/32", "1/16", "1/8", "1/8T", "1/4", "1/2", "BAR",
                                    "LOOP 1", "LOOP 2", "LOOP 3", "LOOP 4",
                                    "ENV 1", "ENV 2", "ENV 3", "ENV 4",
                                    "BD OUT", "BASS OUT", "SD OUT", "HH OUT",
                                    "GATE A", "GATE B", "CV A", "CV B", "LFO"};
const char *const DST_NAME[NDST] = {"TRIG BD", "TRIG BASS", "TRIG SD", "TRIG HH",
                                    "FM BD", "FM BASS", "FM SD", "FM HH",
                                    "REC 1", "REC 2", "REC 3", "REC 4",
                                    "CUTOFF", "COLOR", "CLOCK IN"};

bool dstIsTrigger(int d) { return (d >= D_TRIG1 && d <= D_TRIG4) || (d >= D_REC1 && d <= D_REC4) || d == D_WR_CLK; }

namespace
{
constexpr float TWO_PI = 6.2831853f;
constexpr double TWO_PI_D = 6.283185307179586;
const float CLK_BEATS[7] = {0.125f, 0.25f, 0.5f, 1.0f / 3.0f, 1.0f, 2.0f, 4.0f};

inline float clampf(float x, float a, float b) { return x < a ? a : (x > b ? b : x); }
inline float polyBlep(double t, double dt)
{
    if (t < dt) {
        double x = t / dt;
        return (float)(x + x - x * x - 1.0);
    }
    if (t > 1.0 - dt) {
        double x = (t - 1.0) / dt;
        return (float)(x * x + x + x + 1.0);
    }
    return 0.0f;
}
/* a TPT state-variable filter step: lp, bp from v0; returns (lp, bp, hp) */
struct SvfOut {
    float lp, bp, hp;
};
inline SvfOut svf(float v0, float &ic1, float &ic2, float g, float k)
{
    float a1 = 1.0f / (1.0f + g * (g + k)), a2 = g * a1, a3 = g * a2;
    float v3 = v0 - ic2;
    float v1 = a1 * ic1 + a2 * v3;
    float v2 = ic2 + a2 * ic1 + a3 * v3;
    ic1 = 2.0f * v1 - ic1;
    ic2 = 2.0f * v2 - ic2;
    return {v2, v1, v0 - k * v1 - v2};
}
inline float gOf(float hz, float sr) { return std::tan(3.14159265f * clampf(hz, 10.0f, sr * 0.45f) / sr); }
} // namespace

float Engine::Master::shape(float x, float dk, float post)
{
    const float o = std::tanh(x * dk) * post;
    dc = o - dcx + 0.999875f * dc;
    dcx = o;
    return std::tanh(dc);
}
float Engine::Master::tick(float x, float dk, float post)
{
    float h[2], q[4];
    u1.up(x, h[0], h[1]);
    u2a.up(h[0], q[0], q[1]);
    u2a.up(h[1], q[2], q[3]);
    for (float &v : q)
        v = shape(v, dk, post);
    const float a = d2.down(q[0], q[1]), b = d2.down(q[2], q[3]);
    return d1.down(a, b);
}

bool Patch::add(int s, int d, int colour)
{
    if (n >= MAXCABLE || s < 0 || s >= NSRC || d < 0 || d >= NDST)
        return false;
    for (int i = 0; i < n; ++i)
        if (c[i].src == s && c[i].dst == d)
            return false;
    c[n].src = (int8_t)s;
    c[n].dst = (int8_t)d;
    c[n].colour = (uint8_t)colour;
    ++n;
    return true;
}

void Patch::removeAt(int i)
{
    if (i < 0 || i >= n)
        return;
    for (int k = i; k < n - 1; ++k)
        c[k] = c[k + 1];
    --n;
}

int Patch::countInto(int d) const
{
    int k = 0;
    for (int i = 0; i < n; ++i)
        k += c[i].dst == d ? 1 : 0;
    return k;
}

bool Loop::add(float p, float v)
{
    /* a hit close to one already there takes its place */
    for (int i = 0; i < n; ++i)
        if (std::fabs(pos[i] - p) < 1.0f / 48.0f) {
            vel[i] = v;
            return true;
        }
    if (n >= MAXHIT)
        return false;
    pos[n] = p;
    vel[n] = v;
    ++n;
    return true;
}

float Engine::white()
{
    noise ^= noise << 13;
    noise ^= noise >> 17;
    noise ^= noise << 5;
    return (float)(int32_t)noise * (1.0f / 2147483648.0f);
}

void Engine::prepare(float sampleRate)
{
    sr = sampleRate;
    gRev = -1.0f;
    for (int p = 0; p < NPARAM; ++p)
        param[p] = paramT[p] = PARAMS[p].def;
    dlyL.assign((size_t)(sr * 1.6f) + 4, 0.0f);
    dlyR.assign((size_t)(sr * 1.6f) + 4, 0.0f);
    dlyW = 0;
    static const int CT[4] = {1116, 1188, 1277, 1356}, AT[2] = {556, 441};
    const float k = sr / 44100.0f;
    for (int i = 0; i < 4; ++i) {
        combL[i].b.assign((size_t)((float)CT[i] * k * 1.2f) + 1, 0.0f);
        combR[i].b.assign((size_t)((float)(CT[i] + 23) * k * 1.2f) + 1, 0.0f);
        combL[i].i = combR[i].i = 0;
        combL[i].lp = combR[i].lp = 0.0f;
    }
    for (int i = 0; i < 2; ++i) {
        apL[i].b.assign((size_t)((float)AT[i] * k) + 1, 0.0f);
        apR[i].b.assign((size_t)((float)(AT[i] + 23) * k) + 1, 0.0f);
        apL[i].i = apR[i].i = 0;
    }
    for (int c = 0; c < NCH; ++c) {
        shp[c] = Shaper();
        shp[c].env = 0.0f;
        out[c] = prevOut[c] = 0.0f;
        hitAge[c] = 1e9f;
        loopPrev[c] = -1.0;
        loopGate[c] = 0.0f;
        envNow[c].store(0.0f);
        loopPhase[c].store(-1.0f);
    }
    for (auto &s : srcNow)
        s.store(0.0f);
    for (auto &d : dstPrev)
        d = 0.0f;
    bsLp1 = bsBp1 = bsLp2 = bsBp2 = 0.0f;
    sdLp = sdBp = 0.0f;
    hhLp = hhBp = hhHp1 = hhHpX = 0.0f;
    lastPpq = -1.0;
    masterL = Master();
    masterR = Master();
}

void Engine::trigger(int ch, float vel)
{
    shp[ch].trigger(clampf(vel, 0.05f, 1.0f));
    hitAge[ch] = 0.0f;
    if (ch == CH_BD)
        bdPh = 0.0;
    if (ch == CH_SD)
        sdPh1 = sdPh2 = 0.0;
}

int loopStep(float pos, int steps)
{
    return steps > 0 ? (int)std::floor(pos * 4.0f + 0.1f) % steps : 0;
}

int loopVel(const Loop &l, int step, int steps)
{
    int v = 0;
    for (int i = 0; i < l.n; ++i)
        if (l.pos[i] * 4.0f < (float)steps && loopStep(l.pos[i], steps) == step)
            v = std::max(v, std::max(1, std::min(127, (int)std::lround(l.vel[i] * 127.0f))));
    return v;
}

bool Engine::hostHit(int ch, int set, double beats, const float *par)
{
    if (ch < 0 || ch >= NCH || set < 0 || set >= NSET)
        return false;
    const Loop &l = loopOf(set, ch);
    int len[NCH], all = 16;
    for (int c = 0; c < NCH; ++c) {
        len[c] = (int)std::lround(LEN_BEATS[stepOf(P_LP1_LEN + c, par[P_LP1_LEN + c])] * 4.0f);
        if (all > 0)
            all = swtd::leadRound(all, len[c]);
    }
    const int at = grid.place(set, std::max(16, all), beats, [&](int k) { return loopVel(l, k % len[ch], len[ch]) > 0; });
    if (at < 0)
        return false;
    const double base = (double)swtd::LeadGrid::sixteenth(beats) * 0.25;
    for (int i = 0; i < l.n; ++i) {
        if (l.pos[i] * 4.0f >= (float)len[ch] || loopStep(l.pos[i], len[ch]) != at % len[ch])
            continue;
        if (skipCh[ch] >= 0.0f && std::fabs(l.pos[i] - skipCh[ch]) < 1e-4f) {      /* (just played by hand and recorded here) */
            skipCh[ch] = -1.0f;
            continue;
        }
        const double off = (double)l.pos[i] - (at % len[ch]) * 0.25;
        due.push(base + (off > 0.0 && off < 0.25 ? off : 0.0), ch, {l.vel[i]});
    }
    return true;
}

void Engine::hit(int ch, float vel)
{
    if (ch < 0 || ch >= NCH)
        return;
    trigger(ch, vel);
    if (!rec[ch] || !running || lastPpq < 0.0)
        return;
    /* into the looper: where the loop is now (quantized: the nearest step; a step just ahead does not play twice) */
    const float L = LEN_BEATS[stepOf(P_LP1_LEN + ch, param[P_LP1_LEN + ch])];
    double ph = std::fmod(lastPpq, (double)L);
    int q = stepOf(P_QUANT, param[P_QUANT]);
    double p = ph;
    if (q != Q_OFF) {
        double g = q == Q_16 ? 0.25 : 0.125;
        p = std::round(ph / g) * g;
    }
    bool ahead = p >= ph;      /* (unquantized: the hit is where the loop is now - not played again at once) */
    if (p >= L)
        p -= L;
    if (loops[ch].add((float)p, vel) && ahead)
        skipCh[ch] = (float)p;
}

float Engine::voice(int ch, float fm, float cut)
{
    Shaper &s = shp[ch];
    const float age = hitAge[ch];
    const float sus = param[P_SH1_SUSTAIN + 3 * ch];
    /* the shaper: a decay from the hit's level to nothing, over the sustain's floor; CYCLE: it starts again */
    float tau = decaySeconds(param[P_SH1_DECAY + 3 * ch]) / 4.6f;
    float k = 1.0f - std::exp(-1.0f / (tau * sr));
    if (s.active) {
        s.env -= s.env * k;
        if (s.env < 0.001f) {
            if (param[P_SH1_CYCLE + 3 * ch] > 0.5f)
                s.env = 1.0f;
            else {
                s.env = 0.0f;
                s.active = false;
            }
        }
    } else if (param[P_SH1_CYCLE + 3 * ch] > 0.5f) {
        s.trigger(0.8f);         /* (CYCLE on: it runs by itself) */
    }
    if (sus < 0.002f)
        s.opened = false;
    const float floor = s.opened ? sus : 0.0f;
    const float amp = floor + (1.0f - floor) * s.env * s.level;
    envNow[ch].store(amp);
    src[S_ENV1 + ch] = amp;
    if (amp < 1e-5f && age > 0.05f)
        return 0.0f;
    const float fmOct = fm * (param[P_BD_FM + 6 * ch] * 2.0f - 1.0f) * 3.0f;
    float y = 0.0f;
    switch (ch) {
    case CH_BD: {
        float f = 30.0f * std::exp2(param[P_BD_TUNE] * 2.4f + fmOct);
        float punch = param[P_BD_PUNCH];
        f *= 1.0f + punch * punch * 9.0f * std::exp(-age / 0.022f);
        bdPh += (double)f / sr;
        bdPh -= std::floor(bdPh);
        float x = std::sin((float)(bdPh * TWO_PI_D));
        float drive = param[P_BD_DRIVE];
        float dk = 1.0f + drive * drive * 12.0f;
        x = std::tanh(x * dk) / std::tanh(dk) * (1.0f - 0.15f * drive);
        float c = param[P_BD_CLICK];
        float click = c * std::exp(-age / 0.0025f) * (0.6f * white() + 0.7f * std::sin(TWO_PI * 1800.0f * age));
        y = (x * amp + click * s.level) * 0.95f;
        break;
    }
    case CH_BASS: {
        float f = 27.5f * std::exp2(param[P_BS_TUNE] * 4.0f + fmOct);
        double dt = (double)f / sr;
        bsPh += dt;
        bsPh -= std::floor(bsPh);
        float t = (float)bsPh;
        float w = param[P_BS_WAVE] * 3.0f;
        float sine = std::sin(t * TWO_PI);
        float tri = 4.0f * std::fabs(t - 0.5f) - 1.0f;
        float saw = 2.0f * t - 1.0f - polyBlep(bsPh, dt);
        double t2 = bsPh + 0.5;
        t2 -= std::floor(t2);
        float sq = (t < 0.5f ? 1.0f : -1.0f) + polyBlep(bsPh, dt) - polyBlep(t2, dt);
        float x;
        if (w < 1.0f)
            x = sine + (tri - sine) * w;
        else if (w < 2.0f)
            x = tri + (saw - tri) * (w - 1.0f);
        else
            x = saw + (sq * 0.8f - saw) * (w - 2.0f);
        float hz = 40.0f * std::exp2(param[P_BS_CUTOFF] * 8.5f + amp * 1.6f + cut * 3.0f);
        float res = param[P_BS_RES];
        float g = gOf(hz, sr), kk = 2.0f - 1.93f * res;
        auto o1 = svf(x, bsLp1, bsBp1, g, kk);
        float v = std::tanh(o1.lp * (1.0f + res));
        y = v * amp * 2.2f;
        break;
    }
    case CH_SD: {
        float f1 = 120.0f * std::exp2(param[P_SD_TUNE] * 1.6f + fmOct);
        float drop = 1.0f + 0.5f * std::exp(-age / 0.012f);
        sdPh1 += (double)(f1 * drop) / sr;
        sdPh2 += (double)(f1 * 1.587f * drop) / sr;
        sdPh1 -= std::floor(sdPh1);
        sdPh2 -= std::floor(sdPh2);
        float heads = 0.62f * std::sin((float)(sdPh1 * TWO_PI_D)) + 0.38f * std::sin((float)(sdPh2 * TWO_PI_D));
        float body = amp * std::sqrt(amp);
        float hz = 1400.0f * std::exp2(param[P_SD_SNAP] * 3.0f);
        auto o = svf(white(), sdLp, sdBp, gOf(hz, sr), 1.1f);
        float rattle = param[P_SD_RATTLE];
        float nEnv = std::pow(amp, 2.6f - 2.1f * rattle);
        float nz = (o.bp * 0.8f + o.hp * 0.5f) * nEnv;
        float tone = param[P_SD_TONE];
        y = (heads * body * (1.0f - tone) * 1.3f + nz * tone * 2.2f) * 1.25f;
        break;
    }
    case CH_HH:
    default: {
        static const float HF[6] = {205.3f, 304.4f, 369.6f, 522.7f, 540.0f, 800.0f};
        float m = std::exp2((param[P_HH_TUNE] - 0.5f) * 2.0f + fmOct);
        float sq = 0.0f;
        for (int i = 0; i < 6; ++i) {
            hhPh[i] += (double)(HF[i] * m) / sr;
            hhPh[i] -= std::floor(hhPh[i]);
            /* (band-limited edges: naive squares folded their overtones back down as a hiss that ignored TUNE) */
            const double dt = std::min((double)(HF[i] * m) / sr, 0.45);
            double p2 = hhPh[i] + 0.5;
            p2 -= std::floor(p2);
            sq += (hhPh[i] < 0.5 ? 1.0f : -1.0f) + polyBlep(hhPh[i], dt) - polyBlep(p2, dt);
        }
        sq *= 1.0f / 6.0f;
        float metal = param[P_HH_METAL];
        float x = sq * metal + white() * (1.0f - metal) * 0.8f;
        bool cym = stepOf(P_HH_MODE, param[P_HH_MODE]) == HH_CYMBAL;
        float hz = 2000.0f * std::exp2(param[P_HH_COLOR] * 2.6f + cut * 2.0f) * (cym ? 0.6f : 1.0f);
        auto o = svf(x, hhLp, hhBp, gOf(hz, sr), 1.3f);
        float v = o.hp * 0.8f + o.bp * (cym ? 0.6f : 0.3f);
        float e = cym ? std::pow(amp, 0.8f) : amp * amp;
        y = v * e * 4.5f;
        break;
    }
    }
    return y;
}

void Engine::wrStep()
{
    const int bits = stepOf(P_WR_BITS, param[P_WR_BITS]) == WR_16 ? 16 : 8;
    const uint32_t mask = (1u << bits) - 1u;
    uint32_t top = (reg >> (bits - 1)) & 1u;
    chaosRng = chaosRng * 1664525u + 1013904223u;
    float r = (float)(chaosRng >> 8) / 16777216.0f;
    float chaos = param[P_WR_CHAOS];
    if (r < chaos * chaos * 0.5f)
        top ^= 1u;
    reg = ((reg << 1) | top) & mask;
    if (reg == 0)
        reg = 1;
    if (reg & 1u)
        wrGate[0] = 0.005f * sr;
    if (((reg >> 2) ^ (reg >> 5)) & 1u)
        wrGate[1] = 0.005f * sr;
    src[S_WR_CV1] = (float)(reg & 0xffu) / 127.5f - 1.0f;
    src[S_WR_CV2] = (float)((reg >> 3) & 0x7u) / 3.5f - 1.0f;
}

void Engine::process(float *Lo, float *Ro, int n, const Transport &t)
{
    const float a0 = 1.0f - std::exp(-32.0f / (0.015f * sr));
    for (int o = 0; o < n; o += 32) {
        const int m = std::min(32, n - o);
        const float a = m == 32 ? a0 : 1.0f - std::exp(-(float)m / (0.015f * sr));
        for (int p = 0; p < NPARAM; ++p)
            param[p] = PARAMS[p].steps == 0 ? param[p] + (paramT[p] - param[p]) * a : paramT[p];
        Transport ts = t;
        ts.ppq = t.ppq + (double)o * t.bpm / 60.0 / (double)sr;
        sepPos = sepAt + o;
        processSlice(Lo + o, Ro != nullptr ? Ro + o : nullptr, m, ts);   /* (mono: no right side) */
    }
}

void Engine::processSlice(float *Lo, float *Ro, int n, const Transport &t)
{
    const double beatsPerSample = t.bpm / 60.0 / (double)sr;
    if (!t.playing) {
        /* stopped: the drones close (they open again with the next hit) */
        if (running)
            for (auto &sh : shp)
                sh.opened = false;
        running = false;
        lastPpq = -1.0;
    } else if (!running || lastPpq < 0.0 || t.ppq < lastPpq - 0.05 || t.ppq > lastPpq + 1.0) {
        /* started, or the host jumped: the loopers pick up from here */
        running = true;
        for (int c = 0; c < NCH; ++c)
            loopPrev[c] = -1.0;
        for (int i = 0; i < 7; ++i)
            clkPrevIdx[i] = -1;
        wrPrevIdx = -1;
    }
    int nnow = 0;
    if (led && running)
        due.take(t.ppq + (double)(n - 1) * beatsPerSample + 1.0e-9, [&](double at, int c, const Due &h) {
            if (nnow < 64)
                nows[nnow++] = {at, c, h.vel};
        });
    else
        due.clear();
    float blockMax[NSRC] = {};
    const float lfoInc = lfoHz(param[P_LFO_RATE]) / sr;
    const int lfoShape = stepOf(P_LFO_SHAPE, param[P_LFO_SHAPE]);
    const float wrBeats = WR_RATE_BEATS[stepOf(P_WR_RATE, param[P_WR_RATE])];
    const bool wrPatched = patch.countInto(D_WR_CLK) > 0;
    bool trigPatched[NCH];
    for (int c = 0; c < NCH; ++c)
        trigPatched[c] = patch.countInto(D_TRIG1 + c) > 0;
    /* the effects' settings */
    const float roomFb = 0.70f + 0.27f * param[P_REV_SIZE], roomDamp = 0.25f + 0.2f * (1.0f - param[P_REV_SIZE]);
    const float revMixT = param[P_REV_MIX] * param[P_REV_MIX] * 1.4f, dlyMixT = param[P_DLY_MIX] * param[P_DLY_MIX] * 1.2f;
    const float fdbk = param[P_DLY_FDBK] * 0.92f;
    const float dlyTarget = delaySeconds(param[P_DLY_TIME]);
    const float dlySmooth = 1.0f - std::exp(-1.0f / (0.25f * sr));
    const float drive = param[P_DRIVE], dkT = 1.0f + drive * drive * 8.0f;
    const float volT = param[P_VOLUME] * param[P_VOLUME] * 1.9f;
    const float gA = 1.0f - std::exp(-1.0f / (0.01f * sr));
    if (gRev < 0.0f) { gRev = revMixT; gDly = dlyMixT; gDk = dkT; gVol = volT; }
    static const float LVL_GAIN[NCH] = {1.0f, 0.75f, 0.8f, 0.6f};
    static const float PAN[NCH] = {0.0f, -0.08f, 0.12f, 0.28f};
    const int dlyN = (int)dlyL.size();

    for (int i = 0; i < n; ++i) {
        double ppq = t.ppq + (double)i * beatsPerSample;
        /* ---- the clock's seven divisions: squares, half high */
        for (int k = 0; k < 7; ++k) {
            float v = 0.0f;
            if (running) {
                double d = (double)CLK_BEATS[k];
                v = std::fmod(ppq, d) < d * 0.5 ? 1.0f : 0.0f;
            }
            src[S_CLK32 + k] = v;
        }
        /* ---- the loopers */
        for (int c = 0; c < NCH; ++c) {
            if (loopGate[c] > 0.0f)
                loopGate[c] -= 1.0f;
            if (!running) {
                src[S_LOOP1 + c] = 0.0f;
                continue;
            }
            const double L = (double)LEN_BEATS[stepOf(P_LP1_LEN + c, param[P_LP1_LEN + c])];
            double ph = std::fmod(ppq, L);
            double pv = loopPrev[c];
            if (led) {
                for (int k = 0; k < nnow; ++k)
                    if (nows[k].ch == c && ppq >= nows[k].at - 1.0e-9) {
                        loopGate[c] = 0.005f * sr;
                        loopVelHeld[c] = nows[k].vel;
                        fired[c].fetch_add(1, std::memory_order_relaxed);
                        nows[k].ch = -1;
                    }
            } else if (pv >= 0.0) {
                const Loop &lp = loops[c];
                for (int e = 0; e < lp.n; ++e) {
                    double p = lp.pos[e];
                    bool cross = ph >= pv ? (p > pv && p <= ph) : (p > pv || p <= ph);
                    if (!cross)
                        continue;
                    if (skipCh[c] >= 0.0f && std::fabs((float)p - skipCh[c]) < 1e-4f) {
                        skipCh[c] = -1.0f;
                        continue;
                    }
                    loopGate[c] = 0.005f * sr;
                    loopVelHeld[c] = lp.vel[e];
                    fired[c].fetch_add(1, std::memory_order_relaxed);
                }
            }
            loopPrev[c] = ph;
            src[S_LOOP1 + c] = loopGate[c] > 0.0f ? 1.0f : 0.0f;
        }
        /* ---- the LFO */
        lfoPh += lfoInc;
        if (lfoPh >= 1.0f) {
            lfoPh -= 1.0f;
            chaosRng = chaosRng * 1664525u + 1013904223u;
            lfoRnd = (float)(chaosRng >> 8) / 8388608.0f - 1.0f;
        }
        src[S_LFO] = lfoShape == LFO_TRI ? 1.0f - 4.0f * std::fabs(lfoPh - 0.5f) : (lfoShape == LFO_SQR ? (lfoPh < 0.5f ? 1.0f : -1.0f) : lfoRnd);
        /* ---- the channels' sound a sample ago, the envelopes (set in voice()) */
        for (int c = 0; c < NCH; ++c)
            src[S_OUT_BD + c] = clampf(prevOut[c] * 1.4f, -1.0f, 1.0f);
        /* ---- WIRRWARR: on its own clock (its RATE, while running), or on what is patched into CLOCK IN */
        if (wrGate[0] > 0.0f)
            wrGate[0] -= 1.0f;
        if (wrGate[1] > 0.0f)
            wrGate[1] -= 1.0f;
        if (wrPatched) {
            float v = 0.0f;
            for (int k = 0; k < patch.n; ++k)
                if (patch.c[k].dst == D_WR_CLK)
                    v += src[patch.c[k].src];
            if (v >= 0.5f && dstPrev[D_WR_CLK] < 0.5f)
                wrStep();
            dstPrev[D_WR_CLK] = v;
        } else if (running) {
            long idx = (long)std::floor(ppq / (double)wrBeats);
            if (idx != wrPrevIdx) {
                if (wrPrevIdx >= 0)
                    wrStep();
                wrPrevIdx = idx;
            }
        }
        src[S_WR_G1] = wrGate[0] > 0.0f ? 1.0f : 0.0f;
        src[S_WR_G2] = wrGate[1] > 0.0f ? 1.0f : 0.0f;

        /* ---- the inputs: the sum of their cables */
        float in[NDST] = {};
        for (int k = 0; k < patch.n; ++k)
            in[patch.c[k].dst] += src[patch.c[k].src];
        for (int c = 0; c < NCH; ++c) {
            float v = trigPatched[c] ? in[D_TRIG1 + c] : src[S_LOOP1 + c];
            if (v >= 0.5f && dstPrev[D_TRIG1 + c] < 0.5f)
                trigger(c, trigPatched[c] ? 0.9f : loopVelHeld[c]);
            dstPrev[D_TRIG1 + c] = v;
            float r = in[D_REC1 + c];
            if (r >= 0.5f && dstPrev[D_REC1 + c] < 0.5f && running) {
                const double L = (double)LEN_BEATS[stepOf(P_LP1_LEN + c, param[P_LP1_LEN + c])];
                double ph = std::fmod(ppq, L);
                int q = stepOf(P_QUANT, param[P_QUANT]);
                double p = ph;
                if (q != Q_OFF) {
                    double g = q == Q_16 ? 0.25 : 0.125;
                    p = std::round(ph / g) * g;
                }
                bool ahead = p >= ph;
                if (p >= L)
                    p -= L;
                if (loops[c].add((float)p, 0.85f) && ahead)
                    skipCh[c] = (float)p;
            }
            dstPrev[D_REC1 + c] = r;
        }

        /* ---- the voices */
        float sum[NCH];
        for (int c = 0; c < NCH; ++c) {
            float fm = in[D_FM1 + c];
            float cut = c == CH_BASS ? in[D_CUT_BS] : (c == CH_HH ? in[D_COLOR_HH] : 0.0f);
            float y = voice(c, clampf(fm, -2.0f, 2.0f), clampf(cut, -2.0f, 2.0f));
            hitAge[c] += 1.0f / sr;
            if (hitAge[c] > 1e8f)
                hitAge[c] = 1e8f;
            prevOut[c] = y;
            float lv = param[P_BD_LEVEL + c];
            sum[c] = y * lv * lv * LVL_GAIN[c];
        }
        for (int k = 0; k < NSRC; ++k)
            blockMax[k] = std::max(blockMax[k], std::fabs(src[k]));

        /* ---- the mix, the sends */
        float dryL = 0.0f, dryR = 0.0f, send = 0.0f;
        for (int c = 0; c < NCH; ++c) {
            float sd0 = param[P_BD_SEND + 6 * c];
            if (sep[c] != nullptr) {          /* (OUTS: the channel dry on its own output, VOLUME with it) */
                sep[c][sepPos + i] = std::tanh(sum[c] * gVol);
                if (sepOnly) { send += sum[c] * sd0 * sd0; continue; }
            }
            dryL += sum[c] * (1.0f - PAN[c]);
            dryR += sum[c] * (1.0f + PAN[c]);
            float sd = param[P_BD_SEND + 6 * c];
            send += sum[c] * sd * sd;
        }
        /* the echo: two taps, crossed (a ping-pong), its time glides like tape */
        dlyTimeS += (dlyTarget - dlyTimeS) * dlySmooth;
        float dSamp = clampf(dlyTimeS * sr, 2.0f, (float)dlyN - 3.0f);
        float rp = (float)dlyW - dSamp;
        while (rp < 0.0f)
            rp += (float)dlyN;
        int r0 = (int)rp;
        float fr = rp - (float)r0;
        int r1 = (r0 + 1) % dlyN;
        float eL = dlyL[(size_t)r0] + (dlyL[(size_t)r1] - dlyL[(size_t)r0]) * fr;
        float eR = dlyR[(size_t)r0] + (dlyR[(size_t)r1] - dlyR[(size_t)r0]) * fr;
        dlyL[(size_t)dlyW] = std::tanh(send + eR * fdbk);
        dlyR[(size_t)dlyW] = std::tanh(eL * fdbk);
        dlyW = (dlyW + 1) % dlyN;
        /* the room: four combs and two allpasses each side (after Schroeder / Freeverb) */
        float rin = (send + (eL + eR) * 0.25f) * 0.25f;
        float wl = 0.0f, wr = 0.0f;
        for (int k = 0; k < 4; ++k) {
            for (Comb *cb : {&combL[k], &combR[k]}) {
                int len = (int)((float)cb->b.size() / 1.2f * (0.75f + 0.25f * param[P_REV_SIZE] * 1.2f));
                len = std::max(8, std::min(len, (int)cb->b.size()));
                if (cb->i >= len)
                    cb->i = 0;
                float o = cb->b[(size_t)cb->i];
                cb->lp = o + (cb->lp - o) * roomDamp;
                cb->b[(size_t)cb->i] = rin + cb->lp * roomFb;
                cb->i = (cb->i + 1) % len;
                (cb == &combL[k] ? wl : wr) += o;
            }
        }
        for (int k = 0; k < 2; ++k) {
            for (AP *ap : {&apL[k], &apR[k]}) {
                float &x = ap == &apL[k] ? wl : wr;
                float b = ap->b[(size_t)ap->i];
                float o = -x + b;
                ap->b[(size_t)ap->i] = x + b * 0.5f;
                ap->i = (ap->i + 1) % (int)ap->b.size();
                x = o;
            }
        }
        gRev += gA * (revMixT - gRev); gDly += gA * (dlyMixT - gDly); gDk += gA * (dkT - gDk); gVol += gA * (volT - gVol);
        const float revMix = gRev, dlyMix = gDly, dk = gDk, vol = gVol;
        float oL = dryL + eL * dlyMix + wl * revMix;
        float oR = dryR + eR * dlyMix + wr * revMix;
        /* the master: drive, volume, a soft ceiling; no DC */
        const float post = vol / (0.7f + 0.3f * dk);
        const float yL = masterL.tick(oL, dk, post), yR = masterR.tick(oR, dk, post);
        if (Ro) {
            Lo[i] = yL;
            Ro[i] = yR;
        } else
            Lo[i] = 0.5f * (yL + yR);
        lastPpq = running ? ppq + beatsPerSample : -1.0;
    }
    for (int k = 0; k < NSRC; ++k) {
        /* the gates: high anywhere in the block; the rest: as they are now */
        bool gate = (k >= S_CLK32 && k <= S_LOOP4) || k == S_WR_G1 || k == S_WR_G2;
        srcNow[k].store(gate ? blockMax[k] : src[k]);
    }
    for (int c = 0; c < NCH; ++c) {
        const double L = (double)LEN_BEATS[stepOf(P_LP1_LEN + c, param[P_LP1_LEN + c])];
        loopPhase[c].store(running ? (float)(std::fmod(lastPpq, L) / L) : -1.0f);
    }
}

/* ============================================================================ the factory presets === */
namespace
{
std::vector<std::pair<float, float>> grid(std::initializer_list<float> beats, float vel = 0.9f)
{
    std::vector<std::pair<float, float>> v;
    for (float b : beats)
        v.push_back({b, vel});
    return v;
}
} // namespace

const std::vector<Preset> &factoryPresets()
{
    static const std::vector<Preset> P = {
        {"FRISCH GEZAPFT", 122.0f,
         {},
         {},
         {grid({0, 1, 2, 3}), grid({0.5f, 1.75f, 2.5f, 3.5f}, 0.8f), grid({1, 3}), grid({0.5f, 1.5f, 2.5f, 3.5f, 3.75f}, 0.7f)}},
        {"SCHAUMKRONE", 128.0f,
         {{P_HH_MODE, 1.0f}, {P_SH4_DECAY, 0.55f}, {P_HH_SEND, 0.45f}, {P_REV_MIX, 0.5f}, {P_BS_WAVE, 0.8f}, {P_BS_RES, 0.6f},
          {P_LP2_LEN, 4.0f / 9.0f}, {P_LP4_LEN, 2.0f / 9.0f}},
         {{S_ENV1, D_CUT_BS, 0}, {S_LFO, D_COLOR_HH, 2}},
         {grid({0, 1, 2, 3}), grid({0.75f, 1.5f, 2.75f, 3.25f, 4.5f}, 0.8f), grid({1, 3, 3.75f}), grid({0.5f, 2.0f})}},
        {"ORGANISMUS", 104.0f,
         {{P_WR_CHAOS, 0.45f}, {P_WR_RATE, 1.0f / 7.0f}, {P_SD_SEND, 0.4f}, {P_DLY_MIX, 0.4f}, {P_DLY_FDBK, 0.55f},
          {P_LP1_LEN, 4.0f / 9.0f}, {P_LP3_LEN, 6.0f / 9.0f}, {P_QUANT, 0.5f}},
         {{S_WR_G1, D_TRIG4, 1}, {S_WR_CV1, D_FM4, 3}, {S_WR_G2, D_REC3, 4}, {S_LFO, D_FM2, 2}},
         {grid({0, 1.5f, 2.5f, 4.0f}), grid({0, 0.75f, 2.25f, 3.0f, 4.25f}, 0.8f), grid({1, 3, 5.5f}), {}}},
        {"KELLERBIER DRONE", 90.0f,
         {{P_SH2_SUSTAIN, 0.55f}, {P_BS_CUTOFF, 0.3f}, {P_BS_RES, 0.7f}, {P_SH4_SUSTAIN, 0.18f}, {P_HH_MODE, 1.0f},
          {P_HH_METAL, 0.8f}, {P_REV_SIZE, 0.85f}, {P_REV_MIX, 0.6f}, {P_BS_SEND, 0.4f}, {P_HH_SEND, 0.6f}, {P_LFO_RATE, 0.2f}},
         {{S_LFO, D_CUT_BS, 2}, {S_WR_CV2, D_FM2, 3}, {S_CLK8, D_WR_CLK, 0}, {S_ENV1, D_COLOR_HH, 5}},
         {grid({0, 2.5f}), {}, grid({3.0f}, 0.6f), {}}},
        {"BROKEN BREAKS", 96.0f,
         {{P_BD_PUNCH, 0.65f}, {P_BD_DRIVE, 0.5f}, {P_SD_TONE, 0.62f}, {P_SD_RATTLE, 0.55f}, {P_LP1_LEN, 7.0f / 9.0f},
          {P_LP3_LEN, 7.0f / 9.0f}, {P_LP4_LEN, 1.0f / 9.0f}, {P_DRIVE, 0.35f}},
         {},
         {grid({0, 1.75f, 2.5f, 4.0f, 5.75f, 6.25f}), grid({0.5f, 4.5f}, 0.7f), grid({1, 3, 3.75f, 5, 7, 7.5f}),
          grid({0, 0.5f, 1.0f, 1.25f, 1.5f}, 0.75f)}},
        {"HOPFEN UND MALZ", 118.0f,
         {{P_BD_TUNE, 0.25f}, {P_SH1_DECAY, 0.62f}, {P_BS_TUNE, 0.38f}, {P_BS_WAVE, 0.95f}, {P_BS_CUTOFF, 0.35f},
          {P_SH2_DECAY, 0.3f}, {P_HH_COLOR, 0.75f}, {P_SH4_DECAY, 0.15f}},
         {{S_CLK16, D_TRIG4, 1}, {S_LFO, D_FM3, 2}},
         {grid({0, 1, 2, 3}), grid({0.5f, 1.5f, 2.5f, 3.5f}, 0.9f), grid({1, 3}), {}}},
        {"FASS OHNE BODEN", 132.0f,
         /* (no CYCLE: a cycling kick and snare ran on by themselves, even with the host stopped - now they roll from loops) */
         {{P_SH1_DECAY, 0.4f}, {P_BD_TUNE, 0.5f}, {P_BD_PUNCH, 0.2f},
          {P_SH3_DECAY, 0.5f}, {P_SD_SEND, 0.6f}, {P_DLY_MIX, 0.45f}, {P_DLY_FDBK, 0.6f}, {P_WR_CHAOS, 0.6f}},
         {{S_WR_CV1, D_FM1, 3}, {S_ENV1, D_FM3, 5}, {S_WR_G1, D_TRIG4, 1}, {S_CLK8T, D_WR_CLK, 0}},
         {grid({0, 0.75f, 1.5f, 2.0f, 2.75f, 3.5f}), grid({0, 1.5f, 3.0f}, 0.8f), grid({1, 3, 3.75f}, 0.85f), {}}},
        {"LEERES GLAS", 120.0f, {}, {}, {{}, {}, {}, {}}},
    };
    return P;
}

void presetValues(const Preset &p, float *v)
{
    for (int i = 0; i < NPARAM; ++i)
        v[i] = PARAMS[i].def;
    for (auto &kv : p.values)
        v[kv.first] = kv.second;
    v[P_TEMPO] = bpmToValue(p.tempo);
}
} // namespace pl
