#pragma once
#include <juce_dsp/juce_dsp.h>
#include "EngineParameters.h"
#include "../DSP/HornSimulator.h"
#include "../DSP/HighPassFilter.h"
#include "../DSP/LowPassFilter.h"
#include "../DSP/Compressor.h"
#include "../DSP/Saturator.h"
#include "../DSP/EnvelopeFollower.h"
#include <vector>

namespace pronto
{
class MegaphoneEngine final
{
public:
    void prepare(const juce::dsp::ProcessSpec& spec);
    void reset() noexcept;
    void setParameters(const EngineParameters& newParameters) noexcept;
    void process(juce::dsp::AudioBlock<float> block) noexcept;

private:
    struct Speaker
    {
        void prepare(double rate) noexcept;
        void reset() noexcept;
        double processSample(double input, double wear) noexcept;

        static constexpr int factor = 4;
        EnvelopeFollower envelope;
        BiquadFilter rattle, tear;
        LowPassFilter cone;
        double feedbackSample(double input, double wear) noexcept;
        EnvelopeFollower level;
        double real = 0.0, imag = 0.0, cosine = 0.0, sine = 0.0, timeStep = 0.0;
        HighPassFilter high;
        LowPassFilter low;
        double previous = 0.0;
    };

    struct Channel
    {
        HighPassFilter high;
        LowPassFilter low;
        HornSimulator horn;
        Speaker speaker;
        Saturator clip;
        double input = 0.0;
    };

    void updateTone(double tone) noexcept;
    std::vector<Channel> channels;
    Compressor compressor;
    juce::SmoothedValue<double> tone, drive, degrade;
    double ceiling = 0.0;
    EngineParameters parameters;
};
}
