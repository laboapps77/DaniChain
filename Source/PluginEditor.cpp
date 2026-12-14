#include "PluginEditor.h"

#include <cmath>

namespace
{
const juce::Colour appBackground { 0xff0b0d11 };
const juce::Colour headerBackground { 0xff12161d };
const juce::Colour borderColour { 0xff252b35 };
const juce::Colour textColour { 0xff9aa6b6 };
const juce::Colour accentColour { 0xff6ee7f9 };
const juce::Colour cutColour { 0xffffb86b };
const juce::Colour boostColour { 0xff5ee6a8 };
}

DaniChainAudioProcessorEditor::DaniChainAudioProcessorEditor (DaniChainAudioProcessor& processorToUse)
    : AudioProcessorEditor (&processorToUse),
      processor (processorToUse),
      curve (processorToUse),
      bandPanel (processorToUse),
      compressorPanel (processorToUse)
{
    setLookAndFeel (nullptr);
    setOpaque (true);

    addAndMakeVisible (curve);
    addAndMakeVisible (bandPanel);
    addAndMakeVisible (compressorPanel);

    curve.onBandSelected = [this] (int band)
    {
        bandPanel.setBand (band);
        timerCallback();
    };

    configureHeaderControls();

    bypassAttachment = std::make_unique<ButtonAttachment> (processor.parameters, "bypass", bypassButton);
    phaseModeAttachment = std::make_unique<ComboBoxAttachment> (processor.parameters, "phase_mode", phaseModeBox);
    outputGainAttachment = std::make_unique<SliderAttachment> (processor.parameters, "output_gain", outputGainSlider);
    mixAttachment = std::make_unique<SliderAttachment> (processor.parameters, "mix", mixSlider);

    bandPanel.setBand (curve.getSelectedBand());

    configureTabs();
    setActiveTab ("eq");
    lastCompressorFirst = processor.isCompressorFirst();
    updateTabLayout();

    setResizable (true, true);
    setResizeLimits (900, 600, 2000, 1400);
    setSize (1180, 760);

    startTimerHz (24);
}

DaniChainAudioProcessorEditor::~DaniChainAudioProcessorEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void DaniChainAudioProcessorEditor::configureHeaderControls()
{
    titleLabel.setText ("DaniChain", juce::dontSendNotification);
    titleLabel.setFont (juce::Font (juce::FontOptions (26.0f, juce::Font::bold)));
    titleLabel.setColour (juce::Label::textColourId, juce::Colours::white);
    titleLabel.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (titleLabel);

    subtitleLabel.setText ("24-band dynamic EQ + compressor  -  M/S  -  linear phase",
                           juce::dontSendNotification);
    subtitleLabel.setFont (juce::Font (juce::FontOptions (11.0f)));
    subtitleLabel.setColour (juce::Label::textColourId, textColour);
    subtitleLabel.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (subtitleLabel);

    bypassButton.setColour (juce::ToggleButton::textColourId, textColour);
    bypassButton.setColour (juce::ToggleButton::tickColourId, accentColour);
    bypassButton.setColour (juce::ToggleButton::tickDisabledColourId, borderColour);
    addAndMakeVisible (bypassButton);

    phaseModeBox.addItemList ({ "Minimum Phase", "Linear Phase" }, 1);
    phaseModeBox.setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xff0d1117));
    phaseModeBox.setColour (juce::ComboBox::outlineColourId, borderColour);
    phaseModeBox.setColour (juce::ComboBox::textColourId, textColour);
    phaseModeBox.setColour (juce::ComboBox::arrowColourId, accentColour);
    addAndMakeVisible (phaseModeBox);

    phaseModeLabel.setText ("PHASE", juce::dontSendNotification);
    phaseModeLabel.setFont (juce::Font (juce::FontOptions (10.0f, juce::Font::bold)));
    phaseModeLabel.setColour (juce::Label::textColourId, textColour);
    phaseModeLabel.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (phaseModeLabel);

    auto configureHeaderSlider = [this] (juce::Slider& slider, juce::Label& label, const juce::String& text)
    {
        slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 68, 16);
        slider.setColour (juce::Slider::rotarySliderFillColourId, accentColour);
        slider.setColour (juce::Slider::rotarySliderOutlineColourId, juce::Colour (0xff303846));
        slider.setColour (juce::Slider::thumbColourId, juce::Colours::white);
        slider.setColour (juce::Slider::textBoxTextColourId, textColour);
        slider.setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
        slider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        addAndMakeVisible (slider);

        label.setText (text, juce::dontSendNotification);
        label.setFont (juce::Font (juce::FontOptions (10.0f, juce::Font::bold)));
        label.setColour (juce::Label::textColourId, textColour);
        label.setJustificationType (juce::Justification::centred);
        addAndMakeVisible (label);
    };

    configureHeaderSlider (outputGainSlider, outputGainLabel, "OUTPUT");
    configureHeaderSlider (mixSlider, mixLabel, "MIX");

    outputGainSlider.setTextValueSuffix (" dB");
    mixSlider.setTextValueSuffix (" %");

    gainReductionLabel.setFont (juce::Font (juce::FontOptions (11.0f, juce::Font::bold)));
    gainReductionLabel.setColour (juce::Label::textColourId, accentColour);
    gainReductionLabel.setJustificationType (juce::Justification::centredRight);
    addAndMakeVisible (gainReductionLabel);
}

