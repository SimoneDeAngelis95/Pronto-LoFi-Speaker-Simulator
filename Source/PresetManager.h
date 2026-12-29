#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include <atomic>

namespace pronto
{
class PresetManager final
{
public:
    explicit PresetManager(juce::AudioProcessorValueTreeState&);
    static int count();
    static juce::String name(int index);
    static int mode(int index);
    int current() const;
    juce::String displayName() const;
    void load(int index);
    void loadFromHost(int index);
    void restoreIndex(int index) noexcept;
    void step(int direction);
    bool saveFile(const juce::File&);
    bool loadFile(const juce::File&);
    static juce::File folder();

private:
    using Values = std::array<int, 8>;
    struct Preset
    {
        const char* title;
        Values values;
    };
    static const Preset factory[];
    Values read() const;
    void apply(const Values&, bool userGesture);
    void notifyHost();
    void remember(const juce::String&, const Values&);
    juce::AudioProcessorValueTreeState& state;
    std::array<juce::RangedAudioParameter*, 8> controls {};
    std::atomic<int> selected { 0 };
};
}
