#pragma once

#include "BandSettings.h"
#include "EnvelopeFollower.h"

#include <juce_audio_basics/juce_audio_basics.h>

class BandProcessor
{
public:
    void prepare (double sampleRate, int maximumBlockSize);
    void reset();

    void setSettings (const BandSettings& newSettings);
    const BandSettings& getSettings() const noexcept { return settings; }

    void process (float* mid, float* side, int numSamples) noexcept;

    // Used by the linear-phase engine, which works on fixed-size hops.
    void updateDetectorsForHop (const float* mid, const float* side, int numSamples) noexcept;

    float getDynamicGainDb (int channel) const noexcept;
    float getMaximumGainReductionDb() const noexcept;

    BiquadCoefficients getCoefficientsForResponse (int channel, float dynamicGainDb) const noexcept;

private:
    static constexpr int controlRate = 16;

    void updateCoefficients() noexcept;
    void updateDetectorCoefficients() noexcept;
    float getDetectionValue (int channel) const noexcept;
    float getAmountAboveThreshold (float levelDb) const noexcept;
    bool includesMid() const noexcept;
    bool includesSide() const noexcept;
    void resetFilterStates();

    BandSettings settings;
    double sampleRate = 44100.0;
    bool prepared = false;
    int controlCounter = 0;

    juce::SmoothedValue<float> frequencySmoothed;
    juce::SmoothedValue<float> gainSmoothed;
    juce::SmoothedValue<float> qSmoothed;

    BiquadCoefficients coefficientsMid;
    BiquadCoefficients coefficientsSide;
    BiquadCoefficients detectorCoefficients;

    BiquadState stateMid;
    BiquadState stateSide;
    BiquadState detectorMid;
    BiquadState detectorSide;

    EnvelopeFollower envelopeMid;
    EnvelopeFollower envelopeSide;

    float dynamicGainMidDb = 0.0f;
    float dynamicGainSideDb = 0.0f;
};
