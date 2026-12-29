#pragma once

namespace pronto
{
class Compressor
{
public:
    void prepare(double sampleRate, double thresholdDb, double ratio, double attackMs, double releaseMs) noexcept;
    void reset() noexcept;
    double gainForPeak(double peak) noexcept;

private:
    double threshold = 1.0, exponent = 0.0;
    double attack = 1.0, release = 1.0, envelope = 0.0;
};
}
