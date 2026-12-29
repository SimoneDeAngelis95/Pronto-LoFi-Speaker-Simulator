#include "Compressor.h"
#include <algorithm>
#include <cmath>

namespace pronto
{
void Compressor::prepare(double sampleRate, double thresholdDb, double ratio, double attackMs, double releaseMs) noexcept
{
    const auto coefficient = [sampleRate](double ms)
    {
        return ms > 0.0 ? -std::expm1(-1000.0 / (ms * sampleRate)) : 1.0;
    };
    attack = coefficient(attackMs);
    release = coefficient(releaseMs);
    threshold = std::pow(10.0, thresholdDb / 20.0);
    exponent = 1.0 / std::max(1.0, ratio) - 1.0;
    reset();
}

void Compressor::reset() noexcept
{
    envelope = 0.0;
}

double Compressor::gainForPeak(double peak) noexcept
{
    peak = std::abs(peak);
    envelope += (peak > envelope ? attack : release) * (peak - envelope);
    return envelope > threshold ? std::pow(envelope / threshold, exponent) : 1.0;
}
}
