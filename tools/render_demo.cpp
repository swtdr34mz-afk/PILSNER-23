/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (PILSNER-23) */
/* The demo, into a WAV file (16 bit, 48 kHz, stereo): each channel alone, then eight bars of every factory preset.
 *   render_demo out.wav */
#include "Engine.h"
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <vector>

using namespace pl;

static void put16(FILE *f, uint16_t v) { std::fwrite(&v, 2, 1, f); }
static void put32(FILE *f, uint32_t v) { std::fwrite(&v, 4, 1, f); }

int main(int argc, char **argv)
{
    const char *out = argc > 1 ? argv[1] : "PILSNER-23-demo.wav";
    const float sr = 48000.0f;
    std::vector<float> L, R;
    auto add = [&](Engine &e, int n, Transport t) {
        std::vector<float> l((size_t)n), r((size_t)n);
        const int B = 512;
        for (int i = 0; i < n; i += B) {
            int k = std::min(B, n - i);
            Transport s = t;
            s.ppq = t.ppq + (double)i * t.bpm / 60.0 / sr;
            e.process(l.data() + i, r.data() + i, k, s);
        }
        L.insert(L.end(), l.begin(), l.end());
        R.insert(R.end(), r.begin(), r.end());
    };
    for (int c = 0; c < NCH; ++c) {
        Engine e;
        e.prepare(sr);
        for (int k = 0; k < 4; ++k) {
            e.hit(c, k == 3 ? 1.0f : 0.75f);
            add(e, (int)(sr * 0.35f), Transport());
        }
    }
    for (const auto &pr : factoryPresets()) {
        bool empty = true;
        for (auto &l : pr.loops)
            empty = empty && l.empty();
        if (empty && pr.cables.empty())
            continue;
        Engine e;
        e.prepare(sr);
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
        add(e, (int)(sr * 60.0f / pr.tempo * 32.0f), t);
        std::printf("%s\n", pr.name);
    }
    FILE *f = std::fopen(out, "wb");
    if (!f)
        return 1;
    uint32_t n = (uint32_t)L.size();
    std::fwrite("RIFF", 1, 4, f);
    put32(f, 36 + n * 4);
    std::fwrite("WAVEfmt ", 1, 8, f);
    put32(f, 16);
    put16(f, 1);
    put16(f, 2);
    put32(f, 48000);
    put32(f, 48000 * 4);
    put16(f, 4);
    put16(f, 16);
    std::fwrite("data", 1, 4, f);
    put32(f, n * 4);
    for (uint32_t i = 0; i < n; ++i) {
        int16_t a = (int16_t)std::max(-32767.0f, std::min(32767.0f, L[i] * 32767.0f));
        int16_t b = (int16_t)std::max(-32767.0f, std::min(32767.0f, R[i] * 32767.0f));
        std::fwrite(&a, 2, 1, f);
        std::fwrite(&b, 2, 1, f);
    }
    std::fclose(f);
    std::printf("%s: %.1f s\n", out, (double)n / 48000.0);
    return 0;
}
