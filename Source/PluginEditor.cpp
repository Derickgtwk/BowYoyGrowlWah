#include "PluginEditor.h"

GrowlWahAudioProcessorEditor::GrowlWahAudioProcessorEditor (GrowlWahAudioProcessor& p)
    : AudioProcessorEditor (&p)
{
    auto setupKnob = [this] (juce::Slider& knob, juce::Label& label, const juce::String& name, double resetValue)
    {
        knob.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        knob.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 120, 22);
        knob.setDoubleClickReturnValue (true, resetValue);   // double-click = default value
        addAndMakeVisible (knob);

        label.setText (name, juce::dontSendNotification);
        label.setJustificationType (juce::Justification::centred);
        addAndMakeVisible (label);
    };

    setupKnob (pedalKnob,     pedalLabel,     "Pedal",     0.5);
    setupKnob (volumeKnob,    volumeLabel,    "Volume",    0.0);
    setupKnob (impedanceKnob, impedanceLabel, "Impedance", 0.0);

    yoyButton.setClickingTogglesState (true);
    yoyButton.setColour (juce::TextButton::buttonOnColourId, juce::Colours::orange);
    yoyButton.setColour (juce::TextButton::textColourOnId,   juce::Colours::black);
    addAndMakeVisible (yoyButton);

    bypassButton.setClickingTogglesState (true);
    bypassButton.setColour (juce::TextButton::buttonOnColourId, juce::Colours::indianred);
    bypassButton.setColour (juce::TextButton::textColourOnId,   juce::Colours::black);
    addAndMakeVisible (bypassButton);

    auto& state = p.getState();
    pedalAttachment     = std::make_unique<SliderAttachment> (state, "pedal",     pedalKnob);
    volumeAttachment    = std::make_unique<SliderAttachment> (state, "volume",    volumeKnob);
    impedanceAttachment = std::make_unique<SliderAttachment> (state, "impedance", impedanceKnob);
    yoyAttachment       = std::make_unique<ButtonAttachment> (state, "yoy",       yoyButton);
    bypassAttachment    = std::make_unique<ButtonAttachment> (state, "bypass",    bypassButton);

    setSize (500, 340);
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

    auto buttons = area.removeFromBottom (48);
    yoyButton.setBounds    (buttons.removeFromLeft (buttons.getWidth() / 2).reduced (20, 4));
    bypassButton.setBounds (buttons.reduced (20, 4));
    area.removeFromBottom (8);

    const int w = area.getWidth() / 3;
    layoutKnob (area.removeFromLeft (w), pedalLabel,  pedalKnob);
    layoutKnob (area.removeFromLeft (w), volumeLabel, volumeKnob);
    layoutKnob (area,                    impedanceLabel, impedanceKnob);
}
