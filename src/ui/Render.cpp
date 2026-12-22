/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (PILSNER-23) */
#include "Render.h"
#include <atomic>
#include <condition_variable>
#include <mutex>
#include <thread>
#include <cmath>

namespace dfui
{
/* ======================================================================================= speed === */
float bucket(float density)
{
    static constexpr float STEPS[] = {0.5f, 0.75f, 1.0f, 1.25f, 1.5f, 1.75f, 2.0f, 2.5f, 3.0f, 3.5f, 4.0f, 5.0f, 6.0f, 7.0f, 8.0f};
    for (float s : STEPS)
        if (density <= s * 1.001f)
            return s;
    return density;
}

namespace
{
std::atomic<juce::uint32> lastMotion{0};
}
void markMotion() { lastMotion.store(juce::jmax((juce::uint32)1, juce::Time::getMillisecondCounter())); }
bool inMotion()
{
    const auto t = lastMotion.load();
    return t != 0 && juce::Time::getMillisecondCounter() - t < 280u;
}

struct Workers::Pool {
    std::mutex m, callLock;
    std::condition_variable wake, done;
    std::vector<std::thread> threads;
    const std::function<void(int)> *job = nullptr;
    int rows = 0, active = 0;
    std::atomic<int> next{0};
    juce::uint64 gen = 0;
    bool quit = false;

