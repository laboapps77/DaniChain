#include "PluginProcessor.h"
#include "PluginEditor.h"

#include <cmath>

DynamicEQAudioProcessor::DynamicEQAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      parameters (*this, nullptr, "PARAMETERS", createParameterLayout())
{
    cacheParameterPointers();
}

DynamicEQAudioProcessor::~DynamicEQAudioProcessor() = default;

juce::AudioProcessorValueTreeState::ParameterLayout DynamicEQAudioProcessor::createParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    auto addFloat = [&layout] (const juce::String& id,
                               const juce::String& name,
                               juce::NormalisableRange<float> range,
                               float defaultValue,
                               const juce::String& suffix = {})
    {
        layout.add (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { id, 1 },
            name,
            range,
            defaultValue,
            juce::AudioParameterFloatAttributes().withLabel (suffix)));
    };

    auto addBool = [&layout] (const juce::String& id,
                              const juce::String& name,
                              bool defaultValue)
    {
        layout.add (std::make_unique<juce::AudioParameterBool> (
            juce::ParameterID { id, 1 },
            name,
            defaultValue));
    };

    auto addChoice = [&layout] (const juce::String& id,
                                const juce::String& name,
                                const juce::StringArray& choices,
                                int defaultIndex)
    {
        layout.add (std::make_unique<juce::AudioParameterChoice> (
            juce::ParameterID { id, 1 },
            name,
            choices,
            defaultIndex));
    };

    juce::NormalisableRange<float> frequencyRange (20.0f, 20000.0f, 0.01f);
    frequencyRange.setSkewForCentre (1000.0f);

    juce::NormalisableRange<float> qRange (0.1f, 18.0f, 0.001f);
    qRange.setSkewForCentre (1.0f);

    juce::NormalisableRange<float> attackRange (0.1f, 100.0f, 0.01f);
    attackRange.setSkewForCentre (10.0f);

    juce::NormalisableRange<float> releaseRange (10.0f, 1000.0f, 0.1f);
    releaseRange.setSkewForCentre (120.0f);

    const auto filterTypes = getFilterTypeNames();
    const auto channelModes = getChannelModeNames();
    const float defaultFrequencies[kNumBands] { 100.0f, 500.0f, 2000.0f, 10000.0f };

    for (int band = 0; band < kNumBands; ++band)
    {
        const auto prefix = "b" + juce::String (band + 1) + "_";
        const auto number = juce::String (band + 1);
        const auto defaultFrequency = band < 4 ? defaultFrequencies[band] : 1000.0f;

        addBool (prefix + "enabled", "Band " + number + " Enabled", band < 4);
        addChoice (prefix + "type", "Band " + number + " Type", filterTypes, 0);
        addFloat (prefix + "frequency", "Band " + number + " Frequency", frequencyRange, defaultFrequency, "Hz");
        addFloat (prefix + "gain", "Band " + number + " Gain", { -30.0f, 30.0f, 0.01f }, 0.0f, "dB");
        addFloat (prefix + "q", "Band " + number + " Q", qRange, 1.0f);
        addChoice (prefix + "channel", "Band " + number + " Channel", channelModes, 0);
        addBool (prefix + "dynamic", "Band " + number + " Dynamic", false);
        addFloat (prefix + "threshold", "Band " + number + " Threshold", { -60.0f, 0.0f, 0.01f }, -30.0f, "dB");
        addFloat (prefix + "range", "Band " + number + " Range", { -30.0f, 30.0f, 0.01f }, -6.0f, "dB");
        addFloat (prefix + "attack", "Band " + number + " Attack", attackRange, 10.0f, "ms");
        addFloat (prefix + "release", "Band " + number + " Release", releaseRange, 120.0f, "ms");
    }

    addFloat ("output_gain", "Output Gain", { -30.0f, 30.0f, 0.01f }, 0.0f, "dB");
    addFloat ("mix", "Mix", { 0.0f, 100.0f, 0.01f }, 100.0f, "%");
    addChoice ("phase_mode", "Phase Mode", { "Minimum Phase", "Linear Phase" }, 0);
    addBool ("bypass", "Bypass", false);

    return layout;
}

void DynamicEQAudioProcessor::cacheParameterPointers()
{
    auto get = [this] (const juce::String& id)
    {
        return parameters.getRawParameterValue (id);
    };

    outputGainParameter = get ("output_gain");
    mixParameter = get ("mix");
    phaseModeParameter = get ("phase_mode");
    bypassParameter = get ("bypass");

    for (int band = 0; band < kNumBands; ++band)
    {
        const auto prefix = "b" + juce::String (band + 1) + "_";
        auto& p = bandParameterPointers[(size_t) band];

        p.enabled = get (prefix + "enabled");
        p.type = get (prefix + "type");
        p.frequency = get (prefix + "frequency");
        p.gain = get (prefix + "gain");
        p.q = get (prefix + "q");
        p.channel = get (prefix + "channel");
        p.dynamic = get (prefix + "dynamic");
        p.threshold = get (prefix + "threshold");
        p.range = get (prefix + "range");
        p.attack = get (prefix + "attack");
        p.release = get (prefix + "release");
    }
}

