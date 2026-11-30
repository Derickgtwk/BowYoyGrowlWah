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

    // --- what is plugged into the input ---------------------------------------------
    // Guitar open-circuit voltage behind a series resistance and the pickup inductance.  The pedal's input
    // impedance is only ~17 kohm, so a passive pickup is loaded: the higher its inductance, the more treble
    // it loses.  trimDb brings the pink-noise-weighted average gain of the whole sweep (both modes) of each
    // source to 0 dB, so changing the selector changes tone, not loudness (Reference/circuit.py).
    struct SourcePreset { const char* name; double rOhm; double lHenry; double trimDb; };
    constexpr std::array<SourcePreset, 4> kSources {{
        { "Line / DI",      500.0,   1.0e-4, -7.05 },     // buffered / DI: the pedal is not loading anything
        { "Single-coil",   6000.0,   2.4,    -4.22 },     // Strat-type: ~6 k DCR, ~2.4 H
        { "Humbucker",     8000.0,   4.5,    -2.74 },     // PAF-type:   ~8 k DCR, ~4.5 H
        { "Hot humbucker", 14000.0,  8.0,    -0.07 }      // high-output: ~14 k DCR, ~8 H
    }};

    struct SourceValues { double r, l, gain; };
    SourceValues sourceAt (double index) noexcept     // log-interpolates R and L, linear in dB for the trim
    {
        const double i = juce::jlimit (0.0, (double) (kSources.size() - 1), index);
        const auto lo = (size_t) i;
        const auto hi = std::min (lo + 1, kSources.size() - 1);
        const double f = i - (double) lo;
        const auto& a = kSources[lo];
        const auto& b = kSources[hi];
        return { std::exp (std::log (a.rOhm) + f * (std::log (b.rOhm) - std::log (a.rOhm))),
                 std::exp (std::log (a.lHenry) + f * (std::log (b.lHenry) - std::log (a.lHenry))),
                 std::pow (10.0, (a.trimDb + f * (b.trimDb - a.trimDb)) / 20.0) };
    }

    constexpr int    kControlInterval = 16;     // samples between circuit updates
    constexpr double kKnobRampSec     = 0.025;
    constexpr double kYoyRampSec      = 0.040;
    constexpr double kVolumeRampSec   = 0.020;
    constexpr double kSourceRampSec   = 0.060;
    constexpr double kBypassRampSec   = 0.015;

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
    pedalParam     = apvts.getRawParameterValue ("pedal");
    yoyParam       = apvts.getRawParameterValue ("yoy");
    volumeParam    = apvts.getRawParameterValue ("volume");
    impedanceParam = apvts.getRawParameterValue ("impedance");
    bypassRaw      = apvts.getRawParameterValue ("bypass");
    bypassParam    = dynamic_cast<juce::AudioParameterBool*> (apvts.getParameter ("bypass"));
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

    StringArray sourceNames;
    for (const auto& s : kSources)
        sourceNames.add (s.name);

    layout.add (std::make_unique<AudioParameterChoice> (
        ParameterID { "impedance", 1 },
        "Impedance",
        sourceNames,
        0));

    layout.add (std::make_unique<AudioParameterBool> (
        ParameterID { "bypass", 1 },
        "Bypass",
        false));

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
    wasIdenticalLR = false;

    knobSmoothed.reset   (sampleRate, kKnobRampSec);
    yoySmoothed.reset    (sampleRate, kYoyRampSec);
    volumeSmoothed.reset (sampleRate, kVolumeRampSec);
    sourceSmoothed.reset (sampleRate, kSourceRampSec);
    wetSmoothed.reset    (sampleRate, kBypassRampSec);

    knobSmoothed.setCurrentAndTargetValue   (pedalParam->load());
    yoySmoothed.setCurrentAndTargetValue    (yoyParam->load() > 0.5f ? 1.0 : 0.0);
    volumeSmoothed.setCurrentAndTargetValue (volumeToGain (volumeParam->load()));
    sourceSmoothed.setCurrentAndTargetValue (impedanceParam->load());
    wetSmoothed.setCurrentAndTargetValue    (bypassRaw->load() > 0.5f ? 0.0 : 1.0);

    const auto s = sourceAt (sourceSmoothed.getTargetValue());
    sourceTrimGain = s.gain;
    circuit.setControls (knobToWiper (knobSmoothed.getTargetValue()), yoySmoothed.getTargetValue(), s.r, s.l);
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

    knobSmoothed.setTargetValue   (pedalParam->load());
    yoySmoothed.setTargetValue    (yoyParam->load() > 0.5f ? 1.0 : 0.0);
    volumeSmoothed.setTargetValue (volumeToGain (volumeParam->load()));
    sourceSmoothed.setTargetValue (impedanceParam->load());
    wetSmoothed.setTargetValue    (bypassRaw->load() > 0.5f ? 0.0 : 1.0);

    float* data[bowwow::Circuit::kMaxChannels] = {};
    for (int ch = 0; ch < numCh; ++ch)
        data[ch] = buffer.getWritePointer (ch);

    // A mono guitar on a stereo track gives identical L and R: run the circuit once and copy.
    // (When they stop being identical, channel 1 inherits channel 0's state so nothing jumps.)
    bool identicalLR = numCh == 2 && std::equal (data[0], data[0] + numSamples, data[1]);
    if (wasIdenticalLR && ! identicalLR && numCh == 2)
        circuit.copyChannelState (0, 1);
    wasIdenticalLR = identicalLR;
    const int numProcessed = identicalLR ? 1 : numCh;

    for (int n = 0; n < numSamples; ++n)
    {
        const double knob = knobSmoothed.getNextValue();
        const double yoy  = yoySmoothed.getNextValue();
        const double vol  = volumeSmoothed.getNextValue();
        const double src  = sourceSmoothed.getNextValue();
        const double wet  = wetSmoothed.getNextValue();

        if (++controlCounter >= kControlInterval)      // setControls() is a no-op if nothing changed
        {
            controlCounter = 0;
            const auto s = sourceAt (src);
            sourceTrimGain = s.gain;
            circuit.setControls (knobToWiper (knob), yoy, s.r, s.l);
        }

        const double gain = vol * sourceTrimGain;

        for (int ch = 0; ch < numProcessed; ++ch)
        {
            const double x = (double) data[ch][n];
            const double w = circuit.process (ch, std::isfinite (x) ? x : 0.0) * gain;
            const double y = wet * w + (1.0 - wet) * x;      // bypass: crossfade to the untouched input

            data[ch][n] = std::isfinite (y) ? (float) y : 0.0f;
        }

        if (identicalLR)
            data[1][n] = data[0][n];
    }
}

//==============================================================================
juce::AudioProcessorEditor* GrowlWahAudioProcessor::createEditor()
{
    return new GrowlWahAudioProcessorEditor (*this);
}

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