    void run(const std::function<void(int)> &fn, int n)
    {
        for (int y; (y = next.fetch_add(1)) < n;)
            fn(y);
    }
    void loop()
    {
        juce::uint64 seen = 0;
        for (;;) {
            std::unique_lock<std::mutex> l(m);
            wake.wait(l, [&] { return quit || gen != seen; });
            if (quit)
                return;
            seen = gen;
            if (job == nullptr)
                continue;
            auto *fn = job;
            const int n = rows;
            ++active;
            l.unlock();
            run(*fn, n);
            l.lock();
            if (--active == 0)
                done.notify_all();
        }
    }
    void parallel(int n, const std::function<void(int)> &fn)
    {
        std::lock_guard<std::mutex> c(callLock);
        {
            std::lock_guard<std::mutex> l(m);
            job = &fn;
            rows = n;
            next.store(0);
            ++gen;
        }
        wake.notify_all();
        run(fn, n);
        std::unique_lock<std::mutex> l(m);
        done.wait(l, [&] { return active == 0; });
        job = nullptr;   /* (a helper waking late finds nothing to do) */
    }
};

namespace
{
std::atomic<Workers::Pool *> livePool{nullptr};
}

Workers::Workers()
{
    /* (held through a juce::SharedResourcePointer: the first panel opened starts them, any more share them) */
    pool = std::make_unique<Pool>();
    const int n = juce::jlimit(0, 31, (int)std::thread::hardware_concurrency() - 1);
    for (int i = 0; i < n; ++i)
        pool->threads.emplace_back([p = pool.get()] { p->loop(); });
    livePool.store(pool.get());
}
Workers::~Workers()
{
    /* (the last panel closes: all of them stopped and waited for, here and now - never left running
     * until the plugin's library is unloaded, where a host waits on them for ever) */
    livePool.store(nullptr);
    std::lock_guard<std::mutex> c(pool->callLock);
    {
        std::lock_guard<std::mutex> l(pool->m);
        pool->quit = true;
    }
    pool->wake.notify_all();
    for (auto &t : pool->threads)
        t.join();
}

void parallelRows(int rows, const std::function<void(int)> &row)
{
    auto *p = livePool.load();
    if (p == nullptr || p->threads.empty() || rows < 8) {
        for (int i = 0; i < rows; ++i)
            row(i);
        return;
    }
    p->parallel(rows, row);
}

namespace
{
inline float clamp01(float x) { return x < 0.0f ? 0.0f : x > 1.0f ? 1.0f : x; }
inline float smooth(float a, float b, float x)
{
    float t = clamp01((x - a) / (b - a));
    return t * t * (3.0f - 2.0f * t);
}

inline uint32_t hash(int x, int y, uint32_t s)
{
    uint32_t h = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u + s * 2246822519u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return h ^ (h >> 16);
}
inline float h01(int x, int y, uint32_t s) { return (float)(hash(x, y, s) & 0xffffff) / 16777216.0f; }
float vnoise(float x, float y, uint32_t s)
{
    int xi = (int)std::floor(x), yi = (int)std::floor(y);
    float fx = x - (float)xi, fy = y - (float)yi;
    fx = fx * fx * (3.0f - 2.0f * fx);
    fy = fy * fy * (3.0f - 2.0f * fy);
    float a = h01(xi, yi, s), b = h01(xi + 1, yi, s), c = h01(xi, yi + 1, s), d = h01(xi + 1, yi + 1, s);
    return a + (b - a) * fx + (c - a) * fy + (a - b - c + d) * fx * fy;
}
float fbm(float x, float y, uint32_t s, int oct = 4)
{
    float v = 0.0f, a = 0.5f, f = 1.0f;
    for (int i = 0; i < oct; i++) {
        v += a * vnoise(x * f, y * f, s + (uint32_t)i * 101u);
        f *= 2.03f;
        a *= 0.5f;
    }
    return v;
}
struct Rng {
    uint32_t s;
    explicit Rng(uint32_t seed) : s(seed ? seed : 1u) {}
    float next()
    {
        s ^= s << 13;
        s ^= s >> 17;
        s ^= s << 5;
        return (float)(s & 0xffffff) / 16777216.0f;
    }
    float range(float a, float b) { return a + (b - a) * next(); }
};
inline void put(juce::Image::BitmapData &bd, int x, int y, float r, float g, float b, float a)
{
    bd.setPixelColour(x, y, juce::Colour::fromFloatRGBA(clamp01(r), clamp01(g), clamp01(b), clamp01(a)));
}
/* a fingerprint's grease at (u, v) in its own frame (-1..1): its ridges in whorls, smeared, faded to its edge */
float printAt(float u, float v, uint32_t seed, float ridges)
{
    float r = std::sqrt(u * u + v * v * 0.75f);
    if (r >= 1.0f)
        return 0.0f;
    float wu = u + 0.35f * (fbm(u * 1.3f + 7.0f, v * 1.3f, seed, 3) - 0.5f);
    float wv = v + 0.35f * (fbm(u * 1.3f, v * 1.3f + 4.0f, seed + 5u, 3) - 0.5f);
    float cu = wu * 1.25f, cv = (wv + 0.35f) * 0.85f;
    float loop = std::sqrt(cu * cu + cv * cv) + 0.22f * cv * std::fabs(cu) - 0.12f * cu;
    float ridge = 0.5f + 0.5f * std::sin(loop * ridges * 6.2832f);
    float press = smooth(0.35f, 0.75f, fbm(u * 2.2f + 1.0f, v * 2.2f, seed + 9u, 3));
    float edge = 1.0f - smooth(0.4f, 1.0f, r);
    float smear = smooth(0.2f, 0.75f, fbm(u * 0.9f + 3.0f, v * 3.5f, seed + 13u, 3));
    return edge * (0.45f * smear + 0.55f * press * ridge) * (0.5f + 0.5f * smear);
}
} // namespace

void addFingerprints(juce::Image &img, float sc, const std::vector<juce::Point<float>> &where, uint32_t seed, juce::Point<float> origin)
{
    juce::Image::BitmapData bd(img, juce::Image::BitmapData::readWrite);
    Rng rnd(seed);
    const float W = (float)img.getWidth() / sc, Hh = (float)img.getHeight() / sc;
    for (auto &pg : where) {
        const juce::Point<float> p = pg - origin;
        float a = rnd.range(-0.9f, 0.9f), sw = rnd.range(14.0f, 19.0f), sh = sw * rnd.range(1.15f, 1.4f);
        float strength = rnd.range(0.5f, 1.0f);
        uint32_t ps = (uint32_t)(rnd.next() * 100000.0f);
        int x0 = juce::jmax(0, (int)((p.x - sh) * sc)), x1 = juce::jmin(img.getWidth() - 1, (int)((p.x + sh) * sc));
        int y0 = juce::jmax(0, (int)((p.y - sh) * sc)), y1 = juce::jmin(img.getHeight() - 1, (int)((p.y + sh) * sc));
        for (int y = y0; y <= y1; y++)
            for (int x = x0; x <= x1; x++) {
                float ux = (float)x / sc - p.x, uy = (float)y / sc - p.y;
                float u = (ux * std::cos(a) + uy * std::sin(a)) / (sw * 0.5f), v = (-ux * std::sin(a) + uy * std::cos(a)) / (sh * 0.5f);
                float f = printAt(u, v, ps, sw / 1.0f) * strength;
                if (f <= 0.0f)
                    continue;
                auto c = bd.getPixelColour(x, y);
                /* on matte off-white: a faint grey of the skin's grease, and a sheen where the lamp falls on it */
                float lx = ((float)x / sc - 0.8f * W) / (0.35f * W), ly = ((float)y / sc - 0.14f * Hh) / (0.3f * Hh);
                float lamp = std::exp(-(lx * lx + ly * ly) * 1.3f);
                float dark = 0.045f * f, shine = 0.05f * f * lamp;
                float r = c.getFloatRed() - dark + shine, g = c.getFloatGreen() - dark * 1.02f + shine,
                      b = c.getFloatBlue() - dark * 1.1f + shine;
                bd.setPixelColour(x, y, juce::Colour::fromFloatRGBA(clamp01(r), clamp01(g), clamp01(b), 1.0f));
            }
    }
}

void drawScratches(juce::Graphics &g, juce::Rectangle<float> area, int n, uint32_t seed, bool onLight)
{
    Rng rnd(seed);
    for (int i = 0; i < n; i++) {
        float x = rnd.range(area.getX(), area.getRight()), y = rnd.range(area.getY(), area.getBottom());
        float a = rnd.range(-0.5f, 0.5f) + (rnd.next() < 0.3f ? 1.57f : 0.0f);
        float l = rnd.range(5.0f, 40.0f);
        juce::Path p;
        p.startNewSubPath(x, y);
        float bend = rnd.range(-0.05f, 0.05f);
        for (int k = 1; k <= 6; k++) {
            float t = (float)k / 6.0f, aa = a + bend * t * 6.0f;
            p.lineTo(x + std::cos(aa) * l * t, y + std::sin(aa) * l * t);
        }
        if (onLight) {
            /* on the paint: a grey groove, dirt in it, its lit lip */
            g.setColour(juce::Colour::fromFloatRGBA(0.35f, 0.34f, 0.32f, rnd.range(0.06f, 0.16f)));
            g.strokePath(p, juce::PathStrokeType(rnd.range(0.3f, 0.6f)));
            g.setColour(juce::Colours::white.withAlpha(0.18f));
            g.strokePath(p, juce::PathStrokeType(0.25f), juce::AffineTransform::translation(-0.35f, -0.35f));
        } else {
            g.setColour(juce::Colours::white.withAlpha(rnd.range(0.025f, 0.09f)));
            g.strokePath(p, juce::PathStrokeType(rnd.range(0.35f, 0.8f)));
        }
    }
}

void drawDust(juce::Graphics &g, juce::Rectangle<float> area, int n, uint32_t seed, float sc)
{
    Rng rnd(seed);
    const float px = 1.0f / sc;
    for (int i = 0; i < n; i++) {
        float x = rnd.range(area.getX(), area.getRight()), y = rnd.range(area.getY(), area.getBottom());
        float s = juce::jmax(px * 0.6f, rnd.range(0.2f, 0.8f) * (rnd.next() < 0.1f ? 1.8f : 1.0f));
        float a = rnd.range(0.3f, 0.85f);
        /* dust on a light panel: grey specks (and a few darker grains), each its tiny shadow */
        g.setColour(juce::Colours::black.withAlpha(0.12f * a));
        g.fillEllipse(x - s + s * 0.5f, y - s + s * 0.7f, 2 * s, 2 * s);
        float tone = rnd.next() < 0.2f ? rnd.range(0.2f, 0.35f) : rnd.range(0.48f, 0.62f);
        g.setColour(juce::Colour::fromFloatRGBA(tone, tone * 0.97f, tone * 0.93f, a));
        g.fillEllipse(x - s, y - s, 2 * s, 2 * s);
    }
    for (int i = 0; i < n / 50 + 1; i++) {
        float x = rnd.range(area.getX(), area.getRight()), y = rnd.range(area.getY(), area.getBottom());
        juce::Path p;
        p.startNewSubPath(x, y);
        float a = rnd.range(0.0f, 6.28f), l = rnd.range(3.0f, 10.0f);
        p.cubicTo(x + std::cos(a) * l * 0.4f + rnd.range(-2.0f, 2.0f), y + std::sin(a) * l * 0.4f + rnd.range(-2.0f, 2.0f),
                  x + std::cos(a) * l * 0.7f + rnd.range(-2.0f, 2.0f), y + std::sin(a) * l * 0.7f + rnd.range(-2.0f, 2.0f),
                  x + std::cos(a) * l, y + std::sin(a) * l);
        g.setColour(juce::Colour::fromFloatRGBA(0.4f, 0.39f, 0.37f, rnd.range(0.15f, 0.3f)));
        g.strokePath(p, juce::PathStrokeType(rnd.range(0.2f, 0.35f)));
    }
}

juce::Image renderGlass(float w, float h, float sc, uint32_t seed)
{
    const int W = juce::jmax(2, (int)std::ceil(w * sc)), Hh = juce::jmax(2, (int)std::ceil(h * sc));
    juce::Image img(juce::Image::ARGB, W, Hh, true);
    juce::Image::BitmapData bd(img, juce::Image::BitmapData::writeOnly);
    Rng rnd(seed);
    const float cx = rnd.range(0.55f, 0.75f) * w, cy = rnd.range(0.45f, 0.7f) * h, a = rnd.range(-0.6f, 0.6f);
    parallelRows(Hh, [&](int y) {
        for (int x = 0; x < W; x++) {
            float ux = (float)x / sc, uy = (float)y / sc;
            /* the lamp in the glass: a soft diagonal band at the upper right, faint */
            float band = std::exp(-std::pow(((ux / w) * 0.9f - (uy / h) * 0.35f - 0.78f) * 6.0f, 2.0f)) * (1.0f - uy / h * 0.6f);
            float u = ((ux - cx) * std::cos(a) + (uy - cy) * std::sin(a)) / 9.0f, v = (-(ux - cx) * std::sin(a) + (uy - cy) * std::cos(a)) / 12.0f;
            float f = printAt(u, v, seed, 14.0f);
            float wipe = 0.35f * smooth(0.55f, 0.8f, fbm(ux * 0.05f, uy * 0.4f, seed + 4u, 3));
            float al = juce::jmax(band * 0.085f, juce::jmax(f * 0.13f, wipe * 0.045f));
            if (al > 0.002f)
                put(bd, x, y, 0.86f, 0.89f, 0.95f, al);
        }
    });
    return img;
}

} // namespace dfui
