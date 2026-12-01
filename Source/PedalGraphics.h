#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

//==============================================================================
//  Vector / procedural artwork for the editor.  Everything is drawn in code
//  (no photos, no bitmaps shipped): the hammered cast-metal finish is generated
//  at runtime from a fixed random seed, so it looks identical every time and
//  stays sharp at any window size.
//
//  The editor is laid out in a fixed logical space (PedalArt::width x height);
//  the editor scales that whole space with an AffineTransform when resized.
//==============================================================================
namespace PedalArt
{
    constexpr int width  = 800;
    constexpr int height = 450;

    // Text that appears in script on the head of the pedal.  It deliberately
    // isn't the original maker's trademark; change it here if you want to.
    inline const char* logoText = "Bow-Yoy";

    // ---- palette ----------------------------------------------------------
    const juce::Colour bench       { 0xff1b1917 };
    const juce::Colour castGrey    { 0xff7b7d80 };   // hammertone body
    const juce::Colour castDark    { 0xff3a3b3d };
    const juce::Colour ribTop      { 0xffa9abad };   // worn, polished rib tops
    const juce::Colour cream       { 0xffe9dfc4 };   // engraved/painted lettering
    const juce::Colour plate       { 0xff232220 };
    const juce::Colour lampRed     { 0xffff3b2a };

    // Script font for the logo (Yellowtail, Apache 2.0, embedded as binary data).
    juce::Font scriptFont (float height);

    //==========================================================================
    //  Hammertone finish: Worley (cellular) dimples + fine grain, lit from the
    //  upper left.  Returned as an opaque greyscale-ish image centred on mid grey
    //  that is drawn with a clip path and tinted by the caller.
    //==========================================================================
    juce::Image makeHammertone (int w, int h, float cellSize, juce::Colour base, juce::uint32 seed);

    //==========================================================================
    //  The treadle.  A juce::Slider (so the parameter attachment, host
    //  automation, mouse-wheel, double-click-to-reset etc. all keep working)
    //  that paints itself as the ribbed rocker plate seen from above.
    //  Drag up/right = toe down (higher wah peak), drag down/left = heel down.
    //==========================================================================
    class Treadle final : public juce::Slider
    {
    public:
        Treadle();
        void paint (juce::Graphics&) override;
        void resized() override;
        bool hitTest (int x, int y) override;

        // Outline of the plate at rest, in this component's coordinates.
        juce::Path outline() const;

    private:
        // "height" of the plate at position u (0 = heel end .. 1 = toe end),
        // in range -1 .. 1; positive means that end is raised towards the viewer.
        float lift (float u) const noexcept;
        juce::Point<float> map (float u, float vAcross) const noexcept;

        juce::Image texture;
    };

    //==========================================================================
    //  Bat-handle toggle switch (chrome lever in a knurled bushing).
    //  ON = lever up = "yoy-yoy", OFF = lever down = "bow-wow".
    //==========================================================================
    class ToggleSwitch final : public juce::Button
    {
    public:
        ToggleSwitch();
        void paintButton (juce::Graphics&, bool highlighted, bool down) override;
    };

    //==========================================================================
    //  Chrome stomp button with a jewel lamp: lamp lit = effect on.
    //  The button's toggle state is the "bypass" parameter (ON = bypassed).
    //==========================================================================
    class BypassSwitch final : public juce::Button
    {
    public:
        BypassSwitch();
        void paintButton (juce::Graphics&, bool highlighted, bool down) override;
    };

    //==========================================================================
    //  Bakelite knobs on the base plate.
    //==========================================================================
    class LookAndFeel final : public juce::LookAndFeel_V4
    {
    public:
        LookAndFeel();
        void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                               float startAngle, float endAngle, juce::Slider&) override;
        juce::Label* createSliderTextBox (juce::Slider&) override;
    };
}
