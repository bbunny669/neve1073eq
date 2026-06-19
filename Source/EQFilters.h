#pragma once
#include <cmath>

static constexpr double kTwoPi = 6.283185307179586;

//==============================================================================
struct Biquad
{
    double b0 = 1.0, b1 = 0.0, b2 = 0.0;
    double a1 = 0.0, a2 = 0.0;
    double s1 = 0.0, s2 = 0.0;

    void reset() { s1 = s2 = 0.0; }

    inline double process(double x) noexcept
    {
        double y = b0 * x + s1;
        s1 = b1 * x - a1 * y + s2;
        s2 = b2 * x - a2 * y;
        return y;
    }

    void setLowShelf(double freqHz, double gainDb, double sampleRate)
    {
        double A    = std::pow(10.0, gainDb / 40.0);
        double w0   = kTwoPi * freqHz / sampleRate;
        double cosw = std::cos(w0);
        double sinw = std::sin(w0);
        double S    = 0.9;
        double alpha = (sinw / 2.0) * std::sqrt((A + 1.0 / A) * (1.0 / S - 1.0) + 2.0);
        double sqA  = std::sqrt(A);
        double a0   = (A+1) + (A-1)*cosw + 2*sqA*alpha;
        b0 = A * ((A+1) - (A-1)*cosw + 2*sqA*alpha) / a0;
        b1 = 2*A * ((A-1) - (A+1)*cosw)             / a0;
        b2 = A * ((A+1) - (A-1)*cosw - 2*sqA*alpha) / a0;
        a1 = -2 * ((A-1) + (A+1)*cosw)              / a0;
        a2 =      ((A+1) + (A-1)*cosw - 2*sqA*alpha)/ a0;
    }

    void setHighShelf(double freqHz, double gainDb, double sampleRate)
    {
        double A    = std::pow(10.0, gainDb / 40.0);
        double w0   = kTwoPi * freqHz / sampleRate;
        double cosw = std::cos(w0);
        double sinw = std::sin(w0);
        double S    = 0.9;
        double alpha = (sinw / 2.0) * std::sqrt((A + 1.0 / A) * (1.0 / S - 1.0) + 2.0);
        double sqA  = std::sqrt(A);
        double a0   = (A+1) - (A-1)*cosw + 2*sqA*alpha;
        b0 = A * ((A+1) + (A-1)*cosw + 2*sqA*alpha) / a0;
        b1 =-2*A * ((A-1) + (A+1)*cosw)             / a0;
        b2 = A * ((A+1) + (A-1)*cosw - 2*sqA*alpha) / a0;
        a1 =  2 * ((A-1) - (A+1)*cosw)              / a0;
        a2 =      ((A+1) - (A-1)*cosw - 2*sqA*alpha)/ a0;
    }

    void setPeaking(double freqHz, double gainDb, double sampleRate)
    {
        double Q0    = 0.7;
        double absG  = std::abs(gainDb);
        double Q     = Q0 + (absG / 18.0) * 0.9;
        double A     = std::pow(10.0, gainDb / 40.0);
        double w0    = kTwoPi * freqHz / sampleRate;
        double cosw  = std::cos(w0);
        double sinw  = std::sin(w0);
        double alpha = sinw / (2.0 * Q);
        double a0    = 1.0 + alpha / A;
        b0 = (1.0 + alpha * A) / a0;
        b1 = (-2.0 * cosw)     / a0;
        b2 = (1.0 - alpha * A) / a0;
        a1 = (-2.0 * cosw)     / a0;
        a2 = (1.0 - alpha / A) / a0;
    }

    void setHP1(double freqHz, double sampleRate)
    {
        double w0   = kTwoPi * freqHz / sampleRate;
        double K    = std::tan(w0 / 2.0);
        double norm = 1.0 / (1.0 + K);
        b0 = norm; b1 = -norm; b2 = 0.0;
        a1 = norm * (K - 1.0); a2 = 0.0;
    }

    void setHP2(double freqHz, double sampleRate)
    {
        double w0    = kTwoPi * freqHz / sampleRate;
        double cosw  = std::cos(w0);
        double sinw  = std::sin(w0);
        double Q     = 0.7071067811865476;
        double alpha = sinw / (2.0 * Q);
        double a0    = 1.0 + alpha;
        b0 =  (1.0 + cosw) / 2.0 / a0;
        b1 = -(1.0 + cosw)       / a0;
        b2 =  (1.0 + cosw) / 2.0 / a0;
        a1 = (-2.0 * cosw)       / a0;
        a2 = (1.0 - alpha)       / a0;
    }

    void setPassthrough()
    {
        b0 = 1.0; b1 = 0.0; b2 = 0.0;
        a1 = 0.0; a2 = 0.0;
    }
};

//==============================================================================
class Neve1073EQProcessor
{
public:
    int    hpfIndex  = -1;
    int    lfIndex   = -1;
    double lfGainDb  = 0.0;
    int    mfIndex   = -1;
    double mfGainDb  = 0.0;
    double hfGainDb  = 0.0;
    bool   eqEnabled = true;

    static constexpr int    kNumHPFreqs = 4;
    static constexpr int    kNumLFFreqs = 4;
    static constexpr int    kNumMFFreqs = 6;
    static constexpr double kHPFreqs[kNumHPFreqs] = { 50.0, 80.0, 160.0, 300.0 };
    static constexpr double kLFFreqs[kNumLFFreqs] = { 35.0, 60.0, 110.0, 220.0 };
    static constexpr double kMFFreqs[kNumMFFreqs] = { 360.0, 700.0, 1600.0, 3200.0, 4800.0, 7200.0 };
    static constexpr double kHFFreq               = 12000.0;

    // Public so EQDisplay can read coefficients for magnitude response
    Biquad hp1, hp2;
    Biquad lf, mf, hf;

    void prepare(double newSampleRate)
    {
        sampleRate = newSampleRate;
        resetStates();
        updateCoefficients();
    }

    void resetStates()
    {
        hp1.reset(); hp2.reset();
        lf.reset();  mf.reset(); hf.reset();
    }

    void updateCoefficients()
    {
        if (sampleRate <= 0.0) return;

        if (hpfIndex >= 0 && hpfIndex < kNumHPFreqs) {
            double f = kHPFreqs[hpfIndex];
            hp1.setHP1(f, sampleRate);
            hp2.setHP2(f, sampleRate);
        } else {
            hp1.setPassthrough();
            hp2.setPassthrough();
        }

        if (lfIndex >= 0 && lfIndex < kNumLFFreqs && std::abs(lfGainDb) > 0.01)
            lf.setLowShelf(kLFFreqs[lfIndex], lfGainDb, sampleRate);
        else
            lf.setPassthrough();

        if (mfIndex >= 0 && mfIndex < kNumMFFreqs && std::abs(mfGainDb) > 0.01)
            mf.setPeaking(kMFFreqs[mfIndex], mfGainDb, sampleRate);
        else
            mf.setPassthrough();

        if (std::abs(hfGainDb) > 0.01)
            hf.setHighShelf(kHFFreq, hfGainDb, sampleRate);
        else
            hf.setPassthrough();
    }

    inline double processSample(double x) noexcept
    {
        if (!eqEnabled) return x;
        x = hp1.process(x);
        x = hp2.process(x);
        x = lf.process(x);
        x = mf.process(x);
        x = hf.process(x);
        return x;
    }

    void processBlock(float* data, int numSamples) noexcept
    {
        for (int i = 0; i < numSamples; ++i)
            data[i] = (float)processSample((double)data[i]);
    }

private:
    double sampleRate = 44100.0;
};
