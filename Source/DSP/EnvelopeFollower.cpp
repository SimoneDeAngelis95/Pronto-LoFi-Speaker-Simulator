#include "EnvelopeFollower.h"
#include <cmath>

namespace pronto
{
void EnvelopeFollower::prepare(double sampleRate, double attackMs, double releaseMs) noexcept
{
    const auto coefficient = [sampleRate](double ms)
    {
        return ms > 0.0 ? -std::expm1(-1000.0 / (ms * sampleRate)) : 1.0;
    };
    attack = coefficient(attackMs);
    release = coefficient(releaseMs);
    reset();
}

void EnvelopeFollower::reset() noexcept
{
    level = 0.0;
}

double EnvelopeFollower::processSample(double input) noexcept
{
    const double peak = std::abs(input);
    level += (peak > level ? attack : release) * (peak - level);
    return level;
}
}
