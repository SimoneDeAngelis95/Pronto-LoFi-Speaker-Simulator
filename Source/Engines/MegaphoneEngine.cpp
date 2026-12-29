#include "MegaphoneEngine.h"
#include <cmath>

namespace pronto
{
void MegaphoneEngine::Speaker::prepare(double rate) noexcept
{
    const double internalRate = rate * factor;
    envelope.prepare(internalRate, 1.0, 42.0);
    high.prepare(internalRate);
    low.prepare(internalRate);
    high.setParameters(340.0, 0.70710678);

    // Narrow band-pass for the diaphragm rattle (1740 Hz, Q = 2.8).
    const double omega = juce::MathConstants<double>::twoPi * 1740.0 / internalRate;
    const double alpha = std::sin(omega) / (2.0 * 2.8);
    rattle.setCoefficients(alpha, 0.0, -alpha, 1.0 + alpha, -2.0 * std::cos(omega), 1.0 - alpha);
    // Low-frequency cone excursion excites a loose edge in the diaphragm.
    cone.prepare(internalRate);
    cone.setParameters(1050.0, 0.80);
    const double edge = juce::MathConstants<double>::twoPi * 1220.0 / internalRate;
    const double width = std::sin(edge) / 3.6;
    tear.setCoefficients(width, 0.0, -width, 1.0 + width, -2.0 * std::cos(edge), 1.0 - width);

    level.prepare(rate, 14.0, 22.0);
    timeStep = 1.0 / rate;
    const double angle = juce::MathConstants<double>::twoPi * std::min(2680.0, rate * 0.4) / rate;
    cosine = std::cos(angle);
    sine = std::sin(angle);
    reset();
}

void MegaphoneEngine::Speaker::reset() noexcept
{
    previous = 0.0;
    envelope.reset();
    rattle.reset();
    cone.reset();
    tear.reset();
    level.reset();
    real = imag = 0.0;
    high.reset();
    low.reset();
}

double MegaphoneEngine::Speaker::feedbackSample(double input, double wear) noexcept
{
    // A resonant loop fed only by this channel. Sustained peaks can start a howl.
    const double excitation = level.processSample(input);
    if (wear <= 0.0)
    {
        real = imag = 0.0;
        return 0.0;
    }
    const double pressure = std::clamp((excitation - 0.025) * 16.0, 0.0, 1.0);
    const double loop = 1.0 + timeStep * (104.0 * wear * pressure - 46.0);
    const double x = loop * (cosine * real - sine * imag) + input * timeStep * 70.0;
    const double y = loop * (sine * real + cosine * imag);
    // Limit the resonator itself, then bound its contribution to the output.
    const double damping = 1.0 / (1.0 + timeStep * 75.0 * (x * x + y * y));
    real = x * damping;
    imag = y * damping;
    return 0.032 * wear * wear * std::clamp(real, -1.0, 1.0);
}

double MegaphoneEngine::Speaker::processSample(double input, double wear) noexcept
{
    // Interpolate into the nonlinear stage and filter before returning to host rate.
    double output = 0.0;
    for (int step = 1; step <= factor; ++step)
    {
        const double x = previous + (input - previous) * step / factor;
        const double push = std::min(1.0, 6.0 * envelope.processSample(x));
        const double strength = 10.0 + 8.0 * push;
        const double v = x * strength;
        const double limit = v > 0.0 ? 1.0 : 0.67;
        const double excess = std::max(0.0, std::abs(v) - 0.68);
        const double buzz = std::sin(3.2 * excess) * std::min(1.0, 1.6 * excess);
        const double shaped = limit * std::tanh(v / limit) + 0.42 * rattle.processSample(buzz);
        double signal = 0.06 * x + 0.94 * shaped / strength;
        if (wear > 0.0)
        {
            const double excursion = std::abs(cone.processSample(x));
            const double gap = 0.050 - 0.042 * wear;
            const double rub = std::max(0.0, excursion - gap);
            const double rasp = tear.processSample(std::tanh(85.0 * rub));
            signal = signal * (1.0 - 0.24 * wear) + 0.105 * wear * rasp;
        }
        output = low.processSample(high.processSample(signal));
    }
    if (wear <= 0.0)
    {
        cone.reset();
        tear.reset();
    }
    previous = input;
    // Fixed makeup gain calibrated against the reference announcement.
    const double voice = 2.69 * output;
    return voice + feedbackSample(voice, wear);
}

void MegaphoneEngine::prepare(const juce::dsp::ProcessSpec& spec)
{
    const double rate = spec.sampleRate;
    ceiling = rate * 0.45;
    compressor.prepare(rate, -18.0, 5.0, 2.0, 75.0);
    channels.resize(spec.numChannels);
    for (auto& ch : channels)
    {
        ch.high.prepare(rate);
        ch.low.prepare(rate);
        ch.horn.prepare(rate);
        ch.speaker.prepare(rate);
        ch.clip.prepare(rate, Saturator::Mode::HardClip);
        ch.clip.setDrive(parameters.drive);
    }
    tone.reset(rate, 0.02);
    drive.reset(rate, 0.02);
    degrade.reset(rate, 0.02);
    tone.setCurrentAndTargetValue(parameters.tone);
    drive.setCurrentAndTargetValue(parameters.drive);
    degrade.setCurrentAndTargetValue(parameters.degrade);
    updateTone(parameters.tone);
    reset();
}

void MegaphoneEngine::updateTone(double value) noexcept
{
    const double position = 2.0 * value - 1.0;
    const double highHz = juce::jmin(ceiling, 400.0 * std::exp2(position));
    const double lowHz = juce::jmin(ceiling, 5000.0 * std::pow(1.6, position));
    for (auto& ch : channels)
    {
        ch.high.setParameters(highHz, 0.7071067811865476);
        ch.low.setParameters(lowHz, 0.7071067811865476);
        ch.horn.setTone(value);
        // Shape the new harmonics too, so strong saturation preserves the Tone range.
        ch.speaker.low.setParameters(0.9 * lowHz, 0.70710678);
    }
}

void MegaphoneEngine::reset() noexcept
{
    compressor.reset();
    tone.setCurrentAndTargetValue(parameters.tone);
    drive.setCurrentAndTargetValue(parameters.drive);
    degrade.setCurrentAndTargetValue(parameters.degrade);
    updateTone(parameters.tone);
    for (auto& ch : channels)
    {
        ch.high.reset();
        ch.low.reset();
        ch.horn.reset();
        ch.speaker.reset();
        ch.clip.reset();
        ch.clip.setDrive(parameters.drive);
    }
}

void MegaphoneEngine::setParameters(const EngineParameters& values) noexcept
{
    parameters.tone = juce::jlimit(0.0f, 1.0f, values.tone);
    parameters.drive = juce::jlimit(0.0f, 1.0f, values.drive);
    parameters.degrade = juce::jlimit(0.0f, 1.0f, values.degrade);
    tone.setTargetValue(parameters.tone);
    drive.setTargetValue(parameters.drive);
    degrade.setTargetValue(parameters.degrade);
}

void MegaphoneEngine::process(juce::dsp::AudioBlock<float> block) noexcept
{
    const auto count = juce::jmin(channels.size(), block.getNumChannels());
    if (count == 0) return;
    for (size_t i = 0; i < block.getNumSamples(); ++i)
    {
        if (tone.isSmoothing()) updateTone(tone.getNextValue());
        if (drive.isSmoothing())
        {
            const double value = drive.getNextValue();
            for (auto& ch : channels) ch.clip.setDrive(value);
        }

        // A shared detector keeps compression linked in stereo.
        double peak = 0.0;
        for (size_t c = 0; c < count; ++c)
        {
            auto& ch = channels[c];
            ch.input = ch.high.processSample(block.getChannelPointer(c)[i]);
            peak = std::max(peak, std::abs(ch.input));
        }
        const double gain = compressor.gainForPeak(peak);
        const double wear = degrade.getNextValue();
        for (size_t c = 0; c < count; ++c)
        {
            auto& ch = channels[c];
            const double clipped = ch.clip.processSample(ch.input * gain * 1.5);
            const double horn = 0.62 * ch.horn.processSample(ch.low.processSample(clipped));
            const double signal = ch.speaker.processSample(horn, wear);
            block.getChannelPointer(c)[i] = static_cast<float>(signal);
        }
    }
}
}
