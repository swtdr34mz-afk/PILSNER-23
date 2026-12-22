/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (PILSNER-23) */
/* The teaser, filmed by the plugin itself: 16 bars at 128 BPM (30 seconds) of what PILSNER-23 can do when it is
 * patched like the real thing - the hats held open into a noise drone, the kick patched into its own FM (feedback),
 * a groove played into the looper by hand, the 1/32 clock into the hats, WIRRWARR's gates and CVs on the snare, the
 * LFO at audio rate into the bass, chaos patched into REC (the machine writes its own groove), the echo over the
 * edge, a shaper cycling at audio rate, the drop. The cables are dragged across the patch field by a hand (a cursor),
 * as a player would, every frame drawn as the plugin draws it, and its sound. tools/edit_teaser.py cuts it.
 *   PilsnerFilm OUTDIR [scale]     -> OUTDIR/f00000.jpg ..., OUTDIR/audio.wav, OUTDIR/meters.csv */
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cmath>
#include <vector>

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

/* the hand's actions: a cable dragged from an output to an input, a cable pulled off an input and dropped, a pad hit,
 * a button pressed */
enum ActKind { A_PATCH, A_PULL, A_TAP, A_UNPLUG_ALL };
struct Act {
    double b0, b1;     /* (beats) */
    ActKind kind;
    int a, b;          /* PATCH: src, dst; PULL: dst; TAP: channel */
};
const std::vector<Act> ACTS = {
    {1.0, 2.4, A_PATCH, S_LFO, D_COLOR_HH},
    {5.0, 6.0, A_PATCH, S_OUT_BD, D_FM1},
    {8.0, 8.7, A_PULL, D_FM1, 0},
    {9.0, 9.1, A_TAP, CH_BD, 0}, {10.0, 10.1, A_TAP, CH_BD, 0}, {11.0, 11.1, A_TAP, CH_BD, 0},
    {11.5, 11.6, A_TAP, CH_BD, 0}, {12.0, 12.1, A_TAP, CH_BD, 0},
    {13.0, 14.0, A_PATCH, S_CLK32, D_TRIG4},
    {16.5, 17.5, A_PATCH, S_WR_G1, D_TRIG3},
    {18.5, 19.5, A_PATCH, S_WR_CV1, D_FM3},
    {24.5, 25.5, A_PATCH, S_LFO, D_FM2},
    {32.5, 33.5, A_PATCH, S_WR_G2, D_REC3},
    {40.5, 41.2, A_PULL, D_TRIG4, 0},
    {44.3, 45.0, A_PATCH, S_CLK32, D_TRIG3},
    {49.0, 49.8, A_PATCH, S_OUT_BD, D_FM2},
    {52.5, 53.3, A_PATCH, S_ENV1, D_FM4},
    {56.5, 57.3, A_PATCH, S_OUT_BD, D_FM3},
    {60.0, 60.2, A_UNPLUG_ALL, 0, 0},
};
const juce::Point<float> UNPLUG_ALL_AT{1140.0f, 430.0f};

