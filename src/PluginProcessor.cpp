/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (PILSNER-23) */
#include <numeric>
#include "PluginProcessor.h"
#include "SwtdGesture.h"
#include "SwtdLink.h"
#include "PluginEditor.h"
#include "SwtdFolder.h"

using namespace pl;

namespace
{
juce::String textOf(int p, float v)
{
    char b[32];
    paramText(p, v, b, (int)sizeof b);
    return b;
}
} // namespace

/* ----------------------------------------------------------------------------- the state as text */
juce::String patchToString(const Patch &p)
{
    juce::StringArray a;
    for (int i = 0; i < p.n; ++i)
        a.add(juce::String(p.c[i].src) + ">" + juce::String(p.c[i].dst) + ":" + juce::String(p.c[i].colour));
    return a.joinIntoString(",");
}

Patch patchFromString(const juce::String &s)
{
    Patch p;
    juce::StringArray a;
    a.addTokens(s, ",", "");
    a.removeEmptyStrings();
    for (auto &t : a) {
        int src = t.upToFirstOccurrenceOf(">", false, false).getIntValue();
        int dst = t.fromFirstOccurrenceOf(">", false, false).upToFirstOccurrenceOf(":", false, false).getIntValue();
        int col = t.fromFirstOccurrenceOf(":", false, false).getIntValue();
        p.add(src, dst, juce::jlimit(0, 7, col));
    }
    return p;
}

juce::String loopToString(const Loop &l)
{
    juce::StringArray a;
    for (int i = 0; i < l.n; ++i)
        a.add(juce::String(l.pos[i], 4) + "@" + juce::String(l.vel[i], 3));
    return a.joinIntoString(",");
}

Loop loopFromString(const juce::String &s)
{
    Loop l;
    juce::StringArray a;
    a.addTokens(s, ",", "");
    a.removeEmptyStrings();
    for (auto &t : a) {
        float p = t.upToFirstOccurrenceOf("@", false, false).getFloatValue();
        float v = t.fromFirstOccurrenceOf("@", false, false).getFloatValue();
        if (p >= 0.0f && p < 16.0f)
            l.add(p, juce::jlimit(0.05f, 1.0f, v));
    }
    return l;
}

/* ----------------------------------------------------------------------------- the parameters */
juce::AudioProcessorValueTreeState::ParameterLayout PilsnerProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    for (int p = 0; p < NPARAM; ++p) {
        const ParamDef &d = PARAMS[p];
        juce::ParameterID id{d.id, 1};
        switch (d.kind) {
        case K_ONOFF:
            layout.add(std::make_unique<juce::AudioParameterBool>(id, d.name, d.def >= 0.5f));
            break;
        case K_CHOICE:
        case K_LEN: {
            juce::StringArray c;
            for (int i = 0; i < d.steps; ++i)
                c.add(d.kind == K_LEN ? juce::String(d.choices[i]) + " beats" : juce::String(d.choices[i]));
            layout.add(std::make_unique<juce::AudioParameterChoice>(id, d.name, c, stepOf(p, d.def)));
            break;
        }
        default:
            layout.add(std::make_unique<juce::AudioParameterFloat>(id, d.name, juce::NormalisableRange<float>(0.0f, 1.0f), d.def,
                juce::AudioParameterFloatAttributes().withStringFromValueFunction([p](float v, int) { return textOf(p, v); })));
            break;
        }
    }
    return layout;
}

