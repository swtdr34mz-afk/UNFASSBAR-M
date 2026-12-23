/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (UNFASSBAR M) */
#include "Art.h"
#include "BinaryData.h"
#include <cmath>
#include <map>
#include "../common/SwtdPicture.h"

using juce::Colour;
using juce::Image;
namespace Colours = juce::Colours;

namespace {
constexpr float PI = 3.14159265f;

inline juce::uint32 hash2(int x, int y, juce::uint32 seed)
{
    juce::uint32 h = (juce::uint32)x * 374761393u + (juce::uint32)y * 668265263u + seed * 2246822519u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return h ^ (h >> 16);
}
inline float hf(juce::uint32 h) { return (float)(h & 0xffffff) / 16777216.0f; }
float vnoise(float x, float y, juce::uint32 seed)
{
    int xi = (int)std::floor(x), yi = (int)std::floor(y);
    float fx = x - (float)xi, fy = y - (float)yi;
    fx = fx * fx * (3.0f - 2.0f * fx); fy = fy * fy * (3.0f - 2.0f * fy);
    float a = hf(hash2(xi, yi, seed)), b = hf(hash2(xi + 1, yi, seed)), c = hf(hash2(xi, yi + 1, seed)), d = hf(hash2(xi + 1, yi + 1, seed));
    return a + (b - a) * fx + (c - a) * fy + (a - b - c + d) * fx * fy;
}
inline float smooth(float a, float b, float x) { float t = juce::jlimit(0.0f, 1.0f, (x - a) / (b - a)); return t * t * (3 - 2 * t); }
inline juce::uint8 c8(float v) { return (juce::uint8)juce::jlimit(0, 255, (int)std::lround(v)); }

struct Rng {
    juce::uint32 s;
    explicit Rng(juce::uint32 seed) : s(seed | 1u) {}
    float next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return (float)(s >> 8) / 16777216.0f; }
    float bi() { return next() * 2.0f - 1.0f; }
};
} // namespace

