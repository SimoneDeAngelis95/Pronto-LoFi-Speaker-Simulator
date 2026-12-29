#pragma once
#include "BiquadFilter.h"

namespace pronto
{
class BellFilter
{
public:
    bool prepare(double newSampleRate) noexcept;
    bool setParameters(double frequency, double q, double gainDb) noexcept;
    double processSample(double input) noexcept;
    void reset() noexcept;

private:
    double sampleRate = 44100.0;
    BiquadFilter biquad;
};
}
