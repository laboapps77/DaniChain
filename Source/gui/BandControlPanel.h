#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <memory>

class DaniChainAudioProcessor;

class BandControlPanel final : public juce::Component,
                               private juce::Timer
{
public:
    explicit BandControlPanel (DaniChainAudioProcessor& processorToUse);

    void setBand (int band);
    int getBand() const noexcept { return currentBand; }

    void paint (juce::Graphics& g) override;
    void resized() override;

private:
    void timerCallback() override;
    void configureSlider (juce::Slider& slider,
                          juce::Label& label,
                          const juce::String& labelText,
                          const juce::String& suffix);
    void rebuildAttachments();
    void updateControlStates();

    DaniChainAudioProcessor& processor;
    int currentBand = 0;

    juce::Label bandLabel;
    juce::ToggleButton enabledButton { "ON" };
    juce::ToggleButton dynamicButton { "DYNAMIC" };
    juce::ComboBox typeBox;
    juce::ComboBox channelBox;

    juce::Label frequencyLabel;
    juce::Label gainLabel;
    juce::Label qLabel;
    juce::Label thresholdLabel;
    juce::Label rangeLabel;
    juce::Label attackLabel;
    juce::Label releaseLabel;

    juce::Slider frequencySlider;
    juce::Slider gainSlider;
    juce::Slider qSlider;
    juce::Slider thresholdSlider;
    juce::Slider rangeSlider;
    juce::Slider attackSlider;
    juce::Slider releaseSlider;

    juce::Rectangle<int> gainReductionArea;
    float shownGainDb = 0.0f;

    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ComboBoxAttachment = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;

    std::unique_ptr<SliderAttachment> frequencyAttachment;
    std::unique_ptr<SliderAttachment> gainAttachment;
    std::unique_ptr<SliderAttachment> qAttachment;
    std::unique_ptr<SliderAttachment> thresholdAttachment;
    std::unique_ptr<SliderAttachment> rangeAttachment;
    std::unique_ptr<SliderAttachment> attackAttachment;
    std::unique_ptr<SliderAttachment> releaseAttachment;

    std::unique_ptr<ComboBoxAttachment> typeAttachment;
    std::unique_ptr<ComboBoxAttachment> channelAttachment;

    std::unique_ptr<ButtonAttachment> enabledAttachment;
    std::unique_ptr<ButtonAttachment> dynamicAttachment;
};
