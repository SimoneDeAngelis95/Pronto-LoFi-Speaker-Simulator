#include "WalkieTalkieEngine.h"
#include <cmath>

namespace pronto
{
void WalkieTalkieEngine::prepare(const juce::dsp::ProcessSpec& spec)
{
    rate = spec.sampleRate;
    channels.resize(spec.numChannels);
    compressor.prepare(rate, -20.0, 8.0, 1.0, 60.0);
    squelch.prepare(rate);
    detector.prepare(rate, 1.0, 25.0);
    for (auto& ch : channels)
    {
        ch.high.prepare(rate);
        ch.low.prepare(rate);
        ch.bell.prepare(rate);
        ch.clip.prepare(rate, Saturator::Mode::SoftClip);
        ch.clip.setDrive(parameters.drive);
    }
    noiseHigh.prepare(rate);
    noiseLow.prepare(rate);
    noiseHigh.setParameters(std::min(800.0, rate * 0.4), 0.7071);
    noiseLowSecond.prepare(rate);
    fadeSpeed = -std::expm1(-1.0 / (rate * 0.012));
    tone.reset(rate, 0.02);
    drive.reset(rate, 0.02);
    degrade.reset(rate, 0.02);
    fxMix.reset(rate, 0.005);
    reception.reset(rate, 0.004);
    reset();
}

void WalkieTalkieEngine::reset() noexcept
{
    compressor.reset();
    detector.reset();
    noiseHigh.reset();
    noiseLow.reset();
    noiseLowSecond.reset();
    flutter = 0.0;
    squelch.reset();
    hold = fadeRemaining = 0;
    transmitting = false;
    tone.setCurrentAndTargetValue(parameters.tone);
    drive.setCurrentAndTargetValue(parameters.drive);
    degrade.setCurrentAndTargetValue(parameters.degrade);
    fxMix.setCurrentAndTargetValue(squelchEnabled ? 1.0 : 0.0);
    reception.setCurrentAndTargetValue(1.0);
    updateTone(parameters.tone);
    for (auto& ch : channels)
    {
        ch.high.reset();
        ch.low.reset();
        ch.bell.reset();
        ch.clip.reset();
        ch.clip.setDrive(parameters.drive);
    }
}

void WalkieTalkieEngine::updateTone(double value) noexcept
{
    const double offset = 2.0 * value - 1.0;
    const double ceiling = rate * 0.45;
    const double high = std::min(ceiling, 350.0 * std::exp2(offset));
    const double low = std::min(ceiling, 3000.0 * std::pow(1.6, offset));
    // Fourth-order Butterworth. Keep the static darker than the voice.
    const double cutoff = std::min(ceiling, 2100.0 * std::pow(1.3, offset));
    noiseLow.setParameters(cutoff, 0.54119610);
    noiseLowSecond.setParameters(cutoff, 1.30656296);
    // Match the old noise RMS at 48 kHz and compensate for the narrower band.
    noiseTrim = 1.827 * std::sqrt((rate / 48000.0) * 1300.0 / std::max(400.0, cutoff - 800.0));
    const double centre = std::min(ceiling, 1800.0 * std::pow(1.5, offset));
    for (auto& ch : channels)
    {
        ch.high.setParameters(high, 0.70710678);
        ch.low.setParameters(low, 0.70710678);
        ch.bell.setParameters(centre, 1.3, 5.0);
    }
}

void WalkieTalkieEngine::setParameters(const EngineParameters& values) noexcept
{
    parameters.tone = juce::jlimit(0.0f, 1.0f, values.tone);
    parameters.drive = juce::jlimit(0.0f, 1.0f, values.drive);
    parameters.degrade = juce::jlimit(0.0f, 1.0f, values.degrade);
    tone.setTargetValue(parameters.tone);
    drive.setTargetValue(parameters.drive);
    degrade.setTargetValue(parameters.degrade);
}

void WalkieTalkieEngine::setSquelchEnabled(bool enabled) noexcept
{
    if (enabled == squelchEnabled) return;
    squelchEnabled = enabled;
    fxMix.setTargetValue(enabled ? 1.0 : 0.0);
    if (enabled) squelch.reset();
}

double WalkieTalkieEngine::randomUnit() noexcept
{
    return static_cast<double>(random() - random.min()) / (1.0 + random.max() - random.min());
}

void WalkieTalkieEngine::setSensitivity(int index) noexcept
{
    // Linear thresholds for LO (-24/-32 dB), MID (-30/-38 dB) and the original HI.
    static constexpr Sensitivity profiles[] {
        { 0.06309573, 0.02511886, 0.600 },
        { 0.03162278, 0.01258925, 0.400 },
        { 0.01000000, 0.00400000, 0.200 }
    };
    sensitivity = profiles[juce::jlimit(0, 2, index)];
}

void WalkieTalkieEngine::setPushToTalk(bool manual, bool pressed) noexcept
{
    if (manual != manualPTT)
    {
        transmitting = false;
        hold = 0;
        squelch.reset();
        detector.reset();
    }
    manualPTT = manual;
    pttPressed = pressed;
}

void WalkieTalkieEngine::setTransmitting(bool active) noexcept
{
    if (active == transmitting) return;
    transmitting = active;
    if (!squelchEnabled) return;
    if (active) squelch.triggerOpen();
    else squelch.triggerClose();
}

void WalkieTalkieEngine::detectTransmission(double level) noexcept
{
    if (manualPTT)
    {
        setTransmitting(pttPressed);
        return;
    }
    // Hysteresis and hold prevent repeated clicks between syllables.
    if (!transmitting && level > sensitivity.open)
        setTransmitting(true);
    if (!transmitting) return;
    if (level > sensitivity.close)
        hold = juce::roundToInt(rate * sensitivity.holdSeconds);
    else if (--hold <= 0)
        setTransmitting(false);
}

void WalkieTalkieEngine::process(juce::dsp::AudioBlock<float> block) noexcept
{
    const auto count = std::min(channels.size(), block.getNumChannels());
    for (size_t i = 0; i < block.getNumSamples(); ++i)
    {
        if (tone.isSmoothing()) updateTone(tone.getNextValue());
        if (drive.isSmoothing())
        {
            const double value = drive.getNextValue();
            for (auto& ch : channels) ch.clip.setDrive(value);
        }
        double peak = 0.0;
        for (size_t c = 0; c < count; ++c)
        {
            auto& ch = channels[c];
            ch.input = ch.high.processSample(block.getChannelPointer(c)[i]);
            peak = std::max(peak, std::abs(ch.input));
        }
        // Detect before injecting interference, so noise cannot retrigger the FX.
        const double amount = degrade.getNextValue();
        detectTransmission(detector.processSample(peak));
        const double gain = compressor.gainForPeak(peak);
        const double depth = amount * amount;
        if (fadeRemaining > 0)
        {
            if (--fadeRemaining == 0) reception.setTargetValue(1.0);
        }
        else if (depth > 0 && randomUnit() < 4.0 * depth / rate)
        {
            fadeRemaining = juce::roundToInt(rate * (0.012 + 0.085 * randomUnit()));
            reception.setTargetValue(0.02 + 0.25 * randomUnit());
        }
        const double loss = depth * (1.0 - reception.getNextValue());
        // Slow reception fluctuations raise the static as the signal weakens.
        const double white = 2.0 * randomUnit() - 1.0;
        if (depth > 0.0)
        {
            const double target = 2.0 * fadingRandom() / fadingRandom.max() - 1.0;
            flutter += fadeSpeed * (target - flutter);
        }
        const double weakSignal = depth * std::clamp(0.055 + 1.8 * flutter, 0.0, 0.22);
        const double attenuation = loss + (1.0 - loss) * weakSignal;
        const double band = noiseLowSecond.processSample(noiseLow.processSample(noiseHigh.processSample(white)));
        const double effects = (depth * 0.055 + loss * 0.04 + weakSignal * 0.08) * noiseTrim * band
                             + fxMix.getNextValue() * squelch.processSample();
        for (size_t c = 0; c < count; ++c)
        {
            auto& ch = channels[c];
            const double clipped = ch.clip.processSample(ch.input * gain * 1.8);
            const double voice = ch.bell.processSample(ch.low.processSample(clipped));
            block.getChannelPointer(c)[i] = static_cast<float>((1.0 - attenuation) * voice + effects);
        }
    }
}
}
