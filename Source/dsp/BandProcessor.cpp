#include "BandProcessor.h"

#include <algorithm>
#include <cmath>

void BandProcessor::prepare (double newSampleRate, int maximumBlockSize)
{
    juce::ignoreUnused (maximumBlockSize);

    sampleRate = newSampleRate;
    prepared = true;

    frequencySmoothed.reset (sampleRate, 0.020);
    gainSmoothed.reset (sampleRate, 0.020);
    qSmoothed.reset (sampleRate, 0.020);

    frequencySmoothed.setCurrentAndTargetValue (settings.frequency);
    gainSmoothed.setCurrentAndTargetValue (settings.gainDb);
    qSmoothed.setCurrentAndTargetValue (settings.q);

    envelopeMid.prepare (sampleRate);
    envelopeSide.prepare (sampleRate);

    reset();
}

void BandProcessor::reset()
{
    stateMid.reset();
    stateSide.reset();
    detectorMid.reset();
    detectorSide.reset();
    envelopeMid.reset();
    envelopeSide.reset();
    dynamicGainMidDb = 0.0f;
    dynamicGainSideDb = 0.0f;
    controlCounter = 0;
    displayGainDb.store (0.0f, std::memory_order_relaxed);

    updateCoefficients();
    updateDetectorCoefficients();
}

void BandProcessor::setSettings (const BandSettings& newSettings)
{
    const auto typeChanged = settings.type != newSettings.type;
    const auto channelChanged = settings.channelMode != newSettings.channelMode;
    const auto enabledChanged = settings.enabled != newSettings.enabled;

    settings = newSettings;

    if (prepared)
    {
        frequencySmoothed.setTargetValue (settings.frequency);
        gainSmoothed.setTargetValue (settings.gainDb);
        qSmoothed.setTargetValue (settings.q);
    }

    envelopeMid.setTimes (settings.attackMs, settings.releaseMs);
    envelopeSide.setTimes (settings.attackMs, settings.releaseMs);

    if (! settings.dynamic || ! isGainFilterType (settings.type))
        displayGainDb.store (0.0f, std::memory_order_relaxed);

    if (typeChanged || channelChanged || enabledChanged)
    {
        resetFilterStates();
        updateDetectorCoefficients();
    }
}

void BandProcessor::process (float* mid, float* side, int numSamples) noexcept
{
    if (! settings.enabled || numSamples <= 0)
        return;

    for (int i = 0; i < numSamples; ++i)
    {
        const auto inputMid = mid[i];
        const auto inputSide = side[i];

        if (settings.dynamic)
        {
            if (includesMid())
            {
                const auto detected = detectorMid.process (inputMid, detectorCoefficients);
                envelopeMid.process (detected);
            }

            if (includesSide())
            {
                const auto detected = detectorSide.process (inputSide, detectorCoefficients);
                envelopeSide.process (detected);
            }
        }

        if (controlCounter == 0)
        {
            updateCoefficients();
            updateDetectorCoefficients();
        }

        if (includesMid())
            mid[i] = stateMid.process (inputMid, coefficientsMid);

        if (includesSide())
            side[i] = stateSide.process (inputSide, coefficientsSide);

        if (++controlCounter >= controlRate)
            controlCounter = 0;
    }
}

void BandProcessor::updateDetectorsForHop (const float* mid, const float* side, int numSamples) noexcept
{
    if (! settings.enabled || ! settings.dynamic || numSamples <= 0)
        return;

    updateDetectorCoefficients();

    for (int i = 0; i < numSamples; ++i)
    {
        if (includesMid())
            envelopeMid.process (detectorMid.process (mid[i], detectorCoefficients));

        if (includesSide())
            envelopeSide.process (detectorSide.process (side[i], detectorCoefficients));
    }
}

float BandProcessor::getDynamicGainDb (int channel) const noexcept
{
    if (! settings.enabled || ! settings.dynamic || ! isGainFilterType (settings.type))
        return 0.0f;

    const auto level = getDetectionValue (channel);

    if (level <= 0.0f)
        return 0.0f;

    const auto levelDb = juce::Decibels::gainToDecibels (level, -100.0f);
    const auto amount = getAmountAboveThreshold (levelDb);

    return settings.rangeDb * amount;
}

