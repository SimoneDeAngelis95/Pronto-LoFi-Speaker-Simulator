#pragma once
#include <juce_dsp/juce_dsp.h>
#include "EngineParameters.h"
#include "../DSP/HighPassFilter.h"
#include "../DSP/LowPassFilter.h"
#include "../DSP/BellFilter.h"
#include "../DSP/EnvelopeFollower.h"
#include "../DSP/Compressor.h"
#include "../DSP/Saturator.h"
#include "../DSP/SquelchFX.h"
#include <random>
#include <vector>

namespace pronto
{
class WalkieTalkieEngine final
{
public:
    void prepare(const juce::dsp::ProcessSpec& spec);
    void reset() noexcept;
    void setParameters(const EngineParameters& newParameters) noexcept;
    void setPushToTalk(bool manual, bool pressed) noexcept;
    void setSensitivity(int index) noexcept;
    void setSquelchEnabled(bool enabled) noexcept;
    void process(juce::dsp::AudioBlock<float> block) noexcept;

private:
    struct Channel
    {
        HighPassFilter high;
        LowPassFilter low;
        BellFilter bell;
        Saturator clip;
        double input = 0.0;
    };
    void updateTone(double value) noexcept;
    void detectTransmission(double level) noexcept;
    void setTransmitting(bool active) noexcept;
    double randomUnit() noexcept;

    std::vector<Channel> channels;
    SquelchFX squelch;
    Compressor compressor;
    EnvelopeFollower detector;
    HighPassFilter noiseHigh;
    LowPassFilter noiseLow, noiseLowSecond;
    double noiseTrim = 1.0, fadeSpeed = 0.0, flutter = 0.0;
    std::minstd_rand fadingRandom { 2591 };
    juce::SmoothedValue<double> tone, drive, degrade, reception, fxMix;
    std::minstd_rand random { 7171 };
    double rate = 44100.0;
    int hold = 0, fadeRemaining = 0;
    struct Sensitivity
    {
        double open, close, holdSeconds;
    };
    Sensitivity sensitivity { 0.03162278, 0.01258925, 0.400 };
    bool manualPTT = false, pttPressed = false;
    bool transmitting = false;
    EngineParameters parameters;
    bool squelchEnabled = false;
};
}
