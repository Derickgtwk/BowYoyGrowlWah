#include "PluginEditor.h"

using namespace juce;

namespace
{
        constexpr int   texScale  = 2;        // hammertone resolution vs. logical px
}

//==============================================================================
GrowlWahAudioProcessorEditor::GrowlWahAudioProcessorEditor (GrowlWahAudioProcessor& p)
    : AudioProcessorEditor (&p), panel (p)
{
    addAndMakeVisible (panel);

    setResizable (true, true);
    setResizeLimits (PedalArt::width / 2, PedalArt::height / 2, PedalArt::width * 2, PedalArt::height * 2);
    if (auto* c = getConstrainer())
        c->setFixedAspectRatio ((double) PedalArt::width / (double) PedalArt::height);

    setSize (PedalArt::width, PedalArt::height);
}

GrowlWahAudioProcessorEditor::~GrowlWahAudioProcessorEditor() = default;

void GrowlWahAudioProcessorEditor::paint (Graphics& g)
{
    g.fillAll (PedalArt::bench);
}

void GrowlWahAudioProcessorEditor::resized()
{
    const float s = jmin ((float) getWidth()  / (float) PedalArt::width,
                          (float) getHeight() / (float) PedalArt::height);
    panel.setBounds (0, 0, PedalArt::width, PedalArt::height);
    panel.setTransform (AffineTransform::scale (s));
}

//==============================================================================
GrowlWahAudioProcessorEditor::Panel::Panel (GrowlWahAudioProcessor& p)
{
    setLookAndFeel (&lnf);
    setOpaque (true);

    treadle.setComponentID ("treadle");
    addAndMakeVisible (treadle);
    addAndMakeVisible (modeSwitch);
    addAndMakeVisible (bypassSwitch);

    for (auto* k : { &volumeKnob, &impedanceKnob })
    {
        k->setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
        k->setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
        k->setTextBoxStyle (Slider::TextBoxBelow, true, 110, 18);
        k->setMouseCursor (MouseCursor::PointingHandCursor);
        addAndMakeVisible (*k);
    }
    volumeKnob.setDoubleClickReturnValue (true, 0.0);
    impedanceKnob.setDoubleClickReturnValue (true, 0.0);

    auto& state = p.getState();
    pedalAttachment     = std::make_unique<SliderAttachment> (state, "pedal",     treadle);
    volumeAttachment    = std::make_unique<SliderAttachment> (state, "volume",    volumeKnob);
    impedanceAttachment = std::make_unique<SliderAttachment> (state, "impedance", impedanceKnob);
    yoyAttachment       = std::make_unique<ButtonAttachment> (state, "yoy",       modeSwitch);
    bypassAttachment    = std::make_unique<ButtonAttachment> (state, "bypass",    bypassSwitch);

    bypassSwitch.onStateChange = [this, last = bypassSwitch.getToggleState()]() mutable
    {
        if (bypassSwitch.getToggleState() != last) { last = bypassSwitch.getToggleState(); backdrop.repaint(); }
    };

    // the switch labels are painted by the panel: repaint when the mode flips
    modeSwitch.onStateChange = [this, last = modeSwitch.getToggleState()]() mutable
    {
        if (modeSwitch.getToggleState() != last) { last = modeSwitch.getToggleState(); backdrop.repaint(); }
    };

    // second, absolute pedal control on the base plate (precise mouse setting)
    pedalSlider.setSliderStyle (Slider::LinearHorizontal);
    pedalSlider.setTextBoxStyle (Slider::NoTextBox, true, 0, 0);
    pedalSlider.setDoubleClickReturnValue (true, 0.5);
    pedalSlider.setTooltip ("Pedal position (click or drag to set it directly)");
    addAndMakeVisible (pedalSlider);
    pedalSliderAttachment = std::make_unique<SliderAttachment> (p.getState(), "pedal", pedalSlider);

    // the readout under it follows the pedal (its own component, so the cached
    // artwork behind it never has to be redrawn during automation)
    pedalReadout.setFont (FontOptions (11.0f, Font::bold));
    pedalReadout.setColour (Label::textColourId, PedalArt::cream.withAlpha (0.85f));
    pedalReadout.setJustificationType (Justification::centred);
    pedalReadout.setInterceptsMouseClicks (false, false);
    addAndMakeVisible (pedalReadout);
    treadle.onValueChange = [this] { pedalReadout.setText ("PEDAL  " + treadle.getTextFromValue (treadle.getValue()), dontSendNotification); };
    treadle.onValueChange();

    // the static artwork lives in its own cached layer behind the controls, so
    // automating the pedal only redraws the treadle, never the casting
    backdrop.painter = [this] (Graphics& g) { paintBackdrop (g); };
    backdrop.setBufferedToImage (true);
    backdrop.setInterceptsMouseClicks (false, false);
    addAndMakeVisible (backdrop);
    backdrop.toBack();

    setSize (PedalArt::width, PedalArt::height);
}

