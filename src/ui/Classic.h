/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (PILSNER-23) */
/* The classic panel, 1600 x 900 units, drawn as the real thing (Render.h): deep red enamel over the controls, the frame in
 * slate blue-grey, the patch field in black with brass and nickel binding posts. The static parts (the coat, the
 * print, grime and dust) are one picture, made again only when the size changes; knobs, switches, pads, buttons, the
 * display, the LEDs, the posts and the cables are their own components above it.
 *
 * Patching: drag from a post to another - an output (nickel, its name in a box) to an input (brass). A cable's end
 * pulled off an input takes it away (or to another input); a double click on a post unplugs everything on it, a right
 * click lists its cables. A right click on any knob or switch opens the host's menu for its parameter (MIDI learn,
 * automation); it never changes a value. */
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "../PluginProcessor.h"
#include "../SectionZoom.h"
#include "../../common/SwtdToggle.h"
#include "Render.h"
#include "PanelBase.h"
#include <map>
#include <tuple>

namespace plclassic
{
class Panel : public PanelBase, private juce::Timer
{
public:
    /* the parameter (or the label) of the control c (tooltips: SwtdHelp.h) */
    static juce::AudioProcessorParameter *tipParam(juce::Component &c, juce::String &label);
    static constexpr int W = 1600, H = 900;
    explicit Panel(PilsnerProcessor &);
    ~Panel() override;
    void paint(juce::Graphics &) override;
    void resized() override;
    int units() const override { return H; }
    void poll() override;
    std::vector<szoom::Section> zoomSections() const override;

    struct Knob;
    struct Switch;
    struct Btn;
    struct Key;
    struct Led;
    struct Display;
    struct Pad;
    struct Strip;
    struct Jack;
    struct Cables;

    /* the patch field, for the jacks and the cables */
    Jack *jackAt(juce::Point<float> p) const;
    Jack *jackOf(bool output, int index) const;
    void beginDrag(Jack *from, juce::Point<float> at);
    void dragTo(juce::Point<float> at);
    void endDrag(juce::Point<float> at);
    void unplug(Jack *j);
    void jackMenu(Jack *j);
    /* (for the film tool: where a post and a pad are, in panel units) */
    juce::Point<float> jackCentre(bool output, int index) const;
    juce::Point<float> padCentre(int ch) const;
    PilsnerProcessor &proc;

    /* (for the snapshot tool: the geometry checks) */
    std::vector<juce::Rectangle<float>> controlBounds() const;
    std::vector<juce::String> overlaps() const override;

private:
    juce::SharedResourcePointer<dfui::Workers> workers;   /* (all cores make the pictures; stopped with the last window) */
    juce::Image bg;
    float bgScale = 0.0f, lastDensity = 0.0f;
    bool wasMoving = false, gmShown = true;
    std::vector<std::unique_ptr<juce::Component>> parts;
    std::vector<Knob *> knobs;
    std::vector<Switch *> switches;
    std::vector<Btn *> buttons;
    std::vector<Led *> leds;
    std::vector<Pad *> pads;
    std::vector<Strip *> strips;
    std::vector<Jack *> jacks;
    Key *runKey = nullptr;
    Display *display = nullptr;
    Cables *cables = nullptr;
    GuiSwitch *guiSwitch = nullptr;

    void build();
    juce::Image makeBackground(juce::Rectangle<float> area, float sc);
    void timerCallback() override { poll(); }

    template <typename T, typename... A> T *add(A &&...a)
    {
        auto p = std::make_unique<T>(std::forward<A>(a)...);
        T *raw = p.get();
        addAndMakeVisible(*raw);
        parts.push_back(std::move(p));
        return raw;
    }
};

/* the fonts (Fira Sans) and the switches' pictures, shared by all open windows */
struct Shared {
    Shared();
    juce::Typeface::Ptr semi, bold;
    swtd::ToggleSheet toggles;
};
juce::Font font(float size, bool bold = false);
} // namespace plclassic
