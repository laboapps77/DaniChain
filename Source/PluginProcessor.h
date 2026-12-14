#pragma once

#include "dsp/Compressor.h"
#include "dsp/DynamicEQ.h"
#include "dsp/SpectrumAnalyzer.h"

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>

#include <array>
#include <atomic>

class DaniChainAudioProcessor final : public juce::AudioProcessor
{
public:
    DaniChainAudioProcessor();
    ~DaniChainAudioProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override;

    const juce::String getName() const override;
    bool acceptsMidi() const override;
    bool producesMidi() const override;
    bool isMidiEffect() const override;
    double getTailLengthSeconds() const override;

    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int index, const juce::String& newName) override;

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState parameters;

    juce::String getBandParamID (int band, const juce::String& parameterName) const;
    BandSettings getBandSettings (int band) const;
    void setBandParameterValue (int band, const juce::String& parameterName, float realValue);
    void beginBandParameterGesture (int band, const juce::String& parameterName);
    void endBandParameterGesture (int band, const juce::String& parameterName);

    void getSpectrum (bool output, float* destination, int destinationSize) const;
    float getBandDynamicGain (int band) const;
    float getBandGainReduction (int band) const;

    CompressorSettings getCompressorSettings() const;
    void applyCompressorModeDefaults (int modeIndex);
    float getCompressorGainReduction() const;
    float getCompressorInputLevelDb() const;

    // True when the compressor is placed before the EQ in the chain.
    bool isCompressorFirst() const;

private:
    struct BandParameterPointers
    {
        std::atomic<float>* enabled = nullptr;
        std::atomic<float>* type = nullptr;
        std::atomic<float>* frequency = nullptr;
        std::atomic<float>* gain = nullptr;
        std::atomic<float>* q = nullptr;
        std::atomic<float>* channel = nullptr;
        std::atomic<float>* dynamic = nullptr;
        std::atomic<float>* threshold = nullptr;
        std::atomic<float>* range = nullptr;
        std::atomic<float>* attack = nullptr;
        std::atomic<float>* release = nullptr;
    };

    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    void cacheParameterPointers();
    void updateBandSettingsFromParameters();

    struct CompressorParameterPointers
    {
        std::atomic<float>* enabled = nullptr;
        std::atomic<float>* mode = nullptr;
        std::atomic<float>* detector = nullptr;
        std::atomic<float>* threshold = nullptr;
        std::atomic<float>* ratio = nullptr;
        std::atomic<float>* attack = nullptr;
        std::atomic<float>* release = nullptr;
        std::atomic<float>* knee = nullptr;
        std::atomic<float>* makeup = nullptr;
        std::atomic<float>* mix = nullptr;
        std::atomic<float>* autoMakeup = nullptr;
        std::atomic<float>* colorEnabled = nullptr;
        std::atomic<float>* colorType = nullptr;
        std::atomic<float>* colorAmount = nullptr;
    };

    std::array<BandParameterPointers, kNumBands> bandParameterPointers;
    CompressorParameterPointers compressorPointers;

    std::atomic<float>* outputGainParameter = nullptr;
    std::atomic<float>* mixParameter = nullptr;
    std::atomic<float>* phaseModeParameter = nullptr;
    std::atomic<float>* bypassParameter = nullptr;
    std::atomic<float>* chainOrderParameter = nullptr;

    static constexpr int dryDelaySamples = LinearPhaseEngine::latency;

    DynamicEQ eq;
    Compressor compressor;
    SpectrumAnalyzer inputAnalyzer;
    SpectrumAnalyzer outputAnalyzer;

    juce::AudioBuffer<float> dryBuffer;
    juce::AudioBuffer<float> dryDelayBuffer;
    int dryDelayWritePosition = 0;
    juce::SmoothedValue<float> outputGainSmoothed;
    juce::SmoothedValue<float> mixSmoothed;

    double currentSampleRate = 44100.0;
    bool wasLinearPhase = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DaniChainAudioProcessor)
};
