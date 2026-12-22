/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (PILSNER-23) */
/* The plugin has two panels: the classic one (Classic.h: red, the patch field below) and the new one (Panel.h: laid out
 * like the real thing). Both show and move the same plugin; a toggle at the bottom right of each goes to the other.
 * Here: what the window needs of either, the toggle, the choice kept for all instances (panel.txt beside the window's
 * size; the classic one to begin with), and how a hand moves a parameter. */
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "../PluginProcessor.h"
#include "../SectionZoom.h"
#include "../SwtdGesture.h"

enum Gui { GUI_CLASSIC, GUI_NEW };

struct PanelBase : juce::Component
{
    szoom::Sharp sharp;
    std::function<void(int)> onGui;                     /* (the toggle: to this panel) */
    virtual int units() const = 0;                      /* (its height; both are 1600 wide) */
    virtual void poll() = 0;
    virtual std::vector<szoom::Section> zoomSections() const = 0;
    virtual std::vector<juce::String> overlaps() const = 0;
};

namespace guichoice
{
inline juce::File file()
{
    return juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory).getChildFile("PILSNER-23").getChildFile("panel.txt");
}
inline int last()
{
    auto f = file();
    return f.existsAsFile() && f.loadFileAsString().trim() == "new" ? GUI_NEW : GUI_CLASSIC;
}
inline void remember(int gui)
{
    auto f = file();
    f.getParentDirectory().createDirectory();
    f.replaceWithText(gui == GUI_NEW ? "new" : "classic");
}
} // namespace guichoice

namespace hand
{
/* a value moved by hand, within the gesture that is open (SwtdGesture.h: one gesture per action reaches the host) */
inline void moveTo(juce::RangedAudioParameter *param, float v)
{
    v = param->convertTo0to1(param->convertFrom0to1(juce::jlimit(0.0f, 1.0f, v)));     /* (a stepped one: onto its step) */
    if (std::fabs(v - param->getValue()) > 1.0e-6f)
        param->setValueNotifyingHost(v);
}
inline void setAtOnce(juce::RangedAudioParameter *param, float v)
{
    swtd::gestureBegin(param);
    moveTo(param, v);
    swtd::gestureEnd(param);
}
} // namespace hand

/* the toggle: CLASSIC to its left, NEW to its right; a click anywhere on it goes to the other panel */
struct GuiSwitch : juce::Component
{
    PanelBase &panel;
    int now;
    juce::Font (*font)(float, bool);
    juce::Colour ink;
    juce::Point<float> mid;
    GuiSwitch(PanelBase &p, int gui, float cx, float cy, juce::Font (*f)(float, bool), juce::Colour c) : panel(p), now(gui), font(f), ink(c), mid(cx, cy)
    {
        setBounds(juce::Rectangle<float>(224.0f, 72.0f).withCentre(mid).getSmallestIntegerContainer());
        setMouseCursor(juce::MouseCursor::PointingHandCursor);
    }
    void paint(juce::Graphics &) override;                  /* (Panel.cpp) */
    bool hitTest(int x, int y) override { return std::fabs((float)x + (float)getX() - mid.x) < 104.0f && std::fabs((float)y + (float)getY() - mid.y) < 17.0f; }
    void mouseDown(const juce::MouseEvent &e) override
    {
        if (!e.mods.isPopupMenu() && panel.onGui)
            panel.onGui(now == GUI_NEW ? GUI_CLASSIC : GUI_NEW);
    }
};
