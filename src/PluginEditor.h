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
#include "ui/Classic.h"
#include "ui/Panel.h"
#include "../common/SwtdPicture.h"

namespace plui
{
class Bar : public juce::Component, private juce::Timer
{
public:
    static constexpr int H = 46;
    explicit Bar(PilsnerProcessor &p) : proc(p)
    {
        /* STEMS: every drum as its own WAV (common/SwtdStems.h) */
        stems.paintFn = [this, old = swtd::stems::barLook([](float s) { return plclassic::font(s, true); }, 17.0f, 0xffeae2d2, 0xffffcf5c, 0xff0c0b0a, {0xff3a3732, 0xff272521}, {0xff4a4640, 0xff34312c}),
                         fresh = swtd::stems::barLook([](float s) { return font(s, true); }, 17.0f, 0xffe6ebe7, 0xffa9dcb8, 0xff0c0b0a, {0xff343735, 0xff222423}, {0xff444846, 0xff2f3231})](auto &g, auto r, const auto &w, bool hot, bool down, bool over) {
            (gui == GUI_NEW ? fresh : old)(g, r, w, hot, down, over);
        };
        stems.setBounds(1090, 7, 86, H - 14);
        addAndMakeVisible(stems);
        timerCallback();
        startTimerHz(8);
    }
    void paint(juce::Graphics &) override;
    void mouseDown(const juce::MouseEvent &) override;
    void mouseMove(const juce::MouseEvent &) override { repaint(); }
    void mouseExit(const juce::MouseEvent &) override { repaint(); }
    std::function<void(float)> onSize;           /* A- / A+ */
    int gui = GUI_CLASSIC;                       /* (it wears the colours and the letters of the panel under it) */
    std::function<void(int)> onGui;
    juce::String tipAt(juce::Point<int> pt) const;

private:
    enum { B_PREV, B_NEXT, B_PRESET, B_SAVE, B_SMALLER, B_BIGGER, B_SETUP, B_UNDO, B_REDO, NB };
    juce::Rectangle<float> box(int b) const;
    void timerCallback() override;
    void presetMenu();
    void saveDialog();
    PilsnerProcessor &proc;
    swtd::stems::Key stems{proc, proc};
    juce::String shown;
    int skinShown = -1, seenVersion = -1;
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
    bool keyPressed(const juce::KeyPress &k) override { return proc.history.key(k); }
    PanelBase &getPanel() { return *panel; }
    /* the classic or the new panel: put in, the window in its shape */
    void showGui(int gui);
    int guiShown() const { return bar.gui; }
    szoom::Driver &getZoom() { return *zoom; }

private:
    PilsnerProcessor &proc;
    juce::SharedResourcePointer<plui::Shared> shared;   /* (the fonts: alive as long as the window, let go with it) */
    juce::SharedResourcePointer<plclassic::Shared> sharedClassic;
    plui::Bar bar{proc};
    juce::Component holder;                       /* (the panel's place, under the bar: the zoom works in it) */
    std::unique_ptr<PanelBase> panel;
    std::unique_ptr<szoom::Driver> zoom;
    bool sized = false;
    juce::Rectangle<int> screen;
    double unitsH() const { return panel->units() + plui::Bar::H; }
    double fitting() const { return juce::jlimit(0.4, 2.0, juce::jmin((screen.getWidth() - 40) / 1600.0, (screen.getHeight() - 90) / unitsH())); }
    void putPanel(int gui);
    void putSize(double scale);
private:
    /* tooltips (the control under the mouse: its name and the manual's line) and the ? button (SwtdHelp.h) */
    swtd::Tips tips { this, "pilsner-23", kTips };
    swtd::ValueEntry values { this, tips };     /* Cmd/Ctrl-click a control: type its value */
    swtd::HelpButton help { "pilsner-23" };
    swtd::SoftWindow softWindow{*this};          /* Windows: drawn in software (SwtdPicture.h) */
};
