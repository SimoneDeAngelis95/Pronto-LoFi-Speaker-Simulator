#include "HighPassFilter.h"
#include <cmath>
#include <numbers>

namespace pronto
{
bool HighPassFilter::prepare(double newSampleRate) noexcept
{
    if (!std::isfinite(newSampleRate) || newSampleRate <= 0.0)
        return false;
    
    sampleRate = newSampleRate;
    biquad = BiquadFilter {};
    return true;
}

bool HighPassFilter::setParameters(double frequency, double q) noexcept
{
    if (!std::isfinite(frequency) || !std::isfinite(q)
        || frequency <= 0.0 || frequency >= sampleRate * 0.5 || q <= 0.0)
        return false;
    const double omega = 2.0 * std::numbers::pi * frequency / sampleRate;
    const double cosine = std::cos(omega);
    const double alpha = std::sin(omega) / (2.0 * q);
    const double numerator = 1.0 + cosine;
    return biquad.setCoefficients(numerator / 2.0, -numerator, numerator / 2.0,
                                  1.0 + alpha, -2.0 * cosine, 1.0 - alpha);
}

double HighPassFilter::processSample(double input) noexcept
{
    return biquad.processSample(input);
}

void HighPassFilter::reset() noexcept
{
    biquad.reset();
}
}
