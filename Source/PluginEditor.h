#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"

//==============================================================================
//  Minimal editor: two rotary knobs (Pedal, Volume) and one button (Yoy Yoy).
//  Default JUCE look-and-feel, no artwork.  All controls are bound to the
//  processor's parameters, so host automation and the host's own generic
//  parameter list keep working.
//==============================================================================
class GrowlWahAudioProcessorEditor final : public juce::AudioProcessorEditor
{
public:
    explicit GrowlWahAudioProcessorEditor (GrowlWahAudioProcessor&);
    ~GrowlWahAudioProcessorEditor() override = default;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;

    static void layoutKnob (juce::Rectangle<int> area, juce::Label& label, juce::Slider& knob);

    juce::Slider pedalKnob, volumeKnob;
    juce::Label  pedalLabel, volumeLabel;
    juce::TextButton yoyButton { "YOY YOY" };     // lit = Yoy, dark = Wow

    // Attachments must be destroyed BEFORE the controls they point to
    // (members are destroyed in reverse order, so keep them last).
    std::unique_ptr<SliderAttachment> pedalAttachment, volumeAttachment;
    std::unique_ptr<ButtonAttachment> yoyAttachment;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GrowlWahAudioProcessorEditor)
};
