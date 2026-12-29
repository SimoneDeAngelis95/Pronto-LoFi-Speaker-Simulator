#pragma once
#include <juce_dsp/juce_dsp.h>
#include "EngineParameters.h"
#include "../DSP/LowPassFilter.h"
#include "../DSP/HighPassFilter.h"
#include "../DSP/BellFilter.h"
#include "../DSP/Saturator.h"
#include "../DSP/AnalogDegrader.h"
#include <vector>
#include "../DSP/Compressor.h"

namespace pronto
{


    class TelephoneEngine final
    {
    public:
        void prepare(const juce::dsp::ProcessSpec& spec);
        void reset() noexcept;
        void setParameters(const EngineParameters& newParameters) noexcept;
        void process(juce::dsp::AudioBlock<float> block) noexcept;

    private:
        struct ChannelFilters
        {
            HighPassFilter highPass;
            Saturator saturator;
            LowPassFilter lowPass;
            BellFilter bell, body, notch, receiver;
            HighPassFilter coupling;
            double signal = 0.0;
        };
        void updateFilters(double tone, double degrade) noexcept;
        Compressor compressor;
        std::minstd_rand carbon { 711 };
        double grain = 0.0, grainStep = 0.0;
        AnalogDegrader degrader;
        juce::SmoothedValue<double> smoothedDegrade;
        double ceiling = 0.0;
        juce::SmoothedValue<double> smoothedTone, smoothedDrive;
        std::vector<ChannelFilters> channels;
        EngineParameters parameters;
    };
}
