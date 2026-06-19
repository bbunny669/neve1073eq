#include "PluginProcessor.h"
#include "PluginEditor.h"

juce::AudioProcessorValueTreeState::ParameterLayout
Neve1073EQAudioProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        ParamID::inputGain, "Input Gain",
        juce::NormalisableRange<float>(-20.0f, 20.0f, 0.1f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel("dB")));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        ParamID::outputGain, "Output Gain",
        juce::NormalisableRange<float>(-20.0f, 20.0f, 0.1f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel("dB")));

    params.push_back(std::make_unique<juce::AudioParameterBool>(
        ParamID::phaseInvert, "Phase Invert", false));

    juce::StringArray hpfChoices { "Off", "50 Hz", "80 Hz", "160 Hz", "300 Hz" };
    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        ParamID::hpfIndex, "HPF", hpfChoices, 0));

    juce::StringArray lfChoices { "Off", "35 Hz", "60 Hz", "110 Hz", "220 Hz" };
    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        ParamID::lfIndex, "LF Freq", lfChoices, 0));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        ParamID::lfGain, "LF Gain",
        juce::NormalisableRange<float>(-16.0f, 16.0f, 0.1f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel("dB")));

    juce::StringArray mfChoices { "Off", "360 Hz", "700 Hz", "1.6 kHz", "3.2 kHz", "4.8 kHz", "7.2 kHz" };
    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        ParamID::mfIndex, "MF Freq", mfChoices, 0));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        ParamID::mfGain, "MF Gain",
        juce::NormalisableRange<float>(-18.0f, 18.0f, 0.1f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel("dB")));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        ParamID::hfGain, "HF Gain",
        juce::NormalisableRange<float>(-16.0f, 16.0f, 0.1f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel("dB")));

    params.push_back(std::make_unique<juce::AudioParameterBool>(
        ParamID::eqEnabled, "EQ In", true));

    return { params.begin(), params.end() };
}

Neve1073EQAudioProcessor::Neve1073EQAudioProcessor()
    : AudioProcessor(BusesProperties()
                         .withInput ("Input",  juce::AudioChannelSet::stereo(), true)
                         .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "Parameters", createParameterLayout())
{}

Neve1073EQAudioProcessor::~Neve1073EQAudioProcessor() {}

void Neve1073EQAudioProcessor::prepareToPlay(double sampleRate, int)
{
    for (auto& p : eqProcs)
        p.prepare(sampleRate);
}

void Neve1073EQAudioProcessor::releaseResources() {}

void Neve1073EQAudioProcessor::syncParamsToProcessor()
{
    int hpfChoice = (int)*apvts.getRawParameterValue(ParamID::hpfIndex);
    int lfChoice  = (int)*apvts.getRawParameterValue(ParamID::lfIndex);
    int mfChoice  = (int)*apvts.getRawParameterValue(ParamID::mfIndex);

    for (auto& p : eqProcs) {
        p.hpfIndex  = hpfChoice - 1;
        p.lfIndex   = lfChoice  - 1;
        p.mfIndex   = mfChoice  - 1;
        p.lfGainDb  = (double)*apvts.getRawParameterValue(ParamID::lfGain);
        p.mfGainDb  = (double)*apvts.getRawParameterValue(ParamID::mfGain);
        p.hfGainDb  = (double)*apvts.getRawParameterValue(ParamID::hfGain);
        p.eqEnabled = (bool)  *apvts.getRawParameterValue(ParamID::eqEnabled);
        p.updateCoefficients();
    }
}

void Neve1073EQAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer,
                                             juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    syncParamsToProcessor();

    // Input gain
    float inGainLinear  = std::pow(10.0f, *apvts.getRawParameterValue(ParamID::inputGain)  / 20.0f);
    float outGainLinear = std::pow(10.0f, *apvts.getRawParameterValue(ParamID::outputGain) / 20.0f);
    bool  phaseFlip     = (bool)*apvts.getRawParameterValue(ParamID::phaseInvert);

    int numCh = juce::jmin(buffer.getNumChannels(), (int)eqProcs.size());
    int numSamples = buffer.getNumSamples();

    for (int ch = 0; ch < numCh; ++ch) {
        float* data = buffer.getWritePointer(ch);
        // Input gain
        for (int i = 0; i < numSamples; ++i)
            data[i] *= inGainLinear;
        // EQ
        eqProcs[ch].processBlock(data, numSamples);
        // Output gain + phase
        float sign = phaseFlip ? -1.0f : 1.0f;
        for (int i = 0; i < numSamples; ++i)
            data[i] *= outGainLinear * sign;
    }

    // Push to spectrum analyser (if editor exists)
    if (auto* ed = dynamic_cast<Neve1073EQAudioProcessorEditor*>(getActiveEditor()))
        ed->spectrumAnalyser.pushBuffer(buffer);

    // Peak metering
    auto measurePeak = [](const float* data, int n) {
        float peak = 0.f;
        for (int i = 0; i < n; ++i) peak = std::max(peak, std::abs(data[i]));
        return peak;
    };
    if (numCh >= 1) peakL = peakL * 0.85f + measurePeak(buffer.getReadPointer(0), numSamples) * 0.15f;
    if (numCh >= 2) peakR = peakR * 0.85f + measurePeak(buffer.getReadPointer(1), numSamples) * 0.15f;
    else            peakR = peakL.load();

    if (buffer.getNumChannels() == 2 && numCh == 1)
        buffer.copyFrom(1, 0, buffer, 0, 0, numSamples);
}

void Neve1073EQAudioProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    copyXmlToBinary(*xml, destData);
}

void Neve1073EQAudioProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xmlState(getXmlFromBinary(data, sizeInBytes));
    if (xmlState && xmlState->hasTagName(apvts.state.getType()))
        apvts.replaceState(juce::ValueTree::fromXml(*xmlState));
}

juce::AudioProcessorEditor* Neve1073EQAudioProcessor::createEditor()
{
    return new Neve1073EQAudioProcessorEditor(*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new Neve1073EQAudioProcessor();
}
