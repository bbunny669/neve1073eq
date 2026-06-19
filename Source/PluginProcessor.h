#pragma once
#include <JuceHeader.h>
#include "EQFilters.h"

namespace ParamID {
    static const juce::String inputGain   = "input_gain";
    static const juce::String outputGain  = "output_gain";
    static const juce::String phaseInvert = "phase_invert";
    static const juce::String hpfIndex   = "hpf_index";
    static const juce::String lfIndex    = "lf_index";
    static const juce::String lfGain     = "lf_gain";
    static const juce::String mfIndex    = "mf_index";
    static const juce::String mfGain     = "mf_gain";
    static const juce::String hfGain     = "hf_gain";
    static const juce::String eqEnabled  = "eq_enabled";
}

class Neve1073EQAudioProcessor : public juce::AudioProcessor
{
public:
    Neve1073EQAudioProcessor();
    ~Neve1073EQAudioProcessor() override;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override  { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int  getNumPrograms() override    { return 1; }
    int  getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;

    juce::AudioProcessorValueTreeState apvts;
    std::array<Neve1073EQProcessor, 2> eqProcs;

public:
    // Peak meters (atomic, read by VU display)
    std::atomic<float> peakL { 0.f }, peakR { 0.f };

private:
    juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
    void syncParamsToProcessor();
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(Neve1073EQAudioProcessor)
};
