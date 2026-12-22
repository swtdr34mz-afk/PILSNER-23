/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (PILSNER-23) */
/* The engine's tests, without JUCE: each channel sounds (and stops), at 44.1, 48 and 96 kHz; the shaper's sustain
 * holds a drone; the loopers play their hits on time, record what is played (quantized or not) and play it back once
 * per pass, not twice; the patch field triggers, modulates and records; the block size changes nothing; every factory
 * preset plays, finite and below full scale. */
#include "Engine.h"
#include <memory>
#include <string>
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstdio>
#include <vector>

using namespace pl;

static int failures = 0;
#define CHECK(c, ...)                                                                                                  \
    do {                                                                                                               \
        if (!(c)) {                                                                                                    \
            std::printf("FAIL: " __VA_ARGS__);                                                                         \
            std::printf("  (%s:%d)\n", __FILE__, __LINE__);                                                            \
            ++failures;                                                                                                \
        }                                                                                                              \
    } while (0)

/* the engine quiet: no room, no echo, every channel at its level */
static void dry(Engine &e)
{
    e.setParam(P_REV_MIX, 0.0f);
    e.setParam(P_DLY_MIX, 0.0f);
}

static std::vector<float> run(Engine &e, int n, Transport t, int block = 256, std::vector<float> *right = nullptr)
{
    std::vector<float> L((size_t)n), R((size_t)n);
    double spb = t.bpm / 60.0 / 48000.0;
    for (int i = 0; i < n; i += block) {
        int k = std::min(block, n - i);
        Transport s = t;
        s.ppq = t.ppq + (double)i * spb;
        e.process(L.data() + i, R.data() + i, k, s);
    }
    if (right)
        *right = R;
    return L;
}

static float peak(const std::vector<float> &v, size_t a = 0, size_t b = (size_t)-1)
{
    float p = 0.0f;
    for (size_t i = a; i < std::min(b, v.size()); ++i)
        p = std::max(p, std::fabs(v[i]));
    return p;
}

/* the sample of the first onset after a, above th */
static long onset(const std::vector<float> &v, size_t a, float th)
{
    for (size_t i = a; i < v.size(); ++i)
        if (std::fabs(v[i]) > th)
            return (long)i;
    return -1;
}

/* the level at one frequency, over 65536 samples */
static double levelAt(const float *x, double hz, double sr)
{
    double re = 0, im = 0;
    for (int i = 0; i < 65536; ++i) {
        double w = 0.5 - 0.5 * std::cos(6.283185307 * i / 65536.0), a = 6.283185307 * hz * i / sr;
        re += w * x[i] * std::cos(a);
        im += w * x[i] * std::sin(a);
    }
    return std::sqrt(re * re + im * im);
}

