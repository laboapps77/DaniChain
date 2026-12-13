// Offline self-test for the DaniChain DSP core. It does not need a host or an
// audio device: build with -DDANICHAIN_BUILD_TESTS=ON and run DaniChainSelfTest.

#include "dsp/AnalogColor.h"
#include "dsp/Compressor.h"
#include "dsp/DynamicEQ.h"

#include <juce_audio_basics/juce_audio_basics.h>

#include <cmath>
#include <cstdio>
#include <algorithm>
#include <vector>

namespace
{
int failures = 0;

void check (bool condition, const char* message)
{
    std::printf ("%s: %s\n", condition ? "ok  " : "FAIL", message);

    if (! condition)
        ++failures;
}

struct RenderResult
{
    double inputRms = 0.0;
    double outputRms = 0.0;
    double gainDb = 0.0;
    bool allFinite = true;
};

// Renders a stereo sine through the EQ and measures the steady-state gain.
// rightSign == -1 feeds an anti-phase signal (pure side content).
RenderResult renderSine (DynamicEQ& eq,
                         double sampleRate,
                         int blockSize,
                         int numSamples,
                         float frequency,
                         float amplitude,
                         bool linearPhase,
                         float rightSign = 1.0f)
{
    juce::AudioBuffer<float> buffer (2, blockSize);
    std::vector<float> input ((size_t) blockSize);

    const auto increment = 2.0 * juce::MathConstants<double>::pi * frequency / sampleRate;
    const int settleSamples = numSamples / 4;

    double phase = 0.0;
    double inputSquareSum = 0.0;
    double outputSquareSum = 0.0;
    long countedSamples = 0;

    bool allFinite = true;

    for (int start = 0; start < numSamples; start += blockSize)
    {
        const auto numThisBlock = juce::jmin (blockSize, numSamples - start);

        for (int i = 0; i < numThisBlock; ++i)
        {
            const auto value = amplitude * (float) std::sin (phase);
            phase += increment;

            buffer.setSample (0, i, value);
            buffer.setSample (1, i, value * rightSign);
            input[(size_t) i] = value;
        }

        eq.process (buffer, linearPhase);

        if (start >= settleSamples)
        {
            for (int i = 0; i < numThisBlock; ++i)
            {
                const auto output = buffer.getSample (0, i);
                const auto source = input[(size_t) i];

                allFinite = allFinite && std::isfinite (output);

                inputSquareSum += (double) source * (double) source;
                outputSquareSum += (double) output * (double) output;
                ++countedSamples;
            }
        }
    }

    RenderResult result;
    result.allFinite = allFinite;

    if (countedSamples > 0)
    {
        result.inputRms = std::sqrt (inputSquareSum / (double) countedSamples);
        result.outputRms = std::sqrt (outputSquareSum / (double) countedSamples);

        if (result.inputRms > 1.0e-12)
            result.gainDb = 20.0 * std::log10 (result.outputRms / result.inputRms);
    }

    return result;
}

BandSettings makeBand (FilterType type, float frequency, float gainDb, float q)
{
    BandSettings settings;
    settings.enabled = true;
    settings.type = type;
    settings.frequency = frequency;
    settings.gainDb = gainDb;
    settings.q = q;
    settings.channelMode = ChannelMode::stereo;
    return settings;
}

struct CompressorRenderResult
{
    double gainDb = 0.0;
    bool allFinite = true;
    float gainReductionDb = 0.0f;
};

// Renders a 1 kHz stereo sine through the compressor and measures the
// steady-state level change.
CompressorRenderResult renderCompressorSine (float amplitude,
                                             float thresholdDb,
                                             float ratio,
                                             float kneeDb,
                                             CompressorMode mode = CompressorMode::vocal,
                                             CompressorDetector detector = CompressorDetector::peak)
{
    Compressor compressor;
    compressor.prepare (48000.0, 512);

    CompressorSettings settings;
    settings.enabled = true;
    settings.mode = mode;
    settings.detector = detector;
    settings.thresholdDb = thresholdDb;
    settings.ratio = ratio;
    settings.kneeDb = kneeDb;
    settings.attackMs = 10.0f;
    settings.releaseMs = 110.0f;
    settings.makeupDb = 0.0f;
    settings.mixPercent = 100.0f;
    settings.colorEnabled = false;
    compressor.setSettings (settings);

    juce::AudioBuffer<float> buffer (2, 512);

    constexpr int numSamples = 48000;
    constexpr int settleSamples = numSamples / 4;
    const auto increment = 2.0 * juce::MathConstants<double>::pi * 1000.0 / 48000.0;

    double phase = 0.0;
    double inputSquareSum = 0.0;
    double outputSquareSum = 0.0;
    long countedSamples = 0;
    bool allFinite = true;

    for (int start = 0; start < numSamples; start += 512)
    {
        const auto numThisBlock = juce::jmin (512, numSamples - start);
        const auto counting = start >= settleSamples;

        for (int i = 0; i < numThisBlock; ++i)
        {
            const auto value = amplitude * (float) std::sin (phase);
            phase += increment;

            buffer.setSample (0, i, value);
            buffer.setSample (1, i, value);

            if (counting)
                inputSquareSum += (double) value * (double) value;
        }

        compressor.process (buffer);

        if (counting)
        {
            for (int i = 0; i < numThisBlock; ++i)
            {
                const auto output = buffer.getSample (0, i);
                allFinite = allFinite && std::isfinite (output);

                outputSquareSum += (double) output * (double) output;
                ++countedSamples;
            }
        }
    }

    CompressorRenderResult result;
    result.allFinite = allFinite;
    result.gainReductionDb = compressor.getGainReductionDb();

    if (countedSamples > 0)
    {
        const auto inputRms = std::sqrt (inputSquareSum / (double) countedSamples);
        const auto outputRms = std::sqrt (outputSquareSum / (double) countedSamples);

        if (inputRms > 1.0e-12)
            result.gainDb = 20.0 * std::log10 (outputRms / inputRms);
    }

    return result;
}

void testCompressorBelowThreshold()
{
    const auto result = renderCompressorSine (0.01f, -12.0f, 4.0f, 0.0f);

    check (result.allFinite, "compressor: output is finite");
    check (std::abs (result.gainDb) < 0.5,
           "compressor: below threshold leaves the signal unchanged");
    check (result.gainReductionDb < 0.1f,
           "compressor: no gain reduction below threshold");

    std::printf ("      below-threshold gain: %.2f dB\n", result.gainDb);
}

void testCompressorAboveThreshold()
{
    const auto result = renderCompressorSine (0.5f, -20.0f, 4.0f, 0.0f);

    check (result.allFinite, "compressor: compressed output is finite");
    check (result.gainDb < -6.0,
           "compressor: loud signal is attenuated");
    check (result.gainDb > -15.0,
           "compressor: gain reduction follows the ratio without overshoot");
    check (result.gainReductionDb > 6.0f,
           "compressor: gain reduction is exposed to the UI");
    check (result.gainReductionDb < 14.0f,
           "compressor: exposed gain reduction matches the ratio");

    std::printf ("      compressed gain: %.2f dB (GR %.2f dB)\n",
                 result.gainDb, result.gainReductionDb);
}

void testCompressorModesDiffer()
{
    const auto vocal = renderCompressorSine (0.5f, -20.0f, 4.0f, 6.0f, CompressorMode::vocal);
    const auto drums = renderCompressorSine (0.5f, -20.0f, 4.0f, 6.0f, CompressorMode::drums);

    check (vocal.allFinite && drums.allFinite, "compressor modes: output is finite");
    check (vocal.gainReductionDb > 1.0f && drums.gainReductionDb > 1.0f,
           "compressor modes: both modes compress");

    std::printf ("      vocal GR: %.2f dB, drums GR: %.2f dB\n",
                 vocal.gainReductionDb, drums.gainReductionDb);
}

void testAnalogColor()
{
    juce::AudioBuffer<float> buffer (2, 512);
    juce::AudioBuffer<float> reference (2, 512);

    for (int i = 0; i < 512; ++i)
    {
        const auto value = 0.6f * (float) std::sin (2.0 * juce::MathConstants<double>::pi * 220.0 * i / 48000.0);
        buffer.setSample (0, i, value);
        buffer.setSample (1, i, value);
        reference.setSample (0, i, value);
        reference.setSample (1, i, value);
    }

    AnalogColor color;
    color.prepare (48000.0);

    color.process (buffer, AnalogColorType::tape, 0.0f);

    bool transparent = true;

    for (int i = 0; i < 512; ++i)
        transparent = transparent && std::abs (buffer.getSample (0, i) - reference.getSample (0, i)) < 1.0e-6f;

    check (transparent, "analog color: 0% amount is transparent");

    color.reset();
    color.process (buffer, AnalogColorType::tube, 1.0f);

    bool finite = true;
    float peak = 0.0f;

    for (int i = 0; i < 512; ++i)
    {
        const auto value = buffer.getSample (0, i);
        finite = finite && std::isfinite (value);
        peak = std::max (peak, std::abs (value));
    }

    check (finite, "analog color: saturated output is finite");
    check (peak <= 0.6f + 0.01f,
           "analog color: saturation does not increase the peak level");

    std::printf ("      color peak: %.4f\n", peak);
}

void testMinimumPhaseGain()
{
    DynamicEQ eq;
    eq.prepare (48000.0, 512);
    eq.setBandSettings (0, makeBand (FilterType::bell, 1000.0f, 6.0f, 1.0f));

    const auto result = renderSine (eq, 48000.0, 512, 48000, 1000.0f, 0.25f, false);

    check (result.allFinite, "minimum phase: output is finite");
    check (std::abs (result.gainDb - 6.0) < 0.5,
           "minimum phase: +6 dB bell gives ~+6 dB at 1 kHz");

    std::printf ("      measured gain: %.2f dB\n", result.gainDb);
}

void testMidSide()
{
    DynamicEQ midEq;
    midEq.prepare (48000.0, 512);

    // Side-only band.
    auto sideBand = makeBand (FilterType::bell, 1000.0f, 12.0f, 1.0f);
    sideBand.channelMode = ChannelMode::side;
    midEq.setBandSettings (0, sideBand);

    const auto midOnly = renderSine (midEq, 48000.0, 512, 48000, 1000.0f, 0.25f, false, 1.0f);
    check (midOnly.allFinite, "mid/side: output is finite");
    check (std::abs (midOnly.gainDb) < 0.1,
           "mid/side: side-only band leaves pure mid content untouched");

    DynamicEQ sideEq;
    sideEq.prepare (48000.0, 512);
    sideEq.setBandSettings (0, sideBand);

    const auto sideOnly = renderSine (sideEq, 48000.0, 512, 48000, 1000.0f, 0.25f, false, -1.0f);
    check (sideOnly.allFinite, "mid/side: side content is finite");
    check (std::abs (sideOnly.gainDb - 12.0) < 0.6,
           "mid/side: side-only band boosts pure side content by ~12 dB");

    std::printf ("      mid gain: %.2f dB, side gain: %.2f dB\n",
                 midOnly.gainDb, sideOnly.gainDb);
}

void testDynamicBand()
{
    DynamicEQ eq;
    eq.prepare (48000.0, 512);

    auto band = makeBand (FilterType::bell, 1000.0f, 0.0f, 1.0f);
    band.dynamic = true;
    band.thresholdDb = -40.0f;
    band.rangeDb = -12.0f;
    band.attackMs = 5.0f;
    band.releaseMs = 80.0f;
    eq.setBandSettings (0, band);

    const auto result = renderSine (eq, 48000.0, 512, 48000, 1000.0f, 0.5f, false);

    check (result.allFinite, "dynamic: output is finite");
    check (result.gainDb < -8.0,
           "dynamic: loud signal triggers ~-12 dB of dynamic range");
    check (result.gainDb > -15.0,
           "dynamic: dynamic range does not overshoot");

    const auto liveGain = eq.getBandDynamicGain (0);
    check (liveGain < -8.0f,
           "dynamic: live gain exposed to the UI is negative when cutting");
    check (liveGain > -15.0f,
           "dynamic: live gain exposed to the UI matches the dynamic range");

    std::printf ("      dynamic gain: %.2f dB (live %.2f dB)\n", result.gainDb, liveGain);
}

void testLinearPhaseLatency()
{
    DynamicEQ eq;
    eq.prepare (48000.0, 4096);

    check (eq.getLatencySamples (true) == 512,
           "linear phase: reported latency is 512 samples");

    juce::AudioBuffer<float> buffer (2, 4096);
    buffer.clear();
    buffer.setSample (0, 0, 1.0f);
    buffer.setSample (1, 0, 1.0f);

    eq.process (buffer, true);

    int peakIndex = -1;
    float peakValue = 0.0f;
    bool allFinite = true;

    for (int i = 0; i < buffer.getNumSamples(); ++i)
    {
        const auto value = buffer.getSample (0, i);
        allFinite = allFinite && std::isfinite (value);

        if (std::abs (value) > peakValue)
        {
            peakValue = std::abs (value);
            peakIndex = i;
        }
    }

    check (allFinite, "linear phase: impulse response is finite");
    check (peakIndex == 512, "linear phase: impulse peak arrives at 512 samples");
    check (std::abs (peakValue - 1.0f) < 0.05f,
           "linear phase: flat response preserves impulse amplitude");

    std::printf ("      impulse peak index: %d, value: %.4f\n", peakIndex, peakValue);
}

void testLinearPhaseGain()
{
    DynamicEQ eq;
    eq.prepare (48000.0, 512);
    eq.setBandSettings (0, makeBand (FilterType::bell, 1000.0f, 6.0f, 1.0f));

    const auto result = renderSine (eq, 48000.0, 512, 48000, 1000.0f, 0.25f, true);

    check (result.allFinite, "linear phase: sine output is finite");
    check (std::abs (result.gainDb - 6.0) < 1.0,
           "linear phase: +6 dB bell gives ~+6 dB at 1 kHz");

    std::printf ("      linear-phase gain: %.2f dB\n", result.gainDb);
}

void testLinearPhaseImpulseSymmetry()
{
    // An all-disabled EQ in linear mode must still produce a delayed impulse.
    // A symmetric FIR keeps the tail around the peak, not only before it.
    DynamicEQ eq;
    eq.prepare (48000.0, 4096);

    juce::AudioBuffer<float> buffer (2, 4096);
    buffer.clear();
    buffer.setSample (0, 0, 1.0f);

    eq.process (buffer, true);

    double energyBefore = 0.0;
    double energyAfter = 0.0;

    for (int i = 0; i < buffer.getNumSamples(); ++i)
    {
        const auto energy = (double) buffer.getSample (0, i) * (double) buffer.getSample (0, i);

        if (i < 512)
            energyBefore += energy;
        else
            energyAfter += energy;
    }

    check (energyBefore < 1.0e-6,
           "linear phase: no output before the reported latency");
    check (energyAfter > 0.9,
           "linear phase: impulse energy is preserved after the latency");
}

} // namespace

int main()
{
    std::printf ("DaniChain DSP self-test\n\n");

    testMinimumPhaseGain();
    testMidSide();
    testDynamicBand();
    testCompressorBelowThreshold();
    testCompressorAboveThreshold();
    testCompressorModesDiffer();
    testAnalogColor();
    testLinearPhaseLatency();
    testLinearPhaseGain();
    testLinearPhaseImpulseSymmetry();

    std::printf ("\n%s (%d failure%s)\n",
                 failures == 0 ? "ALL TESTS PASSED" : "TESTS FAILED",
                 failures,
                 failures == 1 ? "" : "s");

    return failures == 0 ? 0 : 1;
}
