#include "Theme.h"
#include "InhaleAssets.h"

namespace inhale::ui
{
namespace
{
    juce::Typeface::Ptr typeface (bool medium)
    {
        static auto regular = juce::Typeface::createSystemTypefaceFor (InhaleAssets::JostRegular_ttf, InhaleAssets::JostRegular_ttfSize);
        static auto med     = juce::Typeface::createSystemTypefaceFor (InhaleAssets::JostMedium_ttf, InhaleAssets::JostMedium_ttfSize);
        return medium ? med : regular;
    }

    juce::Colour hex (juce::uint32 argb) { return juce::Colour (argb); }

    // Degradado lineal definido en fracciones de un rectángulo (como los de SVG con objectBoundingBox)
    juce::ColourGradient linear (juce::Rectangle<float> b, float x1, float y1, float x2, float y2,
                                 std::initializer_list<std::pair<float, juce::Colour>> stops)
    {
        auto it = stops.begin();
        const auto first = *it, last = *(stops.end() - 1);
        juce::ColourGradient cg (first.second, b.getX() + x1 * b.getWidth(), b.getY() + y1 * b.getHeight(),
                                 last.second,  b.getX() + x2 * b.getWidth(), b.getY() + y2 * b.getHeight(), false);
        for (auto& s : stops)
            if (s.first > 0.0f && s.first < 1.0f) cg.addColour (s.first, s.second);
        return cg;
    }

    juce::ColourGradient radial (juce::Rectangle<float> b, float fx, float fy, float r,
                                 std::initializer_list<std::pair<float, juce::Colour>> stops)
    {
        const auto first = *stops.begin(), last = *(stops.end() - 1);
        const float cx = b.getX() + fx * b.getWidth(), cy = b.getY() + fy * b.getHeight();
        juce::ColourGradient cg (first.second, cx, cy, last.second, cx + r * b.getWidth(), cy, true);
        for (auto& s : stops)
            if (s.first > 0.0f && s.first < 1.0f) cg.addColour (s.first, s.second);
        return cg;
    }

    void softShadow (juce::Graphics& g, const juce::Path& p, float alpha, float blur, float dx, float dy)
    {
        juce::DropShadow ds (juce::Colours::black.withAlpha (alpha), juce::jmax (1, juce::roundToInt (blur * 2.0f)),
                             { juce::roundToInt (dx), juce::roundToInt (dy) });
        ds.drawForPath (g, p);
    }

    juce::Path circle (float cx, float cy, float r)
    {
        juce::Path p;
        p.addEllipse (cx - r, cy - r, 2 * r, 2 * r);
        return p;
    }

