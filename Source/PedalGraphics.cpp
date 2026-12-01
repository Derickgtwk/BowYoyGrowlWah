#include "PedalGraphics.h"
#include "BinaryData.h"

namespace PedalArt
{
using namespace juce;

//==============================================================================
Font scriptFont (float h)
{
    static Typeface::Ptr face = Typeface::createSystemTypefaceFor (BinaryData::YellowtailRegular_ttf,
                                                                  BinaryData::YellowtailRegular_ttfSize);
    return Font (FontOptions (face).withHeight (h));
}

//==============================================================================
Image makeHammertone (int w, int h, float cell, Colour base, uint32 seed)
{
    w = jmax (1, w);
    h = jmax (1, h);

    // ---- 1) jittered grid of dimple centres ------------------------------------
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
            depth[k]  = 0.7f + 0.6f * rng.nextFloat();
        }

    // ---- 2) height field: distance to nearest centre (cellular "hammer blows") --
    std::vector<float> hf ((size_t) (w * h));
    for (int y = 0; y < h; ++y)
    {
        const int cj = (int) ((float) y / cell) + 1;
        for (int x = 0; x < w; ++x)
        {
            const int ci = (int) ((float) x / cell) + 1;
            float best = 1.0e9f, d2 = 1.0f;
            for (int dj = -1; dj <= 1; ++dj)
                for (int di = -1; di <= 1; ++di)
                {
                    const int ii = jlimit (0, gw - 1, ci + di), jj = jlimit (0, gh - 1, cj + dj);
                    const auto k  = (size_t) (jj * gw + ii);
                    const float dx = (float) x - centre[k].x, dy = (float) y - centre[k].y;
                    const float d  = dx * dx + dy * dy;
                    if (d < best) { best = d; d2 = depth[k]; }
                }

            const float r = std::sqrt (best) / cell;          // 0 at dimple centre
            hf[(size_t) (y * w + x)] = jmin (r, 0.75f) * d2 + 0.04f * rng.nextFloat();
        }
    }

    // ---- 3) shade with a light from the upper left ------------------------------
    Image img (Image::ARGB, w, h, false);
    Image::BitmapData bd (img, Image::BitmapData::writeOnly);
    const float lx = -0.55f, ly = -0.65f, lz = 0.52f;
    const float strength = 2.3f;

    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x)
        {
            const auto at = [&] (int xx, int yy) { return hf[(size_t) (jlimit (0, h - 1, yy) * w + jlimit (0, w - 1, xx))]; };
            const float nx = (at (x - 1, y) - at (x + 1, y)) * strength;
            const float ny = (at (x, y - 1) - at (x, y + 1)) * strength;
            const float len = std::sqrt (nx * nx + ny * ny + 1.0f);
            const float lambert = (nx * lx + ny * ly + lz) / len;          // ~0.5 on flat
            const float shade = jlimit (0.45f, 1.45f, 0.55f + lambert * 0.85f);

            bd.setPixelColour (x, y, Colour::fromFloatRGBA (jlimit (0.0f, 1.0f, base.getFloatRed()   * shade),
                                                            jlimit (0.0f, 1.0f, base.getFloatGreen() * shade),
                                                            jlimit (0.0f, 1.0f, base.getFloatBlue()  * shade * 1.02f),
                                                            1.0f));
        }

    return img;
}

//==============================================================================
//  Treadle
//==============================================================================
namespace
{
    constexpr float margin   = 16.0f;   // room for the drop shadow
    constexpr float halfHeel = 104.0f;  // half-width of the plate at the heel end
    constexpr float halfToe  = 74.0f;   // ... and where the rounded toe begins

    constexpr int   paintScale = 2;     // texture resolution vs. logical pixels
}

