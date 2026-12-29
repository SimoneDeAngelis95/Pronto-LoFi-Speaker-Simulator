#include "SquelchFX.h"
#include <algorithm>
#include <cmath>
#include <numbers>

namespace pronto
{
namespace
{
// Keep the receiver's noise bandwidth and FM discriminator independent of host rate.
constexpr double receiverRate = 48000.0;

void bandPass(BiquadFilter& filter, double frequency, double resonance) noexcept
{
    const double omega = 2.0 * std::numbers::pi * frequency / receiverRate;
    const double alpha = std::sin(omega) / (2.0 * resonance);
    filter.setCoefficients(alpha, 0.0, -alpha, 1.0 + alpha, -2.0 * std::cos(omega), 1.0 - alpha);
}

double pulse(double t) noexcept
{
    return t < 0.0 ? 0.0 : std::exp(-4200.0 * t);
}

double bump(double t, double centre, double width) noexcept
{
    const double x = (t - centre) / width;
    return std::abs(x) > 4.0 ? 0.0 : std::exp(-x * x);
}
}

void SquelchFX::Speaker::prepare() noexcept
{
    high.prepare(receiverRate);
    low.prepare(receiverRate);
    high.setParameters(360.0, 0.78);
    low.setParameters(2540.0, 0.84);
    bandPass(presence, 1070.0, 3.8);
    bandPass(cabinet, 480.0, 4.0);
}

void SquelchFX::Speaker::reset() noexcept
{
    high.reset();
    low.reset();
    presence.reset();
    cabinet.reset();
}

double SquelchFX::Speaker::process(double input) noexcept
{
    const double y = low.processSample(std::tanh(2.1 * high.processSample(input)));
    return 0.5 * y + 1.15 * presence.processSample(y) + 0.55 * cabinet.processSample(y);
}

void SquelchFX::prepare(double sampleRate) noexcept
{
    step = receiverRate / std::max(1.0, sampleRate);
    speaker.prepare();
    reset();
}

void SquelchFX::reset() noexcept
{
    random.seed(317);
    position = length = 0;
    previous = next = phase = 0.0;
}

void SquelchFX::triggerOpen() noexcept { start(true); }
void SquelchFX::triggerClose() noexcept { start(false); }

void SquelchFX::start(bool isOpening) noexcept
{
    opening = isOpening;
    const double variation = static_cast<double>(random()) / random.max() - 0.5;
    const double seconds = opening ? 0.045 + 0.016 * variation
        : 0.240 + 0.018 * variation;
    length = static_cast<int>(std::round(seconds * receiverRate));
    position = 0;
    i = q = lastI = flutter = demodulated = 0.0;
    lastQ = 1.0;
    speaker.reset();
    phase = 0.0;
    previous = render();
    next = render();
}

double SquelchFX::gaussian() noexcept
{
    // Bounded approximation to unit-variance Gaussian noise.
    double sum = 0.0;
    for (int n = 0; n < 6; ++n)
        sum += static_cast<double>(random());
    return (sum / random.max() - 3.0) * std::numbers::sqrt2;
}

double SquelchFX::carrierAt(double time) const noexcept
{
    if (opening)
    {
        const double x = time / (length / receiverRate - 0.017);
        return 0.18 + 5.0 * x * x * x;
    }
    return std::max(0.0, 1.9 * std::exp(-21.0 * time)
        + 0.76 * bump(time, 0.086, 0.012) + 4.8 * flutter);
}

double SquelchFX::render() noexcept
{
    if (position >= length)
    {
        ++position;
        return 0.0;
    }
    const double t = position++ / receiverRate;
    const double cutoff = length / receiverRate - 0.017;
    flutter += 0.009 * (gaussian() - flutter);
    i = 0.42 * i + 0.64 * gaussian();
    q = 0.42 * q + 0.64 * gaussian();
    const double inPhase = carrierAt(t) + i;
    // FM discriminator: phase change between consecutive complex samples.
    const double angle = std::atan2(lastI * q - lastQ * inPhase, lastI * inPhase + lastQ * q);
    lastI = inPhase;
    lastQ = q;
    demodulated += 0.055 * (angle - demodulated);
    const double gate = std::clamp(std::min(t / 0.001, (cutoff - t) / 0.0015), 0.0, 1.0);
    const double hiss = gate * demodulated * 7.0 * (1.0 + 2.0 * flutter);
    const double d = opening ? t : t - cutoff;
    const double contact = 1.5 * pulse(d) - 0.67 * pulse(d - 0.0024) + 0.48 * pulse(d - 0.0081)
                         - (opening ? 0.0 : 0.92 * pulse(t));
    const double combined = speaker.process(hiss + contact);
    const double fade = std::min(1.0, (length / receiverRate - t) * 800.0);
    return (opening ? 0.187 : 0.236) * fade * combined;
}

double SquelchFX::processSample() noexcept
{
    if (length == 0) return 0.0;
    const double output = previous + phase * (next - previous);
    phase += step;
    while (phase >= 1.0)
    {
        phase -= 1.0;
        previous = next;
        next = render();
        if (position >= length + 2)
        {
            length = 0;
            break;
        }
    }
    return output;
}
}
