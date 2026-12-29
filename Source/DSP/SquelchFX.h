#pragma once
#include "HighPassFilter.h"
#include "LowPassFilter.h"
#include <random>

namespace pronto
{
class SquelchFX final
{
public:
    void prepare(double sampleRate) noexcept;
    void reset() noexcept;
    void triggerOpen() noexcept;
    void triggerClose() noexcept;
    double processSample() noexcept;

private:
    struct Speaker
    {
        void prepare() noexcept;
        void reset() noexcept;
        double process(double input) noexcept;
        HighPassFilter high;
        LowPassFilter low;
        BiquadFilter presence, cabinet;
    };

    void start(bool opening) noexcept;
    double render() noexcept;
    double carrierAt(double time) const noexcept;
    double gaussian() noexcept;

    Speaker speaker;
    std::minstd_rand random { 317 };
    double step = 1.0, phase = 0.0, previous = 0.0, next = 0.0;
    double i = 0.0, q = 0.0, lastI = 0.0, lastQ = 1.0;
    double flutter = 0.0, demodulated = 0.0;
    int position = 0, length = 0;
    bool opening = false;
};
}