Treadle::Treadle()
{
    setSliderStyle (RotaryHorizontalVerticalDrag);
    setTextBoxStyle (NoTextBox, true, 0, 0);
    setMouseDragSensitivity (260);
    setPopupDisplayEnabled (true, true, nullptr);
    setMouseCursor (MouseCursor::DraggingHandCursor);
    setVelocityBasedMode (false);
    setDoubleClickReturnValue (true, 0.5);
    setTooltip ("Pedal: drag up/right = toe down, down/left = heel down");
}

void Treadle::resized()
{
    texture = makeHammertone (getWidth() * paintScale, getHeight() * paintScale,
                              5.0f * paintScale, castGrey.brighter (0.05f), 0x7a3dU);
}

float Treadle::lift (float u) const noexcept
{
    const auto range = getNormalisableRange();
    const float v = (float) range.convertTo0to1 (getValue());     // 0 = heel .. 1 = toe
    const float tilt = 1.0f - 2.0f * v;                            // +1 = toe raised
    return tilt * (2.0f * u - 1.0f);
}

// u: 0 (heel end) .. 1 (toe tip);  vAcross: -1 (top edge) .. 1 (bottom edge) at the heel width
Point<float> Treadle::map (float u, float vAcross) const noexcept
{
    const float len = (float) getWidth() - 2.0f * margin;
    const float cy  = (float) getHeight() * 0.5f;
    const float l   = lift (u);

    // A raised end comes towards the viewer: slightly bigger and nudged up.
    const float s = 1.0f + 0.06f * l;
    return { margin + u * len + 4.0f * l * (u - 0.5f),
             cy + vAcross * halfHeel * s - 4.0f * l };
}

Path Treadle::outline() const
{
    const float len = (float) getWidth() - 2.0f * margin;
    const float uToe = (len - halfToe) / len;                   // where the round end starts
    Path p;

    // top edge, heel -> toe (tapering)
    for (int i = 0; i <= 24; ++i)
    {
        const float u = uToe * (float) i / 24.0f;
        const float half = jmap (u / uToe, halfHeel, halfToe) / halfHeel;
        const auto pt = map (u, -half);
        if (i == 0) p.startNewSubPath (pt); else p.lineTo (pt);
    }

    // rounded toe
    for (int i = 1; i < 24; ++i)
    {
        const float a  = -MathConstants<float>::halfPi + MathConstants<float>::pi * (float) i / 24.0f;
        const float u  = uToe + std::cos (a) * halfToe / len;
        const float vv = std::sin (a) * halfToe / halfHeel;
        p.lineTo (map (u, vv));
    }

    // bottom edge, toe -> heel
    for (int i = 24; i >= 0; --i)
    {
        const float u = uToe * (float) i / 24.0f;
        const float half = jmap (u / uToe, halfHeel, halfToe) / halfHeel;
        p.lineTo (map (u, half));
    }

    p.closeSubPath();
    return p;
}

bool Treadle::hitTest (int x, int y)
{
    return outline().contains ((float) x, (float) y);
}

