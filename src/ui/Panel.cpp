/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (PILSNER-23) */
#include "Panel.h"
#include "../SwtdGesture.h"
#include "Render.h"
#include "BinaryData.h"
#include <cmath>
#include <map>
#include <tuple>

using namespace pl;
using dfui::renderKnob;
using dfui::renderKey;
using dfui::renderRectButton;
using dfui::shadowMargin;

namespace plui
{
/* The fonts and the switches' pictures: held while a window is open (Shared, through a juce::SharedResourcePointer),
 * let go with the last one - never in statics, which live until the host unloads the plugin's library and are only
 * then torn down (FL Studio hung there on closing, waiting on the system's font service). */
Shared::Shared()
    : semi(juce::Typeface::createSystemTypefaceFor(BinaryData::FiraSansSemiBold_ttf, BinaryData::FiraSansSemiBold_ttfSize)),
      bold(juce::Typeface::createSystemTypefaceFor(BinaryData::FiraSansBold_ttf, BinaryData::FiraSansBold_ttfSize))
{
}

juce::Font font(float size, bool bold)
{
    juce::SharedResourcePointer<Shared> sh;
    return juce::Font(juce::FontOptions(bold ? sh->bold : sh->semi).withHeight(size));
}

namespace
{
/* the colours: the print on the red (black), on the slate and the black (white), the red print in the patch field */
const juce::Colour INK(0xff120807), INK_SOFT(0xff3c0c09);
const juce::Colour CREAM(0xfff3f1ec), CREAM_SOFT(0xffb9c4cf);
const juce::Colour BRASS(0xffe0382c);
const juce::Colour GOLD_DEEP(0xff5a3a0a);
const juce::Colour LED_RED(0xffff3a1a), LED_AMBER(0xffffa11c), LED_GREEN(0xff7dff4a);
const juce::Colour PANEL_UNDER(0xff8e1611);
constexpr float KNOB_ARC = 2.618f;            /* +-150 degrees */

/* the layout */
constexpr float NAMES_Y0 = 30.0f, NAMES_Y1 = 56.0f;      /* the names' band (slate) */
constexpr float FIELD_Y1 = 478.0f;                       /* the controls' field (red): from the names to here */
constexpr float PATCH_Y0 = 500.0f, PATCH_Y1 = 842.0f;    /* the patch field (black) */
constexpr float R1 = 112.0f, R2 = 188.0f, SHAPER_Y = 226.0f, R3 = 284.0f, R4 = 362.0f, PAD_Y = 426.0f, STRIP_Y = 463.0f;
constexpr float IN_Y = 590.0f, OUT_Y = 704.0f, OUT2_Y = 796.0f;
constexpr float KD = 40.0f, KD_LEVEL = 46.0f, POST_D = 30.0f;

struct Sec {
    const char *name;
    float x0, x1;
};
const Sec SECS[7] = {{"BD", 40, 290},         {"BASS", 290, 540},     {"SNARE", 540, 790}, {"HATS", 790, 1040},
                     {"CLOCK", 1040, 1240},  {"WIRRWARR", 1240, 1400}, {"OUT", 1400, 1560}};
float colX(int ch, int k) { return SECS[ch].x0 + 42.0f + 83.0f * (float)k; }
float physScale(juce::Graphics &g) { return g.getInternalContext().getPhysicalPixelScaleFactor(); }

/* (the printed legends' boxes, gathered while the print is drawn: for the overlap check) */
std::vector<juce::Rectangle<float>> *printed = nullptr;

void text(juce::Graphics &g, const juce::String &s, float cx, float cy, float size, juce::Colour c, bool bold = true, float w = 160.0f)
{
    /* (printed larger than set: the small print most, so it reads on a 1080p screen too; squeezed a little, never
       cut, where the place is narrow) */
    size = size < 10.0f ? juce::jmin(13.0f, size * 1.4f) : size < 13.0f ? size * 1.25f : size;
    g.setColour(c);
    auto f = font(size, bold);
    const float tw0 = juce::GlyphArrangement::getStringWidth(f, s);
    if (tw0 > w - 4.0f && tw0 > 0.0f) f = f.withHorizontalScale(juce::jmax(0.7f, (w - 4.0f) / tw0));
    g.setFont(f);
    g.drawText(s, juce::Rectangle<float>(cx - w * 0.5f, cy - size, w, size * 2.0f), juce::Justification::centred, false);
    if (printed != nullptr) {
        float tw = juce::GlyphArrangement::getStringWidth(g.getCurrentFont(), s);
        printed->push_back(juce::Rectangle<float>(tw, size * 0.8f).withCentre({cx, cy}));
    }
}

enum CtlKind { C_KNOB, C_LEVEL, C_STEPPED, C_SWITCH, C_TEMPO };
struct Ctl {
    int param;
    float x, y;
    CtlKind kind;
};
std::vector<Ctl> controls()
{
    std::vector<Ctl> v;
    const int R1P[NCH][3] = {{P_BD_TUNE, P_BD_PUNCH, P_BD_CLICK}, {P_BS_TUNE, P_BS_WAVE, P_BS_CUTOFF},
                             {P_SD_TUNE, P_SD_TONE, P_SD_SNAP}, {P_HH_TUNE, P_HH_METAL, P_HH_COLOR}};
    const int R2P[NCH] = {P_BD_DRIVE, P_BS_RES, P_SD_RATTLE, P_HH_MODE};
    for (int c = 0; c < NCH; ++c) {
        for (int k = 0; k < 3; ++k)
            v.push_back({R1P[c][k], colX(c, k), R1, C_KNOB});
        v.push_back({R2P[c], colX(c, 0), R2, c == CH_HH ? C_SWITCH : C_KNOB});
        v.push_back({P_BD_FM + 6 * c, colX(c, 1), R2, C_KNOB});
        v.push_back({P_BD_SEND + 6 * c, colX(c, 2), R2, C_KNOB});
        v.push_back({P_SH1_DECAY + 3 * c, colX(c, 0), R3, C_KNOB});
        v.push_back({P_SH1_SUSTAIN + 3 * c, colX(c, 1), R3, C_KNOB});
        v.push_back({P_SH1_CYCLE + 3 * c, colX(c, 2), R3, C_SWITCH});
        v.push_back({P_BD_LEVEL + c, colX(c, 0), R4, C_LEVEL});
        v.push_back({P_LP1_LEN + c, colX(c, 1), R4, C_STEPPED});
    }
    v.push_back({P_TEMPO, 1140.0f, R1, C_TEMPO});
    v.push_back({P_QUANT, 1090.0f, R3, C_SWITCH});
    v.push_back({P_WR_RATE, 1280.0f, R1, C_STEPPED});
    v.push_back({P_WR_CHAOS, 1360.0f, R1, C_KNOB});
    v.push_back({P_WR_BITS, 1280.0f, R2, C_SWITCH});
    v.push_back({P_LFO_RATE, 1280.0f, R3, C_KNOB});
    v.push_back({P_LFO_SHAPE, 1360.0f, R3, C_SWITCH});
    v.push_back({P_REV_SIZE, 1440.0f, R1, C_KNOB});
    v.push_back({P_REV_MIX, 1520.0f, R1, C_KNOB});
    v.push_back({P_DLY_TIME, 1440.0f, R2, C_KNOB});
    v.push_back({P_DLY_FDBK, 1520.0f, R2, C_KNOB});
    v.push_back({P_DLY_MIX, 1440.0f, R3, C_KNOB});
    v.push_back({P_DRIVE, 1520.0f, R3, C_KNOB});
    v.push_back({P_VOLUME, 1480.0f, R4 + 8.0f, C_LEVEL});
    return v;
}

/* the patch field: every post, where it is, its name */
struct Post {
    bool output;
    int index;
    float x, y;
};
std::vector<Post> posts()
{
    std::vector<Post> v;
    for (int c = 0; c < NCH; ++c) {
        float x0 = SECS[c].x0;
        v.push_back({false, D_TRIG1 + c, x0 + 40.0f, IN_Y});
        v.push_back({false, D_FM1 + c, x0 + 100.0f, IN_Y});
        v.push_back({false, D_REC1 + c, x0 + 160.0f, IN_Y});
        if (c == CH_BASS)
            v.push_back({false, D_CUT_BS, x0 + 220.0f, IN_Y});
        if (c == CH_HH)
            v.push_back({false, D_COLOR_HH, x0 + 220.0f, IN_Y});
        v.push_back({true, S_OUT_BD + c, x0 + 40.0f, OUT_Y});
        v.push_back({true, S_ENV1 + c, x0 + 100.0f, OUT_Y});
        v.push_back({true, S_LOOP1 + c, x0 + 160.0f, OUT_Y});
    }
    const int C1[4] = {S_CLK32, S_CLK16, S_CLK8, S_CLK8T}, C2[3] = {S_CLK4, S_CLK2, S_CLK1};
    for (int i = 0; i < 4; ++i)
        v.push_back({true, C1[i], 1068.0f + 48.0f * (float)i, IN_Y});
    for (int i = 0; i < 3; ++i)
        v.push_back({true, C2[i], 1068.0f + 48.0f * (float)i, OUT_Y});
    v.push_back({false, D_WR_CLK, 1280.0f, IN_Y});
    v.push_back({true, S_WR_G1, 1280.0f, OUT_Y});
    v.push_back({true, S_WR_G2, 1360.0f, OUT_Y});
    v.push_back({true, S_WR_CV1, 1280.0f, OUT2_Y});
    v.push_back({true, S_WR_CV2, 1360.0f, OUT2_Y});
    v.push_back({true, S_LFO, 1440.0f, OUT_Y});
    return v;
}
/* a post's short name, as printed */
juce::String postName(bool output, int index)
{
    if (output) {
        if (index >= S_OUT_BD && index <= S_OUT_HH)
            return "OUT";
        if (index >= S_ENV1 && index <= S_ENV4)
            return "ENV";
        if (index >= S_LOOP1 && index <= S_LOOP4)
            return "LOOP";
        return SRC_NAME[index];
    }
    if (index >= D_TRIG1 && index <= D_TRIG4)
        return "TRIG";
    if (index >= D_FM1 && index <= D_FM4)
        return "FM";
    if (index >= D_REC1 && index <= D_REC4)
        return "REC";
    return DST_NAME[index];
}

/* the cables' colours: red, yellow, blue, green, orange, white, purple, black */
const juce::Colour CABLE[8] = {juce::Colour(0xffc4261c), juce::Colour(0xffe2b11e), juce::Colour(0xff2a5ccb), juce::Colour(0xff2f9a4a),
                               juce::Colour(0xffe2661a), juce::Colour(0xffe9e5da), juce::Colour(0xff7b3caa), juce::Colour(0xff2a2a2e)};
} // namespace

/* ========================================================================================= Knob === */
struct Panel::Knob : juce::Component
{
    juce::RangedAudioParameter *param;
    std::unique_ptr<juce::ParameterAttachment> att;
    float d;
    dfui::KnobStyle style;
    uint32_t seed;
    int steps = 0;                 /* a stepped knob (SELECT): its positions */
    float value = 0.0f, dragStart = 0.0f;
    int dragY = 0;
    juce::Image cache;
    float cacheAngle = -100.0f, cacheScale = 0.0f;

