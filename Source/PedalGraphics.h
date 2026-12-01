#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

//==============================================================================
//  Vector / procedural artwork for the editor.  Everything is drawn in code
//  (no photos, no bitmaps shipped): the hammered cast-metal finish is generated
//  at runtime from a fixed random seed, so it looks identical every time and
//  stays sharp at any window size.
//
//  The pedal is seen from above, head (switch + logo) on the left and the
//  rounded heel end on the right -- the same view as a photo of the real
//  pedal lying on its side.  Proportions were traced from reference photos.
//
//  The editor is laid out in a fixed logical space (PedalArt::width x height);
//  the editor scales that whole space with an AffineTransform when resized.
//==============================================================================
namespace PedalArt
{
    constexpr int width  = 820;
    constexpr int height = 480;

    // Script text painted on the head, where the original casting has its logo.
    // The developer's name, in place of the original maker's logo.
    inline const char* logoText = "Derickgtwk";

    //==========================================================================
    //  Geometry (logical px).  x runs from the head (left) to the heel (right).
    //==========================================================================
    namespace Geo
    {
        constexpr float cy        = 190.0f;     // centre line

        // cast body ("shell")
        constexpr float bodyLeft  = 42.0f;
        constexpr float bodyHalf  = 152.0f;     // half-width at the head end
        constexpr float bodyCorner= 105.0f;
        constexpr float roundCx   = 699.0f;     // centre of the rounded heel end
        constexpr float bodyR     = 93.0f;

        // head block
        constexpr float headLeft  = 30.0f;
        constexpr float headRight = 127.0f;
        constexpr float headHalf  = 116.0f;
        constexpr float slopeEdge = 68.0f;      // edge between the rounded end face and the top face

        // treadle
        constexpr float plateLeft = 129.0f;
        constexpr float plateHalf = 115.0f;     // half-width at the head end
        constexpr float plateR    = 87.0f;      // radius of its rounded heel end
        constexpr float rim       = 26.0f;      // flat border along the sides of the ribbed field
        constexpr float rimEnd    = 8.0f;       // ... and at its head end
        constexpr float mainEnd   = 633.0f;     // end of the lengthwise-ribbed field
        constexpr float heelStart = 637.0f;     // start of the cross-ribbed heel field

        // toggle switch (on the sloped face, near the top corner)
        constexpr float switchX   = 40.0f;
        constexpr float switchY   = cy - 76.0f;
    }

    // ---- palette ----------------------------------------------------------
    const juce::Colour bench    { 0xff1c1b19 };
    const juce::Colour shell    { 0xff5e6163 };   // body casting
    const juce::Colour headGrey { 0xff7a7c7b };   // head block (lighter, finer finish)
    const juce::Colour plateGrey{ 0xff6b6e6e };   // treadle rim
    const juce::Colour groove   { 0xff1d1e1f };
    const juce::Colour ribGrey  { 0xff7c7e7c };
    const juce::Colour worn     { 0xffcfd1cd };   // bare aluminium where the paint is worn off
    const juce::Colour cream    { 0xffece4cf };   // painted lettering
    const juce::Colour plate    { 0xff232220 };
    const juce::Colour lampRed  { 0xffff3b2a };

    // Script font for the logo (Sacramento, SIL OFL 1.1, embedded as binary data).
    juce::Font scriptFont (float height);

    // Persian rug the pedal sits on (drawn once into the cached backdrop).
    void drawPersianRug (juce::Graphics&, juce::Rectangle<float> area);

    //==========================================================================
    //  Hammertone finish: cellular dimples lit from the upper left.  Returned
    //  as a light/shadow overlay (white or black with alpha) to be drawn over a
    //  flat base colour, clipped to the part being painted.
    //==========================================================================
    juce::Image makeHammertone (int w, int h, float cellSize, float strength, juce::uint32 seed);

    //==========================================================================
    //  The treadle.  A juce::Slider (so the parameter attachment, automation,
    //  mouse-wheel, double-click-to-reset etc. keep working) that paints itself
    //  as the ribbed cast plate seen from above.
    //  Drag up = toe down (higher wah peak), drag down = heel down; Shift = fine.
    //==========================================================================
    class Treadle final : public juce::Slider
    {
    public:
        Treadle();
        void paint (juce::Graphics&) override;
        void resized() override;
        bool hitTest (int x, int y) override;
        void mouseEnter (const juce::MouseEvent&) override;
        void mouseExit (const juce::MouseEvent&) override;

    private:
        float half (float x) const noexcept;                 // half-width of the plate at local x
        float lift (float x) const noexcept;                 // -1 .. 1, + = that end raised
        juce::Point<float> map (float x, float y) const noexcept;
        juce::Path outline (float inset) const;
        juce::Path heelField() const;
        void renderCache (float scale);
        void paintPlate (juce::Graphics&);

        juce::Image texture, plateCache, shadowCache;
        float cacheScale = 0.0f;
        bool flat = false;      // true while rendering the cache: no tilt
    };

    //==========================================================================
    //  Bat-handle toggle on the end face, seen from above: it sticks out of the
    //  pedal.  ON = lever up (towards the viewer, so it looks short) = "yoy-yoy",
    //  OFF = lever down (it reaches further out) = "bow-wow".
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
        void drawLinearSlider (juce::Graphics&, int x, int y, int w, int h, float pos, float minPos,
                               float maxPos, juce::Slider::SliderStyle, juce::Slider&) override;
        juce::Label* createSliderTextBox (juce::Slider&) override;
    };
}
