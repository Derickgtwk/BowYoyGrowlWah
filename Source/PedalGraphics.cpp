#include "PedalGraphics.h"
#include "BinaryData.h"

namespace PedalArt
{
using namespace juce;

//==============================================================================
Font scriptFont (float h)
{
    static Typeface::Ptr face = Typeface::createSystemTypefaceFor (BinaryData::SacramentoRegular_ttf,
                                                                  BinaryData::SacramentoRegular_ttfSize);
    return Font (FontOptions (face).withHeight (h));
}

//==============================================================================
Image makeHammertone (int w, int h, float cell, float strength, uint32 seed)
{
    w = jmax (1, w);
    h = jmax (1, h);

    // ---- 1) jittered grid of dimple centres -----------------------------------
    const int gw = (int) std::ceil ((float) w / cell) + 2;
    const int gh = (int) std::ceil ((float) h / cell) + 2;
    std::vector<Point<float>> centre ((size_t) (gw * gh));
    std::vector<float> depth ((size_t) (gw * gh));
    Random rng ((int64) seed);

    for (int j = 0; j < gh; ++j)
        for (int i = 0; i < gw; ++i)
        {
            const auto k = (size_t) (j * gw + i);
            centre[k] = { ((float) i - 1.0f + rng.nextFloat()) * cell,
                          ((float) j - 1.0f + rng.nextFloat()) * cell };
            depth[k]  = 0.6f + 0.8f * rng.nextFloat();
        }

    // ---- 2) height field: F2 - F1 cellular noise gives the "crackled" ridges
    //         between hammer blows that a hammertone finish has --------------------
    std::vector<float> hf ((size_t) (w * h));
    for (int y = 0; y < h; ++y)
    {
        const int cj = (int) ((float) y / cell) + 1;
        for (int x = 0; x < w; ++x)
        {
            const int ci = (int) ((float) x / cell) + 1;
            float f1 = 1.0e9f, f2 = 1.0e9f, d1 = 1.0f;
            for (int dj = -1; dj <= 1; ++dj)
                for (int di = -1; di <= 1; ++di)
                {
                    const int ii = jlimit (0, gw - 1, ci + di), jj = jlimit (0, gh - 1, cj + dj);
                    const auto k  = (size_t) (jj * gw + ii);
                    const float dx = (float) x - centre[k].x, dy = (float) y - centre[k].y;
                    const float d  = dx * dx + dy * dy;
                    if (d < f1)      { f2 = f1; f1 = d; d1 = depth[k]; }
                    else if (d < f2) { f2 = d; }
                }

            const float edge = (std::sqrt (f2) - std::sqrt (f1)) / cell;     // 0 on the ridges
            hf[(size_t) (y * w + x)] = jmin (edge, 0.5f) * d1 + 0.05f * rng.nextFloat();
        }
    }

    // ---- 3) light from the upper left -> white/black overlay ---------------------
    Image img (Image::ARGB, w, h, true);
    Image::BitmapData bd (img, Image::BitmapData::writeOnly);
    const float lx = -0.55f, ly = -0.65f, lz = 0.52f;

    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x)
        {
            const auto at = [&] (int xx, int yy) { return hf[(size_t) (jlimit (0, h - 1, yy) * w + jlimit (0, w - 1, xx))]; };
            const float nx = (at (x + 1, y) - at (x - 1, y)) * strength;
            const float ny = (at (x, y + 1) - at (x, y - 1)) * strength;
            const float len = std::sqrt (nx * nx + ny * ny + 1.0f);
            const float lambert = (nx * lx + ny * ly + lz) / len - lz;     // 0 on flat
            const float a = jlimit (-0.55f, 0.55f, lambert * 0.9f);

            bd.setPixelColour (x, y, a >= 0 ? Colour::fromFloatRGBA (1.0f, 1.0f, 1.0f, a)
                                             : Colour::fromFloatRGBA (0.0f, 0.0f, 0.0f, -a));
        }

    return img;
}

//==============================================================================
//  Persian rug
//==============================================================================
namespace Rug
{
    const Colour red     { 0xff7e1c1a };
    const Colour deepRed { 0xff5a1112 };
    const Colour navy    { 0xff1b2541 };
    const Colour ivory   { 0xffe3d4b0 };
    const Colour gold    { 0xffc39143 };
    const Colour green   { 0xff2e5546 };
    const Colour rose    { 0xffb5584a };

    void rosette (Graphics& g, Point<float> c, float r, int petals, Colour petal, Colour inner, Colour centre, float rot = 0.0f)
    {
        Path p;
        for (int i = 0; i < petals; ++i)
        {
            Path e;
            e.addEllipse (-r * 0.22f, -r, r * 0.44f, r);
            e.applyTransform (AffineTransform::rotation (rot + MathConstants<float>::twoPi * (float) i / (float) petals));
            p.addPath (e);
        }
        p.applyTransform (AffineTransform::translation (c));
        g.setColour (petal);
        g.fillPath (p);
        g.setColour (inner);
        g.fillEllipse (Rectangle<float> (r * 0.9f, r * 0.9f).withCentre (c));
        g.setColour (centre);
        g.fillEllipse (Rectangle<float> (r * 0.4f, r * 0.4f).withCentre (c));
    }

    void leaf (Graphics& g, Point<float> c, float len, float angle, Colour col)
    {
        Path p;
        p.startNewSubPath (0.0f, -len * 0.5f);
        p.quadraticTo (len * 0.28f, 0.0f, 0.0f, len * 0.5f);
        p.quadraticTo (-len * 0.28f, 0.0f, 0.0f, -len * 0.5f);
        p.closeSubPath();
        p.applyTransform (AffineTransform::rotation (angle).translated (c));
        g.setColour (col);
        g.fillPath (p);
        g.setColour (col.darker (0.5f).withAlpha (0.6f));
        g.strokePath (p, PathStrokeType (0.6f));
    }

    // lobed medallion / spandrel shape
    Path lobed (Point<float> c, float rx, float ry, int lobes, float depth)
    {
        Path p;
        const int n = lobes * 16;
        for (int i = 0; i <= n; ++i)
        {
            const float a = MathConstants<float>::twoPi * (float) i / (float) n;
            const float k = 1.0f + depth * std::abs (std::sin (a * (float) lobes * 0.5f));
            const Point<float> pt { c.x + std::cos (a) * rx * k, c.y + std::sin (a) * ry * k };
            if (i == 0) p.startNewSubPath (pt); else p.lineTo (pt);
        }
        p.closeSubPath();
        return p;
    }