int main()
{
    /* ---- the hats' squares: nothing folded back between their partials (naive: a hiss 12 dB below them) */
    {
        Engine e;
        e.prepare(48000.0f);
        dry(e);
        e.setParam(P_HH_METAL, 1.0f);
        e.setParam(P_HH_TUNE, 0.5f);
        e.setParam(P_SH4_SUSTAIN, 0.5f);
        e.setParam(P_DRIVE, 0.0f);
        e.hit(CH_HH, 1.0f);
        auto L = run(e, 48000 + 65536, Transport());
        static const double HF[6] = {205.3, 304.4, 369.6, 522.7, 540.0, 800.0};
        double worst = -200.0, at = 0.0, top = 0.0;
        for (int k = 3; k < 9; k += 2)
            top = std::max(top, levelAt(L.data() + 48000, 800.0 * k, 48000.0));
        for (double f : HF)
            for (int h = 1; h < 400; h += 2) {       /* where a naive square's partials would come back */
                double x = std::fmod(h * f, 48000.0);
                x = x > 24000.0 ? 48000.0 - x : x;
                if (h * f < 24000.0 || x < 2000.0 || x > 12000.0 || h > 121)
                    continue;
                bool real = false;
                for (double g : HF) {
                    double q = x / g;
                    int o = 2 * (int)std::lround((q - 1.0) / 2.0) + 1;
                    real = real || std::fabs(x - o * g) < 12.0;
                }
                if (real)
                    continue;
                double db = 20.0 * std::log10(levelAt(L.data() + 48000, x, 48000.0) / top + 1e-12);
                if (db > worst)
                    worst = db, at = x;
            }
        std::printf("hats: the loudest folded overtone %.1f dB (%.0f Hz)\n", worst, at);
        CHECK(worst < -34.0, "the hats alias: %.1f dB at %.0f Hz\n", worst, at);
    }

    /* ---- each channel, at three rates: it sounds, it ends, it stays finite */
    for (float sr : {44100.0f, 48000.0f, 96000.0f})
        for (int c = 0; c < NCH; ++c) {
            Engine e;
            e.prepare(sr);
            dry(e);
            e.hit(c, 1.0f);
            std::vector<float> L((size_t)sr * 2), R((size_t)sr * 2);
            Transport t;
            e.process(L.data(), R.data(), (int)L.size(), t);
            bool fin = true;
            for (float x : L)
                fin = fin && std::isfinite(x);
            float p = peak(L);
            CHECK(fin, "%s at %.0f: not finite\n", CH_NAME[c], sr);
            CHECK(p > 0.08f && p < 1.0f, "%s at %.0f: peak %.3f\n", CH_NAME[c], sr, p);
            CHECK(peak(L, L.size() - (size_t)(sr * 0.2f)) < 0.002f, "%s at %.0f: does not end\n", CH_NAME[c], sr);
        }

    /* ---- the shaper's sustain: once played, the channel drones on (and not before) */
    {
        Engine e;
        e.prepare(48000.0f);
        dry(e);
        e.setParam(P_SH2_SUSTAIN, 0.6f);
        auto Q = run(e, 24000, Transport());
        CHECK(peak(Q) < 0.001f, "the sustain drones before the channel was played\n");
        e.hit(CH_BASS, 0.8f);
        auto L = run(e, 48000, Transport());
        CHECK(peak(L, 24000) > 0.05f, "the bass's sustain does not drone (%.3f)\n", peak(L, 24000));
        /* CYCLE: the BD triggers itself */
        Engine f;
        f.prepare(48000.0f);
        dry(f);
        f.setParam(P_SH1_CYCLE, 1.0f);
        f.setParam(P_SH1_DECAY, 0.3f);
        auto M = run(f, 96000, Transport());
        CHECK(peak(M, 48000) > 0.1f, "CYCLE does not run by itself\n");
    }

    /* ---- the looper: hits on the beat play on time, at 120 BPM: a beat is 24000 samples */
    for (int block : {1, 64, 256, 1000}) {
        Engine e;
        e.prepare(48000.0f);
        dry(e);
        e.setParam(P_LP1_LEN, valueOf(P_LP1_LEN, 3));      /* 4 beats */
        e.loops[CH_BD].add(1.0f, 1.0f);
        e.loops[CH_BD].add(3.0f, 1.0f);
        Transport t;
        t.playing = true;
        t.bpm = 120.0;
        t.ppq = 0.0;
        auto L = run(e, 24000 * 8, t, block);
        long a = onset(L, 0, 0.05f), b = onset(L, 24000 * 2 + 12000, 0.05f), c = onset(L, 24000 * 4 + 12000, 0.05f);
        CHECK(std::labs(a - 24000) < 60, "block %d: the first hit at %ld, not 24000\n", block, a);
        CHECK(std::labs(b - 72000) < 60, "block %d: the second hit at %ld, not 72000\n", block, b);
        CHECK(std::labs(c - 120000) < 60, "block %d: the next pass at %ld, not 120000\n", block, c);
    }

    /* ---- recording: a hit played while REC is on comes back one loop later - once */
    for (int q : {Q_OFF, Q_16}) {
        Engine e;
        e.prepare(48000.0f);
        dry(e);
        e.setParam(P_SH1_DECAY, 0.2f);
        e.setParam(P_LP1_LEN, valueOf(P_LP1_LEN, 1));      /* 2 beats: 48000 samples */
        e.setParam(P_QUANT, valueOf(P_QUANT, q));
        e.rec[CH_BD] = true;
        Transport t;
        t.playing = true;
        t.bpm = 120.0;
        run(e, 30100, t);                                   /* to a hair past 1.25 beats */
        t.ppq = 30100.0 / 24000.0;
        e.hit(CH_BD, 1.0f);
        CHECK(e.loops[CH_BD].n == 1, "quant %d: the hit was not recorded\n", q);
        float want = q == Q_OFF ? 1.25417f : 1.25f;
        CHECK(e.loops[CH_BD].n == 1 && std::fabs(e.loops[CH_BD].pos[0] - want) < 0.003f, "quant %d: recorded at %.4f, not %.4f\n", q,
              e.loops[CH_BD].n ? e.loops[CH_BD].pos[0] : -1.0f, want);
        auto L = run(e, 98000, t);
        /* the hit itself, then once per pass (two passes): three onsets, none doubled */
        int onsets = 0;
        bool quiet = true;
        for (size_t i = 0; i < L.size(); ++i) {
            bool loud = std::fabs(L[i]) > 0.05f;
            if (loud && quiet)
                ++onsets;
            if (loud)
                quiet = false;
            else if (i > 0 && peak(L, i, i + 2400) < 0.02f)
                quiet = true;
        }
        CHECK(onsets == 3, "quant %d: %d onsets, not 3\n", q, onsets);
    }

    /* ---- the patch field: the 1/4 clock into TRIG BASS plays it every beat; REC records it */
    {
        Engine e;
        e.prepare(48000.0f);
        dry(e);
        e.setParam(P_SH2_DECAY, 0.15f);
        Patch p;
        CHECK(p.add(S_CLK4, D_TRIG2, 0), "a cable not added\n");
        CHECK(!p.add(S_CLK4, D_TRIG2, 1), "the same cable added twice\n");
        p.add(S_CLK2, D_REC3, 1);
        e.setPatch(p);
        Transport t;
        t.playing = true;
        t.bpm = 120.0;
        t.ppq = 0.5;
        auto L = run(e, 24000 * 4, t);
        long a = onset(L, 0, 0.03f), b = onset(L, 13000, 0.03f);
        CHECK(std::labs(a - 12000) < 60, "the clock's first trigger at %ld, not 12000\n", a);
        CHECK(std::labs(b - 36000) < 60, "the clock's second trigger at %ld, not 36000\n", b);
        CHECK(e.loops[CH_SD].n >= 1, "REC 3 recorded nothing\n");
        /* FM: the LFO moves the BD's pitch */
        Engine f;
        f.prepare(48000.0f);
        dry(f);
        Patch q;
        q.add(S_LFO, D_FM1, 0);
        f.setPatch(q);
        f.setParam(P_SH1_SUSTAIN, 1.0f);
        f.setParam(P_LFO_RATE, 0.4f);
        f.setParam(P_BD_FM, 1.0f);
        f.hit(CH_BD, 1.0f);
        auto M = run(f, 96000, Transport());
        CHECK(peak(M) > 0.1f, "the FM'd drone is silent\n");
        CHECK(q.countInto(D_FM1) == 1, "countInto\n");
        q.removeAt(0);
        CHECK(q.n == 0, "removeAt\n");
    }

    /* ---- every factory preset plays: finite, below full scale, and (but the empty one) not silent */
    for (const auto &pr : factoryPresets()) {
        Engine e;
        e.prepare(48000.0f);
        float v[NPARAM];
        presetValues(pr, v);
        for (int i = 0; i < NPARAM; ++i)
            e.setParam(i, v[i]);
        Patch p;
        for (auto &c : pr.cables)
            p.add(c[0], c[1], c[2]);
        e.setPatch(p);
        for (int c = 0; c < NCH && c < (int)pr.loops.size(); ++c)
            for (auto &h : pr.loops[(size_t)c])
                e.loops[c].add(h.first, h.second);
        Transport t;
        t.playing = true;
        t.bpm = pr.tempo;
        std::vector<float> R;
        auto L = run(e, 48000 * 8, t, 480, &R);
        bool fin = true;
        for (size_t i = 0; i < L.size(); ++i)
            fin = fin && std::isfinite(L[i]) && std::isfinite(R[i]);
        float p2 = std::max(peak(L), peak(R));
        CHECK(fin, "%s: not finite\n", pr.name);
        CHECK(p2 < 1.0f, "%s: peak %.3f\n", pr.name, p2);
        bool empty = true;
        for (auto &l : pr.loops)
            empty = empty && l.empty();
        if (!empty)
            CHECK(p2 > 0.1f, "%s: silent (%.3f)\n", pr.name, p2);
        std::printf("%-20s peak %.3f\n", pr.name, p2);
        /* stopped, nothing plays by itself: a preset never loops or drones on its own (picked while the host is stopped) */
        {
            Engine s;
            s.prepare(48000.0f);
            for (int i = 0; i < NPARAM; ++i)
                s.setParam(i, v[i]);
            s.setPatch(p);
            for (int c = 0; c < NCH && c < (int)pr.loops.size(); ++c)
                for (auto &h : pr.loops[(size_t)c])
                    s.loops[c].add(h.first, h.second);
            Transport st;
            st.bpm = pr.tempo;
            std::vector<float> SR;
            auto SL = run(s, 48000 * 3, st, 480, &SR);
            float late = 0.0f;
            for (size_t i = 48000 * 2; i < SL.size(); ++i)
                late = std::max(late, std::max(std::fabs(SL[i]), std::fabs(SR[i])));
            CHECK(late < 0.01f, "%s: sounds on its own while stopped (%.3f)\n", pr.name, late);
        }
    }

    /* clicks: every knob jumped while drums ring (each one up and down from its default). Measured as the hiss
       of the change (the 2nd difference's energy in 1.3 ms windows) in its first 15 ms against the sound's usual (the
       brighter of before and after, or a quarter of the loudest window before or after) - a click stands out */
    {
        std::vector<float> cl(8000), cr(8000);
        float worst = 0.0f;
        std::string worstWhat;
        for (int p = 0; p < NPARAM; ++p) {
            if (PARAMS[p].steps != 0)
                continue;
            for (int dir = 0; dir < 2; ++dir) {
                const float def = PARAMS[p].def, to = dir ? (def > 0.5f ? 0.0f : 1.0f) : (def > 0.5f ? 0.2f : 0.8f);
                auto en = std::make_unique<Engine>();
                en->prepare(48000.0f);
                Transport tr;
                int at = 0;
                auto go = [&](int n) { for (int k = 0; k < n; k += 64) { int m = std::min(64, n - k); en->process(cl.data() + at, cr.data() + at, m, tr); at += m; } };
                go(1000);
                at = 0;
                (en->hit(0, 1.0f), en->hit(3, 1.0f));
                go(3008);
                at = 0;
                go(1792);
                en->setParam(p, to);
                go(4800);
                const int W = 64;
                auto hf = [&](int w) { double s = 0; for (int i = std::max(2, w * W); i < (w + 1) * W; ++i) { float a = cl[i] - 2 * cl[i - 1] + cl[i - 2], b = cr[i] - 2 * cr[i - 1] + cr[i - 2]; s += a * a + b * b; } return s; };
                std::vector<double> bef, aft;
                for (int q = 0; q < 28; ++q) bef.push_back(hf(q));
                double burst = 0;
                for (int q = 28; q < 40; ++q) burst = std::max(burst, hf(q));
                for (int q = 50; q < 88; ++q) aft.push_back(hf(q));
                std::sort(bef.begin(), bef.end());
                std::sort(aft.begin(), aft.end());
                double usual = std::max({bef[bef.size() / 2], aft[aft.size() / 2], bef.back() / 4, aft.back() / 4}) + 1e-9;
                float ratio = (float)(burst / usual);
                bool finite = true;
                for (int i = 0; i < 6592; ++i) finite = finite && std::isfinite(cl[i]) && std::isfinite(cr[i]);
                CHECK(finite, "click test: %s gives NaN", PARAMS[p].name);
                if (ratio > worst) { worst = ratio; worstWhat = PARAMS[p].name; worstWhat += dir ? " (all the way)" : ""; }
            }
        }
        std::printf("clicks: worst %s %.1f x the sound's usual hiss\n", worstWhat.c_str(), worst);
        CHECK(worst < 25.0f, "a click: %s, %.1f x the sound's usual hiss", worstWhat.c_str(), worst);
    }
    /* a mono output: a whole block without a right side (it once wrote past a null pointer) */
    {
        auto en = std::make_unique<Engine>();
        en->prepare(48000.0f);
        for (int p = 0; p < NPARAM; ++p) en->setParam(p, PARAMS[p].def);
        en->hit(0, 1.0f);
        std::vector<float> mono(512, 0.0f);
        en->process(mono.data(), nullptr, 512, Transport());
        float pk = 0.0f;
        for (float x : mono) pk = std::max(pk, std::fabs(x));
        CHECK(pk > 0.01f && pk <= 1.0f, "mono output: peak %.3f", pk);
    }
    std::printf(failures ? "%d FAILED\n" : "all passed\n", failures);
    return failures ? 1 : 0;
}