void Treadle::paint (Graphics& g)
{
    const float len  = (float) getWidth() - 2.0f * margin;
    const float uToe = (len - halfToe) / len;
    const float tilt = lift (1.0f);                            // +1 heel down (toe up) .. -1 toe down
    const auto shape = outline();

    // ---- shadow cast on the body: bigger under whichever end is raised -----------
    {
        Path shadow;
        const auto b = shape.getBounds();
        shadow = shape;
        const float toeUp = jmax (0.0f, tilt), heelUp = jmax (0.0f, -tilt);
        // shear the shadow so the raised end throws it further
        shadow.applyTransform (AffineTransform::translation (-b.getCentreX(), -b.getCentreY())
                                   .scaled (1.0f + 0.02f * (toeUp + heelUp), 1.0f)
                                   .translated (b.getCentreX() + 4.0f + 3.0f * (toeUp - heelUp),
                                                b.getCentreY() + 6.0f + 3.0f * (toeUp + heelUp)));
        DropShadow (Colours::black.withAlpha (0.75f), (int) (8 + 6 * (toeUp + heelUp)), {}).drawForPath (g, shadow);
    }

    // ---- the cast shape ------------------------------------------------------------
    {
        Graphics::ScopedSaveState s (g);
        g.reduceClipRegion (shape);
        g.drawImage (texture, getLocalBounds().toFloat());

        // tilt shading: the raised end faces the light (upper left = heel side)
        const float a = 0.38f * std::abs (tilt);
        const Colour lit  = Colours::white.withAlpha (a * 0.6f);
        const Colour dark = Colours::black.withAlpha (a);
        g.setGradientFill (ColourGradient (tilt > 0 ? dark : lit, margin, 0,
                                           tilt > 0 ? lit : dark, margin + len, 0, false));
        g.fillPath (shape);
    }

    // rim highlight / edge
    g.setColour (Colours::white.withAlpha (0.25f));
    g.strokePath (shape, PathStrokeType (1.6f));
    g.setColour (Colours::black.withAlpha (0.55f));
    {
        Path inner = shape;
        inner.applyTransform (AffineTransform::translation (0.8f, 1.6f));
        Graphics::ScopedSaveState s (g);
        g.reduceClipRegion (shape);
        g.strokePath (inner, PathStrokeType (2.2f));
    }

    // ---- ribs --------------------------------------------------------------------
    Random wear (0x51ab);
    const float ribStart = 0.035f, ribEnd = uToe - 0.06f;

    auto halfAt = [&] (float u) { return jmap (jlimit (0.0f, uToe, u) / uToe, halfHeel, halfToe) / halfHeel; };

    // lengthwise ribs on the main field
    const int numRibs = 19;
    for (int r = 0; r < numRibs; ++r)
    {
        const float t = jmap ((float) r, 0.0f, (float) (numRibs - 1), -0.80f, 0.80f);
        Path rib;
        for (int i = 0; i <= 30; ++i)
        {
            const float u = jmap ((float) i / 30.0f, ribStart, ribEnd);
            const auto pt = map (u, t * halfAt (u));
            if (i == 0) rib.startNewSubPath (pt); else rib.lineTo (pt);
        }

        const float w = 6.4f * halfAt (ribStart);
        g.setColour (Colours::black.withAlpha (0.55f));                 // groove shadow
        g.strokePath (rib, PathStrokeType (w, PathStrokeType::curved, PathStrokeType::rounded),
                      AffineTransform::translation (0.8f, 1.8f));
        g.setColour (castGrey.darker (0.15f));                          // rib body
        g.strokePath (rib, PathStrokeType (w * 0.82f, PathStrokeType::curved, PathStrokeType::rounded));
        g.setColour (ribTop.withAlpha (0.75f));                         // polished top
        g.strokePath (rib, PathStrokeType (w * 0.28f, PathStrokeType::curved, PathStrokeType::rounded),
                      AffineTransform::translation (-0.4f, -0.9f));

        // worn bright patches on the rib tops (where shoes have rubbed the paint off)
        for (int k = 0; k < 5; ++k)
        {
            const float u0 = jmap (wear.nextFloat(), ribStart, ribEnd - 0.05f);
            const float u1 = u0 + 0.01f + 0.05f * wear.nextFloat();
            const auto p0 = map (u0, t * halfAt (u0)), p1 = map (u1, t * halfAt (u1));
            g.setColour (Colour (0xffd8d9d6).withAlpha (0.35f + 0.4f * wear.nextFloat()));
            g.drawLine ({ p0.translated (-0.4f, -0.8f), p1.translated (-0.4f, -0.8f) }, w * 0.35f);
        }
    }

    // transverse ribs on the toe
    {
        Graphics::ScopedSaveState s (g);
        Path toeField = shape;
        toeField.applyTransform (AffineTransform::scale (0.93f, 0.86f, shape.getBounds().getCentreX(),
                                                         shape.getBounds().getCentreY()));
        g.reduceClipRegion (toeField);

        const int numToe = 8;
        for (int r = 0; r < numToe; ++r)
        {
            const float u = jmap ((float) r, 0.0f, (float) (numToe - 1), uToe - 0.02f, 0.97f);
            const float hw = halfAt (u);
            Path rib;
            rib.startNewSubPath (map (u, -hw));
            rib.lineTo (map (u, hw));
            const float w = 6.5f;
            g.setColour (Colours::black.withAlpha (0.55f));
            g.strokePath (rib, PathStrokeType (w), AffineTransform::translation (1.8f, 0.6f));
            g.setColour (castGrey.darker (0.15f));
            g.strokePath (rib, PathStrokeType (w * 0.8f));
            g.setColour (ribTop.withAlpha (0.7f));
            g.strokePath (rib, PathStrokeType (w * 0.28f), AffineTransform::translation (-0.9f, 0.0f));
        }
    }
}

