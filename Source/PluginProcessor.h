#pragma once
#include "PresetManager.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include "Engines/TelephoneEngine.h"
#include "Engines/MegaphoneEngine.h"
#include "Engines/WalkieTalkieEngine.h"

class ProntoAudioProcessor final : public juce::AudioProcessor
{
public:
    ProntoAudioProcessor();
    ~ProntoAudioProcessor() override = default;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override;

    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram(int index) override;
    const juce::String getProgramName(int index) override;
    void changeProgramName(int index, const juce::String& newName) override;

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState parameters;
    pronto::PresetManager presets { parameters };

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameters();
    void updateEngineParameters() noexcept;
    void resetEngine(int mode) noexcept;
    void renderEngine(int mode, juce::AudioBuffer<float>& wet, const juce::AudioBuffer<float>& input,
                      int offset, int count) noexcept;
    juce::AudioBuffer<float> currentBuffer, incomingBuffer;
    int currentMode = 0, incomingMode = 0;
    int fadeLength = 1, remaining = 0;
    pronto::WalkieTalkieEngine radioEngine;
    std::atomic<float>* manualParameter = nullptr;
    std::atomic<float>* pttParameter = nullptr;
    std::atomic<float>* sensitivityParameter = nullptr;
    std::atomic<float>* squelchParameter = nullptr;
    pronto::MegaphoneEngine megaphoneEngine;
    pronto::TelephoneEngine telephoneEngine;
    std::atomic<float>* degradeParameter = nullptr;
    std::atomic<float>* driveParameter = nullptr;
    std::atomic<float>* toneParameter = nullptr;
    std::atomic<float>* modeParameter = nullptr;
    std::atomic<float>* mixParameter = nullptr;
    std::atomic<float>* outputParameter = nullptr;
    std::atomic<float>* widthParameter = nullptr;
    juce::SmoothedValue<float> stereoWidth;
    juce::SmoothedValue<float> wetMix;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> outputGain;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ProntoAudioProcessor)
};
