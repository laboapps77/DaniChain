#include "CompressorPanel.h"

#include "PluginProcessor.h"

#include <cmath>
#include <initializer_list>
#include <utility>

namespace
{
const juce::Colour panelColour { 0xff12161d };
const juce::Colour plotColour { 0xff0b0f15 };
const juce::Colour borderColour { 0xff252b35 };
const juce::Colour textColour { 0xff9aa6b6 };
const juce::Colour accentColour { 0xff6ee7f9 };
const juce::Colour cutColour { 0xffffb86b };
}

//==============================================================================
CompressorCurveComponent::CompressorCurveComponent (DaniChainAudioProcessor& processorToUse)
    : processor (processorToUse)
{
    setOpaque (false);
    startTimerHz (30);
}

void CompressorCurveComponent::timerCallback()
{
    repaint();
}

float CompressorCurveComponent::decibelsToX (float decibels) const
{
    auto area = getLocalBounds().toFloat().reduced (8.0f);
    area.removeFromRight (38.0f);

    const auto normalised = (juce::jlimit (-60.0f, 0.0f, decibels) + 60.0f) / 60.0f;
    return area.getX() + normalised * area.getWidth();
}

float CompressorCurveComponent::decibelsToY (float decibels) const
{
    auto area = getLocalBounds().toFloat().reduced (8.0f);
    area.removeFromRight (38.0f);

    const auto normalised = (juce::jlimit (-60.0f, 0.0f, decibels) + 60.0f) / 60.0f;
    return area.getBottom() - normalised * area.getHeight();
}