juce::String DynamicEQAudioProcessor::getBandParamID (int band, const juce::String& parameterName) const
{
    return "b" + juce::String (band + 1) + "_" + parameterName;
}

BandSettings DynamicEQAudioProcessor::getBandSettings (int band) const
{
    if (! juce::isPositiveAndBelow (band, kNumBands))
        return {};

    const auto& p = bandParameterPointers[(size_t) band];

    BandSettings settings;
    settings.enabled = p.enabled != nullptr && p.enabled->load() > 0.5f;
    settings.type = static_cast<FilterType> (juce::jlimit (0, kNumFilterTypes - 1,
                                                          (int) std::lround (p.type->load())));
    settings.frequency = p.frequency->load();
    settings.gainDb = p.gain->load();
    settings.q = p.q->load();
    settings.channelMode = static_cast<ChannelMode> (juce::jlimit (0, 2,
                                                                  (int) std::lround (p.channel->load())));
    settings.dynamic = p.dynamic != nullptr && p.dynamic->load() > 0.5f;
    settings.thresholdDb = p.threshold->load();
    settings.rangeDb = p.range->load();
    settings.attackMs = p.attack->load();
    settings.releaseMs = p.release->load();

    return settings;
}

void DynamicEQAudioProcessor::setBandParameterValue (int band, const juce::String& parameterName, float realValue)
{
    if (auto* parameter = parameters.getParameter (getBandParamID (band, parameterName)))
        parameter->setValueNotifyingHost (parameter->convertTo0to1 (realValue));
}

void DynamicEQAudioProcessor::beginBandParameterGesture (int band, const juce::String& parameterName)
{
    if (auto* parameter = parameters.getParameter (getBandParamID (band, parameterName)))
        parameter->beginChangeGesture();
}

void DynamicEQAudioProcessor::endBandParameterGesture (int band, const juce::String& parameterName)
{
    if (auto* parameter = parameters.getParameter (getBandParamID (band, parameterName)))
        parameter->endChangeGesture();
}

void DynamicEQAudioProcessor::updateBandSettingsFromParameters()
{
    for (int band = 0; band < kNumBands; ++band)
        eq.setBandSettings (band, getBandSettings (band));
}

void DynamicEQAudioProcessor::getSpectrum (bool output, float* destination, int destinationSize) const
{
    if (output)
        outputAnalyzer.getMagnitudes (destination, destinationSize);
    else
        inputAnalyzer.getMagnitudes (destination, destinationSize);
}

float DynamicEQAudioProcessor::getBandDynamicGain (int band) const
{
    return eq.getBandDynamicGain (band);
}

float DynamicEQAudioProcessor::getBandGainReduction (int band) const
{
    return eq.getBandGainReduction (band);
}

void DynamicEQAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    currentSampleRate = sampleRate;

    eq.prepare (sampleRate, samplesPerBlock);
    inputAnalyzer.prepare (sampleRate);
    outputAnalyzer.prepare (sampleRate);

    dryBuffer.setSize (2, samplesPerBlock, false, false, true);
    dryBuffer.clear();

    dryDelayBuffer.setSize (2, dryDelaySamples, false, false, true);
    dryDelayBuffer.clear();
    dryDelayWritePosition = 0;

    outputGainSmoothed.reset (sampleRate, 0.020);
    mixSmoothed.reset (sampleRate, 0.020);

    outputGainSmoothed.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (outputGainParameter->load()));
    mixSmoothed.setCurrentAndTargetValue (juce::jlimit (0.0f, 1.0f, mixParameter->load() * 0.01f));

    const auto linear = phaseModeParameter != nullptr && phaseModeParameter->load() > 0.5f;
    setLatencySamples (eq.getLatencySamples (linear));
    wasLinearPhase = linear;
}

void DynamicEQAudioProcessor::releaseResources()
{
}

bool DynamicEQAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto outputSet = layouts.getMainOutputChannelSet();

    if (outputSet != juce::AudioChannelSet::mono()
        && outputSet != juce::AudioChannelSet::stereo())
        return false;

    if (outputSet != layouts.getMainInputChannelSet())
        return false;

    return true;
}

void DynamicEQAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ignoreUnused (midiMessages);
    juce::ScopedNoDenormals noDenormals;

    const auto numSamples = buffer.getNumSamples();
    const auto numChannels = buffer.getNumChannels();

    if (numSamples <= 0 || numChannels <= 0)
        return;

    for (int channel = getTotalNumInputChannels(); channel < getTotalNumOutputChannels(); ++channel)
        buffer.clear (channel, 0, numSamples);

    inputAnalyzer.pushBlock (buffer);

    const auto bypassed = bypassParameter != nullptr && bypassParameter->load() > 0.5f;
    const auto linear = phaseModeParameter != nullptr && phaseModeParameter->load() > 0.5f;

    if (linear != wasLinearPhase)
    {
        eq.reset();
        dryDelayBuffer.clear();
        dryDelayWritePosition = 0;
        setLatencySamples (eq.getLatencySamples (linear));
        wasLinearPhase = linear;
    }

    if (dryBuffer.getNumSamples() < numSamples)
        dryBuffer.setSize (2, numSamples, false, false, true);

    if (dryDelayBuffer.getNumSamples() < dryDelaySamples)
    {
        dryDelayBuffer.setSize (2, dryDelaySamples, false, false, true);
        dryDelayBuffer.clear();
        dryDelayWritePosition = 0;
    }

    for (int channel = 0; channel < numChannels; ++channel)
        dryBuffer.copyFrom (channel, 0, buffer, channel, 0, numSamples);

    if (numChannels == 1)
        dryBuffer.copyFrom (1, 0, buffer, 0, 0, numSamples);

    updateBandSettingsFromParameters();
    eq.process (buffer, linear);

    const auto targetGain = juce::Decibels::decibelsToGain (outputGainParameter->load());
    const auto targetMix = juce::jlimit (0.0f, 1.0f, mixParameter->load() * 0.01f);

    outputGainSmoothed.setTargetValue (targetGain);
    mixSmoothed.setTargetValue (targetMix);

    for (int i = 0; i < numSamples; ++i)
    {
        float delayedDry[2] { 0.0f, 0.0f };

        delayedDry[0] = dryDelayBuffer.getSample (0, dryDelayWritePosition);
        delayedDry[1] = dryDelayBuffer.getSample (1, dryDelayWritePosition);

        dryDelayBuffer.setSample (0, dryDelayWritePosition, dryBuffer.getSample (0, i));
        dryDelayBuffer.setSample (1, dryDelayWritePosition, dryBuffer.getSample (1, i));

        if (++dryDelayWritePosition >= dryDelaySamples)
            dryDelayWritePosition = 0;

        const auto gain = outputGainSmoothed.getNextValue();
        const auto mix = mixSmoothed.getNextValue();

        for (int channel = 0; channel < numChannels; ++channel)
        {
            const auto dry = linear ? delayedDry[channel] : dryBuffer.getSample (channel, i);
            const auto wet = buffer.getSample (channel, i) * gain;
            const auto output = bypassed ? dry : dry + (wet - dry) * mix;

            buffer.setSample (channel, i, output);
        }
    }

    outputAnalyzer.pushBlock (buffer);
}

juce::AudioProcessorEditor* DynamicEQAudioProcessor::createEditor()
{
    return new DynamicEQAudioProcessorEditor (*this);
}

bool DynamicEQAudioProcessor::hasEditor() const
{
    return true;
}

const juce::String DynamicEQAudioProcessor::getName() const
{
    return JucePlugin_Name;
}

bool DynamicEQAudioProcessor::acceptsMidi() const
{
    return false;
}

bool DynamicEQAudioProcessor::producesMidi() const
{
    return false;
}

bool DynamicEQAudioProcessor::isMidiEffect() const
{
    return false;
}

double DynamicEQAudioProcessor::getTailLengthSeconds() const
{
    return 0.0;
}

int DynamicEQAudioProcessor::getNumPrograms()
{
    return 1;
}

int DynamicEQAudioProcessor::getCurrentProgram()
{
    return 0;
}

void DynamicEQAudioProcessor::setCurrentProgram (int index)
{
    juce::ignoreUnused (index);
}

const juce::String DynamicEQAudioProcessor::getProgramName (int index)
{
    juce::ignoreUnused (index);
    return {};
}

void DynamicEQAudioProcessor::changeProgramName (int index, const juce::String& newName)
{
    juce::ignoreUnused (index, newName);
}

void DynamicEQAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = parameters.copyState();
    std::unique_ptr<juce::XmlElement> xml (state.createXml());

    if (xml != nullptr)
        copyXmlToBinary (*xml, destData);
}

void DynamicEQAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml (getXmlFromBinary (data, sizeInBytes));

    if (xml != nullptr)
        parameters.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new DynamicEQAudioProcessor();
}
