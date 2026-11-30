#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "BowWowCircuit.h"

//==============================================================================
//  Bow-Yoy Growl-Wah  (emulation of the Schaller Bow-Wow Yoy-Yoy)
//  Parameters (all also exposed to the host for automation):
//      "Pedal"      knob     0 % = heel (low peak) ... 100 % = toe (high peak)
//      "Wow / Yoy"  button   off = WOW, on = YOY YOY
//      "Volume"     knob     -inf .. +12 dB (0 dB = default), applied after the circuit
//      "Impedance"  stepped  what is plugged in: Line/DI, Single-coil, Humbucker, Hot humbucker
//      "Bypass"     button   crossfaded; also the host's native bypass
//==============================================================================
class GrowlWahAudioProcessor final : public juce::AudioProcessor
{
public:
    GrowlWahAudioProcessor();
    ~GrowlWahAudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;

    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;

    juce::AudioProcessorParameter* getBypassParameter() const override { return bypassParam; }

    // ---- minimal editor: 3 knobs + 2 buttons (see PluginEditor.h) ---------------
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override                     { return true; }

    juce::AudioProcessorValueTreeState& getState() noexcept { return apvts; }

    const juce::String getName() const override         { return "Bow-Yoy Growl-Wah"; }
    bool acceptsMidi() const override                   { return false; }
    bool producesMidi() const override                  { return false; }
    bool isMidiEffect() const override                  { return false; }
    double getTailLengthSeconds() const override        { return 0.3; }

    int getNumPrograms() override                       { return 1; }
    int getCurrentProgram() override                    { return 0; }
    void setCurrentProgram (int) override               {}
    const juce::String getProgramName (int) override    { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    // knob (0 = heel .. 1 = toe)  ->  VR1 wiper position measured from the ground end
    static double knobToWiper (double knob) noexcept;

    // Volume knob (dB) -> linear gain; anything at/below the minimum is true silence
    static double volumeToGain (float dB) noexcept;

    juce::AudioProcessorValueTreeState apvts;
    std::atomic<float>* pedalParam     = nullptr;
    std::atomic<float>* yoyParam       = nullptr;
    std::atomic<float>* volumeParam    = nullptr;
    std::atomic<float>* impedanceParam = nullptr;
    std::atomic<float>* bypassRaw      = nullptr;
    juce::AudioParameterBool* bypassParam = nullptr;

    bowwow::Circuit circuit;

    juce::SmoothedValue<double, juce::ValueSmoothingTypes::Linear> knobSmoothed, yoySmoothed, volumeSmoothed,
                                                                   sourceSmoothed, wetSmoothed;
    int controlCounter = 0;
    double sourceTrimGain = 1.0;

    bool wasIdenticalLR = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GrowlWahAudioProcessor)
};
