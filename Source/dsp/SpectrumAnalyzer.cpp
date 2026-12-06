#include "SpectrumAnalyzer.h"

#include <algorithm>
#include <cmath>

SpectrumAnalyzer::SpectrumAnalyzer()
{
    reset();
}

void SpectrumAnalyzer::prepare (double sampleRate)
{
    currentSampleRate = sampleRate;
    reset();
}

void SpectrumAnalyzer::reset()
{
    const juce::SpinLock::ScopedLockType sl (lock);

    fifo.fill (0.0f);
    fftData.fill (0.0f);
    smoothedDb.fill (-120.0f);
    fifoWritePosition = 0;
}

void SpectrumAnalyzer::pushBlock (const juce::AudioBuffer<float>& buffer)
{
    const auto numChannels = buffer.getNumChannels();
    const auto numSamples = buffer.getNumSamples();

    if (numChannels <= 0 || numSamples <= 0)
        return;

    const juce::SpinLock::ScopedTryLockType sl (lock);

    if (! sl.isLocked())
        return;

    const auto* left = buffer.getReadPointer (0);
    const auto* right = numChannels > 1 ? buffer.getReadPointer (1) : left;

    for (int i = 0; i < numSamples; ++i)
    {
        const auto sample = numChannels > 1 ? 0.5f * (left[i] + right[i]) : left[i];

        fifo[(size_t) fifoWritePosition] = sample;

        if (++fifoWritePosition >= fftSize)
            fifoWritePosition = 0;
    }

    analyse();
}

void SpectrumAnalyzer::getMagnitudes (float* destination, int destinationSize) const
{
    if (destination == nullptr || destinationSize <= 0)
        return;

    const juce::SpinLock::ScopedLockType sl (lock);

    const auto count = juce::jmin (destinationSize, numBins);

    for (int i = 0; i < count; ++i)
        destination[i] = smoothedDb[(size_t) i];
}

void SpectrumAnalyzer::analyse()
{
    for (int i = 0; i < fftSize; ++i)
        fftData[(size_t) i] = fifo[(size_t) ((fifoWritePosition + i) % fftSize)];

    std::fill (fftData.begin() + fftSize, fftData.end(), 0.0f);

    window.multiplyWithWindowingTable (fftData.data(), (size_t) fftSize);
    fft.performFrequencyOnlyForwardTransform (fftData.data(), true);

    const auto normalisation = 1.0f / (float) (fftSize * 0.5f);

    for (int i = 0; i < numBins; ++i)
    {
        const auto magnitude = fftData[(size_t) i] * normalisation;
        const auto decibels = juce::Decibels::gainToDecibels (magnitude, -120.0f);

        auto& value = smoothedDb[(size_t) i];

        if (decibels > value)
            value = decibels;
        else
            value = value * 0.88f + decibels * 0.12f;

        if (! std::isfinite (value))
            value = -120.0f;
    }
}
