#include "EQCurveComponent.h"

#include "PluginProcessor.h"

#include <cmath>

namespace
{
juce::Colour backgroundColour { 0xff0b0d11 };
juce::Colour plotColour { 0xff0e1118 };
juce::Colour gridColour { 0xff252b35 };
juce::Colour textColour { 0xff8d98a8 };
juce::Colour accentColour { 0xff6ee7f9 };
juce::Colour inputSpectrumColour { 0xff5271ff };
juce::Colour outputSpectrumColour { 0xff42e8b4 };
juce::Colour dynamicCurveColour { 0xffffb86b };
juce::Colour boostColour { 0xff5ee6a8 };

constexpr float dynamicPanelWidth = 188.0f;
constexpr float dynamicPanelPadding = 6.0f;
constexpr float dynamicPanelHeader = 14.0f;
constexpr float dynamicPanelGap = 3.0f;
constexpr float dynamicCellHeight = 22.0f;
constexpr float dynamicPanelHeight = dynamicPanelPadding * 2.0f
                                      + dynamicPanelHeader
                                      + dynamicCellHeight * 2.0f
                                      + dynamicPanelGap;
}

EQCurveComponent::EQCurveComponent (DynamicEQAudioProcessor& processorToUse)
    : processor (processorToUse)
{
    setOpaque (true);
    setMouseCursor (juce::MouseCursor::CrosshairCursor);
    startTimerHz (30);
}

void EQCurveComponent::setSelectedBand (int band)
{
    const auto newBand = juce::jlimit (0, kNumBands - 1, band);

    if (newBand == selectedBand)
        return;

    selectedBand = newBand;
    hoverControl = 0;
    repaint();

    if (onBandSelected != nullptr)
        onBandSelected (selectedBand);
}