    // a running border: vine + alternating rosettes and leaf pairs along a straight band
    void borderRun (Graphics& g, Point<float> a, Point<float> b, float width)
    {
        const auto dir = (b - a) / jmax (1.0f, a.getDistanceFrom (b));
        const Point<float> nrm { -dir.y, dir.x };
        const float len = a.getDistanceFrom (b);
        const float step = 46.0f;

        Path vine;
        const int pts = (int) (len / 2.0f);
        for (int i = 0; i <= pts; ++i)
        {
            const float t = (float) i * 2.0f;
            const auto pt = a + dir * t + nrm * (std::sin (t / step * MathConstants<float>::twoPi) * width * 0.22f);
            if (i == 0) vine.startNewSubPath (pt); else vine.lineTo (pt);
        }
        g.setColour (gold.withAlpha (0.85f));
        g.strokePath (vine, PathStrokeType (1.4f));

        int i = 0;
        for (float t = step * 0.5f; t < len - 8.0f; t += step * 0.5f, ++i)
        {
            const auto c = a + dir * t;
            if (i % 2 == 0)
                rosette (g, c, width * 0.36f, 8, rose, ivory, navy, (float) i * 0.2f);
            else
            {
                const float ang = std::atan2 (dir.y, dir.x);
                leaf (g, c + nrm * width * 0.18f, width * 0.42f, ang + 0.6f, green);
                leaf (g, c - nrm * width * 0.18f, width * 0.42f, ang - 0.6f, green);
                g.setColour (gold);
                g.fillEllipse (Rectangle<float> (3.0f, 3.0f).withCentre (c));
            }
        }
    }
}

