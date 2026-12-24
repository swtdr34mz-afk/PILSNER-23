/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (PILSNER-23) */
#include "Panel.h"
#include "../SwtdGesture.h"
#include "Render.h"
#include "BinaryData.h"
#include <cmath>
#include <map>
#include <tuple>
#include "../../common/SwtdPicture.h"

using namespace pl;

namespace plui
{
/* The fonts and the parts' pictures: held while a window is open (Shared, through a juce::SharedResourcePointer),
 * let go with the last one - never in statics, which live until the host unloads the plugin's library and are only
 * then torn down (FL Studio hung there on closing, waiting on the system's font service). */
Shared::Shared()
    : semi(juce::Typeface::createSystemTypefaceFor(BinaryData::OrbitronSemiBold_ttf, BinaryData::OrbitronSemiBold_ttfSize)),
      bold(juce::Typeface::createSystemTypefaceFor(BinaryData::OrbitronBold_ttf, BinaryData::OrbitronBold_ttfSize)),
      skin(readSkin())
{
}
juce::File Shared::skinFile()
{
    return juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory).getChildFile("PILSNER-23").getChildFile("colour.txt");
}
int Shared::readSkin()
{
    auto f = skinFile();
    return f.existsAsFile() ? juce::jlimit(0, look::NSKIN - 1, f.loadFileAsString().trim().getIntValue()) : (int)look::GRAPHITE;
}
void Shared::setSkin(int s)
{
    skin = juce::jlimit(0, look::NSKIN - 1, s);
    auto f = skinFile();
    f.getParentDirectory().createDirectory();
    f.replaceWithText(juce::String(skin));
}

juce::Font font(float size, bool bold)
{
    juce::SharedResourcePointer<Shared> sh;
    return juce::Font(juce::FontOptions(bold ? sh->bold : sh->semi).withHeight(size));
}

