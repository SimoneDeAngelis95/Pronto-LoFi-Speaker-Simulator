#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "FilmstripSlider.h"

class ProntoAudioProcessorEditor final : public juce::AudioProcessorEditor,
                                         private juce::Timer
{
public:
    explicit ProntoAudioProcessorEditor(ProntoAudioProcessor&);
    ~ProntoAudioProcessorEditor() override;
    void paint(juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void refreshMode();
    void refreshPreset();
    void showPresetMenu();
    void choosePresetFile(bool save);
    void openPreset(const juce::File&);
    void refreshSensitivity();
    void paintRadio(juce::Graphics&);
    void paintSensitivity(juce::Graphics&);
    void selectMode(int);
    juce::Rectangle<int> scaled(int x, int y, int w, int h) const;
    ProntoAudioProcessor& prontoProcessor;
    std::array<juce::Image, 3> backgrounds, selectors;
    std::array<std::unique_ptr<FilmstripSlider>, 5> knobs;
    std::array<juce::TextButton, 3> modeButtons;
    class WidthSlider final : public juce::Slider
    {
    public:
        void paint(juce::Graphics&) override;
    };
    class InfoButton final : public juce::Button
    {
    public:
        InfoButton();
        void paintButton(juce::Graphics&, bool, bool) override;
    };
    class InfoPopup final : public juce::Button
    {
    public:
        InfoPopup();
        void paintButton(juce::Graphics&, bool, bool) override;
        bool keyPressed(const juce::KeyPress&) override;
    };
    std::array<juce::TextButton, 3> presetButtons;
    std::unique_ptr<juce::FileChooser> presetChooser;
    juce::String presetTitle;
    InfoButton infoButton;
    InfoPopup infoPopup;
    WidthSlider widthSlider;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> widthAttachment;
    class RadioPad final : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        void mouseDown(const juce::MouseEvent&) override;
        void mouseUp(const juce::MouseEvent&) override;
        void visibilityChanged() override;
        void release();
        std::function<void(bool)> onPress;
    private:
        bool held = false;
    };
    RadioPad radioPad;
    int selectedSensitivity = 1;
    bool manualPTT = false, transmitting = false;
    std::unique_ptr<juce::ParameterAttachment> manualAttachment, pttAttachment;
    std::array<juce::TextButton, 4> sensitivityButtons;
    std::unique_ptr<juce::ParameterAttachment> sensitivityAttachment;
    juce::ImageButton squelchOn, squelchOff;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>, 5> attachments;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> squelchAttachment;
    juce::TooltipWindow tooltips { this, 600 };
    int mode = -1;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ProntoAudioProcessorEditor)
};
