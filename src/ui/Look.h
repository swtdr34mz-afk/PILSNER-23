/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (PILSNER-23) */
/* How the panel looks: its paint (two colours to choose from), the black printed frame, and the parts - knobs, pins,
 * toggles, touch plates, LEDs, clips - modelled in 3D and rendered under one lamp (tools/parts/render_parts.py, the
 * pictures in res/parts, each with its shadow in its alpha). The pictures are kept in Parts, shared by all open windows
 * and let go with the last one. */
#pragma once
#include <juce_graphics/juce_graphics.h>
#include <map>
#include <vector>

namespace look
{
enum Skin { DARK_GREEN, GRAPHITE, MINT, WHITE, NSKIN };
extern const char *const SKIN_NAME[NSKIN];
struct Palette {
    juce::Colour paint, ink, print, lit;     /* the coat; the frame; the names on the frame; the bar's light */
    juce::Colour legend, plate, onPlate;     /* the legends on the coat; the plate under a switch's lit name, the name on it */
};
const Palette &colours(int skin);

struct Parts {
    std::map<juce::String, std::vector<juce::Image>> pics;     /* a picture and its halves */
};
/* the picture `name`, of its halves the one nearest above `pixels` wide */
const juce::Image &part(Parts &, const juce::String &name, float pixels);
void drawPart(juce::Graphics &, Parts &, const juce::String &name, juce::Rectangle<float> r, float alpha = 1.0f);

/* what stands up leans away from the panel's middle, as in a photograph: which of the 5 x 3 views, and how far */
struct View {
    int ix, iy;
    juce::Point<float> lean(float k, float height) const;      /* where a point `height` above the panel is seen */
    juce::String id() const { return juce::String(ix) + juce::String(iy); }
};
View viewAt(juce::Point<float> at, float w, float h);
constexpr float PIN_LEAN = 0.42f, KNOB_LEAN = 0.15f;

/* the white-capped knob (62 units), its middle c */
void drawWhiteKnob(juce::Graphics &, Parts &, juce::Point<float> c, float d, View v, float angle, uint32_t seed);
/* the black pointer knob (70 units): between the two rendered angles nearest to it */
juce::Image blackKnob(Parts &, float angle, float pixels);
constexpr float BLACK_PIC = 116.0f / 70.0f;                    /* (its picture's side, in knob diameters) */

/* years of use on a glossy or a steel face (radius r, turned by angle): a thumb's grease, a rubbed spot, hairlines; each seed its own */
void drawWear(juce::Graphics &, juce::Point<float> c, float r, float angle, uint32_t seed, bool steel);

/* a crocodile clip in a colour, lying along one of 24 directions; its shadow */
constexpr int CLIP_DIRS = 24;
void drawClip(juce::Graphics &, Parts &, juce::Point<float> at, int dir, juce::Colour c, bool shadow, float size);

/* the paint: cells: the fields left bare inside the black frame; pills: the sections' names' plates */
juce::Image renderPanel(float w, float h, float sc, juce::Rectangle<float> area, int skin, juce::Rectangle<float> frame,
                        const std::vector<juce::Rectangle<float>> &cells, const std::vector<juce::Rectangle<float>> &pills);
} // namespace look