    Knob(juce::RangedAudioParameter *p, float cx, float cy, float dia, dfui::KnobStyle st, uint32_t sd, int nSteps = 0)
        : param(p), d(dia), style(st), seed(sd), steps(nSteps)
    {
        float m = shadowMargin(d);
        setBounds(juce::Rectangle<float>(cx - d * 0.5f - m, cy - d * 0.5f - m, d + 2 * m, d + 2 * m).getSmallestIntegerContainer());
        att = std::make_unique<juce::ParameterAttachment>(*param, [this](float v) {
            value = param->convertTo0to1(v);
            repaint();
        });
        att->sendInitialUpdate();
    }
    float angle() const
    {
        if (steps > 1) {
            /* the detents: the positions spread over 300 degrees */
            int i = juce::jlimit(0, steps - 1, (int)std::lround(value * (float)(steps - 1)));
            return ((float)i / (float)(steps - 1) * 2.0f - 1.0f) * KNOB_ARC;
        }
        return (value * 2.0f - 1.0f) * KNOB_ARC;
    }
    void paint(juce::Graphics &g) override
    {
        const float density = physScale(g);
        float a = angle();
        if (dfui::stale(cache, cacheScale, density) || std::fabs(a - cacheAngle) > 0.004f) {
            const float sc = dfui::madeAt(cache, cacheScale, density);
            cache = renderKnob(d, style, seed, sc, a);
            cacheAngle = a;
            cacheScale = sc;
        }
        float m = shadowMargin(d);
        g.drawImage(cache, juce::Rectangle<float>(0, 0, d + 2 * m, d + 2 * m).withCentre(getLocalBounds().toFloat().getCentre()));
    }
    bool hitTest(int x, int y) override
    {
        return getLocalBounds().toFloat().getCentre().getDistanceFrom({(float)x, (float)y}) < d * 0.58f;
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        if (e.mods.isPopupMenu()) {
            /* the host's own menu for this parameter (MIDI learn, automation, ...): never a change of value */
            if (auto *ed = findParentComponentOfClass<juce::AudioProcessorEditor>())
                if (auto *ctx = ed->getHostContext())
                    if (auto menu = ctx->getContextMenuForParameter(param))
                        menu->showNativeMenu(ed->getMouseXYRelative());
            return;
        }
        dragStart = value;
        dragY = e.getScreenY();
        att->beginGesture();
    }
    void mouseDrag(const juce::MouseEvent &e) override
    {
        if (e.mods.isPopupMenu())
            return;
        float range = e.mods.isShiftDown() ? 900.0f : 220.0f;
        float v = juce::jlimit(0.0f, 1.0f, dragStart + (float)(dragY - e.getScreenY()) / range);
        att->setValueAsPartOfGesture(param->convertFrom0to1(v));
    }
    void mouseUp(const juce::MouseEvent &e) override
    {
        if (!e.mods.isPopupMenu())
            att->endGesture();
    }
    void mouseDoubleClick(const juce::MouseEvent &e) override
    {
        if (!e.mods.isPopupMenu())
            att->setValueAsCompleteGesture(param->convertFrom0to1(param->getDefaultValue()));
    }
    void mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &w) override
    {
        float stepSize = steps > 1 ? 1.0f / (float)(steps - 1) : 0.05f;
        float v = juce::jlimit(0.0f, 1.0f, value + ((swtd::wheelSteps(this, w) * stepSize)) * (steps > 1 ? 1.0f : std::fabs(w.deltaY) * 4.0f));
        att->setValueAsCompleteGesture(param->convertFrom0to1(v));
    }
};

/* ======================================================================================= Switch === */
/* A bat-handle toggle switch, seen from above: its hex nut and washer, the chromed lever leaning up, down or (three
 * positions) standing straight. A click on its upper or lower half moves it there; a three-way one, on its middle,
 * to the middle. */
static bool proc_param_id_matches(juce::RangedAudioParameter *p, int i)
{
    if (auto *wid = dynamic_cast<juce::HostedAudioProcessorParameter *>(p))
        return wid->getParameterID() == PARAMS[i].id;
    return false;
}

struct Panel::Switch : juce::Component
{
    juce::RangedAudioParameter *param;
    std::unique_ptr<juce::ParameterAttachment> att;
    int n, pos = 0;
    uint32_t seed;
    static constexpr float SIZE = 1.2f;            /* (the traced switch drawn a fifth larger than modelled) */
    Switch(juce::RangedAudioParameter *p, int positions, float cx, float cy, uint32_t sd) : param(p), n(positions), seed(sd)
    {
        sw = {cx, cy};
        for (int i = 0; i < NPARAM; ++i)
            if (proc_param_id_matches(p, i))
                pidx = i;
        /* (wide enough to light the position's name printed to its right) */
        setBounds(juce::Rectangle<float>(cx - 24.0f, cy - 32.0f, 76.0f, 64.0f).getSmallestIntegerContainer());
        att = std::make_unique<juce::ParameterAttachment>(*param, [this](float v) {
            pos = juce::jlimit(0, n - 1, (int)std::lround(param->convertTo0to1(v) * (float)(n - 1)));
            repaint();
        });
        att->sendInitialUpdate();
    }
    void paint(juce::Graphics &g) override
    {
        /* the traced switch (Render.h): made once per position, variant and size, shared by all switches */
        const float want = dfui::bucket(juce::jmin(7.2f, physScale(g) * SIZE));
        if (shownScale <= 0.0f || !dfui::inMotion())
            shownScale = want;
        const int variant = (int)(seed % 3u);
        auto &img = picture(shownScale, pos, n, variant);
        auto c = sw - getPosition().toFloat();
        g.drawImage(img, juce::Rectangle<float>(40.0f * SIZE, 54.0f * SIZE).withCentre(c.translated(0.0f, 5.0f * SIZE)));
        /* the position it is in: its printed name lit (white over the black print), a small mark before it */
        const auto *choices = PARAMS[pidx].choices;
        if (choices != nullptr) {
            const float sx = sw.x - (float)getX(), sy = sw.y - (float)getY();
            float ly = n == 3 ? (pos == 0 ? sy - 11.0f : (pos == 1 ? sy + 3.0f : sy + 17.0f)) : (pos == 0 ? sy - 11.0f : sy + 17.0f);
            float lx = sx + (n == 3 && pos == 1 ? 28.0f : 27.0f);
            juce::String t = choices[n == 3 ? pos : (pos == 0 ? 0 : PARAMS[pidx].steps - 1)];
            /* (drawn as the print is, so it lies exactly over it) */
            text(g, t, lx + 0.6f, ly + 0.8f, 9.5f, juce::Colours::black.withAlpha(0.35f), true, 40.0f);
            text(g, t, lx, ly, 9.5f, juce::Colour(0xfff6f1e6), true, 40.0f);
            float tw = juce::jmin(36.0f, juce::GlyphArrangement::getStringWidth(font(13.0f, true), t));
            g.fillEllipse(juce::Rectangle<float>(3.4f, 3.4f).withCentre({lx - tw * 0.5f - 4.5f, ly}));
        }
    }
    bool hitTest(int x, int y) override
    {
        /* (the switch itself takes the clicks, not the names beside it) */
        return std::fabs((float)x - (sw.x - (float)getX())) < 24.0f && std::fabs((float)y - (sw.y - (float)getY())) < 32.0f;
    }
    juce::Point<float> sw;
    int pidx = 0;
    float shownScale = 0.0f;
    juce::SharedResourcePointer<Shared> shared;
    const juce::Image &picture(float sc, int position, int positions, int variant)
    {
        auto &cache = shared->toggles;
        auto key = std::make_tuple((int)std::lround(sc * 20.0f), position, positions, variant);
        auto it = cache.find(key);
        if (it == cache.end())
            it = cache.emplace(key, dfui::renderToggle(sc, position, positions, variant, PANEL_UNDER)).first;
        return it->second;
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        if (e.mods.isPopupMenu()) {
            if (auto *ed = findParentComponentOfClass<juce::AudioProcessorEditor>())
                if (auto *ctx = ed->getHostContext())
                    if (auto menu = ctx->getContextMenuForParameter(param))
                        menu->showNativeMenu(ed->getMouseXYRelative());
            return;
        }
        float y = e.position.y / (float)getHeight();
        int want = n == 3 ? (y < 0.38f ? 0 : (y > 0.62f ? 2 : 1)) : (y < 0.5f ? 0 : 1);
        if (want == pos && n == 2)
            want = 1 - pos;
        att->setValueAsCompleteGesture(param->convertFrom0to1((float)want / (float)(n - 1)));
    }
};

