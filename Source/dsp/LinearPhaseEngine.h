#pragma once

#include "BandProcessor.h"

#include <juce_dsp/juce_dsp.h>

#include <array>
#include <complex>

class LinearPhaseEngine
{
public:
    static constexpr int hopSize = 256;
    static constexpr int fftOrder = 11;
    static constexpr int fftSize = 1 << fftOrder;
    static constexpr int firLength = hopSize * 2 + 1;
    static constexpr int firDelay = hopSize;
    static constexpr int latency = hopSize + firDelay;

    LinearPhaseEngine();

    void prepare (double sampleRate);
    void reset();

    void processHop (const float* mid,
                     const float* side,
                     float* outMid,
                     float* outSide,
                     const std::array<BandProcessor, kNumBands>& bands);

private:
    using Complex = std::complex<float>;

    void buildFirResponse (int channel,
                           const std::array<BandProcessor, kNumBands>& bands,
                           std::array<Complex, fftSize / 2 + 1>& destination);

    void processChannel (const float* input,
                         float* output,
                         std::array<float, fftSize>& overlap,
                         std::array<float, 2 * fftSize>& fftWork,
                         const std::array<Complex, fftSize / 2 + 1>& response);

    double sampleRate = 44100.0;

    juce::dsp::FFT fft { fftOrder };

    std::array<float, fftSize> overlapMid {};
    std::array<float, fftSize> overlapSide {};
    std::array<float, 2 * fftSize> workMid {};
    std::array<float, 2 * fftSize> workSide {};

    std::array<Complex, fftSize> spectrum {};
    std::array<Complex, fftSize> timeDomain {};
    std::array<Complex, fftSize / 2 + 1> responseMid {};
    std::array<Complex, fftSize / 2 + 1> responseSide {};

    std::array<float, firLength> window {};
};