void CompressorCurveComponent::paint (juce::Graphics& g)
{
    auto full = getLocalBounds().toFloat().reduced (8.0f);
    auto meter = full.removeFromRight (32.0f);
    full.removeFromRight (6.0f);

    g.setColour (plotColour);
    g.fillRoundedRectangle (full, 8.0f);

    g.setColour (borderColour);
    g.drawRoundedRectangle (full, 8.0f, 1.0f);

    juce::Rectangle<float> area = full.reduced (1.0f);

    // Grid.
    g.setFont (juce::Font (juce::FontOptions (9.0f)));

    for (const auto db : { -60.0f, -48.0f, -36.0f, -24.0f, -12.0f, 0.0f })
    {
        const auto normalised = (db + 60.0f) / 60.0f;
        const auto x = area.getX() + normalised * area.getWidth();
        const auto y = area.getBottom() - normalised * area.getHeight();

        g.setColour (borderColour.withAlpha (0.55f));
        g.drawVerticalLine ((int) std::round (x), area.getY(), area.getBottom());
        g.drawHorizontalLine ((int) std::round (y), area.getX(), area.getRight());

        if (db == -60.0f || db == -36.0f || db == -12.0f || db == 0.0f)
        {
            g.setColour (textColour.withAlpha (0.7f));
            g.drawText (juce::String ((int) db),
                        juce::Rectangle<float> (x - 14.0f, area.getBottom() + 2.0f, 28.0f, 12.0f),
                        juce::Justification::centred,
                        false);
        }
    }

    // Unity line.
    const float dash[] { 4.0f, 4.0f };
    g.setColour (textColour.withAlpha (0.35f));
    g.drawDashedLine ({ area.getX(), area.getBottom(), area.getRight(), area.getY() }, dash, 2, 1.0f);

    const auto settings = processor.getCompressorSettings();
    const auto knee = Compressor::getEffectiveKneeDb (settings);
    const auto active = settings.enabled;
    const auto curveColour = active ? accentColour : textColour.withAlpha (0.45f);

    // Threshold marker.
    const auto thresholdX = area.getX() + (juce::jlimit (-60.0f, 0.0f, settings.thresholdDb) + 60.0f) / 60.0f * area.getWidth();
    g.setColour (cutColour.withAlpha (0.5f));
    g.drawDashedLine ({ thresholdX, area.getY(), thresholdX, area.getBottom() }, dash, 2, 1.0f);

    // Transfer curve, using exactly the same gain computer as the DSP.
    constexpr int points = 160;
    juce::Path curvePath;

    for (int i = 0; i < points; ++i)
    {
        const auto inputDb = -60.0f + 60.0f * (float) i / (float) (points - 1);
        const auto reduction = Compressor::computeGainReductionDb (inputDb,
                                                                   settings.thresholdDb,
                                                                   settings.ratio,
                                                                   knee);
        const auto outputDb = inputDb - reduction;
        const auto normalisedIn = (inputDb + 60.0f) / 60.0f;
        const auto normalisedOut = (juce::jlimit (-60.0f, 0.0f, outputDb) + 60.0f) / 60.0f;
        const auto x = area.getX() + normalisedIn * area.getWidth();
        const auto y = area.getBottom() - normalisedOut * area.getHeight();

        if (i == 0)
            curvePath.startNewSubPath (x, y);
        else
            curvePath.lineTo (x, y);
    }

    g.setColour (curveColour.withAlpha (0.16f));
    g.strokePath (curvePath, juce::PathStrokeType (6.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (curveColour);
    g.strokePath (curvePath, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // Live input/output point.
    const auto inputLevel = processor.getCompressorInputLevelDb();
    const auto reduction = processor.getCompressorGainReduction();

    if (active && inputLevel > -59.5f)
    {
        const auto clampedInput = juce::jlimit (-60.0f, 0.0f, inputLevel);
        const auto outputDb = inputLevel - reduction;
        const auto x = decibelsToX (clampedInput);
        const auto y = decibelsToY (outputDb);

        g.setColour (cutColour.withAlpha (0.30f));
        g.drawLine (x, y, x, area.getBottom(), 1.0f);

        g.setColour (cutColour.withAlpha (0.30f));
        g.fillEllipse (x - 8.0f, y - 8.0f, 16.0f, 16.0f);

        g.setColour (cutColour);
        g.fillEllipse (x - 4.0f, y - 4.0f, 8.0f, 8.0f);

        g.setColour (juce::Colours::white.withAlpha (0.8f));
        g.drawEllipse (x - 4.0f, y - 4.0f, 8.0f, 8.0f, 1.0f);
    }

    g.setFont (juce::Font (juce::FontOptions (9.5f, juce::Font::bold)));
    g.setColour (active ? textColour.brighter (0.2f) : textColour.withAlpha (0.55f));
    g.drawText (active ? "IN " + juce::String (inputLevel, 1)
                             + "  OUT " + juce::String (inputLevel - reduction, 1)
                             + "  GR " + juce::String (reduction, 1) + " dB"
                       : "COMPRESSOR OFF",
                area.reduced (6.0f).removeFromTop (14.0f),
                juce::Justification::centredLeft,
                false);

    // Gain-reduction meter.
    g.setColour (plotColour);
    g.fillRoundedRectangle (meter, 6.0f);
    g.setColour (borderColour);
    g.drawRoundedRectangle (meter, 6.0f, 1.0f);

    auto meterText = meter.removeFromBottom (26.0f);
    auto bar = meter.reduced (6.0f, 6.0f);

    g.setColour (juce::Colour (0xff090c10));
    g.fillRoundedRectangle (bar, 4.0f);

    const auto amount = juce::jlimit (0.0f, 1.0f, reduction / 24.0f);

    if (amount > 0.001f)
    {
        g.setColour (cutColour.withAlpha (0.85f));
        g.fillRoundedRectangle (bar.withHeight (bar.getHeight() * amount), 4.0f);
    }

    g.setColour (borderColour);
    g.drawRoundedRectangle (bar, 4.0f, 1.0f);

    g.setColour (textColour);
    g.setFont (juce::Font (juce::FontOptions (8.5f, juce::Font::bold)));
    g.drawText ("GR", meterText.removeFromTop (11.0f), juce::Justification::centred, false);

    g.setColour (reduction > 0.05f ? cutColour : textColour);
    g.setFont (juce::Font (juce::FontOptions (9.5f, juce::Font::bold)));
    g.drawText (juce::String (reduction, 1), meterText, juce::Justification::centred, false);
}

//==============================================================================
CompressorPanel::CompressorPanel (DaniChainAudioProcessor& processorToUse)
    : processor (processorToUse),
      curve (processorToUse)
{
    setOpaque (false);

    addAndMakeVisible (curve);

    titleLabel.setText ("COMPRESSOR", juce::dontSendNotification);
    titleLabel.setFont (juce::Font (juce::FontOptions (13.0f, juce::Font::bold)));
    titleLabel.setColour (juce::Label::textColourId, juce::Colours::white);
    titleLabel.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (titleLabel);

    enabledButton.setColour (juce::ToggleButton::textColourId, textColour);
    enabledButton.setColour (juce::ToggleButton::tickColourId, accentColour);
    enabledButton.onClick = [this] { updateControlStates(); };
    addAndMakeVisible (enabledButton);

    modeBox.addItemList (getCompressorModeNames(), 1);
    modeBox.setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xff0d1117));
    modeBox.setColour (juce::ComboBox::outlineColourId, borderColour);
    modeBox.setColour (juce::ComboBox::textColourId, textColour);
    modeBox.setColour (juce::ComboBox::arrowColourId, accentColour);
    modeBox.setTooltip ("Instrument character preset");
    modeBox.onChange = [this]
    {
        if (applyingPreset)
            return;

        const auto index = modeBox.getSelectedItemIndex();

        if (index < 0)
            return;

        const juce::ScopedValueSetter<bool> guard (applyingPreset, true);
        processor.applyCompressorModeDefaults (index);
        updateControlStates();
    };
    addAndMakeVisible (modeBox);

    detectorBox.addItemList ({ "Peak", "RMS" }, 1);
    detectorBox.setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xff0d1117));
    detectorBox.setColour (juce::ComboBox::outlineColourId, borderColour);
    detectorBox.setColour (juce::ComboBox::textColourId, textColour);
    detectorBox.setColour (juce::ComboBox::arrowColourId, accentColour);
    addAndMakeVisible (detectorBox);

    autoMakeupButton.setColour (juce::ToggleButton::textColourId, textColour);
    autoMakeupButton.setColour (juce::ToggleButton::tickColourId, accentColour);
    autoMakeupButton.setTooltip ("Automatic makeup gain");
    addAndMakeVisible (autoMakeupButton);

    configureKnob (thresholdSlider, thresholdLabel, "THRESHOLD", "dB");
    configureKnob (ratioSlider, ratioLabel, "RATIO", ":1");
    configureKnob (attackSlider, attackLabel, "ATTACK", "ms");
    configureKnob (releaseSlider, releaseLabel, "RELEASE", "ms");
    configureKnob (kneeSlider, kneeLabel, "KNEE", "dB");
    configureKnob (makeupSlider, makeupLabel, "MAKEUP", "dB");
    configureKnob (mixSlider, mixLabel, "MIX", "%");
    configureKnob (colorAmountSlider, colorAmountLabel, "AMOUNT", "%");

    colorLabel.setText ("ANALOG COLOR", juce::dontSendNotification);
    colorLabel.setFont (juce::Font (juce::FontOptions (10.0f, juce::Font::bold)));
    colorLabel.setColour (juce::Label::textColourId, textColour);
    colorLabel.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (colorLabel);

    colorButton.setColour (juce::ToggleButton::textColourId, textColour);
    colorButton.setColour (juce::ToggleButton::tickColourId, cutColour);
    colorButton.onClick = [this] { updateControlStates(); };
    addAndMakeVisible (colorButton);

    colorTypeBox.addItemList (getAnalogColorTypeNames(), 1);
    colorTypeBox.setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xff0d1117));
    colorTypeBox.setColour (juce::ComboBox::outlineColourId, borderColour);
    colorTypeBox.setColour (juce::ComboBox::textColourId, textColour);
    colorTypeBox.setColour (juce::ComboBox::arrowColourId, cutColour);
    addAndMakeVisible (colorTypeBox);

    enabledAttachment = std::make_unique<ButtonAttachment> (processor.parameters, "comp_enabled", enabledButton);
    modeAttachment = std::make_unique<ComboBoxAttachment> (processor.parameters, "comp_mode", modeBox);
    detectorAttachment = std::make_unique<ComboBoxAttachment> (processor.parameters, "comp_detector", detectorBox);
    autoMakeupAttachment = std::make_unique<ButtonAttachment> (processor.parameters, "comp_auto_makeup", autoMakeupButton);

    thresholdAttachment = std::make_unique<SliderAttachment> (processor.parameters, "comp_threshold", thresholdSlider);
    ratioAttachment = std::make_unique<SliderAttachment> (processor.parameters, "comp_ratio", ratioSlider);
    attackAttachment = std::make_unique<SliderAttachment> (processor.parameters, "comp_attack", attackSlider);
    releaseAttachment = std::make_unique<SliderAttachment> (processor.parameters, "comp_release", releaseSlider);
    kneeAttachment = std::make_unique<SliderAttachment> (processor.parameters, "comp_knee", kneeSlider);
    makeupAttachment = std::make_unique<SliderAttachment> (processor.parameters, "comp_makeup", makeupSlider);
    mixAttachment = std::make_unique<SliderAttachment> (processor.parameters, "comp_mix", mixSlider);

    colorAttachment = std::make_unique<ButtonAttachment> (processor.parameters, "comp_color_enabled", colorButton);
    colorTypeAttachment = std::make_unique<ComboBoxAttachment> (processor.parameters, "comp_color_type", colorTypeBox);
    colorAmountAttachment = std::make_unique<SliderAttachment> (processor.parameters, "comp_color_amount", colorAmountSlider);

    updateControlStates();
}