PilsnerProcessor::PilsnerProcessor()
    : AudioProcessor(buses()),
      apvts(*this, nullptr, "PILSNER23", createLayout()), engine(std::make_unique<Engine>())
{
    for (int p = 0; p < NPARAM; ++p)
        params[p] = apvts.getParameter(PARAMS[p].id);
    params[P_TEMPO]->addListener(&tempoTouch);
    for (int c = 0; c < NCH; ++c) {
        rec[c].store(false);
        envNow[c].store(0.0f);
        loopPhase[c].store(-1.0f);
        padFlash[c].store(0);
    }
    for (auto &s : srcNow)
        s.store(0.0f);
    engine->prepare(48000.0f);
    loadUserPresets();
    /* the first preset: its cables and loops (its knobs are the parameters' defaults' starting point) */
    const Preset &f = factoryPresets()[0];
    std::vector<float> v((size_t)NPARAM);
    presetValues(f, v.data());
    Patch p;
    for (auto &c : f.cables)
        p.add(c[0], c[1], c[2]);
    Loop l[NCH];
    for (int c = 0; c < NCH && c < (int)f.loops.size(); ++c)
        for (auto &h : f.loops[(size_t)c])
            l[c].add(h.first, h.second);
    applyPreset(v, p, l);
    presetLoaded = v;
}

/* ----------------------------------------------------------------------------- the presets */
int PilsnerProcessor::numFactory() const { return (int)factoryPresets().size(); }
int PilsnerProcessor::getNumPrograms() { return numFactory() + (int)userPresets.size(); }

std::vector<float> PilsnerProcessor::valuesOf(int index) const
{
    std::vector<float> v((size_t)NPARAM);
    if (index < numFactory())
        presetValues(factoryPresets()[(size_t)juce::jmax(0, index)], v.data());
    else
        v = userPresets[(size_t)(index - numFactory())].v;
    v.resize((size_t)NPARAM, 0.0f);
    return v;
}

void PilsnerProcessor::applyPreset(const std::vector<float> &v, const Patch &p, const Loop *loops)
{
    for (int i = 0; i < NPARAM; ++i)
        if (params[i] != nullptr && std::fabs(params[i]->getValue() - v[(size_t)i]) > 1e-6f)
            params[i]->setValueNotifyingHost(v[(size_t)i]);
    const juce::SpinLock::ScopedLockType l(lock);
    patchUi = p;
    patchVersion.fetch_add(1);
    for (int c = 0; c < NCH; ++c)
        engine->loops[c] = loops[c];
}

PilsnerProcessor::Kept PilsnerProcessor::keep() const
{
    const juce::SpinLock::ScopedLockType l(lock);
    Kept k;
    k.patch = patchUi;
    k.colour = nextColour;
    for (int c = 0; c < NCH; ++c)
        k.loops[c] = engine->loops[c];
    return k;
}

void PilsnerProcessor::putBack(const Kept &k)
{
    const juce::SpinLock::ScopedLockType l(lock);
    patchUi = k.patch;
    nextColour = k.colour;
    patchVersion.fetch_add(1);
    for (int c = 0; c < NCH; ++c)
        engine->loops[c] = k.loops[c];
}

void PilsnerProcessor::beforePatch(const char *what)
{
    history.before(what, what, [this]() -> swtd::History::Restore {
        return [this, k = std::make_shared<Kept>(keep())] { putBack(*k); };
    });
}

void PilsnerProcessor::beforePreset()
{
    history.before("preset", "PRESET", [this]() -> swtd::History::Restore {
        std::vector<float> v;
        for (auto *p : params)
            v.push_back(p->getValue());
        return [this, v, k = std::make_shared<Kept>(keep()), was = currentPreset.load(), base = presetLoaded] {
            currentPreset = was;
            presetLoaded = base;
            for (int i = 0; i < NPARAM; ++i)
                if (i != P_TEMPO && params[i]->getValue() != v[(size_t)i]) {
                    swtd::gestureBegin(params[i]);
                    params[i]->setValueNotifyingHost(v[(size_t)i]);
                    swtd::gestureEnd(params[i]);
                }
            putBack(*k);
        };
    });
}

void PilsnerProcessor::setRec(int ch, bool on)
{
    if (on && !rec[ch].load()) {
        history.close();
        beforePatch("RECORDING");
        history.close();
    }
    rec[ch] = on;
}

