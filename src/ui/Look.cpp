/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (PILSNER-23) */
#include "Look.h"
#include "Render.h"
#include "BinaryData.h"
#include <cmath>
#include "../../common/SwtdPicture.h"

namespace look
{
using juce::Colour;
using juce::Image;

const char *const SKIN_NAME[NSKIN] = {"DARK GREEN", "GRAPHITE", "MINT", "WHITE"};
const Palette &colours(int skin)
{
    using C = Colour;
    static const Palette P[NSKIN] = {
        {C(0xff35534a), C(0xff131916), C(0xffb9dcc4), C(0xff8fc7a5), C(0xffcfe6d6), C(0xffb9dcc4), C(0xff14201b)},
        {C(0xff45494b), C(0xff131415), C(0xffd3d8d8), C(0xffc3cbcb), C(0xffdfe3e2), C(0xffd0d5d5), C(0xff17191a)},
        {C(0xff86ab94), C(0xff131916), C(0xffb4d6be), C(0xff9accaa), C(0xff101613), C(0xff131916), C(0xffb9dcc4)},
        {C(0xffa9adae), C(0xff131415), C(0xffd3d5d6), C(0xffcfd4d6), C(0xff131415), C(0xff131415), C(0xffe0e2e3)}};
    return P[juce::jlimit(0, NSKIN - 1, skin)];
}

/* ------------------------------------------------------------------------------- the parts --- */
static Image halfOf(const Image &src)
{
    const int w = juce::jmax(1, src.getWidth() / 2), h = juce::jmax(1, src.getHeight() / 2);
    Image half(Image::ARGB, w, h, true, juce::SoftwareImageType());
    const Image::BitmapData a(src, Image::BitmapData::readOnly);
    Image::BitmapData o(half, Image::BitmapData::writeOnly);
    for (int y = 0; y < h; ++y) {
        const juce::uint8 *t = a.getLinePointer(y * 2), *u = a.getLinePointer(y * 2 + 1);
        juce::uint8 *d = o.getLinePointer(y);
        for (int i = 0; i < w; ++i)
            for (int k = 0; k < 4; ++k)              /* (premultiplied: right as it is) */
                d[i * 4 + k] = (juce::uint8)((t[i * 8 + k] + t[i * 8 + 4 + k] + u[i * 8 + k] + u[i * 8 + 4 + k] + 2) / 4);
    }
    return half;
}

static Image load(const juce::String &name)
{
    int n = 0;
    const char *d = BinaryData::getNamedResource((name + "_png").toRawUTF8(), n);
    Image im = d != nullptr ? swtd::soft(juce::ImageFileFormat::loadFrom(d, (size_t)n)) : Image();
    jassert(im.isValid());
    if (im.isNull())
        im = swtd::picture(Image::ARGB, 2, 2, true);
    return juce::SoftwareImageType().convert(im.convertedToFormat(Image::ARGB));
}

static const Image &pick(std::vector<Image> &v, float pixels)
{
    if (v.size() == 1)
        while (v.back().getWidth() > 24)
            v.push_back(halfOf(v.back()));
    size_t k = 0;
    while (k + 1 < v.size() && (float)v[k + 1].getWidth() >= pixels * 0.92f)
        ++k;
    return v[k];
}

const Image &part(Parts &p, const juce::String &name, float pixels)
{
    auto &v = p.pics[name];
    if (v.empty())
        v.push_back(load(name));
    return pick(v, pixels);
}

void drawPart(juce::Graphics &g, Parts &p, const juce::String &name, juce::Rectangle<float> r, float alpha)
{
    const auto &im = part(p, name, r.getWidth() * g.getInternalContext().getPhysicalPixelScaleFactor());
    juce::Graphics::ScopedSaveState ss(g);
    g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
    g.setOpacity(alpha);
    g.drawImage(im, r, juce::RectanglePlacement::stretchToFit);
}

View viewAt(juce::Point<float> at, float w, float h)
{
    return {juce::jlimit(0, 4, (int)(at.x / w * 5.0f)), juce::jlimit(0, 2, (int)(at.y / h * 3.0f))};
}
juce::Point<float> View::lean(float k, float height) const
{
    return {std::tan((float)(ix - 2) * 0.5f * k) * height, -std::tan((float)(1 - iy) * 0.72f * k) * height};
}

/* ------------------------------------------------------------------------------- the knobs --- */
void drawWhiteKnob(juce::Graphics &g, Parts &p, juce::Point<float> c, float d, View v, float angle, uint32_t seed)
{
    using namespace juce;
    const float k = d / 62.0f, R = 31.0f * k;
    drawPart(g, p, "white" + v.id(), Rectangle<float>(108.0f * k, 108.0f * k).withCentre(c));
    const auto top = c + v.lean(KNOB_LEAN, 24.6f * k), low = c + v.lean(KNOB_LEAN, 17.0f * k);
    const Point<float> dir(std::sin(angle), -std::cos(angle)), side(-dir.y, dir.x);
    /* the disc's years: a thumb's grey in it, its plastic a shade older, a hairline */
    Random rn((int64)seed * 7919 + 13);
    rn.nextInt();
    {
        const float r = R * 0.545f;
        Path disc;
        disc.addEllipse(Rectangle<float>(r * 2.0f, r * 2.0f).withCentre(top));
        Graphics::ScopedSaveState ss(g);
        g.reduceClipRegion(disc);
        g.setColour(Colour(0xffd8c48a).withAlpha(0.03f + 0.10f * rn.nextFloat() * rn.nextFloat()));
        g.fillEllipse(Rectangle<float>(r * 2.0f, r * 2.0f).withCentre(top));
        for (int i = 0; i < 3; ++i) {
            const float a = rn.nextFloat() * 6.28f + angle, q = r * (0.2f + 0.6f * rn.nextFloat()), s = r * (0.4f + 0.5f * rn.nextFloat());
            const Point<float> m(top.x + std::cos(a) * q, top.y + std::sin(a) * q);
            g.setGradientFill(ColourGradient(Colour(0xff4a443a).withAlpha(0.03f + 0.07f * rn.nextFloat()), m, Colour(0x004a443a), m.translated(s, 0.0f), true));
            g.fillEllipse(Rectangle<float>(s * 2.0f, s * 2.0f).withCentre(m));
        }
        if (rn.nextFloat() < 0.6f) {
            const float a = rn.nextFloat() * 6.28f + angle, l = r * (0.3f + 0.6f * rn.nextFloat());
            const Point<float> m(top.x + std::cos(a) * r * 0.4f, top.y + std::sin(a) * r * 0.4f), e(m.x + std::cos(a + 1.2f) * l, m.y + std::sin(a + 1.2f) * l);
            g.setColour(Colour(0xff5a5248).withAlpha(0.20f));
            g.drawLine({m, e}, 0.35f);
        }
    }
    /* the pointer: a white ridge from the disc down over the grip's shoulder, its lit side and its shaded one */
    const auto a = top + dir * (R * 0.36f), b = top + dir * (R * 0.70f), e = low + dir * (R * 0.90f);
    auto ridge = [&](float w) {
        Path q;
        q.startNewSubPath(a + side * w);
        q.lineTo(b + side * w);
        q.lineTo(e + side * w * 0.94f);
        q.lineTo(e - side * w * 0.94f);
        q.lineTo(b - side * w);
        q.lineTo(a - side * w);
        q.closeSubPath();
        return q.createPathWithRoundedCorners(0.7f * k);
    };
    const float w = 2.35f * k;
    g.setColour(Colours::black.withAlpha(0.30f));
    g.fillPath(ridge(w), AffineTransform::translation(1.0f * k, 1.3f * k));
    g.setGradientFill(ColourGradient(Colour(0xfff1f0ea), a, Colour(0xffcfcec7), e, false));
    g.fillPath(ridge(w));
    /* (its flank on the lamp's side catches it, the other falls away) */
    const float facing = side.x * -0.65f + side.y * -0.75f;
    const auto lit = side * (w * (facing > 0.0f ? 1.0f : -1.0f)), dark = side * (w * (facing > 0.0f ? -1.0f : 1.0f));
    g.setColour(Colours::white.withAlpha(0.75f * std::fabs(facing)));
    g.drawLine({a + lit * 0.82f, b + lit * 0.82f}, 0.6f * k);
    g.drawLine({b + lit * 0.82f, e + lit * 0.78f}, 0.6f * k);
    g.setColour(Colour(0xff6b6a64).withAlpha(0.35f + 0.35f * std::fabs(facing)));
    g.drawLine({a + dark * 0.86f, b + dark * 0.86f}, 0.7f * k);
    g.drawLine({b + dark * 0.86f, e + dark * 0.82f}, 0.7f * k);
    g.setColour(Colour(0xff8f8e88).withAlpha(0.6f));
    g.drawLine({e + side * w * 0.8f, e - side * w * 0.8f}, 0.8f * k);
}

juce::Image blackKnob(Parts &p, float angle, float pixels)
{
    using namespace juce;
    const float pos = jlimit(0.0f, 30.0f, radiansToDegrees(angle) / 10.0f + 15.0f);
    const int i0 = jmin(29, (int)pos);
    const float t = pos - (float)i0;
    const int S = jmax(8, roundToInt(pixels));
    Image two[2];
    for (int k = 0; k < 2; ++k) {
        two[k] = Image(Image::ARGB, S, S, true, SoftwareImageType());
        const auto &im = part(p, "black" + String(i0 + k).paddedLeft('0', 2), (float)S);
        Graphics g(two[k]);
        g.setImageResamplingQuality(Graphics::highResamplingQuality);
        /* (turned by the few degrees between: the light on it hardly moves) */
        const float turn = degreesToRadians((pos - (float)(i0 + k)) * 10.0f), z = (float)S / (float)im.getWidth();
        g.drawImageTransformed(im, AffineTransform::scale(z).rotated(turn, (float)S * 0.5f, (float)S * 0.5f));
    }
    /* the one melts into the other */
    const Image::BitmapData b(two[1], Image::BitmapData::readOnly);
    Image::BitmapData a(two[0], Image::BitmapData::readWrite);
    const int f = roundToInt(t * 256.0f);
    for (int y = 0; y < S; ++y) {
        juce::uint8 *d = a.getLinePointer(y);
        const juce::uint8 *s = b.getLinePointer(y);
        for (int x = 0; x < S * 4; ++x)
            d[x] = (juce::uint8)((d[x] * (256 - f) + s[x] * f + 128) >> 8);
    }
    return two[0];
}

void drawWear(juce::Graphics &g, juce::Point<float> c, float r, float angle, uint32_t seed, bool steel)
{
    using namespace juce;
    Random rn((int64)seed * 6151 + 29);
    rn.nextInt();
    Graphics::ScopedSaveState ss(g);
    Path disc;
    disc.addEllipse(Rectangle<float>(r * 2.0f, r * 2.0f).withCentre(c));
    g.reduceClipRegion(disc);
    auto at = [&](float a, float q) { return Point<float>(c.x + std::cos(a) * q, c.y + std::sin(a) * q); };
    for (int i = 0; i < 3; ++i) {
        const auto m = at(rn.nextFloat() * 6.28f + angle, r * (0.15f + 0.65f * rn.nextFloat()));
        const float s = r * (0.35f + 0.45f * rn.nextFloat()), al = steel ? 0.07f + 0.10f * rn.nextFloat() : 0.025f + 0.05f * rn.nextFloat();
        const auto col = (steel && i != 1 ? Colour(0xff2a2620) : Colour(0xffe8ece8)).withAlpha(al);
        g.setGradientFill(ColourGradient(col, m, col.withAlpha(0.0f), m.translated(s, 0.0f), true));
        g.fillEllipse(Rectangle<float>(s * 2.0f, s * 2.0f).withCentre(m));
    }
    const int n = 2 + rn.nextInt(4);
    for (int i = 0; i < n; ++i) {
        const float a = rn.nextFloat() * 6.28f + angle, l = r * (0.15f + 0.5f * rn.nextFloat());
        const auto m = at(a, r * (0.2f + 0.6f * rn.nextFloat()));
        const float t = a + 1.1f + rn.nextFloat();
        g.setColour((steel && (i & 1) ? Colours::black : Colours::white).withAlpha(steel ? 0.13f + 0.12f * rn.nextFloat() : 0.06f + 0.08f * rn.nextFloat()));
        g.drawLine({m, m.translated(std::cos(t) * l, std::sin(t) * l)}, 0.3f + 0.2f * rn.nextFloat());
    }
}

/* ------------------------------------------------------------------------------- the clips --- */
/* Two renders, the boot black and the boot white: what is in both is the lamp's glint and the steel, what only the white
 * one has is the boot's own colour under the light. */
void drawClip(juce::Graphics &g, Parts &p, juce::Point<float> at, int dir, juce::Colour c, bool shadow, float size)
{
    using namespace juce;
    dir = ((dir % CLIP_DIRS) + CLIP_DIRS) % CLIP_DIRS;
    const String base = "clip" + String(dir).paddedLeft('0', 2);
    const auto r = Rectangle<float>(100.0f * size, 100.0f * size).withCentre(at);
    if (shadow) {
        drawPart(g, p, base + "s", r);
        return;
    }
    const String key = base + "#" + c.withAlpha(1.0f).toString();
    auto &v = p.pics[key];
    if (v.empty()) {
        Image k = load(base + "k").createCopy();
        const Image w = load(base + "w");
        const Image::BitmapData wd(w, Image::BitmapData::readOnly);
        Image::BitmapData kd(k, Image::BitmapData::readWrite);
        const int bgr[3] = {c.getBlue(), c.getGreen(), c.getRed()};
        for (int y = 0; y < k.getHeight(); ++y) {
            juce::uint8 *d = kd.getLinePointer(y);
            const juce::uint8 *s = wd.getLinePointer(y);
            for (int x = 0; x < k.getWidth(); ++x, d += 4, s += 4) {
                auto *px = (PixelARGB *)(void *)d;
                const auto *wx = (const PixelARGB *)(const void *)s;
                const int al = px->getAlpha();
                auto mix = [&](int lo, int hi, int col) { return (juce::uint8)jlimit(0, al, lo + (int)((float)jmax(0, hi - lo) * 1.12f * (float)col / 255.0f)); };
                *px = PixelARGB((juce::uint8)al, mix(px->getRed(), wx->getRed(), bgr[2]), mix(px->getGreen(), wx->getGreen(), bgr[1]), mix(px->getBlue(), wx->getBlue(), bgr[0]));
            }
        }
        v.push_back(k);
    }
    const auto &im = pick(v, r.getWidth() * g.getInternalContext().getPhysicalPixelScaleFactor());
    Graphics::ScopedSaveState ss(g);
    g.setImageResamplingQuality(Graphics::highResamplingQuality);
    g.setOpacity(1.0f);
    g.drawImage(im, r, RectanglePlacement::stretchToFit);
}

/* ------------------------------------------------------------------------------- the paint --- */
namespace
{
inline uint32_t hash(int x, int y, uint32_t s)
{
    uint32_t h = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u + s * 2246822519u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return h ^ (h >> 16);
}
inline float h01(int x, int y, uint32_t s) { return (float)(hash(x, y, s) & 0xffffff) / 16777216.0f; }
inline float vnoise(float x, float y, uint32_t s)
{
    const int xi = (int)std::floor(x), yi = (int)std::floor(y);
    float fx = x - (float)xi, fy = y - (float)yi;
    fx = fx * fx * (3.0f - 2.0f * fx);
    fy = fy * fy * (3.0f - 2.0f * fy);
    const float a = h01(xi, yi, s), b = h01(xi + 1, yi, s), c = h01(xi, yi + 1, s), d = h01(xi + 1, yi + 1, s);
    return a + (b - a) * fx + (c - a) * fy + (a - b - c + d) * fx * fy;
}
inline float smooth(float a, float b, float x)
{
    const float t = juce::jlimit(0.0f, 1.0f, (x - a) / (b - a));
    return t * t * (3.0f - 2.0f * t);
}
} // namespace

juce::Image renderPanel(float w, float h, float sc, juce::Rectangle<float> area, int skin, juce::Rectangle<float> frame,
                        const std::vector<juce::Rectangle<float>> &cells, const std::vector<juce::Rectangle<float>> &pills)
{
    using namespace juce;
    if (area.isEmpty())
        area = {0.0f, 0.0f, w, h};
    const int W = jmax(2, (int)std::ceil(area.getWidth() * sc)), H = jmax(2, (int)std::ceil(area.getHeight() * sc));
    /* where the black is: the frame, less its cells, with the names' plates */
    Image mask(Image::ARGB, W, H, true, SoftwareImageType());
    {
        Graphics g(mask);
        g.addTransform(AffineTransform::translation(-area.getX(), -area.getY()).scaled(sc));
        Path p;
        p.addRoundedRectangle(frame, 15.0f);
        for (auto &c : cells)
            p.addRoundedRectangle(c, 11.0f);
        p.setUsingNonZeroWinding(false);
        g.setColour(Colours::white);
        g.fillPath(p);
        for (auto &q : pills)
            g.fillRoundedRectangle(q, q.getHeight() * 0.42f);
    }
    Image img(Image::RGB, W, H, false, SoftwareImageType());
    {
        const Image::BitmapData md(mask, Image::BitmapData::readOnly);
        Image::BitmapData bd(img, Image::BitmapData::writeOnly);
        const Colour pc = colours(skin).paint;
        const float P[3] = {pc.getFloatRed(), pc.getFloatGreen(), pc.getFloatBlue()};
        const float fine = 1.0f / sc;                       /* (the grain: seen as far as the screen can show it) */
        const float grain = jlimit(0.35f, 1.0f, sc * 0.55f);
        dfui::parallelRows(H, [&](int y) {
            const juce::uint8 *m = md.getLinePointer(y);
            for (int x = 0; x < W; ++x) {
                const float ux = area.getX() + ((float)x + 0.5f) * fine, uy = area.getY() + ((float)y + 0.5f) * fine;
                const float black = (float)((const PixelARGB *)(const void *)(m + x * 4))->getAlpha() / 255.0f;
                /* the lamp, upper left: a broad soft light that runs out over the powder coat; the room gets darker to the lower right */
                const float lx = (ux - 0.24f * w) / (0.60f * w), ly = (uy - 0.10f * h) / (0.75f * h);
                const float lamp = std::exp(-(lx * lx + ly * ly));
                const float room = 1.0f - 0.085f * (ux / w) - 0.075f * (uy / h);
                const float cloud = vnoise(ux * 0.006f, uy * 0.008f, 41u) - 0.5f;
                /* the coat's grain: little humps, lit on the lamp's side */
                const float n0 = vnoise(ux * 1.15f, uy * 1.15f, 7u) + 0.6f * vnoise(ux * 2.3f, uy * 2.3f, 8u);
                const float n1 = vnoise(ux * 1.15f + 0.45f, uy * 1.15f + 0.5f, 7u) + 0.6f * vnoise(ux * 2.3f + 0.45f, uy * 2.3f + 0.5f, 8u);
                const float hump = (n1 - n0) * grain;
                float r = 0.0f, g = 0.0f, b = 0.0f;
                {
                    float l = (0.945f + 0.085f * lamp) * room + 0.018f * cloud + hump * (0.020f + 0.020f * lamp);
                    /* the case's folds: lit along the top and the left, falling away below and at the right */
                    const float eT = uy, eL = ux, eB = h - uy, eR = w - ux;
                    l += 0.07f * (1.0f - smooth(0.0f, 7.0f, eT)) + 0.045f * (1.0f - smooth(0.0f, 6.0f, eL));
                    l -= 0.20f * (1.0f - smooth(0.0f, 9.0f, eB)) + 0.13f * (1.0f - smooth(0.0f, 7.0f, eR));
                    l += 0.05f * std::exp(-std::pow((eB - 11.0f) / 2.2f, 2.0f)) + 0.03f * std::exp(-std::pow((eR - 9.0f) / 1.8f, 2.0f));
                    r = P[0] * l + 0.030f * lamp, g = P[1] * l + 0.028f * lamp, b = P[2] * l + 0.024f * lamp;
                }
                if (black > 0.0f) {
                    /* the frame: black wrinkle paint, its crests catching the lamp */
                    const float q0 = vnoise(ux * 0.85f, uy * 0.85f, 21u) + 0.7f * vnoise(ux * 1.9f, uy * 1.9f, 22u);
                    const float q1 = vnoise(ux * 0.85f + 0.5f, uy * 0.85f + 0.55f, 21u) + 0.7f * vnoise(ux * 1.9f + 0.5f, uy * 1.9f + 0.55f, 22u);
                    const float crest = jmax(0.0f, (q1 - q0) * grain);
                    const float v = 0.070f + 0.018f * lamp + crest * (0.16f + 0.16f * lamp);
                    const float kr = v * 0.97f, kg = v * 1.02f, kb = v;
                    r += (kr - r) * black, g += (kg - g) * black, b += (kb - b) * black;
                }
                bd.setPixelColour(x, y, Colour::fromFloatRGBA(jlimit(0.0f, 1.0f, r), jlimit(0.0f, 1.0f, g), jlimit(0.0f, 1.0f, b), 1.0f));
            }
        });
    }
    return img;
}
} // namespace look