namespace
{
const juce::Colour LED_RED(0xffff2a14), LED_AMBER(0xffff9a2a), LED_GREEN(0xff39f06a);
constexpr float KNOB_ARC = 2.618f;            /* +-150 degrees */

/* ---- the layout: one grid. The black frame runs round and between the sections; the four channels are equally wide,
 * their knobs in two columns, their pins between them; the rows are the same in every channel. */
constexpr float LINE = 8.0f;
constexpr float X0 = 34.0f, X1 = 246.0f, CW = 255.0f, X5 = X1 + 4.0f * CW, X6 = 1566.0f;
constexpr float Y0 = 34.0f, YT = 252.0f, YB = 1010.0f;
constexpr float YF = 490.0f, YL = 800.0f;                 /* the right column: FX to here, the LFO to here; the left one: WIRRWARR to YL */
constexpr float ROW[5] = {316.0f, 432.0f, 548.0f, 664.0f, 780.0f};
constexpr float COL = 66.0f;                              /* a knob's column, from its channel's middle */
constexpr float LOOPER_Y = 868.0f, PLATE_Y = 939.0f;
constexpr float WD = 62.0f, BD = 70.0f, PLATE_D = 48.0f, PIN_D = 18.0f;
constexpr float SMALL = 16.5f, PRINT = 18.5f;             /* the legends: at pins and switches, at knobs */
constexpr float LX = (X0 + X1) * 0.5f, RX = (X5 + X6) * 0.5f;
constexpr float chX(int c) { return X1 + CW * ((float)c + 0.5f); }

struct Sec {
    const char *name;
    juce::Rectangle<float> r;             /* from line to line */
};
std::vector<Sec> sections()
{
    auto R = [](float x0, float y0, float x1, float y1) { return juce::Rectangle<float>(x0, y0, x1 - x0, y1 - y0); };
    return {{"WIRRWARR", R(X0, Y0, X1, YL)},
            {"RUN", R(X0, YL, X1, YB)},
            {"CLOCK", R(X1, Y0, X1 + CW, YT)},
            {"LOOPS", R(X1 + CW, Y0, X1 + 3 * CW, YT)},
            {"MASTER", R(X1 + 3 * CW, Y0, X5, YT)},
            {"BD", R(X1, YT, X1 + CW, YB)},
            {"BASS", R(X1 + CW, YT, X1 + 2 * CW, YB)},
            {"SNARE", R(X1 + 2 * CW, YT, X1 + 3 * CW, YB)},
            {"HATS", R(X1 + 3 * CW, YT, X5, YB)},
            {"FX", R(X5, Y0, X6, YF)},
            {"LFO", R(X5, YF, X6, YL)},
            {"CABLES", R(X5, YL, X6, YB)}};
}
float physScale(juce::Graphics &g) { return g.getInternalContext().getPhysicalPixelScaleFactor(); }

/* (the printed legends' boxes, gathered while the print is drawn: for the overlap check) */
std::vector<juce::Rectangle<float>> *printed = nullptr;

float textWidth(const juce::String &s, float size, bool bold) { return juce::GlyphArrangement::getStringWidth(font(size, bold), s); }

/* a legend, centred on cx, cy; squeezed a little, never cut, where the place is narrow */
void text(juce::Graphics &g, const juce::String &s, float cx, float cy, float size, juce::Colour c, bool bold = true, float w = 160.0f)
{
    g.setColour(c);
    auto f = font(size, bold);
    const float tw0 = juce::GlyphArrangement::getStringWidth(f, s);
    if (tw0 > w && tw0 > 0.0f) f = f.withHorizontalScale(juce::jmax(0.75f, w / tw0));
    g.setFont(f);
    g.drawText(s, juce::Rectangle<float>(cx - w * 0.5f - 10.0f, cy - size, w + 20.0f, size * 2.0f), juce::Justification::centred, false);
    if (printed != nullptr)
        printed->push_back(juce::Rectangle<float>(juce::jmin(tw0, juce::jmax(w, tw0 * 0.75f)), size * 0.74f).withCentre({cx, cy}));
}

enum CtlKind { C_WHITE, C_BLACK, C_STEPPED, C_SWITCH };
struct Ctl {
    int param;
    float x, y;
    CtlKind kind;
    float d;
    const char *label;             /* (another legend than the parameter's own) */
};
std::vector<Ctl> controls()
{
    std::vector<Ctl> v;
    const int A[NCH] = {P_BD_TUNE, P_BS_TUNE, P_SD_TUNE, P_HH_TUNE};
    const int VO[NCH][3] = {{P_BD_PUNCH, P_BD_CLICK, P_BD_DRIVE}, {P_BS_WAVE, P_BS_CUTOFF, P_BS_RES}, {P_SD_TONE, P_SD_SNAP, P_SD_RATTLE}, {P_HH_METAL, P_HH_COLOR, P_HH_MODE}};
    const char *LEN[NCH] = {"BD", "BASS", "SNARE", "HATS"};
    for (int c = 0; c < NCH; ++c) {
        const float l = chX(c) - COL, r = chX(c) + COL;
        v.push_back({A[c], l, ROW[0], C_WHITE, WD, nullptr});
        v.push_back({P_BD_FM + 6 * c, r, ROW[0], C_WHITE, WD, nullptr});
        v.push_back({VO[c][0], l, ROW[1], C_WHITE, WD, nullptr});
        v.push_back({VO[c][1], r, ROW[1], C_WHITE, WD, nullptr});
        v.push_back({VO[c][2], l, ROW[2], c == CH_HH ? C_SWITCH : C_WHITE, WD, c == CH_HH ? "MODE" : nullptr});
        v.push_back({P_SH1_CYCLE + 3 * c, r, ROW[2], C_SWITCH, WD, nullptr});
        v.push_back({P_SH1_DECAY + 3 * c, l, ROW[3], C_WHITE, WD, nullptr});
        v.push_back({P_SH1_SUSTAIN + 3 * c, r, ROW[3], C_WHITE, WD, nullptr});
        v.push_back({P_BD_LEVEL + c, l, ROW[4], C_WHITE, WD, nullptr});
        v.push_back({P_BD_SEND + 6 * c, r, ROW[4], C_WHITE, WD, nullptr});
        v.push_back({P_LP1_LEN + c, 548.0f + 92.0f * (float)c, 186.0f, C_STEPPED, 46.0f, LEN[c]});
    }
    v.push_back({P_QUANT, 942.0f, 184.0f, C_SWITCH, WD, nullptr});
    v.push_back({P_TEMPO, chX(0) - COL, 184.0f, C_BLACK, BD, nullptr});
    v.push_back({P_DRIVE, chX(3) - COL, 184.0f, C_BLACK, BD, nullptr});
    v.push_back({P_VOLUME, chX(3) + COL, 184.0f, C_BLACK, BD, nullptr});
    v.push_back({P_WR_BITS, LX, 330.0f, C_SWITCH, WD, nullptr});
    v.push_back({P_WR_RATE, LX, 528.0f, C_STEPPED, WD, nullptr});
    v.push_back({P_WR_CHAOS, LX, 680.0f, C_WHITE, WD, nullptr});
    v.push_back({P_DLY_TIME, RX - 72.0f, 110.0f, C_BLACK, BD * 1.1f, nullptr});
    v.push_back({P_DLY_FDBK, RX + 72.0f, 110.0f, C_BLACK, BD * 1.1f, nullptr});
    v.push_back({P_DLY_MIX, RX, 248.0f, C_BLACK, BD * 1.1f, nullptr});
    v.push_back({P_REV_SIZE, RX - 72.0f, 386.0f, C_BLACK, BD * 1.1f, nullptr});
    v.push_back({P_REV_MIX, RX + 72.0f, 386.0f, C_BLACK, BD * 1.1f, nullptr});
    v.push_back({P_LFO_RATE, RX - 72.0f, 580.0f, C_WHITE, WD, nullptr});
    v.push_back({P_LFO_SHAPE, RX, 706.0f, C_SWITCH, WD, nullptr});
    return v;
}
/* a knob's name, under it */
juce::String nameOf(const Ctl &c) { return c.label != nullptr ? juce::String(c.label) : juce::String(PARAMS[c.param].label); }
float nameY(const Ctl &c) { return c.y + c.d * 0.5f + (c.kind == C_BLACK ? 13.0f : c.d < 50.0f ? 12.0f : c.param == P_WR_RATE ? 32.0f : 14.0f); }
float nameW(const Ctl &c) { return c.param == P_WR_RATE ? 116.0f : c.d < 50.0f ? 88.0f : 100.0f; }
/* (light print on a dark coat: what stands in a part's shadow is printed once more above it, so it stays readable) */
bool lightPrint(int skin) { return look::colours(skin).legend.getPerceivedBrightness() > 0.5f; }
constexpr float TOGGLE = 1.2f;                             /* (the toggles drawn a fifth larger than modelled) */
/* where a switch's position's name is printed: in a row under it, the row's middle under the switch */
juce::Point<float> choiceAt(const Ctl &c, int pos)
{
    const ParamDef &d = PARAMS[c.param];
    constexpr float GAP = 11.0f;
    float all = -GAP, x = 0.0f;
    for (int k = 0; k < d.steps; ++k) {
        const float w = textWidth(d.choices[k], SMALL, true);
        if (k == pos)
            x = all + GAP + w * 0.5f;
        all += w + GAP;
    }
    return {c.x - all * 0.5f + x, c.y + 28.0f};
}

/* the pins, where they are: into (an arrow before them), out of (an arrow after them) */
struct Pin {
    bool output;
    int index;
    float x, y;
};
std::vector<Pin> pins()
{
    std::vector<Pin> v;
    for (int c = 0; c < NCH; ++c) {
        const float x = chX(c);
        v.push_back({false, D_FM1 + c, x, ROW[0] - 26.0f});
        if (c == CH_BASS) v.push_back({false, D_CUT_BS, x, ROW[1] - 26.0f});
        if (c == CH_HH) v.push_back({false, D_COLOR_HH, x, ROW[1] - 26.0f});
        v.push_back({true, S_ENV1 + c, x, ROW[3] - 34.0f});
        v.push_back({false, D_TRIG1 + c, x, ROW[3] + 16.0f});
        v.push_back({true, S_OUT_BD + c, x, ROW[4] - 16.0f});
        v.push_back({true, S_LOOP1 + c, x - 98.0f, LOOPER_Y});
        v.push_back({false, D_REC1 + c, x + 98.0f, LOOPER_Y});
    }
    const int CK[7] = {S_CLK32, S_CLK16, S_CLK8, S_CLK8T, S_CLK4, S_CLK2, S_CLK1};
    for (int i = 0; i < 7; ++i)
        v.push_back({true, CK[i], chX(0) - 87.0f + 58.0f * (float)(i % 4), i < 4 ? 62.0f : 109.0f});
    v.push_back({true, S_WR_G1, LX - 48.0f, 150.0f});
    v.push_back({true, S_WR_G2, LX + 48.0f, 150.0f});
    v.push_back({true, S_WR_CV1, LX - 48.0f, 226.0f});
    v.push_back({true, S_WR_CV2, LX + 48.0f, 226.0f});
    v.push_back({false, D_WR_CLK, LX, 420.0f});
    v.push_back({true, S_LFO, RX + 72.0f, 580.0f});
    return v;
}
/* a pin's short name, as printed */
juce::String pinName(bool output, int index)
{
    if (output) {
        if (index >= S_OUT_BD && index <= S_OUT_HH) return "OUT";
        if (index >= S_ENV1 && index <= S_ENV4) return "ENV";
        if (index >= S_LOOP1 && index <= S_LOOP4) return "LOOP";
        return SRC_NAME[index];
    }
    if (index >= D_TRIG1 && index <= D_TRIG4) return "TRIG";
    if (index >= D_FM1 && index <= D_FM4) return "MOD";
    if (index == D_CUT_BS || index == D_COLOR_HH) return "MOD";
    if (index >= D_REC1 && index <= D_REC4) return "REC";
    return DST_NAME[index];
}

/* the cables' colours: red, yellow, blue, green, orange, white, purple, black */
const juce::Colour CABLE[8] = {juce::Colour(0xffc4261c), juce::Colour(0xffe2b11e), juce::Colour(0xff2a5ccb), juce::Colour(0xff2f8a46),
                               juce::Colour(0xffe2661a), juce::Colour(0xffe9e5da), juce::Colour(0xff7b3caa), juce::Colour(0xff2a2a2e)};

void hostMenu(juce::Component &c, juce::RangedAudioParameter *param)
{
    /* the host's own menu for this parameter (MIDI learn, automation, ...): never a change of value */
    if (auto *ed = c.findParentComponentOfClass<juce::AudioProcessorEditor>())
        if (auto *ctx = ed->getHostContext())
            if (auto menu = ctx->getContextMenuForParameter(param))
                menu->showNativeMenu(ed->getMouseXYRelative());
}
} // namespace

/* ========================================================================================= Knob === */
struct Panel::Knob : juce::Component
{
    juce::RangedAudioParameter *param;
    std::unique_ptr<juce::ParameterAttachment> att;
    float d;
    bool black;
    uint32_t seed;
    int steps = 0;                 /* a stepped knob: its positions */
    float value = 0.0f, dragAt = 0.0f, dragY = 0.0f;
    bool dragging = false;
    juce::Point<float> mid;
    look::View view;
    juce::SharedResourcePointer<Shared> shared;
    juce::Image cache;
    float cacheAngle = -100.0f, cacheScale = 0.0f;
    Ctl ctl{};
    void again(juce::Graphics &g)
    {
        if (lightPrint(shared->skin))
            text(g, nameOf(ctl), ctl.x - (float)getX(), nameY(ctl) - (float)getY(), PRINT, look::colours(shared->skin).legend, true, nameW(ctl));
    }