void drawPersianRug (Graphics& g, Rectangle<float> r)
{
    using namespace Rug;
    Graphics::ScopedSaveState state (g);

    // fringe on the short ends
    {
        Random fr (0xf1);
        for (float y = r.getY() + 4.0f; y < r.getBottom() - 4.0f; y += 3.0f)
            for (bool left : { true, false })
            {
                const float x0 = left ? r.getX() : r.getRight();
                const float l = 7.0f + 5.0f * fr.nextFloat();
                g.setColour (ivory.darker (0.15f + 0.25f * fr.nextFloat()));
                g.drawLine (x0, y, x0 + (left ? -l : l), y + (fr.nextFloat() - 0.5f) * 3.0f, 1.2f);
            }
    }

    g.reduceClipRegion (r.toNearestInt());

    // bands from the outside in
    auto band = r;
    auto fillBand = [&] (float w, Colour c) { g.setColour (c); g.fillRect (band); band = band.reduced (w); };

    fillBand (5.0f, navy);
    fillBand (1.5f, ivory);
    // outer guard: small gold diamonds on red
    {
        g.setColour (deepRed);
        g.fillRect (band);
        const auto inner = band.reduced (8.0f);
        g.setColour (gold);
        for (float x = band.getX() + 6.0f; x < band.getRight(); x += 10.0f)
            for (float y : { band.getY() + 4.0f, band.getBottom() - 4.0f })
            {
                Path d; d.addTriangle (x - 3, y, x, y - 3, x + 3, y); d.addTriangle (x - 3, y, x, y + 3, x + 3, y);
                g.fillPath (d);
            }
        for (float y = band.getY() + 6.0f; y < band.getBottom(); y += 10.0f)
            for (float x : { band.getX() + 4.0f, band.getRight() - 4.0f })
            {
                Path d; d.addTriangle (x - 3, y, x, y - 3, x + 3, y); d.addTriangle (x - 3, y, x, y + 3, x + 3, y);
                g.fillPath (d);
            }
        band = inner;
    }
    fillBand (1.5f, ivory);

    // main border
    {
        const float w = 30.0f;
        g.setColour (navy);
        g.fillRect (band);
        const auto in = band.reduced (w * 0.5f);
        borderRun (g, in.getTopLeft(),    in.getTopRight(),    w);
        borderRun (g, in.getBottomLeft(), in.getBottomRight(), w);
        borderRun (g, in.getTopLeft(),    in.getBottomLeft(),  w);
        borderRun (g, in.getTopRight(),   in.getBottomRight(), w);
        for (auto c : { in.getTopLeft(), in.getTopRight(), in.getBottomLeft(), in.getBottomRight() })
            rosette (g, c, w * 0.42f, 12, gold, rose, navy);
        band = band.reduced (w);
    }
    fillBand (1.5f, gold);
    // inner guard: ivory dots on green
    {
        g.setColour (green.darker (0.2f));
        g.fillRect (band);
        g.setColour (ivory.withAlpha (0.8f));
        for (float x = band.getX() + 4.0f; x < band.getRight(); x += 7.0f)
        {
            g.fillEllipse (x - 1.2f, band.getY() + 2.6f, 2.4f, 2.4f);
            g.fillEllipse (x - 1.2f, band.getBottom() - 5.0f, 2.4f, 2.4f);
        }
        for (float y = band.getY() + 4.0f; y < band.getBottom(); y += 7.0f)
        {
            g.fillEllipse (band.getX() + 2.6f, y - 1.2f, 2.4f, 2.4f);
            g.fillEllipse (band.getRight() - 5.0f, y - 1.2f, 2.4f, 2.4f);
        }
        band = band.reduced (7.5f);
    }
    fillBand (1.5f, ivory);

    // ---- field --------------------------------------------------------------------
    const auto field = band;
    g.setColour (red);
    g.fillRect (field);
    {
        // abrash: hand-dyed wool batches give slightly different reds in rows
        Random ab (0xab);
        for (float y = field.getY(); y < field.getBottom(); y += 6.0f + 18.0f * ab.nextFloat())
        {
            g.setColour ((ab.nextBool() ? deepRed : red.brighter (0.08f)).withAlpha (0.25f + 0.2f * ab.nextFloat()));
            g.fillRect (field.withY (y).withHeight (4.0f + 10.0f * ab.nextFloat()));
        }
    }

    // all-over lattice of small flowers and leaves
    {
        Graphics::ScopedSaveState s (g);
        g.reduceClipRegion (field.toNearestInt());
        const float sx = 42.0f, sy = 34.0f;
        const auto c0 = field.getCentre();
        int row = 0;
        for (float y = c0.y - sy * 8.0f; y < field.getBottom() + sy; y += sy, ++row)
            for (float x = c0.x - sx * 12.0f + (row % 2 ? sx * 0.5f : 0.0f); x < field.getRight() + sx; x += sx)
            {
                g.setColour (deepRed.withAlpha (0.7f));
                Path d;
                d.addTriangle (x - sx * 0.5f, y, x, y - sy * 0.5f, x + sx * 0.5f, y);
                d.addTriangle (x - sx * 0.5f, y, x, y + sy * 0.5f, x + sx * 0.5f, y);
                g.strokePath (d, PathStrokeType (0.8f));
                rosette (g, { x, y }, 6.5f, 6, ivory.withAlpha (0.9f), navy, gold);
                leaf (g, { x + sx * 0.25f, y - sy * 0.25f }, 9.0f, 0.9f, green);
                leaf (g, { x - sx * 0.25f, y + sy * 0.25f }, 9.0f, 0.9f, green);
            }
    }

    // corner spandrels
    {
        Graphics::ScopedSaveState s (g);
        g.reduceClipRegion (field.toNearestInt());
        for (auto c : { field.getTopLeft(), field.getTopRight(), field.getBottomLeft(), field.getBottomRight() })
        {
            const auto outer = lobed (c, 120.0f, 86.0f, 10, 0.08f);
            g.setColour (navy);
            g.fillPath (outer);
            g.setColour (gold);
            g.strokePath (outer, PathStrokeType (1.5f));
            const auto inner = lobed (c, 84.0f, 60.0f, 8, 0.1f);
            g.setColour (ivory.withAlpha (0.9f));
            g.strokePath (inner, PathStrokeType (1.2f));
            for (int i = 0; i < 6; ++i)
            {
                const float a = MathConstants<float>::twoPi * (float) i / 6.0f;
                rosette (g, c + Point<float> (std::cos (a) * 52.0f, std::sin (a) * 38.0f), 8.0f, 8, rose, ivory, navy);
            }
        }
    }

    // central medallion (mostly under the pedal, peeks out at the ends)
    {
        const auto c = field.getCentre();
        auto m = lobed (c, 220.0f, 120.0f, 16, 0.06f);
        g.setColour (navy);
        g.fillPath (m);
        g.setColour (gold);
        g.strokePath (m, PathStrokeType (2.0f));
        auto m2 = lobed (c, 180.0f, 96.0f, 12, 0.08f);
        g.setColour (ivory);
        g.fillPath (m2);
        auto m3 = lobed (c, 150.0f, 78.0f, 12, 0.08f);
        g.setColour (red);
        g.fillPath (m3);
        for (float dx : { -260.0f, 260.0f })                         // pendants
        {
            Path pend = lobed (c.translated (dx, 0.0f), 26.0f, 18.0f, 6, 0.15f);
            g.setColour (navy);
            g.fillPath (pend);
            g.setColour (gold);
            g.strokePath (pend, PathStrokeType (1.2f));
            rosette (g, c.translated (dx, 0.0f), 11.0f, 8, rose, ivory, navy);
        }
    }

    // ---- wool: knots, weave, wear ---------------------------------------------------
    {
        Random w (0x7001);
        for (float y = r.getY(); y < r.getBottom(); y += 2.0f)
        {
            g.setColour (Colours::black.withAlpha (0.05f));
            g.drawHorizontalLine ((int) y, r.getX(), r.getRight());
        }
        const int knots = (int) (r.getWidth() * r.getHeight() * 0.06f);
        for (int i = 0; i < knots; ++i)
        {
            g.setColour ((w.nextBool() ? Colours::white : Colours::black).withAlpha (0.04f + 0.06f * w.nextFloat()));
            g.fillRect (r.getX() + w.nextFloat() * r.getWidth(), r.getY() + w.nextFloat() * r.getHeight(), 1.6f, 1.2f);
        }
        // worn, sun-faded patches
        for (int i = 0; i < 14; ++i)
        {
            const Point<float> c { r.getX() + w.nextFloat() * r.getWidth(), r.getY() + w.nextFloat() * r.getHeight() };
            const float rad = 20.0f + 50.0f * w.nextFloat();
            g.setGradientFill (ColourGradient (ivory.withAlpha (0.07f), c.x, c.y, ivory.withAlpha (0.0f), c.x + rad, c.y, true));
            g.fillEllipse (Rectangle<float> (rad * 2.0f, rad * 2.0f).withCentre (c));
        }
    }

}

//==============================================================================
//  Treadle

//==============================================================================
namespace
{
    // the treadle component sits at this offset in the panel, with room for its shadow
    constexpr float originX = Geo::plateLeft - 16.0f;
    constexpr float originY = Geo::cy - 132.0f;
    constexpr int   paintScale = 2;

    // local versions of the panel geometry
    constexpr float pL    = Geo::plateLeft - originX;
    constexpr float pRcx  = Geo::roundCx   - originX;
    constexpr float pMain = Geo::mainEnd   - originX;
    constexpr float pHeel = Geo::heelStart - originX;
    constexpr float lcy   = Geo::cy        - originY;
}

Treadle::Treadle()
{
    setSliderStyle (RotaryVerticalDrag);
    setTextBoxStyle (NoTextBox, true, 0, 0);
    setMouseDragSensitivity (240);
    setPopupDisplayEnabled (true, true, nullptr);
    setMouseCursor (MouseCursor::UpDownResizeCursor);
    setVelocityBasedMode (false);
    setDoubleClickReturnValue (true, 0.5);
    // hold Shift for fine control (velocity mode with a low sensitivity)
    setVelocityModeParameters (0.12, 1, 0.0, true, ModifierKeys::shiftModifier);
    setTooltip ("Pedal: drag up = toe down, drag down = heel down. Shift = fine, double-click = 50 %");
}

void Treadle::resized()
{
    plateCache = {};
    texture = makeHammertone (getWidth() * paintScale, getHeight() * paintScale,
                              4.2f * paintScale, 2.6f, 0x7a3dU);
}

