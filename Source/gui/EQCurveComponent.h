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
    void mouseDoubleClick (const juce::MouseEvent& event) override;
    void mouseWheelMove (const juce::MouseEvent& event,
                         const juce::MouseWheelDetails& wheel) override;

private:
    void timerCallback() override;

    juce::Rectangle<float> getPlotBounds() const;
    float frequencyToX (float frequency) const;
    float xToFrequency (float x) const;
    float decibelsToY (float decibels) const;
    float yToDecibels (float y) const;
    float spectrumDbToY (float decibels) const;

    juce::Point<float> getBandPosition (int band) const;
    int findBandAt (juce::Point<float> position) const;
    int findFirstFreeBand() const;
    juce::Colour getBandColour (int band) const;

    static constexpr int curvePoints = 512;
    static constexpr int spectrumBins = 1024;

    DynamicEQAudioProcessor& processor;
    int selectedBand = 0;
    int draggingBand = -1;

    std::array<float, spectrumBins> inputSpectrum {};
    std::array<float, spectrumBins> outputSpectrum {};
    std::array<float, curvePoints> curveValues {};
};