void PilsnerProcessor::setCurrentProgram(int index)
{
    if (index < 0 || index >= getNumPrograms())
        return;
    if (juce::MessageManager::existsAndIsCurrentThread())
        beforePreset();
    currentPreset = index;
    auto v = valuesOf(index);
    /* (the tempo stays as it is: a preset is a sound, the song's tempo is the song's) */
    if (params[P_TEMPO] != nullptr)
        v[(size_t)P_TEMPO] = params[P_TEMPO]->getValue();
    Patch p;
    Loop l[NCH];
    if (index < numFactory()) {
        const Preset &f = factoryPresets()[(size_t)index];
        for (auto &c : f.cables)
            p.add(c[0], c[1], c[2]);
        for (int c = 0; c < NCH && c < (int)f.loops.size(); ++c)
            for (auto &h : f.loops[(size_t)c])
                l[c].add(h.first, h.second);
    } else {
        const UserPreset &u = userPresets[(size_t)(index - numFactory())];
        p = u.patch;
        for (int c = 0; c < NCH; ++c)
            l[c] = u.loops[c];
    }
    applyPreset(v, p, l);
    presetLoaded = v;
}

const juce::String PilsnerProcessor::getProgramName(int index)
{
    if (index >= 0 && index < numFactory())
        return factoryPresets()[(size_t)index].name;
    if (index >= numFactory() && index - numFactory() < (int)userPresets.size())
        return userPresets[(size_t)(index - numFactory())].name;
    return {};
}

bool PilsnerProcessor::presetEdited()
{
    if ((int)presetLoaded.size() != NPARAM)
        return false;
    for (int p = 0; p < NPARAM; ++p)
        if (p != P_TEMPO && std::fabs(params[p]->getValue() - presetLoaded[(size_t)p]) > 0.002f)
            return true;
    return false;
}

juce::File PilsnerProcessor::presetFolder()
{
    return swtd::folder::of("PILSNER-23").getChildFile("Presets");
}

void PilsnerProcessor::loadUserPresets()
{
    userPresets.clear();
    auto files = presetFolder().findChildFiles(juce::File::findFiles, false, "*.pilsner");
    files.sort();
    for (auto &f : files) {
        std::unique_ptr<juce::XmlElement> x(juce::XmlDocument::parse(f));
        if (!x || !x->hasTagName("PILSNER23_PRESET"))
            continue;
        UserPreset u;
        u.name = x->getStringAttribute("name", f.getFileNameWithoutExtension());
        u.v.resize((size_t)NPARAM);
        for (int p = 0; p < NPARAM; ++p)
            u.v[(size_t)p] = (float)juce::jlimit(0.0, 1.0, x->getDoubleAttribute(PARAMS[p].id, PARAMS[p].def));
        u.patch = patchFromString(x->getStringAttribute("cables"));
        for (int c = 0; c < NCH; ++c)
            u.loops[c] = loopFromString(x->getStringAttribute("loop" + juce::String(c + 1)));
        userPresets.push_back(std::move(u));
    }
}

int PilsnerProcessor::savePreset(const juce::String &name)
{
    auto n = name.trim().isEmpty() ? juce::String("MY PRESET") : name.trim().substring(0, 24);
    juce::XmlElement x("PILSNER23_PRESET");
    x.setAttribute("name", n);
    for (int p = 0; p < NPARAM; ++p)
        x.setAttribute(PARAMS[p].id, (double)params[p]->getValue());
    x.setAttribute("cables", patchToString(patchCopy()));
    for (int c = 0; c < NCH; ++c)
        x.setAttribute("loop" + juce::String(c + 1), loopToString(loopCopy(c)));
    auto dir = presetFolder();
    if (!dir.createDirectory())
        return -1;
    auto f = dir.getChildFile(juce::File::createLegalFileName(n) + ".pilsner");
    if (!x.writeTo(f))
        return -1;
    loadUserPresets();
    for (int i = 0; i < (int)userPresets.size(); ++i)
        if (userPresets[(size_t)i].name == n) {
            currentPreset = numFactory() + i;
            presetLoaded = userPresets[(size_t)i].v;
            updateHostDisplay(ChangeDetails().withProgramChanged(true));
            return numFactory() + i;
        }
    return -1;
}

