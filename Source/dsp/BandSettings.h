#pragma once

#include "Biquad.h"

#include <juce_core/juce_core.h>

inline constexpr int kNumBands = 24;

enum class ChannelMode
{
    stereo = 0,
    mid,
    side
};

inline juce::StringArray getChannelModeNames()
{
    return { "Stereo", "Mid", "Side" };
}

struct BandSettings
{
    bool enabled = false;
    FilterType type = FilterType::bell;
    float frequency = 1000.0f;
    float gainDb = 0.0f;
    float q = 1.0f;
    ChannelMode channelMode = ChannelMode::stereo;

    bool dynamic = false;
    float thresholdDb = -30.0f;
    float rangeDb = -6.0f;
    float attackMs = 10.0f;
    float releaseMs = 120.0f;
};
