#include "BandControlPanel.h"

#include "PluginProcessor.h"

namespace
{
juce::Colour panelColour { 0xff12161d };
juce::Colour borderColour { 0xff252b35 };
juce::Colour textColour { 0xff9aa6b6 };
juce::Colour accentColour { 0xff6ee7f9 };
}

BandControlPanel::BandControlPanel (DynamicEQAudioProcessor& processorToUse)
    : processor (processorToUse)
{
    setOpaque (false);

    bandLabel.setFont (juce::Font (juce::FontOptions (14.0f, juce::Font::bold)));
    bandLabel.setColour (juce::Label::textColourId, juce::Colours::white);
    addAndMakeVisible (bandLabel);

    enabledButton.setColour (juce::ToggleButton::textColourId, textColour);
    enabledButton.setColour (juce::ToggleButton::tickColourId, accentColour);
    addAndMakeVisible (enabledButton);

    dynamicButton.setColour (juce::ToggleButton::textColourId, textColour);
    dynamicButton.setColour (juce::ToggleButton::tickColourId, accentColour);
    dynamicButton.onClick = [this] { updateControlStates(); };
    addAndMakeVisible (dynamicButton);

    typeBox.addItemList (getFilterTypeNames(), 1);
    typeBox.setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xff0d1117));
    typeBox.setColour (juce::ComboBox::outlineColourId, borderColour);
    typeBox.setColour (juce::ComboBox::textColourId, textColour);
    typeBox.setColour (juce::ComboBox::arrowColourId, accentColour);
    typeBox.onChange = [this] { updateControlStates(); };
    addAndMakeVisible (typeBox);

    channelBox.addItemList (getChannelModeNames(), 1);
    channelBox.setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xff0d1117));
    channelBox.setColour (juce::ComboBox::outlineColourId, borderColour);
    channelBox.setColour (juce::ComboBox::textColourId, textColour);
    channelBox.setColour (juce::ComboBox::arrowColourId, accentColour);
    addAndMakeVisible (channelBox);

    configureSlider (frequencySlider, frequencyLabel, "FREQ", "Hz");
    configureSlider (gainSlider, gainLabel, "GAIN", "dB");
    configureSlider (qSlider, qLabel, "Q", {});
    configureSlider (thresholdSlider, thresholdLabel, "THRESH", "dB");
    configureSlider (rangeSlider, rangeLabel, "RANGE", "dB");
    configureSlider (attackSlider, attackLabel, "ATTACK", "ms");
    configureSlider (releaseSlider, releaseLabel, "RELEASE", "ms");

    setBand (0);
}

void BandControlPanel::setBand (int band)
{
    currentBand = juce::jlimit (0, kNumBands - 1, band);
    bandLabel.setText ("BAND " + juce::String (currentBand + 1), juce::dontSendNotification);

    rebuildAttachments();
    updateControlStates();
    repaint();
}

void BandControlPanel::paint (juce::Graphics& g)
{
    g.setColour (panelColour);
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 10.0f);

    g.setColour (borderColour);
    g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (0.5f), 10.0f, 1.0f);
}

void BandControlPanel::resized()
{
    auto area = getLocalBounds().reduced (14, 10);
    auto top = area.removeFromTop (28);

    bandLabel.setBounds (top.removeFromLeft (72));
    enabledButton.setBounds (top.removeFromLeft (62).reduced (2, 2));
    typeBox.setBounds (top.removeFromLeft (150).reduced (2, 1));
    channelBox.setBounds (top.removeFromLeft (125).reduced (2, 1));
    dynamicButton.setBounds (top.removeFromLeft (112).reduced (2, 2));

    area.removeFromTop (6);

    const auto knobWidth = area.getWidth() / 7;

    auto place = [&area, knobWidth] (juce::Label& label, juce::Slider& slider)
    {
        auto cell = area.removeFromLeft (knobWidth).reduced (5, 0);
        label.setBounds (cell.removeFromTop (16));
        slider.setBounds (cell);
    };

    place (frequencyLabel, frequencySlider);
    place (gainLabel, gainSlider);
    place (qLabel, qSlider);
    place (thresholdLabel, thresholdSlider);
    place (rangeLabel, rangeSlider);
    place (attackLabel, attackSlider);
    place (releaseLabel, releaseSlider);
}

