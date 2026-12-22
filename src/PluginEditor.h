/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (PILSNER-23) */
/* The window: the bar on top (the preset: back / next, its name - a click lists them all -, SAVE, the size A- / A+) and
 * the panel (ui/Panel.h) under it, scaled to the window's width; the window keeps its shape. Its size is kept with the
 * project, and a new instance opens at the size last used. The section zoom: a click on a section's name (a magnifier
 * shows under the mouse) brings it up as large as the window allows, sharp and playable; the X, ESC or a click beside
 * it goes back. */
#pragma once
#include "TipsText.h"
#include "ManualText.h"
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "SectionZoom.h"
#include "ui/Panel.h"

namespace plui
{
class Bar : public juce::Component, private juce::Timer
{
public:
    static constexpr int H = 46;
    explicit Bar(PilsnerProcessor &p) : proc(p)
    {
        timerCallback();
        startTimerHz(8);
    }
    void paint(juce::Graphics &) override;
    void mouseDown(const juce::MouseEvent &) override;
    void mouseMove(const juce::MouseEvent &) override { repaint(); }
    void mouseExit(const juce::MouseEvent &) override { repaint(); }
    std::function<void(float)> onSize;           /* A- / A+ */

private:
    enum { B_PREV, B_NEXT, B_PRESET, B_SAVE, B_SMALLER, B_BIGGER, B_SETUP, NB };
    juce::Rectangle<float> box(int b) const;
    void timerCallback() override;
    void presetMenu();
    void saveDialog();
    PilsnerProcessor &proc;
    juce::String shown;
    int skinShown = -1;
    std::unique_ptr<juce::AlertWindow> dialog;
};
} // namespace plui

class PilsnerEditor : public juce::AudioProcessorEditor
{
public:
    explicit PilsnerEditor(PilsnerProcessor &);
    ~PilsnerEditor() override;
    void paint(juce::Graphics &g) override { g.fillAll(juce::Colour(0xff0d0c0a)); }
    void resized() override;
    plui::Panel &getPanel() { return panel; }
    szoom::Driver &getZoom() { return *zoom; }

private:
    PilsnerProcessor &proc;
    juce::SharedResourcePointer<plui::Shared> shared;   /* (the fonts: alive as long as the window, let go with it) */
    plui::Bar bar{proc};
    juce::Component holder;                       /* (the panel's place, under the bar: the zoom works in it) */
    plui::Panel panel;
    std::unique_ptr<szoom::Driver> zoom;
    bool sized = false;
private:
    /* tooltips (the control under the mouse: its name and the manual's line) and the ? button (SwtdHelp.h) */
    swtd::Tips tips { this, "pilsner-23", kTips };
    swtd::ValueEntry values { this, tips };     /* Cmd/Ctrl-click a control: type its value */
    swtd::HelpButton help { "pilsner-23" };
};
