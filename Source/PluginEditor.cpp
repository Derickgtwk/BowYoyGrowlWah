#include "PluginEditor.h"

GrowlWahAudioProcessorEditor::GrowlWahAudioProcessorEditor (GrowlWahAudioProcessor& p)
    : AudioProcessorEditor (&p)
{
    auto setupKnob = [this] (juce::Slider& knob, juce::Label& label, const juce::String& name, double resetValue)
    {
        knob.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        knob.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 90, 22);
        knob.setDoubleClickReturnValue (true, resetValue);   // double-click = default value
        addAndMakeVisible (knob);

        label.setText (name, juce::dontSendNotification);
        label.setJustificationType (juce::Justification::centred);
        addAndMakeVisible (label);
    };

    setupKnob (pedalKnob,  pedalLabel,  "Pedal",  0.5);
    setupKnob (volumeKnob, volumeLabel, "Volume", 0.0);

    yoyButton.setClickingTogglesState (true);
    yoyButton.setColour (juce::TextButton::buttonOnColourId, juce::Colours::orange);
    yoyButton.setColour (juce::TextButton::textColourOnId,   juce::Colours::black);
    addAndMakeVisible (yoyButton);

    auto& state = p.getState();
    pedalAttachment  = std::make_unique<SliderAttachment> (state, "pedal",  pedalKnob);
    volumeAttachment = std::make_unique<SliderAttachment> (state, "volume", volumeKnob);
    yoyAttachment    = std::make_unique<ButtonAttachment> (state, "yoy",    yoyButton);

    setSize (340, 320);
}

void GrowlWahAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (getLookAndFeel().findColour (juce::ResizableWindow::backgroundColourId));

    g.setColour (juce::Colours::white);
    g.setFont (20.0f);
    g.drawText ("Bow-Yoy Growl-Wah", getLocalBounds().withHeight (48), juce::Justification::centred);
}

void GrowlWahAudioProcessorEditor::layoutKnob (juce::Rectangle<int> area, juce::Label& label, juce::Slider& knob)
{
    label.setBounds (area.removeFromTop (22));
    knob.setBounds (area);
}

void GrowlWahAudioProcessorEditor::resized()
{
    auto area = getLocalBounds().reduced (16);
    area.removeFromTop (36);                                   // title

    yoyButton.setBounds (area.removeFromBottom (48).reduced (40, 4));
    area.removeFromBottom (8);

    auto left = area.removeFromLeft (area.getWidth() / 2);
    layoutKnob (left, pedalLabel,  pedalKnob);
    layoutKnob (area, volumeLabel, volumeKnob);
}