/* ----------------------------------------------------------------------------- the patch, the loops */
Patch PilsnerProcessor::patchCopy() const
{
    const juce::SpinLock::ScopedLockType l(lock);
    return patchUi;
}

bool PilsnerProcessor::addCable(int src, int dst, int colour)
{
    beforePatch("CABLES");
    const juce::SpinLock::ScopedLockType l(lock);
    if (!patchUi.add(src, dst, colour >= 0 ? colour % 8 : nextColour))
        return false;
    if (colour < 0 || colour == nextColour)
        nextColour = (nextColour + 1) % 8;
    patchVersion.fetch_add(1);
    return true;
}

void PilsnerProcessor::removeCable(int index)
{
    beforePatch("CABLES");
    const juce::SpinLock::ScopedLockType l(lock);
    patchUi.removeAt(index);
    patchVersion.fetch_add(1);
}

void PilsnerProcessor::clearCables()
{
    beforePatch("CABLES");
    const juce::SpinLock::ScopedLockType l(lock);
    patchUi.clear();
    patchVersion.fetch_add(1);
}

Loop PilsnerProcessor::loopCopy(int ch) const
{
    const juce::SpinLock::ScopedLockType l(lock);
    return engine->loops[juce::jlimit(0, NCH - 1, ch)];
}

void PilsnerProcessor::clearLoop(int ch)
{
    beforePatch("CLEAR");
    const juce::SpinLock::ScopedLockType l(lock);
    engine->loops[juce::jlimit(0, NCH - 1, ch)].clear();
}

void PilsnerProcessor::setLoop(int ch, const Loop &lp)
{
    beforePatch("LOOP");
    const juce::SpinLock::ScopedLockType l(lock);
    engine->loops[juce::jlimit(0, NCH - 1, ch)] = lp;
}

void PilsnerProcessor::hit(int ch, float vel)
{
    int a, n, b, m;
    hitFifo.prepareToWrite(1, a, n, b, m);
    if (n > 0) {
        hits[(size_t)a] = {ch, vel};
        hitFifo.finishedWrite(1);
    }
}

/* ----------------------------------------------------------------------------- the audio */
/* the main output and, switched off until the host turns them on, a stereo output for each channel */
juce::AudioProcessor::BusesProperties PilsnerProcessor::buses()
{
    auto b = BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true);
    for (int c = 0; c < NCH; ++c)
        b = b.withOutput(juce::String(CH_NAME[c]) + " Out", juce::AudioChannelSet::stereo(), false);
    return b;
}

bool PilsnerProcessor::isBusesLayoutSupported(const BusesLayout &layouts) const
{
    auto o = layouts.getMainOutputChannelSet();
    if (o != juce::AudioChannelSet::stereo() && o != juce::AudioChannelSet::mono())
        return false;
    for (int b = 1; b < layouts.outputBuses.size(); ++b) {
        auto s = layouts.getChannelSet(false, b);
        if (!s.isDisabled() && s != juce::AudioChannelSet::stereo() && s != juce::AudioChannelSet::mono())
            return false;
    }
    return true;
}

void PilsnerProcessor::prepareToPlay(double sampleRate, int)
{
    heldMidi.kept.ensureSize(4096);
    heldMidi.kept.clear();
    heldMidi.samples = 0;
    const juce::SpinLock::ScopedLockType l(lock);
    Loop stay[NCH];
    for (int c = 0; c < NCH; ++c)
        stay[c] = engine->loops[c];
    engine->prepare((float)sampleRate);
    for (int c = 0; c < NCH; ++c)
        engine->loops[c] = stay[c];
    patchVersionEngine = 0;
    internalPpq = 0.0;
}