    const juce::Image& noiseTile()
    {
        static juce::Image img = []
        {
            juce::Image im (juce::Image::ARGB, 256, 256, true);
            juce::Random r (11);
            for (int y = 0; y < 256; ++y)
                for (int x = 0; x < 256; ++x)
                {
                    const float n = r.nextFloat();
                    const float a = std::abs (n - 0.5f) * 2.0f;
                    im.setPixelAt (x, y, (n < 0.5f ? juce::Colours::black : juce::Colours::white).withAlpha (a * a * 0.9f));
                }
            return im;
        }();
        return img;
    }
}

juce::Font font (float size, bool medium, float trackingPx)
{
    return juce::Font (juce::FontOptions (typeface (medium)).withPointHeight (size)
                                                            .withKerningFactor (trackingPx / juce::jmax (1.0f, size)));
}

float textWidth (const juce::String& s, float size, float tracking, bool medium)
{
    return juce::GlyphArrangement::getStringWidth (font (size, medium, tracking), s);
}

void text (juce::Graphics& g, const juce::String& s, float x, float y, float size, juce::Colour c,
           Anchor a, float tracking, bool medium, bool inkShadow)
{
    if (s.isEmpty()) return;
    const auto f = font (size, medium, tracking);
    const float w = juce::GlyphArrangement::getStringWidth (f, s);
    float x0 = x;
    if (a == Anchor::middle) x0 = x - w * 0.5f + tracking * 0.5f;
    else if (a == Anchor::end) x0 = x - w + tracking;
    const juce::Rectangle<float> r (x0, y - size, w + 8.0f, size * 2.0f);
    g.setFont (f);
    if (inkShadow)
    {
        g.setColour (juce::Colours::black.withAlpha (0.28f * c.getFloatAlpha()));
        g.drawText (s, r.translated (0.0f, 0.5f), juce::Justification::centredLeft, false);
    }
    g.setColour (c);
    g.drawText (s, r, juce::Justification::centredLeft, false);
}

void grain (juce::Graphics& g, juce::Rectangle<float> r, float alpha)
{
    juce::Graphics::ScopedSaveState ss (g);
    g.setTiledImageFill (noiseTile(), 0, 0, alpha);
    g.fillRect (r);
}

void screw (juce::Graphics& g, float cx, float cy, float r)
{
    g.setColour (juce::Colours::black.withAlpha (0.35f));
    g.fillEllipse (cx + 1.2f - r - 1.0f, cy + 2.0f - r - 1.0f, 2 * r + 2, 2 * r + 2);
    const juce::Rectangle<float> b (cx - r, cy - r, 2 * r, 2 * r);
    g.setGradientFill (radial (b, 0.4f, 0.35f, 0.7f, { { 0.0f, hex (0xffd9dcde) }, { 0.4f, hex (0xff9ca1a5) },
                                                       { 0.85f, hex (0xff5a6065) }, { 1.0f, hex (0xff393e42) } }));
    g.fillEllipse (b);
    g.setColour (hex (0xff2a2d30));
    g.drawEllipse (b, 0.8f);

    const float a = (float) (-12 + ((int) (cx * 7 + cy * 3) % 30));
    juce::Graphics::ScopedSaveState ss (g);
    g.addTransform (juce::AffineTransform::rotation (juce::degreesToRadians (a), cx, cy));
    g.setColour (hex (0xff232527));
    g.fillRoundedRectangle (cx - r * 0.86f, cy - r * 0.13f, r * 1.72f, r * 0.26f, 0.6f);
    g.setColour (juce::Colours::white.withAlpha (0.3f));
    g.fillRect (cx - r * 0.86f, cy + r * 0.13f, r * 1.72f, 0.6f);
}

void panelUnit (juce::Graphics& g, juce::Rectangle<float> r, bool earLeft, bool earRight)
{
    g.setColour (col::panel);
    g.fillRect (r);
    g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.025f), 0, r.getY(),
                                             juce::Colours::black.withAlpha (0.06f), 0, r.getBottom(), false));
    g.fillRect (r);
    grain (g, r, 0.14f);
    g.setColour (juce::Colours::white.withAlpha (0.1f));
    g.fillRect (r.getX(), r.getY(), r.getWidth(), 1.0f);
    g.setColour (juce::Colours::white.withAlpha (0.05f));
    g.fillRect (r.getX(), r.getY(), 1.0f, r.getHeight());
    g.setColour (juce::Colours::black.withAlpha (0.5f));
    g.fillRect (r.getX(), r.getBottom() - 1.5f, r.getWidth(), 1.5f);
    g.setColour (juce::Colours::black.withAlpha (0.45f));
    g.fillRect (r.getRight() - 1.0f, r.getY(), 1.0f, r.getHeight());

    g.setColour (hex (0xff0b0d0f));
    for (float sy : { r.getY() + 9.0f, r.getBottom() - 23.0f })
    {
        if (earLeft)  g.fillRoundedRectangle (r.getX() - 14.0f, sy, 36.0f, 14.0f, 7.0f);
        if (earRight) g.fillRoundedRectangle (r.getRight() - 22.0f, sy, 36.0f, 14.0f, 7.0f);
    }
    for (float sx : { r.getX() + 36.0f, r.getRight() - 36.0f })
        for (float sy : { r.getY() + 24.0f, r.getBottom() - 24.0f })
            screw (g, sx, sy);
}

