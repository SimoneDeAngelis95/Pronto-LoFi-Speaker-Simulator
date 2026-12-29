#include "HornSimulator.h"
#include <algorithm>
#include <cmath>

namespace pronto
{
void HornSimulator::prepare(double sampleRate)
{
    ceiling = sampleRate * 0.45;
    for (auto& band : bands) band.prepare(sampleRate);
    constexpr std::array<double, 3> seconds { 0.0007, 0.0017, 0.0032 };
    for (std::size_t i = 0; i < taps.size(); ++i)
        taps[i] = static_cast<std::size_t>(std::max(1.0, std::round(seconds[i] * sampleRate)));
    delay.resize(taps.back());
    setTone(0.5);
    reset();
}

void HornSimulator::reset() noexcept
{
    for (auto& band : bands) band.reset();
    std::fill(delay.begin(), delay.end(), 0.0);
    cursor = 0;
}

void HornSimulator::setTone(double tone) noexcept
{
    const double ratio = std::pow(1.5, 2.0 * std::clamp(tone, 0.0, 1.0) - 1.0);
    bands[0].setParameters(std::min(ceiling, 850.0 * ratio), 2.0, 3.0);
    bands[1].setParameters(std::min(ceiling, 1400.0 * ratio), 2.5, -3.0);
    bands[2].setParameters(std::min(ceiling, 2200.0 * ratio), 1.8, 7.0);
    bands[3].setParameters(std::min(ceiling, 3600.0 * ratio), 3.0, 4.0);
}

double HornSimulator::processSample(double input) noexcept
{
    for (auto& band : bands) input = band.processSample(input);

    // Read before writing: the oldest sample is the longest reflection.
    constexpr std::array<double, 3> gains { 0.18, 0.12, 0.06 };
    double output = input;
    for (std::size_t i = 0; i < taps.size(); ++i)
    {
        const auto index = cursor < taps[i] ? cursor + delay.size() - taps[i] : cursor - taps[i];
        output += gains[i] * delay[index];
    }
    delay[cursor] = input;
    if (++cursor == delay.size()) cursor = 0;
    return output;
}
}
