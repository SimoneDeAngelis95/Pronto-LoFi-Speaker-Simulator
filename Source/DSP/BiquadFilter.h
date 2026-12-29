#pragma once

namespace pronto
{
// One channel, Direct Form I. Coefficients and history use double precision.
class BiquadFilter
{
public:
    // Invalid coefficients leave the current filter unchanged.
    bool setCoefficients(double numerator0, double numerator1, double numerator2, double denominator0, double denominator1, double denominator2) noexcept;

    double processSample(double x) noexcept;

    void reset() noexcept;

private:
    double b0 = 1.0, b1 = 0.0, b2 = 0.0;
    double a1 = 0.0, a2 = 0.0;
    double x1 = 0.0, x2 = 0.0, y1 = 0.0, y2 = 0.0;
};
}