GrowlWahAudioProcessorEditor::Panel::~Panel()
{
    setLookAndFeel (nullptr);
}

//==============================================================================
//  Body outline: square-ish head end with big rounded corners, straight sides
//  tapering to the rounded heel end (a long "teardrop", as on the real casting).
//==============================================================================
static Point<float> bodyTangent (bool top)
{
    using namespace PedalArt::Geo;
    // tangent from the head-end corner to the heel circle
    const Point<float> a { bodyLeft + bodyCorner, cy + (top ? -bodyHalf : bodyHalf) };
    const Point<float> c { roundCx, cy };
    const float d = a.getDistanceFrom (c);
    const float base = std::atan2 (a.y - c.y, a.x - c.x);
    const float off  = std::acos (bodyR / d);
    const float ang  = top ? base + off : base - off;
    return c + Point<float> (std::cos (ang), std::sin (ang)) * bodyR;
}

static float bodyEdgeY (float x, bool top)
{
    using namespace PedalArt::Geo;
    const Point<float> a { bodyLeft + bodyCorner, cy + (top ? -bodyHalf : bodyHalf) };
    const auto t = bodyTangent (top);
    return jmap (x, a.x, t.x, a.y, t.y);
}

Path GrowlWahAudioProcessorEditor::Panel::bodyOutline() const
{
    using namespace PedalArt::Geo;
    const auto tTop = bodyTangent (true), tBot = bodyTangent (false);
    const float aTop = std::atan2 (tTop.x - roundCx, -(tTop.y - cy));   // JUCE arc angles: clockwise from 12 o'clock
    const float aBot = std::atan2 (tBot.x - roundCx, -(tBot.y - cy));

    Path p;
    p.startNewSubPath (bodyLeft + bodyCorner, cy - bodyHalf);
    p.lineTo (tTop);
    p.addCentredArc (roundCx, cy, bodyR, bodyR, 0.0f, aTop, aBot + MathConstants<float>::twoPi * (aBot < aTop ? 1.0f : 0.0f));
    p.lineTo (bodyLeft + bodyCorner, cy + bodyHalf);
    const float cyR = 72.0f;     // the nose is rounded more along the length than across
    p.cubicTo (bodyLeft + bodyCorner * 0.45f, cy + bodyHalf, bodyLeft, cy + bodyHalf - cyR * 0.45f, bodyLeft, cy + bodyHalf - cyR);
    p.lineTo (bodyLeft, cy - bodyHalf + cyR);
    p.cubicTo (bodyLeft, cy - bodyHalf + cyR * 0.45f, bodyLeft + bodyCorner * 0.45f, cy - bodyHalf, bodyLeft + bodyCorner, cy - bodyHalf);
    p.closeSubPath();
    return p;
}

Path GrowlWahAudioProcessorEditor::Panel::headOutline() const
{
    using namespace PedalArt::Geo;
    Path p;
    p.addRoundedRectangle (headLeft, cy - headHalf, headRight - headLeft, headHalf * 2.0f,
                           14.0f, 14.0f, true, false, true, false);
    return p;
}