void BandControlPanel::configureSlider (juce::Slider& slider,
                                        juce::Label& label,
                                        const juce::String& labelText,
                                        const juce::String& suffix)
{
    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 74, 18);
    slider.setColour (juce::Slider::rotarySliderFillColourId, accentColour);
    slider.setColour (juce::Slider::rotarySliderOutlineColourId, juce::Colour (0xff303846));
    slider.setColour (juce::Slider::thumbColourId, juce::Colours::white);
    slider.setColour (juce::Slider::textBoxTextColourId, textColour);
    slider.setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    slider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);

    if (suffix.isNotEmpty())
        slider.setTextValueSuffix (" " + suffix);

    addAndMakeVisible (slider);

    label.setText (labelText, juce::dontSendNotification);
    label.setFont (juce::Font (juce::FontOptions (10.0f, juce::Font::bold)));
    label.setColour (juce::Label::textColourId, textColour);
    label.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (label);
}

void BandControlPanel::rebuildAttachments()
{
    frequencyAttachment.reset();
    gainAttachment.reset();
    qAttachment.reset();
    thresholdAttachment.reset();
    rangeAttachment.reset();
    attackAttachment.reset();
    releaseAttachment.reset();
    typeAttachment.reset();
    channelAttachment.reset();
    enabledAttachment.reset();
    dynamicAttachment.reset();

    auto id = [this] (const juce::String& parameterName)
    {
        return processor.getBandParamID (currentBand, parameterName);
    };

    enabledAttachment = std::make_unique<ButtonAttachment> (processor.parameters, id ("enabled"), enabledButton);
    dynamicAttachment = std::make_unique<ButtonAttachment> (processor.parameters, id ("dynamic"), dynamicButton);

    typeAttachment = std::make_unique<ComboBoxAttachment> (processor.parameters, id ("type"), typeBox);
    channelAttachment = std::make_unique<ComboBoxAttachment> (processor.parameters, id ("channel"), channelBox);

    frequencyAttachment = std::make_unique<SliderAttachment> (processor.parameters, id ("frequency"), frequencySlider);
    gainAttachment = std::make_unique<SliderAttachment> (processor.parameters, id ("gain"), gainSlider);
    qAttachment = std::make_unique<SliderAttachment> (processor.parameters, id ("q"), qSlider);
    thresholdAttachment = std::make_unique<SliderAttachment> (processor.parameters, id ("threshold"), thresholdSlider);
    rangeAttachment = std::make_unique<SliderAttachment> (processor.parameters, id ("range"), rangeSlider);
    attackAttachment = std::make_unique<SliderAttachment> (processor.parameters, id ("attack"), attackSlider);
    releaseAttachment = std::make_unique<SliderAttachment> (processor.parameters, id ("release"), releaseSlider);
}

void BandControlPanel::updateControlStates()
{
    const auto dynamicEnabled = dynamicButton.getToggleState();

    thresholdSlider.setEnabled (dynamicEnabled);
    rangeSlider.setEnabled (dynamicEnabled);
    attackSlider.setEnabled (dynamicEnabled);
    releaseSlider.setEnabled (dynamicEnabled);

    thresholdLabel.setEnabled (dynamicEnabled);
    rangeLabel.setEnabled (dynamicEnabled);
    attackLabel.setEnabled (dynamicEnabled);
    releaseLabel.setEnabled (dynamicEnabled);

    const auto type = typeBox.getSelectedItemIndex();
    const auto gainEnabled = type == 0 || type == 1 || type == 2;

    gainSlider.setEnabled (gainEnabled);
    gainLabel.setEnabled (gainEnabled);
}
