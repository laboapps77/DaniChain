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

    for (int i = 0; i < curvePoints; ++i)
    {
        const auto x = plot.getX() + plot.getWidth() * (float) i / (float) (curvePoints - 1);
        const auto frequency = xToFrequency (x);

        float totalDb = 0.0f;

        for (int band = 0; band < kNumBands; ++band)
        {
            const auto settings = processor.getBandSettings (band);

            if (! settings.enabled)
                continue;

            const auto coefficients = BiquadCoefficients::make (settings.type,
                                                                sampleRate,
                                                                settings.frequency,
                                                                settings.gainDb,
                                                                settings.q);
            const auto omega = 2.0 * juce::MathConstants<double>::pi
                             * (double) frequency / sampleRate;
            const auto response = coefficients.response (omega);

            totalDb += juce::Decibels::gainToDecibels ((float) std::abs (response), -120.0f);
        }

        curveValues[(size_t) i] = totalDb;
    }

    juce::Path curvePath;
    for (int i = 0; i < curvePoints; ++i)
    {
        const auto x = plot.getX() + plot.getWidth() * (float) i / (float) (curvePoints - 1);
        const auto y = decibelsToY (juce::jlimit (-40.0f, 40.0f, curveValues[(size_t) i]));

        if (i == 0)
            curvePath.startNewSubPath (x, y);
        else
            curvePath.lineTo (x, y);
    }

    g.setColour (accentColour.withAlpha (0.14f));
    g.strokePath (curvePath, juce::PathStrokeType (7.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (accentColour);
    g.strokePath (curvePath, juce::PathStrokeType (1.7f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    for (int band = 0; band < kNumBands; ++band)
    {
        const auto settings = processor.getBandSettings (band);

        if (! settings.enabled)
            continue;

        const auto position = getBandPosition (band);
        const auto colour = getBandColour (band);

        if (settings.dynamic)
        {
            const auto dynamicGain = juce::jlimit (-30.0f, 30.0f, settings.gainDb + settings.rangeDb);
            const auto dynamicY = decibelsToY (juce::jlimit (-40.0f, 40.0f, dynamicGain));

            g.setColour (colour.withAlpha (0.35f));
            g.drawLine (position.x, position.y, position.x, dynamicY, 1.2f);
            g.fillEllipse (position.x - 2.5f, dynamicY - 2.5f, 5.0f, 5.0f);
        }

        g.setColour (colour.withAlpha (0.16f));
        g.fillEllipse (position.x - 13.0f, position.y - 13.0f, 26.0f, 26.0f);

        g.setColour (colour);
        g.fillEllipse (position.x - 7.0f, position.y - 7.0f, 14.0f, 14.0f);

        g.setColour (backgroundColour.withAlpha (0.8f));
        g.drawEllipse (position.x - 7.0f, position.y - 7.0f, 14.0f, 14.0f, 1.5f);

        if (band == selectedBand)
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

    g.setColour (gridColour.brighter (0.2f));
    g.drawRoundedRectangle (plot, 8.0f, 1.0f);

    g.setColour (textColour.withAlpha (0.65f));
    g.setFont (juce::Font (juce::FontOptions (11.0f)));
    g.drawText ("Double-click to add a band  -  drag a node  -  wheel over a node changes Q",
                getLocalBounds().reduced (54, 4).removeFromTop (14),
                juce::Justification::centredRight,
                false);
}

void EQCurveComponent::mouseDown (const juce::MouseEvent& event)
{
    const auto band = findBandAt (event.position);

    if (band < 0)
        return;

    setSelectedBand (band);
    draggingBand = band;

    processor.beginBandParameterGesture (band, "frequency");
    processor.beginBandParameterGesture (band, "gain");
}

void EQCurveComponent::mouseDrag (const juce::MouseEvent& event)
{
    if (draggingBand < 0)
        return;

    processor.setBandParameterValue (draggingBand, "frequency", xToFrequency (event.position.x));
    processor.setBandParameterValue (draggingBand, "gain", yToDecibels (event.position.y));

    repaint();
}

void EQCurveComponent::mouseUp (const juce::MouseEvent& event)
{
    juce::ignoreUnused (event);

    if (draggingBand >= 0)
    {
        processor.endBandParameterGesture (draggingBand, "frequency");
        processor.endBandParameterGesture (draggingBand, "gain");
        draggingBand = -1;
    }
}

void EQCurveComponent::mouseDoubleClick (const juce::MouseEvent& event)
{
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

float EQCurveComponent::spectrumDbToY (float decibels) const
{
    const auto plot = getPlotBounds();
    const auto normalised = juce::jlimit (0.0f, 1.0f, (decibels + 90.0f) / 96.0f);

    return plot.getBottom() - normalised * plot.getHeight();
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
