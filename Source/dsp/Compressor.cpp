#include "Compressor.h"

#include <algorithm>
#include <cmath>

namespace
{
constexpr float twoPi = 6.28318530718f;
}

CompressorModeProfile getCompressorModeProfile (CompressorMode mode) noexcept
{
    // order: detectorHpf, attackScale, releaseScale, kneeScale, programRelease,
    //        defaultThreshold, defaultRatio, defaultAttack, defaultRelease,
    //        defaultKnee, defaultColorAmount, defaultColorType
    switch (mode)
    {
        case CompressorMode::vocal:
            return { 100.0f, 1.0f, 1.0f, 1.2f, 0.25f,
                     -18.0f, 3.0f, 12.0f, 110.0f, 8.0f, 0.25f, AnalogColorType::tube };

        case CompressorMode::drums:
            return { 40.0f, 0.4f, 0.5f, 0.7f, 0.55f,
                     -14.0f, 4.0f, 8.0f, 90.0f, 4.0f, 0.35f, AnalogColorType::tape };

        case CompressorMode::percussion:
            return { 60.0f, 0.25f, 0.4f, 0.5f, 0.50f,
                     -16.0f, 5.0f, 3.0f, 60.0f, 3.0f, 0.30f, AnalogColorType::transformer };

        case CompressorMode::bass:
            return { 30.0f, 1.6f, 1.4f, 1.5f, 0.35f,
                     -20.0f, 3.5f, 20.0f, 160.0f, 10.0f, 0.30f, AnalogColorType::tube };

        case CompressorMode::guitar:
            return { 80.0f, 1.0f, 1.0f, 1.0f, 0.30f,
                     -18.0f, 3.0f, 10.0f, 110.0f, 6.0f, 0.25f, AnalogColorType::transformer };

        case CompressorMode::keys:
            return { 60.0f, 1.2f, 1.5f, 1.3f, 0.30f,
                     -20.0f, 2.5f, 15.0f, 180.0f, 8.0f, 0.20f, AnalogColorType::tape };

        case CompressorMode::bus:
            return { 30.0f, 2.5f, 2.0f, 1.6f, 0.45f,
                     -16.0f, 2.0f, 30.0f, 250.0f, 12.0f, 0.30f, AnalogColorType::tape };

        case CompressorMode::master:
            return { 20.0f, 3.0f, 2.5f, 1.8f, 0.45f,
                     -14.0f, 1.8f, 40.0f, 300.0f, 14.0f, 0.20f, AnalogColorType::tape };

        default:
            break;
    }

    return { 100.0f, 1.0f, 1.0f, 1.2f, 0.25f,
             -18.0f, 3.0f, 12.0f, 110.0f, 8.0f, 0.25f, AnalogColorType::tube };
}

float Compressor::computeGainReductionDb (float inputDb,
                                          float thresholdDb,
                                          float ratio,
                                          float kneeDb) noexcept
{
    const auto safeRatio = juce::jmax (1.0f, ratio);

    if (safeRatio <= 1.0001f)
        return 0.0f;

    const auto slope = 1.0f - 1.0f / safeRatio;
    const auto over = inputDb - thresholdDb;

    if (kneeDb <= 0.01f)
        return over > 0.0f ? over * slope : 0.0f;

    const auto halfKnee = 0.5f * kneeDb;

    if (over <= -halfKnee)
        return 0.0f;

    if (over >= halfKnee)
        return over * slope;

    const auto x = over + halfKnee;
    return slope * x * x / (2.0f * kneeDb);
}

float Compressor::getEffectiveKneeDb (const CompressorSettings& settings) noexcept
{
    const auto profile = getCompressorModeProfile (settings.mode);
    return juce::jlimit (0.0f, 48.0f, settings.kneeDb * profile.kneeScale);
}

void Compressor::prepare (double newSampleRate, int maximumBlockSize)
{
    sampleRate = newSampleRate > 0.0 ? newSampleRate : 44100.0;

    dryBuffer.setSize (2, juce::jmax (1, maximumBlockSize), false, false, true);
    dryBuffer.clear();

    color.prepare (sampleRate);

    makeupGainSmoothed.reset (sampleRate, 0.02);
    mixSmoothed.reset (sampleRate, 0.02);

    reset();
}

void Compressor::reset()
{
    envelope = 0.0f;
    rmsState = 0.0f;
    hpLow[0] = 0.0f;
    hpLow[1] = 0.0f;
    smoothingInitialised = false;

    makeupGainSmoothed.setCurrentAndTargetValue (1.0f);
    mixSmoothed.setCurrentAndTargetValue (1.0f);

    gainReductionDb.store (0.0f, std::memory_order_relaxed);
    inputLevelDb.store (-90.0f, std::memory_order_relaxed);

    color.reset();
}

void Compressor::setSettings (const CompressorSettings& newSettings) noexcept
{
    settings = newSettings;
}

