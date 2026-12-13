#include "AnalogColor.h"

#include <algorithm>
#include <cmath>

namespace
{
constexpr float twoPi = 6.28318530718f;

float onePoleCoefficient (float frequency, double sampleRate) noexcept
{
    if (sampleRate <= 0.0)
        return 0.0f;

    return std::exp (-twoPi * frequency / (float) sampleRate);
}
}

void AnalogColor::prepare (double newSampleRate)
{
    sampleRate = newSampleRate > 0.0 ? newSampleRate : 44100.0;

    tapeCoefficient = onePoleCoefficient (11000.0f, sampleRate);
    transformerCoefficient = onePoleCoefficient (240.0f, sampleRate);
    dcCoefficient = onePoleCoefficient (20.0f, sampleRate);

    reset();
}

void AnalogColor::reset()
{
    tapeLow.fill (0.0f);
    transformerLow.fill (0.0f);
    dcX.fill (0.0f);
    dcY.fill (0.0f);
}

void AnalogColor::process (juce::AudioBuffer<float>& buffer, AnalogColorType type, float amount)
{
    const auto numSamples = buffer.getNumSamples();
    const auto numChannels = juce::jmin (2, buffer.getNumChannels());
    const auto colour = juce::jlimit (0.0f, 1.0f, amount);

    if (numSamples <= 0 || numChannels <= 0 || colour <= 0.0001f)
        return;

    const auto drive = 1.0f + 3.0f * colour;
    const auto blend = 0.7f * colour;

    for (int channel = 0; channel < numChannels; ++channel)
    {
        auto* data = buffer.getWritePointer (channel);

        for (int i = 0; i < numSamples; ++i)
        {
            const auto input = data[i];
            float shaped = 0.0f;

            if (type == AnalogColorType::tube)
            {
                const auto bias = 0.12f * colour;
                shaped = (std::tanh (drive * (input + bias)) - std::tanh (drive * bias)) / drive;
            }
            else
            {
                shaped = std::tanh (drive * input) / drive;
            }

            auto output = input + blend * (shaped - input);

            if (type == AnalogColorType::tape)
            {
                tapeLow[(size_t) channel] = tapeCoefficient * tapeLow[(size_t) channel]
                                          + (1.0f - tapeCoefficient) * output;

                // Subtle high-frequency softening, scaled by the colour amount.
                output += 0.5f * colour
                        * (tapeLow[(size_t) channel] - output);
            }
            else if (type == AnalogColorType::transformer)
            {
                transformerLow[(size_t) channel] = transformerCoefficient * transformerLow[(size_t) channel]
                                                 + (1.0f - transformerCoefficient) * output;

                // Low-mid weight, like a transformer core.
                output += 0.25f * colour * transformerLow[(size_t) channel];
            }
            else
            {
                // Remove the DC offset introduced by the asymmetric tube curve.
                const auto blocked = output - dcX[(size_t) channel]
                                   + dcCoefficient * dcY[(size_t) channel];
                dcX[(size_t) channel] = output;
                dcY[(size_t) channel] = blocked;
                output = blocked;
            }

            data[i] = output;
        }
    }
}