namespace um_art {

static std::map<int, std::vector<Image>> &partCache() { static std::map<int, std::vector<Image>> c; return c; }
void releaseCaches() { partCache().clear(); }

/* a rendered picture and its halves (small on the screen without flicker) */
static const std::vector<Image> &partLevels(PartId id)
{
    auto &v = partCache()[(int)id];
    if (v.empty()) {
#define P(n) { BinaryData::n##_png, BinaryData::n##_pngSize }
        static const struct { const char *d; int n; } SRC[NPARTS] = { { BinaryData::panel_jpg, BinaryData::panel_jpgSize }, { BinaryData::faders_jpg, BinaryData::faders_jpgSize },
                                                                      P(led0), P(led1), P(cap0), P(cap1), P(cap2), P(cap3) };
#undef P
        auto im = swtd::soft(juce::ImageFileFormat::loadFrom(SRC[id].d, (size_t)SRC[id].n)).convertedToFormat(Image::ARGB);
        v.push_back(im);
        /* (halved again and again, each pixel the mean of four: small on the screen without flicker) */
        while (im.getWidth() > 40) {
            const int w = im.getWidth() / 2, h = im.getHeight() / 2;
            Image o(Image::ARGB, w, h, true, juce::SoftwareImageType());
            {
                juce::Image::BitmapData a(im, juce::Image::BitmapData::readOnly), b(o, juce::Image::BitmapData::writeOnly);
                for (int y = 0; y < h; y++)
                    for (int x = 0; x < w; x++) {
                        int c[4] = { 0, 0, 0, 0 };
                        for (int k = 0; k < 4; k++) {
                            auto *q = reinterpret_cast<const juce::PixelARGB *>(a.getPixelPointer(2 * x + (k & 1), 2 * y + (k >> 1)));
                            c[0] += q->getAlpha(); c[1] += q->getRed(); c[2] += q->getGreen(); c[3] += q->getBlue();
                        }
                        reinterpret_cast<juce::PixelARGB *>(b.getPixelPointer(x, y))->setARGB((juce::uint8)((c[0] + 2) / 4), (juce::uint8)((c[1] + 2) / 4), (juce::uint8)((c[2] + 2) / 4), (juce::uint8)((c[3] + 2) / 4));
                    }
            }
            v.push_back(o);
            im = o;
        }
    }
    return v;
}

void part(juce::Graphics &g, PartId id, juce::Point<float> c, float width, float at, float alpha, float turn)
{
    auto &v = partLevels(id);
    const float px = width * g.getInternalContext().getPhysicalPixelScaleFactor();
    size_t k = 0;
    while (k + 1 < v.size() && (float)v[k + 1].getWidth() >= px * 0.98f) k++;
    const float h = width * (float)v[0].getHeight() / (float)v[0].getWidth();
    juce::Graphics::ScopedSaveState ss(g);
    g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
    g.setOpacity(alpha);
    if (turn != 0.0f) g.addTransform(juce::AffineTransform::rotation(turn, c.x, c.y));
    g.drawImage(v[k], { c.x - width * at, c.y - h * at, width, h }, juce::RectanglePlacement::stretchToFit);
}

void baked(juce::Graphics &g, PartId id, juce::Rectangle<float> r) { part(g, id, r.getTopLeft(), r.getWidth(), 0.0f); }

void glass(juce::Graphics &g, juce::Rectangle<float> r, bool faders)
{
    juce::Graphics::ScopedSaveState ss(g);
    g.reduceClipRegion(r.toNearestInt());
    /* the bezel's shadow along the top and the left (the lamp stands there), the picture a touch darker at the far end */
    g.setGradientFill(juce::ColourGradient(Colours::black.withAlpha(0.45f), 0.0f, r.getY(), Colours::transparentBlack, 0.0f, r.getY() + 7.0f, false)); g.fillRect(r);
    g.setGradientFill(juce::ColourGradient(Colours::black.withAlpha(0.35f), r.getX(), 0.0f, Colours::transparentBlack, r.getX() + 7.0f, 0.0f, false)); g.fillRect(r);
    /* the room in the glass: a breath of the studio light in the corner it stands at, no more (no shapes across the screen) */
    juce::ColourGradient lit(Colour(0xffe6ecfa).withAlpha(0.055f), r.getX(), r.getY(), Colour(0x00e6ecfa), r.getX() + r.getHeight() * 1.05f, r.getY(), true);
    lit.addColour(0.4, Colour(0xffe6ecfa).withAlpha(0.020f)); g.setGradientFill(lit); g.fillRect(r);
    /* dust on it: motes, seen best where the lamp is; two fine hairs */
    Rng rn(faders ? 0x0F1Du : 0x0F0Du);
    const int n = (int)(r.getWidth() * r.getHeight() / 2100.0f);
    for (int k = 0; k < n; k++) {
        const float x = rn.next(), y = rn.next(), lit = std::exp(-((x - 0.22f) * (x - 0.22f) * 7.0f + y * y * 2.5f)), z = 0.35f + 0.75f * rn.next() * rn.next();
        g.setColour(Colour(0xffe9ecf2).withAlpha((0.05f + 0.20f * lit) * (0.4f + 0.6f * rn.next())));
        g.fillEllipse(r.getX() + x * r.getWidth(), r.getY() + y * r.getHeight(), z, z * (0.7f + 0.4f * rn.next()));
    }
    auto hair = [&](float x, float y, float a, float bend, float len) {
        juce::Path p; p.startNewSubPath(x, y);
        for (int k = 0; k < 14; k++) { x += std::cos(a) * len / 14.0f; y += std::sin(a) * len / 14.0f; a += bend * (0.6f + 0.07f * (float)k); p.lineTo(x, y); }
        g.setColour(Colour(0xffe9ecf2).withAlpha(0.20f)); g.strokePath(p, juce::PathStrokeType(0.42f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    };
    hair(r.getX() + r.getWidth() * 0.415f, r.getY() + r.getHeight() * 0.235f, 0.5f, 0.10f, 26.0f);
    if (!faders) hair(r.getX() + r.getWidth() * 0.86f, r.getY() + r.getHeight() * 0.60f, -0.9f, -0.07f, 19.0f);
}

void sticker(juce::Graphics &g, juce::Rectangle<float> st, const juce::Image &tag)
{
    juce::Graphics::ScopedSaveState ss(g);
    g.addTransform(juce::AffineTransform::rotation(-0.012f, st.getCentreX(), st.getCentreY()));
    const float rad = 4.0f;
    juce::Path body; body.addRoundedRectangle(st, rad);
    for (int i = 4; i >= 1; i--) { g.setColour(Colours::black.withAlpha(0.13f * (float)(5 - i) / 4.0f)); g.fillRoundedRectangle(st.translated(0.6f * (float)i, 0.8f * (float)i), rad); }
    g.setGradientFill(juce::ColourGradient(Colour(0xff26272b), st.getX(), st.getY(), Colour(0xff17181b), st.getRight(), st.getBottom(), false)); g.fillPath(body);
    {
        juce::Graphics::ScopedSaveState s2(g);
        g.reduceClipRegion(body);
        Rng q(808);
        for (int i = 0; i < (int)(st.getWidth() * st.getHeight() * 0.2f); i++) {   /* (the vinyl's fine satin grain) */
            g.setColour(q.next() < 0.5f ? Colours::white.withAlpha(0.025f) : Colours::black.withAlpha(0.05f));
            g.fillRect(st.getX() + q.next() * st.getWidth(), st.getY() + q.next() * st.getHeight(), 0.8f, 0.8f);
        }
        juce::Point<float> c(st.getX() + st.getWidth() * 0.25f, st.getY());
        g.addTransform(juce::AffineTransform::scale(1.0f, 0.35f, c.x, c.y));
        g.setGradientFill(juce::ColourGradient(Colours::white.withAlpha(0.09f), c.x, c.y, Colours::transparentWhite, c.x + st.getWidth() * 0.6f, c.y, true));
        g.fillEllipse(juce::Rectangle<float>(st.getWidth() * 1.2f, st.getWidth() * 1.2f).withCentre(c));
    }
    /* the print: an old off-white, patchy, rubbed back at the letters' feet, scratched, pin-holed */
    auto in = st.reduced(st.getHeight() * 0.30f, st.getHeight() * 0.24f);
    auto fit = juce::RectanglePlacement(juce::RectanglePlacement::centred).appliedTo(tag.getBounds().toFloat(), in);
    const int IW = tag.getWidth(), IH = tag.getHeight();
    Image ink(Image::ARGB, IW, IH, true, juce::SoftwareImageType());
    {
        auto src = tag.convertedToFormat(Image::ARGB);
        juce::Image::BitmapData a(src, juce::Image::BitmapData::readOnly), b(ink, juce::Image::BitmapData::writeOnly);
        for (int y = 0; y < IH; y++)
            for (int x = 0; x < IW; x++) {
                auto c = a.getPixelColour(x, y);
                float v = c.getFloatAlpha() * c.getBrightness();
                float blot = vnoise((float)x * 0.035f, (float)y * 0.05f, 501), fine = vnoise((float)x * 0.35f, (float)y * 0.35f, 502);
                float keep = 0.80f + 0.35f * (blot - 0.5f) - 0.30f * smooth(0.45f, 1.0f, (float)y / (float)IH) * vnoise((float)x * 0.02f, 3.0f, 503);
                if (fine > 0.90f - 0.14f * smooth(0.4f, 0.8f, blot)) keep *= 0.25f;
                b.setPixelColour(x, y, Colour(0xffe3dfd3).withAlpha(juce::jlimit(0.0f, 1.0f, v * keep)));
            }
    }
    g.setOpacity(1.0f); g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
    g.drawImage(ink, fit, juce::RectanglePlacement::stretchToFit);
    /* the cut edge: lit along the top and the left, dark along the bottom and the right; one corner lifting */
    g.setColour(Colours::black.withAlpha(0.5f)); g.drawRoundedRectangle(st, rad, 0.8f);
    g.setColour(Colours::white.withAlpha(0.22f)); g.drawLine(st.getX() + rad, st.getY() + 0.5f, st.getRight() - rad, st.getY() + 0.5f, 0.9f); g.drawLine(st.getX() + 0.5f, st.getY() + rad, st.getX() + 0.5f, st.getBottom() - rad, 0.7f);
    {
        auto k = st.getBottomRight();
        juce::Path lift; lift.startNewSubPath(k.x - 12.0f, k.y); lift.quadraticTo(k.x - 3.0f, k.y - 1.0f, k.x, k.y - 11.0f); lift.lineTo(k.x, k.y); lift.closeSubPath();
        g.setColour(Colours::black.withAlpha(0.45f)); g.fillPath(lift, juce::AffineTransform::translation(1.6f, 1.8f));
        g.setColour(Colour(0xff0d0d0f)); g.fillPath(lift);
        juce::Path curl; curl.startNewSubPath(k.x - 12.5f, k.y - 0.5f); curl.quadraticTo(k.x - 3.5f, k.y - 2.0f, k.x - 0.5f, k.y - 11.5f);
        g.setColour(Colours::white.withAlpha(0.32f)); g.strokePath(curl, juce::PathStrokeType(1.1f));
    }
    Rng d(4141);
    for (int i = 0; i < 18; i++) {   /* (dust caught along the edges) */
        float t = d.next(); int side = (int)(d.next() * 4.0f); float z = 0.5f + d.next();
        juce::Point<float> q(side < 2 ? st.getX() + t * st.getWidth() : side == 2 ? st.getX() : st.getRight(), side == 0 ? st.getY() : side == 1 ? st.getBottom() : st.getY() + t * st.getHeight());
        g.setColour(Colour(0xffd8d4c8).withAlpha(0.15f + 0.25f * d.next())); g.fillEllipse(q.x - z * 0.5f, q.y - z * 0.5f, z, z);
    }
}

} // namespace um_art