void GrowlWahAudioProcessorEditor::Panel::resized()
{
    using namespace PedalArt::Geo;
    bodyTexture = PedalArt::makeHammertone (getWidth() * texScale, getHeight() * texScale,
                                            4.6f * texScale, 3.4f, 0x5ca11eU);
    headTexture = PedalArt::makeHammertone (getWidth() * texScale, getHeight() * texScale,
                                            3.4f * texScale, 2.2f, 0x0b0e55U);

    backdrop.setBounds (getLocalBounds());
    treadle.setBounds ((int) plateLeft - 16, (int) cy - 132, 690, 264);
    modeSwitch.setBounds ((int) switchX - 26, (int) switchY - 26, 52, 52);

    pedalSlider.setBounds (440, 416, 120, 18);
    pedalReadout.setBounds (pedalSlider.getBounds().translated (0, 18).withHeight (16));
    volumeKnob.setBounds    (70,  404, 110, 72);
    impedanceKnob.setBounds (230, 404, 150, 72);
    bypassSwitch.setBounds  (620, 404, 150, 62);
}

Rectangle<float> GrowlWahAudioProcessorEditor::Panel::modeRect() const
{
    return { 410.0f, 384.0f, 180.0f, 26.0f };
}

bool GrowlWahAudioProcessorEditor::Panel::isModeTarget (Point<float> p) const
{
    return headOutline().contains (p) || modeRect().contains (p);
}

void GrowlWahAudioProcessorEditor::Panel::mouseMove (const MouseEvent& e)
{
    setMouseCursor (isModeTarget (e.position) ? MouseCursor::PointingHandCursor : MouseCursor::NormalCursor);
}

void GrowlWahAudioProcessorEditor::Panel::mouseDown (const MouseEvent& e)
{
    // the whole head (and the readout on the plate) flips the mode: a big target for live use
    if (isModeTarget (e.position))
        modeSwitch.triggerClick();
}

static void drawRotatedText (Graphics& g, const String& text, const Font& font, Point<float> centre,
                             float angle, Colour colour, float stroke = 0.0f)
{
    GlyphArrangement ga;
    ga.addLineOfText (font, text, 0.0f, 0.0f);
    Path p;
    ga.createPath (p);
    const auto b = p.getBounds();
    p.applyTransform (AffineTransform::translation (-b.getCentreX(), -b.getCentreY())
                          .rotated (angle).translated (centre));

    g.setColour (Colours::black.withAlpha (0.45f));                      // paint sits in the texture
    g.fillPath (p, AffineTransform::translation (0.6f, 0.8f));
    g.setColour (colour);
    g.fillPath (p);
    if (stroke > 0.0f)
        g.strokePath (p, PathStrokeType (stroke));
}

void GrowlWahAudioProcessorEditor::Panel::paint (Graphics&)
{
}