void CompressorPanel::configureKnob (juce::Slider& slider,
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

void CompressorPanel::paint (juce::Graphics& g)
{
    g.setColour (panelColour);
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 10.0f);

    g.setColour (borderColour);
    g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (0.5f), 10.0f, 1.0f);
}

void CompressorPanel::resized()
{
    auto area = getLocalBounds().reduced (14, 10);
    auto top = area.removeFromTop (30);

    titleLabel.setBounds (top.removeFromLeft (150));
    enabledButton.setBounds (top.removeFromLeft (64).reduced (2, 2));
    top.removeFromLeft (6);
    modeBox.setBounds (top.removeFromLeft (150).reduced (0, 1));
    top.removeFromLeft (6);
    detectorBox.setBounds (top.removeFromLeft (100).reduced (0, 1));
    top.removeFromLeft (6);
    autoMakeupButton.setBounds (top.removeFromLeft (88).reduced (2, 2));

    area.removeFromTop (8);

    auto left = area.removeFromLeft (juce::jmax (300, (int) (area.getWidth() * 0.46f)));
    curve.setBounds (left);
    area.removeFromLeft (12);

    auto colorRow = area.removeFromBottom (30);
    area.removeFromBottom (6);

    colorLabel.setBounds (colorRow.removeFromLeft (110).withTrimmedRight (6));
    colorButton.setBounds (colorRow.removeFromLeft (80).reduced (2, 2));
    colorRow.removeFromLeft (6);
    colorTypeBox.setBounds (colorRow.removeFromLeft (140).reduced (0, 3));

    const auto knobWidth = juce::jmax (1, area.getWidth() / 4);
    auto row1 = area.removeFromTop (area.getHeight() / 2);
    auto row2 = area;

    auto placeRow = [knobWidth] (juce::Rectangle<int> row,
                                 std::initializer_list<std::pair<juce::Label*, juce::Slider*>> items)
    {
        for (auto& item : items)
        {
            auto cell = row.removeFromLeft (knobWidth).reduced (4, 0);
            item.first->setBounds (cell.removeFromTop (16));
            item.second->setBounds (cell);
        }
    };

    placeRow (row1, { { &thresholdLabel, &thresholdSlider },
                      { &ratioLabel, &ratioSlider },
                      { &attackLabel, &attackSlider },
                      { &releaseLabel, &releaseSlider } });

    placeRow (row2, { { &kneeLabel, &kneeSlider },
                      { &makeupLabel, &makeupSlider },
                      { &mixLabel, &mixSlider },
                      { &colorAmountLabel, &colorAmountSlider } });
}

void CompressorPanel::updateControlStates()
{
    const auto compressorOn = enabledButton.getToggleState();

    thresholdSlider.setEnabled (compressorOn);
    ratioSlider.setEnabled (compressorOn);
    attackSlider.setEnabled (compressorOn);
    releaseSlider.setEnabled (compressorOn);
    kneeSlider.setEnabled (compressorOn);
    makeupSlider.setEnabled (compressorOn);
    mixSlider.setEnabled (compressorOn);

    thresholdLabel.setEnabled (compressorOn);
    ratioLabel.setEnabled (compressorOn);
    attackLabel.setEnabled (compressorOn);
    releaseLabel.setEnabled (compressorOn);
    kneeLabel.setEnabled (compressorOn);
    makeupLabel.setEnabled (compressorOn);
    mixLabel.setEnabled (compressorOn);

    detectorBox.setEnabled (compressorOn);
    autoMakeupButton.setEnabled (compressorOn);

    const auto colorOn = colorButton.getToggleState();

    colorTypeBox.setEnabled (colorOn);
    colorAmountSlider.setEnabled (colorOn);
    colorAmountLabel.setEnabled (colorOn);
}
