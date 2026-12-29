#include "AnalogDegrader.h"
#include <algorithm>
#include <cmath>

namespace pronto
{
void AnalogDegrader::prepare(double sampleRate) noexcept
{
    rate = sampleRate;
    flutterStep = 1.0 - std::exp(-1.0 / (0.035 * rate));
    fadeLength = std::max(1, static_cast<int>(0.003 * rate));
    reset();
}

void AnalogDegrader::reset() noexcept
{
    bounceRemaining = flutterRemaining = dropLength = dropRemaining = 0;
    flutter = target = crackle = decay = 0.0;
}

double AnalogDegrader::randomUnit() noexcept
{
    return static_cast<double>(random() - random.min()) / (1.0 + random.max() - random.min());
}

double AnalogDegrader::flutterGain(double depth) noexcept
{
    if (flutterRemaining <= 0)
    {
        target = 2.0 * randomUnit() - 1.0;
        flutterRemaining = static_cast<int>(rate * (0.045 + 0.18 * randomUnit()));
    }
    --flutterRemaining;
    flutter += flutterStep * (target - flutter);
    return 1.0 + 0.32 * depth * flutter;
}

double AnalogDegrader::dropoutGain(double depth) noexcept
{
    // Probability per sample keeps the event rate independent of sample rate.
    if (dropRemaining == 0 && randomUnit() < 1.6 * depth * depth / rate)
    {
        dropLength = 2 * fadeLength + static_cast<int>(rate * (0.004 + 0.036 * randomUnit()));
        dropRemaining = dropLength;
    }
    if (dropRemaining == 0) return 1.0;

    const int edge = std::min(dropLength - dropRemaining, dropRemaining - 1);
    --dropRemaining;
    const double envelope = std::min(1.0, static_cast<double>(edge) / fadeLength);
    return 1.0 - 0.96 * depth * envelope;
}

double AnalogDegrader::crackleSample(double depth) noexcept
{
    if (bounceRemaining > 0) --bounceRemaining;
    else if (randomUnit() < 3.0 * depth / rate)
        bounceRemaining = static_cast<int>(rate * (0.008 + 0.035 * randomUnit()));

    if (randomUnit() < (bounceRemaining > 0 ? 125.0 : 2.0 * depth) / rate)
    {
        crackle = 0.065 * (2.0 * randomUnit() - 1.0);
        decay = std::exp(-1.0 / (rate * (0.00015 + 0.0015 * randomUnit())));
    }
    const double sample = crackle;
    crackle *= decay;
    return depth * sample;
}

AnalogDegrader::Frame AnalogDegrader::nextFrame(double amount) noexcept
{
    if (amount <= 0.0) return {};
    amount = std::min(amount, 1.0);
    const double depth = amount * amount;
    const double gain = flutterGain(depth) * dropoutGain(depth);
    const double hiss = 0.012 * depth * (2.0 * randomUnit() - 1.0);
    return { gain, hiss + crackleSample(depth) };
}
}
