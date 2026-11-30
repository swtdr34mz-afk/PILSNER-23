/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (PILSNER-23) */
/* The teaser, filmed by the plugin itself: 16 bars at 128 BPM (30 seconds), the panel played as a player would - a
 * bass drone out of the dark, the LFO patched into it, the loops coming in (each its own length), WIRRWARR patched
 * onto the hats, the echo singing, a breakdown, the drop with the drive open and the kick FM'ing the bass - every
 * frame of the panel drawn as the plugin draws it (cables appearing as they are patched), and its sound.
 * tools/edit_teaser.py cuts it.
 *   PilsnerFilm OUTDIR [scale]     -> OUTDIR/f00000.jpg ..., OUTDIR/audio.wav, OUTDIR/meters.csv */
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cmath>

using namespace pl;

namespace
{
constexpr double BPM = 128.0, FPS = 30.0, SR = 48000.0;
constexpr int BARS = 16;
constexpr int SPF = (int)(SR / FPS);

float sstep(float a, float b, float x)
{
    float t = juce::jlimit(0.0f, 1.0f, (x - a) / (b - a));
    return t * t * (3.0f - 2.0f * t);
}
float swell(float t, float from, float to)
{
    float u = t < 0.6f ? sstep(0.0f, 0.6f, t) : 1.0f - sstep(0.6f, 1.0f, t);
    return from + (to - from) * u;
}
Loop loopOf(std::initializer_list<std::pair<float, float>> hits)
{
    Loop l;
    for (auto &h : hits)
        l.add(h.first, h.second);
    return l;
}
void writeWav(const juce::File &f, const juce::AudioBuffer<float> &b)
{
    f.deleteFile();
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::OutputStream> os(new juce::FileOutputStream(f));
    auto opts = juce::AudioFormatWriterOptions{}.withSampleRate(SR).withNumChannels(2).withBitsPerSample(24);
    auto w = wav.createWriterFor(os, opts);
    w->writeFromAudioSampleBuffer(b, 0, b.getNumSamples());
}
} // namespace