    Knob(juce::RangedAudioParameter *p, float cx, float cy, float dia, bool isBlack, uint32_t sd, int nSteps)
        : param(p), d(dia), black(isBlack), seed(sd), steps(nSteps), mid(cx, cy), view(look::viewAt({cx, cy}, (float)W, (float)H))
    {
        const float s = black ? d * look::BLACK_PIC : d * 108.0f / 62.0f;
        setBounds(juce::Rectangle<float>(s, s).withCentre(mid).getSmallestIntegerContainer());
        att = std::make_unique<juce::ParameterAttachment>(*param, [this](float v) {
            value = param->convertTo0to1(v);
            repaint();
        });
        att->sendInitialUpdate();
    }
    float angle() const
    {
        float v = value;
        if (steps > 1)
            v = (float)juce::jlimit(0, steps - 1, (int)std::lround(value * (float)(steps - 1))) / (float)(steps - 1);
        return (v * 2.0f - 1.0f) * KNOB_ARC;
    }
    void paint(juce::Graphics &g) override
    {
        const auto c = mid - getPosition().toFloat();
        const float a = angle();
        if (!black) {
            look::drawWhiteKnob(g, shared->parts, c, d, view, a, seed);
            again(g);
            return;
        }
        const float density = physScale(g);
        if (dfui::stale(cache, cacheScale, density) || std::fabs(a - cacheAngle) > 0.004f) {
            const float sc = dfui::madeAt(cache, cacheScale, density);
            cache = look::blackKnob(shared->parts, a, juce::jmin(520.0f, d * look::BLACK_PIC * sc));
            cacheAngle = a;
            cacheScale = sc;
        }
        g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
        g.drawImage(cache, juce::Rectangle<float>(d * look::BLACK_PIC, d * look::BLACK_PIC).withCentre(c));
        look::drawWear(g, c, d * 0.47f, a, seed, false);
        again(g);
    }
    bool hitTest(int x, int y) override { return (mid - getPosition().toFloat()).getDistanceFrom({(float)x, (float)y}) < d * 0.5f; }
    void mouseDown(const juce::MouseEvent &e) override
    {
        if (e.mods.isPopupMenu()) {
            hostMenu(*this, param);
            return;
        }
        dragging = true;
        dragAt = value;
        dragY = e.position.y;
        swtd::gestureBegin(param);
    }
    void mouseDrag(const juce::MouseEvent &e) override
    {
        if (!dragging)
            return;
        /* (step by step, so SHIFT pressed on the way makes it finer from there on, without a jump) */
        dragAt = juce::jlimit(0.0f, 1.0f, dragAt + (dragY - e.position.y) / (e.mods.isShiftDown() ? 900.0f : 220.0f));
        dragY = e.position.y;
        hand::moveTo(param, dragAt);
    }
    void mouseUp(const juce::MouseEvent &) override
    {
        if (dragging)
            swtd::gestureEnd(param);
        dragging = false;
    }
    void mouseDoubleClick(const juce::MouseEvent &e) override
    {
        if (e.mods.isPopupMenu())
            return;
        hand::setAtOnce(param, param->getDefaultValue());
        dragAt = param->getDefaultValue();
    }
    void mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &w) override
    {
        const int n = swtd::wheelSteps(this, w);
        if (n == 0 || dragging)
            return;
        swtd::gestureTouch(this, param);
        hand::moveTo(param, value + (float)n * (steps > 1 ? 1.0f / (float)(steps - 1) : 0.02f));
    }
};

/* the names beside a switch: the one it stands on printed on a small black plate, so it is clear at a glance */
static void litName(juce::Graphics &g, const juce::String &t, juce::Point<float> at, int skin)
{
    const auto &col = look::colours(skin);
    const float w = textWidth(t, SMALL, true) + 9.0f;
    g.setColour(col.plate);
    g.fillRoundedRectangle(juce::Rectangle<float>(w, 18.0f).withCentre(at), 3.5f);
    text(g, t, at.x, at.y, SMALL, col.onPlate, true, 60.0f);
}

/* ======================================================================================= Switch === */
/* A bat-handle toggle, thrown left, right or (three positions) standing in the middle. A click on one side, or on a
 * position's name, moves it there; a two-way one flips with every click on it. */
struct Panel::Switch : juce::Component
{
    juce::RangedAudioParameter *param;
    std::unique_ptr<juce::ParameterAttachment> att;
    Ctl ctl;
    int n, pos = 0;
    uint32_t seed;
    juce::Point<float> sw;
    juce::SharedResourcePointer<Shared> shared;
    Switch(juce::RangedAudioParameter *p, const Ctl &c, uint32_t sd) : param(p), ctl(c), n(PARAMS[c.param].steps), seed(sd), sw(c.x, c.y)
    {
        auto r = juce::Rectangle<float>(84.0f * TOGGLE, 72.0f * TOGGLE).withCentre(sw);
        for (int i = 0; i < n; ++i)
            r = r.getUnion(nameBox(i).expanded(2.0f));
        setBounds(r.getSmallestIntegerContainer());
        att = std::make_unique<juce::ParameterAttachment>(*param, [this](float v) {
            pos = juce::jlimit(0, n - 1, (int)std::lround(param->convertTo0to1(v) * (float)(n - 1)));
            repaint();
        });
        att->sendInitialUpdate();
    }
    juce::Rectangle<float> nameBox(int i) const
    {
        return juce::Rectangle<float>(textWidth(PARAMS[ctl.param].choices[i], SMALL, true) + 9.0f, 18.0f).withCentre(choiceAt(ctl, i));
    }
    void paint(juce::Graphics &g) override
    {
        const auto o = getPosition().toFloat();
        const int p3 = n == 3 ? pos : pos * 2;
        look::drawPart(g, shared->parts, "toggle" + juce::String(p3) + juce::String((int)(seed % 2u)), juce::Rectangle<float>(84.0f * TOGGLE, 72.0f * TOGGLE).withCentre(sw - o));
        if (lightPrint(shared->skin))
            for (int i = 0; i < n; ++i)
                if (i != pos) {
                    const auto at = choiceAt(ctl, i) - o;
                    text(g, PARAMS[ctl.param].choices[i], at.x, at.y, SMALL, look::colours(shared->skin).legend, true, 60.0f);
                }
        litName(g, PARAMS[ctl.param].choices[pos], choiceAt(ctl, pos) - o, shared->skin);
    }
    int at(juce::Point<float> p) const         /* (in the panel) which position is meant; -1: beside it */
    {
        for (int i = 0; i < n; ++i)
            if (nameBox(i).contains(p))
                return i;
        if (sw.getDistanceFrom(p) > 21.0f)
            return -1;
        if (n == 2)
            return 1 - pos;
        return p.x < sw.x - 5.0f ? 0 : (p.x > sw.x + 5.0f ? 2 : 1);
    }
    bool hitTest(int x, int y) override { return at(juce::Point<int>(x, y).toFloat() + getPosition().toFloat()) >= 0; }
    void mouseDown(const juce::MouseEvent &e) override
    {
        if (e.mods.isPopupMenu()) {
            hostMenu(*this, param);
            return;
        }
        const int want = at(e.position + getPosition().toFloat());
        if (want >= 0 && want != pos)
            hand::setAtOnce(param, (float)want / (float)(n - 1));
    }
};

/* ==================================================================================== the REC toggle === */
/* the looper's own toggle: thrown to REC it keeps what is played, to PLAY it only plays */
struct Panel::RecSwitch : juce::Component
{
    PilsnerProcessor &proc;
    int ch;
    bool on = false;
    juce::Point<float> sw;
    juce::SharedResourcePointer<Shared> shared;
    RecSwitch(PilsnerProcessor &p, int c, float x, float y) : proc(p), ch(c), sw(x, y)
    {
        setBounds(juce::Rectangle<float>(152.0f, 88.0f).withCentre(sw).getSmallestIntegerContainer());
        on = proc.rec[ch].load();
    }
    static juce::Point<float> nameAt(juce::Point<float> c, bool rec)
    {
        const float tw = textWidth(rec ? "REC" : "PLAY", SMALL, true) * 0.5f;
        return {c.x + (rec ? -28.0f - tw : 28.0f + tw), c.y};
    }
    void paint(juce::Graphics &g) override
    {
        const auto c = sw - getPosition().toFloat();
        look::drawPart(g, shared->parts, juce::String(on ? "toggle0" : "toggle2") + juce::String(ch % 2), juce::Rectangle<float>(84.0f * 1.08f, 72.0f * 1.08f).withCentre(c));
        litName(g, on ? "REC" : "PLAY", nameAt(c, on), shared->skin);
    }
    bool hitTest(int x, int y) override
    {
        const auto c = sw - getPosition().toFloat();
        return std::fabs((float)x - c.x) < 74.0f && std::fabs((float)y - c.y) < 17.0f;
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        if (e.mods.isPopupMenu())
            return;
        const float x = e.position.x + (float)getX() - sw.x;
        const bool want = x < -22.0f ? true : (x > 22.0f ? false : !proc.rec[ch].load());
        proc.setRec(ch, want);
        /* (recording wants the loops running: with the host stopped, the panel's own clock starts) */
        if (want && !proc.hostPlaying.load())
            proc.setInternalPlay(true);
        update();
    }
    void update()
    {
        const bool r = proc.rec[ch].load();
        if (r != on) {
            on = r;
            repaint();
        }
    }
};

