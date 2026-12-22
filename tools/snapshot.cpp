/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (PILSNER-23) */
/* A picture of the editor (a PNG), without a window: for checking the panel's drawing - and the plugin's basics on
 * the way: it plays, its state (knobs, cables, loops) is saved and loaded again, and nothing on the panel lies on top
 * of something else (the check lists every overlap; none: it passes).
 *   PilsnerShot out.png [scale] [preset] [panel: -1 classic; the new one in its colour: 0 dark green, 1 graphite, 2 mint, 3 white] [zoomed section, -1: none] */
#include "PluginProcessor.h"
#include "PluginEditor.h"

int main(int argc, char **argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    juce::String out = argc > 1 ? argv[1] : "shot.png";
    float scale = argc > 2 ? (float)std::atof(argv[2]) : 1.0f;
    int preset = argc > 3 ? std::atoi(argv[3]) : 2;
    int fails = 0;
    PilsnerProcessor proc;
    proc.setPlayConfigDetails(0, 2, 48000.0, 512);
    proc.prepareToPlay(48000.0, 512);
    proc.setCurrentProgram(preset);
    proc.setInternalPlay(true);
    juce::AudioBuffer<float> buf(2, 512);
    float peak = 0.0f;
    for (int b = 0; b < 400; b++) {
        juce::MidiBuffer m;
        if (b == 3)
            m.addEvent(juce::MidiMessage::noteOn(10, 36, (juce::uint8)120), 7);
        buf.clear();
        proc.processBlock(buf, m);
        peak = juce::jmax(peak, buf.getMagnitude(0, 512));
    }
    std::printf("processed: peak %.3f\n", peak);
    if (peak < 0.05f || peak > 1.0f)
        ++fails;
    {
        /* the state: cables and loops saved, loaded into a second plugin */
        PilsnerProcessor a;
        a.clearCables();
        a.addCable(pl::S_WR_G1, pl::D_TRIG3);
        a.addCable(pl::S_LFO, pl::D_FM2);
        a.clearLoop(1);
        a.param(pl::P_HH_MODE)->setValueNotifyingHost(1.0f);
        juce::MemoryBlock mb;
        a.getStateInformation(mb);
        PilsnerProcessor b;
        b.param(pl::P_HH_MODE)->setValueNotifyingHost(0.4f);
        b.setStateInformation(mb.getData(), (int)mb.getSize());
        auto p = b.patchCopy();
        bool ok = p.n == 2 && p.c[0].src == pl::S_WR_G1 && p.c[1].dst == pl::D_FM2 && b.loopCopy(1).n == 0 && b.loopCopy(0).n == a.loopCopy(0).n
                  && b.param(pl::P_HH_MODE)->getValue() > 0.99f;
        std::printf("state test: %s (%d bytes)\n", ok ? "passed" : "FAILED", (int)mb.getSize());
        fails += ok ? 0 : 1;
    }
    std::unique_ptr<juce::AudioProcessorEditor> ed(proc.createEditor());
    auto *pe = dynamic_cast<PilsnerEditor *>(ed.get());
    if (pe != nullptr) {
        const int want = argc > 4 && std::atoi(argv[4]) >= 0 ? GUI_NEW : GUI_CLASSIC, was = guichoice::last();
        pe->showGui(want == GUI_NEW ? GUI_CLASSIC : GUI_NEW);          /* (there and back: the change itself, tested) */
        pe->showGui(want);
        /* the toggle on the panel: a click on it (its message run here) shows the other one, the window in its shape */
        auto find = [](juce::Component &c, auto &&self) -> GuiSwitch * {
            if (auto *g = dynamic_cast<GuiSwitch *>(&c))
                return g;
            for (auto *k : c.getChildren())
                if (auto *g = self(*k, self))
                    return g;
            return nullptr;
        };
        bool ok = pe->guiShown() == want;
        for (int round = 0; round < 6 && ok; ++round) {
            const int before = pe->guiShown(), width = ed->getWidth();
            auto *sw = find(*ed, find);
            ok = sw != nullptr;
            if (!ok)
                break;
            const auto at = sw->getLocalBounds().getCentre().toFloat();
            const auto now = juce::Time::getCurrentTime();
            sw->mouseDown({juce::Desktop::getInstance().getMainMouseSource(), at, juce::ModifierKeys::leftButtonModifier, 0, 0, 0, 0, 0, sw, sw, now, at, now, 1, false});
            juce::MessageManager::getInstance()->runDispatchLoopUntil(60);
            const double shape = (double)ed->getWidth() / ed->getHeight(), due = 1600.0 / (pe->getPanel().units() + plui::Bar::H);
            ok = pe->guiShown() != before && guichoice::last() == pe->guiShown() && std::fabs(shape - due) < 0.01 && std::abs(ed->getWidth() - width) <= 2;
        }
        std::printf("panel toggle: %s\n", ok ? "passed" : "FAILED");
        fails += ok ? 0 : 1;
        guichoice::remember(was);
        ed->setSize((int)std::lround(plui::Panel::W * scale), (int)std::lround((pe->getPanel().units() + plui::Bar::H) * scale));
    }
    if (pe != nullptr) {
        auto ov = pe->getPanel().overlaps();
        for (auto &o : ov)
            std::printf("overlap: %s\n", o.toRawUTF8());
        std::printf("overlap check: %s (%d)\n", ov.empty() ? "passed" : "FAILED", (int)ov.size());
        fails += ov.empty() ? 0 : 1;
        pe->getPanel().poll();
    }
    juce::SharedResourcePointer<plui::Shared> shared;
    if (argc > 4 && std::atoi(argv[4]) >= 0)
        shared->skin = std::atoi(argv[4]);
    if (pe != nullptr && argc > 5 && std::atoi(argv[5]) >= 0) {
        pe->getZoom().zoomTo(std::atoi(argv[5]));   /* (without a window: at once) */
    }
    juce::Image img(juce::Image::RGB, ed->getWidth(), ed->getHeight(), true);
    {
        juce::Graphics g(img);
        ed->paintEntireComponent(g, true);
    }
    juce::File f = juce::File::getCurrentWorkingDirectory().getChildFile(out);
    f.deleteFile();
    juce::FileOutputStream os(f);
    juce::PNGImageFormat().writeImageToStream(img, os);
    std::printf("wrote %s (%d x %d)\n", out.toRawUTF8(), img.getWidth(), img.getHeight());
    return fails == 0 ? 0 : 1;
}
