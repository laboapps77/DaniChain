#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>

#include <array>

class SpectrumAnalyzer
{
public:
    static constexpr int fftOrder = 11;
    static constexpr int fftSize = 1 << fftOrder;
    static constexpr int numBins = fftSize / 2;

    SpectrumAnalyzer();

    void prepare (double sampleRate);
    void reset();

    void pushBlock (const juce::AudioBuffer<float>& buffer);
    void getMagnitudes (float* destination, int destinationSize) const;

private:
    void analyse();

    mutable juce::SpinLock lock;
    juce::dsp::FFT fft { fftOrder };
    juce::dsp::WindowingFunction<float> window { fftSize,
                                                 juce::dsp::WindowingFunction<float>::hann,
                                                 true };

    std::array<float, fftSize> fifo {};
    std::array<float, 2 * fftSize> fftData {};
    std::array<float, numBins> smoothedDb {};

    double currentSampleRate = 44100.0;
    int fifoWritePosition = 0;
};
