#pragma once

#include <algorithm>
#include <cmath>

class EnvelopeFollower
{
public:
    void prepare (double newSampleRate) noexcept
    {
        sampleRate = newSampleRate;
        setTimes (10.0f, 120.0f);
        reset();
    }

    void setTimes (float attackMilliseconds, float releaseMilliseconds) noexcept
    {
        attackCoefficient = makeCoefficient (attackMilliseconds);
        releaseCoefficient = makeCoefficient (releaseMilliseconds);
    }

    void reset() noexcept
    {
        value = 0.0f;
    }

    float process (float input) noexcept
    {
        const auto rectified = std::abs (input);
        const auto coefficient = rectified > value ? attackCoefficient : releaseCoefficient;

        value = coefficient * value + (1.0f - coefficient) * rectified;
        return value;
    }

    float getValue() const noexcept
    {
        return value;
    }

private:
    float makeCoefficient (float milliseconds) const noexcept
    {
        const auto seconds = std::max (0.01f, milliseconds) * 0.001f;
        return std::exp (-1.0f / (seconds * (float) sampleRate));
    }

    double sampleRate = 44100.0;
    float value = 0.0f;
    float attackCoefficient = 0.99f;
    float releaseCoefficient = 0.999f;
};