//==============================================================================
//  Toggle switch
//==============================================================================
ToggleSwitch::ToggleSwitch() : Button ("Wow / Yoy")
{
    setClickingTogglesState (true);
    setMouseCursor (MouseCursor::PointingHandCursor);
    setTooltip ("Up = yoy-yoy, down = bow-wow");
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
            g.drawLine (c.x + std::cos (a) * r * 0.86f, c.y + std::sin (a) * r * 0.86f,
                        c.x + std::cos (a) * r,         c.y + std::sin (a) * r, 1.0f);
        }
    }

    g.setColour (Colours::black.withAlpha (0.6f));
    g.drawEllipse (Rectangle<float> (r * 2, r * 2).withCentre (c), 1.0f);
}

void ToggleSwitch::paintButton (Graphics& g, bool highlighted, bool)
{
    const auto b = getLocalBounds().toFloat();
    const auto c = b.getCentre();
    const float r = jmin (b.getWidth(), b.getHeight() * 0.5f) * 0.42f;

    // bushing: knurled ring + hex nut + threaded sleeve
    DropShadow (Colours::black.withAlpha (0.7f), 6, { 2, 3 })
        .drawForPath (g, [&] { Path p; p.addEllipse (Rectangle<float> (r * 2, r * 2).withCentre (c)); return p; }());
    drawChromeDisc (g, c, r, true);
    drawChromeDisc (g, c, r * 0.62f, false);

    // lever: foreshortened bat handle pointing up (yoy) or down (wow)
    const bool up = getToggleState();
    const float dir = up ? -1.0f : 1.0f;
    const float lenL = r * 2.2f;
    const auto tip = c.translated (0.0f, dir * lenL);

    Path lever;
    lever.startNewSubPath (c.translated (-r * 0.22f, 0));
    lever.lineTo (tip.translated (-r * 0.12f, 0));
    lever.lineTo (tip.translated ( r * 0.12f, 0));
    lever.lineTo (c.translated ( r * 0.22f, 0));
    lever.closeSubPath();

    DropShadow (Colours::black.withAlpha (0.8f), 5, { 3, up ? 2 : 5 }).drawForPath (g, lever);
    g.setGradientFill (ColourGradient (Colour (0xffffffff), c.x - r * 0.2f, 0,
                                       Colour (0xff5a5b5e), c.x + r * 0.25f, 0, false));
    g.fillPath (lever);

    const auto ball = Rectangle<float> (r * 0.62f, r * 0.62f).withCentre (tip);
    g.setGradientFill (ColourGradient (Colours::white, ball.getX() + ball.getWidth() * 0.3f, ball.getY() + ball.getHeight() * 0.3f,
                                       Colour (0xff505154), ball.getRight(), ball.getBottom(), true));
    g.fillEllipse (ball);
    g.setColour (Colours::black.withAlpha (0.5f));
    g.drawEllipse (ball, 0.8f);

    if (highlighted)
    {
        g.setColour (cream.withAlpha (0.12f));
        g.fillEllipse (Rectangle<float> (r * 2.4f, r * 2.4f).withCentre (c));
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
