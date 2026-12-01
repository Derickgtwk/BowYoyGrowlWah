#include "PluginEditor.h"

using namespace juce;

namespace
{
    constexpr float bodyCy    = 165.0f;   // centre line of the pedal (logical px)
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

    // the switch labels are painted by the panel: repaint when the mode flips
    modeSwitch.onStateChange = [this, last = modeSwitch.getToggleState()]() mutable
    {
        if (modeSwitch.getToggleState() != last) { last = modeSwitch.getToggleState(); repaint(); }
    };

    // the heel/toe gauge on the base plate follows the treadle
    treadle.onValueChange = [this] { repaint (360, 390, 260, 40); };

    setSize (PedalArt::width, PedalArt::height);
}

GrowlWahAudioProcessorEditor::Panel::~Panel()
{
    setLookAndFeel (nullptr);
}

Path GrowlWahAudioProcessorEditor::Panel::bodyOutline() const
{
    // Tapered casting: wide square-ish heel/head end on the left, round toe on the right.
    const float left = 20.0f, halfL = 130.0f, corner = 30.0f;
    const float toeCx = 688.0f, toeR = 96.0f;

    Path p;
    p.startNewSubPath (left + corner, bodyCy - halfL);
    p.lineTo (toeCx, bodyCy - toeR);
    p.addCentredArc (toeCx, bodyCy, toeR, toeR, 0.0f, 0.0f, MathConstants<float>::pi);
    p.lineTo (left + corner, bodyCy + halfL);
    p.quadraticTo (left, bodyCy + halfL, left, bodyCy + halfL - corner);
    p.lineTo (left, bodyCy - halfL + corner);
    p.quadraticTo (left, bodyCy - halfL, left + corner, bodyCy - halfL);
    p.closeSubPath();
    return p;
}

Path GrowlWahAudioProcessorEditor::Panel::headOutline() const
{
    // Raised head block with chamfered corners (houses the switch and the logo).
    const float l = 32.0f, r = 210.0f, t = bodyCy - 116.0f, b = bodyCy + 116.0f, ch = 16.0f;
    Path p;
    p.startNewSubPath (l + ch, t);
    p.lineTo (r - 6.0f, t + 4.0f);
    p.lineTo (r, t + 10.0f);
    p.lineTo (r, b - 10.0f);
    p.lineTo (r - 6.0f, b - 4.0f);
    p.lineTo (l + ch, b);
    p.lineTo (l, b - ch);
    p.lineTo (l, t + ch);
    p.closeSubPath();
    return p;
}

void GrowlWahAudioProcessorEditor::Panel::resized()
{
    bodyTexture = PedalArt::makeHammertone (getWidth() * texScale, getHeight() * texScale,
                                            8.0f * texScale, PedalArt::castGrey, 0x5ca11eU);
    headTexture = PedalArt::makeHammertone (getWidth() * texScale, getHeight() * texScale,
                                            6.5f * texScale, PedalArt::castGrey.brighter (0.12f), 0x0b0e55U);

    treadle.setBounds (206, (int) bodyCy - 132, 572, 264);
    modeSwitch.setBounds (40, (int) bodyCy - 12, 60, 130);

    volumeKnob.setBounds    (70,  350, 110, 86);
    impedanceKnob.setBounds (230, 350, 150, 86);
    bypassSwitch.setBounds  (620, 354, 150, 74);
}