void EQCurveComponent::paint (juce::Graphics& g)
{
    g.fillAll (backgroundColour);

    const auto plot = getPlotBounds();

    g.setColour (plotColour);
    g.fillRoundedRectangle (plot, 8.0f);

    g.setColour (gridColour);

    const std::array<float, 9> decibelLines { -24.0f, -18.0f, -12.0f, -6.0f, 0.0f, 6.0f, 12.0f, 18.0f, 24.0f };

    g.setFont (juce::Font (juce::FontOptions (10.0f)));

    for (const auto db : decibelLines)
    {
        const auto y = decibelsToY (db);
        g.drawHorizontalLine ((int) std::round (y), plot.getX(), plot.getRight());
        g.setColour (textColour);
        g.drawText (juce::String ((int) db),
                    juce::Rectangle<float> (2.0f, y - 7.0f, plot.getX() - 8.0f, 14.0f),
                    juce::Justification::centredRight,
                    false);
        g.setColour (gridColour);
    }

    const std::array<float, 10> frequencyLines { 20.0f, 50.0f, 100.0f, 200.0f, 500.0f,
                                                  1000.0f, 2000.0f, 5000.0f, 10000.0f, 20000.0f };

    for (const auto frequency : frequencyLines)
    {
        const auto x = frequencyToX (frequency);
        g.drawVerticalLine ((int) std::round (x), plot.getY(), plot.getBottom());

        const auto label = frequency >= 1000.0f
                             ? juce::String (frequency / 1000.0f, 0) + "k"
                             : juce::String ((int) frequency);

        g.setColour (textColour);
        g.drawText (label,
                    juce::Rectangle<float> (x - 24.0f, plot.getBottom() + 3.0f, 48.0f, 16.0f),
                    juce::Justification::centred,
                    false);
        g.setColour (gridColour);
    }

    const auto sampleRate = processor.getSampleRate() > 0.0 ? processor.getSampleRate() : 44100.0;

    processor.getSpectrum (false, inputSpectrum.data(), (int) inputSpectrum.size());
    processor.getSpectrum (true, outputSpectrum.data(), (int) outputSpectrum.size());

    auto drawSpectrum = [&] (const std::array<float, spectrumBins>& data,
                             juce::Colour colour,
                             float lineAlpha,
                             float fillAlpha)
    {
        juce::Path path;
        bool started = false;
        float firstX = 0.0f;
        float lastX = 0.0f;

        for (int bin = 0; bin < spectrumBins; ++bin)
        {
            const auto frequency = (float) ((double) bin * sampleRate / (double) SpectrumAnalyzer::fftSize);

            if (frequency < 20.0f || frequency > 20000.0f)
                continue;

            const auto x = frequencyToX (frequency);
            const auto y = spectrumDbToY (data[(size_t) bin]);

            if (! started)
            {
                path.startNewSubPath (x, y);
                firstX = x;
                started = true;
            }
            else
            {
                path.lineTo (x, y);
            }

            lastX = x;
        }

        if (! started)
            return;

        juce::Path fillPath (path);
        fillPath.lineTo (lastX, plot.getBottom());
        fillPath.lineTo (firstX, plot.getBottom());
        fillPath.closeSubPath();

        g.setColour (colour.withAlpha (fillAlpha));
        g.fillPath (fillPath);

        g.setColour (colour.withAlpha (lineAlpha));
        g.strokePath (path, juce::PathStrokeType (1.1f));
    };

    drawSpectrum (inputSpectrum, inputSpectrumColour, 0.30f, 0.075f);
    drawSpectrum (outputSpectrum, outputSpectrumColour, 0.70f, 0.11f);

    // Cache each band's coefficients once per paint instead of once per pixel.
    std::array<BandCurve, kNumBands> bands {};
    bool hasDynamicActivity = false;

    for (int band = 0; band < kNumBands; ++band)
    {
        auto& data = bands[(size_t) band];
        data.settings = processor.getBandSettings (band);

        if (! data.settings.enabled)
            continue;

        data.active = true;
        data.node = getBandPosition (band);
        data.dynamicActive = data.settings.dynamic && isGainFilterType (data.settings.type);
        data.liveGainDb = data.dynamicActive ? processor.getBandDynamicGain (band) : 0.0f;
        data.hasDynamicRange = data.dynamicActive && std::abs (data.settings.rangeDb) > 0.05f;

        data.staticCoefficients = BiquadCoefficients::make (data.settings.type,
                                                           sampleRate,
                                                           data.settings.frequency,
                                                           data.settings.gainDb,
                                                           data.settings.q);
        data.dynamicCoefficients = BiquadCoefficients::make (data.settings.type,
                                                            sampleRate,
                                                            data.settings.frequency,
                                                            data.settings.gainDb + data.liveGainDb,
                                                            data.settings.q);

        if (data.dynamicActive && std::abs (data.liveGainDb) > 0.01f)
            hasDynamicActivity = true;
    }

    // Dynamic range zones: a vertical capsule from the static gain to the
    // maximum dynamic gain, with outward arrowheads.
    for (int band = 0; band < kNumBands; ++band)
    {
        const auto& data = bands[(size_t) band];

        if (! data.hasDynamicRange)
            continue;

        const auto colour = getBandColour (band);
        const auto isSelected = band == selectedBand;
        const auto yStatic = decibelsToY (juce::jlimit (-24.0f, 24.0f, data.settings.gainDb));
        const auto yRange = decibelsToY (juce::jlimit (-24.0f, 24.0f,
                                                      data.settings.gainDb + data.settings.rangeDb));
        const auto top = juce::jmin (yStatic, yRange);
        const auto bottom = juce::jmax (yStatic, yRange);

        if (bottom - top < 4.0f)
            continue;

        g.setColour (colour.withAlpha (isSelected ? 0.18f : 0.09f));
        g.fillRoundedRectangle (data.node.x - 5.0f, top, 10.0f, bottom - top, 3.0f);

        g.setColour (colour.withAlpha (isSelected ? 0.55f : 0.26f));
        g.drawRoundedRectangle (data.node.x - 5.0f, top, 10.0f, bottom - top, 3.0f, 1.0f);

        if (bottom - top > 11.0f)
        {
            juce::Path arrows;
            arrows.addTriangle (data.node.x, top, data.node.x - 4.0f, top + 5.0f, data.node.x + 4.0f, top + 5.0f);
            arrows.addTriangle (data.node.x, bottom, data.node.x - 4.0f, bottom - 5.0f, data.node.x + 4.0f, bottom - 5.0f);
            g.fillPath (arrows);
        }
    }

    for (int i = 0; i < curvePoints; ++i)
    {
        const auto x = plot.getX() + plot.getWidth() * (float) i / (float) (curvePoints - 1);
        const auto frequency = xToFrequency (x);
        const auto omega = 2.0 * juce::MathConstants<double>::pi * (double) frequency / sampleRate;

        float totalDb = 0.0f;
        float dynamicDb = 0.0f;

        for (int band = 0; band < kNumBands; ++band)
        {
            const auto& data = bands[(size_t) band];

            if (! data.active)
                continue;

            totalDb += juce::Decibels::gainToDecibels (
                (float) std::abs (data.staticCoefficients.response (omega)), -120.0f);
            dynamicDb += juce::Decibels::gainToDecibels (
                (float) std::abs (data.dynamicCoefficients.response (omega)), -120.0f);
        }

        curveValues[(size_t) i] = totalDb;
        dynamicCurveValues[(size_t) i] = dynamicDb;
    }

    auto makeCurvePath = [&] (const std::array<float, curvePoints>& values)
    {
        juce::Path path;

        for (int i = 0; i < curvePoints; ++i)
        {
            const auto x = plot.getX() + plot.getWidth() * (float) i / (float) (curvePoints - 1);
            const auto y = decibelsToY (juce::jlimit (-40.0f, 40.0f, values[(size_t) i]));

            if (i == 0)
                path.startNewSubPath (x, y);
            else
                path.lineTo (x, y);
        }

        return path;
    };

    const auto staticPath = makeCurvePath (curveValues);

    if (hasDynamicActivity)
    {
        const auto dynamicPath = makeCurvePath (dynamicCurveValues);

        // Shade the area between the target curve and the current dynamic curve.
        juce::Path between (dynamicPath);

        for (int i = curvePoints - 1; i >= 0; --i)
        {
            const auto x = plot.getX() + plot.getWidth() * (float) i / (float) (curvePoints - 1);
            const auto y = decibelsToY (juce::jlimit (-40.0f, 40.0f, curveValues[(size_t) i]));
            between.lineTo (x, y);
        }

        between.closeSubPath();

        g.setColour (dynamicCurveColour.withAlpha (0.10f));
        g.fillPath (between);

        g.setColour (dynamicCurveColour.withAlpha (0.16f));
        g.strokePath (dynamicPath, juce::PathStrokeType (6.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (dynamicCurveColour.withAlpha (0.92f));
        g.strokePath (dynamicPath, juce::PathStrokeType (1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        auto legend = plot.reduced (10.0f).removeFromTop (14.0f).removeFromLeft (64.0f);
        g.setColour (dynamicCurveColour.withAlpha (0.9f));
        g.fillEllipse (legend.getX(), legend.getCentreY() - 2.0f, 4.0f, 4.0f);
        g.setFont (juce::Font (juce::FontOptions (9.0f, juce::Font::bold)));
        g.drawText ("LIVE", legend.withTrimmedLeft (8.0f), juce::Justification::centredLeft, false);
    }

    g.setColour (accentColour.withAlpha (0.14f));
    g.strokePath (staticPath, juce::PathStrokeType (7.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (accentColour);
    g.strokePath (staticPath, juce::PathStrokeType (1.7f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    const auto overlay = getDynamicOverlay();

    // Threshold line for the selected dynamic band.
    if (overlay.valid)
    {
        const auto settings = processor.getBandSettings (selectedBand);
        const auto colour = getBandColour (selectedBand);
        const auto lineY = overlay.thresholdY;
        const float dashes[] { 3.0f, 4.0f };

        g.setColour (colour.withAlpha (0.45f));
        g.drawDashedLine ({ plot.getX(), lineY, plot.getRight(), lineY }, dashes, 2, 1.0f);

        auto pill = juce::Rectangle<float> (plot.getRight() - 104.0f, lineY - 8.0f, 96.0f, 16.0f);
        g.setColour (juce::Colour (0xff11151c).withAlpha (0.88f));
        g.fillRoundedRectangle (pill, 4.0f);
        g.setColour (colour.withAlpha (0.65f));
        g.drawRoundedRectangle (pill, 4.0f, 1.0f);
        g.setColour (colour.brighter (0.25f));
        g.setFont (juce::Font (juce::FontOptions (10.0f, juce::Font::bold)));
        g.drawText ("THR " + juce::String (settings.thresholdDb, 1) + " dB",
                    pill,
                    juce::Justification::centred,
                    false);
    }

    for (int band = 0; band < kNumBands; ++band)
    {
        const auto& data = bands[(size_t) band];

        if (! data.active)
            continue;

        const auto position = data.node;
        const auto colour = getBandColour (band);
        const auto isSelected = band == selectedBand;

        const auto activity = data.dynamicActive && std::abs (data.settings.rangeDb) > 0.1f
                                ? juce::jlimit (0.0f, 1.0f, std::abs (data.liveGainDb) / std::abs (data.settings.rangeDb))
                                : 0.0f;

        const auto glowRadius = 13.0f + 7.0f * activity;
        g.setColour (colour.withAlpha (0.16f + 0.22f * activity));
        g.fillEllipse (position.x - glowRadius, position.y - glowRadius,
                       glowRadius * 2.0f, glowRadius * 2.0f);

        g.setColour (colour);
        g.fillEllipse (position.x - 7.0f, position.y - 7.0f, 14.0f, 14.0f);

        g.setColour (backgroundColour.withAlpha (0.8f));
        g.drawEllipse (position.x - 7.0f, position.y - 7.0f, 14.0f, 14.0f, 1.5f);

        if (isSelected)
        {
            g.setColour (juce::Colours::white);
            g.drawEllipse (position.x - 10.0f, position.y - 10.0f, 20.0f, 20.0f, 1.4f);
        }

        g.setColour (colour.brighter (0.35f));
        g.setFont (juce::Font (juce::FontOptions (10.0f, juce::Font::bold)));
        g.drawText (juce::String (band + 1),
                    juce::Rectangle<float> (position.x - 9.0f, position.y - 6.0f, 18.0f, 12.0f),
                    juce::Justification::centred,
                    false);
    }

    // Range handles and live reduction dots.
    for (int band = 0; band < kNumBands; ++band)
    {
        const auto& data = bands[(size_t) band];

        if (! data.dynamicActive)
            continue;

        const auto colour = getBandColour (band);
        const auto isSelected = band == selectedBand;
        const auto position = data.node;

        if (data.hasDynamicRange)
        {
            const auto handleY = decibelsToY (juce::jlimit (-24.0f, 24.0f,
                                                           data.settings.gainDb + data.settings.rangeDb));
            const auto radius = isSelected ? 5.0f : 3.5f;

            g.setColour (colour.withAlpha (isSelected ? 0.95f : 0.55f));
            g.fillEllipse (position.x - radius, handleY - radius, radius * 2.0f, radius * 2.0f);

            if (isSelected)
            {
                g.setColour (backgroundColour.withAlpha (0.9f));
                g.drawEllipse (position.x - radius, handleY - radius,
                               radius * 2.0f, radius * 2.0f, 1.4f);
            }
        }

        if (std::abs (data.liveGainDb) > 0.05f)
        {
            const auto liveY = decibelsToY (juce::jlimit (-24.0f, 24.0f,
                                                         data.settings.gainDb + data.liveGainDb));

            g.setColour (dynamicCurveColour.withAlpha (isSelected ? 0.95f : 0.55f));
            g.fillEllipse (position.x - 3.0f, liveY - 3.0f, 6.0f, 6.0f);

            if (isSelected)
            {
                g.setColour (backgroundColour.withAlpha (0.75f));
                g.drawEllipse (position.x - 3.0f, liveY - 3.0f, 6.0f, 6.0f, 1.0f);

                const auto textX = position.x + 12.0f + 54.0f > plot.getRight()
                                     ? position.x - 66.0f
                                     : position.x + 12.0f;

                g.setColour (dynamicCurveColour);
                g.setFont (juce::Font (juce::FontOptions (10.0f, juce::Font::bold)));
                g.drawText (juce::String (data.liveGainDb, 1) + " dB",
                            juce::Rectangle<float> (textX, liveY - 8.0f, 54.0f, 16.0f),
                            juce::Justification::centredLeft,
                            false);
            }
        }
    }

    // Floating controls for the selected dynamic band.
    if (overlay.valid)
    {
        const auto settings = processor.getBandSettings (selectedBand);
        const auto colour = getBandColour (selectedBand);
        const auto live = processor.getBandDynamicGain (selectedBand);

        g.setColour (juce::Colour (0xff0f131a).withAlpha (0.96f));
        g.fillRoundedRectangle (overlay.panel, 7.0f);
        g.setColour (colour.withAlpha (0.55f));
        g.drawRoundedRectangle (overlay.panel, 7.0f, 1.0f);

        auto header = overlay.panel.reduced (7.0f, 4.0f).removeFromTop (12.0f);

        g.setFont (juce::Font (juce::FontOptions (9.0f, juce::Font::bold)));
        g.setColour (colour);
        g.drawText ("DYNAMIC", header.removeFromLeft (70.0f), juce::Justification::centredLeft, false);

        g.setColour (std::abs (live) < 0.05f ? textColour
                     : live < 0.0f        ? dynamicCurveColour
                                          : boostColour);
        g.drawText ("GR " + juce::String (live, 1) + " dB",
                    header,
                    juce::Justification::centredRight,
                    false);

        auto drawCell = [&] (juce::Rectangle<float> cell,
                             const juce::String& label,
                             const juce::String& value,
                             int control)
        {
            const auto hovered = hoverControl == control;

            g.setColour (hovered ? colour.withAlpha (0.20f) : juce::Colour (0xff0b0f15));
            g.fillRoundedRectangle (cell, 4.0f);
            g.setColour (hovered ? colour.withAlpha (0.85f) : gridColour);
            g.drawRoundedRectangle (cell, 4.0f, 1.0f);

            auto inner = cell.reduced (5.0f, 0.0f);
            g.setColour (textColour.withAlpha (0.8f));
            g.setFont (juce::Font (juce::FontOptions (8.5f, juce::Font::bold)));
            g.drawText (label, inner.removeFromLeft (25.0f), juce::Justification::centredLeft, false);

            g.setColour (hovered ? juce::Colours::white : textColour.brighter (0.25f));
            g.setFont (juce::Font (juce::FontOptions (10.0f)));
            g.drawText (value, inner, juce::Justification::centredRight, false);
        };

        auto formatMilliseconds = [] (float milliseconds)
        {
            return juce::String (milliseconds, milliseconds < 9.95f ? 1 : 0) + " ms";
        };

        drawCell (overlay.thresholdCell, "THR", juce::String (settings.thresholdDb, 1) + " dB", 1);
        drawCell (overlay.rangeCell, "RNG", juce::String (settings.rangeDb, 1) + " dB", 2);
        drawCell (overlay.attackCell, "ATK", formatMilliseconds (settings.attackMs), 3);
        drawCell (overlay.releaseCell, "REL", formatMilliseconds (settings.releaseMs), 4);
    }

    g.setColour (gridColour.brighter (0.2f));
    g.drawRoundedRectangle (plot, 8.0f, 1.0f);

    g.setColour (textColour.withAlpha (0.65f));
    g.setFont (juce::Font (juce::FontOptions (11.0f)));
    g.drawText ("Double-click to add a band  -  drag a node  -  wheel changes Q  -  DYNAMIC handles: THR / RNG / ATK / REL",
                getLocalBounds().reduced (54, 4).removeFromTop (14),
                juce::Justification::centredRight,
                false);
}

void EQCurveComponent::mouseDown (const juce::MouseEvent& event)
{
    const auto overlay = getDynamicOverlay();
    const auto settings = processor.getBandSettings (selectedBand);

    if (overlay.valid)
    {
        auto startRelativeDrag = [this, &event] (DragMode mode, const juce::String& parameter, float startValue)
        {
            dragMode = mode;
            dragRelative = true;
            draggingBand = selectedBand;
            dragStartY = event.position.y;
            dragStartValue = startValue;
            processor.beginBandParameterGesture (draggingBand, parameter);
        };

        if (overlay.thresholdCell.contains (event.position))
        {
            startRelativeDrag (DragMode::threshold, "threshold", settings.thresholdDb);
            return;
        }

        if (overlay.rangeCell.contains (event.position))
        {
            startRelativeDrag (DragMode::range, "range", settings.rangeDb);
            return;
        }

        if (overlay.attackCell.contains (event.position))
        {
            startRelativeDrag (DragMode::attack, "attack", settings.attackMs);
            return;
        }

        if (overlay.releaseCell.contains (event.position))
        {
            startRelativeDrag (DragMode::release, "release", settings.releaseMs);
            return;
        }

        if (std::abs (settings.rangeDb) > 0.5f
            && overlay.rangeHandle.getDistanceFrom (event.position) < 9.0f
            && event.position.getDistanceFrom (getBandPosition (selectedBand)) > 9.0f)
        {
            dragMode = DragMode::range;
            dragRelative = false;
            draggingBand = selectedBand;
            dragStartY = event.position.y;
            dragStartValue = settings.rangeDb;
            processor.beginBandParameterGesture (draggingBand, "range");
            return;
        }
    }

    const auto band = findBandAt (event.position);

    if (band >= 0)
    {
        setSelectedBand (band);
        dragMode = DragMode::band;
        dragRelative = false;
        draggingBand = band;

        processor.beginBandParameterGesture (band, "frequency");
        processor.beginBandParameterGesture (band, "gain");
        return;
    }

    if (overlay.valid
        && getPlotBounds().contains (event.position)
        && std::abs (event.position.y - overlay.thresholdY) < 6.0f)
    {
        dragMode = DragMode::threshold;
        dragRelative = false;
        draggingBand = selectedBand;
        dragStartY = event.position.y;
        dragStartValue = settings.thresholdDb;
        processor.beginBandParameterGesture (draggingBand, "threshold");
    }
}

void EQCurveComponent::mouseDrag (const juce::MouseEvent& event)
{
    if (draggingBand < 0 || dragMode == DragMode::none)
        return;

    switch (dragMode)
    {
        case DragMode::band:
            processor.setBandParameterValue (draggingBand, "frequency", xToFrequency (event.position.x));
            processor.setBandParameterValue (draggingBand, "gain", yToDecibels (event.position.y));
            break;

        case DragMode::range:
        {
            const auto settings = processor.getBandSettings (draggingBand);
            const auto value = dragRelative
                                 ? dragStartValue + (dragStartY - event.position.y) * 0.25f
                                 : yToDecibelsUnclamped (event.position.y) - settings.gainDb;

            processor.setBandParameterValue (draggingBand, "range",
                                             juce::jlimit (-30.0f, 30.0f, value));
            break;
        }

        case DragMode::threshold:
        {
            const auto value = dragRelative
                                 ? dragStartValue + (dragStartY - event.position.y) * 0.25f
                                 : spectrumYToDecibels (event.position.y);

            processor.setBandParameterValue (draggingBand, "threshold",
                                             juce::jlimit (-60.0f, 0.0f, value));
            break;
        }

        case DragMode::attack:
        case DragMode::release:
        {
            const auto factor = std::pow (2.0f, (dragStartY - event.position.y) / 50.0f);

            if (dragMode == DragMode::attack)
                processor.setBandParameterValue (draggingBand, "attack",
                                                 juce::jlimit (0.1f, 100.0f, dragStartValue * factor));
            else
                processor.setBandParameterValue (draggingBand, "release",
                                                 juce::jlimit (10.0f, 1000.0f, dragStartValue * factor));
            break;
        }

        case DragMode::none:
            break;
    }

    repaint();
}

void EQCurveComponent::mouseUp (const juce::MouseEvent& event)
{
    juce::ignoreUnused (event);

    if (draggingBand >= 0)
    {
        switch (dragMode)
        {
            case DragMode::band:
                processor.endBandParameterGesture (draggingBand, "frequency");
                processor.endBandParameterGesture (draggingBand, "gain");
                break;

            case DragMode::range:
                processor.endBandParameterGesture (draggingBand, "range");
                break;

            case DragMode::threshold:
                processor.endBandParameterGesture (draggingBand, "threshold");
                break;

            case DragMode::attack:
                processor.endBandParameterGesture (draggingBand, "attack");
                break;

            case DragMode::release:
                processor.endBandParameterGesture (draggingBand, "release");
                break;

            case DragMode::none:
                break;
        }
    }

    dragMode = DragMode::none;
    dragRelative = false;
    draggingBand = -1;
}

void EQCurveComponent::mouseMove (const juce::MouseEvent& event)
{
    const auto overlay = getDynamicOverlay();
    const auto plot = getPlotBounds();
    int control = 0;

    if (overlay.valid)
    {
        if (overlay.thresholdCell.contains (event.position))
            control = 1;
        else if (overlay.rangeCell.contains (event.position))
            control = 2;
        else if (overlay.attackCell.contains (event.position))
            control = 3;
        else if (overlay.releaseCell.contains (event.position))
            control = 4;
        else if (std::abs (processor.getBandSettings (selectedBand).rangeDb) > 0.5f
                 && overlay.rangeHandle.getDistanceFrom (event.position) < 9.0f)
            control = 2;
        else if (findBandAt (event.position) >= 0)
            control = 5;
        else if (plot.contains (event.position)
                 && std::abs (event.position.y - overlay.thresholdY) < 6.0f)
            control = 1;
    }
    else if (findBandAt (event.position) >= 0)
    {
        control = 5;
    }

    if (control != hoverControl)
    {
        hoverControl = control;
        repaint();
    }

    switch (control)
    {
        case 1:
        case 2:
        case 3:
        case 4:
            setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
            break;

        case 5:
            setMouseCursor (juce::MouseCursor::DraggingHandCursor);
            break;

        default:
            setMouseCursor (juce::MouseCursor::CrosshairCursor);
            break;
    }
}

void EQCurveComponent::mouseExit (const juce::MouseEvent& event)
{
    juce::ignoreUnused (event);

    if (hoverControl != 0)
    {
        hoverControl = 0;
        repaint();
    }

    setMouseCursor (juce::MouseCursor::CrosshairCursor);
}

void EQCurveComponent::mouseDoubleClick (const juce::MouseEvent& event)
{
    const auto overlay = getDynamicOverlay();

    if (overlay.valid && (overlay.panel.contains (event.position)
                          || std::abs (event.position.y - overlay.thresholdY) < 8.0f))
        return;

    const auto existingBand = findBandAt (event.position);

    if (existingBand >= 0)
    {
        setSelectedBand (existingBand);
        return;
    }

    const auto freeBand = findFirstFreeBand();

    if (freeBand < 0)
        return;

    processor.setBandParameterValue (freeBand, "enabled", 1.0f);
    processor.setBandParameterValue (freeBand, "type", 0.0f);
    processor.setBandParameterValue (freeBand, "channel", 0.0f);
    processor.setBandParameterValue (freeBand, "frequency", xToFrequency (event.position.x));
    processor.setBandParameterValue (freeBand, "gain", yToDecibels (event.position.y));
    processor.setBandParameterValue (freeBand, "q", 1.0f);

    setSelectedBand (freeBand);
    repaint();
}

void EQCurveComponent::mouseWheelMove (const juce::MouseEvent& event,
                                       const juce::MouseWheelDetails& wheel)
{
    const auto band = findBandAt (event.position);

    if (band < 0)
        return;

    const auto settings = processor.getBandSettings (band);
    const auto factor = wheel.deltaY > 0.0f ? 1.12f : 0.89f;

    processor.setBandParameterValue (band, "q", juce::jlimit (0.1f, 18.0f, settings.q * factor));
    repaint();
}

void EQCurveComponent::timerCallback()
{
    repaint();
}

juce::Rectangle<float> EQCurveComponent::getPlotBounds() const
{
    auto bounds = getLocalBounds().toFloat();
    bounds.removeFromLeft (52.0f);
    bounds.removeFromRight (12.0f);
    bounds.removeFromTop (12.0f);
    bounds.removeFromBottom (24.0f);
    return bounds;
}

float EQCurveComponent::frequencyToX (float frequency) const
{
    const auto plot = getPlotBounds();
    const auto normalised = std::log (juce::jlimit (20.0f, 20000.0f, frequency) / 20.0f)
                          / std::log (1000.0f);

    return plot.getX() + plot.getWidth() * normalised;
}

float EQCurveComponent::xToFrequency (float x) const
{
    const auto plot = getPlotBounds();
    const auto normalised = juce::jlimit (0.0f, 1.0f, (x - plot.getX()) / plot.getWidth());

    return 20.0f * std::pow (1000.0f, normalised);
}

float EQCurveComponent::decibelsToY (float decibels) const
{
    const auto plot = getPlotBounds();
    return plot.getY() + plot.getHeight() * (24.0f - decibels) / 48.0f;
}

float EQCurveComponent::yToDecibels (float y) const
{
    const auto plot = getPlotBounds();
    const auto normalised = juce::jlimit (0.0f, 1.0f, (y - plot.getY()) / plot.getHeight());

    return 24.0f - normalised * 48.0f;
}

float EQCurveComponent::yToDecibelsUnclamped (float y) const
{
    const auto plot = getPlotBounds();
    const auto normalised = (y - plot.getY()) / plot.getHeight();

    return 24.0f - normalised * 48.0f;
}

float EQCurveComponent::spectrumDbToY (float decibels) const
{
    const auto plot = getPlotBounds();
    const auto normalised = juce::jlimit (0.0f, 1.0f, (decibels + 90.0f) / 96.0f);

    return plot.getBottom() - normalised * plot.getHeight();
}

float EQCurveComponent::spectrumYToDecibels (float y) const
{
    const auto plot = getPlotBounds();
    const auto normalised = (plot.getBottom() - y) / plot.getHeight();

    return -90.0f + normalised * 96.0f;
}

juce::Point<float> EQCurveComponent::getBandPosition (int band) const
{
    const auto settings = processor.getBandSettings (band);
    const auto displayGain = isGainFilterType (settings.type) ? settings.gainDb : 0.0f;

    return { frequencyToX (settings.frequency), decibelsToY (displayGain) };
}

int EQCurveComponent::findBandAt (juce::Point<float> position) const
{
    int bestBand = -1;
    auto bestDistance = 16.0f;

    for (int band = 0; band < kNumBands; ++band)
    {
        const auto settings = processor.getBandSettings (band);

        if (! settings.enabled)
            continue;

        const auto distance = getBandPosition (band).getDistanceFrom (position);

        if (distance < bestDistance)
        {
            bestDistance = distance;
            bestBand = band;
        }
    }

    return bestBand;
}

int EQCurveComponent::findFirstFreeBand() const
{
    for (int band = 0; band < kNumBands; ++band)
        if (! processor.getBandSettings (band).enabled)
            return band;

    return -1;
}

juce::Colour EQCurveComponent::getBandColour (int band) const
{
    const auto hue = (float) band / (float) kNumBands;
    return juce::Colour::fromHSV (hue, 0.62f, 0.98f, 1.0f);
}

juce::Rectangle<float> EQCurveComponent::getDynamicPanelBounds (juce::Point<float> node) const
{
    const auto plot = getPlotBounds();

    auto x = node.x + 28.0f;

    if (x + dynamicPanelWidth > plot.getRight() - 6.0f)
        x = node.x - 28.0f - dynamicPanelWidth;

    x = juce::jlimit (plot.getX() + 6.0f,
                      plot.getRight() - dynamicPanelWidth - 6.0f,
                      x);

    auto y = node.y - dynamicPanelHeight - 24.0f;

    if (y < plot.getY() + 6.0f)
        y = node.y + 24.0f;

    y = juce::jlimit (plot.getY() + 6.0f,
                      plot.getBottom() - dynamicPanelHeight - 6.0f,
                      y);

    return { x, y, dynamicPanelWidth, dynamicPanelHeight };
}

EQCurveComponent::DynamicOverlay EQCurveComponent::getDynamicOverlay() const
{
    DynamicOverlay overlay;

    const auto settings = processor.getBandSettings (selectedBand);

    if (! settings.enabled || ! settings.dynamic || ! isGainFilterType (settings.type))
        return overlay;

    const auto node = getBandPosition (selectedBand);

    overlay.valid = true;
    overlay.panel = getDynamicPanelBounds (node);

    const auto cellWidth = (dynamicPanelWidth - dynamicPanelPadding * 2.0f - dynamicPanelGap) * 0.5f;
    const auto row1 = overlay.panel.getY() + dynamicPanelPadding + dynamicPanelHeader;
    const auto row2 = row1 + dynamicCellHeight + dynamicPanelGap;

    overlay.thresholdCell = { overlay.panel.getX() + dynamicPanelPadding,
                              row1, cellWidth, dynamicCellHeight };
    overlay.rangeCell = { overlay.panel.getX() + dynamicPanelPadding + cellWidth + dynamicPanelGap,
                          row1, cellWidth, dynamicCellHeight };
    overlay.attackCell = { overlay.panel.getX() + dynamicPanelPadding,
                           row2, cellWidth, dynamicCellHeight };
    overlay.releaseCell = { overlay.panel.getX() + dynamicPanelPadding + cellWidth + dynamicPanelGap,
                            row2, cellWidth, dynamicCellHeight };

    overlay.thresholdY = spectrumDbToY (settings.thresholdDb);
    overlay.rangeHandle = { node.x,
                            decibelsToY (juce::jlimit (-24.0f, 24.0f,
                                                       settings.gainDb + settings.rangeDb)) };
    overlay.liveGainDb = processor.getBandDynamicGain (selectedBand);

    return overlay;
}