/* SWTD Link, for a host that leads: the loops on a grid of sixteenths, and the host's own variations of them */
static int linkRound(juce::RangedAudioParameter *const *params, int *len)
{
    int all = 16;
    for (int c = 0; c < NCH; ++c) {
        len[c] = (int)std::lround(LEN_BEATS[stepOf(P_LP1_LEN + c, params[P_LP1_LEN + c]->getValue())] * 4.0f);
        if (all > 0)
            all = swtd::leadRound(all, len[c]);
    }
    return all;
}

void PilsnerProcessor::writeLink(juce::XmlElement &xml) const
{
    int len[NCH];
    const int all = linkRound(params, len);
    if (all == 0) { swtd::link::whole(xml, false); return; }      /* (loops of 5 and 7 beats: never round in 4 bars, they play themselves) */
    std::vector<swtd::link::Pattern> ps;
    for (int s = 0; s < Engine::NSET; ++s) {
        swtd::link::Pattern q;
        q.n = s; q.length = all;
        q.name = s == 0 ? juce::String("LOOPS") : "LOOPS " + juce::String(s + 1);
        bool any = s == 0;
        for (int c = 0; c < NCH; ++c) {
            Loop l;
            { const juce::SpinLock::ScopedLockType lk(lock); l = engine->loopOf(s, c); }
            swtd::link::Row w;
            w.note = noteOf(c);
            for (int k = 0; k < all; ++k) {
                w.steps.push_back(loopVel(l, k % len[c], len[c]));
                w.chance.push_back(100);
                any = any || w.steps.back() > 0;
            }
            q.rows.push_back(w);
        }
        if (any) ps.push_back(q);
    }
    swtd::link::whole(xml, true, ps);
}

/* SWTD Link: a channel's loop as the host has it now, or a set of loops copied (audio thread, under the lock). What did not
   change keeps its own timing; where the grid shows a short loop several times, the place that changed counts */
bool PilsnerProcessor::hostMessage(const juce::MidiMessage &m)
{
    int set = 0, note = 0, n = 0, len[NCH];
    juce::uint8 vel[64], prob[64];
    const int kind = swtd::link::readHost(m, set, note, n, vel, prob, 64);
    if (kind == 0)
        return false;
    if (kind == 3) {
        for (int c = 0; c < NCH; ++c)
            engine->loopOf(note, c) = engine->loopOf(set, c);
        return true;
    }
    linkRound(params, len);
    for (int c = 0; c < NCH; ++c) {
        if (noteOf(c) != note)
            continue;
        Loop &l = engine->loopOf(set, c);
        const Loop was = l;
        for (int i = 0; i < n; ++i) {
            const int k = i % len[c], old = loopVel(was, k, len[c]);
            if (old == vel[i])
                continue;
            if (vel[i] == 0) {
                Loop left;
                for (int e = 0; e < l.n; ++e)
                    if (l.pos[e] * 4.0f >= (float)len[c] || loopStep(l.pos[e], len[c]) != k) {
                        left.pos[left.n] = l.pos[e];
                        left.vel[left.n++] = l.vel[e];
                    }
                l = left;
            } else if (old > 0) {
                for (int e = 0; e < l.n; ++e)
                    if (l.pos[e] * 4.0f < (float)len[c] && loopStep(l.pos[e], len[c]) == k)
                        l.vel[e] = juce::jlimit(0.01f, 1.0f, was.n > e ? was.vel[e] * (float)vel[i] / (float)old : (float)vel[i] / 127.0f);
            } else
                l.add((float)k * 0.25f, (float)vel[i] / 127.0f);
        }
    }
    return true;
}

void PilsnerProcessor::handleMidi(const juce::MidiMessage &m, double beats)
{
    if (m.isSysEx()) {
        hostMessage(m);
        return;
    }
    if (engine->led && m.isNoteOn())
        for (int c = 0; c < NCH; ++c)
            if (m.getNoteNumber() == noteOf(c) && engine->hostHit(c, m.getChannel() - 1, beats, parNow))
                return;
    if (!m.isNoteOn())
        return;
    for (int c = 0; c < NCH; ++c)
        if (m.getNoteNumber() == noteOf(c)) {
            engine->hit(c, (float)m.getVelocity() / 127.0f);
            padFlash[c] = juce::Time::getMillisecondCounter() + 90;
        }
}