/* ====================================================================================== Buttons === */
/* a small square tactile button (grey), its legend printed above it on the panel; lit: a red LED in it */
struct Panel::Btn : juce::Component
{
    float w = 26.0f, h = 18.0f;
    uint32_t seed;
    std::function<float()> lit;
    std::function<void()> onDown;
    juce::Image cache;
    float cacheLit = -1.0f, cacheScale = 0.0f, litNow = 0.0f;
    Btn(float cx, float cy, uint32_t sd) : seed(sd)
    {
        float m = shadowMargin(h) + h * 0.35f;
        setBounds(juce::Rectangle<float>(cx - w * 0.5f - m, cy - h * 0.5f - m, w + 2 * m, h + 2 * m).getSmallestIntegerContainer());
    }
    void paint(juce::Graphics &g) override
    {
        const float density = physScale(g);
        float l = std::round(litNow * 10.0f) / 10.0f;
        if (dfui::stale(cache, cacheScale, density) || l != cacheLit) {
            const float sc = dfui::madeAt(cache, cacheScale, density);
            cache = renderRectButton(w, h, seed, sc, LED_RED, l * 0.85f, false);
            cacheLit = l;
            cacheScale = sc;
        }
        auto ctr = getLocalBounds().toFloat().getCentre();
        g.drawImage(cache, juce::Rectangle<float>((float)cache.getWidth() / cacheScale, (float)cache.getHeight() / cacheScale).withCentre(ctr));
    }
    bool hitTest(int x, int y) override
    {
        auto c = getLocalBounds().toFloat().getCentre();
        return std::fabs((float)x - c.x) < w * 0.65f && std::fabs((float)y - c.y) < h * 0.75f;
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        if (!e.mods.isPopupMenu() && onDown)
            onDown();
    }
    void update()
    {
        float l = lit ? lit() : 0.0f;
        if (std::fabs(l - litNow) > 0.05f) {
            litNow = l;
            repaint();
        }
    }
};

/* ========================================================================================= Keys === */
/* a mechanical key, black or grey; the LED in it: off, dim (a step), full (an accent) */
struct Panel::Key : juce::Component
{
    float w, h;
    uint32_t seed;
    bool dark;
    std::function<float()> lit;
    std::function<void()> onDown;
    juce::Image cache, cacheDown;
    float cacheScale = 0.0f, litNow = 0.0f;
    bool down = false;
    Key(float cx, float cy, float kw, float kh, bool isDark, uint32_t sd) : w(kw), h(kh), seed(sd), dark(isDark)
    {
        float m = shadowMargin(h);
        setBounds(juce::Rectangle<float>(cx - w * 0.5f - m, cy - h * 0.5f - m, w + 2 * m, h + 2 * m).getSmallestIntegerContainer());
    }
    void paint(juce::Graphics &g) override
    {
        const float density = physScale(g);
        if (dfui::stale(cache, cacheScale, density)) {
            const float sc = dfui::bucket(density);
            cache = renderKey(w, h, seed, sc, dark, 0.0f);
            cacheDown = renderKey(w, h, seed, sc, dark, 1.0f);
            cacheScale = sc;
        }
        auto ctr = getLocalBounds().toFloat().getCentre();
        const auto &img = down ? cacheDown : cache;
        g.drawImage(img, juce::Rectangle<float>((float)img.getWidth() / cacheScale, (float)img.getHeight() / cacheScale).withCentre(ctr.translated(0.0f, down ? 0.6f : 0.0f)));
        /* the LED: a small window at the cap's back edge, the light through the plastic around it */
        auto r = juce::Rectangle<float>(7.0f, 3.6f).withCentre({ctr.x, ctr.y - h * 0.5f + 6.0f + (down ? 0.6f : 0.0f)});
        if (litNow > 0.02f) {
            g.setColour(LED_RED.withAlpha(0.16f * litNow));
            g.fillEllipse(r.expanded(5.0f, 4.0f));
            g.setColour(LED_RED.withMultipliedBrightness(0.55f + 0.45f * litNow).withAlpha(0.6f + 0.4f * litNow));
            g.fillRoundedRectangle(r, 1.2f);
            g.setColour(juce::Colour(0xffffd2b8).withAlpha(0.7f * litNow * litNow));
            g.fillRoundedRectangle(r.reduced(1.6f, 0.9f), 0.8f);
        } else {
            g.setColour(dark ? juce::Colour(0xff2a1712) : juce::Colour(0xff8a6e66));
            g.fillRoundedRectangle(r, 1.2f);
        }
    }
    bool hitTest(int x, int y) override
    {
        auto c = getLocalBounds().toFloat().getCentre();
        return std::fabs((float)x - c.x) < w * 0.55f && std::fabs((float)y - c.y) < h * 0.55f;
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        if (e.mods.isPopupMenu())
            return;
        down = true;
        repaint();
        if (onDown)
            onDown();
    }
    void mouseUp(const juce::MouseEvent &) override
    {
        down = false;
        repaint();
    }
    void update()
    {
        float l = lit ? lit() : 0.0f;
        if (std::fabs(l - litNow) > 0.03f) {
            litNow = l;
            repaint();
        }
    }
};

/* ========================================================================================== LEDs === */
struct Panel::Led : juce::Component
{
    std::function<float()> level;
    float shown = 0.0f;
    bool small = false;
    Led(float cx, float cy)
    {
        setBounds((int)(cx - 10), (int)(cy - 10), 20, 20);
        setInterceptsMouseClicks(false, false);
    }
    void paint(juce::Graphics &g) override
    {
        auto c = getLocalBounds().toFloat().getCentre();
        auto r = juce::Rectangle<float>(small ? 4.6f : 6.0f, small ? 4.6f : 6.0f).withCentre(c);
        g.setColour(juce::Colour(0xff1a1612));
        g.fillEllipse(r.expanded(1.4f));
        if (shown > 0.02f) {
            g.setColour(LED_RED.withAlpha(0.22f * shown));
            g.fillEllipse(r.expanded(small ? 3.0f : 5.0f));
        }
        g.setColour(juce::Colour(0xff4a1208).interpolatedWith(LED_RED, shown));
        g.fillEllipse(r);
        g.setColour(juce::Colours::white.withAlpha(0.25f + 0.5f * shown));
        g.fillEllipse(juce::Rectangle<float>(1.8f, 1.4f).withCentre(c.translated(-1.2f, -1.3f)));
    }
    void update()
    {
        float l = level ? juce::jlimit(0.0f, 1.0f, level()) : 0.0f;
        if (std::fabs(l - shown) > 0.03f) {
            shown = l;
            repaint();
        }
    }
};

/* ======================================================================================= Display === */
/* three amber seven-segment digits behind smoked glass: the tempo, or what the last touch set */
struct Panel::Display : juce::Component
{
    juce::String shown;
    juce::Image glass;
    float glassScale = 0.0f;
    explicit Display(juce::Rectangle<int> r) { setBounds(r); }
    static uint8_t segOf(juce::juce_wchar ch)
    {
        switch (juce::CharacterFunctions::toUpperCase(ch)) {
        case '0': case 'O': return 0x3f;
        case '1': case 'I': return 0x06;
        case '2': case 'Z': return 0x5b;
        case '3': return 0x4f;
        case '4': return 0x66;
        case '5': case 'S': return 0x6d;
        case '6': return 0x7d;
        case '7': return 0x07;
        case '8': return 0x7f;
        case '9': return 0x6f;
        case 'A': return 0x77;
        case 'B': return 0x7c;
        case 'C': return 0x39;
        case 'D': return 0x5e;
        case 'E': return 0x79;
        case 'F': return 0x71;
        case 'G': return 0x3d;
        case 'H': return 0x76;
        case 'J': return 0x1e;
        case 'L': return 0x38;
        case 'N': return 0x54;
        case 'P': return 0x73;
        case 'Q': return 0x67;
        case 'R': return 0x50;
        case 'T': return 0x78;
        case 'U': case 'V': return 0x3e;
        case 'Y': return 0x6e;
        case '-': return 0x40;
        case '_': return 0x08;
        case '=': return 0x48;
        default: return 0;
        }
    }
    static void digit(juce::Graphics &g, juce::Rectangle<float> r, uint8_t m, bool dp)
    {
        const float x = r.getX(), y = r.getY(), w = r.getWidth(), h = r.getHeight(), t = w * 0.17f, sk = w * 0.12f;
        auto seg = [&](int i, float x0, float y0, float x1, float y1) {
            bool on = (m >> i) & 1;
            juce::Path p;
            bool hor = std::fabs(y1 - y0) < 0.5f;
            float s0 = sk * (1.0f - (y0 - y) / h), s1 = sk * (1.0f - (y1 - y) / h);
            if (hor) {
                p.startNewSubPath(x0 + s0 + t * 0.6f, y0);
                p.lineTo(x0 + s0 + t, y0 - t * 0.5f);
                p.lineTo(x1 + s1 - t, y1 - t * 0.5f);
                p.lineTo(x1 + s1 - t * 0.6f, y1);
                p.lineTo(x1 + s1 - t, y1 + t * 0.5f);
                p.lineTo(x0 + s0 + t, y0 + t * 0.5f);
            } else {
                p.startNewSubPath(x0 + s0, y0 + t * 0.6f);
                p.lineTo(x0 + s0 + t * 0.5f, y0 + t);
                p.lineTo(x1 + s1 + t * 0.5f, y1 - t);
                p.lineTo(x1 + s1, y1 - t * 0.6f);
                p.lineTo(x1 + s1 - t * 0.5f, y1 - t);
                p.lineTo(x0 + s0 - t * 0.5f, y0 + t);
            }
            p.closeSubPath();
            if (on) {
                g.setColour(LED_AMBER.withAlpha(0.25f));
                g.strokePath(p, juce::PathStrokeType(2.2f));
                g.setColour(LED_AMBER);
                g.fillPath(p);
            } else {
                g.setColour(juce::Colour(0xff2a1a08));
                g.fillPath(p);
            }
        };
        float my = y + h * 0.5f;
        seg(0, x, y, x + w, y);
        seg(1, x + w, y, x + w, my);
        seg(2, x + w, my, x + w, y + h);
        seg(3, x, y + h, x + w, y + h);
        seg(4, x, my, x, y + h);
        seg(5, x, y, x, my);
        seg(6, x, my, x + w, my);
        g.setColour(dp ? LED_AMBER : juce::Colour(0xff2a1a08));
        g.fillEllipse(x + w + t * 0.6f, y + h - t * 0.6f, t * 1.1f, t * 1.1f);
    }
    void paint(juce::Graphics &g) override
    {
        auto b = getLocalBounds().toFloat();
        /* the bezel cut in the metal, the smoked window */
        g.setColour(juce::Colour(0xff0b0907));
        g.fillRoundedRectangle(b, 3.0f);
        auto win = b.reduced(3.0f);
        g.setGradientFill(juce::ColourGradient(juce::Colour(0xff1c1510), win.getX(), win.getY(), juce::Colour(0xff0a0705), win.getX(), win.getBottom(), false));
        g.fillRoundedRectangle(win, 2.0f);
        juce::String s = shown.paddedLeft(' ', 3).substring(0, 3);
        for (int i = 0; i < 3; ++i) {
            auto r = juce::Rectangle<float>(win.getX() + 12.0f + (float)i * 25.0f, win.getY() + 7.0f, 15.0f, win.getHeight() - 14.0f);
            digit(g, r, segOf(s[i]), false);
        }
        /* the glass: the lamp's reflection, a smudge */
        const float density = physScale(g);
        if (dfui::stale(glass, glassScale, density)) {
            glassScale = dfui::bucket(density);
            glass = dfui::renderGlass(win.getWidth(), win.getHeight(), glassScale, 909u);
        }
        g.drawImage(glass, win);
        g.setColour(juce::Colours::white.withAlpha(0.08f));
        g.drawLine(win.getX() + 2.0f, win.getY() + 0.8f, win.getRight() - 2.0f, win.getY() + 0.8f, 0.8f);
    }
    void show(const juce::String &s)
    {
        if (s != shown) {
            shown = s;
            repaint();
        }
    }
};