float BandProcessor::getMaximumGainReductionDb() const noexcept
{
    return std::abs (displayGainDb.load (std::memory_order_relaxed));
}

void BandProcessor::updateDisplayGain() noexcept
{
    if (! settings.enabled || ! settings.dynamic || ! isGainFilterType (settings.type))
    {
        displayGainDb.store (0.0f, std::memory_order_relaxed);
        return;
    }

    displayGainDb.store (combineChannelGains (getDynamicGainDb (0), getDynamicGainDb (1)),
                         std::memory_order_relaxed);
}

float BandProcessor::combineChannelGains (float midGainDb, float sideGainDb) const noexcept
{
    if (settings.channelMode == ChannelMode::mid)
        return midGainDb;

    if (settings.channelMode == ChannelMode::side)
        return sideGainDb;

    return std::abs (sideGainDb) > std::abs (midGainDb) ? sideGainDb : midGainDb;
}

BiquadCoefficients BandProcessor::getCoefficientsForResponse (int channel, float dynamicGainDb) const noexcept
{
    juce::ignoreUnused (channel);

    const auto gain = isGainFilterType (settings.type)
                        ? settings.gainDb + dynamicGainDb
                        : settings.gainDb;

    return BiquadCoefficients::make (settings.type, sampleRate, settings.frequency, gain, settings.q);
}

void BandProcessor::updateCoefficients() noexcept
{
    if (! prepared)
        return;

    const auto frequency = frequencySmoothed.getNextValue();
    frequencySmoothed.skip (controlRate - 1);

    const auto gain = gainSmoothed.getNextValue();
    gainSmoothed.skip (controlRate - 1);

    const auto q = qSmoothed.getNextValue();
    qSmoothed.skip (controlRate - 1);

    dynamicGainMidDb = getDynamicGainDb (0);
    dynamicGainSideDb = getDynamicGainDb (1);
    displayGainDb.store (combineChannelGains (dynamicGainMidDb, dynamicGainSideDb),
                         std::memory_order_relaxed);

    const auto midGain = isGainFilterType (settings.type)
                            ? gain + dynamicGainMidDb
                            : gain;

    const auto sideGain = isGainFilterType (settings.type)
                            ? gain + dynamicGainSideDb
                            : gain;

    coefficientsMid = BiquadCoefficients::make (settings.type, sampleRate, frequency, midGain, q);
    coefficientsSide = BiquadCoefficients::make (settings.type, sampleRate, frequency, sideGain, q);
}

void BandProcessor::updateDetectorCoefficients() noexcept
{
    const auto detectorQ = juce::jlimit (0.30f, 4.0f, settings.q);
    detectorCoefficients = BiquadCoefficients::make (FilterType::bandPass,
                                                     sampleRate,
                                                     settings.frequency,
                                                     0.0f,
                                                     detectorQ);
}

float BandProcessor::getDetectionValue (int channel) const noexcept
{
    if (settings.channelMode == ChannelMode::stereo)
        return std::max (envelopeMid.getValue(), envelopeSide.getValue());

    if (settings.channelMode == ChannelMode::mid)
        return channel == 0 ? envelopeMid.getValue() : 0.0f;

    return channel == 1 ? envelopeSide.getValue() : 0.0f;
}

float BandProcessor::getAmountAboveThreshold (float levelDb) const noexcept
{
    constexpr float kneeDb = 6.0f;

    auto amount = juce::jlimit (0.0f, 1.0f, (levelDb - settings.thresholdDb) / kneeDb);
    amount = amount * amount * (3.0f - 2.0f * amount);

    return amount;
}

bool BandProcessor::includesMid() const noexcept
{
    return settings.channelMode != ChannelMode::side;
}

bool BandProcessor::includesSide() const noexcept
{
    return settings.channelMode != ChannelMode::mid;
}

void BandProcessor::resetFilterStates()
{
    stateMid.reset();
    stateSide.reset();
    detectorMid.reset();
    detectorSide.reset();
}
