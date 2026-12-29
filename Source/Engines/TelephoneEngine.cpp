#include "TelephoneEngine.h"
#include <cmath>

namespace pronto
{
void TelephoneEngine::prepare(const juce::dsp::ProcessSpec& spec)
{
    jassert(spec.sampleRate > 0.0 && spec.maximumBlockSize > 0 && spec.numChannels > 0);
    
    const double rate = spec.sampleRate;
    grainStep = 1.0 - std::exp(-juce::MathConstants<double>::twoPi * 1950.0 / rate);
    compressor.prepare(rate, -18.0, 3.0, 2.5, 85.0);
    degrader.prepare(rate);
    smoothedDegrade.reset(spec.sampleRate, 0.02);
    smoothedDegrade.setCurrentAndTargetValue(parameters.degrade);
    ceiling = spec.sampleRate * 0.45;
    channels.resize(spec.numChannels);
    for (auto& channel : channels)
    {
        channel.highPass.prepare(spec.sampleRate);
        channel.saturator.prepare(spec.sampleRate, Saturator::Mode::Asymmetric);
        channel.saturator.setDrive(parameters.drive);
        channel.lowPass.prepare(spec.sampleRate);
        channel.bell.prepare(rate);
        channel.body.prepare(rate);
        channel.notch.prepare(rate);
        channel.receiver.prepare(rate);
        channel.coupling.prepare(rate);
        channel.body.setParameters(juce::jmin(890.0, ceiling), 2.1, 4.5);
        channel.notch.setParameters(juce::jmin(1280.0, ceiling), 3.0, -4.5);
        channel.receiver.setParameters(juce::jmin(2450.0, ceiling), 2.7, 5.5);
        channel.coupling.setParameters(juce::jmin(180.0, ceiling), 0.7071067811865476);
    }
    smoothedDrive.reset(spec.sampleRate, 0.02);
    smoothedDrive.setCurrentAndTargetValue(parameters.drive);
    smoothedTone.reset(spec.sampleRate, 0.02);
    smoothedTone.setCurrentAndTargetValue(parameters.tone);
    reset();
}

void TelephoneEngine::updateFilters(double tone, double degrade) noexcept
{
    // Interpolate in octaves, keeping the original cutoffs at the midpoint.
    const double position = 2.0 * tone - 1.0;
    const double highPassHz = 300.0 * std::exp2(position) * (1.0 + 1.2 * degrade);
    const double upperLimit = position < 0.0
        ? 3400.0 * std::pow(3400.0 / 1800.0, position)
        : 3400.0 * std::pow(6000.0 / 3400.0, position);

    const double lowPassHz = upperLimit * (1.0 - 0.36 * degrade);
    const double bellHz = 1500.0 * std::pow(1.5, position);
    constexpr double butterworthQ = 0.7071067811865476;
    for (auto& channel : channels)
    {
        const bool highReady = channel.highPass.setParameters(juce::jmin(highPassHz, ceiling), butterworthQ);
        const bool lowReady = channel.lowPass.setParameters(juce::jmin(lowPassHz, ceiling), butterworthQ);
        const bool bellReady = channel.bell.setParameters(juce::jmin(bellHz, ceiling), 1.2, 4.0);
        jassert(highReady && lowReady && bellReady);
        juce::ignoreUnused(highReady, lowReady, bellReady);
    }
}

void TelephoneEngine::reset() noexcept
{
    degrader.reset();
    compressor.reset();
    carbon.seed(711);
    grain = 0.0;
    smoothedTone.setCurrentAndTargetValue(parameters.tone);
    smoothedDrive.setCurrentAndTargetValue(parameters.drive);
    smoothedDegrade.setCurrentAndTargetValue(parameters.degrade);
    updateFilters(parameters.tone, parameters.degrade);
    for (auto& channel : channels)
    {
        channel.highPass.reset();
        channel.saturator.reset();
        channel.saturator.setDrive(parameters.drive);
        channel.lowPass.reset();
        channel.bell.reset();
        channel.body.reset();
        channel.notch.reset();
        channel.receiver.reset();
        channel.coupling.reset();
    }
}

void TelephoneEngine::setParameters(const EngineParameters& newParameters) noexcept
{
    parameters.tone = juce::jlimit(0.0f, 1.0f, newParameters.tone);
    smoothedTone.setTargetValue(parameters.tone);
    parameters.drive = juce::jlimit(0.0f, 1.0f, newParameters.drive);
    smoothedDrive.setTargetValue(parameters.drive);
    parameters.degrade = juce::jlimit(0.0f, 1.0f, newParameters.degrade);
    smoothedDegrade.setTargetValue(parameters.degrade);
}

void TelephoneEngine::process(juce::dsp::AudioBlock<float> block) noexcept
{
    juce::ScopedNoDenormals noDenormals;
    jassert(block.getNumChannels() <= channels.size());
    const auto count = juce::jmin(block.getNumChannels(), channels.size());
    for (size_t i = 0; i < block.getNumSamples(); ++i)
    {
        // Both channels follow the same ramp. Fixed settings require no recalculation.
        const bool moving = smoothedTone.isSmoothing() || smoothedDegrade.isSmoothing();
        const double amount = smoothedDegrade.getNextValue();
        if (moving)
        {
            updateFilters(smoothedTone.getNextValue(), amount);
            if (amount <= 0.0) degrader.reset();
        }
        const auto line = degrader.nextFrame(amount);

        if (smoothedDrive.isSmoothing())
        {
            const double drive = smoothedDrive.getNextValue();
            for (auto& filters : channels)
                filters.saturator.setDrive(drive);
        }

        // Shared pressure detector and contact fluctuations keep a mono voice centred.
        double peak = 0.0;
        for (size_t channel = 0; channel < count; ++channel)
        {
            auto& filters = channels[channel];
            filters.signal = filters.highPass.processSample(block.getChannelPointer(channel)[i]);
            peak = std::max(peak, std::abs(filters.signal));
        }
        const double gain = compressor.gainForPeak(peak);
        const double noise = 2.0 * carbon() / carbon.max() - 1.0;
        grain += grainStep * (noise - grain);
        for (size_t channel = 0; channel < count; ++channel)
        {
            auto& filters = channels[channel];
            auto& sample = block.getChannelPointer(channel)[i];
            // Carbon contact resistance varies with diaphragm pressure.
            const double x = filters.signal * gain;
            const double pressure = std::tanh(5.0 * x);
            const double capsule = x * (1.0 + 0.24 * std::abs(pressure) * grain) / (1.0 + 0.19 * pressure);
            const double transmitted = filters.saturator.processSample(capsule) * line.gain + line.noise;
            const double limited = filters.lowPass.processSample(filters.coupling.processSample(transmitted));
            const double body = filters.body.processSample(filters.bell.processSample(limited));
            sample = static_cast<float>(filters.receiver.processSample(filters.notch.processSample(body)));
        }
    }
}
}