/* =========================================================================================== Pad === */
/* a channel's pad: black rubber over a white backlight; a hit plays it (harder nearer its top), lit while it sounds */
struct Panel::Pad : juce::Component
{
    PilsnerProcessor &proc;
    int ch;
    float w = 150.0f, h = 44.0f, glow = 0.0f;
    juce::Image cache;
    float cacheGlow = -1.0f, cacheScale = 0.0f;
    Pad(PilsnerProcessor &p, int c, float cx, float cy) : proc(p), ch(c)
    {
        setBounds(juce::Rectangle<float>(cx - w * 0.5f - 6.0f, cy - h * 0.5f - 6.0f, w + 12.0f, h + 12.0f).getSmallestIntegerContainer());
    }
    void paint(juce::Graphics &g) override
    {
        const float density = physScale(g);
        float gl = std::round(glow * 8.0f) / 8.0f;
        if (dfui::stale(cache, cacheScale, density) || gl != cacheGlow) {
            const float sc = dfui::madeAt(cache, cacheScale, density);
            cache = dfui::renderPad(w, h, 700u + (uint32_t)ch * 31u, sc, gl);
            cacheGlow = gl;
            cacheScale = sc;
        }
        g.drawImage(cache, juce::Rectangle<float>(w + 12.0f, h + 12.0f).withCentre(getLocalBounds().toFloat().getCentre()));
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        if (e.mods.isPopupMenu())
            return;
        float v = juce::jlimit(0.35f, 1.0f, 1.05f - 0.6f * (e.position.y - 6.0f) / h);
        proc.hit(ch, v);
        proc.padFlash[ch] = juce::Time::getMillisecondCounter() + 90;
    }
    void update()
    {
        float g = juce::jlimit(0.0f, 1.0f, proc.envNow[ch].load() * 0.9f);
        if (juce::Time::getMillisecondCounter() < proc.padFlash[ch].load())
            g = 1.0f;
        if (std::fabs(g - glow) > 0.06f) {
            glow = g;
            repaint();
        }
    }
};

/* ========================================================================================= Strip === */
/* under each pad: the looper as a slot - a tick for each beat, a mark for each hit, the play head */
struct Panel::Strip : juce::Component
{
    PilsnerProcessor &proc;
    int ch;
    Loop loop;
    float phase = -1.0f;
    int beats = 4;
    Strip(PilsnerProcessor &p, int c, float cx, float cy) : proc(p), ch(c)
    {
        setBounds(juce::Rectangle<float>(cx - 78.0f, cy - 7.0f, 156.0f, 14.0f).getSmallestIntegerContainer());
        setInterceptsMouseClicks(false, false);
    }
    void paint(juce::Graphics &g) override
    {
        auto b = getLocalBounds().toFloat().reduced(3.0f, 2.0f);
        g.setColour(juce::Colour(0xff0d0b09));
        g.fillRoundedRectangle(b, 2.5f);
        g.setColour(juce::Colours::white.withAlpha(0.18f));
        g.drawLine(b.getX() + 2.0f, b.getBottom() + 0.6f, b.getRight() - 2.0f, b.getBottom() + 0.6f, 0.7f);
        auto in = b.reduced(3.0f, 2.0f);
        for (int i = 0; i <= beats; ++i) {
            float x = in.getX() + in.getWidth() * (float)i / (float)beats;
            g.setColour(juce::Colour(0xff4a4034));
            g.fillRect(x - 0.4f, in.getY(), 0.8f, in.getHeight());
        }
        for (int i = 0; i < loop.n; ++i) {
            float x = in.getX() + in.getWidth() * loop.pos[i] / (float)beats;
            g.setColour(LED_AMBER.withAlpha(0.45f + 0.55f * loop.vel[i]));
            g.fillRoundedRectangle(x - 1.2f, in.getY(), 2.4f, in.getHeight(), 0.8f);
        }
        if (phase >= 0.0f) {
            float x = in.getX() + in.getWidth() * phase;
            g.setColour((proc.rec[ch].load() ? LED_RED : LED_GREEN).withAlpha(0.35f));
            g.fillRect(x - 2.5f, in.getY() - 1.0f, 5.0f, in.getHeight() + 2.0f);
            g.setColour(proc.rec[ch].load() ? LED_RED : LED_GREEN);
            g.fillRect(x - 0.7f, in.getY() - 1.0f, 1.4f, in.getHeight() + 2.0f);
        }
    }
    void update()
    {
        Loop l = proc.loopCopy(ch);
        float ph = proc.loopPhase[ch].load();
        int bt = (int)LEN_BEATS[stepOf(P_LP1_LEN + ch, proc.param(P_LP1_LEN + ch)->getValue())];
        bool changed = l.n != loop.n || bt != beats || std::fabs(ph - phase) > 0.002f;
        for (int i = 0; !changed && i < l.n; ++i)
            changed = l.pos[i] != loop.pos[i];
        if (changed) {
            loop = l;
            phase = ph;
            beats = juce::jmax(1, bt);
            repaint();
        }
    }
};

/* ========================================================================================== Jack === */
/* a binding post: brass (an input) or nickel (an output). Drag from it to another to patch; a cable on an input can
 * be pulled off it again (and taken elsewhere); a double click unplugs it, a right click lists its cables. */
struct Panel::Jack : juce::Component
{
    Panel &panel;
    bool output;
    int index;
    juce::Point<float> centre;
    juce::Image cache;
    float cacheScale = 0.0f;
    Jack(Panel &p, bool out, int i, float cx, float cy) : panel(p), output(out), index(i), centre(cx, cy)
    {
        float m = shadowMargin(POST_D);
        setBounds(juce::Rectangle<float>(cx - POST_D * 0.5f - m, cy - POST_D * 0.5f - m, POST_D + 2 * m, POST_D + 2 * m).getSmallestIntegerContainer());
        setMouseCursor(juce::MouseCursor::PointingHandCursor);
    }
    void paint(juce::Graphics &g) override
    {
        const float density = physScale(g);
        if (dfui::stale(cache, cacheScale, density)) {
            const float sc = dfui::bucket(density);
            cache = dfui::renderPost(POST_D, 3000u + (uint32_t)index * 17u + (output ? 900u : 0u), sc, output);
            cacheScale = sc;
        }
        float m = shadowMargin(POST_D);
        g.drawImage(cache, juce::Rectangle<float>(POST_D + 2 * m, POST_D + 2 * m).withCentre(centre - getPosition().toFloat()));
    }
    bool hitTest(int x, int y) override { return (centre - getPosition().toFloat()).getDistanceFrom({(float)x, (float)y}) < POST_D * 0.62f; }
    juce::Point<float> inPanel(const juce::MouseEvent &e) const { return e.getEventRelativeTo(&panel).position; }
    void mouseDown(const juce::MouseEvent &e) override
    {
        if (e.mods.isPopupMenu()) {
            panel.jackMenu(this);
            return;
        }
        panel.beginDrag(this, inPanel(e));
    }
    void mouseDrag(const juce::MouseEvent &e) override
    {
        if (!e.mods.isPopupMenu())
            panel.dragTo(inPanel(e));
    }
    void mouseUp(const juce::MouseEvent &e) override
    {
        if (!e.mods.isPopupMenu())
            panel.endDrag(inPanel(e));
    }
    void mouseDoubleClick(const juce::MouseEvent &e) override
    {
        if (!e.mods.isPopupMenu())
            panel.unplug(this);
    }
};

