#pragma once

#include "PluginProcessor.h"
#include "gui/BandControlPanel.h"
#include "gui/CompressorPanel.h"
#include "gui/EQCurveComponent.h"

#include <juce_gui_basics/juce_gui_basics.h>

class DynamicEQAudioProcessorEditor final : public juce::AudioProcessorEditor,
                                            private juce::Timer
{
public:
    explicit DynamicEQAudioProcessorEditor (DynamicEQAudioProcessor& processorToUse);
    ~DynamicEQAudioProcessorEditor() override;

    void paint (juce::Graphics& g) override;
    void resized() override;

private:
    void timerCallback() override;
    void configureHeaderControls();
    void configureTabs();
    void setActiveTab (bool showCompressorTab);

    DynamicEQAudioProcessor& processor;

    EQCurveComponent curve;
    BandControlPanel bandPanel;
    CompressorPanel compressorPanel;

    juce::TextButton eqTabButton { "EQ" };
    juce::TextButton compressorTabButton { "COMPRESSOR" };

    bool showCompressor = false;

    juce::Label titleLabel;
    juce::Label subtitleLabel;

    juce::ToggleButton bypassButton { "BYPASS" };
    juce::Label bypassLabel;

    juce::ComboBox phaseModeBox;
    juce::Label phaseModeLabel;

    juce::Slider outputGainSlider;
    juce::Label outputGainLabel;

    juce::Slider mixSlider;
    juce::Label mixLabel;

    juce::Label gainReductionLabel;

    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ComboBoxAttachment = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;

    std::unique_ptr<ButtonAttachment> bypassAttachment;
    std::unique_ptr<ComboBoxAttachment> phaseModeAttachment;
    std::unique_ptr<SliderAttachment> outputGainAttachment;
    std::unique_ptr<SliderAttachment> mixAttachment;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DynamicEQAudioProcessorEditor)
};
