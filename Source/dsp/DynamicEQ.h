#pragma once

#include "BandProcessor.h"
#include "LinearPhaseEngine.h"

#include <juce_audio_basics/juce_audio_basics.h>

#include <array>

class DynamicEQ
{
public:
    DynamicEQ();

    void prepare (double sampleRate, int maximumBlockSize);
    void reset();

    void setBandSettings (int band, const BandSettings& settings);
    BandSettings getBandSettings (int band) const;

    void process (juce::AudioBuffer<float>& buffer, bool linearPhase);

    int getLatencySamples (bool linearPhase) const noexcept;
    float getBandDynamicGain (int band) const noexcept;
    float getBandGainReduction (int band) const noexcept;

private:
    void convertToMidSide (const juce::AudioBuffer<float>& source, int numSamples);
    void convertFromMidSide (juce::AudioBuffer<float>& destination, int numSamples) const;

    void processMinimumPhase (int numSamples) noexcept;
    void processLinearPhase (int numSamples) noexcept;

    std::array<BandProcessor, kNumBands> bands;
    LinearPhaseEngine linearPhase;
    juce::AudioBuffer<float> midSideBuffer;

    std::array<float, LinearPhaseEngine::hopSize> linearInputMid {};
    std::array<float, LinearPhaseEngine::hopSize> linearInputSide {};
    std::array<float, LinearPhaseEngine::hopSize> linearOutputMid {};
    std::array<float, LinearPhaseEngine::hopSize> linearOutputSide {};

    int linearInputCount = 0;
    int linearOutputPosition = LinearPhaseEngine::hopSize;
    double currentSampleRate = 44100.0;
};
