#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
    // --- VR1 taper -------------------------------------------------------------
    // The schematic notes say some units have a 100K linear pot and others a
    // 100K "reverse log".  Log-law (default) spreads the wah peak evenly in
    // octaves over the knob travel; Linear crams most of the sweep into the
    // last 20 % of the travel.
    enum class PotTaper { Linear, Log };
    constexpr PotTaper kPotTaper = PotTaper::Log;

    // Output trim: pink-noise-weighted gain of the real circuit, averaged over
    // the whole sweep and both modes, is +5.95 dB -> remove 6 dB so the plugin
    // is ~unity on average (the wah peak itself is still ~+14..+19 dB).
    constexpr double kOutputTrim = 0.5011872336272722;   // -6 dB

    constexpr int    kControlInterval = 16;     // samples between circuit updates
    constexpr double kKnobRampSec     = 0.025;
    constexpr double kYoyRampSec      = 0.040;
    constexpr double kVolumeRampSec   = 0.020;

    // Volume knob: -60 dB (= mute) .. +12 dB, 0 dB sits at ~79 % of the travel.
    constexpr float kVolumeMinDb = -60.0f;
    constexpr float kVolumeMaxDb = 12.0f;
}

//==============================================================================
GrowlWahAudioProcessor::GrowlWahAudioProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createParameterLayout())
{
    pedalParam = apvts.getRawParameterValue ("pedal");
    yoyParam   = apvts.getRawParameterValue ("yoy");
    volumeParam = apvts.getRawParameterValue ("volume");
}

juce::AudioProcessorValueTreeState::ParameterLayout
GrowlWahAudioProcessor::createParameterLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;

    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { "pedal", 1 },
        "Pedal",
        NormalisableRange<float> (0.0f, 1.0f, 0.0001f),
        0.5f,
        AudioParameterFloatAttributes().withStringFromValueFunction (
            [] (float v, int) { return String (roundToInt (v * 100.0f)) + " %"; })));

    layout.add (std::make_unique<AudioParameterBool> (
        ParameterID { "yoy", 1 },
        "Wow / Yoy",
        false,
        AudioParameterBoolAttributes().withStringFromValueFunction (
            [] (bool v, int) { return String (v ? "Yoy" : "Wow"); })));

    NormalisableRange<float> volumeRange (kVolumeMinDb, kVolumeMaxDb, 0.1f);
    volumeRange.setSkewForCentre (-18.0f);

    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { "volume", 1 },
        "Volume",
        volumeRange,
        0.0f,
        AudioParameterFloatAttributes().withStringFromValueFunction (
            [] (float v, int)
            {
                return v <= kVolumeMinDb ? String ("-inf dB") : String (v, 1) + " dB";
            })));

    return layout;
}

double GrowlWahAudioProcessor::volumeToGain (float dB) noexcept
{
    return (double) juce::Decibels::decibelsToGain (dB, kVolumeMinDb);   // <= min dB -> exactly 0
}

double GrowlWahAudioProcessor::knobToWiper (double knob) noexcept
{
    const double u = 1.0 - juce::jlimit (0.0, 1.0, knob);   // heel = wiper at the top (max feedback)
    return kPotTaper == PotTaper::Log ? u * u : u;
}

//==============================================================================
void GrowlWahAudioProcessor::prepareToPlay (double sampleRate, int)
{
    circuit.prepare (sampleRate);

    knobSmoothed.reset (sampleRate, kKnobRampSec);
    yoySmoothed.reset  (sampleRate, kYoyRampSec);
    volumeSmoothed.reset (sampleRate, kVolumeRampSec);
    knobSmoothed.setCurrentAndTargetValue (pedalParam->load());
    yoySmoothed.setCurrentAndTargetValue  (yoyParam->load() > 0.5f ? 1.0 : 0.0);
    volumeSmoothed.setCurrentAndTargetValue (volumeToGain (volumeParam->load()));

    circuit.setControls (knobToWiper (knobSmoothed.getTargetValue()), yoySmoothed.getTargetValue());
    controlCounter = 0;
}

bool GrowlWahAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& in  = layouts.getMainInputChannelSet();
    const auto& out = layouts.getMainOutputChannelSet();

    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;

    return in == out;
}

void GrowlWahAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numSamples = buffer.getNumSamples();
    const int numIn      = getTotalNumInputChannels();
    const int numOut     = getTotalNumOutputChannels();

    for (int ch = numIn; ch < numOut; ++ch)
        buffer.clear (ch, 0, numSamples);

    const int numCh = juce::jmin (numIn, buffer.getNumChannels(), bowwow::Circuit::kMaxChannels);

    knobSmoothed.setTargetValue (pedalParam->load());
    yoySmoothed.setTargetValue  (yoyParam->load() > 0.5f ? 1.0 : 0.0);
    volumeSmoothed.setTargetValue (volumeToGain (volumeParam->load()));

    float* data[bowwow::Circuit::kMaxChannels] = {};
    for (int ch = 0; ch < numCh; ++ch)
        data[ch] = buffer.getWritePointer (ch);

    for (int n = 0; n < numSamples; ++n)
    {
        const double knob = knobSmoothed.getNextValue();
        const double yoy  = yoySmoothed.getNextValue();
        const double vol  = volumeSmoothed.getNextValue() * kOutputTrim;

        if (++controlCounter >= kControlInterval)      // setControls() is a no-op if nothing changed
        {
            controlCounter = 0;
            circuit.setControls (knobToWiper (knob), yoy);
        }

        for (int ch = 0; ch < numCh; ++ch)
        {
            const double x = (double) data[ch][n];
            const double y = circuit.process (ch, std::isfinite (x) ? x : 0.0) * vol;

            if (std::isfinite (y))
            {
                data[ch][n] = (float) y;
            }
            else                                       // safety net: never let a NaN latch
            {
                circuit.reset();
                data[ch][n] = 0.0f;
            }
        }
    }
}

//==============================================================================
juce::AudioProcessorEditor* GrowlWahAudioProcessor::createEditor()
{
    return new GrowlWahAudioProcessorEditor (*this);
}

//==============================================================================
void GrowlWahAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void GrowlWahAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

//==============================================================================
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new GrowlWahAudioProcessor();
}
