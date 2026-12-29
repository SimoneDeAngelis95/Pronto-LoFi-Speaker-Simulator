#pragma once
#include "BellFilter.h"
#include <array>
#include <cstddef>
#include <vector>

namespace pronto
{
class HornSimulator final
{
public:
    void prepare(double sampleRate);
    void reset() noexcept;
    void setTone(double tone) noexcept;
    double processSample(double input) noexcept;

private:
    std::array<BellFilter, 4> bands;
    std::array<std::size_t, 3> taps {};
    std::vector<double> delay;
    std::size_t cursor = 0;
    double ceiling = 0.0;
};
}
