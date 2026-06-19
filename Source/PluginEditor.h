#pragma once
#include <JuceHeader.h>
#include "PluginProcessor.h"

//==============================================================================
namespace NP {
    static const juce::Colour bg0    { 0xff111820 };
    static const juce::Colour bg1    { 0xff16202c };
    static const juce::Colour bg2    { 0xff1c2a38 };
    static const juce::Colour bg3    { 0xff243040 };
    static const juce::Colour border { 0xff253545 };
    static const juce::Colour accent { 0xffc0392b };
    static const juce::Colour accentH{ 0xffe74c3c };
    static const juce::Colour blue   { 0xff5dade2 };
    static const juce::Colour text0  { 0xffe8eef4 };
    static const juce::Colour text1  { 0xff8aacbe };
    static const juce::Colour text2  { 0xff4a6880 };
    static const juce::Colour eqBg   { 0xff0d1620 };
    static const juce::Colour eqGrid { 0xff192638 };
}

//==============================================================================
class NeveLAF : public juce::LookAndFeel_V4
{
public:
    NeveLAF();
    void drawRotarySlider(juce::Graphics&, int x, int y, int w, int h,
                          float pos, float startA, float endA, juce::Slider&) override;
    void drawPopupMenuBackground(juce::Graphics&, int w, int h) override;
    void drawPopupMenuItem(juce::Graphics&, const juce::Rectangle<int>&,
                           bool, bool, bool, bool, bool,
                           const juce::String&, const juce::String&,
                           const juce::Drawable*, const juce::Colour*) override;
    void drawToggleButton(juce::Graphics&, juce::ToggleButton&, bool, bool) override {}
    void drawTickBox(juce::Graphics&, juce::Component&,
                     float, float, float, float, bool, bool, bool, bool) override {}
    juce::Font getPopupMenuFont() override { return juce::Font(juce::FontOptions(12.f)); }
};

//==============================================================================
class SpectrumAnalyser : public juce::Component, private juce::Timer
{
public:
    SpectrumAnalyser();
    void pushBuffer(const juce::AudioBuffer<float>& buf);
    void paint(juce::Graphics&) override;
    void timerCallback() override { repaint(); }
private:
    static constexpr int kOrder = 11;
    static constexpr int kSize  = 1 << kOrder;
    juce::dsp::FFT fft { kOrder };
    juce::dsp::WindowingFunction<float> window {
        (size_t)kSize, juce::dsp::WindowingFunction<float>::hann };
    std::array<float, kSize*2> fftBuf {};
    std::array<float, kSize/2> scope {}, smooth {};
    std::array<float, kSize>   fifo {};
    int fifoIdx = 0;
    bool ready = false;
    void runFFT();
    float binToX(int bin, int W) const;
};

//==============================================================================
class EQDisplay : public juce::Component, private juce::Timer
{
public:
    EQDisplay(Neve1073EQAudioProcessor& p, SpectrumAnalyser& sa);
    ~EQDisplay() override { stopTimer(); }
    void paint(juce::Graphics&) override;
    void timerCallback() override { repaint(); }
private:
    Neve1073EQAudioProcessor& proc;
    SpectrumAnalyser& analyser;
    float getDB(double f) const;
    float fx(double f) const;
    float fy(float db) const;
    static constexpr double Fmin=18.0, Fmax=22000.0;
    static constexpr float  Dmin=-20.f, Dmax=20.f;
};

//==============================================================================
class VUMeter : public juce::Component, private juce::Timer
{
public:
    VUMeter(Neve1073EQAudioProcessor& p);
    ~VUMeter() override { stopTimer(); }
    void paint(juce::Graphics&) override;
    void timerCallback() override { repaint(); }
private:
    Neve1073EQAudioProcessor& proc;
};

//==============================================================================
class VeloKnob : public juce::Component, private juce::Timer
{
public:
    juce::Slider knob;
    juce::Label  valLbl, nameLbl;
    float vel = 0.f;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attach;

    VeloKnob(const juce::String& name,
             juce::AudioProcessorValueTreeState& apvts,
             const juce::String& pid, NeveLAF& laf);
    void resized() override;
    void paint(juce::Graphics&) override;
    void timerCallback() override;
    void mouseDown(const juce::MouseEvent&) override {}
private:
    float lastVal=0.f; int lastMs=0;
};

//==============================================================================
class FreqCycler : public juce::Component
{
public:
    juce::StringArray labels;
    int index = 0;
    std::function<void(int)> onChange;
    FreqCycler(const juce::StringArray& ls, int start=0);
    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override;
};

//==============================================================================
// Pure LED button — no text, no checkmark, just colour
class LEDButton : public juce::Component
{
public:
    bool state = false;
    juce::Label label;
    std::function<void(bool)> onToggle;

    LEDButton(const juce::String& name);
    void paint(juce::Graphics&) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent&) override;

    // For APVTS attachment we need a ToggleButton internally
    juce::ToggleButton hidden;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> attach;
    void connectToAPVTS(juce::AudioProcessorValueTreeState& apvts, const juce::String& pid);
};

//==============================================================================
class Neve1073EQAudioProcessorEditor : public juce::AudioProcessorEditor
{
public:
    explicit Neve1073EQAudioProcessorEditor(Neve1073EQAudioProcessor&);
    ~Neve1073EQAudioProcessorEditor() override;
    void paint(juce::Graphics&) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent&) override;

    SpectrumAnalyser spectrumAnalyser;

private:
    Neve1073EQAudioProcessor& proc;
    NeveLAF laf;

    EQDisplay eqDisplay;
    VUMeter   vuMeter;

    VeloKnob gainKnob;
    LEDButton phaseBtn, eqInBtn;

    FreqCycler hpfCycler, lfCycler, mfCycler;
    VeloKnob   hpfKnob, lfGain, mfGain, hfGain, outGain;

    juce::ComboBox hpfBox, lfBox, mfBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> hpfA, lfA, mfA;

    float uiScale = 1.0f;
    static constexpr int kW=680, kH=356;
    void applyScale(float s);
    void showScaleMenu();

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(Neve1073EQAudioProcessorEditor)
};