void GrowlWahAudioProcessorEditor::Panel::paint (Graphics& g)
{
    using namespace PedalArt;
    const auto bounds = getLocalBounds().toFloat();

    // ---- workbench ---------------------------------------------------------------
    g.setGradientFill (ColourGradient (bench.brighter (0.25f), bounds.getCentreX(), 120.0f,
                                       bench.darker (0.4f), 0.0f, bounds.getBottom(), true));
    g.fillAll();

    // ---- base plate (where the extra plug-in controls live) ------------------------
    {
        const auto plateR = Rectangle<float> (14.0f, 324.0f, bounds.getWidth() - 28.0f, 116.0f);
        g.setColour (Colours::black.withAlpha (0.5f));
        g.fillRoundedRectangle (plateR.translated (0, 3), 8.0f);
        g.setGradientFill (ColourGradient (plate.brighter (0.15f), 0, plateR.getY(),
                                           plate.darker (0.3f), 0, plateR.getBottom(), false));
        g.fillRoundedRectangle (plateR, 8.0f);
        g.setColour (Colours::white.withAlpha (0.07f));
        g.drawRoundedRectangle (plateR.reduced (0.5f), 8.0f, 1.0f);

        // screws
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
        g.drawText ("VOLUME",    volumeKnob.getBounds().withY (334).withHeight (16), Justification::centred);
        g.drawText ("IMPEDANCE", impedanceKnob.getBounds().withY (334).withHeight (16), Justification::centred);
        g.drawText ("BYPASS",    bypassSwitch.getBounds().withY (334).withHeight (16), Justification::centred);

        // maker's line + heel/toe gauge, centre of the plate
        const auto badge = Rectangle<float> (400.0f, 344.0f, 200.0f, 84.0f);
        g.setColour (cream.withAlpha (0.9f));
        g.setFont (scriptFont (34.0f));
        g.drawText ("Growl-Wah", badge.withHeight (40.0f), Justification::centred);

        const auto gauge = Rectangle<float> (430.0f, 398.0f, 140.0f, 6.0f);
        const float v = (float) treadle.getNormalisableRange().convertTo0to1 (treadle.getValue());
        g.setColour (Colours::black.withAlpha (0.6f));
        g.fillRoundedRectangle (gauge, 3.0f);
        g.setColour (cream.withAlpha (0.35f));
        g.fillRoundedRectangle (gauge.withWidth (jmax (6.0f, gauge.getWidth() * v)), 3.0f);
        g.setColour (cream);
        g.fillEllipse (Rectangle<float> (10.0f, 10.0f).withCentre ({ gauge.getX() + 3.0f + (gauge.getWidth() - 6.0f) * v, gauge.getCentreY() }));
        g.setFont (FontOptions (10.0f, Font::bold));
        g.setColour (cream.withAlpha (0.6f));
        g.drawText ("HEEL", gauge.withX (gauge.getX() - 46.0f).withWidth (40.0f).withSizeKeepingCentre (40.0f, 14.0f), Justification::centredRight);
        g.drawText ("TOE",  gauge.withX (gauge.getRight() + 6.0f).withWidth (40.0f).withSizeKeepingCentre (40.0f, 14.0f), Justification::centredLeft);
        g.drawText (treadle.getTextFromValue (treadle.getValue()), gauge.translated (0, 10.0f).withHeight (14.0f), Justification::centred);
    }

    // ---- cast body -------------------------------------------------------------------
    const auto body = bodyOutline();

    DropShadow (Colours::black.withAlpha (0.85f), 18, { 4, 14 }).drawForPath (g, body);
    {
        // side wall (thickness of the casting)
        Path wall = body;
        wall.applyTransform (AffineTransform::translation (0.0f, 11.0f));
        g.setGradientFill (ColourGradient (castDark, 0, bodyCy, Colour (0xff1e1f20), 0, bodyCy + 140.0f, false));
        g.fillPath (wall);
    }
    {
        Graphics::ScopedSaveState s (g);
        g.reduceClipRegion (body);
        g.drawImage (bodyTexture, bounds);
        // gentle curvature: lighter in the middle, darker towards the edges
        g.setGradientFill (ColourGradient (Colours::white.withAlpha (0.08f), 400, bodyCy - 40,
                                           Colours::black.withAlpha (0.35f), 400, bodyCy + 150, true));
        g.fillPath (body);
    }
    g.setColour (Colours::white.withAlpha (0.28f));
    g.strokePath (body, PathStrokeType (1.4f), AffineTransform::translation (0, -0.5f));

    // slot where the treadle meets the head
    g.setColour (Colours::black.withAlpha (0.8f));
    g.fillRoundedRectangle (Rectangle<float> (210.0f, bodyCy - 108.0f, 14.0f, 216.0f), 4.0f);

    // ---- head block ------------------------------------------------------------------
    const auto head = headOutline();
    DropShadow (Colours::black.withAlpha (0.7f), 10, { 4, 6 }).drawForPath (g, head);
    {
        Graphics::ScopedSaveState s (g);
        g.reduceClipRegion (head);
        g.drawImage (headTexture, bounds);
        g.setGradientFill (ColourGradient (Colours::white.withAlpha (0.10f), 60, bodyCy - 110,
                                           Colours::black.withAlpha (0.25f), 200, bodyCy + 120, false));
        g.fillPath (head);
    }
    g.setColour (Colours::white.withAlpha (0.35f));
    g.strokePath (head, PathStrokeType (1.3f));
    {
        Path inner = head;
        inner.applyTransform (AffineTransform::scale (0.9f, 0.93f, 121.0f, bodyCy));
        g.setColour (Colours::black.withAlpha (0.18f));
        g.strokePath (inner, PathStrokeType (1.0f));
    }

    // logo: cream script with a dark "engraved" offset
    {
        const auto logoArea = Rectangle<float> (36.0f, bodyCy - 106.0f, 172.0f, 70.0f);
        g.setFont (scriptFont (50.0f));
        g.setColour (Colours::black.withAlpha (0.55f));
        g.drawText (logoText, logoArea.translated (1.2f, 1.8f), Justification::centred);
        g.setColour (cream);
        g.drawText (logoText, logoArea, Justification::centred);
    }

    // switch labels: lowercase, like the original's painted lettering
    {
        g.setFont (FontOptions (15.0f, Font::bold));
        const auto drawLabel = [&] (const char* text, Rectangle<float> r, bool active)
        {
            g.setColour (Colours::black.withAlpha (0.5f));
            g.drawText (text, r.translated (0.8f, 1.2f), Justification::centredLeft);
            g.setColour (active ? cream : cream.withAlpha (0.55f));
            g.drawText (text, r, Justification::centredLeft);
        };
        const bool yoy = modeSwitch.getToggleState();
        drawLabel ("yoy-yoy", { 104.0f, bodyCy - 4.0f,  100.0f, 20.0f }, yoy);
        drawLabel ("bow-wow", { 104.0f, bodyCy + 84.0f, 100.0f, 20.0f }, ! yoy);
    }
}