float Treadle::half (float x) const noexcept
{
    if (x <= pRcx)
        return jmap (jlimit (pL, pRcx, x), pL, pRcx, Geo::plateHalf, Geo::plateR);
    const float dx = jmin (x - pRcx, Geo::plateR);
    return std::sqrt (Geo::plateR * Geo::plateR - dx * dx);
}

// The plate rocks about its middle.  Toe = the head end (left).
float Treadle::lift (float x) const noexcept
{
    const float v = (float) getNormalisableRange().convertTo0to1 (getValue());   // 0 heel .. 1 toe
    if (flat)
        return 0.0f;
    const float u = (x - pL) / (pRcx + Geo::plateR - pL);                         // 0 head .. 1 heel end
    return (2.0f * v - 1.0f) * (2.0f * u - 1.0f);
}

Point<float> Treadle::map (float x, float y) const noexcept
{
    // a raised end comes slightly towards the viewer: bigger, nudged up
    const float l = lift (x);
    return { x, lcy + (y - lcy) * (1.0f + 0.045f * l) - 2.5f * l };
}

Path Treadle::outline (float inset) const
{
    Path p;
    const int n = 32;
    const float x0 = pL + inset, r = Geo::plateR - inset;

    for (int i = 0; i <= n; ++i)                                   // top edge
    {
        const float x = jmap ((float) i / n, x0, pRcx);
        const auto pt = map (x, lcy - (half (x) - inset));
        if (i == 0) p.startNewSubPath (pt); else p.lineTo (pt);
    }
    for (int i = 1; i < n; ++i)                                    // rounded heel end
    {
        const float a = -MathConstants<float>::halfPi + MathConstants<float>::pi * (float) i / n;
        p.lineTo (map (pRcx + std::cos (a) * r, lcy + std::sin (a) * r));
    }
    for (int i = n; i >= 0; --i)                                   // bottom edge
    {
        const float x = jmap ((float) i / n, x0, pRcx);
        p.lineTo (map (x, lcy + (half (x) - inset)));
    }
    p.closeSubPath();
    return p;
}

Path Treadle::heelField() const
{
    // the cross-ribbed field: from heelStart to the rounded end, inside the rim
    constexpr float heelRim = 7.0f;
    Path p;
    const float r = Geo::plateR - heelRim;
    const int n = 24;
    p.startNewSubPath (map (pHeel, lcy - (half (pHeel) - heelRim)));
    for (int i = 1; i <= n; ++i)
    {
        const float x = jmap ((float) i / n, pHeel, pRcx);
        p.lineTo (map (x, lcy - (half (x) - heelRim)));
    }
    for (int i = 1; i < n; ++i)
    {
        const float a = -MathConstants<float>::halfPi + MathConstants<float>::pi * (float) i / n;
        p.lineTo (map (pRcx + std::cos (a) * r, lcy + std::sin (a) * r));
    }
    for (int i = n; i >= 0; --i)
    {
        const float x = jmap ((float) i / n, pHeel, pRcx);
        p.lineTo (map (x, lcy + (half (x) - heelRim)));
    }
    p.closeSubPath();
    return p;
}

void Treadle::mouseEnter (const MouseEvent& e) { Slider::mouseEnter (e); repaint(); }
void Treadle::mouseExit  (const MouseEvent& e) { Slider::mouseExit (e);  repaint(); }

bool Treadle::hitTest (int x, int y)
{
    return outline (0.0f).contains ((float) x, (float) y);
}

namespace
{
    // One raised rib: dark groove shadow, body, lit edge, worn aluminium on the crest.
    void drawRib (Graphics& g, const Path& rib, float w, Point<float> lightOffset, Random& wear,
                  const std::function<Point<float> (float)>& along, float wearAmount)
    {
        const PathStrokeType body (w, PathStrokeType::curved, PathStrokeType::rounded);
        g.setColour (Colours::black.withAlpha (0.6f));
        g.strokePath (rib, body, AffineTransform::translation (-lightOffset * 1.1f));
        // rounded cross-section: dark flanks, lit shoulder, a narrow sheen on the crest
        g.setColour (ribGrey.darker (0.55f));
        g.strokePath (rib, body);
        g.setColour (ribGrey.darker (0.12f));
        g.strokePath (rib, PathStrokeType (w * 0.66f, PathStrokeType::curved, PathStrokeType::rounded),
                      AffineTransform::translation (lightOffset * 0.45f));
        g.setColour (Colours::white.withAlpha (0.16f));
        g.strokePath (rib, PathStrokeType (w * 0.26f, PathStrokeType::curved, PathStrokeType::rounded),
                      AffineTransform::translation (lightOffset * 0.95f));

        // worn crest: the paint is rubbed off in flecks and scuffs, clustered where
        // the sole of a shoe hits most (a smooth 1-D noise decides where they gather)
        const float ph1 = wear.nextFloat() * 6.28f, ph2 = wear.nextFloat() * 6.28f, ph3 = wear.nextFloat() * 6.28f;
        auto cluster = [&] (float t)
        {
            const float n = 0.5f * std::sin (t * 7.3f + ph1) + 0.3f * std::sin (t * 17.9f + ph2) + 0.2f * std::sin (t * 41.0f + ph3);
            return jlimit (0.0f, 1.0f, 0.5f + 0.9f * n);
        };
        const int candidates = 140;
        for (int k = 0; k < candidates; ++k)
        {
            const float t = wear.nextFloat();
            const float p = wearAmount * (0.08f + 0.92f * cluster (t)) * (0.35f + 0.65f * std::sin (MathConstants<float>::pi * t));
            if (wear.nextFloat() > p * 0.8f)
                continue;

            const auto c = along (t) + lightOffset * 0.45f;
            auto d = along (jmin (1.0f, t + 0.01f)) - along (jmax (0.0f, t - 0.01f));
            const float angle = std::atan2 (d.y, d.x);
            const bool scuff = wear.nextFloat() < 0.18f;
            const float len = scuff ? 4.0f + 9.0f * wear.nextFloat() : 0.8f + 2.6f * wear.nextFloat();
            const float wid = w * (scuff ? 0.30f + 0.2f * wear.nextFloat() : 0.18f + 0.30f * wear.nextFloat());

            Path f;
            for (int q = 0; q < 8; ++q)
            {
                const float a = MathConstants<float>::twoPi * (float) q / 8.0f;
                const float j = 0.65f + 0.7f * wear.nextFloat();
                const Point<float> pt { std::cos (a) * len * 0.5f * j, std::sin (a) * wid * 0.5f * j };
                if (q == 0) f.startNewSubPath (pt); else f.lineTo (pt);
            }
            f.closeSubPath();
            const auto xf = AffineTransform::rotation (angle).translated (c);
            g.setColour (Colours::black.withAlpha (0.25f));                     // the paint edge around the bare spot
            g.fillPath (f, xf.translated (0.35f, 0.45f));
            g.setColour (worn.withMultipliedBrightness (0.82f + 0.18f * wear.nextFloat())
                             .withAlpha (scuff ? 0.55f + 0.3f * wear.nextFloat() : 0.7f + 0.3f * wear.nextFloat()));
            g.fillPath (f, xf);
        }
    }
}

