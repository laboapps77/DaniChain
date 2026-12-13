#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_core/juce_core.h>

#include <array>

enum class AnalogColorType
{
    tape = 0,
    tube,
    transformer
};

static constexpr int kNumAnalogColorTypes = 3;

inline juce::StringArray getAnalogColorTypeNames()
{
    return { "Tape", "Tube", "Transformer" };
}

// A small, optional saturation stage that adds analogue-style colour after the
// compressor. amount is 0..1; at 0 the stage is bit-transparent.
class AnalogColor
{
public:
    void prepare (double sampleRate);
    void reset();

    void process (juce::AudioBuffer<float>& buffer, AnalogColorType type, float amount);

private:
    double sampleRate = 44100.0;
    float tapeCoefficient = 0.0f;
    float transformerCoefficient = 0.0f;
    float dcCoefficient = 0.0f;

    std::array<float, 2> tapeLow {};
    std::array<float, 2> transformerLow {};
    std::array<float, 2> dcX {};
    std::array<float, 2> dcY {};
};