/* ======================================================================================== Cables === */
/* the cables, over everything: each hangs between its posts (longer ones sag more), an alligator clip on each end,
 * its shadow on the panel. It takes no clicks: the posts under it do. */
struct Panel::Cables : juce::Component
{
    Panel &panel;
    Patch patch;
    bool dragging = false;
    juce::Point<float> dragA, dragB;
    int dragColour = 0;
    explicit Cables(Panel &p) : panel(p)
    {
        setBounds(0, 0, W, H);
        setInterceptsMouseClicks(false, false);
    }
    static void path(juce::Path &p, juce::Point<float> a, juce::Point<float> b, juce::Point<float> &ta, juce::Point<float> &tb)
    {
        float d = a.getDistanceFrom(b);
        float sag = juce::jmin(70.0f, 10.0f + d * 0.11f);
        auto c1 = a + juce::Point<float>((b.x - a.x) * 0.2f, sag), c2 = b + juce::Point<float>((a.x - b.x) * 0.2f, sag);
        p.startNewSubPath(a);
        p.cubicTo(c1, c2, b);
        ta = c1 - a;
        tb = c2 - b;
    }
    /* the clip at p: its steel jaws biting into the pin, its soft PVC boot (a long tapered bottle, as on the
     * original's cables) lying along dir, away from the pin, the cable coming out of its narrow end */
    static void clip(juce::Graphics &g, juce::Point<float> p, juce::Point<float> dir, juce::Colour col)
    {
        float ang = std::atan2(dir.y, dir.x);
        juce::Graphics::ScopedSaveState s(g);
        g.addTransform(juce::AffineTransform::scale(1.25f).rotated(ang).translated(p));
        /* the boot's outline: wide at the jaws, rounded shoulders, tapering to the cable */
        juce::Path boot;
        boot.startNewSubPath(3.0f, -5.4f);
        boot.cubicTo(10.0f, -6.6f, 17.0f, -6.0f, 22.0f, -3.6f);
        boot.cubicTo(26.0f, -2.2f, 30.0f, -1.9f, 33.0f, -1.7f);
        boot.lineTo(33.0f, 1.7f);
        boot.cubicTo(30.0f, 1.9f, 26.0f, 2.2f, 22.0f, 3.6f);
        boot.cubicTo(17.0f, 6.0f, 10.0f, 6.6f, 3.0f, 5.4f);
        boot.cubicTo(1.2f, 4.6f, 1.2f, -4.6f, 3.0f, -5.4f);
        boot.closeSubPath();
        /* its shadow, soft, towards the lower right */
        /* (the world's offset, in the clip's own frame) */
        const float ox = 3.5f, oy = 6.0f, co = std::cos(ang), so = std::sin(ang);
        auto down = juce::AffineTransform::translation(ox * co + oy * so, -ox * so + oy * co);
        for (int i = 0; i < 4; ++i) {
            g.setColour(juce::Colours::black.withAlpha(0.09f));
            g.strokePath(boot, juce::PathStrokeType(1.0f + 2.2f * (float)i), down);
        }
        g.setColour(juce::Colours::black.withAlpha(0.18f));
        g.fillPath(boot, down);
        /* the jaws, out of the boot's wide end: two steel blades with teeth, gripping the pin */
        for (int side = -1; side <= 1; side += 2) {
            juce::Path jaw;
            float sy = (float)side;
            jaw.startNewSubPath(4.0f, 3.2f * sy);
            jaw.lineTo(-3.2f, 1.9f * sy);
            for (int t = 0; t < 4; ++t)
                jaw.lineTo(-3.2f + 1.5f * (float)t + 0.75f, (t % 2 ? 1.9f : 1.1f) * sy);
            jaw.lineTo(4.0f, 0.9f * sy);
            jaw.closeSubPath();
            g.setGradientFill(juce::ColourGradient(juce::Colour(0xfff2f1ee), -2.0f, -3.0f, juce::Colour(0xff5c5a55), 3.0f, 3.0f, false));
            g.fillPath(jaw);
            g.setColour(juce::Colour(0xff26241f));
            g.strokePath(jaw, juce::PathStrokeType(0.35f));
        }
        /* the boot: its colour, shaded as a cylinder across (the light from the upper left), a long glossy streak,
         * a softer one from the lamp, the moulding's seam */
        {
            juce::ColourGradient cg(col.darker(0.9f), 0.0f, -6.6f, col.darker(1.1f), 0.0f, 6.6f, false);
            cg.addColour(0.16, col.brighter(0.25f));
            cg.addColour(0.30, col);
            cg.addColour(0.62, col.darker(0.35f));
            cg.addColour(0.82, col.darker(0.75f));
            g.setGradientFill(cg);
            g.fillPath(boot);
        }
        {
            juce::Path streak;
            streak.startNewSubPath(5.0f, -3.6f);
            streak.cubicTo(11.0f, -4.6f, 17.0f, -4.1f, 21.0f, -2.5f);
            g.setColour(juce::Colours::white.withAlpha(col.getPerceivedBrightness() > 0.75f ? 0.75f : 0.55f));
            g.strokePath(streak, juce::PathStrokeType(1.1f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            juce::Path streak2;
            streak2.startNewSubPath(23.0f, -1.6f);
            streak2.lineTo(31.0f, -1.0f);
            g.setColour(juce::Colours::white.withAlpha(0.3f));
            g.strokePath(streak2, juce::PathStrokeType(0.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            juce::Path lamp;
            lamp.startNewSubPath(8.0f, 3.2f);
            lamp.cubicTo(12.0f, 3.9f, 16.0f, 3.6f, 19.0f, 2.6f);
            g.setColour(juce::Colours::white.withAlpha(0.14f));
            g.strokePath(lamp, juce::PathStrokeType(0.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
        g.setColour(col.darker(1.2f).withAlpha(0.7f));
        g.strokePath(boot, juce::PathStrokeType(0.45f));
        /* (the opening at its wide end: dark, the jaws go in there) */
        g.setColour(juce::Colours::black.withAlpha(0.55f));
        g.fillEllipse(1.6f, -3.6f, 2.6f, 7.2f);
    }
    static void cable(juce::Graphics &g, juce::Point<float> a, juce::Point<float> b, juce::Colour col)
    {
        juce::Path p;
        juce::Point<float> ta, tb;
        path(p, a, b, ta, tb);
        auto norm = [](juce::Point<float> v) {
            float l = v.getDistanceFromOrigin();
            return l > 0.01f ? v / l : juce::Point<float>(0.0f, 1.0f);
        };
        /* the cable leaves the boot's narrow end: its path starts 33 units out along each clip */
        juce::Point<float> na = norm(ta), nb = norm(tb);
        juce::Path wire;
        juce::Point<float> a2 = a + na * 40.0f, b2 = b + nb * 40.0f;
        float d = a2.getDistanceFrom(b2);
        float sag = juce::jmin(70.0f, 8.0f + d * 0.1f);
        wire.startNewSubPath(a2);
        wire.cubicTo(a2 + na * (12.0f + d * 0.15f) + juce::Point<float>(0.0f, sag), b2 + nb * (12.0f + d * 0.15f) + juce::Point<float>(0.0f, sag), b2);
        /* the shadow: soft, several strokes, towards the lower right (it hangs a little above the panel) */
        for (int i = 0; i < 4; ++i) {
            g.setColour(juce::Colours::black.withAlpha(0.07f));
            g.strokePath(wire, juce::PathStrokeType(3.0f + 2.4f * (float)i, juce::PathStrokeType::curved, juce::PathStrokeType::rounded),
                         juce::AffineTransform::translation(5.0f, 10.0f));
        }
        clip(g, a, na, col);
        clip(g, b, nb, col);
        /* the wire: thin PVC, glossy */
        g.setColour(col.darker(0.9f));
        g.strokePath(wire, juce::PathStrokeType(4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour(col);
        g.strokePath(wire, juce::PathStrokeType(3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour(col.brighter(0.3f));
        g.strokePath(wire, juce::PathStrokeType(1.1f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded),
                     juce::AffineTransform::translation(-0.4f, -0.6f));
        g.setColour(juce::Colours::white.withAlpha(col.getPerceivedBrightness() > 0.7f ? 0.7f : 0.45f));
        g.strokePath(wire, juce::PathStrokeType(0.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded),
                     juce::AffineTransform::translation(-0.6f, -0.9f));
    }
    void paint(juce::Graphics &g) override
    {
        for (int i = 0; i < patch.n; ++i) {
            auto *sj = panel.jackOf(true, patch.c[i].src);
            auto *dj = panel.jackOf(false, patch.c[i].dst);
            if (sj && dj)
                cable(g, sj->centre, dj->centre, CABLE[patch.c[i].colour % 8]);
        }
        if (dragging)
            cable(g, dragA, dragB, CABLE[dragColour % 8].withAlpha(0.92f));
    }
    void update()
    {
        Patch p = panel.proc.patchCopy();
        bool same = p.n == patch.n;
        for (int i = 0; same && i < p.n; ++i)
            same = p.c[i].src == patch.c[i].src && p.c[i].dst == patch.c[i].dst && p.c[i].colour == patch.c[i].colour;
        if (!same) {
            patch = p;
            repaint();
        }
    }
};

/* =========================================================================================== Panel === */
Panel::Panel(PilsnerProcessor &p) : proc(p)
{
    setSize(W, H);
    build();
    poll();
    startTimerHz(30);
}

Panel::~Panel() { stopTimer(); }

void Panel::resized() {}

void Panel::build()
{
    uint32_t seed = 11u;
    for (const auto &c : controls()) {
        auto *prm = proc.param(c.param);
        seed = seed * 2654435761u + 977u;
        switch (c.kind) {
        case C_SWITCH: {
            auto *s = add<Switch>(prm, PARAMS[c.param].steps, c.x, c.y, seed);
            switches.push_back(s);
            break;
        }
        case C_LEVEL:
            knobs.push_back(add<Knob>(prm, c.x, c.y, c.param == P_VOLUME ? 54.0f : KD_LEVEL, dfui::KS_WHITE, seed));
            break;
        case C_TEMPO:
            knobs.push_back(add<Knob>(prm, c.x, c.y, 54.0f, dfui::KS_ENCODER, seed));
            break;
        case C_STEPPED:
            knobs.push_back(add<Knob>(prm, c.x, c.y, KD, dfui::KS_SKIRT_WHITE_CAP, seed, PARAMS[c.param].steps));
            break;
        case C_KNOB:
        default:
            knobs.push_back(add<Knob>(prm, c.x, c.y, KD, dfui::KS_SKIRT_WHITE_CAP, seed));
            break;
        }
    }
    /* the channels: REC, CLEAR, the pad, the looper's strip */
    for (int c = 0; c < NCH; ++c) {
        auto *r = add<Btn>(colX(c, 2) - 18.0f, R4 + 2.0f, 300u + (uint32_t)c);
        r->lit = [this, c] { return proc.rec[c].load() ? 1.0f : 0.0f; };
        r->onDown = [this, c] {
            bool on = !proc.rec[c].load();
            proc.rec[c] = on;
            /* (recording wants the loops running: with the host stopped, the panel's own clock starts) */
            if (on && !proc.hostPlaying.load())
                proc.setInternalPlay(true);
        };
        buttons.push_back(r);
        auto *cl = add<Btn>(colX(c, 2) + 18.0f, R4 + 2.0f, 310u + (uint32_t)c);
        cl->onDown = [this, c] { proc.clearLoop(c); };
        buttons.push_back(cl);
        pads.push_back(add<Pad>(proc, c, (SECS[c].x0 + SECS[c].x1) * 0.5f, PAD_Y));
        strips.push_back(add<Strip>(proc, c, (SECS[c].x0 + SECS[c].x1) * 0.5f, STRIP_Y));
    }
    /* CLOCK: the display, RUN, the beat and host LEDs, UNPLUG ALL */
    display = add<Display>(juce::Rectangle<float>(98.0f, 44.0f).withCentre({1140.0f, R2}).getSmallestIntegerContainer());
    runKey = add<Key>(1190.0f, R3, 46.0f, 44.0f, false, 520u);
    runKey->lit = [this] { return proc.internalPlaying() || proc.hostPlaying.load() ? 1.0f : 0.0f; };
    runKey->onDown = [this] { proc.setInternalPlay(!proc.internalPlaying()); };
    auto *beat = add<Led>(1090.0f, R4);
    beat->level = [this] { return proc.srcNow[S_CLK4].load(); };
    leds.push_back(beat);
    auto *host = add<Led>(1190.0f, R4);
    host->level = [this] { return proc.hostPlaying.load() ? 1.0f : 0.0f; };
    leds.push_back(host);
    auto *unplugAll = add<Btn>(1140.0f, PAD_Y + 4.0f, 330u);
    unplugAll->onDown = [this] { proc.clearCables(); };
    buttons.push_back(unplugAll);
    /* WIRRWARR: its register (eight LEDs), its gates, the LFO */
    for (int i = 0; i < 8; ++i) {
        auto *l = add<Led>(1331.0f + 9.0f * (float)i, R2 + 2.0f);
        l->level = [this, i] {
            int v = (int)std::lround((proc.srcNow[S_WR_CV1].load() + 1.0f) * 127.5f);
            return ((v >> (7 - i)) & 1) ? 1.0f : 0.0f;
        };
        l->small = true;
        leds.push_back(l);
    }
    const int LS[3] = {S_WR_G1, S_WR_G2, S_LFO};
    for (int i = 0; i < 3; ++i) {
        auto *l = add<Led>(1272.0f + 44.0f * (float)i, R4);
        int s = LS[i];
        l->level = [this, s] { return s == S_LFO ? (proc.srcNow[s].load() + 1.0f) * 0.5f : proc.srcNow[s].load(); };
        leds.push_back(l);
    }
    /* the patch field */
    for (const auto &pt : posts())
        jacks.push_back(add<Jack>(*this, pt.output, pt.index, pt.x, pt.y));
    cables = add<Cables>(*this);
    cables->toFront(false);
}

void Panel::poll()
{
    /* the window has come to rest: everything made again at its new size */
    const bool moving = sharp.moving || dfui::inMotion();
    if (wasMoving && !moving)
        repaint();
    wasMoving = moving;
    for (auto *b : buttons)
        b->update();
    for (auto *l : leds)
        l->update();
    for (auto *p : pads)
        p->update();
    for (auto *s : strips)
        s->update();
    runKey->update();
    display->show(juce::String((int)std::lround(proc.bpmNow.load())));
    cables->update();
}

/* ------------------------------------------------------------------------------------ patching */
Panel::Jack *Panel::jackAt(juce::Point<float> p) const
{
    Jack *best = nullptr;
    float bd = POST_D * 0.9f;
    for (auto *j : jacks) {
        float d = j->centre.getDistanceFrom(p);
        if (d < bd)
            bd = d, best = j;
    }
    return best;
}

Panel::Jack *Panel::jackOf(bool output, int index) const
{
    for (auto *j : jacks)
        if (j->output == output && j->index == index)
            return j;
    return nullptr;
}

juce::Point<float> Panel::jackCentre(bool output, int index) const
{
    auto *j = jackOf(output, index);
    return j != nullptr ? j->centre : juce::Point<float>();
}

juce::Point<float> Panel::padCentre(int ch) const
{
    return ch >= 0 && ch < (int)pads.size() ? pads[(size_t)ch]->getBounds().toFloat().getCentre() : juce::Point<float>();
}

namespace
{
Panel::Jack *dragFrom = nullptr;
}

void Panel::beginDrag(Jack *from, juce::Point<float> at)
{
    dragFrom = from;
    cables->dragColour = (int)(juce::Time::getMillisecondCounter() / 7u) % 8;
    if (!from->output) {
        /* a cable on this input: its end comes off with the drag (its other end stays where it is) */
        Patch p = proc.patchCopy();
        for (int i = p.n - 1; i >= 0; --i)
            if (p.c[i].dst == from->index) {
                dragFrom = jackOf(true, p.c[i].src);
                cables->dragColour = p.c[i].colour;
                proc.removeCable(i);
                cables->update();
                break;
            }
    }
    if (dragFrom == nullptr)
        return;
    cables->dragging = true;
    cables->dragA = dragFrom->centre;
    cables->dragB = at;
    cables->repaint();
}

void Panel::dragTo(juce::Point<float> at)
{
    if (!cables->dragging)
        return;
    auto *j = jackAt(at);
    cables->dragB = j != nullptr && j->output != dragFrom->output ? j->centre : at;
    cables->repaint();
}

void Panel::endDrag(juce::Point<float> at)
{
    if (!cables->dragging)
        return;
    cables->dragging = false;
    auto *j = jackAt(at);
    if (j != nullptr && dragFrom != nullptr && j->output != dragFrom->output) {
        int s = dragFrom->output ? dragFrom->index : j->index, d = dragFrom->output ? j->index : dragFrom->index;
        proc.addCable(s, d);
    }
    dragFrom = nullptr;
    cables->update();
    cables->repaint();
}

void Panel::unplug(Jack *j)
{
    Patch p = proc.patchCopy();
    for (int i = p.n - 1; i >= 0; --i)
        if ((j->output && p.c[i].src == j->index) || (!j->output && p.c[i].dst == j->index))
            proc.removeCable(i);
    cables->update();
}

void Panel::jackMenu(Jack *j)
{
    juce::PopupMenu m;
    m.addSectionHeader(j->output ? juce::String(SRC_NAME[j->index]) + "  (output)" : juce::String(DST_NAME[j->index]) + "  (input)");
    Patch p = proc.patchCopy();
    int n = 0;
    for (int i = 0; i < p.n; ++i)
        if ((j->output && p.c[i].src == j->index) || (!j->output && p.c[i].dst == j->index)) {
            m.addItem(1 + i, juce::String("Unplug  ") + SRC_NAME[p.c[i].src] + juce::String::fromUTF8("  \xe2\x86\x92  ") + DST_NAME[p.c[i].dst]);
            ++n;
        }
    if (n == 0)
        m.addItem(-1, j->output ? "Drag from here to an input to patch" : "Drag from an output to here to patch", false);
    else
        m.addItem(1000, "Unplug all here");
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(j), [this, j](int r) {
        if (r == 1000)
            unplug(j);
        else if (r >= 1)
            proc.removeCable(r - 1);
        cables->update();
    });
}

/* ------------------------------------------------------------------------------------ the picture */
juce::Image Panel::makeBackground(juce::Rectangle<float> area, float sc)
{
    std::vector<juce::Point<float>> hot;
    for (auto *k : knobs)
        hot.push_back(k->getBounds().toFloat().getCentre());
    for (auto *p : pads)
        hot.push_back(p->getBounds().toFloat().getCentre());
    for (auto *j : jacks)
        hot.push_back(j->centre);
    /* the coat: deep red enamel over the controls, black over the patch field, the frame slate blue-grey */
    auto &zs = dfui::faceZones();
    zs.base[0] = 0.40f, zs.base[1] = 0.47f, zs.base[2] = 0.54f;
    zs.zones.clear();
    zs.zones.push_back({juce::Rectangle<float>(SECS[0].x0, NAMES_Y1, SECS[6].x1 - SECS[0].x0, FIELD_Y1 - NAMES_Y1), {0.60f, 0.075f, 0.06f}});
    zs.zones.push_back({juce::Rectangle<float>(SECS[0].x0, PATCH_Y0, SECS[6].x1 - SECS[0].x0, PATCH_Y1 - PATCH_Y0), {0.075f, 0.07f, 0.068f}});
    juce::Image img = dfui::renderFace((float)W, (float)H, sc, hot, area);
    dfui::addFingerprints(img, sc, {{165, 420}, {640, 410}, {1150, 270}, {900, 190}, {1480, 360}, {420, 300}, {1300, 120},
                                    {300, 700}, {980, 590}, {700, 560}, {1360, 720}, {120, 600}}, 91u, area.getTopLeft());

    juce::Image ink(juce::Image::ARGB, img.getWidth(), img.getHeight(), true);
    {
        juce::Graphics g(ink);
        g.addTransform(juce::AffineTransform::translation(-area.getX(), -area.getY()).scaled(sc));
        const float L0 = SECS[0].x0, L1 = SECS[6].x1;
        /* the names' band: the sections' names in white, a line between them */
        for (int i = 0; i < 7; ++i) {
            const Sec &s = SECS[i];
            text(g, s.name, (s.x0 + s.x1) * 0.5f, (NAMES_Y0 + NAMES_Y1) * 0.5f + 1.0f, 15.0f, CREAM, true, s.x1 - s.x0);
            if (i > 0) {
                g.setColour(CREAM.withAlpha(0.6f));
                g.drawLine(s.x0, NAMES_Y0 + 4.0f, s.x0, NAMES_Y1 - 4.0f, 1.2f);
                g.setColour(INK);
                g.drawLine(s.x0, NAMES_Y1 + 6.0f, s.x0, FIELD_Y1 - 6.0f, 1.2f);
            }
        }
        g.setColour(INK);
        /* the shapers' band in each channel; LFO, OUT */
        for (int c = 0; c < NCH; ++c) {
            float x0 = SECS[c].x0 + 10.0f, x1 = SECS[c].x1 - 10.0f;
            g.drawLine(x0, SHAPER_Y, x0 + 70.0f, SHAPER_Y, 1.0f);
            g.drawLine(x1 - 70.0f, SHAPER_Y, x1, SHAPER_Y, 1.0f);
            text(g, "SHAPER " + juce::String(c + 1), (x0 + x1) * 0.5f, SHAPER_Y, 11.5f, INK, true, 110.0f);
        }
        text(g, "LFO", 1320.0f, SHAPER_Y, 11.5f, INK, true, 60.0f);
        g.drawLine(1250.0f, SHAPER_Y, 1300.0f, SHAPER_Y, 1.0f);
        g.drawLine(1340.0f, SHAPER_Y, 1390.0f, SHAPER_Y, 1.0f);
        /* the legends over the controls, their scales */
        for (const auto &c : controls()) {
            const ParamDef &d = PARAMS[c.param];
            float dia = c.kind == C_LEVEL ? (c.param == P_VOLUME ? 54.0f : KD_LEVEL) : (c.kind == C_TEMPO ? 54.0f : KD);
            float ly = c.y - dia * 0.5f - 14.0f;
            if (c.kind == C_SWITCH)
                ly = c.y - 34.0f;
            if (c.kind == C_STEPPED)
                ly = c.y - dia * 0.5f - 21.0f;
            text(g, d.label, c.x, ly, 11.5f, INK, true, 82.0f);
            if (c.kind == C_SWITCH) {
                juce::String first = d.choices[0], last = d.choices[d.steps - 1];
                text(g, first, c.x + 27.0f, c.y - 11.0f, 9.5f, INK_SOFT, true, 40.0f);
                text(g, last, c.x + 27.0f, c.y + 17.0f, 9.5f, INK_SOFT, true, 40.0f);
                if (d.steps == 3)
                    text(g, d.choices[1], c.x + 28.0f, c.y + 3.0f, 9.5f, INK_SOFT, true, 40.0f);
            } else if (c.kind == C_STEPPED) {
                for (int k = 0; k < d.steps; ++k) {
                    float a = ((float)k / (float)(d.steps - 1) * 2.0f - 1.0f) * KNOB_ARC;
                    juce::String t = c.param == P_WR_RATE ? juce::String(WR_RATE_NAME[k]).replace("1/", "") : juce::String(LEN_NAME[k]);
                    float rr = c.param == P_WR_RATE ? 29.0f : 27.0f;
                    g.setColour(INK);
                    g.setFont(font(8.6f, true));
                    g.drawText(t, juce::Rectangle<float>(24.0f, 10.0f).withCentre({c.x + std::sin(a) * rr, c.y + 1.0f - std::cos(a) * rr}),
                               juce::Justification::centred, false);
                }
            } else {
                float r0 = dia * 0.5f + 3.5f;
                for (int k = 0; k <= 10; ++k) {
                    float a = ((float)k / 10.0f * 2.0f - 1.0f) * KNOB_ARC;
                    float r1 = r0 + ((k == 0 || k == 5 || k == 10) ? 4.0f : 2.4f);
                    g.drawLine(c.x + std::sin(a) * r0, c.y + 1.0f - std::cos(a) * r0, c.x + std::sin(a) * r1, c.y + 1.0f - std::cos(a) * r1, 0.9f);
                }
                if (d.kind == K_BIPOLAR) {
                    text(g, "-", c.x - r0 - 3.0f, c.y + r0 * 0.6f + 4.0f, 11.0f, INK, true, 12.0f);
                    text(g, "+", c.x + r0 + 3.0f, c.y + r0 * 0.6f + 4.0f, 11.0f, INK, true, 12.0f);
                }
            }
        }
        /* the channels' buttons, the pads' notes */
        for (int c = 0; c < NCH; ++c) {
            text(g, "REC", colX(c, 2) - 18.0f, R4 - 22.0f, 10.5f, INK, true, 40.0f);
            text(g, "CLEAR", colX(c, 2) + 18.0f, R4 - 22.0f, 10.5f, INK, true, 44.0f);
            text(g, juce::String("NOTE ") + juce::String(CH_NOTE[c]), SECS[c].x1 - 30.0f, PAD_Y - 32.0f, 8.5f, INK_SOFT, true, 60.0f);
        }
        /* CLOCK */
        text(g, "BPM", 1140.0f, R2 - 31.0f, 11.5f, INK, true, 60.0f);
        text(g, "RUN", 1190.0f, R3 - 34.0f, 11.5f, INK, true, 60.0f);
        text(g, "BEAT", 1090.0f, R4 - 16.0f, 11.0f, INK, true, 60.0f);
        text(g, "HOST", 1190.0f, R4 - 16.0f, 11.0f, INK, true, 60.0f);
        text(g, "UNPLUG ALL", 1140.0f, PAD_Y - 16.0f, 11.0f, INK, true, 100.0f);
        /* WIRRWARR */
        text(g, "REGISTER", 1362.0f, R2 - 16.0f, 10.5f, INK, true, 80.0f);
        const char *LL[3] = {"GATE A", "GATE B", "LFO"};
        for (int i = 0; i < 3; ++i)
            text(g, LL[i], 1272.0f + 44.0f * (float)i, R4 - 16.0f, 10.0f, INK, true, 50.0f);

        /* the patch field: the columns' names, each post's name under it (the outputs' in a white box) */
        for (int i = 0; i < 7; ++i) {
            const Sec &s = SECS[i];
            if (i > 0) {
                g.setColour(CREAM.withAlpha(0.35f));
                g.drawLine(s.x0, PATCH_Y0 + 10.0f, s.x0, PATCH_Y1 - 10.0f, 1.0f);
            }
            text(g, s.name, (s.x0 + s.x1) * 0.5f, PATCH_Y0 + 20.0f, 13.0f, BRASS, true, s.x1 - s.x0);
        }
        g.setColour(BRASS.withAlpha(0.7f));
        g.drawLine(L0 + 4.0f, PATCH_Y0 + 36.0f, L1 - 4.0f, PATCH_Y0 + 36.0f, 0.9f);
        for (const auto &pt : posts()) {
            juce::String nm = postName(pt.output, pt.index);
            float ty = pt.y + 31.0f;
            if (pt.output) {
                g.setFont(font(10.5f, true));
                float tw = juce::GlyphArrangement::getStringWidth(g.getCurrentFont(), nm) + 10.0f;
                auto r = juce::Rectangle<float>(juce::jmax(tw, 34.0f), 14.0f).withCentre({pt.x, ty});
                g.setColour(CREAM);
                g.fillRoundedRectangle(r, 2.0f);
                text(g, nm, pt.x, ty + 0.5f, 10.5f, juce::Colour(0xff141210), true, 60.0f);
            } else
                text(g, nm, pt.x, ty, 10.5f, CREAM, true, 60.0f);
        }
        /* the help, where there is room */
        text(g, "OUT  (in a box)", 1480.0f, IN_Y - 14.0f, 10.5f, CREAM_SOFT, true, 150.0f);
        text(g, juce::String::fromUTF8("\xe2\x86\x92  IN"), 1480.0f, IN_Y + 2.0f, 10.5f, CREAM_SOFT, true, 150.0f);
        text(g, "drag to patch", 1480.0f, IN_Y + 18.0f, 10.0f, CREAM_SOFT, true, 150.0f);
        text(g, "double-click: unplug", 1480.0f, OUT2_Y - 8.0f, 9.5f, CREAM_SOFT, true, 150.0f);
        text(g, "right-click: cables", 1480.0f, OUT2_Y + 8.0f, 9.5f, CREAM_SOFT, true, 150.0f);
        for (int c = 0; c < NCH; ++c)
            text(g, "TRIG: LOOP " + juce::String(c + 1) + " when free", (SECS[c].x0 + SECS[c].x1) * 0.5f, OUT2_Y, 9.5f, CREAM_SOFT, true, 200.0f);
        text(g, "CLOCK IN: RATE when free", 1320.0f, IN_Y + 44.0f, 9.0f, CREAM_SOFT, true, 160.0f);

        /* the maker and the name, on the slate */
        text(g, "swtdr34mz", 130.0f, H - 36.0f, 15.0f, CREAM, true, 200.0f);
        text(g, "ORGANISMIC DRUM MACHINE", 150.0f, H - 19.0f, 9.5f, CREAM_SOFT, true, 260.0f);
        {
            g.setFont(font(34.0f, true));
            juce::String a = "PILSNER", b = "-23";
            float wa = juce::GlyphArrangement::getStringWidth(g.getCurrentFont(), a);
            g.setFont(font(34.0f, false));
            float wb = juce::GlyphArrangement::getStringWidth(g.getCurrentFont(), b);
            float x = L1 - wa - wb, y = H - 50.0f;
            g.setColour(CREAM);
            g.setFont(font(34.0f, true));
            g.drawText(a, juce::Rectangle<float>(x, y, wa + 2.0f, 40.0f), juce::Justification::centredLeft, false);
            g.setFont(font(34.0f, false));
            g.drawText(b, juce::Rectangle<float>(x + wa, y, wb + 4.0f, 40.0f), juce::Justification::centredLeft, false);
            g.drawLine(x, H - 12.0f, L1, H - 12.0f, 1.2f);
        }
        text(g, "ORGANISMIC DRUM MACHINE", 800.0f, H - 28.0f, 9.5f, CREAM_SOFT, true, 400.0f);
    }
    {
        /* the print's wear: thinner where fingers rub, never gone */
        juce::Image::BitmapData bd(ink, juce::Image::BitmapData::readWrite);
        for (int y = 0; y < ink.getHeight(); ++y)
            for (int x = 0; x < ink.getWidth(); ++x) {
                auto c = bd.getPixelColour(x, y);
                if (c.getAlpha() == 0)
                    continue;
                float ux = area.getX() + (float)x / sc, uy = area.getY() + (float)y / sc;
                float n = 0.5f + 0.5f * std::sin(ux * 0.11f + std::sin(uy * 0.07f) * 3.0f) * std::sin(uy * 0.13f + ux * 0.02f);
                int px = (int)(ux * 2.0f), py = (int)(uy * 2.0f);
                float speck = (float)((juce::uint32)((juce::uint32)px * 73856093u ^ (juce::uint32)py * 19349663u) % 1000u) / 1000.0f;
                float keep = 0.9f + 0.1f * n - (speck > 0.996f ? 0.35f : 0.0f);
                bd.setPixelColour(x, y, c.withMultipliedAlpha(juce::jlimit(0.3f, 1.0f, keep)));
            }
    }
    juce::Graphics g(img);
    g.drawImageAt(ink, 0, 0);
    g.addTransform(juce::AffineTransform::translation(-area.getX(), -area.getY()).scaled(sc));
    {
        /* the dirt round each knob's foot and each post, uneven */
        uint32_t ds = 555u;
        auto ringAt = [&](juce::Point<float> c, float rad, float strength) {
            float j = dfui::jitter(ds, 1), k = dfui::jitter(ds, 2);
            ds = ds * 1664525u + 1013904223u;
            juce::ColourGradient cg(juce::Colour(0x00000000), c.x + j * 2.0f, c.y + k * 2.0f, juce::Colour(0x00000000), c.x + j * 2.0f + rad + 9.0f, c.y, true);
            cg.addColour(rad / (rad + 9.0f), juce::Colour::fromFloatRGBA(0.17f, 0.12f, 0.05f, 0.0f));
            cg.addColour((rad + 1.5f) / (rad + 9.0f), juce::Colour::fromFloatRGBA(0.17f, 0.12f, 0.05f, strength * (0.7f + 0.3f * j)));
            g.setGradientFill(cg);
            g.fillEllipse(juce::Rectangle<float>((rad + 9.0f) * 2.0f, (rad + 9.0f) * 2.0f).withCentre(c.translated(j * 2.0f, k * 2.0f)));
        };
        for (auto *k : knobs)
            ringAt(k->getBounds().toFloat().getCentre(), k->d * 0.5f, 0.3f);
        for (auto *sw : switches)
            ringAt(sw->sw, 7.6f * Switch::SIZE, 0.16f);
    }
    auto metal = juce::Rectangle<float>(dfui::WOOD, 0.0f, (float)W - 2.0f * dfui::WOOD, (float)H);
    dfui::drawScratches(g, metal, 80, 4321u, true);
    dfui::drawDust(g, metal, 1700, 1234u, sc);
    return img;
}

void Panel::paint(juce::Graphics &g)
{
    const float density = physScale(g);
    /* (the window being dragged larger or zoomed: everything only stretched until it rests - poll() then has it all
     * made again, sharp, on all cores) */
    if (sharp.moving || (lastDensity > 0.0f && std::fabs(density - lastDensity) > 0.001f))
        dfui::markMotion();
    lastDensity = density;
    /* (under a zoom the whole picture stays the size it has without it - the rest lies under the shade; only the
     * section is made again, sharp) */
    const float full = dfui::bucket(juce::jlimit(0.5f, 3.0f, sharp.full(density)));
    if (bg.isNull() || (!dfui::inMotion() && std::fabs(full - bgScale) > 0.01f)) {
        bgScale = full;
        bg = makeBackground({0.0f, 0.0f, (float)W, (float)H}, full);
    }
    g.drawImage(bg, getLocalBounds().toFloat());
    sharp.draw(g, density, bgScale, [this](juce::Graphics &zg, float zd) {
        auto part = sharp.r.expanded(4.0f).getIntersection({0.0f, 0.0f, (float)W, (float)H});
        auto img = makeBackground(part, juce::jmin(zd, 6.0f));
        zg.drawImage(img, part);
    }, dfui::inMotion());
}

std::vector<szoom::Section> Panel::zoomSections() const
{
    std::vector<szoom::Section> v;
    for (const auto &s : SECS) {
        auto area = juce::Rectangle<float>(s.x0, NAMES_Y0, s.x1 - s.x0, FIELD_Y1 - NAMES_Y0);
        auto tab = szoom::tabFor(s.name, font(15.0f, true), s.x0, NAMES_Y0 + 4.0f, 18.0f, juce::Justification::horizontallyCentred, s.x1 - s.x0);
        v.push_back({area, tab});
    }
    /* the patch field: each column's half, by its name */
    for (const auto &s : SECS) {
        auto area = juce::Rectangle<float>(s.x0, PATCH_Y0, s.x1 - s.x0, PATCH_Y1 - PATCH_Y0);
        auto tab = szoom::tabFor(s.name, font(13.0f, true), s.x0, PATCH_Y0 + 10.0f, 16.0f, juce::Justification::horizontallyCentred, s.x1 - s.x0);
        v.push_back({area, tab});
    }
    return v;
}

/* ------------------------------------------------------------------------------------ the checks */
std::vector<juce::Rectangle<float>> Panel::controlBounds() const
{
    std::vector<juce::Rectangle<float>> v;
    for (auto *k : knobs)
        v.push_back(juce::Rectangle<float>(k->d, k->d).withCentre(k->getBounds().toFloat().getCentre()));
    for (auto *s : switches)
        v.push_back(juce::Rectangle<float>(24.0f, 40.0f).withCentre(s->sw));
    for (auto *b : buttons)
        v.push_back(juce::Rectangle<float>(b->w, b->h).withCentre(b->getBounds().toFloat().getCentre()));
    for (auto *p : pads)
        v.push_back(juce::Rectangle<float>(p->w, p->h).withCentre(p->getBounds().toFloat().getCentre()));
    for (auto *j : jacks)
        v.push_back(juce::Rectangle<float>(POST_D, POST_D).withCentre(j->centre));
    v.push_back(display->getBounds().toFloat());
    v.push_back(juce::Rectangle<float>(runKey->w, runKey->h).withCentre(runKey->getBounds().toFloat().getCentre()));
    return v;
}

std::vector<juce::String> Panel::overlaps() const
{
    std::vector<juce::Rectangle<float>> labels;
    {
        juce::Image tiny(juce::Image::ARGB, 8, 8, true);
        printed = &labels;
        const_cast<Panel *>(this)->makeBackground({0.0f, 0.0f, 8.0f, 8.0f}, 1.0f);
        printed = nullptr;
    }
    auto ctl = controlBounds();
    std::vector<juce::String> out;
    auto name = [](const juce::Rectangle<float> &r) { return r.toNearestInt().toString(); };
    for (size_t i = 0; i < ctl.size(); ++i)
        for (size_t k = i + 1; k < ctl.size(); ++k)
            if (ctl[i].reduced(1.0f).intersects(ctl[k].reduced(1.0f)))
                out.push_back("control " + name(ctl[i]) + " / control " + name(ctl[k]));
    for (auto &l : labels)
        for (auto &c : ctl)
            if (l.reduced(1.0f).intersects(c.reduced(1.0f)))
                out.push_back("label " + name(l) + " / control " + name(c));
    for (size_t i = 0; i < labels.size(); ++i)
        for (size_t k = i + 1; k < labels.size(); ++k)
            if (labels[i].reduced(1.0f).intersects(labels[k].reduced(1.0f)))
                out.push_back("label " + name(labels[i]) + " / label " + name(labels[k]));
    return out;
}

juce::AudioProcessorParameter *Panel::tipParam(juce::Component &c, juce::String &label)
{
    if (auto *k = dynamic_cast<Knob *>(&c)) return k->param;
    if (auto *s = dynamic_cast<Switch *>(&c)) return s->param;
    return nullptr;
}

} // namespace plui