void DaniChainAudioProcessorEditor::configureTabs()
{
    eqTabButton.onClick = [this] { setActiveTab ("eq"); };
    compressorTabButton.onClick = [this] { setActiveTab ("compressor"); };

    eqTabButton.onTabDropped = [this] (const juce::String& draggedId)
    {
        if (draggedId == "compressor")
            setCompressorFirst (true);
    };

    compressorTabButton.onTabDropped = [this] (const juce::String& draggedId)
    {
        if (draggedId == "eq")
            setCompressorFirst (false);
    };

    addAndMakeVisible (eqTabButton);
    addAndMakeVisible (compressorTabButton);

    chainOrderLabel.setText ("Cadena: EQ -> COMPRESSOR  (clica o arrossega per canviar)", juce::dontSendNotification);
    chainOrderLabel.setFont (juce::Font (juce::FontOptions (11.0f)));
    chainOrderLabel.setColour (juce::Label::textColourId, textColour);
    chainOrderLabel.setJustificationType (juce::Justification::centredLeft);
    chainOrderLabel.setInterceptsMouseClicks (true, false);
    chainOrderLabel.addMouseListener (this, false);
    addAndMakeVisible (chainOrderLabel);
}

void DaniChainAudioProcessorEditor::setActiveTab (const juce::String& tabId)
{
    activeTab = tabId;

    const auto showCompressorTab = (activeTab == "compressor");

    curve.setVisible (! showCompressorTab);
    bandPanel.setVisible (! showCompressorTab);
    compressorPanel.setVisible (showCompressorTab);

    eqTabButton.setActive (! showCompressorTab);
    compressorTabButton.setActive (showCompressorTab);

    resized();
    repaint();
}

void DaniChainAudioProcessorEditor::setCompressorFirst (bool shouldBeFirst)
{
    if (auto* parameter = processor.parameters.getParameter ("chain_order"))
    {
        parameter->beginChangeGesture();
        parameter->setValueNotifyingHost (parameter->convertTo0to1 (shouldBeFirst ? 1.0f : 0.0f));
        parameter->endChangeGesture();
    }

    updateTabLayout();
    repaint();
}

void DaniChainAudioProcessorEditor::updateTabLayout()
{
    auto bounds = getLocalBounds().reduced (14);
    bounds.removeFromTop (82);
    bounds.removeFromTop (10);

    auto tabs = bounds.removeFromTop (34);
    const bool compressorFirst = processor.isCompressorFirst();

    auto placeTab = [&tabs] (juce::Component& tab, int width)
    {
        tab.setBounds (tabs.removeFromLeft (width).reduced (2, 2));
        tabs.removeFromLeft (4);
    };

    if (compressorFirst)
    {
        placeTab (compressorTabButton, 140);
        placeTab (eqTabButton, 96);
        chainOrderLabel.setText ("Cadena: COMPRESSOR -> EQ  (clica o arrossega per canviar)", juce::dontSendNotification);
    }
    else
    {
        placeTab (eqTabButton, 96);
        placeTab (compressorTabButton, 140);
        chainOrderLabel.setText ("Cadena: EQ -> COMPRESSOR  (clica o arrossega per canviar)", juce::dontSendNotification);
    }

    chainOrderLabel.setBounds (tabs.reduced (8, 0));
}

void DaniChainAudioProcessorEditor::mouseUp (const juce::MouseEvent& event)
{
    if (event.eventComponent == &chainOrderLabel)
        setCompressorFirst (! processor.isCompressorFirst());
}