void Treadle::paint (Graphics& g)
{
    // The plate itself is rendered once (flat) into an image at the screen's pixel
    // scale; every frame only warps that image in thin vertical strips to show the
    // tilt.  That keeps repaints cheap while the pedal is automated or played.
    const float scale = jmax (1.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
    if (plateCache.isNull() || ! approximatelyEqual (cacheScale, scale))
        renderCache (scale);

    const float tilt = 2.0f * (float) getNormalisableRange().convertTo0to1 (getValue()) - 1.0f;   // +1 toe down
    const auto shape = outline (0.0f);
    const auto unscale = AffineTransform::scale (1.0f / scale);

    // ---- shadow on the shell: longer under whichever end is raised -----------------
    {
        const auto b = shape.getBounds();
        g.setOpacity (1.0f);
        g.drawImageTransformed (shadowCache, unscale.translated (3.0f - 3.0f * tilt, 5.0f)
                                                .followedBy (AffineTransform::scale (1.0f + 0.012f * std::abs (tilt), 1.0f,
                                                                                     tilt > 0 ? b.getRight() : b.getX(), b.getCentreY())));
    }

    // ---- the plate, warped strip by strip ---------------------------------------------
    constexpr int strip = 10;
    for (int x = 0; x < getWidth(); x += strip)
    {
        // per strip: scale about the centre line by the lift at its middle, plus a shear
        // so the vertical offset follows the lift continuously (no steps between strips)
        const float x0 = (float) x, x1 = (float) (x + strip);
        const float lm = lift ((x0 + x1) * 0.5f);
        const float dy0 = -2.5f * lift (x0), dy1 = -2.5f * lift (x1);
        const float shear = (dy1 - dy0) / (x1 - x0);

        Graphics::ScopedSaveState st (g);
        g.reduceClipRegion (x, 0, strip + 1, getHeight());
        g.drawImageTransformed (plateCache, unscale.followedBy (AffineTransform::scale (1.0f, 1.0f + 0.045f * lm, 0.0f, lcy))
                                                   .followedBy (AffineTransform (1.0f, 0.0f, 0.0f, shear, 1.0f, dy0 - shear * x0)));
    }

    // tilt shading: the end that's raised catches more of the light from the left
    {
        const float a = 0.16f * std::abs (tilt);
        g.setGradientFill (ColourGradient (Colours::black.withAlpha (tilt > 0 ? a : 0.0f), pL, 0,
                                           Colours::black.withAlpha (tilt > 0 ? 0.0f : a), pRcx + Geo::plateR, 0, false));
        g.fillPath (shape);
    }

    if (isMouseOverOrDragging())
    {
        g.setColour (cream.withAlpha (isMouseButtonDown() ? 0.35f : 0.18f));
        g.strokePath (shape, PathStrokeType (1.5f));
    }
}

void Treadle::renderCache (float scale)
{
    cacheScale = scale;
    flat = true;

    plateCache = Image (Image::ARGB, roundToInt ((float) getWidth() * scale), roundToInt ((float) getHeight() * scale), true);
    {
        Graphics g (plateCache);
        g.addTransform (AffineTransform::scale (scale));
        paintPlate (g);
    }

    shadowCache = Image (Image::ARGB, plateCache.getWidth(), plateCache.getHeight(), true);
    {
        Graphics g (shadowCache);
        g.addTransform (AffineTransform::scale (scale));
        DropShadow (Colours::black.withAlpha (0.8f), 9, {}).drawForPath (g, outline (0.0f));
    }

    flat = false;
}

void Treadle::paintPlate (Graphics& g)
{
    const auto shape = outline (0.0f);

    // ---- flat cast rim ----------------------------------------------------------
    {
        Graphics::ScopedSaveState s (g);
        g.reduceClipRegion (shape);
        g.setColour (plateGrey);
        g.fillPath (shape);
        g.drawImage (texture, getLocalBounds().toFloat());
    }
    g.setColour (Colours::white.withAlpha (0.30f));
    g.strokePath (shape, PathStrokeType (1.2f), AffineTransform::translation (-0.4f, -0.6f));
    g.setColour (Colours::black.withAlpha (0.65f));
    g.strokePath (shape, PathStrokeType (1.0f), AffineTransform::translation (0.6f, 0.9f));

    Random wear (0x51ab);

    // chipped paint on the rim (bare aluminium showing), mostly along the edges
    {
        Graphics::ScopedSaveState s (g);
        g.reduceClipRegion (shape);
        Random chips (0xc41b);
        for (int i = 0; i < 26; ++i)
        {
            const float x = jmap (chips.nextFloat(), pL + 10.0f, pMain);
            const bool topSide = chips.nextBool();
            const float edge = half (x) - (2.0f + 16.0f * chips.nextFloat() * chips.nextFloat());
            const auto c = map (x, lcy + (topSide ? -edge : edge));
            Path blob;
            const float r = 1.5f + 5.0f * chips.nextFloat() * chips.nextFloat();
            for (int k = 0; k < 9; ++k)
            {
                const float a = MathConstants<float>::twoPi * (float) k / 9.0f;
                const float rr = r * (0.6f + 0.8f * chips.nextFloat());
                const Point<float> pt { c.x + std::cos (a) * rr * 1.8f, c.y + std::sin (a) * rr };
                if (k == 0) blob.startNewSubPath (pt); else blob.lineTo (pt);
            }
            blob.closeSubPath();
            g.setColour (worn.darker (0.25f).withAlpha (0.35f + 0.3f * chips.nextFloat()));
            g.fillPath (blob);
        }
    }

    // a few big flakes where the paint came off the rim in one piece (as on the real
    // pedal's lower edge): bare aluminium with a dark, slightly raised paint edge
    {
        Graphics::ScopedSaveState s (g);
        g.reduceClipRegion (shape);
        Random flakes (0x7f1a);
        const struct { float x, len, depth; bool top; } spots[] = {
            { 268.0f, 34.0f, 12.0f, false }, { 318.0f, 16.0f, 9.0f, false },
            { 402.0f, 28.0f, 11.0f, false }, { 560.0f, 12.0f, 6.0f, true } };
        for (auto& sp : spots)
        {
            Path flake;
            const int n = 22;
            for (int k = 0; k < n; ++k)
            {
                const float a = MathConstants<float>::twoPi * (float) k / (float) n;
                const float j = 0.55f + 0.6f * flakes.nextFloat();
                const float x = sp.x - originX + std::cos (a) * sp.len * 0.5f * j;
                const float off = half (x) - 3.0f - sp.depth * (0.5f + 0.5f * std::sin (a)) * j;
                const auto pt = map (x, lcy + (sp.top ? -off : off));
                if (k == 0) flake.startNewSubPath (pt); else flake.lineTo (pt);
            }
            flake.closeSubPath();
            g.setColour (Colours::black.withAlpha (0.45f));
            g.strokePath (flake, PathStrokeType (1.4f), AffineTransform::translation (0.5f, 0.7f));
            g.setGradientFill (ColourGradient (worn, sp.x - originX - sp.len * 0.5f, lcy, worn.darker (0.45f), sp.x - originX + sp.len * 0.5f, lcy, false));
            g.fillPath (flake);
            g.setColour (Colours::white.withAlpha (0.35f));
            g.strokePath (flake, PathStrokeType (0.7f), AffineTransform::translation (-0.4f, -0.5f));
            {
                Graphics::ScopedSaveState s2 (g);
                g.reduceClipRegion (flake);
                g.setOpacity (0.55f);
                g.drawImage (texture, getLocalBounds().toFloat());
            }
        }
    }

    // ---- lengthwise-ribbed field ----------------------------------------------------
    {
        // the ribs run parallel; the plate tapers, so the side rims get narrower towards the heel
        const float x0 = pL + Geo::rimEnd, x1 = pMain;
        auto fieldHalf = [&] (float) { return Geo::plateHalf - Geo::rim; };

        Path field;
        for (int i = 0; i <= 24; ++i)
        {
            const float x = jmap ((float) i / 24, x0, x1);
            const auto pt = map (x, lcy - fieldHalf (x));
            if (i == 0) field.startNewSubPath (pt); else field.lineTo (pt);
        }
        for (int i = 24; i >= 0; --i)
        {
            const float x = jmap ((float) i / 24, x0, x1);
            field.lineTo (map (x, lcy + fieldHalf (x)));
        }
        field.closeSubPath();

        g.setColour (groove);
        g.fillPath (field);

        Graphics::ScopedSaveState clip (g);
        g.reduceClipRegion (field);
        const int numRibs = 26;
        const float spacing = 2.0f * fieldHalf (x0) / (float) numRibs;
        for (int r = 0; r < numRibs; ++r)
        {
            const float t = ((float) r + 0.5f) / (float) numRibs * 2.0f - 1.0f;     // -1 .. 1 across
            const float ex0 = x0 + spacing * 0.45f, ex1 = x1 - spacing * 0.45f;
            auto along = [&] (float k) { const float x = jmap (k, ex0, ex1); return map (x, lcy + t * fieldHalf (x)); };

            Path rib;
            for (int i = 0; i <= 20; ++i)
            {
                const auto pt = along ((float) i / 20.0f);
                if (i == 0) rib.startNewSubPath (pt); else rib.lineTo (pt);
            }
            // wear is heaviest down the middle, where the foot goes
            const float wearAmount = 0.35f + 0.65f * (1.0f - std::abs (t));
            drawRib (g, rib, spacing * 0.66f, { 0.0f, -spacing * 0.16f }, wear, along, wearAmount);

            // drop-shaped ends where the casting fills the rib ends
            for (float k : { 0.0f, 1.0f })
            {
                const auto e = along (k);
                g.setColour (ribGrey.darker (0.1f));
                g.fillEllipse (Rectangle<float> (spacing * 0.72f, spacing * 0.72f).withCentre (e));
            }
        }
        g.setOpacity (0.3f);
        g.drawImage (texture, getLocalBounds().toFloat());
    }

    // ---- cross-ribbed heel field ----------------------------------------------------
    {
        const auto field = heelField();
        g.setColour (groove.interpolatedWith (plateGrey, 0.35f));
        g.fillPath (field);

        Graphics::ScopedSaveState s (g);
        g.reduceClipRegion (field);

        constexpr float heelRim = 7.0f;
        const float xEnd = pRcx + Geo::plateR - heelRim;
        const int numRibs = 11;
        const float spacing = (xEnd - pHeel) / (float) numRibs;
        for (int r = 0; r < numRibs; ++r)
        {
            const float x = pHeel + spacing * ((float) r + 0.5f);
            const float hh = (x <= pRcx ? half (x) - heelRim
                                        : std::sqrt (jmax (0.0f, square (Geo::plateR - heelRim) - square (x - pRcx))))
                             - spacing * 0.45f;
            if (hh <= 2.0f)
                continue;
            auto along = [&] (float k) { return map (x, lcy + jmap (k, -hh, hh)); };

            Path rib;
            for (int i = 0; i <= 10; ++i)
            {
                const auto pt = along ((float) i / 10.0f);
                if (i == 0) rib.startNewSubPath (pt); else rib.lineTo (pt);
            }
            drawRib (g, rib, spacing * 0.56f, { -spacing * 0.13f, 0.0f }, wear, along, 0.75f);
        }
        g.setOpacity (0.3f);
        g.drawImage (texture, getLocalBounds().toFloat());
    }
}

//==============================================================================
//  Toggle switch (seen from above)
//==============================================================================
ToggleSwitch::ToggleSwitch() : Button ("Wow / Yoy")
{
    setClickingTogglesState (true);
    setMouseCursor (MouseCursor::PointingHandCursor);
    setTooltip ("Lever towards the pedal = yoy-yoy, towards the end = bow-wow");
}

static void drawChromeDisc (Graphics& g, Point<float> c, float r, bool knurled)
{
    g.setGradientFill (ColourGradient (Colour (0xfff2f2f0), c.x - r * 0.6f, c.y - r * 0.7f,
                                       Colour (0xff4a4b4d), c.x + r * 0.7f, c.y + r * 0.8f, true));
    g.fillEllipse (Rectangle<float> (r * 2, r * 2).withCentre (c));

    if (knurled)
    {
        g.setColour (Colours::black.withAlpha (0.35f));
        for (int i = 0; i < 48; ++i)
        {
            const float a = MathConstants<float>::twoPi * (float) i / 48.0f;
            g.drawLine (c.x + std::cos (a) * r * 0.84f, c.y + std::sin (a) * r * 0.84f,
                        c.x + std::cos (a) * r,         c.y + std::sin (a) * r, 0.8f);
        }
    }

    g.setColour (Colours::black.withAlpha (0.6f));
    g.drawEllipse (Rectangle<float> (r * 2, r * 2).withCentre (c), 0.8f);
}

void ToggleSwitch::paintButton (Graphics& g, bool highlighted, bool)
{
    const auto c = getLocalBounds().toFloat().getCentre();
    const bool up = getToggleState();

    // threaded bushing + knurled nut, seen edge-on as they stick out of the end face
    auto metal = [&] (Rectangle<float> r)
    {
        ColourGradient cg (Colour (0xff505154), r.getX(), r.getY(), Colour (0xff3a3b3d), r.getX(), r.getBottom(), false);
        cg.addColour (0.35, Colour (0xfff0f0ee));
        cg.addColour (0.55, Colour (0xffa9aaac));
        g.setGradientFill (cg);
        g.fillRoundedRectangle (r, 1.0f);
        g.setColour (Colours::black.withAlpha (0.5f));
        g.drawRoundedRectangle (r, 1.0f, 0.6f);
    };

    const auto nut    = Rectangle<float> (6.0f, 22.0f).withCentre ({ c.x + 6.0f, c.y });
    const auto sleeve = Rectangle<float> (7.0f, 12.0f).withCentre ({ c.x - 0.5f, c.y });
    DropShadow (Colours::black.withAlpha (0.7f), 4, { 1, 3 })
        .drawForPath (g, [&] { Path p; p.addRectangle (nut.getUnion (sleeve)); return p; }());
    metal (nut);
    g.setColour (Colours::black.withAlpha (0.35f));
    for (float y = nut.getY() + 2.0f; y < nut.getBottom() - 1.0f; y += 2.0f)
        g.drawHorizontalLine ((int) y, nut.getX() + 0.5f, nut.getRight() - 0.5f);
    metal (sleeve);
    g.setColour (Colours::black.withAlpha (0.3f));
    for (float x = sleeve.getX() + 1.5f; x < sleeve.getRight(); x += 1.6f)
        g.drawVerticalLine ((int) x, sleeve.getY() + 1.0f, sleeve.getBottom() - 1.0f);

    // lever: up (towards the viewer) looks short, down reaches further out
    const float len = up ? 9.0f : 19.0f;
    const auto base = Point<float> (sleeve.getX() + 1.0f, c.y);
    const auto tip  = base.translated (-len, up ? -1.5f : 1.5f);

    Path lever;
    lever.startNewSubPath (base.translated (0, -2.4f));
    lever.lineTo (tip.translated (0, -1.3f));
    lever.lineTo (tip.translated (0,  1.3f));
    lever.lineTo (base.translated (0, 2.4f));
    lever.closeSubPath();
    DropShadow (Colours::black.withAlpha (0.75f), 3, { 2, up ? 6 : 3 }).drawForPath (g, lever);
    g.setGradientFill (ColourGradient (Colours::white, 0, c.y - 2.4f, Colour (0xff4f5054), 0, c.y + 2.4f, false));
    g.fillPath (lever);

    // brass ball
    const float br = up ? 4.4f : 3.7f;
    const auto ball = Rectangle<float> (br * 2.0f, br * 2.0f).withCentre (tip);
    g.setGradientFill (ColourGradient (Colour (0xfff3dca6), ball.getX() + br * 0.6f, ball.getY() + br * 0.5f,
                                       Colour (0xff5a3f1c), ball.getRight(), ball.getBottom(), true));
    g.fillEllipse (ball);
    g.setColour (Colours::black.withAlpha (0.45f));
    g.drawEllipse (ball, 0.6f);

    if (highlighted)
    {
        g.setColour (cream.withAlpha (0.10f));
        g.fillEllipse (getLocalBounds().toFloat().reduced (4.0f));
    }
}

//==============================================================================
//  Bypass stomp
//==============================================================================
BypassSwitch::BypassSwitch() : Button ("Bypass")
{
    setClickingTogglesState (true);
    setMouseCursor (MouseCursor::PointingHandCursor);
    setTooltip ("Bypass (lamp lit = effect on)");
}

void BypassSwitch::paintButton (Graphics& g, bool highlighted, bool down)
{
    auto b = getLocalBounds().toFloat();
    const bool active = ! getToggleState();

    // jewel lamp on the left
    auto lampArea = b.removeFromLeft (b.getWidth() * 0.4f);
    const auto lc = lampArea.getCentre();
    const float lr = jmin (lampArea.getWidth(), lampArea.getHeight()) * 0.28f;
    drawChromeDisc (g, lc, lr * 1.35f, true);
    if (active)
    {
        g.setGradientFill (ColourGradient (lampRed.withAlpha (0.55f), lc.x, lc.y, Colours::transparentBlack, lc.x + lr * 1.75f, lc.y, true));
        g.fillEllipse (Rectangle<float> (lr * 3.5f, lr * 3.5f).withCentre (lc));
    }
    g.setGradientFill (ColourGradient (active ? Colour (0xffffb09a) : Colour (0xff6a1a14), lc.x - lr * 0.3f, lc.y - lr * 0.3f,
                                       active ? lampRed : Colour (0xff2a0805), lc.x + lr, lc.y + lr, true));
    g.fillEllipse (Rectangle<float> (lr * 2, lr * 2).withCentre (lc));
    g.setColour (Colours::white.withAlpha (0.6f));
    g.fillEllipse (Rectangle<float> (lr * 0.5f, lr * 0.4f).withCentre (lc.translated (-lr * 0.35f, -lr * 0.4f)));

    // chrome stomp button
    const auto c = b.getCentre();
    const float r = jmin (b.getWidth(), b.getHeight()) * 0.40f;
    DropShadow (Colours::black.withAlpha (0.8f), 7, { 2, down ? 1 : 4 })
        .drawForPath (g, [&] { Path p; p.addEllipse (Rectangle<float> (r * 2, r * 2).withCentre (c)); return p; }());
    drawChromeDisc (g, c, r, true);
    drawChromeDisc (g, c.translated (0, down ? 1.0f : 0.0f), r * 0.7f, false);

    if (highlighted)
    {
        g.setColour (Colours::white.withAlpha (0.08f));
        g.fillEllipse (Rectangle<float> (r * 2, r * 2).withCentre (c));
    }
}

//==============================================================================
//  Knobs
//==============================================================================
LookAndFeel::LookAndFeel()
{
    setColour (Slider::textBoxTextColourId,       cream);
    setColour (Slider::textBoxBackgroundColourId, Colours::transparentBlack);
    setColour (Slider::textBoxOutlineColourId,    Colours::transparentBlack);
    setColour (Slider::textBoxHighlightColourId,  cream.withAlpha (0.3f));
    setColour (Label::textColourId,               cream);
    setColour (BubbleComponent::backgroundColourId, Colour (0xf0201e1c));
    setColour (BubbleComponent::outlineColourId,    cream.withAlpha (0.5f));
    setColour (TooltipWindow::backgroundColourId,   Colour (0xf0201e1c));
    setColour (TooltipWindow::textColourId,         cream);
    setColour (TooltipWindow::outlineColourId,      cream.withAlpha (0.4f));
}

void LookAndFeel::drawLinearSlider (Graphics& g, int x, int y, int w, int h, float pos, float, float,
                                    Slider::SliderStyle, Slider&)
{
    const auto b = Rectangle<int> (x, y, w, h).toFloat();
    const auto track = b.withSizeKeepingCentre (b.getWidth(), 6.0f);
    g.setColour (Colours::black.withAlpha (0.6f));
    g.fillRoundedRectangle (track, 3.0f);
    g.setColour (cream.withAlpha (0.35f));
    g.fillRoundedRectangle (track.withRight (jmax (track.getX() + 6.0f, pos)), 3.0f);
    g.setColour (cream);
    g.fillEllipse (Rectangle<float> (11.0f, 11.0f).withCentre ({ pos, track.getCentreY() }));
}

Label* LookAndFeel::createSliderTextBox (Slider& s)
{
    auto* l = LookAndFeel_V4::createSliderTextBox (s);
    l->setFont (FontOptions (12.5f));
    l->setColour (Label::textColourId, cream.withAlpha (0.85f));
    l->setColour (Label::backgroundColourId, Colours::transparentBlack);
    l->setColour (Label::outlineColourId, Colours::transparentBlack);
    return l;
}

void LookAndFeel::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos,
                                    float startAngle, float endAngle, Slider& s)
{
    const auto bounds = Rectangle<int> (x, y, w, h).toFloat();
    const auto c = bounds.getCentre();
    const float r = jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f - 6.0f;

    // scale ticks (one per step for stepped parameters)
    const auto range = s.getRange();
    int steps = s.getInterval() > 0 ? (int) std::round (range.getLength() / s.getInterval()) : 10;
    if (steps > 12) steps = 10;
    g.setColour (cream.withAlpha (0.7f));
    for (int i = 0; i <= steps; ++i)
    {
        const float a = jmap ((float) i / (float) steps, startAngle, endAngle);
        const auto p0 = c.getPointOnCircumference (r + 2.0f, a), p1 = c.getPointOnCircumference (r + 5.5f, a);
        g.drawLine ({ p0, p1 }, 1.3f);
    }

    // skirt
    const float skirt = r * 0.95f;
    DropShadow (Colours::black.withAlpha (0.8f), 6, { 1, 3 })
        .drawForPath (g, [&] { Path p; p.addEllipse (Rectangle<float> (skirt * 2, skirt * 2).withCentre (c)); return p; }());
    g.setGradientFill (ColourGradient (Colour (0xff4a4644), c.x - skirt * 0.6f, c.y - skirt * 0.7f,
                                       Colour (0xff0d0c0b), c.x + skirt * 0.6f, c.y + skirt * 0.8f, true));
    g.fillEllipse (Rectangle<float> (skirt * 2, skirt * 2).withCentre (c));

    // chicken-head pointer: round cap + tapered bar
    const float angle = jmap (pos, startAngle, endAngle);
    Path head;
    head.addEllipse (-skirt * 0.5f, -skirt * 0.5f, skirt, skirt);
    Path bar;
    bar.startNewSubPath (-skirt * 0.30f, skirt * 0.55f);
    bar.lineTo (-skirt * 0.11f, -skirt * 1.02f);
    bar.quadraticTo (0.0f, -skirt * 1.12f, skirt * 0.11f, -skirt * 1.02f);
    bar.lineTo (skirt * 0.30f, skirt * 0.55f);
    bar.quadraticTo (0.0f, skirt * 0.75f, -skirt * 0.30f, skirt * 0.55f);
    bar.closeSubPath();
    head.addPath (bar);
    head.setUsingNonZeroWinding (true);
    head.applyTransform (AffineTransform::rotation (angle).translated (c));
    DropShadow (Colours::black.withAlpha (0.7f), 5, { 1, 3 }).drawForPath (g, head);
    g.setGradientFill (ColourGradient (Colour (0xff4a4542), c.x - skirt * 0.5f, c.y - skirt * 0.6f,
                                       Colour (0xff100f0e), c.x + skirt * 0.5f, c.y + skirt * 0.6f, false));
    g.fillPath (head);
    g.setColour (Colours::white.withAlpha (0.10f));
    g.strokePath (head, PathStrokeType (1.0f));

    g.setColour (cream);
    g.drawLine ({ c.getPointOnCircumference (skirt * 0.15f, angle), c.getPointOnCircumference (skirt * 0.95f, angle) }, 2.2f);
}

} // namespace PedalArt