void PilsnerProcessor::processBlock(juce::AudioBuffer<float> &buffer, juce::MidiBuffer &midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    Engine &e = *engine;
    for (int p = 0; p < NPARAM; ++p)
        e.setParam(p, parNow[p] = params[p]->getValue());

    /* the clock: the host's while it plays; else the panel's own (the host's tempo if it has one) */
    Transport t;
    double bpm = bpmOf(params[P_TEMPO]->getValue());
    bool hostPlay = false;
    double hostPpq = 0.0;
    if (auto *ph = getPlayHead())
        if (auto pos = ph->getPosition()) {
            hostPlay = pos->getIsPlaying();
            if (auto b = pos->getBpm())   /* playing with the host: always its tempo; else ours, once it was tapped or turned */
                if (wrapperType != wrapperType_Standalone && (hostPlay || !ownTempo.load()))
                    bpm = *b;
            if (auto q = pos->getPpqPosition())
                hostPpq = *q;
        }
    if (wrapperType == wrapperType_Standalone)
        hostPlay = false;
    e.led = beat.load() && hostPlay;             /* (linked and the DAW stands: RUN plays the loops, to try things) */
    if (dawMode.load()) {                        /* (DAW: the loops quiet, the notes play the channels) */
        hostPlay = false;
        internalPlay.store(false);
    }
    if (hostPlay) {
        t.playing = true;
        t.ppq = hostPpq;
        internalPlay.store(false);
    } else if (internalPlay.load()) {
        if (!engineWasInternal)
            internalPpq = 0.0;
        t.playing = true;
        t.ppq = internalPpq;
    }
    engineWasInternal = !hostPlay && internalPlay.load();
    t.bpm = juce::jlimit(20.0, 400.0, bpm);
    hostPlaying.store(hostPlay);
    bpmNow.store((float)t.bpm);

    auto mainOut = getBusBuffer(buffer, false, 0);
    float *L = mainOut.getWritePointer(0);
    float *R = mainOut.getNumChannels() > 1 ? mainOut.getWritePointer(1) : nullptr;
    /* OUTS: MIX - every channel in the main mix, the own outputs silent (a host that sums them, like Logic's
       collapsed multi-output channel, would play them twice); SPLIT - a channel whose output is on goes there only */
    for (int c = 0; c < NCH; ++c) {
        e.sep[c] = nullptr;
        if (c + 1 < getBusCount(false) && getBus(false, c + 1)->isEnabled()) {
            auto o = getBusBuffer(buffer, false, c + 1);
            if (o.getNumChannels() > 0) {
                o.clear();
                if (splitOuts.load()) e.sep[c] = o.getWritePointer(0);
            }
        }
    }
    e.sepOnly = splitOuts.load();
    e.sepAt = 0;
    const double spb = t.bpm / 60.0 / getSampleRate();
    const juce::SpinLock::ScopedTryLockType lk(lock);
    if (!lk.isLocked()) {
        /* the panel is changing the patch this instant: this block plays on, its notes come with the next one */
        heldMidi.keep(midi, n, t.ppq);
        e.process(L, R, n, t);
    } else {
        if (patchVersionEngine != patchVersion.load()) {
            patchVersionEngine = patchVersion.load();
            e.setPatch(patchUi);
        }
        auto cm = clearMask.exchange(0);
        for (int c = 0; c < NCH; ++c) {
            if (cm & (1u << c))
                e.loops[c].clear();
            e.rec[c] = rec[c].load();
        }
        {
            int a, cnt, b, m2;
            hitFifo.prepareToRead(hitFifo.getNumReady(), a, cnt, b, m2);
            for (int i = 0; i < cnt; ++i)
                e.hit(hits[(size_t)(a + i)].ch, hits[(size_t)(a + i)].vel);
            for (int i = 0; i < m2; ++i)
                e.hit(hits[(size_t)(b + i)].ch, hits[(size_t)(b + i)].vel);
            hitFifo.finishedRead(cnt + m2);
        }
        heldMidi.give(spb, [this](const juce::MidiMessage &m, double beats) { handleMidi(m, beats); });
        int at = 0;
        for (const auto meta : midi) {
            int pos = juce::jlimit(0, n, meta.samplePosition);
            if (pos > at) {
                Transport seg = t;
                seg.ppq = t.ppq + at * spb;
                e.sepAt = at;
                e.process(L + at, R ? R + at : nullptr, pos - at, seg);
                at = pos;
            }
            handleMidi(meta.getMessage(), t.ppq + at * spb);
        }
        if (at < n) {
            Transport seg = t;
            seg.ppq = t.ppq + at * spb;
            e.sepAt = at;
            e.process(L + at, R ? R + at : nullptr, n - at, seg);
        }
    }
    if (t.playing && !hostPlay)
        internalPpq += n * spb;
    /* a channel's own output: its sound on both sides (the outputs not in use stay silent: cleared above) */
    for (int c = 0; c < NCH; ++c)
        if (e.sep[c] != nullptr) {
            auto o = getBusBuffer(buffer, false, c + 1);
            for (int k = 1; k < o.getNumChannels(); ++k)
                o.copyFrom(k, 0, o, 0, 0, n);
        }
    for (int c = 0; c < NCH; ++c) {
        envNow[c].store(e.envNow[c].load());
        loopPhase[c].store(e.loopPhase[c].load());
    }
    for (int s = 0; s < NSRC; ++s)
        srcNow[s].store(e.srcNow[s].load());
}