/* the cursor: an arrow, white with a dark edge, its shadow */
void drawCursor(juce::Graphics &g, juce::Point<float> p, bool down)
{
    juce::Path a;
    a.startNewSubPath(0, 0);
    a.lineTo(0, 22);
    a.lineTo(5.5f, 17);
    a.lineTo(9.5f, 26);
    a.lineTo(13, 24.5f);
    a.lineTo(9, 16);
    a.lineTo(16, 16);
    a.closeSubPath();
    float k = down ? 0.92f : 1.0f;
    auto tf = juce::AffineTransform::scale(k).translated(p);
    g.setColour(juce::Colours::black.withAlpha(0.35f));
    g.fillPath(a, tf.translated(3.0f, 4.0f));
    g.setColour(juce::Colours::white);
    g.fillPath(a, tf);
    g.setColour(juce::Colours::black);
    g.strokePath(a, juce::PathStrokeType(1.4f), tf);
    if (down) {
        g.setColour(juce::Colour(0xffe0382c).withAlpha(0.55f));
        g.drawEllipse(juce::Rectangle<float>(26.0f, 26.0f).withCentre(p), 2.5f);
    }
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
    auto unplug = [&](int s, int d) {
        auto p = proc.patchCopy();
        for (int i = p.n - 1; i >= 0; --i)
            if (p.c[i].src == s && p.c[i].dst == d)
                proc.removeCable(i);
    };

    /* ---- the start: the empty preset, then the sound */
    proc.setCurrentProgram(7);
    proc.clearCables();
    for (int c = 0; c < NCH; ++c)
        proc.clearLoop(c);
    set(P_TEMPO, bpmToValue((float)BPM));
    set(P_VOLUME, 0.8f), set(P_DRIVE, 0.25f);
    set(P_REV_SIZE, 0.72f), set(P_REV_MIX, 0.3f);
    set(P_DLY_TIME, 0.62f), set(P_DLY_FDBK, 0.35f), set(P_DLY_MIX, 0.32f);
    /* the hats: held open, a noise drone */
    set(P_HH_METAL, 0.35f), set(P_HH_COLOR, 0.35f), setStep(P_HH_MODE, HH_CYMBAL), set(P_HH_SEND, 0.35f);
    set(P_SH4_SUSTAIN, 0.5f), set(P_SH4_DECAY, 0.3f), set(P_HH_LEVEL, 0.55f), set(P_HH_FM, 0.5f);
    set(P_LFO_RATE, 0.32f), setStep(P_LFO_SHAPE, LFO_TRI);
    /* the kick (soon a feedback drone), the snare, the bass */
    set(P_BD_TUNE, 0.32f), set(P_BD_PUNCH, 0.6f), set(P_BD_CLICK, 0.4f), set(P_BD_DRIVE, 0.35f), set(P_SH1_DECAY, 0.55f);
    set(P_BD_FM, 0.5f), set(P_BD_LEVEL, 0.8f);
    set(P_SD_TUNE, 0.5f), set(P_SD_TONE, 0.62f), set(P_SD_SNAP, 0.62f), set(P_SD_RATTLE, 0.45f), set(P_SD_SEND, 0.25f);
    set(P_SH3_DECAY, 0.42f), set(P_SD_FM, 0.5f);
    set(P_BS_TUNE, 0.28f), set(P_BS_WAVE, 0.8f), set(P_BS_CUTOFF, 0.4f), set(P_BS_RES, 0.55f), set(P_SH2_DECAY, 0.36f);
    set(P_BS_FM, 0.5f), set(P_BS_LEVEL, 0.62f);
    setStep(P_LP1_LEN, 3), setStep(P_LP2_LEN, 2), setStep(P_LP3_LEN, 4), setStep(P_LP4_LEN, 1);   /* 4, 3, 5, 2 beats */
    setStep(P_QUANT, Q_16);
    set(P_WR_CHAOS, 0.25f), setStep(P_WR_RATE, 1);
    proc.uiScaleSet = true;

    std::unique_ptr<juce::AudioProcessorEditor> ed(proc.createEditor());
    dynamic_cast<PilsnerEditor *>(ed.get())->showGui(GUI_NEW);
    auto &panel = dynamic_cast<plui::Panel &>(dynamic_cast<PilsnerEditor *>(ed.get())->getPanel());

    const int frames = (int)std::lround(BARS * 4.0 * 60.0 / BPM * FPS);
    juce::AudioBuffer<float> all(2, frames * SPF), blk(2, SPF);
    juce::FileOutputStream meters(out.getChildFile("meters.csv"));
    meters.setPosition(0);
    meters.truncate();
    meters << "frame,beat,v1,v2,v3,v4,cx,cy\n";
    juce::JPEGImageFormat jpg;
    jpg.setQuality(0.92f);
    const int IW = (int)std::lround(plui::Panel::W * scale), IH = (int)std::lround(plui::Panel::H * scale);

    /* the hand */
    juce::Point<float> hand{820.0f, 980.0f};
    std::vector<int> actState(ACTS.size(), 0);         /* 0 waiting, 1 under way, 2 done */
    auto startOf = [&](const Act &a) -> juce::Point<float> {
        switch (a.kind) {
        case A_PATCH: return panel.jackCentre(true, a.a);
        case A_PULL: return panel.jackCentre(false, a.a);
        case A_TAP: return panel.padCentre(a.a);
        case A_UNPLUG_ALL:
        default: return UNPLUG_ALL_AT;
        }
    };

    proc.setInternalPlay(true);
    int lastBar = -1;
    juce::Point<float> glideFrom = hand;
    double glideFromBeat = 0.0;
    for (int f = 0; f < frames; f++) {
        const double beat = f * BPM / 60.0 / FPS;
        const int bar = juce::jlimit(0, BARS - 1, (int)(beat / 4.0));
        const float t = (float)(beat / 4.0 - bar);
        const bool enter = bar != lastBar;
        lastBar = bar;

        /* ---- the sound, bar by bar */
        switch (bar) {
        case 0:
            if (enter)
                proc.hit(CH_HH, 0.9f);                 /* (the noise drone opens) */
            set(P_HH_COLOR, 0.35f + 0.15f * t);
            set(P_LFO_RATE, 0.32f + 0.15f * t);
            break;
        case 1:
            if (enter) {
                set(P_SH1_SUSTAIN, 0.45f), set(P_BD_LEVEL, 0.6f);
                proc.hit(CH_BD, 0.9f);
            }
            /* the kick's FM, patched into itself, turned up: it screams */
            if (beat > 6.0)
                set(P_BD_FM, 0.5f + 0.42f * sstep(6.0f, 7.6f, (float)beat));
            set(P_SH4_SUSTAIN, 0.5f - 0.2f * t);
            break;
        case 2:
            if (enter) {
                set(P_SH1_SUSTAIN, 0.0f), set(P_SH4_SUSTAIN, 0.0f), set(P_BD_FM, 0.5f), set(P_BD_LEVEL, 0.8f);
                setStep(P_HH_MODE, HH_HAT), set(P_HH_METAL, 0.6f), set(P_SH4_DECAY, 0.22f);
                proc.rec[CH_BD] = true;
            }
            break;
        case 3:
            if (enter)
                proc.rec[CH_BD] = false;
            set(P_HH_COLOR, swell(t, 0.5f, 0.85f));
            break;
        case 4:
            if (enter) {
                proc.setLoop(CH_BASS, loopOf({{0.5f, 0.9f}, {1.75f, 0.8f}, {2.5f, 0.9f}}));
                proc.setLoop(CH_SD, loopOf({{1, 0.95f}, {3, 0.9f}, {4.25f, 0.6f}}));
                set(P_HH_LEVEL, 0.42f);
            }
            set(P_SD_SNAP, swell(t, 0.62f, 0.85f));
            break;
        case 5:
            set(P_WR_CHAOS, 0.25f + 0.6f * t);
            set(P_SD_FM, 0.5f + 0.4f * t);
            break;
        case 6:
            if (enter) {
                set(P_SH2_SUSTAIN, 0.35f);
                proc.hit(CH_BASS, 0.9f);
            }
            /* the LFO at audio rate into the bass: it growls */
            set(P_LFO_RATE, 0.47f + 0.53f * sstep(0.2f, 0.9f, t));
            set(P_BS_FM, 0.5f + 0.35f * sstep(0.1f, 0.6f, t));
            break;
        case 7:
            set(P_BS_CUTOFF, swell(t, 0.4f, 0.8f));
            setStep(P_LFO_SHAPE, t < 0.5f ? LFO_SQR : LFO_RND);
            break;
        case 8:
            if (enter) {
                set(P_SH2_SUSTAIN, 0.0f), set(P_LFO_RATE, 0.5f), setStep(P_LFO_SHAPE, LFO_TRI), set(P_BS_FM, 0.6f);
                setStep(P_WR_RATE, 0);
            }
            /* chaos writes the snare's loop; the echo over the edge */
            set(P_SD_SEND, 0.25f + 0.55f * sstep(0.0f, 0.5f, t));
            set(P_DLY_FDBK, 0.35f + 0.5f * t);
            break;
        case 9:
            set(P_DLY_FDBK, 0.88f);
            set(P_DLY_TIME, swell(t, 0.62f, 0.2f));   /* (the tape dives) */
            break;
        case 10:
            /* the breakdown: the kick cycling at audio rate into a tone, the hats a drone again */
            if (enter) {
                set(P_SH1_CYCLE, 1.0f), set(P_SH1_DECAY, 0.0f), set(P_BD_PUNCH, 0.0f), set(P_BD_LEVEL, 0.55f);
                set(P_SH4_SUSTAIN, 0.3f), setStep(P_HH_MODE, HH_CYMBAL);
                proc.hit(CH_HH, 0.8f);
                set(P_REV_MIX, 0.55f);
                proc.clearLoop(CH_SD);
            }
            set(P_BD_TUNE, 0.32f + 0.4f * t);
            set(P_SH1_DECAY, 0.04f * t);
            break;
        case 11:
            /* the rise: the 1/32 clock into the snare, its tune climbing */
            set(P_BD_LEVEL, 0.55f * (1.0f - t));
            set(P_SD_TUNE, 0.45f + 0.45f * t);
            set(P_SH3_DECAY, 0.3f);
            set(P_DLY_FDBK, 0.88f - 0.4f * t);
            set(P_HH_COLOR, 0.4f + 0.5f * t);
            break;
        case 12:
            /* THE DROP */
            if (enter) {
                unplug(S_CLK32, D_TRIG3);
                proc.addCable(S_CLK32, D_TRIG4);
                set(P_SH1_CYCLE, 0.0f), set(P_SH1_DECAY, 0.56f), set(P_BD_TUNE, 0.3f), set(P_BD_PUNCH, 0.75f);
                set(P_BD_LEVEL, 0.88f), set(P_BD_DRIVE, 0.7f);
                set(P_SH4_SUSTAIN, 0.0f), setStep(P_HH_MODE, HH_HAT), set(P_SH4_DECAY, 0.2f);
                set(P_SD_TUNE, 0.5f), set(P_SH3_DECAY, 0.45f), set(P_SD_SEND, 0.35f);
                set(P_DLY_TIME, 0.62f), set(P_DLY_FDBK, 0.45f), set(P_REV_MIX, 0.3f);
                set(P_DRIVE, 0.5f), set(P_BS_FM, 0.75f), set(P_WR_CHAOS, 0.7f);
                proc.setLoop(CH_BD, loopOf({{0, 1.0f}, {1, 0.9f}, {2, 1.0f}, {2.75f, 0.7f}, {3, 0.9f}}));
                proc.setLoop(CH_SD, loopOf({{1, 0.95f}, {3, 0.9f}, {4.25f, 0.6f}}));
            }
            set(P_BS_CUTOFF, swell(t, 0.45f, 0.75f));
            break;
        case 13: set(P_HH_FM, swell(t, 0.5f, 0.9f)); set(P_BS_RES, swell(t, 0.55f, 0.85f)); break;
        case 14: set(P_SD_FM, swell(t, 0.5f, 0.95f)); set(P_BD_TUNE, swell(t, 0.3f, 0.42f)); break;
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

        /* ---- the hand: on its way to the next action, or doing it */
        bool down = false;
        for (size_t i = 0; i < ACTS.size(); ++i) {
            const Act &a = ACTS[i];
            if (actState[i] == 2)
                continue;
            if (beat < a.b0) {
                /* gliding there over the last beat before it (from where the hand was left) */
                if (beat >= a.b0 - 1.0) {
                    if (glideFromBeat < a.b0 - 1.0) {
                        glideFrom = hand;
                        glideFromBeat = beat;
                    }
                    float u = sstep(0.0f, 1.0f, (float)((beat - glideFromBeat) / juce::jmax(0.05, a.b0 - glideFromBeat)));
                    hand = glideFrom + (startOf(a) - glideFrom) * u;
                }
                break;
            }
            /* under way */
            const float u = (float)juce::jlimit(0.0, 1.0, (beat - a.b0) / (a.b1 - a.b0));
            const auto from = startOf(a);
            down = true;
            if (a.kind == A_TAP || a.kind == A_UNPLUG_ALL) {
                if (actState[i] == 0) {
                    if (a.kind == A_TAP) {
                        proc.hit(a.a, 0.95f);
                        proc.padFlash[a.a] = juce::Time::getMillisecondCounter() + 120;
                    } else
                        proc.clearCables();
                    actState[i] = 1;
                }
                hand = from;
            } else {
                juce::Point<float> to = a.kind == A_PATCH ? panel.jackCentre(false, a.b) : from + juce::Point<float>(70.0f, 150.0f);
                if (actState[i] == 0) {
                    if (auto *j = panel.jackAt(from))
                        panel.beginDrag(j, from);
                    actState[i] = 1;
                }
                /* the hand's path: an arc, as an arm swings */
                float e = sstep(0.0f, 1.0f, u);
                hand = from + (to - from) * e + juce::Point<float>(0.0f, -40.0f * std::sin(e * 3.14159f));
                panel.dragTo(hand);
            }
            if (beat >= a.b1) {
                if (a.kind == A_PATCH || a.kind == A_PULL)
                    panel.endDrag(hand);
                actState[i] = 2;
                glideFrom = hand;
                glideFromBeat = beat;
                down = false;
                continue;
            }
            break;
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
            drawCursor(g, hand, down);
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
        meters << "," << juce::String(hand.x, 1) << "," << juce::String(hand.y, 1) << "\n";
        if (f % 90 == 0)
            std::printf("frame %d / %d (bar %d)\n", f, frames, bar), std::fflush(stdout);
    }
    meters.flush();
    writeWav(out.getChildFile("audio.wav"), all);
    std::printf("%d frames, %.1f s\n", frames, frames / FPS);
    return 0;
}