void GrowlWahAudioProcessorEditor::Panel::paintBackdrop (Graphics& g)
{
    using namespace PedalArt;
    using namespace PedalArt::Geo;
    const auto bounds = getLocalBounds().toFloat();

    // ---- background ---------------------------------------------------------------
    g.setGradientFill (ColourGradient (bench.brighter (0.22f), bounds.getCentreX(), 150.0f,
                                       bench.darker (0.45f), 0.0f, bounds.getBottom(), true));
    g.fillAll();
    {
        // only a corner of a big rug is in view: the pedal is ~30 cm, the rug ~2 m,
        // so the pattern is drawn large and slightly askew, its edge along the top
        Graphics::ScopedSaveState s (g);
        g.addTransform (AffineTransform::scale (1.8f).rotated (-0.035f).translated (-6.0f, 10.0f));
        drawPersianRug (g, { -300.0f, -8.0f, 1100.0f, 600.0f });
    }
    // keep it in the background: dim and vignette so the pedal stays the subject
    g.setColour (Colours::black.withAlpha (0.28f));
    g.fillAll();
    g.setGradientFill (ColourGradient (Colours::transparentBlack, bounds.getCentreX(), bounds.getCentreY() - 60.0f,
                                       Colours::black.withAlpha (0.5f), 0.0f, bounds.getBottom(), true));
    g.fillAll();

    // ---- cable leaving the side of the casting (under everything) ------------------
    {
        const float x = 300.0f, y = bodyEdgeY (x, false);
        Path cable;
        cable.startNewSubPath (x, y - 6.0f);
        cable.cubicTo (x + 2.0f, y + 30.0f, x - 30.0f, y + 40.0f, x - 70.0f, 420.0f);
        DropShadow (Colours::black.withAlpha (0.7f), 6, { 2, 4 }).drawForPath (g, [&] { Path s; PathStrokeType (9.0f).createStrokedPath (s, cable); return s; }());
        g.setColour (Colour (0xff7d8283));
        g.strokePath (cable, PathStrokeType (9.0f, PathStrokeType::curved, PathStrokeType::rounded));
        g.setColour (Colours::white.withAlpha (0.25f));
        g.strokePath (cable, PathStrokeType (2.5f), AffineTransform::translation (-2.0f, 0.0f));
        g.setColour (Colour (0xff2a2b2c));                                  // grommet
        g.fillRoundedRectangle (Rectangle<float> (16.0f, 10.0f).withCentre ({ x, y + 2.0f }), 3.0f);
    }

    // ---- base plate (the plug-in's extra controls) --------------------------------
    {
        const auto plateR = Rectangle<float> (14.0f, 378.0f, bounds.getWidth() - 28.0f, 94.0f);
        g.setColour (Colours::black.withAlpha (0.5f));
        g.fillRoundedRectangle (plateR.translated (0, 3), 8.0f);
        g.setGradientFill (ColourGradient (plate.brighter (0.15f), 0, plateR.getY(),
                                           plate.darker (0.3f), 0, plateR.getBottom(), false));
        g.fillRoundedRectangle (plateR, 8.0f);
        g.setColour (Colours::white.withAlpha (0.07f));
        g.drawRoundedRectangle (plateR.reduced (0.5f), 8.0f, 1.0f);

        for (auto pt : { plateR.getTopLeft().translated (12, 12), plateR.getTopRight().translated (-12, 12),
                         plateR.getBottomLeft().translated (12, -12), plateR.getBottomRight().translated (-12, -12) })
        {
            g.setGradientFill (ColourGradient (Colour (0xffbdbdbb), pt.x - 3, pt.y - 3, Colour (0xff3b3b3c), pt.x + 3, pt.y + 3, false));
            g.fillEllipse (Rectangle<float> (9, 9).withCentre (pt));
            g.setColour (Colours::black.withAlpha (0.6f));
            g.drawLine (pt.x - 3.2f, pt.y + 1.5f, pt.x + 3.2f, pt.y - 1.5f, 1.2f);
        }

        g.setColour (cream.withAlpha (0.8f));
        g.setFont (FontOptions (11.5f, Font::bold));
        g.drawText ("VOLUME",    volumeKnob.getBounds().withY (387).withHeight (16), Justification::centred);
        g.drawText ("IMPEDANCE", impedanceKnob.getBounds().withY (387).withHeight (16), Justification::centred);
        if (bypassSwitch.getToggleState())
        {
            g.setColour (PedalArt::lampRed);
            g.drawText ("BYPASSED", bypassSwitch.getBounds().withY (387).withHeight (16), Justification::centred);
            g.setColour (cream.withAlpha (0.8f));
        }
        else
        {
            g.drawText ("BYPASS", bypassSwitch.getBounds().withY (387).withHeight (16), Justification::centred);
        }

        // mode readout (click to flip) + heel/toe slider: readable at a glance on stage
        {
            const bool yoy = modeSwitch.getToggleState();
            g.setColour (Colours::black.withAlpha (0.35f));
            g.fillRoundedRectangle (modeRect(), 5.0f);
            g.setColour (cream.withAlpha (0.25f));
            g.drawRoundedRectangle (modeRect(), 5.0f, 1.0f);
            g.setFont (FontOptions (15.0f, Font::bold));
            auto halfL = modeRect().withWidth (modeRect().getWidth() * 0.5f), halfR = modeRect().withTrimmedLeft (modeRect().getWidth() * 0.5f);
            g.setColour (yoy ? cream.withAlpha (0.35f) : cream);
            g.drawText ("BOW-WOW", halfL, Justification::centred);
            g.setColour (yoy ? cream : cream.withAlpha (0.35f));
            g.drawText ("YOY-YOY", halfR, Justification::centred);
            g.setColour (cream.withAlpha (0.8f));
            g.fillRoundedRectangle ((yoy ? halfR : halfL).reduced (14.0f, 0.0f).withTop (modeRect().getBottom() - 4.0f).withHeight (2.0f), 1.0f);
        }

        const auto ps = pedalSlider.getBounds().toFloat();
        g.setFont (FontOptions (10.0f, Font::bold));
        g.setColour (cream.withAlpha (0.6f));
        g.drawText ("HEEL", ps.withX (ps.getX() - 44.0f).withWidth (40.0f), Justification::centredRight);
        g.drawText ("TOE",  ps.withX (ps.getRight() + 4.0f).withWidth (40.0f), Justification::centredLeft);
    }

    // ---- cast body ----------------------------------------------------------------
    const auto body = bodyOutline();
    // a wide soft shadow from the room light, plus a dark contact line where the
    // casting meets the rug (the wool is pressed down there)
    DropShadow (Colours::black.withAlpha (0.55f), 34, { 6, 18 }).drawForPath (g, body);
    DropShadow (Colours::black.withAlpha (0.85f), 14, { 3, 8 }).drawForPath (g, body);
    DropShadow (Colours::black.withAlpha (0.9f), 4, { 1, 3 }).drawForPath (g, body);

    // bits on the side of the casting: screw, small knob, bronze plate
    {
        auto onTop = [] (float x) { return bodyEdgeY (x, true); };
        g.setColour (Colour (0xff2f3031));
        g.fillEllipse (Rectangle<float> (9.0f, 9.0f).withCentre ({ 180.0f, onTop (180.0f) - 1.0f }));
        g.setColour (Colours::white.withAlpha (0.35f));
        g.drawEllipse (Rectangle<float> (9.0f, 9.0f).withCentre ({ 180.0f, onTop (180.0f) - 1.0f }), 0.8f);
        g.setColour (Colour (0xff3a3b3c));
        g.fillRoundedRectangle (Rectangle<float> (9.0f, 7.0f).withCentre ({ 248.0f, onTop (248.0f) - 2.0f }), 2.0f);
        g.setGradientFill (ColourGradient (Colour (0xffc9a86a), 300.0f, onTop (300.0f) - 6.0f,
                                           Colour (0xff6e5530), 300.0f, onTop (300.0f) + 2.0f, false));
        g.fillRoundedRectangle (Rectangle<float> (300.0f, onTop (316.0f) - 6.0f, 32.0f, 8.0f), 1.5f);
    }

    {
        Graphics::ScopedSaveState s (g);
        g.reduceClipRegion (body);
        g.setColour (shell);
        g.fillPath (body);
        g.drawImage (bodyTexture, bounds);

        // the shell rolls over towards the floor: lit shoulder, dark outer edge
        g.setColour (Colours::white.withAlpha (0.09f));
        g.strokePath (body, PathStrokeType (40.0f));
        g.setColour (Colours::white.withAlpha (0.07f));
        g.strokePath (body, PathStrokeType (22.0f));
        g.setColour (Colours::black.withAlpha (0.30f));
        g.strokePath (body, PathStrokeType (12.0f));
        g.setGradientFill (ColourGradient (Colours::white.withAlpha (0.06f), 300.0f, cy - 120.0f,
                                           Colours::black.withAlpha (0.25f), 300.0f, cy + 150.0f, false));
        g.fillPath (body);

        // broad, soft reflection of the lamp on the upper shoulder of the casting
        g.setGradientFill (ColourGradient (Colours::white.withAlpha (0.13f), 330.0f, cy - 128.0f,
                                           Colours::white.withAlpha (0.0f), 330.0f + 260.0f, cy - 60.0f, true));
        g.fillPath (body);
    }
    g.setColour (Colours::white.withAlpha (0.18f));
    g.strokePath (body, PathStrokeType (1.0f), AffineTransform::translation (0, -0.5f));

    // ---- head block: flat top face (logo) + rounded end face (switch, labels) -------
    const auto head = headOutline();
    DropShadow (Colours::black.withAlpha (0.7f), 8, { 3, 5 }).drawForPath (g, head);
    const auto endFace = Rectangle<float> (headLeft, cy - headHalf, slopeEdge - headLeft, headHalf * 2.0f);
    {
        Graphics::ScopedSaveState s (g);
        g.reduceClipRegion (head);
        g.setColour (headGrey);
        g.fillPath (head);
        g.drawImage (headTexture, bounds);

        // top face: slight falloff towards the bottom
        g.setGradientFill (ColourGradient (Colours::white.withAlpha (0.04f), slopeEdge, cy - headHalf,
                                           Colours::black.withAlpha (0.22f), headRight, cy + headHalf, false));
        g.fillRect (Rectangle<float> (slopeEdge, cy - headHalf, headRight - slopeEdge, headHalf * 2.0f));

        // end face: rolls away from the viewer like a cylinder -> darker, smoother,
        // a soft highlight just past the edge with the top face
        g.setColour (Colour (0xff3c3e3f).withAlpha (0.88f));
        g.fillRect (endFace);
        g.setOpacity (0.35f);
        g.drawImage (headTexture, bounds);
        g.setOpacity (1.0f);
        ColourGradient roll (Colours::black.withAlpha (0.55f), headLeft, 0, Colours::black.withAlpha (0.0f), slopeEdge, 0, false);
        roll.addColour (0.72, Colours::white.withAlpha (0.10f));
        roll.addColour (0.86, Colours::white.withAlpha (0.20f));
        g.setGradientFill (roll);
        g.fillRect (endFace);

        // the edge between the faces, worn bright
        g.setColour (Colours::white.withAlpha (0.30f));
        g.drawLine (slopeEdge, cy - headHalf + 3.0f, slopeEdge, cy + headHalf - 3.0f, 1.4f);
    }
    g.setColour (Colours::white.withAlpha (0.30f));
    g.strokePath (head, PathStrokeType (1.1f), AffineTransform::translation (-0.4f, -0.5f));
    g.setColour (Colours::black.withAlpha (0.55f));
    g.strokePath (head, PathStrokeType (1.0f), AffineTransform::translation (0.6f, 0.8f));

    // logo on the top face: engraved-looking cream script reading along the pedal
    drawRotatedText (g, logoText, scriptFont (56.0f), { (slopeEdge + headRight) * 0.5f + 2.0f, cy + 4.0f },
                     MathConstants<float>::halfPi, cream, 0.6f);

    // the painted logo is old: tiny bits of paint have flaked off and the edges are rubbed
    {
        GlyphArrangement ga;
        ga.addLineOfText (scriptFont (56.0f), logoText, 0.0f, 0.0f);
        Path p;
        ga.createPath (p);
        const auto b = p.getBounds();
        p.applyTransform (AffineTransform::translation (-b.getCentreX(), -b.getCentreY())
                              .rotated (MathConstants<float>::halfPi)
                              .translated ((slopeEdge + headRight) * 0.5f + 2.0f, cy + 4.0f));
        Graphics::ScopedSaveState s (g);
        g.reduceClipRegion (p, AffineTransform());
        Random r (0x10a0);
        const auto pb = p.getBounds().expanded (2.0f);
        for (int i = 0; i < 700; ++i)
        {
            const Point<float> c { pb.getX() + pb.getWidth() * r.nextFloat(), pb.getY() + pb.getHeight() * r.nextFloat() };
            const float d = 0.7f + 2.4f * r.nextFloat() * r.nextFloat();
            g.setColour (headGrey.darker (0.1f + 0.3f * r.nextFloat()).withAlpha (0.45f + 0.5f * r.nextFloat()));
            g.fillEllipse (Rectangle<float> (d * (1.0f + r.nextFloat()), d).withCentre (c));
        }
        g.setColour (Colours::black.withAlpha (0.10f));
        g.drawImage (headTexture, bounds);
    }

    // labels on the end face: "yoy-yoy" next to the top face, "bow-wow" towards the floor
    {
        const bool yoy = modeSwitch.getToggleState();
        const Font f (FontOptions (10.0f, Font::bold));
        drawRotatedText (g, "yoy-yoy", f, { 56.0f, cy + 4.0f }, MathConstants<float>::halfPi, yoy ? cream : cream.withAlpha (0.55f));
        drawRotatedText (g, "bow-wow", f, { 41.0f, cy + 4.0f }, MathConstants<float>::halfPi, yoy ? cream.withAlpha (0.55f) : cream);
    }
}
