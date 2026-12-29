#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
class SwitchParameter final : public juce::AudioParameterBool
{
public:
    using juce::AudioParameterBool::AudioParameterBool;

private:
    float getValue() const override;
};

// Report the same binary state as the DSP even when hosts send fractional values.
float SwitchParameter::getValue() const
{
    return get() ? 1.0f : 0.0f;
}
}

ProntoAudioProcessor::ProntoAudioProcessor()
    : AudioProcessor(BusesProperties()
        .withInput("Input", juce::AudioChannelSet::stereo(), true)
        .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      parameters(*this, nullptr, "ProntoState", createParameters())
{
    manualParameter = parameters.getRawParameterValue("manualPTT");
    pttParameter = parameters.getRawParameterValue("ptt");
    sensitivityParameter = parameters.getRawParameterValue("sensitivity");
    squelchParameter = parameters.getRawParameterValue("squelch");
    degradeParameter = parameters.getRawParameterValue("degrade");
    driveParameter = parameters.getRawParameterValue("drive");
    toneParameter = parameters.getRawParameterValue("tone");
    modeParameter = parameters.getRawParameterValue("mode");
    widthParameter = parameters.getRawParameterValue("width");
    mixParameter = parameters.getRawParameterValue("mix");
    outputParameter = parameters.getRawParameterValue("output");
}

void ProntoAudioProcessor::updateEngineParameters() noexcept
{
    const pronto::EngineParameters controls { toneParameter->load() * 0.01f,
                                              driveParameter->load() * 0.01f,
                                              degradeParameter->load() * 0.01f };
    radioEngine.setParameters(controls);
    radioEngine.setPushToTalk(manualParameter->load() >= 0.5f, pttParameter->load() >= 0.5f);
    radioEngine.setSensitivity(juce::roundToInt(sensitivityParameter->load()));
    radioEngine.setSquelchEnabled(squelchParameter->load() >= 0.5f);
    telephoneEngine.setParameters(controls);
    megaphoneEngine.setParameters(controls);
}

void ProntoAudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    const auto blockSize = juce::jmax(1, samplesPerBlock);
    const auto channels = getTotalNumInputChannels();
    updateEngineParameters();
    const juce::dsp::ProcessSpec spec { sampleRate, static_cast<juce::uint32>(blockSize),
                                        static_cast<juce::uint32>(channels) };
    radioEngine.prepare(spec);
    telephoneEngine.prepare(spec);
    megaphoneEngine.prepare(spec);
    incomingBuffer.setSize(channels, blockSize);
    currentBuffer.setSize(channels, blockSize);
    constexpr double rampSeconds = 0.02;
    fadeLength = juce::jmax(1, juce::roundToInt(sampleRate * rampSeconds));
    remaining = 0;
    stereoWidth.reset(sampleRate, rampSeconds);
    stereoWidth.setCurrentAndTargetValue(widthParameter->load() * 0.01f);
    wetMix.reset(sampleRate, rampSeconds);
    outputGain.reset(sampleRate, rampSeconds);
    wetMix.setCurrentAndTargetValue(mixParameter->load() * 0.01f);
    outputGain.setCurrentAndTargetValue(juce::Decibels::decibelsToGain(outputParameter->load()));
    currentMode = incomingMode = juce::roundToInt(modeParameter->load());
}

void ProntoAudioProcessor::resetEngine(int mode) noexcept
{
    if (mode == 0) telephoneEngine.reset();
    else if (mode == 1) radioEngine.reset();
    else megaphoneEngine.reset();
}

void ProntoAudioProcessor::renderEngine(int mode, juce::AudioBuffer<float>& wet,
                                        const juce::AudioBuffer<float>& input, int offset, int count) noexcept
{
    for (int channel = 0; channel < wet.getNumChannels(); ++channel)
        wet.copyFrom(channel, 0, input, channel, offset, count);

    auto block = juce::dsp::AudioBlock<float>(wet).getSubBlock(0, static_cast<size_t>(count));
    if (mode == 0) telephoneEngine.process(block);
    else if (mode == 1) radioEngine.process(block);
    else megaphoneEngine.process(block);
}

void ProntoAudioProcessor::releaseResources()
{
    radioEngine.reset();
    megaphoneEngine.reset();
    telephoneEngine.reset();
}

double ProntoAudioProcessor::getTailLengthSeconds() const
{
    // Allow hosts to render the detector release, hold and closing burst.
    return 1.5;
}

bool ProntoAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    const auto& output = layouts.getMainOutputChannelSet();
    return (output == juce::AudioChannelSet::mono()
         || output == juce::AudioChannelSet::stereo())
        && output == layouts.getMainInputChannelSet();
}

void ProntoAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ScopedNoDenormals noDenormals;
    midiMessages.clear();
    for (int channel = getTotalNumInputChannels(); channel < getTotalNumOutputChannels(); ++channel)
        buffer.clear(channel, 0, buffer.getNumSamples());

    updateEngineParameters();
    stereoWidth.setTargetValue(widthParameter->load() * 0.01f);
    wetMix.setTargetValue(mixParameter->load() * 0.01f);
    outputGain.setTargetValue(juce::Decibels::decibelsToGain(outputParameter->load()));
    const int requested = juce::roundToInt(modeParameter->load());
    const int channels = getTotalNumInputChannels();
    const int capacity = currentBuffer.getNumSamples();
    if (capacity == 0) return;

    // Finish a running fade before accepting the latest request. Never render a third engine.
    for (int offset = 0; offset < buffer.getNumSamples();)
    {
        if (remaining == 0 && requested != currentMode)
        {
            incomingMode = requested;
            resetEngine(incomingMode);
            remaining = fadeLength;
        }
        const bool fading = remaining > 0;
        int count = juce::jmin(capacity, buffer.getNumSamples() - offset);
        if (fading) count = juce::jmin(count, remaining);

        renderEngine(currentMode, currentBuffer, buffer, offset, count);
        if (fading) renderEngine(incomingMode, incomingBuffer, buffer, offset, count);

        for (int sample = 0; sample < count; ++sample)
        {
            const float blend = fading ? static_cast<float>(fadeLength - remaining + sample + 1)
                                         / static_cast<float>(fadeLength) : 0.0f;
            const float mix = wetMix.getNextValue();
            const float width = stereoWidth.getNextValue();
            const float gain = outputGain.getNextValue();
            float processed[2] {};
            for (int channel = 0; channel < channels; ++channel)
            {
                const float current = currentBuffer.getSample(channel, sample);
                processed[channel] = fading ? (1.0f - blend) * current
                                              + blend * incomingBuffer.getSample(channel, sample)
                                            : current;
            }

            // Narrow only the wet signal, preserving its mid component.
            if (channels == 2 && width < 1.0f)
            {
                const float mid = 0.5f * (processed[0] + processed[1]);
                const float side = 0.5f * (processed[0] - processed[1]);
                processed[0] = mid + width * side;
                processed[1] = mid - width * side;
            }

            for (int channel = 0; channel < channels; ++channel)
            {
                const float dry = buffer.getSample(channel, offset + sample);
                const float mixed = (1.0f - mix) * dry + mix * processed[channel];
                buffer.setSample(channel, offset + sample, mixed * gain);
            }
        }
        offset += count;
        if (fading)
        {
            remaining -= count;
            if (remaining == 0) currentMode = incomingMode;
        }
    }
}

juce::AudioProcessorEditor* ProntoAudioProcessor::createEditor()
{
    return new ProntoAudioProcessorEditor(*this);
}

int ProntoAudioProcessor::getNumPrograms()
{
    return pronto::PresetManager::count();
}

int ProntoAudioProcessor::getCurrentProgram()
{
    // User files are local to the editor. JUCE requires a valid factory slot.
    return juce::jmax(0, presets.current());
}

void ProntoAudioProcessor::setCurrentProgram(int index)
{
    presets.loadFromHost(index);
}

const juce::String ProntoAudioProcessor::getProgramName(int index)
{
    if (!juce::isPositiveAndBelow(index, getNumPrograms())) return {};
    return pronto::PresetManager::name(index);
}

void ProntoAudioProcessor::changeProgramName(int, const juce::String&)
{
    // Factory names are immutable. Use Save Preset for a named user copy.
}

void ProntoAudioProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    auto snapshot = parameters.copyState();
    snapshot.setProperty("factoryIndex", presets.current(), nullptr);
    // A held button is a gesture, not a preset setting.
    snapshot.getChildWithProperty("id", "ptt").setProperty("value", 0.0f, nullptr);
    if (auto state = snapshot.createXml())
        copyXmlToBinary(*state, destData);
}

void ProntoAudioProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    if (auto state = getXmlFromBinary(data, sizeInBytes))
        if (state->hasTagName(parameters.state.getType()))
        {
            auto snapshot = juce::ValueTree::fromXml(*state);
            // Sessions saved before PTT always used automatic detection.
            if (!snapshot.getChildWithProperty("id", "manualPTT").isValid())
                snapshot.appendChild(juce::ValueTree("PARAM", { { "id", "manualPTT" }, { "value", 0.0f } }), nullptr);
            if (!snapshot.getChildWithProperty("id", "ptt").isValid())
                snapshot.appendChild(juce::ValueTree("PARAM", { { "id", "ptt" }, { "value", 0.0f } }), nullptr);
            parameters.replaceState(snapshot);
            presets.restoreIndex(snapshot.getProperty("factoryIndex", -1));
        }
}

juce::AudioProcessorValueTreeState::ParameterLayout ProntoAudioProcessor::createParameters()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    layout.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID { "mode", 1 }, "Mode",
        juce::StringArray { "Telephone", "Walkie-Talkie", "Megaphone" }, 1));
    for (const auto& id : { "tone", "drive", "degrade", "mix" })
        layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID { id, 1 },
            juce::String(id).substring(0, 1).toUpperCase() + juce::String(id).substring(1),
            juce::NormalisableRange<float>(0.0f, 100.0f, 1.0f),
            juce::String(id) == "tone" ? 50.0f : (juce::String(id) == "mix" ? 100.0f : 0.0f)));
    juce::NormalisableRange<float> outputRange(-24.0f, 12.0f, 0.1f);
    outputRange.setSkewForCentre(0.0f);
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID { "output", 1 }, "Output",
        outputRange, 0.0f));
    layout.add(std::make_unique<SwitchParameter>(juce::ParameterID { "squelch", 1 }, "Squelch FX", false));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID { "width", 2 }, "Width",
        juce::NormalisableRange<float>(0.0f, 100.0f, 1.0f), 100.0f));
    layout.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID { "sensitivity", 3 },
        "Squelch Sensitivity", juce::StringArray { "LO", "MID", "HI" }, 1));
    // Separate switches preserve the original three-step sensitivity automation.
    layout.add(std::make_unique<SwitchParameter>(juce::ParameterID { "manualPTT", 4 }, "Manual PTT", false));
    layout.add(std::make_unique<SwitchParameter>(juce::ParameterID { "ptt", 4 }, "PTT", false));
    return layout;
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ProntoAudioProcessor();
}