/* ======================================================================================== Plate === */
/* a touch plate: turned steel. Pressed it dims a hair, as under a finger */
struct Panel::Plate : juce::Component
{
    juce::Point<float> mid;
    int variant;
    juce::String name;                          /* (for its tooltip) */
    bool down = false;
    std::function<void(float)> onDown;          /* (how hard: nearer its top, harder) */
    juce::SharedResourcePointer<Shared> shared;
    Plate(float cx, float cy, int v) : mid(cx, cy), variant(v % 3)
    {
        setBounds(juce::Rectangle<float>(84.0f, 84.0f).withCentre(mid).getSmallestIntegerContainer());
    }
    void paint(juce::Graphics &g) override
    {
        const auto c = mid - getPosition().toFloat();
        look::drawPart(g, shared->parts, "plate" + juce::String(variant), juce::Rectangle<float>(84.0f, 84.0f).withCentre(c));
        look::drawWear(g, c, PLATE_D * 0.46f, 0.0f, (uint32_t)(mid.x * 31.0f + mid.y * 7.0f), true);
        if (down) {
            g.setColour(juce::Colours::black.withAlpha(0.16f));
            g.fillEllipse(juce::Rectangle<float>(PLATE_D - 3.0f, PLATE_D - 3.0f).withCentre(c));
        }
    }
    bool hitTest(int x, int y) override { return (mid - getPosition().toFloat()).getDistanceFrom({(float)x, (float)y}) < PLATE_D * 0.5f; }
    void mouseDown(const juce::MouseEvent &e) override
    {
        if (e.mods.isPopupMenu())
            return;
        down = true;
        repaint();
        if (onDown)
            onDown(juce::jlimit(0.35f, 1.0f, 1.0f - 0.65f * (e.position.y + (float)getY() - (mid.y - PLATE_D * 0.4f)) / (PLATE_D * 0.9f)));
    }
    void mouseUp(const juce::MouseEvent &) override
    {
        down = false;
        repaint();
    }
};

