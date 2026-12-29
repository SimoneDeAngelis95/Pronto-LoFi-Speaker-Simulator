#pragma once
#include "BiquadFilter.h"

namespace pronto
{
// Mono second-order filter (12 dB/octave), composed from one biquad.
class HighPassFilter
{
public:
    // Prepare restores bypass and clears history; call setParameters afterwards.
    bool prepare(double newSampleRate) noexcept;

    // RBJ Audio EQ Cookbook: https://www.w3.org/TR/audio-eq-cookbook/
    // Call outside concurrent processing. No smoothing is applied here.
    bool setParameters(double frequency, double q) noexcept;

    double processSample(double input) noexcept;
    void reset() noexcept;

private:
    double sampleRate = 44100.0;
    BiquadFilter biquad;
};
}
