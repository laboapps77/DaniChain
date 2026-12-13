#pragma once

#include "AnalogColor.h"

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_core/juce_core.h>

#include <atomic>

enum class CompressorMode
{
    vocal = 0,
    drums,
    percussion,
    bass,
    guitar,
    keys,
    bus,
    master
};

static constexpr int kNumCompressorModes = 8;

inline juce::StringArray getCompressorModeNames()
{
    return { "Vocal", "Drums", "Percussion", "Bass", "Guitar", "Keys", "Bus", "Master" };
}

enum class CompressorDetector
{
    peak = 0,
    rms
};

// Character that each instrument mode applies on top of the user controls.
struct CompressorModeProfile
{
    float detectorHpfHz;
    float attackScale;
    float releaseScale;
    float kneeScale;
    float programRelease;

    float defaultThresholdDb;
    float defaultRatio;
    float defaultAttackMs;
    float defaultReleaseMs;
    float defaultKneeDb;
    float defaultColorAmount;
    AnalogColorType defaultColorType;
};

CompressorModeProfile getCompressorModeProfile (CompressorMode mode) noexcept;

struct CompressorSettings
{
    bool enabled = false;
    CompressorMode mode = CompressorMode::vocal;
    CompressorDetector detector = CompressorDetector::peak;

    float thresholdDb = -18.0f;
    float ratio = 3.0f;
    float attackMs = 10.0f;
    float releaseMs = 110.0f;
    float kneeDb = 8.0f;
    float makeupDb = 0.0f;
    float mixPercent = 100.0f;

    bool autoMakeup = false;

    bool colorEnabled = false;
    AnalogColorType colorType = AnalogColorType::tape;
    float colorAmount = 0.3f;
};

class Compressor
{
public:
    void prepare (double sampleRate, int maximumBlockSize);
    void reset();

    void setSettings (const CompressorSettings& newSettings) noexcept;
    const CompressorSettings& getSettings() const noexcept { return settings; }

    void process (juce::AudioBuffer<float>& buffer);

    float getGainReductionDb() const noexcept
    {
        return gainReductionDb.load (std::memory_order_relaxed);
    }

    float getInputLevelDb() const noexcept
    {
        return inputLevelDb.load (std::memory_order_relaxed);
    }

    // Shared with the GUI so the drawn transfer curve matches the DSP exactly.
    static float computeGainReductionDb (float inputDb,
                                         float thresholdDb,
                                         float ratio,
                                         float kneeDb) noexcept;

    static float getEffectiveKneeDb (const CompressorSettings& settings) noexcept;

private:
    void updateFilters (const CompressorModeProfile& profile) noexcept;

    CompressorSettings settings;
    AnalogColor color;

    double sampleRate = 44100.0;
    juce::AudioBuffer<float> dryBuffer;

    float envelope = 0.0f;
    float rmsState = 0.0f;
    float hpLow[2] { 0.0f, 0.0f };
    float hpAlpha = 0.0f;
    float rmsAlpha = 0.0f;

    juce::SmoothedValue<float> makeupGainSmoothed;
    juce::SmoothedValue<float> mixSmoothed;
    bool smoothingInitialised = false;

    std::atomic<float> gainReductionDb { 0.0f };
    std::atomic<float> inputLevelDb { -90.0f };
};
