#include "DynamicEQ.h"

#include <algorithm>
#include <cmath>

DynamicEQ::DynamicEQ()
{
    for (auto& band : bands)
        band.setSettings (BandSettings {});
}

void DynamicEQ::prepare (double sampleRate, int maximumBlockSize)
{
    currentSampleRate = sampleRate;

    for (auto& band : bands)
        band.prepare (sampleRate, maximumBlockSize);

    linearPhase.prepare (sampleRate);
    midSideBuffer.setSize (2, maximumBlockSize, false, false, true);
    midSideBuffer.clear();

    reset();
}

void DynamicEQ::reset()
{
    for (auto& band : bands)
        band.reset();

    linearPhase.reset();

    linearInputMid.fill (0.0f);
    linearInputSide.fill (0.0f);
    linearOutputMid.fill (0.0f);
    linearOutputSide.fill (0.0f);

    linearInputCount = 0;
    linearOutputPosition = LinearPhaseEngine::hopSize;

    midSideBuffer.clear();
}

void DynamicEQ::setBandSettings (int band, const BandSettings& settings)
{
    if (juce::isPositiveAndBelow (band, kNumBands))
        bands[(size_t) band].setSettings (settings);
}

BandSettings DynamicEQ::getBandSettings (int band) const
{
    if (juce::isPositiveAndBelow (band, kNumBands))
        return bands[(size_t) band].getSettings();

    return {};
}

void DynamicEQ::process (juce::AudioBuffer<float>& buffer, bool linearPhaseMode)
{
    const auto numSamples = buffer.getNumSamples();

    if (numSamples <= 0 || buffer.getNumChannels() <= 0)
        return;

    if (midSideBuffer.getNumSamples() < numSamples)
        midSideBuffer.setSize (2, numSamples, false, false, true);

    convertToMidSide (buffer, numSamples);

    if (linearPhaseMode)
        processLinearPhase (numSamples);
    else
        processMinimumPhase (numSamples);

    convertFromMidSide (buffer, numSamples);
}

int DynamicEQ::getLatencySamples (bool linearPhaseMode) const noexcept
{
    return linearPhaseMode ? LinearPhaseEngine::latency : 0;
}

float DynamicEQ::getBandDynamicGain (int band) const noexcept
{
    if (juce::isPositiveAndBelow (band, kNumBands))
        return bands[(size_t) band].getDisplayDynamicGainDb();

    return 0.0f;
}

float DynamicEQ::getBandGainReduction (int band) const noexcept
{
    return std::abs (getBandDynamicGain (band));
}

void DynamicEQ::convertToMidSide (const juce::AudioBuffer<float>& source, int numSamples)
{
    const auto* left = source.getReadPointer (0);
    const auto* right = source.getNumChannels() > 1 ? source.getReadPointer (1) : left;

    auto* mid = midSideBuffer.getWritePointer (0);
    auto* side = midSideBuffer.getWritePointer (1);

    for (int i = 0; i < numSamples; ++i)
    {
        mid[i] = 0.5f * (left[i] + right[i]);
        side[i] = 0.5f * (left[i] - right[i]);
    }
}

void DynamicEQ::convertFromMidSide (juce::AudioBuffer<float>& destination, int numSamples) const
{
    const auto* mid = midSideBuffer.getReadPointer (0);
    const auto* side = midSideBuffer.getReadPointer (1);

    auto* left = destination.getWritePointer (0);
    auto* right = destination.getNumChannels() > 1 ? destination.getWritePointer (1) : nullptr;

    for (int i = 0; i < numSamples; ++i)
    {
        left[i] = mid[i] + side[i];

        if (right != nullptr)
            right[i] = mid[i] - side[i];
    }
}

void DynamicEQ::processMinimumPhase (int numSamples) noexcept
{
    auto* mid = midSideBuffer.getWritePointer (0);
    auto* side = midSideBuffer.getWritePointer (1);

    for (auto& band : bands)
        band.process (mid, side, numSamples);
}

void DynamicEQ::processLinearPhase (int numSamples) noexcept
{
    auto* mid = midSideBuffer.getWritePointer (0);
    auto* side = midSideBuffer.getWritePointer (1);

    for (int i = 0; i < numSamples; ++i)
    {
        float outputMid = 0.0f;
        float outputSide = 0.0f;

        if (linearOutputPosition < LinearPhaseEngine::hopSize)
        {
            outputMid = linearOutputMid[(size_t) linearOutputPosition];
            outputSide = linearOutputSide[(size_t) linearOutputPosition];
            ++linearOutputPosition;
        }

        linearInputMid[(size_t) linearInputCount] = mid[i];
        linearInputSide[(size_t) linearInputCount] = side[i];
        ++linearInputCount;

        if (linearInputCount >= LinearPhaseEngine::hopSize)
        {
            for (auto& band : bands)
                band.updateDetectorsForHop (linearInputMid.data(),
                                            linearInputSide.data(),
                                            LinearPhaseEngine::hopSize);

            linearPhase.processHop (linearInputMid.data(),
                                    linearInputSide.data(),
                                    linearOutputMid.data(),
                                    linearOutputSide.data(),
                                    bands);

            for (auto& band : bands)
                band.updateDisplayGain();

            linearInputCount = 0;
            linearOutputPosition = 0;
        }

        mid[i] = outputMid;
        side[i] = outputSide;
    }
}
