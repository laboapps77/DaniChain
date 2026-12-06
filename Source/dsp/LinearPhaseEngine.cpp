#include "LinearPhaseEngine.h"

#include <algorithm>
#include <cmath>
#include <cstring>

LinearPhaseEngine::LinearPhaseEngine()
{
    for (int i = 0; i < firLength; ++i)
    {
        const auto x = (float) i / (float) (firLength - 1);
        window[(size_t) i] = 0.5f - 0.5f * std::cos (2.0f * juce::MathConstants<float>::pi * x);
    }

    reset();
}

void LinearPhaseEngine::prepare (double newSampleRate)
{
    sampleRate = newSampleRate;
    reset();
}

void LinearPhaseEngine::reset()
{
    overlapMid.fill (0.0f);
    overlapSide.fill (0.0f);
    workMid.fill (0.0f);
    workSide.fill (0.0f);
    spectrum.fill (Complex {});
    timeDomain.fill (Complex {});
    responseMid.fill (Complex {});
    responseSide.fill (Complex {});
}

void LinearPhaseEngine::processHop (const float* mid,
                                    const float* side,
                                    float* outMid,
                                    float* outSide,
                                    const std::array<BandProcessor, kNumBands>& bands)
{
    buildFirResponse (0, bands, responseMid);
    buildFirResponse (1, bands, responseSide);

    processChannel (mid, outMid, overlapMid, workMid, responseMid);
    processChannel (side, outSide, overlapSide, workSide, responseSide);
}

void LinearPhaseEngine::buildFirResponse (int channel,
                                          const std::array<BandProcessor, kNumBands>& bands,
                                          std::array<Complex, fftSize / 2 + 1>& destination)
{
    std::array<BiquadCoefficients, kNumBands> bandCoefficients {};
    std::array<bool, kNumBands> bandActive {};

    // The biquad coefficients do not depend on the frequency bin, so compute
    // them once per hop instead of once per bin.
    for (int bandIndex = 0; bandIndex < kNumBands; ++bandIndex)
    {
        const auto& band = bands[(size_t) bandIndex];
        const auto& settings = band.getSettings();

        if (! settings.enabled)
            continue;

        if (channel == 0 && settings.channelMode == ChannelMode::side)
            continue;

        if (channel == 1 && settings.channelMode == ChannelMode::mid)
            continue;

        const auto dynamicGain = band.getDynamicGainDb (channel);
        bandCoefficients[(size_t) bandIndex] = band.getCoefficientsForResponse (channel, dynamicGain);
        bandActive[(size_t) bandIndex] = true;
    }

    for (int bin = 0; bin <= fftSize / 2; ++bin)
    {
        const auto omega = 2.0 * juce::MathConstants<double>::pi * (double) bin / (double) fftSize;

        std::complex<double> response (1.0, 0.0);

        for (int bandIndex = 0; bandIndex < kNumBands; ++bandIndex)
        {
            if (bandActive[(size_t) bandIndex])
                response *= bandCoefficients[(size_t) bandIndex].response (omega);
        }

        // Linear phase: keep only the magnitude of the minimum-phase response
        // and add a symmetric delay. The resulting FIR is symmetric, so its
        // phase is linear (constant group delay of firDelay samples).
        const auto magnitude = std::abs (response);
        response = std::polar (magnitude, -omega * (double) firDelay);

        destination[(size_t) bin] = Complex ((float) response.real(), (float) response.imag());
    }

    // Build a real, conjugate-symmetric spectrum.
    for (int bin = 0; bin < fftSize; ++bin)
    {
        if (bin <= fftSize / 2)
            spectrum[(size_t) bin] = destination[(size_t) bin];
        else
            spectrum[(size_t) bin] = std::conj (destination[(size_t) (fftSize - bin)]);
    }

    spectrum[0] = Complex (spectrum[0].real(), 0.0f);
    spectrum[(size_t) (fftSize / 2)] = Complex (spectrum[(size_t) (fftSize / 2)].real(), 0.0f);

    fft.perform (spectrum.data(), timeDomain.data(), true);

    std::array<float, 2 * fftSize> firWork {};
    for (int i = 0; i < firLength; ++i)
        firWork[(size_t) i] = timeDomain[(size_t) i].real() * window[(size_t) i];

    fft.performRealOnlyForwardTransform (firWork.data(), true);

    for (int bin = 0; bin <= fftSize / 2; ++bin)
        destination[(size_t) bin] = Complex (firWork[(size_t) (2 * bin)],
                                             firWork[(size_t) (2 * bin + 1)]);
}

void LinearPhaseEngine::processChannel (const float* input,
                                        float* output,
                                        std::array<float, fftSize>& overlap,
                                        std::array<float, 2 * fftSize>& fftWork,
                                        const std::array<Complex, fftSize / 2 + 1>& response)
{
    std::fill (fftWork.begin(), fftWork.end(), 0.0f);

    for (int i = 0; i < hopSize; ++i)
        fftWork[(size_t) i] = input[i];

    fft.performRealOnlyForwardTransform (fftWork.data(), true);

    for (int bin = 0; bin <= fftSize / 2; ++bin)
    {
        const auto real = fftWork[(size_t) (2 * bin)];
        const auto imag = fftWork[(size_t) (2 * bin + 1)];
        const auto h = response[(size_t) bin];

        fftWork[(size_t) (2 * bin)] = real * h.real() - imag * h.imag();
        fftWork[(size_t) (2 * bin + 1)] = real * h.imag() + imag * h.real();
    }

    fft.performRealOnlyInverseTransform (fftWork.data());

    for (int i = 0; i < fftSize; ++i)
        overlap[(size_t) i] += fftWork[(size_t) i];

    for (int i = 0; i < hopSize; ++i)
        output[i] = overlap[(size_t) i];

    std::memmove (overlap.data(), overlap.data() + hopSize,
                  (size_t) (fftSize - hopSize) * sizeof (float));
    std::fill (overlap.end() - hopSize, overlap.end(), 0.0f);
}
