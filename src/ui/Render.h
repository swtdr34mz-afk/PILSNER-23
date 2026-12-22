/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (PILSNER-23) */
/* What the pictures share: at which density they are made and when anew, all cores at work on their rows; and what years
 * of use leave: fingerprints in the paint and on the glass, dust, fine scratches. Every imperfection comes from a seed:
 * the same each time the panel opens. */
#pragma once
#include <juce_graphics/juce_graphics.h>
#include <functional>
#include <memory>
#include <vector>

namespace dfui
{
/* ---- speed: a picture is made at the screen's density rounded up to a few steps; while the window is being
 * resized or zoomed the pictures made are only stretched, and made anew (sharp) once it rests; and every picture's
 * rows are shared out over all the computer's cores. */
float bucket(float density);
void markMotion();                 /* (the panel's density changed: the window is moving) */
bool inMotion();                   /* (it changed less than a moment ago) */
/* whether a picture made at density `made` is to be made again for this one (never while it moves) */
inline bool stale(const juce::Image &img, float made, float density)
{
    return img.isNull() || (!inMotion() && std::abs(bucket(density) - made) > 0.01f);
}
/* the density to make it at now: while it moves, the one it has (a change of its look only, not of size) */
inline float madeAt(const juce::Image &img, float made, float density)
{
    return img.isNull() || !inMotion() ? bucket(density) : made;
}
/* the helper threads: held by each open panel through a juce::SharedResourcePointer (they end with the last);
 * with none held, rows are made one by one */
class Workers
{
public:
    Workers();
    ~Workers();
    struct Pool;

private:
    std::unique_ptr<Pool> pool;
};
void parallelRows(int rows, const std::function<void(int)> &row);

/* grease on the light paint: a faint darker haze, its sheen where the lamp catches it */
void addFingerprints(juce::Image &img, float sc, const std::vector<juce::Point<float>> &where, uint32_t seed, juce::Point<float> origin = {});
void drawScratches(juce::Graphics &, juce::Rectangle<float> area, int n, uint32_t seed, bool onLight);
void drawDust(juce::Graphics &, juce::Rectangle<float> area, int n, uint32_t seed, float sc);
/* the glass of the display: the lamp's reflection, a smudge */
juce::Image renderGlass(float w, float h, float sc, uint32_t seed);

} // namespace dfui