void Compressor::updateFilters (const CompressorModeProfile& profile) noexcept
{
    const auto hpf = juce::jlimit (10.0f, (float) sampleRate * 0.45f, profile.detectorHpfHz);
    hpAlpha = std::exp (-twoPi * hpf / (float) sampleRate);

    const auto rmsWindowSeconds = 0.010f;
    rmsAlpha = std::exp (-1.0f / (float) (sampleRate * (double) rmsWindowSeconds));
}

void Compressor::process (juce::AudioBuffer<float>& buffer)
{
    const auto numSamples = buffer.getNumSamples();
    const auto numChannels = buffer.getNumChannels();

    if (numSamples <= 0 || numChannels <= 0)
        return;

    if (dryBuffer.getNumChannels() < numChannels || dryBuffer.getNumSamples() < numSamples)
        dryBuffer.setSize (juce::jmax (2, numChannels), numSamples, false, false, true);

    for (int channel = 0; channel < numChannels; ++channel)
        dryBuffer.copyFrom (channel, 0, buffer, channel, 0, numSamples);

    float blockGainReduction = 0.0f;
    float blockInputLevel = -90.0f;

    const auto profile = getCompressorModeProfile (settings.mode);

    if (settings.enabled)
    {
        updateFilters (profile);

        const auto attackMs = juce::jlimit (0.1f, 500.0f, settings.attackMs * profile.attackScale);
        const auto releaseMs = juce::jlimit (5.0f, 4000.0f,
                                             settings.releaseMs * profile.releaseScale
                                                 * (1.0f + profile.programRelease));

        const auto attackCoefficient = (float) std::exp (-1.0 / (sampleRate * (attackMs * 0.001)));
        const auto releaseCoefficient = (float) std::exp (-1.0 / (sampleRate * (releaseMs * 0.001)));

        const auto ratio = juce::jmax (1.0f, settings.ratio);
        const auto thresholdDb = settings.thresholdDb;
        const auto kneeDb = getEffectiveKneeDb (settings);

        const auto autoMakeupDb = settings.autoMakeup
                                    ? -thresholdDb * (1.0f - 1.0f / ratio) * 0.6f
                                    : 0.0f;
        const auto makeupGain = juce::Decibels::decibelsToGain (settings.makeupDb + autoMakeupDb);
        const auto mix = juce::jlimit (0.0f, 1.0f, settings.mixPercent * 0.01f);

        if (! smoothingInitialised)
        {
            makeupGainSmoothed.setCurrentAndTargetValue (makeupGain);
            mixSmoothed.setCurrentAndTargetValue (mix);
            smoothingInitialised = true;
        }
        else
        {
            makeupGainSmoothed.setTargetValue (makeupGain);
            mixSmoothed.setTargetValue (mix);
        }

        const auto useRms = settings.detector == CompressorDetector::rms;

        for (int i = 0; i < numSamples; ++i)
        {
            const auto left = buffer.getSample (0, i);
            hpLow[0] = hpAlpha * hpLow[0] + (1.0f - hpAlpha) * left;
            auto detector = std::abs (left - hpLow[0]);

            if (numChannels > 1)
            {
                const auto right = buffer.getSample (1, i);
                hpLow[1] = hpAlpha * hpLow[1] + (1.0f - hpAlpha) * right;
                detector = juce::jmax (detector, std::abs (right - hpLow[1]));
            }

            if (useRms)
            {
                rmsState += rmsAlpha * (detector * detector - rmsState);
                detector = std::sqrt (juce::jmax (0.0f, rmsState));
            }

            const auto coefficient = detector > envelope ? attackCoefficient : releaseCoefficient;
            envelope = coefficient * envelope + (1.0f - coefficient) * detector;

            const auto inputDb = juce::Decibels::gainToDecibels (juce::jmax (envelope, 1.0e-6f), -120.0f);
            const auto gainReduction = computeGainReductionDb (inputDb, thresholdDb, ratio, kneeDb);

            blockGainReduction = juce::jmax (blockGainReduction, gainReduction);
            blockInputLevel = juce::jmax (blockInputLevel, inputDb);

            const auto gain = juce::Decibels::decibelsToGain (-gainReduction)
                            * makeupGainSmoothed.getNextValue();
            const auto dryWet = mixSmoothed.getNextValue();

            for (int channel = 0; channel < numChannels; ++channel)
            {
                const auto dry = dryBuffer.getSample (channel, i);
                const auto wet = buffer.getSample (channel, i) * gain;
                buffer.setSample (channel, i, dry + (wet - dry) * dryWet);
            }
        }
    }
    else
    {
        makeupGainSmoothed.setCurrentAndTargetValue (1.0f);
        mixSmoothed.setCurrentAndTargetValue (1.0f);
        smoothingInitialised = false;
    }

    // The analogue colour is independent of compression, so it also works when
    // the compressor itself is switched off.
    if (settings.colorEnabled && settings.colorAmount > 0.0001f)
        color.process (buffer, settings.colorType, settings.colorAmount);

    gainReductionDb.store (blockGainReduction, std::memory_order_relaxed);
    inputLevelDb.store (blockInputLevel, std::memory_order_relaxed);
}