/* ----------------------------------------------------------------------------- the project's state */
void PilsnerProcessor::getStateInformation(juce::MemoryBlock &destData)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    xml->setAttribute("cables", patchToString(patchCopy()));
    for (int c = 0; c < NCH; ++c)
        xml->setAttribute("loop" + juce::String(c + 1), loopToString(loopCopy(c)));
    for (int s = 1; s < Engine::NSET; ++s)          /* (D4WN's variations of the loops) */
        for (int c = 0; c < NCH; ++c) {
            Loop l;
            { const juce::SpinLock::ScopedLockType lk(lock); l = engine->loopOf(s, c); }
            if (l.n > 0)
                xml->setAttribute("set" + juce::String(s) + "loop" + juce::String(c + 1), loopToString(l));
        }
    xml->setAttribute("preset", currentPreset.load());
    xml->setAttribute("outs", splitOuts.load() ? "SPLIT" : "MIX");
    xml->setAttribute("midimap", gmMap.load() ? "GM" : "OLD");
    xml->setAttribute("mode", beat.load() ? "BEAT" : dawMode.load() ? "DAW" : "DAWLESS");
    xml->setAttribute("uiScale", (double)uiScale.load());
    xml->setAttribute("ownTempo", ownTempo.load());
    xml->setAttribute("uiScaleSet", uiScaleSet.load());
    {                                            /* SWTD Link: D4WN reads the voices and their knobs from here */
        static const char *const words[] = {"bd sh1","bs sh2","sd sh3","hh sh4"};
        std::vector<swtd::link::Voice> vs;
        for (int i = 0; i < NCH; ++i) {
            swtd::link::Voice v;
            v.name = CH_NAME[i];
            v.note = noteOf(i);
            v.params = swtd::link::knobs(*this, juce::StringArray::fromTokens(words[i], " ", ""));
            vs.push_back(v);
        }
        swtd::link::write(*xml, vs, "mode", "BEAT");
        writeLink(*xml);
    }
    copyXmlToBinary(*xml, destData);
}

