#pragma once

#include "PluginProcessor.h"
#include "gui/BandControlPanel.h"
#include "gui/ChainTabButton.h"
#include "gui/CompressorPanel.h"
#include "gui/EQCurveComponent.h"

#include <juce_gui_basics/juce_gui_basics.h>

class DaniChainAudioProcessorEditor final : public juce::AudioProcessorEditor,
                                            private juce::Timer,
                                            public juce::DragAndDropContainer,
                                            private juce::MouseListener
{
public:
    explicit DaniChainAudioProcessorEditor (DaniChainAudioProcessor& processorToUse);
    ~DaniChainAudioProcessorEditor() override;

    void paint (juce::Graphics& g) override;
    void resized() override;

private:
    void timerCallback() override;
    void configureHeaderControls();
    void configureTabs();
    void updateTabLayout();
    void setActiveTab (const juce::String& tabId);
    void setCompressorFirst (bool shouldBeFirst);
    void mouseUp (const juce::MouseEvent& event) override;

    DaniChainAudioProcessor& processor;

    EQCurveComponent curve;
    BandControlPanel bandPanel;
    CompressorPanel compressorPanel;

    ChainTabButton eqTabButton { "eq", "EQ" };
    ChainTabButton compressorTabButton { "compressor", "COMPRESSOR" };

    juce::Label chainOrderLabel;

    juce::String activeTab { "eq" };
    bool lastCompressorFirst = false;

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

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DaniChainAudioProcessorEditor)
};
