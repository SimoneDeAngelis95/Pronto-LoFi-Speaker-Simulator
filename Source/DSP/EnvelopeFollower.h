#pragma once

namespace pronto
{
class EnvelopeFollower
{
public:
    void prepare(double sampleRate, double attackMs, double releaseMs) noexcept;
    void reset() noexcept;
    double processSample(double input) noexcept;

private:
    double attack = 1.0, release = 1.0, level = 0.0;
};
}
