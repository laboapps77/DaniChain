#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <memory>

class DynamicEQAudioProcessor;

// Draws the compressor transfer curve and a live input/output/GR readout.
class CompressorCurveComponent final : public juce::Component,
                                       private juce::Timer
{
public:
    explicit CompressorCurveComponent (DynamicEQAudioProcessor& processorToUse);

    void paint (juce::Graphics& g) override;

private:
    void timerCallback() override;

    float decibelsToX (float decibels) const;
    float decibelsToY (float decibels) const;

    DynamicEQAudioProcessor& processor;
};

class CompressorPanel final : public juce::Component
{
public:
    explicit CompressorPanel (DynamicEQAudioProcessor& processorToUse);

    void paint (juce::Graphics& g) override;
    void resized() override;

private:
    void configureKnob (juce::Slider& slider,
                        juce::Label& label,
                        const juce::String& labelText,
                        const juce::String& suffix);
    void updateControlStates();

    DynamicEQAudioProcessor& processor;

    CompressorCurveComponent curve;

    juce::Label titleLabel;
    juce::ToggleButton enabledButton { "ON" };
    juce::ComboBox modeBox;
    juce::ComboBox detectorBox;
    juce::ToggleButton autoMakeupButton { "AUTO" };

    juce::Label thresholdLabel;
    juce::Label ratioLabel;
    juce::Label attackLabel;
    juce::Label releaseLabel;
    juce::Label kneeLabel;
    juce::Label makeupLabel;
    juce::Label mixLabel;
    juce::Label colorAmountLabel;

    juce::Slider thresholdSlider;
    juce::Slider ratioSlider;
    juce::Slider attackSlider;
    juce::Slider releaseSlider;
    juce::Slider kneeSlider;
    juce::Slider makeupSlider;
    juce::Slider mixSlider;
    juce::Slider colorAmountSlider;

    juce::Label colorLabel;
    juce::ToggleButton colorButton { "COLOR" };
    juce::ComboBox colorTypeBox;

    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ComboBoxAttachment = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;

    std::unique_ptr<ButtonAttachment> enabledAttachment;
    std::unique_ptr<ComboBoxAttachment> modeAttachment;
    std::unique_ptr<ComboBoxAttachment> detectorAttachment;
    std::unique_ptr<ButtonAttachment> autoMakeupAttachment;

    std::unique_ptr<SliderAttachment> thresholdAttachment;
    std::unique_ptr<SliderAttachment> ratioAttachment;
    std::unique_ptr<SliderAttachment> attackAttachment;
    std::unique_ptr<SliderAttachment> releaseAttachment;
    std::unique_ptr<SliderAttachment> kneeAttachment;
    std::unique_ptr<SliderAttachment> makeupAttachment;
    std::unique_ptr<SliderAttachment> mixAttachment;

    std::unique_ptr<ButtonAttachment> colorAttachment;
    std::unique_ptr<ComboBoxAttachment> colorTypeAttachment;
    std::unique_ptr<SliderAttachment> colorAmountAttachment;

    bool applyingPreset = false;
};