void knob (juce::Graphics& g, float cx, float cy, float R, float ang, int N)
{
    softShadow (g, circle (cx + R * 0.1f, cy + R * 0.16f, R), 0.42f, R * 0.12f, 0, 0);

    juce::Path skirt;
    const int M = N * 24;
    for (int i = 0; i <= M; ++i)
    {
        const float t = (float) i / (float) M * 360.0f;
        const float c = 0.5f + 0.5f * std::cos (juce::degreesToRadians (N * t));
        const auto p = pol (cx, cy, R * (0.925f + 0.075f * std::sqrt (c)), t + ang);
        if (i == 0) skirt.startNewSubPath (p); else skirt.lineTo (p);
    }
    skirt.closeSubPath();
    const juce::Rectangle<float> b (cx - R, cy - R, 2 * R, 2 * R);
    g.setGradientFill (linear (b, 0.2f, 0.08f, 0.8f, 0.95f, { { 0.0f, hex (0xff2f3236) }, { 0.4f, hex (0xff16181a) },
                                                             { 0.7f, hex (0xff0b0c0d) }, { 1.0f, hex (0xff030303) } }));
    g.fillPath (skirt);
    g.setColour (juce::Colours::black.withAlpha (0.8f));
    g.strokePath (skirt, juce::PathStrokeType (1.0f));

    for (int k = 0; k < N; ++k)
    {
        const float phi = ang + k * 360.0f / N;
        const float I = juce::jmax (0.0f, std::cos (juce::degreesToRadians (phi + 40.0f)));
        const auto h = pol (cx, cy, R * 0.83f, phi);
        {
            juce::Graphics::ScopedSaveState ss (g);
            g.addTransform (juce::AffineTransform::rotation (juce::degreesToRadians (phi), h.x, h.y));
            g.setColour (juce::Colours::white.withAlpha (0.02f + 0.11f * I * I));
            g.fillEllipse (h.x - R * 0.05f, h.y - R * 0.11f, R * 0.1f, R * 0.22f);
        }
        const auto a1 = pol (cx, cy, R * 0.71f, phi + 180.0f / N), a2 = pol (cx, cy, R * 0.9f, phi + 180.0f / N);
        g.setColour (juce::Colours::black.withAlpha (0.55f));
        g.drawLine ({ a1, a2 }, R * 0.03f);
    }

    const float rc = R * 0.67f;
    g.setColour (juce::Colours::black.withAlpha (0.5f));
    g.fillEllipse (cx - rc - R * 0.03f, cy - rc - R * 0.03f, 2 * (rc + R * 0.03f), 2 * (rc + R * 0.03f));
    const juce::Rectangle<float> cb (cx - rc, cy - rc, 2 * rc, 2 * rc);
    g.setGradientFill (radial (cb, 0.4f, 0.33f, 0.8f, { { 0.0f, hex (0xff3d4146) }, { 0.3f, hex (0xff1e2023) },
                                                        { 0.65f, hex (0xff0e0f10) }, { 1.0f, hex (0xff060606) } }));
    g.fillEllipse (cb);
    g.setGradientFill (linear (cb, 0, 0, 1, 1, { { 0.0f, juce::Colours::white.withAlpha (0.16f) },
                                                 { 0.5f, juce::Colours::white.withAlpha (0.0f) },
                                                 { 1.0f, juce::Colours::black.withAlpha (0.45f) } }));
    g.drawEllipse (cb.reduced (0.6f), 1.1f);
    g.setColour (juce::Colours::black.withAlpha (0.6f));
    g.drawEllipse (cb.reduced (rc * 0.3f), juce::jmax (1.2f, R * 0.03f));

    const auto p1 = pol (cx, cy, R * 0.7f, ang), p2 = pol (cx, cy, R * 0.965f, ang);
    g.setColour (hex (0xffece9de));
    juce::Path ptr;
    ptr.startNewSubPath (p1);
    ptr.lineTo (p2);
    g.strokePath (ptr, juce::PathStrokeType (juce::jmax (2.2f, R * 0.055f), juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

void lever (juce::Graphics& g, float cx, float cy, float ang, float L, float w, float front)
{
    const float f = L * front, x = cx - w / 2, y = cy - f;
    const float rh = w * 0.88f;
    const auto rot = juce::AffineTransform::rotation (juce::degreesToRadians (ang), cx, cy);

    softShadow (g, circle (cx + 4, cy + 6, rh), 0.45f, 4.0f, 0, 0);
    const juce::Rectangle<float> hb (cx - rh, cy - rh, 2 * rh, 2 * rh);
    g.setGradientFill (radial (hb, 0.45f, 0.4f, 0.65f, { { 0.0f, hex (0xff2e2e2e) }, { 0.6f, hex (0xff121212) }, { 1.0f, hex (0xff050505) } }));
    g.fillEllipse (hb);
    g.setColour (juce::Colours::black.withAlpha (0.7f));
    g.drawEllipse (hb, 1.0f);
    g.setColour (hex (0xffc9cdd0).withAlpha (0.22f));
    g.fillEllipse (cx - rh * 0.55f - rh * 0.2f, cy - rh * 0.55f, rh * 0.4f, rh * 1.1f);

    juce::Path body;
    body.addRoundedRectangle (x, y, w, L, 3.5f);
    {
        juce::Path sh (body);
        sh.applyTransform (rot.translated (6.0f, 9.0f));
        softShadow (g, sh, 0.5f, 5.0f, 0, 0);
        juce::Path th (body);
        th.applyTransform (rot.translated (1.6f, 2.6f));
        g.setColour (hex (0xff080707));
        g.fillPath (th);
    }

    juce::Graphics::ScopedSaveState ss (g);
    g.addTransform (rot);
    const juce::Rectangle<float> bb (x, y, w, L);
    g.setGradientFill (linear (bb, 0, 0, 1, 0, { { 0.0f, hex (0xff2b2a27) }, { 0.28f, hex (0xff3a3834) },
                                                 { 0.62f, hex (0xff22201e) }, { 1.0f, hex (0xff131211) } }));
    g.fillPath (body);
    const float tipL = f * 0.42f;
    g.setColour (juce::Colours::black.withAlpha (0.14f));
    g.fillRoundedRectangle (x, y, w, tipL, 3.5f);
    g.setColour (juce::Colours::black.withAlpha (0.55f));
    g.fillRect (x + 1, y + tipL, w - 2, 1.2f);
    g.setColour (juce::Colours::white.withAlpha (0.08f));
    g.fillRect (x + 1, y + tipL + 1.2f, w - 2, 0.8f);
    g.setColour (col::inkHi);
    g.fillRoundedRectangle (cx - 1.6f, y + 5, 3.2f, juce::jmax (4.0f, tipL - 10), 1.2f);
    g.setColour (juce::Colours::black.withAlpha (0.85f));
    g.strokePath (body, juce::PathStrokeType (1.0f));
}

void pushButton (juce::Graphics& g, float cx, float cy, float R, int symbol, bool pressed)
{
    softShadow (g, circle (cx + R * 0.08f, cy + R * 0.13f, R), pressed ? 0.3f : 0.45f, R * 0.1f, 0, 0);
    const juce::Rectangle<float> b (cx - R, cy - R, 2 * R, 2 * R);
    g.setGradientFill (linear (b, 0.2f, 0.08f, 0.8f, 0.95f, { { 0.0f, hex (0xff2f3236) }, { 0.4f, hex (0xff16181a) },
                                                             { 0.7f, hex (0xff0b0c0d) }, { 1.0f, hex (0xff030303) } }));
    g.fillEllipse (b);
    g.setColour (juce::Colours::black);
    g.drawEllipse (b, 1.0f);
    for (int k = 0; k < 72; ++k)
    {
        const float a = k * 5.0f;
        const float I = juce::jmax (0.0f, std::cos (juce::degreesToRadians (a + 40.0f)));
        g.setColour (juce::Colours::white.withAlpha (0.02f + 0.07f * I));
        g.drawLine ({ pol (cx, cy, R * 0.84f, a), pol (cx, cy, R * 0.975f, a) }, 0.8f);
        g.setColour (juce::Colours::black.withAlpha (0.45f));
        g.drawLine ({ pol (cx, cy, R * 0.84f, a + 2.5f), pol (cx, cy, R * 0.975f, a + 2.5f) }, 1.0f);
    }
    const float rc = R * 0.78f, d = pressed ? 0.8f : 0.0f;
    g.setColour (juce::Colours::black.withAlpha (0.55f));
    g.fillEllipse (cx - rc - 1.5f, cy - rc - 1.5f + d, 2 * rc + 3, 2 * rc + 3);
    const juce::Rectangle<float> cb (cx - rc, cy - rc + d, 2 * rc, 2 * rc);
    g.setGradientFill (radial (cb, 0.4f, 0.33f, 0.8f, { { 0.0f, hex (pressed ? 0xff2c3034 : 0xff3d4146) }, { 0.3f, hex (0xff1e2023) },
                                                        { 0.65f, hex (0xff0e0f10) }, { 1.0f, hex (0xff060606) } }));
    g.fillEllipse (cb);
    g.setGradientFill (linear (cb, 0, 0, 1, 1, { { 0.0f, juce::Colours::white.withAlpha (0.16f) },
                                                 { 0.5f, juce::Colours::white.withAlpha (0.0f) },
                                                 { 1.0f, juce::Colours::black.withAlpha (0.45f) } }));
    g.drawEllipse (cb.reduced (0.6f), 1.1f);
    g.setColour (juce::Colours::black.withAlpha (0.6f));
    g.drawEllipse (cb.reduced (rc * 0.28f), 1.3f);

    const float sy = cy + d;
    if (symbol == 0)
    {
        g.setColour (col::recRed);
        g.fillEllipse (cx - R * 0.15f, sy - R * 0.15f, R * 0.3f, R * 0.3f);
        g.setColour (juce::Colours::black.withAlpha (0.5f));
        g.drawEllipse (cx - R * 0.15f, sy - R * 0.15f, R * 0.3f, R * 0.3f, 1.0f);
    }
    else if (symbol == 1)
    {
        juce::Path tri;
        const float s = R * 0.2f;
        tri.addTriangle (cx - s * 0.7f, sy - s, cx - s * 0.7f, sy + s, cx + s, sy);
        g.setColour (col::ink);
        g.fillPath (tri);
    }
    else
    {
        const float s = R * 0.3f;
        g.setColour (col::ink);
        g.fillRoundedRectangle (cx - s / 2, sy - s / 2, s, s, 1.0f);
    }
}

void jewel (juce::Graphics& g, float cx, float cy, float r, float lit)
{
    lit = juce::jlimit (0.0f, 1.0f, lit);
    auto mixc = [lit] (juce::uint32 off, juce::uint32 on) { return hex (off).interpolatedWith (hex (on), lit); };
    g.setColour (juce::Colours::black.withAlpha (0.4f));
    g.fillEllipse (cx + 1 - r * 1.6f, cy + 1.6f - r * 1.6f, r * 3.2f, r * 3.2f);
    const juce::Rectangle<float> outer (cx - r * 1.55f, cy - r * 1.55f, r * 3.1f, r * 3.1f);
    g.setGradientFill (linear (outer, 0.15f, 0.1f, 0.85f, 0.9f, { { 0.0f, hex (0xffe2e5e7) }, { 0.35f, hex (0xff9aa1a7) },
                                                                 { 0.6f, hex (0xff454b50) }, { 0.85f, hex (0xffb5bbc0) }, { 1.0f, hex (0xff737a80) } }));
    g.fillEllipse (outer);
    g.setColour (hex (0xff0d0d0d));
    g.fillEllipse (cx - r * 1.12f, cy - r * 1.12f, r * 2.24f, r * 2.24f);
    const juce::Rectangle<float> b (cx - r, cy - r, 2 * r, 2 * r);
    if (lit > 0.01f)
    {
        g.setColour (hex (0xffd63a2c).withAlpha (0.25f * lit));
        g.fillEllipse (b.expanded (r * 1.2f));
    }
    g.setGradientFill (radial (b, 0.42f, 0.38f, 0.7f, { { 0.0f, mixc (0xff7a4642, 0xfff6b3a4) }, { 0.3f, mixc (0xff4a1613, 0xffd63a2c) },
                                                       { 0.75f, mixc (0xff260706, 0xff8e1414) }, { 1.0f, mixc (0xff120303, 0xff3d0505) } }));
    g.fillEllipse (b);
    g.setColour (juce::Colours::white.withAlpha (0.4f));
    g.fillEllipse (cx - r * 0.35f - r * 0.3f, cy - r * 0.4f - r * 0.18f, r * 0.6f, r * 0.36f);
}

void toggle (juce::Graphics& g, float cx, float cy, bool up, float len)
{
    g.setColour (juce::Colours::black.withAlpha (0.4f));
    g.fillEllipse (cx + 1.5f - 17, cy + 2.5f - 17, 34, 34);
    const juce::Rectangle<float> nut (cx - 16, cy - 16, 32, 32);
    g.setGradientFill (linear (nut, 0.15f, 0.1f, 0.85f, 0.9f, { { 0.0f, hex (0xffe2e5e7) }, { 0.35f, hex (0xff9aa1a7) },
                                                               { 0.6f, hex (0xff454b50) }, { 0.85f, hex (0xffb5bbc0) }, { 1.0f, hex (0xff737a80) } }));
    g.fillEllipse (nut);
    g.setColour (hex (0xff1d2023));
    g.drawEllipse (nut, 0.8f);
    const juce::Rectangle<float> inner (cx - 11, cy - 11, 22, 22);
    g.setGradientFill (radial (inner, 0.4f, 0.35f, 0.7f, { { 0.0f, hex (0xffd9dcde) }, { 0.4f, hex (0xff9ca1a5) },
                                                           { 0.85f, hex (0xff5a6065) }, { 1.0f, hex (0xff393e42) } }));
    g.fillEllipse (inner);
    g.setColour (hex (0xff101214));
    g.fillEllipse (cx - 6.5f, cy - 6.5f, 13, 13);

    const float top = up ? cy - len : cy - 6, hgt = len + 6;
    juce::Path bat;
    bat.addRoundedRectangle (cx - 6.5f, top, 13, hgt, 6.5f);
    juce::Path sh (bat);
    sh.applyTransform (juce::AffineTransform::translation (5, 6));
    softShadow (g, sh, 0.5f, 2.5f, 0, 0);
    g.setGradientFill (linear (bat.getBounds(), 0, 0, 1, 0, { { 0.0f, hex (0xff2a2a2a) }, { 0.3f, hex (0xff3c3c3c) },
                                                              { 0.55f, hex (0xff141414) }, { 1.0f, hex (0xff050505) } }));
    g.fillPath (bat);
    g.setColour (juce::Colours::black);
    g.strokePath (bat, juce::PathStrokeType (0.8f));
    const float ty = up ? top + 6 : cy + len;
    g.setColour (juce::Colours::white.withAlpha (0.22f));
    g.fillEllipse (cx - 1.5f - 3.6f, ty - 1.5f - 2.4f, 7.2f, 4.8f);
}

void key (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& lab, float size, float tracking,
          bool grip, bool lit, bool enabled)
{
    g.setColour (juce::Colours::black.withAlpha (0.4f));
    g.fillRoundedRectangle (r.translated (1.2f, 2.2f), 3.0f);
    g.setGradientFill (juce::ColourGradient (hex (0xff2a2d31), 0, r.getY(), hex (0xff151719), 0, r.getBottom(), false));
    g.fillRoundedRectangle (r, 3.0f);
    g.setColour (juce::Colours::black.withAlpha (0.85f));
    g.drawRoundedRectangle (r, 3.0f, 1.0f);
    g.setColour (juce::Colours::white.withAlpha (0.1f));
    g.fillRect (r.getX() + 3, r.getY() + 1.2f, r.getWidth() - 6, 0.8f);
    float tx = r.getCentreX();
    const auto c = (lit ? col::amber : col::ink).withMultipliedAlpha (enabled ? 1.0f : 0.4f);
    if (grip)
    {
        g.setColour (c.withMultipliedAlpha (0.7f));
        for (int i = 0; i < 3; ++i)
            for (int j = 0; j < 2; ++j)
                g.fillEllipse (r.getX() + 12 + j * 4.5f - 1.1f, r.getCentreY() - 5 + i * 5 - 1.1f, 2.2f, 2.2f);
        tx += 8;
    }
    if (lab.isNotEmpty()) text (g, lab, tx, r.getCentreY(), size, c, Anchor::middle, tracking);
}

void emblem (juce::Graphics& g, float cx, float cy, float s)
{
    g.setColour (col::ink);
    juce::Path d;
    d.startNewSubPath (cx, cy - s);
    d.lineTo (cx + s * 1.7f, cy);
    d.lineTo (cx, cy + s);
    d.lineTo (cx - s * 1.7f, cy);
    d.closeSubPath();
    g.strokePath (d, juce::PathStrokeType (1.3f));
    juce::Path c;
    c.startNewSubPath (cx + s * 0.45f, cy - s * 0.42f);
    c.lineTo (cx - s * 0.75f, cy);
    c.lineTo (cx + s * 0.45f, cy + s * 0.42f);
    g.strokePath (c, juce::PathStrokeType (1.3f, juce::PathStrokeType::mitered, juce::PathStrokeType::butt));
    g.drawLine (cx + s * 0.8f, cy - s * 0.48f, cx + s * 0.8f, cy + s * 0.48f, 1.3f);
}

void windowBack (juce::Graphics& g, juce::Rectangle<float> r)
{
    g.setColour (juce::Colours::white.withAlpha (0.07f));
    g.fillRoundedRectangle (r.getX() - 1, r.getY(), r.getWidth() + 2, r.getHeight() + 1.5f, 4.0f);
    g.setColour (col::window);
    g.fillRoundedRectangle (r, 3.0f);
    g.setColour (hex (0xff090b0d));
    g.drawRoundedRectangle (r, 3.0f, 1.5f);
}

void windowFront (juce::Graphics& g, juce::Rectangle<float> r)
{
    const float h = juce::jmin (10.0f, r.getHeight() * 0.3f);
    g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.5f), 0, r.getY() + 1,
                                             juce::Colours::black.withAlpha (0.0f), 0, r.getY() + 1 + h, false));
    g.fillRect (r.getX() + 1, r.getY() + 1, r.getWidth() - 2, h);
}
} // namespace inhale::ui