/* ========================================================================================== LEDs === */
/* a clear LED in its hole; its light inside it, and a soft glow on the paint round it, gone well before its edge */
struct Panel::Led : juce::Component
{
    std::function<float()> level;
    std::function<bool()> red;             /* (a second colour) */
    float shown = 0.0f, size;
    int colour;                            /* 1 amber, 2 green, 3 red */
    bool isRed = false;
    juce::Point<float> mid;
    juce::SharedResourcePointer<Shared> shared;
    Led(float cx, float cy, float s, int col) : size(s), colour(col), mid(cx, cy)
    {
        setBounds(juce::Rectangle<float>(56.0f * s, 56.0f * s).withCentre(mid).getSmallestIntegerContainer());
        setInterceptsMouseClicks(false, false);
    }
    void paint(juce::Graphics &g) override
    {
        const auto c = mid - getPosition().toFloat();
        const auto r = juce::Rectangle<float>(40.0f * size, 40.0f * size).withCentre(c);
        const int k = isRed ? 3 : colour;
        look::drawPart(g, shared->parts, "led0", r);
        if (shown > 0.02f) {
            look::drawPart(g, shared->parts, "led" + juce::String(k), r, juce::jmin(1.0f, shown * 1.15f));
            const auto col = k == 1 ? LED_AMBER : k == 2 ? LED_GREEN : LED_RED;
            const float R = 27.0f * size;
            juce::ColourGradient h(col.withAlpha(0.55f * shown), c, col.withAlpha(0.0f), c.translated(R, 0.0f), true);
            h.addColour(0.26, col.withAlpha(0.40f * shown));
            h.addColour(0.50, col.withAlpha(0.14f * shown));
            h.addColour(0.76, col.withAlpha(0.035f * shown));
            g.setGradientFill(h);
            g.fillEllipse(juce::Rectangle<float>(R * 2.0f, R * 2.0f).withCentre(c));
            const float q = 3.6f * size;
            g.setGradientFill(juce::ColourGradient(juce::Colour(0xfffff4dc).withAlpha(0.9f * shown), c, juce::Colour(0x00fff4dc), c.translated(q * 1.6f, 0.0f), true));
            g.fillEllipse(juce::Rectangle<float>(q * 3.2f, q * 3.2f).withCentre(c));
        }
    }
    void update()
    {
        const float l = level ? juce::jlimit(0.0f, 1.0f, level()) : 0.0f;
        const bool r = red && red();
        if (std::fabs(l - shown) > 0.03f || r != isRed) {
            shown = l;
            isRed = r;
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


/* ================================================================================ the loops' window === */
/* the four loopers behind one smoked glass: for each a lane with a tick for every beat, a bar for every hit (as long as
 * it was hard), the play head, and at its end how many beats it is long */
struct Panel::Loops : juce::Component
{
    PilsnerProcessor &proc;
    struct Lane {
        Loop loop;
        float phase = -1.0f;
        int beats = 4;
        bool rec = false;
    } lanes[NCH];
    juce::Image glass;
    float glassScale = 0.0f;
    explicit Loops(PilsnerProcessor &p, juce::Rectangle<int> r) : proc(p)
    {
        setBounds(r);
        setInterceptsMouseClicks(false, false);
    }
    void paint(juce::Graphics &g) override
    {
        auto b = getLocalBounds().toFloat();
        /* the cut-out in the case: its lower lip lit, its upper one in shadow; the glass a step below */
        g.setColour(juce::Colours::white.withAlpha(0.35f));
        g.fillRoundedRectangle(b, 6.5f);
        g.setColour(juce::Colour(0xff050605));
        g.fillRoundedRectangle(b.withTrimmedBottom(1.2f).withTrimmedRight(0.8f), 6.0f);
        auto win = b.reduced(3.2f);
        g.setGradientFill(juce::ColourGradient(juce::Colour(0xff0d0f0e), win.getX(), win.getY(), juce::Colour(0xff161917), win.getX(), win.getBottom(), false));
        g.fillRoundedRectangle(win, 4.0f);
        const char *N[NCH] = {"BD", "BASS", "SNARE", "HATS"};
        const float lh = (win.getHeight() - 10.0f) / (float)NCH;
        for (int c = 0; c < NCH; ++c) {
            const Lane &l = lanes[c];
            auto row = juce::Rectangle<float>(win.getX() + 8.0f, win.getY() + 5.0f + lh * (float)c, win.getWidth() - 16.0f, lh);
            const float cy = row.getCentreY();
            const auto dim = LED_AMBER.withMultipliedBrightness(0.75f);
            g.setFont(font(14.0f, true));
            g.setColour(l.rec ? LED_RED : dim);
            g.drawText(N[c], row.withWidth(58.0f), juce::Justification::centredLeft, false);
            g.setColour(dim);
            g.drawText(juce::String(l.beats), row.withLeft(row.getRight() - 26.0f), juce::Justification::centredRight, false);
            const float x0 = row.getX() + 64.0f, w = row.getWidth() - 64.0f - 34.0f, hh = lh * 0.36f;
            g.setColour(LED_AMBER.withAlpha(0.16f));
            g.fillRect(x0, cy + hh, w, 0.9f);
            for (int i = 0; i <= l.beats; ++i) {
                g.setColour(LED_AMBER.withAlpha(i % 4 == 0 ? 0.5f : 0.26f));
                g.fillRect(x0 + w * (float)i / (float)l.beats - 0.5f, cy - hh * (i % 4 == 0 ? 0.9f : 0.3f), 1.0f, hh * (i % 4 == 0 ? 1.9f : 1.3f));
            }
            const auto headCol = l.rec ? LED_RED : LED_GREEN;
            for (int i = 0; i < l.loop.n; ++i) {
                const float ph = l.loop.pos[i] / (float)l.beats;
                if (ph >= 1.0f)
                    continue;
                const float x = x0 + w * ph, v = l.loop.vel[i], bh = hh * 2.0f * (0.4f + 0.6f * v);
                float since = l.phase >= 0.0f ? l.phase - ph : 1.0f;          /* (just played: it still glows) */
                const float hot = since >= 0.0f && since < 0.08f ? 1.0f - since / 0.08f : 0.0f;
                auto bar = juce::Rectangle<float>(3.4f, bh).withPosition(x - 0.4f, cy + hh - bh);
                g.setColour(LED_AMBER.withAlpha(0.10f + 0.22f * hot));
                g.fillRoundedRectangle(bar.expanded(3.2f, 1.5f), 3.0f);
                g.setColour(LED_AMBER.withAlpha(0.22f + 0.2f * hot));
                g.fillRoundedRectangle(bar.expanded(1.3f, 0.8f), 2.0f);
                g.setColour(LED_AMBER.interpolatedWith(juce::Colour(0xfffff2d8), 0.25f + 0.6f * hot).withAlpha(0.62f + 0.38f * v));
                g.fillRoundedRectangle(bar, 1.2f);
            }
            if (l.phase >= 0.0f) {
                const float x = x0 + w * l.phase;
                g.setColour(headCol.withAlpha(0.16f));
                g.fillRoundedRectangle(x - 4.0f, cy - hh, 8.0f, hh * 2.0f, 3.0f);
                g.setColour(headCol.withAlpha(0.3f));
                g.fillRoundedRectangle(x - 2.0f, cy - hh, 4.0f, hh * 2.0f, 2.0f);
                g.setColour(headCol.interpolatedWith(juce::Colours::white, 0.45f));
                g.fillRect(x - 0.6f, cy - hh, 1.3f, hh * 2.0f);
            }
        }
        const float density = physScale(g);
        if (dfui::stale(glass, glassScale, density)) {
            glassScale = dfui::bucket(density);
            glass = dfui::renderGlass(win.getWidth(), win.getHeight(), glassScale, 911u);
        }
        juce::Path cl;
        cl.addRoundedRectangle(win, 4.0f);
        juce::Graphics::ScopedSaveState ss(g);
        g.reduceClipRegion(cl);
        g.drawImage(glass, win);
        g.setGradientFill(juce::ColourGradient(juce::Colours::black.withAlpha(0.55f), 0.0f, win.getY(), juce::Colours::transparentBlack, 0.0f, win.getY() + 9.0f, false));
        g.fillRect(win.withHeight(9.0f));
    }
    void update()
    {
        bool changed = false;
        for (int c = 0; c < NCH; ++c) {
            Lane &o = lanes[c];
            Loop l = proc.loopCopy(c);
            const float ph = proc.loopPhase[c].load();
            const int bt = juce::jmax(1, (int)LEN_BEATS[stepOf(P_LP1_LEN + c, proc.param(P_LP1_LEN + c)->getValue())]);
            const bool r = proc.rec[c].load();
            bool ch = l.n != o.loop.n || bt != o.beats || r != o.rec || std::fabs(ph - o.phase) > 0.002f;
            for (int i = 0; !ch && i < l.n; ++i)
                ch = std::fabs(l.pos[i] - o.loop.pos[i]) > 0.0f;
            if (ch) {
                o.loop = l;
                o.phase = ph;
                o.beats = bt;
                o.rec = r;
                changed = true;
            }
        }
        if (changed)
            repaint();
    }
};

/* ========================================================================================== Jack === */
/* a pin of steel: an input or an output. Drag from it to another to patch; a cable on an input can be pulled off it
 * again (and taken elsewhere); a double click unplugs it, a right click lists its cables. */
struct Panel::Jack : juce::Component
{
    Panel &panel;
    bool output;
    int index;
    juce::Point<float> centre, tip;             /* its foot on the panel; its top, where the clip bites */
    look::View view;
    juce::SharedResourcePointer<Shared> shared;
    Jack(Panel &p, bool out, int i, float cx, float cy)
        : panel(p), output(out), index(i), centre(cx, cy), view(look::viewAt({cx, cy}, (float)W, (float)H))
    {
        tip = centre + view.lean(look::PIN_LEAN, 25.0f);
        setBounds(juce::Rectangle<float>(56.0f, 56.0f).withCentre(centre).getSmallestIntegerContainer());
        setMouseCursor(juce::MouseCursor::PointingHandCursor);
    }
    void paint(juce::Graphics &g) override
    {
        look::drawPart(g, shared->parts, "pin" + view.id(), juce::Rectangle<float>(56.0f, 56.0f).withCentre(centre - getPosition().toFloat()));
    }
    float distance(juce::Point<float> p) const
    {
        juce::Point<float> on;
        return juce::Line<float>(centre, tip).getDistanceFromPoint(p, on);
    }
    bool hitTest(int x, int y) override { return distance(juce::Point<int>(x, y).toFloat() + getPosition().toFloat()) < 12.5f; }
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
/* the cables, over everything: each hangs between its pins (longer ones sag more), a crocodile clip on each end, its
 * shadow on the panel. It takes no clicks: what lies under it does. */
struct Panel::Cables : juce::Component
{
    Panel &panel;
    Patch patch;
    bool dragging = false;
    juce::Point<float> dragA, dragB;
    int dragColour = 0;
    juce::SharedResourcePointer<Shared> shared;
    static constexpr float CLIP = 0.92f;                 /* (the clip's size; its boot ends 41 units from the pin) */
    explicit Cables(Panel &p) : panel(p)
    {
        setBounds(0, 0, W, H);
        setInterceptsMouseClicks(false, false);
    }
    struct Hang {
        juce::Path wire;
        juce::Point<float> a, b;
        int da, db;
    };
    static Hang hang(juce::Point<float> a, juce::Point<float> b)
    {
        Hang h;
        h.a = a;
        h.b = b;
        const float d = a.getDistanceFrom(b), sag = juce::jmin(80.0f, 14.0f + d * 0.13f);
        auto dirTo = [&](juce::Point<float> v) {
            const float t = std::atan2(v.y, v.x) / juce::MathConstants<float>::twoPi * (float)look::CLIP_DIRS;
            return ((int)std::lround(t) + 2 * look::CLIP_DIRS) % look::CLIP_DIRS;
        };
        auto unit = [](int k) {
            const float t = (float)k * juce::MathConstants<float>::twoPi / (float)look::CLIP_DIRS;
            return juce::Point<float>(std::cos(t), std::sin(t));
        };
        h.da = dirTo({(b.x - a.x) * 0.3f, (b.y - a.y) * 0.3f + sag});
        h.db = dirTo({(a.x - b.x) * 0.3f, (a.y - b.y) * 0.3f + sag});
        const auto na = unit(h.da), nb = unit(h.db);
        const auto a2 = a + na * (40.5f * CLIP), b2 = b + nb * (40.5f * CLIP);
        const float l = a2.getDistanceFrom(b2), out = 8.0f + l * 0.24f, dn = juce::jmin(60.0f, 6.0f + l * 0.12f);
        h.wire.startNewSubPath(a2);
        h.wire.cubicTo(a2 + na * out + juce::Point<float>(0.0f, dn), b2 + nb * out + juce::Point<float>(0.0f, dn), b2);
        return h;
    }
    void shade(juce::Graphics &g, const Hang &h)
    {
        for (int i = 0; i < 5; ++i) {
            g.setColour(juce::Colour(0xff08100c).withAlpha(0.050f));
            g.strokePath(h.wire, juce::PathStrokeType(2.4f + 2.0f * (float)i, juce::PathStrokeType::curved, juce::PathStrokeType::rounded),
                         juce::AffineTransform::translation(6.0f, 9.0f));
        }
        look::drawClip(g, shared->parts, h.a.translated(6.0f, 9.0f), h.da, {}, true, CLIP);
        look::drawClip(g, shared->parts, h.b.translated(6.0f, 9.0f), h.db, {}, true, CLIP);
    }
    void draw(juce::Graphics &g, const Hang &h, juce::Colour col)
    {
        /* the wire: soft PVC, round: from its shaded side to the lamp's glint in seven steps */
        const float R = 2.35f;
        for (int i = 0; i < 7; ++i) {
            const float t = (float)i / 6.0f, w = 2.0f * R * std::sqrt(1.0f - t * t * 0.94f), off = -0.62f * R * t;
            const auto c = col.interpolatedWith(juce::Colours::black, 0.62f * (1.0f - t) * (1.0f - 0.35f * t)).interpolatedWith(juce::Colours::white, 0.16f * t * t);
            g.setColour(c);
            g.strokePath(h.wire, juce::PathStrokeType(w, juce::PathStrokeType::curved, juce::PathStrokeType::rounded), juce::AffineTransform::translation(off * 0.6f, off * 0.8f));
        }
        g.setColour(juce::Colours::white.withAlpha(col.getPerceivedBrightness() > 0.7f ? 0.6f : 0.42f));
        g.strokePath(h.wire, juce::PathStrokeType(0.55f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded), juce::AffineTransform::translation(-0.9f, -1.2f));
        look::drawClip(g, shared->parts, h.a, h.da, col, false, CLIP);
        look::drawClip(g, shared->parts, h.b, h.db, col, false, CLIP);
    }
    void paint(juce::Graphics &g) override
    {
        std::vector<std::pair<Hang, juce::Colour>> v;
        for (int i = 0; i < patch.n; ++i) {
            auto *sj = panel.jackOf(true, patch.c[i].src);
            auto *dj = panel.jackOf(false, patch.c[i].dst);
            if (sj && dj)
                v.push_back({hang(sj->tip, dj->tip), CABLE[patch.c[i].colour % 8]});
        }
        if (dragging)
            v.push_back({hang(dragA, dragB), CABLE[dragColour % 8]});
        if (v.empty())
            return;
        const bool faint = shared->faintCables && !dragging;
        if (faint)
            g.beginTransparencyLayer(0.38f);
        for (auto &h : v)
            shade(g, h.first);
        for (auto &h : v)
            draw(g, h.first, h.second);
        if (faint)
            g.endTransparencyLayer();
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
        if (c.kind == C_SWITCH)
            switches.push_back(add<Switch>(prm, c, seed >> 7));
        else
            knobs.push_back(add<Knob>(prm, c.x, c.y, c.d, c.kind == C_BLACK, seed, c.kind == C_STEPPED ? PARAMS[c.param].steps : 0));
        if (c.kind != C_SWITCH)
            knobs.back()->ctl = c;
    }
    auto led = [this](float x, float y, float s, int col, std::function<float()> f) {
        auto *l = add<Led>(x, y, s, col);
        l->level = std::move(f);
        leds.push_back(l);
        return l;
    };
    /* the channels: the REC toggle, the plates HIT and CLEAR, the light between them */
    for (int c = 0; c < NCH; ++c) {
        recs.push_back(add<RecSwitch>(proc, c, chX(c), LOOPER_Y));
        auto *hitP = add<Plate>(chX(c) - COL, PLATE_Y, c);
        hitP->onDown = [this, c](float v) {
            proc.hit(c, v);
            proc.padFlash[c] = juce::Time::getMillisecondCounter() + 90;
        };
        hitP->name = "HIT";
        plates.push_back(hitP);
        auto *cl = add<Plate>(chX(c) + COL, PLATE_Y, c + 1);
        cl->onDown = [this, c](float) { proc.clearLoop(c); };
        cl->name = "CLEAR";
        plates.push_back(cl);
        auto *l = led(chX(c), PLATE_Y, 0.95f, 1, [this, c] {
            if (juce::Time::getMillisecondCounter() < proc.padFlash[c].load())
                return 1.0f;
            return juce::jlimit(0.0f, 1.0f, proc.envNow[c].load() * 0.95f);
        });
        l->red = [this, c] { return proc.rec[c].load(); };
    }
    /* CLOCK: the tempo's display, the beat */
    display = add<Display>(juce::Rectangle<float>(98.0f, 46.0f).withCentre({chX(0) + COL - 4.0f, 184.0f}).getSmallestIntegerContainer());
    led(chX(0) + 87.0f, 109.0f, 0.8f, 1, [this] { return proc.srcNow[S_CLK4].load(); });
    loopsWin = add<Loops>(proc, juce::Rectangle<float>(X1 + CW + 18.0f, Y0 + 16.0f, 2.0f * CW - 36.0f, 92.0f).toNearestInt());
    /* MASTER: on, and the host's transport */
    led(chX(3) - COL, 82.0f, 0.9f, 1, [] { return 0.9f; });
    led(chX(3) + COL, 82.0f, 0.9f, 2, [this] { return proc.hostPlaying.load() ? 1.0f : 0.0f; });
    /* WIRRWARR: its register (eight LEDs) */
    for (int i = 0; i < 8; ++i)
        led(LX - 77.0f + 22.0f * (float)i, 72.0f, 0.52f, 2, [this, i] {
            const int v = (int)std::lround((proc.srcNow[S_WR_CV1].load() + 1.0f) * 127.5f);
            return ((v >> (7 - i)) & 1) ? 1.0f : 0.0f;
        });
    led(RX, 580.0f, 0.9f, 2, [this] { return (proc.srcNow[S_LFO].load() + 1.0f) * 0.5f; });
    /* RUN; UNPLUG ALL */
    auto *run = add<Plate>(LX - 34.0f, 912.0f, 1);
    run->onDown = [this](float) { proc.setInternalPlay(!proc.internalPlaying()); };
    run->name = "RUN";
    plates.push_back(run);
    led(LX + 40.0f, 912.0f, 0.95f, 2, [this] { return proc.internalPlaying() || proc.hostPlaying.load() ? 1.0f : 0.0f; });
    auto *unplugAll = add<Plate>(RX, 912.0f, 2);
    unplugAll->onDown = [this](float) { proc.clearCables(); };
    unplugAll->name = "UNPLUG ALL";
    plates.push_back(unplugAll);
    for (const auto &pt : pins())
        jacks.push_back(add<Jack>(*this, pt.output, pt.index, pt.x, pt.y));
    guiSwitch = add<GuiSwitch>(*this, GUI_NEW, 1270.0f, 1046.0f, &font, look::colours(shared->skin).legend);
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
    if (shared->skin != bgSkin && bgSkin >= 0) {      /* (another colour chosen, here or in another window) */
        guiSwitch->ink = look::colours(shared->skin).legend;
        bg = {};
        sharp.cache = {};
        repaint();
    }
    if (shared->faintCables != faintShown) {
        faintShown = shared->faintCables;
        cables->repaint();
    }
    for (auto *l : leds)
        l->update();
    for (auto *r : recs)
        r->update();
    loopsWin->update();
    display->show(juce::String((int)std::lround(proc.bpmNow.load())));
    cables->update();
}

/* ------------------------------------------------------------------------------------ patching */
Panel::Jack *Panel::jackAt(juce::Point<float> p) const
{
    Jack *best = nullptr;
    float bd = 26.0f;
    for (auto *j : jacks) {
        float d = j->distance(p);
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
    return j != nullptr ? j->tip : juce::Point<float>();
}

juce::Point<float> Panel::padCentre(int ch) const
{
    return ch >= 0 && ch < (int)NCH ? juce::Point<float>(chX(ch) - COL, PLATE_Y) : juce::Point<float>();
}

namespace
{
Panel::Jack *dragFrom = nullptr;
}

void Panel::beginDrag(Jack *from, juce::Point<float> at)
{
    dragFrom = from;
    cables->dragColour = proc.upcomingColour();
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
    cables->dragA = dragFrom->tip;
    cables->dragB = at;
    cables->repaint();
}

void Panel::dragTo(juce::Point<float> at)
{
    if (!cables->dragging)
        return;
    auto *j = jackAt(at);
    cables->dragB = j != nullptr && j->output != dragFrom->output ? j->tip : at;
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
        proc.addCable(s, d, cables->dragColour);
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
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(j), [safe = juce::Component::SafePointer<Panel>(this), j, this](int r) {
        if (safe == nullptr || r <= 0)
            return;
        if (r == 1000)
            unplug(j);
        else if (r >= 1)
            proc.removeCable(r - 1);
        cables->update();
    });
}

/* ------------------------------------------------------------------------------------ the picture */
static void arrowHead(juce::Graphics &g, float x, float y, float s, float angle)
{
    juce::Path p;
    p.addTriangle(-s * 0.55f, -s, -s * 0.55f, s, s * 0.75f, 0.0f);
    g.fillPath(p, juce::AffineTransform::rotation(angle).translated(x, y));
}

juce::Image Panel::makeBackground(juce::Rectangle<float> area, float sc)
{
    const int skin = shared->skin;
    const auto &col = look::colours(skin);
    const auto secs = sections();
    std::vector<juce::Rectangle<float>> cells, pills;
    for (const auto &s : secs) {
        cells.push_back(s.r.reduced(LINE * 0.5f));
        const float w = textWidth(s.name, 17.5f, true) + 26.0f;
        pills.push_back(juce::Rectangle<float>(w, 23.0f).withCentre({s.r.getCentreX(), s.r.getBottom()}));
    }
    juce::Image img = look::renderPanel((float)W, (float)H, sc, area, skin,
                                        juce::Rectangle<float>(X0, Y0, X6 - X0, YB - Y0).expanded(LINE * 0.5f), cells, pills);
    dfui::addFingerprints(img, sc, {{210, 640}, {1300, 640}, {760, 1046}, {1500, 300}, {80, 960}, {1420, 1040}, {520, 1040}}, 91u, area.getTopLeft());

    juce::Image ink(juce::Image::ARGB, img.getWidth(), img.getHeight(), true, juce::SoftwareImageType());
    {
        juce::Graphics g(ink);
        g.addTransform(juce::AffineTransform::translation(-area.getX(), -area.getY()).scaled(sc));
        const auto INK = col.legend;
        /* the names on the frame */
        for (size_t i = 0; i < secs.size(); ++i)
            text(g, secs[i].name, pills[i].getCentreX(), pills[i].getCentreY(), 17.5f, col.print, true, 200.0f);
        /* the legends under the knobs, their first and last marks */
        for (const auto &c : controls()) {
            const ParamDef &d = PARAMS[c.param];
            const juce::String name = nameOf(c);
            if (c.kind == C_SWITCH) {
                for (int k = 0; k < d.steps; ++k) {
                    const auto at = choiceAt(c, k);
                    text(g, d.choices[k], at.x, at.y, SMALL, INK, true, 60.0f);
                }
                text(g, name, c.x, c.y - 28.0f, PRINT, INK, true, 116.0f);
                continue;
            }
            const float r = c.d * 0.5f;
            if (c.param == P_WR_RATE) {
                for (int k = 0; k < d.steps; ++k) {
                    const float a = ((float)k / (float)(d.steps - 1) * 2.0f - 1.0f) * KNOB_ARC, rr = r + (k == 0 || k == d.steps - 1 ? 17.0f : 21.0f);
                    text(g, WR_RATE_NAME[k], c.x + std::sin(a) * rr * 1.08f, c.y - std::cos(a) * rr, 14.5f, INK, true, 40.0f);
                }
                text(g, name, c.x, nameY(c), PRINT, INK, true, nameW(c));
                continue;
            }
            text(g, name, c.x, nameY(c), PRINT, INK, true, nameW(c));
            g.setColour(INK);
            for (int k = -1; k <= 1; ++k) {
                if (k == 0 && d.kind != K_BIPOLAR)
                    continue;
                const float a = (float)k * KNOB_ARC, r0 = r + 3.0f, r1 = r + 7.5f;
                g.drawLine(c.x + std::sin(a) * r0, c.y - std::cos(a) * r0, c.x + std::sin(a) * r1, c.y - std::cos(a) * r1, 1.5f);
            }
        }
        /* the pins' names; the arrows: into an input, out of an output */
        for (const auto &pt : pins()) {
            const bool looper = pt.y == LOOPER_Y;
            text(g, pinName(pt.output, pt.index), pt.x, pt.y + (looper ? 25.0f : pt.y > (float)H * 0.66f ? 23.0f : 21.0f), SMALL, INK, true, 88.0f);
            g.setColour(INK);
            const float lean = looper ? 0.0f : look::viewAt({pt.x, pt.y}, (float)W, (float)H).lean(look::PIN_LEAN, 25.0f).x;    /* (clear of a pin leaning its way) */
            arrowHead(g, pt.output ? pt.x + 16.0f + juce::jmax(0.0f, lean) * 0.8f : pt.x - 16.5f + juce::jmin(0.0f, lean) * 0.8f, pt.y, 5.0f, 0.0f);
        }
        /* what a pin acts on, what a knob acts on */
        auto hook = [&](float x, float y, float dir) {      /* (from a name, over and down to a knob) */
            juce::Path p;
            p.startNewSubPath(x, y);
            p.lineTo(x + 4.0f * dir, y);
            p.lineTo(x + 9.0f * dir, y + 5.0f);
            g.setColour(INK);
            g.strokePath(p, juce::PathStrokeType(1.9f));
            arrowHead(g, x + 10.0f * dir, y + 6.0f, 3.8f, dir > 0 ? 0.785f : 2.356f);
        };
        for (int c = 0; c < NCH; ++c) {
            const float x = chX(c);
            hook(x + 21.0f, ROW[0] - 5.0f, 1.0f);
            if (c == CH_BASS || c == CH_HH)
                hook(x + 21.0f, ROW[1] - 5.0f, 1.0f);
            g.drawLine(x + 11.0f, ROW[0] + 17.0f, x - 7.0f, ROW[0] + 17.0f, 1.9f);
            arrowHead(g, x - 9.0f, ROW[0] + 17.0f, 4.6f, 3.1416f);
            text(g, "REC", RecSwitch::nameAt({x, LOOPER_Y}, true).x, LOOPER_Y, SMALL, INK, true, 60.0f);
            text(g, "PLAY", RecSwitch::nameAt({x, LOOPER_Y}, false).x, LOOPER_Y, SMALL, INK, true, 60.0f);
            text(g, "HIT", x - COL, PLATE_Y + 35.0f, PRINT, INK, true, 100.0f);
            text(g, "CLEAR", x + COL, PLATE_Y + 35.0f, PRINT, INK, true, 100.0f);
        }
        /* CLOCK, MASTER, WIRRWARR, the LFO, the two plates */
        text(g, "BPM", chX(0) + COL - 4.0f, 184.0f + BD * 0.5f + 13.0f, PRINT, INK, true, 100.0f);
        text(g, "BEAT", chX(0) + 87.0f, 130.0f, SMALL, INK, true, 60.0f);
        text(g, "ON", chX(3) - COL, 105.0f, SMALL, INK, true, 60.0f);
        text(g, "HOST", chX(3) + COL, 105.0f, SMALL, INK, true, 60.0f);
        text(g, "REGISTER", LX, 96.0f, SMALL, INK, true, 120.0f);
        g.setColour(INK);
        g.drawLine(LX, 452.0f, LX, 461.0f, 1.9f);
        arrowHead(g, LX, 463.0f, 4.6f, 1.5708f);
        text(g, "START / STOP", LX, 950.0f, PRINT, INK, true, 170.0f);
        text(g, "UNPLUG ALL", RX, 912.0f + 38.0f, PRINT, INK, true, 170.0f);
        {
            /* how to patch: an output, a cable, an input */
            const float y = 842.0f;
            text(g, "OUT", RX - 92.0f, y, SMALL, INK, true, 60.0f);
            arrowHead(g, RX - 66.0f, y, 5.0f, 0.0f);
            juce::Path p;
            p.startNewSubPath(RX - 52.0f, y - 2.0f);
            p.cubicTo(RX - 24.0f, y + 16.0f, RX + 24.0f, y + 16.0f, RX + 52.0f, y - 2.0f);
            g.strokePath(p, juce::PathStrokeType(1.9f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            arrowHead(g, RX + 66.0f, y, 5.0f, 0.0f);
            text(g, "IN", RX + 88.0f, y, SMALL, INK, true, 60.0f);
        }
        /* the name, on the case */
        {
            const float y = 1046.0f;
            auto f = font(31.0f, true);
            const float wa = juce::GlyphArrangement::getStringWidth(f, "PILSNER-23");
            g.setFont(f);
            g.setColour(INK);
            g.drawText("PILSNER-23", juce::Rectangle<float>(X0 + 4.0f, y - 20.0f, wa + 10.0f, 40.0f), juce::Justification::centredLeft, false);
            g.setFont(font(15.0f, false));
            g.drawText("ORGANISMIC DRUM MACHINE", juce::Rectangle<float>(X0 + 18.0f + wa, y - 10.0f, 300.0f, 24.0f), juce::Justification::centredLeft, false);
        }
    }
    {
        /* the print's wear: a little thinner here and there, never gone */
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
                bd.setPixelColour(x, y, c.withMultipliedAlpha(0.88f + 0.10f * n - (speck > 0.997f ? 0.3f : 0.0f)));
            }
    }
    juce::Graphics g(img);
    g.drawImageAt(ink, 0, 0);
    g.addTransform(juce::AffineTransform::translation(-area.getX(), -area.getY()).scaled(sc));
    const auto all = juce::Rectangle<float>(0.0f, 0.0f, (float)W, (float)H).reduced(8.0f);
    dfui::drawScratches(g, all, 16, 4321u, true);
    dfui::drawDust(g, all, 150, 1234u, sc);
    drawSticker(g);
    return img;
}

/* the maker's sticker: black vinyl, a hair askew, its edge catching the light, one corner lifting, its print rubbed */
void Panel::drawSticker(juce::Graphics &g)
{
    using namespace juce;
    Graphics::ScopedSaveState ss(g);
    const auto r = Rectangle<float>(168.0f, 33.0f).withCentre({X6 - 88.0f, 1046.0f});
    g.addTransform(AffineTransform::rotation(-0.011f, r.getCentreX(), r.getCentreY()));
    for (int i = 0; i < 4; ++i) {
        g.setColour(Colours::black.withAlpha(0.07f));
        g.fillRoundedRectangle(r.translated(0.9f, 1.3f).expanded(0.5f * (float)i), 3.5f);
    }
    g.setGradientFill(ColourGradient(Colour(0xff1d1f1f), r.getX(), r.getY(), Colour(0xff0e0f0f), r.getRight(), r.getBottom(), false));
    g.fillRoundedRectangle(r, 3.0f);
    if (shared->logo.isNull())
        shared->logo = swtd::soft(ImageFileFormat::loadFrom(BinaryData::logo_jpg, (size_t)BinaryData::logo_jpgSize));
    {
        Graphics::ScopedSaveState s2(g);
        auto lr = Rectangle<float>(27.0f, 27.0f).withPosition(r.getX() + 4.0f, r.getY() + 3.0f);
        Path cl;
        cl.addRoundedRectangle(lr, 2.0f);
        g.reduceClipRegion(cl);
        g.setImageResamplingQuality(Graphics::highResamplingQuality);
        g.drawImage(shared->logo, lr);
    }
    text(g, "SWTDR34MZ", r.getX() + 98.0f, r.getCentreY() + 0.5f, 17.0f, Colour(0xffe6e3da), true, 122.0f);
    Random rn(77);
    for (int i = 0; i < 26; ++i) {              /* pin holes and hairlines in the print */
        const float x = r.getX() + 36.0f + 126.0f * rn.nextFloat(), y = r.getY() + 5.0f + 23.0f * rn.nextFloat();
        g.setColour(Colour(0xff151616).withAlpha(0.75f));
        if (i % 4 == 0)
            g.drawLine(x, y, x + 5.0f * (rn.nextFloat() - 0.3f), y + 5.0f * (rn.nextFloat() - 0.5f), 0.35f);
        else
            g.fillEllipse(x, y, 0.5f + 0.5f * rn.nextFloat(), 0.5f + 0.5f * rn.nextFloat());
    }
    g.setColour(Colours::white.withAlpha(0.22f));
    g.drawLine(r.getX() + 3.0f, r.getY() + 0.4f, r.getRight() - 4.0f, r.getY() + 0.4f, 0.6f);
    g.drawLine(r.getX() + 0.4f, r.getY() + 3.0f, r.getX() + 0.4f, r.getBottom() - 3.0f, 0.5f);
    Path corner;
    corner.addTriangle(r.getRight() - 9.0f, r.getY(), r.getRight(), r.getY(), r.getRight(), r.getY() + 7.0f);
    g.setGradientFill(ColourGradient(Colours::white.withAlpha(0.0f), r.getRight() - 9.0f, r.getY() + 7.0f, Colours::white.withAlpha(0.30f), r.getRight(), r.getY(), false));
    g.fillPath(corner);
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
        bgSkin = shared->skin;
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
    for (const auto &s : sections())
        v.push_back({s.r.reduced(3.0f, 3.0f).withTop(s.r.getY() + (s.r.getY() > Y0 ? 12.5f : 3.0f)).withBottom(s.r.getBottom() + 13.0f),
                     szoom::tabFor(s.name, font(16.0f, true), s.r.getX(), s.r.getBottom() - 11.0f, 22.0f, juce::Justification::horizontallyCentred, s.r.getWidth())});
    return v;
}

/* ------------------------------------------------------------------------------------ the checks */
std::vector<juce::Rectangle<float>> Panel::controlBounds() const
{
    std::vector<juce::Rectangle<float>> v;
    for (auto *k : knobs)
        v.push_back(juce::Rectangle<float>(k->d, k->d).withCentre(k->mid));
    for (auto *s : switches)
        v.push_back(juce::Rectangle<float>(34.0f, 34.0f).withCentre(s->sw));
    for (auto *s : recs)
        v.push_back(juce::Rectangle<float>(34.0f, 34.0f).withCentre(s->sw));
    for (auto *p : plates)
        v.push_back(juce::Rectangle<float>(PLATE_D, PLATE_D).withCentre(p->mid));
    for (auto *l : leds)
        v.push_back(juce::Rectangle<float>(17.0f * l->size, 17.0f * l->size).withCentre(l->mid));
    for (auto *j : jacks)
        v.push_back(juce::Rectangle<float>(PIN_D, PIN_D).withCentre(j->centre).getUnion(juce::Rectangle<float>(9.0f, 9.0f).withCentre(j->tip)));
    v.push_back(display->getBounds().toFloat());
    v.push_back(loopsWin->getBounds().toFloat());
    return v;
}

std::vector<juce::String> Panel::overlaps() const
{
    std::vector<juce::Rectangle<float>> labels;
    {
        juce::Image tiny = swtd::picture(juce::Image::ARGB, 8, 8, true);
        printed = &labels;
        const_cast<Panel *>(this)->makeBackground({0.0f, 0.0f, 8.0f, 8.0f}, 1.0f);
        printed = nullptr;
    }
    auto ctl = controlBounds();
    /* (nothing lies on the frame's lines but the sections' names) */
    const auto secs = sections();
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
    for (auto &c : ctl) {
        bool in = false;
        for (auto &s : secs)
            in = in || s.r.reduced(LINE * 0.5f + 2.0f).contains(c);
        if (!in)
            out.push_back("control " + name(c) + " / the frame");
    }
    for (auto &l : labels) {
        bool ok = l.getY() > YB + LINE;                /* (the name, the sticker: on the case) */
        for (auto &s : secs)
            ok = ok || s.r.reduced(LINE * 0.5f + 1.0f).contains(l) || std::fabs(l.getCentreY() - s.r.getBottom()) < 1.0f;
        if (!ok)
            out.push_back("label " + name(l) + " / the frame");
    }
    return out;
}

juce::AudioProcessorParameter *Panel::tipParam(juce::Component &c, juce::String &label)
{
    if (auto *k = dynamic_cast<Knob *>(&c)) return k->param;
    if (auto *s = dynamic_cast<Switch *>(&c)) return s->param;
    if (dynamic_cast<RecSwitch *>(&c)) label = "REC";
    if (auto *p = dynamic_cast<Plate *>(&c)) label = p->name;
    return nullptr;
}

} // namespace plui

/* ---- the toggle between the two panels: the rendered one, thrown left or right */
void GuiSwitch::paint(juce::Graphics &g)
{
    juce::SharedResourcePointer<plui::Shared> sh;
    const auto c = mid - getPosition().toFloat();
    look::drawPart(g, sh->parts, now == GUI_NEW ? "toggle20" : "toggle00", juce::Rectangle<float>(84.0f, 72.0f).withCentre(c));
    auto name = [&](const char *t, bool left, bool on) {
        g.setFont(font(now == GUI_NEW ? 15.0f : 14.0f, true));
        g.setColour(on ? ink : ink.withMultipliedAlpha(0.55f));
        auto r = left ? juce::Rectangle<float>(c.x - 112.0f, c.y - 12.0f, 84.0f, 24.0f) : juce::Rectangle<float>(c.x + 28.0f, c.y - 12.0f, 84.0f, 24.0f);
        g.drawText(t, r, left ? juce::Justification::centredRight : juce::Justification::centredLeft, false);
    };
    name("CLASSIC", true, now == GUI_CLASSIC);
    name("NEW", false, now == GUI_NEW);
}
