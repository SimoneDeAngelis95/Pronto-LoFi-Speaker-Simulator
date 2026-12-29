#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

// Images are reference-counted by JUCE and shared between slider instances.
class FilmstripSlider final : public juce::Slider
{
public:
    FilmstripSlider(const juce::Image& strip, int numberOfFrames)
        : filmstrip(strip), frames(numberOfFrames)
    {
        jassert(frames > 0 && filmstrip.isValid()
                && filmstrip.getHeight() == filmstrip.getWidth() * frames);
        setSliderStyle(juce::Slider::RotaryVerticalDrag);
        setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
        setPopupDisplayEnabled(true, true, nullptr);
        setMouseDragSensitivity(200);
    }

    void paint(juce::Graphics& g) override
    {
        if (!filmstrip.isValid() || frames < 1)
            return;
        const auto normalised = juce::jlimit(0.0, 1.0, valueToProportionOfLength(getValue()));
        const int frame = juce::roundToInt(normalised * (frames - 1));
        const int size = filmstrip.getHeight() / frames;
        const int side = juce::jmin(getWidth(), getHeight());
        g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
        g.drawImage(filmstrip, (getWidth() - side) / 2, (getHeight() - side) / 2,
                    side, side, 0, frame * size, filmstrip.getWidth(), size);
    }

private:
    juce::Image filmstrip;
    int frames;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(FilmstripSlider)
};
