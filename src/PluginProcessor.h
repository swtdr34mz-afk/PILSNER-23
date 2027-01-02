/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (PILSNER-23) */
/* PILSNER-23 as a plugin (VST3, AU on the Mac, LV2 on Linux) and a standalone app: the engine (dsp/Engine.h), its
 * parameters for the host (automation, saved with the project), and - saved with the project too - the cables in the
 * patch field and what the four loopers hold. MIDI in: notes 36..39 play BD, BASS, SNARE, HATS (and, with the
 * channel's REC on, go into its looper). The loopers run on the host's transport; with the host stopped (and in the
 * standalone app) on the panel's own clock, started and stopped with RUN. */
#pragma once
#include <memory>
#include <juce_audio_utils/juce_audio_utils.h>
#include <atomic>
#include "Engine.h"
#include "SwtdLink.h"
#include "../common/SwtdUndo.h"
#include "../common/SwtdStems.h"

class PilsnerProcessor : public juce::AudioProcessor, public swtd::stems::Host
{
public:
    /* STEMS: every track as its own WAV, and the mix (common/SwtdStems.h) */
    swtd::stems::Job stemJob() override;
    void stemSetup(juce::AudioProcessor &copy, bool split) override;
    std::shared_ptr<void> uiKeep;   /* (the editor's drawn parts, see createEditor) */
private:
public:
    PilsnerProcessor();
    ~PilsnerProcessor() override = default;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout &layouts) const override;
    void processBlock(juce::AudioBuffer<float> &, juce::MidiBuffer &) override;

    juce::AudioProcessorEditor *createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "PILSNER-23"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 6.0; }

    /* the presets (the DAW's programs): the factory ones, then the user's own (Documents/PILSNER-23/Presets).
     * A preset is the whole machine: the knobs, the cables and the loops. */
    int getNumPrograms() override;
    int getCurrentProgram() override { return currentPreset.load(); }
    void setCurrentProgram(int index) override;
    const juce::String getProgramName(int index) override;
    void changeProgramName(int, const juce::String &) override {}
    static juce::File presetFolder();
    void loadUserPresets();
    int savePreset(const juce::String &name);
    bool presetEdited();
    int numFactory() const;
    juce::String userPresetName(int i) const { return i >= 0 && i < (int)userPresets.size() ? userPresets[(size_t)i].name : juce::String(); }
    int numUser() const { return (int)userPresets.size(); }

    void getStateInformation(juce::MemoryBlock &destData) override;
    void setStateInformation(const void *data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;
    juce::RangedAudioParameter *param(int p) const { return params[p]; }

    /* the patch field: the panel's copy, the engine gets it at the next block */
    pl::Patch patchCopy() const;
    bool addCable(int src, int dst, int colour = -1);   /* (-1: the next colour) */
    int upcomingColour() const { return nextColour; }
    void removeCable(int index);
    void clearCables();
    /* the loopers */
    pl::Loop loopCopy(int ch) const;
    void clearLoop(int ch);
    void setLoop(int ch, const pl::Loop &l);
    std::atomic<bool> rec[pl::NCH];
    void hit(int ch, float vel);              /* a pad */

    void setInternalPlay(bool on) { internalPlay.store(on); }
    bool internalPlaying() const { return internalPlay.load(); }
    std::atomic<bool> hostPlaying{false};
    /* the drum update: OUTS (MIX: every channel in the main mix, the own outputs silent; SPLIT: a channel with its
       own output only there), the MIDI map (GM, or the old 36..39), DAWLESS (the loops play) or DAW (they stay quiet,
       the DAW plays the channels by notes) */
    std::atomic<bool> splitOuts{false}, gmMap{true}, dawMode{false};
    std::atomic<bool> beat{false};           /* D4WN's BEAT leads: it says when, this machine adds loudness and timing (SWTD Link) */

    /* UNDO | REDO: every change of the loops, the cables or the preset (message thread) */
    swtd::History history;
    void beforePatch(const char *what);      /* the loops and the cables */
    void beforePreset();                     /* those and the knobs */
    void setRec(int ch, bool on);
    juce::uint32 firedNum(int c) const { return engine->fired[c].load(); }
    int noteOf(int c) const { return gmMap.load() ? pl::CH_GM[c] : pl::CH_NOTE[c]; }
    static BusesProperties buses();

    /* the panel's state (kept while it is closed) */
    std::atomic<float> uiScale{0.7f};
    std::atomic<bool> uiScaleSet{false};
    /* what the panel shows */
    std::atomic<float> envNow[pl::NCH], loopPhase[pl::NCH], srcNow[pl::NSRC];
    std::atomic<float> bpmNow{120.0f};
    std::atomic<juce::uint32> padFlash[pl::NCH];

private:
    std::unique_ptr<pl::Engine> engine;
    juce::RangedAudioParameter *params[pl::NPARAM] = {};
    std::atomic<int> currentPreset{0};
    std::vector<float> presetLoaded;
    std::atomic<bool> internalPlay{false};
    /* its own tempo while the DAW stands still, once the panel's TEMPO or TAP was used (only the panel opens a gesture) */
    std::atomic<bool> ownTempo{false};
    struct TempoTouch : juce::AudioProcessorParameter::Listener {
        std::atomic<bool> &own;
        explicit TempoTouch(std::atomic<bool> &o) : own(o) {}
        void parameterValueChanged(int, float) override {}
        void parameterGestureChanged(int, bool on) override { if (on) own.store(true); }
    } tempoTouch{ownTempo};
    double internalPpq = 0.0;
    bool engineWasInternal = false;

    struct UserPreset {
        juce::String name;
        std::vector<float> v;
        pl::Patch patch;
        pl::Loop loops[pl::NCH];
    };
    std::vector<UserPreset> userPresets;

    mutable juce::SpinLock lock;      /* the patch, the loops: the panel and the audio thread */
    pl::Patch patchUi;
    std::atomic<int> patchVersion{1};
    int patchVersionEngine = 0;
    int nextColour = 0;
    swtd::link::LateMidi heldMidi;    /* (notes of a block in which the panel held the lock: played in the next) */
    std::atomic<juce::uint32> clearMask{0};

    struct PadHit {
        int ch;
        float vel;
    };
    juce::AbstractFifo hitFifo{64};
    std::array<PadHit, 64> hits;

    void handleMidi(const juce::MidiMessage &m, double beats);
    bool hostMessage(const juce::MidiMessage &m);
    void writeLink(juce::XmlElement &xml) const;
    float parNow[pl::NPARAM] = {};
    struct Kept { pl::Patch patch; pl::Loop loops[pl::NCH]; int colour; };
    Kept keep() const;
    void putBack(const Kept &k);
    void applyPreset(const std::vector<float> &v, const pl::Patch &p, const pl::Loop *loops);
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    std::vector<float> valuesOf(int index) const;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PilsnerProcessor)
};

/* the patch and the loops into text and back (the project's state, the preset files) */
juce::String patchToString(const pl::Patch &p);
pl::Patch patchFromString(const juce::String &s);
juce::String loopToString(const pl::Loop &l);
pl::Loop loopFromString(const juce::String &s);
