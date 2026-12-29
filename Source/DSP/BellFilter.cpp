#include "BellFilter.h"
#include <cmath>
#include <numbers>

namespace pronto
{
bool BellFilter::prepare(double newSampleRate) noexcept
{
    if (!std::isfinite(newSampleRate) || newSampleRate <= 0.0)
        return false;
    sampleRate = newSampleRate;
    biquad = BiquadFilter {};
    return true;
}

bool BellFilter::setParameters(double frequency, double q, double gainDb) noexcept
{
    if (!std::isfinite(frequency) || !std::isfinite(q) || !std::isfinite(gainDb)
        || frequency <= 0.0 || frequency >= sampleRate * 0.5 || q <= 0.0)
        return false;

    // RBJ peaking EQ. A is the square root of the linear gain.
    const double A = std::pow(10.0, gainDb / 40.0);
    if (!std::isfinite(A) || A <= 0.0)
        return false;
    const double omega = 2.0 * std::numbers::pi * frequency / sampleRate;
    const double alpha = std::sin(omega) / (2.0 * q);
    const double b1 = -2.0 * std::cos(omega);

    return biquad.setCoefficients(1.0 + alpha * A, b1, 1.0 - alpha * A,
                                  1.0 + alpha / A, b1, 1.0 - alpha / A);
}

double BellFilter::processSample(double input) noexcept
{
    return biquad.processSample(input);
}

void BellFilter::reset() noexcept
{
    biquad.reset();
}
}