void DaniChainAudioProcessorEditor::paint (juce::Graphics& g)
{
    juce::ColourGradient gradient (juce::Colour (0xff10141b), 0.0f, 0.0f,
                                   appBackground, 0.0f, (float) getHeight(), false);
    g.setGradientFill (gradient);
    g.fillAll();

    auto header = getLocalBounds().reduced (14).removeFromTop (82).toFloat();

    g.setColour (headerBackground);
    g.fillRoundedRectangle (header, 10.0f);

    g.setColour (borderColour);
    g.drawRoundedRectangle (header.reduced (0.5f), 10.0f, 1.0f);

    g.setColour (accentColour.withAlpha (0.18f));
    g.drawHorizontalLine ((int) (header.getBottom() - 1.0f),
                          header.getX() + 10.0f,
                          header.getRight() - 10.0f);

    auto tabs = getLocalBounds().reduced (14);
    tabs.removeFromTop (82 + 10);
    auto tabBar = tabs.removeFromTop (34).toFloat();

    g.setColour (headerBackground.withAlpha (0.7f));
    g.fillRoundedRectangle (tabBar, 8.0f);
    g.setColour (borderColour);
    g.drawRoundedRectangle (tabBar.reduced (0.5f), 8.0f, 1.0f);
}

void DaniChainAudioProcessorEditor::resized()
{
    auto bounds = getLocalBounds().reduced (14);

    auto header = bounds.removeFromTop (82);
    auto headerContent = header.reduced (14, 8);

    auto titleBlock = headerContent.removeFromLeft (juce::jmin (340, headerContent.getWidth() / 2));
    titleLabel.setBounds (titleBlock.removeFromTop (34));
    subtitleLabel.setBounds (titleBlock.removeFromTop (18));

    auto right = headerContent;

    gainReductionLabel.setBounds (right.removeFromRight (120));
    right.removeFromRight (8);

    auto mixCell = right.removeFromRight (86);
    mixLabel.setBounds (mixCell.removeFromTop (14));
    mixSlider.setBounds (mixCell);

    right.removeFromRight (4);

    auto outputCell = right.removeFromRight (86);
    outputGainLabel.setBounds (outputCell.removeFromTop (14));
    outputGainSlider.setBounds (outputCell);

    right.removeFromRight (8);

    auto phaseCell = right.removeFromRight (174);
    phaseModeLabel.setBounds (phaseCell.removeFromTop (14));
    phaseModeBox.setBounds (phaseCell.reduced (0, 12).removeFromTop (26));

    right.removeFromRight (8);

    bypassButton.setBounds (right.removeFromRight (96).withSizeKeepingCentre (96, 26));

    bounds.removeFromTop (10);

    // The 34px row is owned by updateTabLayout() so tab order can change.
    bounds.removeFromTop (34);
    updateTabLayout();

    bounds.removeFromTop (10);

    auto eqBounds = bounds;
    bandPanel.setBounds (eqBounds.removeFromTop (150));
    eqBounds.removeFromTop (10);
    curve.setBounds (eqBounds);

    compressorPanel.setBounds (bounds);
}

void DaniChainAudioProcessorEditor::timerCallback()
{
    const auto compressorFirst = processor.isCompressorFirst();
    if (compressorFirst != lastCompressorFirst)
    {
        lastCompressorFirst = compressorFirst;
        updateTabLayout();
        repaint();
    }

    if (activeTab == "compressor")
    {
        const auto reduction = processor.getCompressorGainReduction();
        const auto active = reduction > 0.05f;

        gainReductionLabel.setColour (juce::Label::textColourId,
                                      active ? cutColour : textColour);
        gainReductionLabel.setText ("COMP   GR " + juce::String (reduction, 1) + " dB",
                                    juce::dontSendNotification);
        return;
    }

    const auto band = curve.getSelectedBand();
    const auto gain = processor.getBandDynamicGain (band);
    const auto active = std::abs (gain) > 0.05f;

    gainReductionLabel.setColour (juce::Label::textColourId,
                                  ! active ? textColour
                                  : gain < 0.0f ? cutColour
                                                : boostColour);
    gainReductionLabel.setText ("BAND " + juce::String (band + 1)
                                   + "   GR " + juce::String (gain, 1) + " dB",
                                juce::dontSendNotification);
}
