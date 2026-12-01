#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"
#include "PedalGraphics.h"

//==============================================================================
//  Editor drawn to look like the vintage pedal, seen from above:
//    - hammered grey cast body (teardrop), head block: flat top face with the
//      script logo, rounded end face with the labels and the toggle
//    - ribbed treadle  -> "pedal"  (drag up = toe down; Shift = fine; double-click = 50 %)
//    - bat toggle      -> "yoy"    (lever up = yoy-yoy, down = bow-wow); clicking
//      anywhere on the head, or the readout on the plate, also flips it
//    - plate: BOW-WOW / YOY-YOY readout, heel-toe slider for direct setting
//    - base plate with Volume / Impedance knobs and the Bypass stomp + lamp
//  All artwork is vector / procedural (PedalGraphics), laid out in a fixed
//  logical space and scaled as a whole, so the window is freely resizable.
//  Every control is bound to the processor's parameters, so host automation and
//  the host's generic parameter list keep working.
//==============================================================================
class GrowlWahAudioProcessorEditor final : public juce::AudioProcessorEditor
{
public:
    explicit GrowlWahAudioProcessorEditor (GrowlWahAudioProcessor&);
    ~GrowlWahAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    //  Everything lives in this panel, which is always PedalArt::width x height
    //  and is scaled to the editor's size with an AffineTransform.
    class Panel final : public juce::Component
    {
    public:
        explicit Panel (GrowlWahAudioProcessor&);
        ~Panel() override;
        void paint (juce::Graphics&) override;
        void resized() override;

    private:
        using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
        using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;

        void paintBackdrop (juce::Graphics&);
        void mouseMove (const juce::MouseEvent&) override;
        void mouseDown (const juce::MouseEvent&) override;

        juce::Path bodyOutline() const;
        juce::Path headOutline() const;
        juce::Rectangle<float> modeRect() const;
        bool isModeTarget (juce::Point<float>) const;

        struct Backdrop final : juce::Component
        {
            std::function<void (juce::Graphics&)> painter;
            void paint (juce::Graphics& g) override { if (painter) painter (g); }
        };

        PedalArt::LookAndFeel lnf;
        juce::Image bodyTexture, headTexture;
        Backdrop backdrop;

        PedalArt::Treadle      treadle;
        PedalArt::ToggleSwitch modeSwitch;
        PedalArt::BypassSwitch bypassSwitch;
        juce::Slider volumeKnob, impedanceKnob, pedalSlider;
        juce::Label pedalReadout;
        juce::TooltipWindow tooltips { this, 700 };

        // Attachments must be destroyed BEFORE the controls they point to.
        std::unique_ptr<SliderAttachment> pedalAttachment, volumeAttachment, impedanceAttachment, pedalSliderAttachment;
        std::unique_ptr<ButtonAttachment> yoyAttachment, bypassAttachment;
    };

    Panel panel;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GrowlWahAudioProcessorEditor)
};
