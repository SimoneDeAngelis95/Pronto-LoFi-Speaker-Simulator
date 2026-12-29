#include "BiquadFilter.h"
#include <cmath>

namespace pronto
{
bool BiquadFilter::setCoefficients(double numerator0, double numerator1, double numerator2, double denominator0, double denominator1, double denominator2) noexcept
{
    if (!std::isfinite(denominator0) || denominator0 == 0.0)
        return false;
    
    const double nb0 = numerator0 / denominator0;
    const double nb1 = numerator1 / denominator0;
    const double nb2 = numerator2 / denominator0;
    const double na1 = denominator1 / denominator0;
    const double na2 = denominator2 / denominator0;
    
    if (!std::isfinite(nb0) || !std::isfinite(nb1) || !std::isfinite(nb2) || !std::isfinite(na1) || !std::isfinite(na2))
        return false;
    
    // Strict stability conditions for a real second-order denominator.
    if (std::abs(na2) >= 1.0 || 1.0 + na1 + na2 <= 0.0 || 1.0 - na1 + na2 <= 0.0)
        return false;
    
    b0 = nb0;
    b1 = nb1;
    b2 = nb2;
    a1 = na1;
    a2 = na2;
    return true;
}

double BiquadFilter::processSample(double x) noexcept
{
    const double y = b0 * x + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2;
    // Shift older history first, before storing the current samples.
    x2 = x1;
    x1 = x;
    y2 = y1;
    y1 = y;
    return y;
}

void BiquadFilter::reset() noexcept
{
    x1 = x2 = y1 = y2 = 0.0;
}
}
