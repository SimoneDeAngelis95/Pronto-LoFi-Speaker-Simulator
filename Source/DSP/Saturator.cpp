#include "Saturator.h"
#include <algorithm>
#include <cmath>
#include <numbers>

namespace pronto
{
void Saturator::prepare(double sampleRate, Mode newMode) noexcept
{
    mode = newMode;
    dcRate = 1.0 - std::exp(-2.0 * std::numbers::pi * 10.0 / sampleRate);
    setDrive(0.0);
    reset();
}

void Saturator::reset() noexcept
{
    dc = 0.0;
}

void Saturator::setDrive(double normalizedDrive) noexcept
{
    const double drive = std::clamp(normalizedDrive, 0.0, 1.0);
    // Keep a little curvature at zero and give the lower range finer control.
    hardness = 0.25 + 11.75 * drive * drive;
    // Approximate level matching around a 0.22 peak input.
    compensation = std::hypot(1.0 / hardness, 0.22);
}

double Saturator::processSample(double input) noexcept
{
    const double x = input * hardness;
    if (mode == Mode::HardClip)
        return std::clamp(x, -1.0, 1.0) * compensation;

    const double soft = std::tanh(x);
    if (mode == Mode::SoftClip)
        return soft * compensation;

    // Unequal positive and negative peaks add even harmonics.
    const double shaped = compensation * soft / (1.0 + 0.18 * soft);
    // Remove the DC offset introduced by the asymmetric curve.
    dc += dcRate * (shaped - dc);
    return shaped - dc;
}
}