int main(int argc, char **argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    juce::File out = juce::File::getCurrentWorkingDirectory().getChildFile(argc > 1 ? argv[1] : "film");
    const float scale = argc > 2 ? (float)std::atof(argv[2]) : 3.0f;
    out.createDirectory();

    PilsnerProcessor proc;
    proc.setPlayConfigDetails(0, 2, SR, SPF);
    proc.prepareToPlay(SR, SPF);
    auto set = [&](int p, float v) { proc.param(p)->setValueNotifyingHost(juce::jlimit(0.0f, 1.0f, v)); };
    auto setStep = [&](int p, int s) { set(p, valueOf(p, s)); };
    auto cable = [&](int s, int d) { proc.addCable(s, d); };
    auto unplug = [&](int s, int d) {
        auto p = proc.patchCopy();
        for (int i = 0; i < p.n; ++i)
            if (p.c[i].src == s && p.c[i].dst == d)
                proc.removeCable(i);
    };

    /* ---- the start: the empty preset, then the sound */
    proc.setCurrentProgram(7);
    proc.clearCables();
    for (int c = 0; c < NCH; ++c)
        proc.clearLoop(c);
    set(P_TEMPO, bpmToValue((float)BPM));
    set(P_VOLUME, 0.8f);
    set(P_DRIVE, 0.2f);
    set(P_REV_SIZE, 0.7f), set(P_REV_MIX, 0.35f);
    set(P_DLY_TIME, 0.62f), set(P_DLY_FDBK, 0.35f), set(P_DLY_MIX, 0.3f);
    /* the bass: a drone (SUSTAIN up), its filter closed */
    set(P_BS_TUNE, 0.27f), set(P_BS_WAVE, 0.85f), set(P_BS_CUTOFF, 0.18f), set(P_BS_RES, 0.62f), set(P_BS_SEND, 0.25f);
    set(P_SH2_DECAY, 0.4f), set(P_SH2_SUSTAIN, 0.55f), set(P_BS_LEVEL, 0.62f);
    set(P_LFO_RATE, 0.24f), setStep(P_LFO_SHAPE, LFO_TRI);
    /* the kick, the snare, the hats */
    set(P_BD_TUNE, 0.3f), set(P_BD_PUNCH, 0.55f), set(P_BD_CLICK, 0.35f), set(P_BD_DRIVE, 0.3f), set(P_SH1_DECAY, 0.56f);
    set(P_SD_TUNE, 0.5f), set(P_SD_TONE, 0.58f), set(P_SD_SNAP, 0.6f), set(P_SD_RATTLE, 0.45f), set(P_SD_SEND, 0.25f);
    set(P_HH_METAL, 0.6f), set(P_HH_COLOR, 0.55f), set(P_SH4_DECAY, 0.32f), set(P_HH_LEVEL, 0.5f);
    setStep(P_LP1_LEN, 3), setStep(P_LP2_LEN, 2), setStep(P_LP3_LEN, 4), setStep(P_LP4_LEN, 1);   /* 4, 3, 5, 2 beats */
    set(P_WR_CHAOS, 0.15f), setStep(P_WR_RATE, 1);
    proc.uiScaleSet = true;

    std::unique_ptr<juce::AudioProcessorEditor> ed(proc.createEditor());
    auto &panel = dynamic_cast<PilsnerEditor *>(ed.get())->getPanel();

    const int frames = (int)std::lround(BARS * 4.0 * 60.0 / BPM * FPS);
    juce::AudioBuffer<float> all(2, frames * SPF), blk(2, SPF);
    juce::FileOutputStream meters(out.getChildFile("meters.csv"));
    meters.setPosition(0);
    meters.truncate();
    meters << "frame,beat,v1,v2,v3,v4\n";
    juce::JPEGImageFormat jpg;
    jpg.setQuality(0.92f);
    const int IW = (int)std::lround(plui::Panel::W * scale), IH = (int)std::lround(plui::Panel::H * scale);

    proc.setInternalPlay(true);
    int lastBar = -1;
    for (int f = 0; f < frames; f++) {
        const double beat = f * BPM / 60.0 / FPS;
        const int bar = juce::jlimit(0, BARS - 1, (int)(beat / 4.0));
        const float t = (float)(beat / 4.0 - bar);
        const bool enter = bar != lastBar;
        lastBar = bar;

        switch (bar) {
        case 0:
            if (enter)
                proc.hit(CH_BASS, 0.9f);               /* (the drone opens with a hit) */
            set(P_BS_CUTOFF, 0.18f + 0.2f * t);
            break;
        case 1:
            if (enter) {
                cable(S_LFO, D_CUT_BS);
                cable(S_ENV2, D_FM4);
            }
            set(P_BS_RES, swell(t, 0.62f, 0.8f));
            set(P_LFO_RATE, 0.24f + 0.1f * t);
            break;
        case 2:
            if (enter) {
                proc.setLoop(CH_BD, loopOf({{0, 1.0f}, {1, 0.9f}, {2, 1.0f}, {3, 0.9f}}));
                proc.setLoop(CH_HH, loopOf({{0.5f, 0.9f}, {1.25f, 0.55f}, {1.5f, 0.9f}}));
            }
            set(P_SH2_SUSTAIN, 0.55f - 0.25f * t);
            set(P_BD_PUNCH, 0.55f + 0.15f * sstep(0.0f, 1.0f, t));
            break;
        case 3:
            set(P_SH2_SUSTAIN, 0.3f - 0.3f * t);
            set(P_HH_COLOR, swell(t, 0.55f, 0.8f));
            break;
        case 4:
            if (enter) {
                proc.setLoop(CH_SD, loopOf({{1, 0.95f}, {3, 0.9f}, {4.25f, 0.6f}}));
                proc.setLoop(CH_BASS, loopOf({{0.5f, 0.9f}, {1.75f, 0.8f}, {2.5f, 0.9f}}));
                unplug(S_LFO, D_CUT_BS);
                set(P_SH2_DECAY, 0.36f), set(P_BS_CUTOFF, 0.35f);
            }
            set(P_BS_CUTOFF, 0.35f + 0.2f * t);
            break;
        case 5:
            set(P_SD_SNAP, swell(t, 0.6f, 0.85f));
            set(P_BS_WAVE, 0.85f - 0.4f * sstep(0.0f, 1.0f, t));
            break;
        case 6:
            /* patching: WIRRWARR onto the hats */
            if (enter)
                cable(S_WR_G1, D_TRIG4);
            if (t > 0.5f && t < 0.55f)
                cable(S_WR_CV1, D_FM4);
            set(P_WR_CHAOS, 0.15f + 0.3f * t);
            break;
        case 7:
            if (enter)
                cable(S_WR_G2, D_TRIG3);
            set(P_WR_CHAOS, 0.45f + 0.25f * t);
            set(P_HH_FM, 0.5f + 0.35f * t);
            break;
        case 8:
            /* the echo on the snare, its feedback rising */
            if (enter) {
                unplug(S_WR_G2, D_TRIG3);
                cable(S_ENV1, D_FM3);
            }
            set(P_SD_SEND, 0.25f + 0.5f * sstep(0.0f, 0.5f, t));
            set(P_DLY_FDBK, 0.35f + 0.3f * t);
            break;
        case 9:
            set(P_DLY_FDBK, 0.65f + 0.15f * t);
            set(P_DLY_TIME, swell(t, 0.62f, 0.45f));
            break;
        case 10:
            /* the breakdown: the kick out, the drone back, the room wide */
            if (enter) {
                set(P_BD_LEVEL, 0.0f);
                proc.hit(CH_BASS, 0.9f);
                cable(S_LFO, D_CUT_BS);
            }
            set(P_SH2_SUSTAIN, 0.45f * sstep(0.0f, 0.3f, t));
            set(P_REV_MIX, 0.35f + 0.3f * t);
            break;
        case 11:
            /* the rise: the 1/16 clock into the snare, the echo shortening, the hats opening */
            if (enter)
                cable(S_CLK16, D_TRIG3);
            set(P_SH3_DECAY, 0.3f);
            set(P_DLY_TIME, 0.45f - 0.3f * t);
            set(P_HH_COLOR, 0.5f + 0.4f * t);
            set(P_SD_TUNE, 0.45f + 0.3f * t);
            break;
        case 12:
            /* THE DROP: the kick back with its drive open, the kick FM'ing the bass */
            if (enter) {
                unplug(S_CLK16, D_TRIG3);
                unplug(S_LFO, D_CUT_BS);
                cable(S_OUT_BD, D_FM2);
                set(P_SH2_SUSTAIN, 0.0f);
                set(P_BD_LEVEL, 0.85f), set(P_BD_DRIVE, 0.62f), set(P_BD_PUNCH, 0.72f);
                set(P_SH3_DECAY, 0.45f), set(P_SD_TUNE, 0.5f);
                set(P_DLY_TIME, 0.62f), set(P_DLY_FDBK, 0.4f), set(P_SD_SEND, 0.3f), set(P_REV_MIX, 0.3f);
                set(P_DRIVE, 0.42f);
                set(P_BS_FM, 0.72f);
                proc.setLoop(CH_BD, loopOf({{0, 1.0f}, {1, 0.9f}, {2, 1.0f}, {2.75f, 0.7f}, {3, 0.9f}}));
            }
            set(P_BS_CUTOFF, swell(t, 0.4f, 0.7f));
            break;
        case 13: set(P_WR_CHAOS, swell(t, 0.5f, 0.85f)); set(P_BS_RES, swell(t, 0.6f, 0.85f)); break;
        case 14: set(P_HH_METAL, swell(t, 0.6f, 0.95f)); set(P_BD_TUNE, swell(t, 0.3f, 0.4f)); break;
        case 15:
            if (enter) {
                set(P_SH1_DECAY, 0.8f), set(P_SH2_DECAY, 0.7f);
                set(P_SD_SEND, 0.6f), set(P_DLY_FDBK, 0.7f);
                for (int c = 1; c < NCH; ++c)
                    proc.clearLoop(c);
                proc.setLoop(CH_BD, loopOf({{0, 1.0f}}));
            }
            break;
        default: break;
        }

        blk.clear();
        juce::MidiBuffer m;
        proc.processBlock(blk, m);
        for (int c = 0; c < 2; c++)
            all.copyFrom(c, f * SPF, blk, c, 0, SPF);

        panel.poll();
        juce::Image img(juce::Image::RGB, IW, IH, true);
        {
            juce::Graphics g(img);
            g.addTransform(juce::AffineTransform::scale(scale));
            panel.paintEntireComponent(g, true);
        }
        juce::File jf = out.getChildFile(juce::String::formatted("f%05d.jpg", f));
        jf.deleteFile();
        {
            juce::FileOutputStream os(jf);
            jpg.writeImageToStream(img, os);
        }
        meters << f << "," << juce::String(beat, 4);
        for (int i = 0; i < NCH; i++)
            meters << "," << juce::String(proc.envNow[i].load(), 4);
        meters << "\n";
        if (f % 90 == 0)
            std::printf("frame %d / %d (bar %d)\n", f, frames, bar), std::fflush(stdout);
    }
    meters.flush();
    writeWav(out.getChildFile("audio.wav"), all);
    std::printf("%d frames, %.1f s\n", frames, frames / FPS);
    return 0;
}