void PilsnerProcessor::setStateInformation(const void *data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml(getXmlFromBinary(data, sizeInBytes));
    if (!xml || !xml->hasTagName(apvts.state.getType()))
        return;
    Patch p = patchFromString(xml->getStringAttribute("cables"));
    Loop l[NCH];
    for (int c = 0; c < NCH; ++c)
        l[c] = loopFromString(xml->getStringAttribute("loop" + juce::String(c + 1)));
    splitOuts = xml->getStringAttribute("outs", "MIX") == "SPLIT";
    gmMap = xml->getStringAttribute("midimap", "OLD") == "GM";   /* (a project from before keeps the old map) */
    dawMode = xml->getStringAttribute("mode", "DAWLESS") == "DAW";
    beat = xml->getStringAttribute("mode") == "BEAT";
    if (juce::MessageManager::existsAndIsCurrentThread())
        history.clear();
    for (int s = 1; s < Engine::NSET; ++s)
        for (int c = 0; c < NCH; ++c) {
            const auto name = "set" + juce::String(s) + "loop" + juce::String(c + 1);
            const Loop lp = loopFromString(xml->getStringAttribute(name));
            xml->removeAttribute(name);
            const juce::SpinLock::ScopedLockType lk(lock);
            engine->loopOf(s, c) = lp;
        }
    for (const char *a : {"cables", "loop1", "loop2", "loop3", "loop4", "outs", "midimap", "mode"})
        xml->removeAttribute(a);
    ownTempo = xml->getBoolAttribute("ownTempo", false);
    xml->removeAttribute("ownTempo");
    if (xml->hasAttribute("uiScale")) {
        uiScale = (float)xml->getDoubleAttribute("uiScale", 0.7);
        uiScaleSet = xml->getBoolAttribute("uiScaleSet", false);
    }
    xml->removeAttribute("uiScale");
    xml->removeAttribute("uiScaleSet");
    int pr = xml->getIntAttribute("preset", 0);
    xml->removeAttribute("preset");
    apvts.replaceState(juce::ValueTree::fromXml(*xml));
    /* every parameter set to the value the project saved (also a switch the host had left between its positions) */
    for (int i = 0; i < NPARAM; ++i) {
        auto node = apvts.state.getChildWithProperty("id", juce::String(PARAMS[i].id));
        if (node.isValid() && node.hasProperty("value")) {
            float v = params[i]->convertTo0to1((float)(double)node.getProperty("value"));
            if (std::fabs(params[i]->getValue() - v) > 1e-6f)
                params[i]->setValueNotifyingHost(v);
        }
    }
    {
        const juce::SpinLock::ScopedLockType lk(lock);
        patchUi = p;
        patchVersion.fetch_add(1);
        for (int c = 0; c < NCH; ++c)
            engine->loops[c] = l[c];
    }
    currentPreset = juce::jlimit(0, juce::jmax(0, getNumPrograms() - 1), pr);
    presetLoaded = valuesOf(currentPreset.load());
    presetLoaded[(size_t)P_TEMPO] = params[P_TEMPO]->getValue();
}

/* ---------------------------------------------------------------------------------------- the stems --- */
swtd::stems::Job PilsnerProcessor::stemJob()
{
    swtd::stems::Job j;
    j.product = "PILSNER-23";
    j.bpm = bpmNow.load();
    /* the loops drift against each other: until they all meet again, at most 32 bars */
    int all = 1, longest = 1;
    for (int c = 0; c < NCH; ++c) {
        const int i = P_LP1_LEN + c, n = (int)std::lround(LEN_BEATS[juce::jlimit(0, NLEN - 1, (int)std::lround(params[i]->getValue() * (NLEN - 1)))]);
        longest = juce::jmax(longest, n);
        all = all / std::gcd(all, n) * n;
    }
    j.beats = all > 128 ? longest : all;
    j.name = getProgramName(getCurrentProgram());
    return j;
}

void PilsnerProcessor::stemSetup(juce::AudioProcessor &copy, bool split)
{
    auto &c = static_cast<PilsnerProcessor &>(copy);
    c.beat = false;
    c.dawMode = false;
    c.splitOuts = split;
}

juce::AudioProcessor *JUCE_CALLTYPE createPluginFilter() { return new PilsnerProcessor(); }
