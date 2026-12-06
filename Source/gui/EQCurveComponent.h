#pragma once

#include "dsp/BandSettings.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <array>
#include <functional>
#include <vector>

class DynamicEQAudioProcessor;

class EQCurveComponent final : public juce::Component,
                               private juce::Timer
{
public:
    explicit EQCurveComponent (DynamicEQAudioProcessor& processorToUse);

    void setSelectedBand (int band);
    int getSelectedBand() const noexcept { return selectedBand; }

    std::function<void (int)> onBandSelected;

    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& event) override;
    void mouseDrag (const juce::MouseEvent& event) override;
    void mouseUp (const juce::MouseEvent& event) override;
    void mouseMove (const juce::MouseEvent& event) override;
    void mouseExit (const juce::MouseEvent& event) override;
    void mouseDoubleClick (const juce::MouseEvent& event) override;
    void mouseWheelMove (const juce::MouseEvent& event,
                         const juce::MouseWheelDetails& wheel) override;

private:
    enum class DragMode
    {
        none,
        band,
        range,
        threshold,
        attack,
        release
    };

    // Geometry of the floating dynamic controls for the selected band.
    struct DynamicOverlay
    {
        bool valid = false;
        juce::Rectangle<float> panel;
        juce::Rectangle<float> thresholdCell;
        juce::Rectangle<float> rangeCell;
        juce::Rectangle<float> attackCell;
        juce::Rectangle<float> releaseCell;
        juce::Point<float> rangeHandle;
        float thresholdY = 0.0f;
        float liveGainDb = 0.0f;
    };

    // Coefficients and cached state for one band, recomputed once per paint.
    struct BandCurve
    {
        BandSettings settings;
        BiquadCoefficients staticCoefficients;
        BiquadCoefficients dynamicCoefficients;
        juce::Point<float> node;
        float liveGainDb = 0.0f;
        bool active = false;
        bool dynamicActive = false;
        bool hasDynamicRange = false;
    };

    void timerCallback() override;

    juce::Rectangle<float> getPlotBounds() const;
    float frequencyToX (float frequency) const;
    float xToFrequency (float x) const;
    float decibelsToY (float decibels) const;
    float yToDecibels (float y) const;
    float yToDecibelsUnclamped (float y) const;
    float spectrumDbToY (float decibels) const;
    float spectrumYToDecibels (float y) const;

    juce::Point<float> getBandPosition (int band) const;
    int findBandAt (juce::Point<float> position) const;
    int findFirstFreeBand() const;
    juce::Colour getBandColour (int band) const;

    DynamicOverlay getDynamicOverlay() const;
    juce::Rectangle<float> getDynamicPanelBounds (juce::Point<float> node) const;

    static constexpr int curvePoints = 512;
    static constexpr int spectrumBins = 1024;

    DynamicEQAudioProcessor& processor;
    int selectedBand = 0;
    DragMode dragMode = DragMode::none;
    int draggingBand = -1;
    int hoverControl = 0;
    bool dragRelative = false;
    float dragStartY = 0.0f;
    float dragStartValue = 0.0f;

    std::array<float, spectrumBins> inputSpectrum {};
    std::array<float, spectrumBins> outputSpectrum {};
    std::array<float, curvePoints> curveValues {};
    std::array<float, curvePoints> dynamicCurveValues {};
};
