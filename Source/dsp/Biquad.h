#pragma once

#include <juce_audio_basics/juce_audio_basics.h>

#include <cmath>
#include <complex>

enum class FilterType
{
    bell = 0,
    lowShelf,
    highShelf,
    lowCut,
    highCut,
    notch,
    bandPass
};

static constexpr int kNumFilterTypes = 7;

inline juce::StringArray getFilterTypeNames()
{
    return { "Bell", "Low Shelf", "High Shelf", "Low Cut", "High Cut", "Notch", "Band Pass" };
}

inline bool isGainFilterType (FilterType type) noexcept
{
    return type == FilterType::bell
        || type == FilterType::lowShelf
        || type == FilterType::highShelf;
}

class BiquadCoefficients
{
public:
    float b0 = 1.0f;
    float b1 = 0.0f;
    float b2 = 0.0f;
    float a1 = 0.0f;
    float a2 = 0.0f;

    static BiquadCoefficients make (FilterType type,
                                    double sampleRate,
                                    float frequency,
                                    float gainDb,
                                    float q) noexcept
    {
        BiquadCoefficients c;

        if (sampleRate <= 0.0)
            return c;

        const auto nyquist = static_cast<float> (sampleRate * 0.5);
        const auto f = juce::jlimit (10.0f, nyquist * 0.995f, frequency);
        const auto qClamped = juce::jlimit (0.05f, 40.0f, q);

        const auto w0 = 2.0 * juce::MathConstants<double>::pi * (double) f / sampleRate;
        const auto cosw0 = std::cos (w0);
        const auto sinw0 = std::sin (w0);
        const auto alpha = sinw0 / (2.0 * (double) qClamped);
        const auto A = std::pow (10.0, (double) gainDb / 40.0);

        double b0d = 1.0, b1d = 0.0, b2d = 0.0;
        double a0d = 1.0, a1d = 0.0, a2d = 0.0;

        switch (type)
        {
            case FilterType::bell:
            {
                b0d = 1.0 + alpha * A;
                b1d = -2.0 * cosw0;
                b2d = 1.0 - alpha * A;
                a0d = 1.0 + alpha / A;
                a1d = -2.0 * cosw0;
                a2d = 1.0 - alpha / A;
                break;
            }

            case FilterType::lowShelf:
            {
                const auto beta = 2.0 * std::sqrt (A) * alpha;
                b0d = A * ((A + 1.0) - (A - 1.0) * cosw0 + beta);
                b1d = 2.0 * A * ((A - 1.0) - (A + 1.0) * cosw0);
                b2d = A * ((A + 1.0) - (A - 1.0) * cosw0 - beta);
                a0d = (A + 1.0) + (A - 1.0) * cosw0 + beta;
                a1d = -2.0 * ((A - 1.0) + (A + 1.0) * cosw0);
                a2d = (A + 1.0) + (A - 1.0) * cosw0 - beta;
                break;
            }

            case FilterType::highShelf:
            {
                const auto beta = 2.0 * std::sqrt (A) * alpha;
                b0d = A * ((A + 1.0) + (A - 1.0) * cosw0 + beta);
                b1d = -2.0 * A * ((A - 1.0) + (A + 1.0) * cosw0);
                b2d = A * ((A + 1.0) + (A - 1.0) * cosw0 - beta);
                a0d = (A + 1.0) - (A - 1.0) * cosw0 + beta;
                a1d = 2.0 * ((A - 1.0) - (A + 1.0) * cosw0);
                a2d = (A + 1.0) - (A - 1.0) * cosw0 - beta;
                break;
            }

            case FilterType::lowCut:
            {
                b0d = (1.0 + cosw0) * 0.5;
                b1d = -(1.0 + cosw0);
                b2d = (1.0 + cosw0) * 0.5;
                a0d = 1.0 + alpha;
                a1d = -2.0 * cosw0;
                a2d = 1.0 - alpha;
                break;
            }

            case FilterType::highCut:
            {
                b0d = (1.0 - cosw0) * 0.5;
                b1d = 1.0 - cosw0;
                b2d = (1.0 - cosw0) * 0.5;
                a0d = 1.0 + alpha;
                a1d = -2.0 * cosw0;
                a2d = 1.0 - alpha;
                break;
            }

            case FilterType::notch:
            {
                b0d = 1.0;
                b1d = -2.0 * cosw0;
                b2d = 1.0;
                a0d = 1.0 + alpha;
                a1d = -2.0 * cosw0;
                a2d = 1.0 - alpha;
                break;
            }

            case FilterType::bandPass:
            {
                b0d = alpha;
                b1d = 0.0;
                b2d = -alpha;
                a0d = 1.0 + alpha;
                a1d = -2.0 * cosw0;
                a2d = 1.0 - alpha;
                break;
            }
        }

        if (std::abs (a0d) < 1.0e-12)
            return c;

        c.b0 = (float) (b0d / a0d);
        c.b1 = (float) (b1d / a0d);
        c.b2 = (float) (b2d / a0d);
        c.a1 = (float) (a1d / a0d);
        c.a2 = (float) (a2d / a0d);

        return c;
    }

    std::complex<double> response (double omega) const noexcept
    {
        const auto z1 = std::polar (1.0, -omega);
        const auto z2 = z1 * z1;

        const auto numerator = (double) b0 + (double) b1 * z1 + (double) b2 * z2;
        const auto denominator = 1.0 + (double) a1 * z1 + (double) a2 * z2;

        if (std::abs (denominator) < 1.0e-15)
            return { 1.0, 0.0 };

        return numerator / denominator;
    }
};

class BiquadState
{
public:
    void reset() noexcept
    {
        x1 = x2 = y1 = y2 = 0.0f;
    }

    float process (float input, const BiquadCoefficients& c) noexcept
    {
        const auto output = c.b0 * input + c.b1 * x1 + c.b2 * x2
                          - c.a1 * y1 - c.a2 * y2;

        x2 = x1;
        x1 = input;
        y2 = y1;
        y1 = output;

        return output;
    }

private:
    float x1 = 0.0f, x2 = 0.0f, y1 = 0.0f, y2 = 0.0f;
};
