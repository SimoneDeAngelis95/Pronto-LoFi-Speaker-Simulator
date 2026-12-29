#include "PluginEditor.h"
#include <iostream>
#include <stdexcept>

namespace
{
double telephoneResponseDb(double rate, double hz, double high, double low, double centre)
{
    using Coeffs = juce::dsp::IIR::Coefficients<double>;
    const auto hp = Coeffs::makeHighPass(rate, high);
    const auto lp = Coeffs::makeLowPass(rate, low);
    const auto bell = Coeffs::makePeakFilter(rate, centre, 1.2, juce::Decibels::decibelsToGain(4.0));
    const auto peak = [rate, hz](double centreHz, double q, double db)
    {
        return Coeffs::makePeakFilter(rate, centreHz, q, juce::Decibels::decibelsToGain(db))->getMagnitudeForFrequency(hz, rate);
    };
    const double receiver = peak(890, 2.1, 4.5) * peak(1280, 3, -4.5) * peak(2450, 2.7, 5.5)
                          * Coeffs::makeHighPass(rate, 180.0)->getMagnitudeForFrequency(hz, rate);
    // Small-signal response includes the saturator's compensation and DC blocker.
    const double pole = std::exp(-juce::MathConstants<double>::twoPi * 10.0 / rate);
    const double sine = std::sin(juce::MathConstants<double>::pi * hz / rate);
    const double dcGain = 2 * pole * sine / std::hypot(1 - pole, 2 * std::sqrt(pole) * sine);
    return juce::Decibels::gainToDecibels(receiver * dcGain * std::hypot(1.0, 0.25 * 0.22) * hp->getMagnitudeForFrequency(hz, rate)
        * lp->getMagnitudeForFrequency(hz, rate) * bell->getMagnitudeForFrequency(hz, rate));
}

void checkTelephoneFilters()
{
    for (double rate : { 44100.0, 48000.0, 96000.0 })
    {
        pronto::TelephoneEngine engine;
        engine.prepare({ rate, 127, 2 });
        for (double frequency : { 50.0, 300.0, 890.0, 1280.0, 2450.0, 1000.0, 1500.0, 3400.0, 10000.0 })
        {
            engine.reset();
            double inputEnergy = 0.0, outputEnergy = 0.0;
            juce::AudioBuffer<float> block(2, 127);
            for (int offset = 0; offset < static_cast<int>(rate); offset += 127)
            {
                const int count = juce::jmin(127, static_cast<int>(rate) - offset);
                block.clear();
                for (int i = 0; i < count; ++i)
                {
                    const float input = 0.01f * static_cast<float>(std::sin(juce::MathConstants<double>::twoPi
                                                                   * frequency * (offset + i) / rate));
                    block.setSample(0, i, input);
                    if (offset > static_cast<int>(rate / 2)) inputEnergy += input * input;
                }
                engine.process(juce::dsp::AudioBlock<float>(block).getSubBlock(0, static_cast<size_t>(count)));
                for (int i = 0; i < count; ++i)
                {
                    const float output = block.getSample(0, i);
                    if (!std::isfinite(output) || block.getSample(1, i) != 0.0f)
                        throw std::runtime_error("Telephone filter instability or stereo crosstalk");
                    if (offset > static_cast<int>(rate / 2)) outputEnergy += output * output;
                }
            }
            const double gainDb = 10.0 * std::log10(outputEnergy / inputEnergy);
            const double expected = telephoneResponseDb(rate, frequency, 300, 3400, 1500);
            if (!(std::abs(gainDb - expected) < 0.1))
                throw std::runtime_error("Telephone frequency response outside expected limits");
        }
        engine.reset();
        juce::AudioBuffer<float> silence(2, 127);
        silence.clear();
        engine.process(juce::dsp::AudioBlock<float>(silence));
        if (silence.getMagnitude(0, 127) != 0.0f)
            throw std::runtime_error("Telephone reset left filter history");
    }
}
}

static void compareCustomFilters()
{
    for (double rate : { 44100.0, 48000.0, 96000.0 })
        for (double frequency : { 300.0, 3400.0 })
            for (double q : { 0.5, 0.7071067811865476, 2.0 })
                for (bool high : { false, true })
                {
                    pronto::LowPassFilter low;
                    pronto::HighPassFilter highPass;
                    low.prepare(rate); highPass.prepare(rate);
                    if (!low.setParameters(frequency, q) || !highPass.setParameters(frequency, q))
                        throw std::runtime_error("Valid filter configuration rejected");
                    juce::dsp::IIR::Filter<double> reference;
                    reference.coefficients = high
                        ? juce::dsp::IIR::Coefficients<double>::makeHighPass(rate, frequency, q)
                        : juce::dsp::IIR::Coefficients<double>::makeLowPass(rate, frequency, q);
                    for (int n = 0; n < 8192; ++n)
                    {
                        const double input = n == 0 ? 1.0 : 0.2 * std::sin(n * 0.137);
                        const double actual = high ? highPass.processSample(input) : low.processSample(input);
                        if (std::abs(actual - reference.processSample(input)) > 1.0e-9)
                            throw std::runtime_error("Custom biquad differs from JUCE reference");
                    }
                }
    pronto::BiquadFilter identity;
    if (std::abs(identity.processSample(0.25) - 0.25) > 1.0e-15
        || identity.setCoefficients(1, 0, 0, 0, 0, 0)
        || identity.setCoefficients(1, 0, 0, 1, 0, 2)
        || std::abs(identity.processSample(-0.5) + 0.5) > 1.0e-15)
        throw std::runtime_error("Biquad bypass or invalid coefficient handling failed");
    pronto::LowPassFilter low;
    if (low.prepare(0) || low.setParameters(0, 1) || low.setParameters(22050, 1)
        || low.setParameters(1000, 0))
        throw std::runtime_error("Invalid filter parameters accepted");
}

static void checkSwitchState()
{
    ProntoAudioProcessor processor;
    for (const auto* id : { "squelch", "manualPTT", "ptt" })
    {
        auto* parameter = processor.parameters.getParameter(id);
        const auto* raw = processor.parameters.getRawParameterValue(id);
        auto verify = [&](float expected)
        {
            if (parameter->getValue() != expected || raw->load() != expected)
                throw std::runtime_error(std::string("Non-binary or incorrect switch state: ") + id);
        };
        for (float saved : { 0.0f, 1.0f })
        {
            parameter->setValueNotifyingHost(saved);
            juce::MemoryBlock state;
            processor.getStateInformation(state);
            for (float input : { 0.0f, 0.352429f, 0.499f, 0.5f, 0.76f, 1.0f })
            {
                parameter->setValueNotifyingHost(input);
                verify(input >= 0.5f ? 1.0f : 0.0f);
                processor.setStateInformation(state.getData(), static_cast<int>(state.getSize()));
                verify(juce::String(id) == "ptt" ? 0.0f : saved);
            }
        }
    }
}

static void checkTelephoneTone()
{
    ProntoAudioProcessor processor;
    processor.parameters.getParameter("mode")->setValueNotifyingHost(0.0f);
    auto* tone = processor.parameters.getParameter("tone");
    tone->setValueNotifyingHost(0.0f);
    processor.prepareToPlay(48000, 127);
    juce::MidiBuffer midi;
    juce::AudioBuffer<float> audio(2, 9600);
    auto checkResponse = [&](double hz, double high, double low, double centre)
    {
        double energy = 0.0;
        for (int i = 0; i < audio.getNumSamples(); ++i)
        {
            const float x = 0.01f * static_cast<float>(std::sin(juce::MathConstants<double>::twoPi * hz * i / 48000.0));
            audio.setSample(0, i, x);
            audio.setSample(1, i, x);
        }
        processor.processBlock(audio, midi);
        for (int i = 0; i < audio.getNumSamples(); ++i)
        {
            const float y = audio.getSample(0, i);
            if (!std::isfinite(y) || std::abs(y - audio.getSample(1, i)) > 1e-6f)
                throw std::runtime_error("Tone ramp lost stereo alignment");
            if (i >= 4800) energy += y * y;
        }
        if (!(std::abs(10.0 * std::log10(energy / (2400.0 * 0.01 * 0.01)) - telephoneResponseDb(48000, hz, high, low, centre)) < 0.1))
            throw std::runtime_error("Unexpected telephone response");
    };
    for (double hz : { 150.0, 1000.0, 1800.0 })
        checkResponse(hz, 150, 1800, 1000);
    tone->setValueNotifyingHost(1.0f);
    for (double hz : { 600.0, 2250.0, 6000.0 })
        checkResponse(hz, 600, 6000, 2250);
    tone->setValueNotifyingHost(0.5f);
    for (double hz : { 300.0, 1500.0, 3400.0 })
        checkResponse(hz, 300, 3400, 1500);
}

static void checkDegrade()
{
    for (double rate : { 44100.0, 48000.0, 96000.0 })
    {
        pronto::AnalogDegrader line;
        line.prepare(rate);
        const auto clean = line.nextFrame(0);
        if (clean.noise != 0.0 || clean.gain != 1.0)
            throw std::runtime_error("Degrade bypass failed");

        bool dropout = false, crackle = false, flutter = false;
        double previous = 1.0;
        for (int i = 0; i < 10 * static_cast<int>(rate); ++i)
        {
            const auto frame = line.nextFrame(1.0);
            if (!std::isfinite(frame.noise) || !std::isfinite(frame.gain)
                || std::abs(frame.gain - previous) > 0.012)
                throw std::runtime_error("Unstable line or abrupt dropout");
            previous = frame.gain;
            dropout |= frame.gain < 0.1;
            flutter |= frame.gain > 1.05;
            crackle |= std::abs(frame.noise) > 0.02;
        }
        if (!dropout || !flutter || !crackle)
            throw std::runtime_error("Missing line effects");
    }

    ProntoAudioProcessor processor;
    processor.parameters.getParameter("mode")->setValueNotifyingHost(0.0f);
    processor.prepareToPlay(48000, 127);
    juce::AudioBuffer<float> audio(2, 9600);
    juce::MidiBuffer midi;
    for (float amount : { 0.0f, 0.5f, 1.0f, 0.0f })
    {
        processor.parameters.getParameter("degrade")->setValueNotifyingHost(amount);
        audio.clear();
        processor.processBlock(audio, midi);
        for (int i = 0; i < audio.getNumSamples(); ++i)
        {
            const float y = audio.getSample(0, i);
            if (!std::isfinite(y) || std::abs(y - audio.getSample(1, i)) > 1e-6f)
                throw std::runtime_error("Line effects lost stereo alignment");
        }
        const float peak = audio.getMagnitude(4800, 4800);
        if (amount > 0 ? peak < 0.00001f : peak > 0.00001f)
            throw std::runtime_error("Unexpected telephone noise level");
    }
}

static void checkDrive()
{
    ProntoAudioProcessor processor;
    processor.parameters.getParameter("mode")->setValueNotifyingHost(0.0f);
    processor.prepareToPlay(48000, 127);
    juce::AudioBuffer<float> audio(2, 24000);
    juce::MidiBuffer midi;
    const double omega = juce::MathConstants<double>::twoPi * 750.0 / 48000.0;
    double previousDistortion = 0.0;
    for (float drive : { 0.0f, 0.5f, 1.0f })
    {
        processor.parameters.getParameter("drive")->setValueNotifyingHost(drive);
        audio.clear();
        for (int i = 0; i < 24000; ++i)
            audio.setSample(0, i, 0.25f * static_cast<float>(std::sin(omega * i)));
        processor.processBlock(audio, midi);
        double fundamentalX = 0, fundamentalY = 0;
        double energy = 0, mean = 0, real = 0, imaginary = 0;
        for (int i = 0; i < 24000; ++i)
        {
            const double y = audio.getSample(0, i);
            if (!std::isfinite(y) || audio.getSample(1, i) != 0.0f)
                throw std::runtime_error("Drive instability or crosstalk");
            if (i < 14400) continue;
            energy += y * y;
            mean += y;
            fundamentalX += y * std::cos(omega * i);
            fundamentalY += y * std::sin(omega * i);
            real += y * std::cos(2 * omega * i);
            imaginary += y * std::sin(2 * omega * i);
        }
        const double rms = std::sqrt(energy / 9600);
        const double ratio = std::hypot(real, imaginary) * std::sqrt(2.0) / (9600 * rms);
        const double fundamental = std::hypot(fundamentalX, fundamentalY) * std::sqrt(2.0) / 9600;
        const double distortion = std::sqrt(std::max(0.0, rms * rms - fundamental * fundamental)) / fundamental;
        std::cout << "Drive " << drive * 100 << "% RMS " << rms << " H2/RMS " << ratio << " THD+N " << distortion << '\n';
        if (!(ratio > 0.001 && distortion > previousDistortion && rms > 0.1 && rms < 0.3)
            || (drive == 0 && (distortion < 0.025 || distortion > 0.18)) || std::abs(mean / 9600) > 1e-5)
            throw std::runtime_error("Unexpected saturation level, harmonics or DC offset");
        previousDistortion = distortion;
    }
}

static void checkSquelchFX()
{
    for (double rate : { 44100.0, 48000.0, 96000.0 })
    {
        pronto::SquelchFX fx;
        fx.prepare(rate);
        fx.triggerClose();
        int last = 0;
        for (int i = 0; i < rate * 0.55; ++i)
        {
            const double sample = fx.processSample();
            if (!std::isfinite(sample)) throw std::runtime_error("Invalid squelch sample");
            if (std::abs(sample) > 1e-6) last = i;
        }
        if (std::abs(last / rate - 0.240) > 0.012) throw std::runtime_error("Squelch duration");
        fx.triggerOpen();
        fx.reset();
        if (std::abs(fx.processSample()) > 1e-7) throw std::runtime_error("Squelch reset");

        // Subtract matching FX-off renders to isolate the burst from voice and interference.
        for (bool manual : { false, true })
        {
            std::vector<float> reference;
            for (float amount : { 0.0f, 0.5f, 1.0f })
            {
                pronto::WalkieTalkieEngine on, off;
                on.setSquelchEnabled(true);
                for (auto* engine : { &on, &off })
                {
                    engine->setParameters({ 0.5f, 0.0f, amount });
                    engine->prepare({ rate, 256, 1 });
                }
                juce::AudioBuffer<float> a(1, 256), b(1, 256);
                size_t index = 0;
                for (int start = 0; start < rate * 1.2; start += 256)
                {
                    const bool pressed = start < rate * 0.2;
                    on.setPushToTalk(manual, pressed);
                    off.setPushToTalk(manual, pressed);
                    a.clear();
                    if (pressed)
                        for (int i = 0; i < 256; ++i)
                            a.setSample(0, i, static_cast<float>(0.2 * std::sin(
                                juce::MathConstants<double>::twoPi * 900.0 * (start + i) / rate)));
                    b.copyFrom(0, 0, a, 0, 0, 256);
                    on.process(juce::dsp::AudioBlock<float>(a));
                    off.process(juce::dsp::AudioBlock<float>(b));
                    for (int i = 0; i < 256; ++i, ++index)
                    {
                        const float burst = a.getSample(0, i) - b.getSample(0, i);
                        if (amount <= 0.0f) reference.push_back(burst);
                        else if (std::abs(burst - reference[index]) > 1e-6f)
                            throw std::runtime_error("Degrade changed squelch");
                    }
                }
            }
        }
    }
}

static void checkRadioStatic(double rate)
{
    double previous = 0.0;
    for (float tone : { 0.0f, 0.5f, 1.0f })
    {
        pronto::WalkieTalkieEngine radio;
        radio.setParameters({ tone, 0.0f, 0.8f });
        radio.prepare({ rate, 256, 1 });
        juce::AudioBuffer<float> noise(1, 256);
        double total = 0.0, difference = 0.0, last = 0.0;
        for (int block = 0; block < 180; ++block)
        {
            noise.clear();
            radio.process(juce::dsp::AudioBlock<float>(noise));
            for (int i = 0; i < 256; ++i)
            {
                const double sample = noise.getSample(0, i);
                total += sample * sample;
                difference += (sample - last) * (sample - last);
                last = sample;
            }
        }
        // First differences weight high frequencies independently of output gain.
        const double brightness = rate * std::sqrt(difference / total) / juce::MathConstants<double>::twoPi;
        if (!std::isfinite(brightness) || brightness <= previous || brightness > 2200.0)
            throw std::runtime_error("Unexpected Walkie-Talkie static spectrum");
        previous = brightness;
    }
}

static void checkRadio()
{
    for (double rate : { 44100.0, 48000.0, 96000.0 })
    {
        checkRadioStatic(rate);
        pronto::WalkieTalkieEngine engine;
        engine.prepare({ rate, 127, 2 });
        juce::AudioBuffer<float> audio(2, 127);
        auto render = [&](int ms, bool speech, double amplitude = 0.2)
        {
            double peak = 0.0;
            const int length = juce::roundToInt(ms * rate / 1000.0);
            for (int start = 0; start < length; start += 127)
            {
                const int n = std::min(127, length - start);
                audio.clear();
                if (speech)
                    for (int i = 0; i < n; ++i)
                        audio.setSample(0, i, static_cast<float>(amplitude * std::sin(
                            juce::MathConstants<double>::twoPi * 900.0 * (start + i) / rate)));
                engine.process(juce::dsp::AudioBlock<float>(audio).getSubBlock(0, static_cast<size_t>(n)));
                for (int i = 0; i < n; ++i)
                {
                    if (!std::isfinite(audio.getSample(0, i)) || !std::isfinite(audio.getSample(1, i)))
                        throw std::runtime_error("Radio instability");
                    // Right channel has no input, so it isolates the shared radio effects.
                    peak = std::max(peak, std::abs(static_cast<double>(audio.getSample(1, i))));
                }
            }
            return peak;
        };
        if (render(300, true) > 1e-7 || render(2500, false) > 1e-7)
            throw std::runtime_error("Squelch audible while disabled");
        engine.setSquelchEnabled(true);
        for (int profile = 0; profile < 3; ++profile)
        {
            engine.setSensitivity(profile);
            for (double amplitude : { 0.02, 0.05, 0.2 })
            {
                const bool expected = profile == 2 || amplitude > (profile == 1 ? 0.04 : 0.1);
                if ((render(150, true, amplitude) > 0.02) != expected)
                    throw std::runtime_error("Wrong sensitivity threshold");
                render(2500, false);
            }
            const int holdMs = 600 - 200 * profile;
            // A pause inside a sentence must not cause another pair of clicks.
            if (render(200, true) < 0.02 || render(holdMs - 20, false) > 1e-7
                || render(200, true) > 1e-7 || render(holdMs - 10, false) > 1e-7
                || render(450, false) < 0.02
                || render(500, false) > 1e-7)
                throw std::runtime_error("Unexpected radio opening, hold or closing burst");
        }
        engine.setPushToTalk(true, false);
        if (render(150, true) > 1e-7 || audio.getMagnitude(0, 0, 127) < 0.001f)
            throw std::runtime_error("PTT must pass speech without triggering");
        engine.setPushToTalk(true, true);
        if (render(60, false) < 0.02 || render(150, true) > 1e-7)
            throw std::runtime_error("Missing or repeated PTT opening");
        engine.setPushToTalk(true, true);
        if (render(2300, false) > 1e-7) throw std::runtime_error("PTT timed out");
        engine.setPushToTalk(true, false);
        if (render(260, false) < 0.02 || render(250, false) > 1e-7)
            throw std::runtime_error("PTT release burst");
        engine.setPushToTalk(false, false);
        engine.setParameters({ 1, 1, 1 });
        if (render(500, false) < 0.01) throw std::runtime_error("Missing radio interference");
        engine.setParameters({ 0, 0, 0 });
        render(100, false);
        if (render(1500, false) > 1e-7) throw std::runtime_error("Noise retriggered squelch");
    }
}

static void checkWidth()
{
    ProntoAudioProcessor processor, reference;
    auto* width = processor.parameters.getParameter("width");
    if (width->getValue() < 1.0f) throw std::runtime_error("Width default");
    processor.prepareToPlay(48000, 64);
    reference.prepareToPlay(48000, 64);
    juce::MidiBuffer midi;
    juce::AudioBuffer<float> audio(2, 1024), original(2, 1024);
    for (int step = 0; step < 3; ++step)
    {
        if (step == 1) width->setValueNotifyingHost(0.0f);
        if (step == 2) processor.parameters.getParameter("mix")->setValueNotifyingHost(0.0f);
        audio.clear();
        for (int i = 0; i < 1024; ++i)
            audio.setSample(0, i, 0.25f * static_cast<float>(std::sin(i * 0.13)));
        original.makeCopyOf(audio);
        reference.processBlock(original, midi);
        processor.processBlock(audio, midi);
        if (original.getMagnitude(0, 1024) < 0.01f) throw std::runtime_error("Silent radio");
        if (step == 2)
        {
            if (std::abs(audio.getSample(0, 1023) - 0.25 * std::sin(1023 * 0.13)) > 1e-5)
                throw std::runtime_error("Dry signal changed");
            continue;
        }
        for (int i = 0; i < 1024; ++i)
        {
            const float cross = step == 0 ? 0.0f : std::min(1.0f, static_cast<float>(i + 1) / 960) * 0.5f;
            const float left = original.getSample(0, i);
            if (std::abs(audio.getSample(0, i) - (1 - cross) * left) > 1e-4f
                || std::abs(audio.getSample(1, i) - cross * left) > 1e-4f)
                throw std::runtime_error("Incorrect stereo width");
        }
    }
}

static void checkModeFades()
{
    for (double rate : { 44100.0, 48000.0, 96000.0 })
    {
        const int fade = juce::roundToInt(rate * 0.02);
        const int length = 3 * fade;
        ProntoAudioProcessor processor;
        auto* mode = processor.parameters.getParameter("mode");
        mode->setValueNotifyingHost(0.0f);
        processor.prepareToPlay(rate, 127);
        juce::AudioBuffer<float> signal(2, length);
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < length; ++i)
                signal.setSample(c, i, static_cast<float>(0.12 * std::sin(
                    juce::MathConstants<double>::twoPi * (730 + c * 500) * i / rate)));

        // Request the megaphone halfway through the telephone-to-radio fade.
        juce::AudioBuffer<float> first, second;
        first.makeCopyOf(signal);
        second.makeCopyOf(signal);
        pronto::TelephoneEngine phone;
        pronto::WalkieTalkieEngine radio;
        pronto::MegaphoneEngine horn;
        const juce::dsp::ProcessSpec spec { rate, static_cast<juce::uint32>(length), 2 };
        phone.prepare(spec);
        radio.prepare(spec);
        horn.prepare(spec);
        phone.process(juce::dsp::AudioBlock<float>(first).getSubBlock(0, static_cast<size_t>(fade)));
        radio.process(juce::dsp::AudioBlock<float>(second));
        horn.process(juce::dsp::AudioBlock<float>(first).getSubBlock(static_cast<size_t>(fade)));

        juce::MidiBuffer midi;
        const int split = fade / 2;
        for (int start : { 0, split })
        {
            mode->setValueNotifyingHost(start == 0 ? 0.5f : 1.0f);
            const int count = start == 0 ? split : length - split;
            juce::AudioBuffer<float> block(signal.getArrayOfWritePointers(), 2, start, count);
            processor.processBlock(block, midi);
        }
        for (int i = 0; i < length; ++i)
        {
            const float radioGain = i < fade ? static_cast<float>(i + 1) / static_cast<float>(fade)
                : std::max(0.0f, 1.0f - static_cast<float>(i - fade + 1) / static_cast<float>(fade));
            for (int c = 0; c < 2; ++c)
            {
                const float expected = (1.0f - radioGain) * first.getSample(c, i)
                                     + radioGain * second.getSample(c, i);
                if (!(std::abs(signal.getSample(c, i) - expected) < 1e-5f))
                    throw std::runtime_error("Mode fade timing or routing mismatch");
            }
        }
    }
}

static void checkMixAndOutput()
{
    ProntoAudioProcessor processor;
    auto set = [&](const char* id, float value)
    {
        auto* parameter = processor.parameters.getParameter(id);
        parameter->setValueNotifyingHost(parameter->convertTo0to1(value));
    };
    set("mode", 0);
    set("mix", 0);
    processor.prepareToPlay(48000, 64);
    juce::MidiBuffer midi;
    juce::AudioBuffer<float> audio(2, 1024);
    auto render = [&]
    {
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < 1024; ++i)
                audio.setSample(c, i, 0.25f);
        processor.processBlock(audio, midi);
        for (int i = 0; i < 1024; ++i)
            if (std::abs(audio.getSample(0, i) - audio.getSample(1, i)) > 1e-6f)
                throw std::runtime_error("Stereo ramps differ");
    };
    auto expect = [&](int sample, float value)
    {
        if (!(std::abs(audio.getSample(0, sample) - value) < 0.0001f))
            throw std::runtime_error("Unexpected mix or output gain");
    };
    render();
    expect(0, 0.25f);
    expect(1023, 0.25f);
    // The high-pass has settled, so only the dry portion of DC remains.
    set("mix", 50);
    render();
    expect(479, 0.1875f);
    expect(959, 0.125f);
    set("output", -12);
    render();
    expect(479, 0.125f * juce::Decibels::decibelsToGain(-6.0f));
    expect(959, 0.125f * juce::Decibels::decibelsToGain(-12.0f));
    for (float mode : { 1.0f, 2.0f })
    {
        set("mode", mode);
        render();
        expect(1023, 0.125f * juce::Decibels::decibelsToGain(-12.0f));
    }
}

static void checkHorn(double rate)
{
    pronto::HornSimulator horn;
    horn.prepare(rate);
    std::array<pronto::BellFilter, 4> bands;
    for (auto& band : bands) band.prepare(rate);
    bands[0].setParameters(850, 2.0, 3.0);
    bands[1].setParameters(1400, 2.5, -3.0);
    bands[2].setParameters(2200, 1.8, 7.0);
    bands[3].setParameters(3600, 3.0, 4.0);

    // Check an impulse against the direct signal and three delayed copies.
    std::vector<double> direct;
    for (int n = 0; n < rate * 0.02; ++n)
    {
        const double input = n == 0 ? 1.0 : 0.0;
        double sample = input;
        for (auto& band : bands) sample = band.processSample(sample);
        direct.push_back(sample);
        auto delayed = [&](double seconds)
        {
            const int index = n - juce::roundToInt(rate * seconds);
            return index < 0 ? 0.0 : direct[static_cast<size_t>(index)];
        };
        const double expected = sample + 0.18 * delayed(0.0007) + 0.12 * delayed(0.0017)
                                       + 0.06 * delayed(0.0032);
        if (std::abs(horn.processSample(input) - expected) > 1e-9)
            throw std::runtime_error("Horn reflection mismatch");
    }
}

static void checkSpeakerWear(double rate)
{
    for (float amount : { 0.5f, 1.0f })
    {
        pronto::MegaphoneEngine engine;
        engine.setParameters({ 0.5f, 0.35f, amount });
        engine.prepare({ rate, 127, 2 });
        juce::AudioBuffer<float> audio(2, 127);
        auto window = [&](bool active)
        {
            double energy = 0.0;
            const int length = juce::roundToInt(rate * 0.01);
            for (int start = 0; start < length; start += 127)
            {
                const int n = std::min(127, length - start);
                audio.clear();
                if (active)
                    for (int i = 0; i < n; ++i)
                    {
                        const float x = static_cast<float>(0.6 * std::sin(
                            juce::MathConstants<double>::twoPi * 1200.0 * (start + i) / rate));
                        audio.setSample(0, i, x);
                        audio.setSample(1, i, x);
                    }
                engine.process(juce::dsp::AudioBlock<float>(audio).getSubBlock(0, static_cast<size_t>(n)));
                for (int i = 0; i < n; ++i)
                {
                    const double y = audio.getSample(0, i);
                    if (!std::isfinite(y) || std::abs(y - audio.getSample(1, i)) > 1e-6)
                        throw std::runtime_error("Speaker wear stereo mismatch");
                    energy += y * y;
                }
            }
            return std::sqrt(energy / length);
        };
        for (int i = 0; i < 80; ++i)
        {
            const double level = window(true);
            if (level < 0.005 || level > 0.6)
                throw std::runtime_error("Speaker dropout or excessive level");
        }
        // The extra resonator rings briefly at maximum wear, then decays in silence.
        window(false);
        const double tail = window(false);
        if (amount > 0.9f && tail < 0.001)
            throw std::runtime_error("Missing acoustic feedback");
        if (tail > 0.033) throw std::runtime_error("Excessive feedback");
        for (int i = 0; i < 98; ++i) window(false);
        if (window(false) > 1e-7) throw std::runtime_error("Feedback did not decay");
        for (int i = 0; i < 30; ++i) window(true);
        engine.reset();
        if (window(false) > 1e-8) throw std::runtime_error("Speaker reset failed");
    }
}

static void checkMegaphone()
{
    for (double rate : { 44100.0, 48000.0, 96000.0 })
    {
        checkHorn(rate);
        checkSpeakerWear(rate);
        pronto::MegaphoneEngine engine;
        engine.prepare({ rate, 127, 2 });
        juce::AudioBuffer<float> audio(2, 127);
        auto measure = [&](float tone, float drive, float wear, double frequency)
        {
            engine.setParameters({ tone, drive, wear });
            double energy = 0.0;
            for (int b = 0; b < 400; ++b)
            {
                audio.clear();
                for (int i = 0; i < 127; ++i)
                    audio.setSample(0, i, static_cast<float>(0.4 * std::sin(
                        juce::MathConstants<double>::twoPi * frequency * (127 * b + i) / rate)));
                engine.process(juce::dsp::AudioBlock<float>(audio));
                for (int i = 0; i < 127; ++i)
                {
                    const double y = audio.getSample(0, i);
                    if (!std::isfinite(y) || std::abs(y) > 2.0 || audio.getSample(1, i) != 0.0f)
                        throw std::runtime_error("Megaphone instability or crosstalk");
                    if (b >= 300) energy += y * y;
                }
            }
            return std::sqrt(energy / 12700.0);
        };
        // Measure the second harmonic of a 870 Hz sine at the rattle frequency.
        auto distortion = [&](double amplitude)
        {
            engine.reset();
            const int size = juce::roundToInt(rate / 10.0);
            double fundamental = 0.0, quadrature = 0.0, second = 0.0, secondQ = 0.0;
            const double omega = juce::MathConstants<double>::twoPi * 870.0 / rate;
            for (int start = 0; start < 3 * size; start += 127)
            {
                const int n = std::min(127, 3 * size - start);
                audio.clear();
                for (int i = 0; i < n; ++i)
                    audio.setSample(0, i, static_cast<float>(amplitude * std::sin(omega * (start + i))));
                engine.process(juce::dsp::AudioBlock<float>(audio).getSubBlock(0, static_cast<size_t>(n)));
                for (int i = 0; i < n; ++i)
                {
                    if (start + i < 2 * size) continue;
                    const double phase = omega * (start + i);
                    const double y = audio.getSample(0, i);
                    fundamental += y * std::cos(phase);
                    quadrature += y * std::sin(phase);
                    second += y * std::cos(2 * phase);
                    secondQ += y * std::sin(2 * phase);
                }
            }
            return std::hypot(second, secondQ) / std::hypot(fundamental, quadrature);
        };
        const double quiet = distortion(0.005);
        const double loud = distortion(0.3);
        std::cout << "Megaphone H2 " << rate << " quiet " << quiet << " loud " << loud << std::endl;
        if (!(loud > quiet * 10.0 && quiet > 0.0))
            throw std::runtime_error("Missing level-dependent speaker distortion");
        const double centre = measure(0.5f, 0, 0, 2200);
        const double driven = measure(0.5f, 1, 0, 2200);
        const double worn = measure(0.5f, 1, 1, 2200);
        const double dark = measure(0, 0, 0, 3300);
        const double bright = measure(1, 0, 0, 3300);
        std::cout << "Megaphone RMS " << rate << " clean " << centre << " driven " << driven
                  << " worn " << worn << " dark " << dark << " bright " << bright << std::endl;
        if (!(centre > 0.05 && std::abs(centre - driven) > 0.001 && std::abs(worn - driven) > 0.001
              && bright > dark * 1.5))
            throw std::runtime_error("Megaphone controls failed");
        engine.reset();
        audio.clear();
        engine.process(juce::dsp::AudioBlock<float>(audio));
        if (audio.getMagnitude(0, 127) > 1e-8f) throw std::runtime_error("Megaphone reset");
    }
}

static void checkHostPrograms()
{
    struct Listener final : juce::AudioProcessorListener
    {
        void audioProcessorParameterChanged(juce::AudioProcessor*, int, float) override {}
        void audioProcessorChanged(juce::AudioProcessor*, const ChangeDetails& details) override
        {
            if (details.programChanged) ++changes;
        }
        void audioProcessorParameterChangeGestureBegin(juce::AudioProcessor*, int) override { ++gestures; }
        int changes = 0, gestures = 0;
    } listener;
    ProntoAudioProcessor p;
    p.addListener(&listener);
    if (p.getNumPrograms() != 13 || p.getCurrentProgram() != 0)
        throw std::runtime_error("Host program count or initial selection");
    for (int i = 0; i < p.getNumPrograms(); ++i)
    {
        p.setCurrentProgram(i);
        if (p.getCurrentProgram() != i || p.getProgramName(i) != p.presets.displayName()
            || p.getProgramName(i).isEmpty())
            throw std::runtime_error("Host program mismatch");
    }
    if (listener.changes != 0 || listener.gestures != 0)
        throw std::runtime_error("Host recall generated a UI gesture or program notification");
    p.setCurrentProgram(-1);
    p.setCurrentProgram(13);
    if (p.getCurrentProgram() != 12 || p.getProgramName(-1).isNotEmpty() || p.getProgramName(13).isNotEmpty())
        throw std::runtime_error("Invalid program index");
    p.presets.step(1);
    if (p.getCurrentProgram() != 0 || listener.changes != 1 || listener.gestures == 0)
        throw std::runtime_error("Editor program change not sent to host");
    p.removeListener(&listener);

    p.setCurrentProgram(5);
    p.parameters.getParameter("tone")->setValueNotifyingHost(0.17f);
    juce::MemoryBlock data;
    p.getStateInformation(data);
    ProntoAudioProcessor restored;
    restored.setStateInformation(data.getData(), static_cast<int>(data.getSize()));
    if (restored.getCurrentProgram() != 5 || restored.presets.displayName() != "Police Radio *"
        || std::abs(restored.parameters.getParameter("tone")->getValue() - 0.17f) > 0.001f)
        throw std::runtime_error("Edited program was lost during restore");
    restored.setCurrentProgram(5);
    if (restored.presets.displayName() != "Police Radio")
        throw std::runtime_error("Factory reload failed");
}

static void checkPresets(const juce::String& outputFolder)
{
    ProntoAudioProcessor p;
    auto& bank = p.presets;
    auto* mix = p.parameters.getParameter("mix");
    auto* gain = p.parameters.getParameter("output");
    mix->setValueNotifyingHost(0.35f);
    gain->setValueNotifyingHost(0.75f);
    const auto output = gain->getValue();
    if (bank.displayName() != "Init") throw std::runtime_error("Preset default");
    for (int i = 0; i < bank.count(); ++i)
    {
        bank.load(i);
        if (bank.displayName() != bank.name(i) || std::abs(mix->getValue() - 0.35f) > 0.001f
            || std::abs(gain->getValue() - output) > 0.001f || p.parameters.getParameter("ptt")->getValue() > 0.5f)
            throw std::runtime_error("Factory preset recall");
    }
    bank.step(1);
    if (bank.current() != 0) throw std::runtime_error("Next preset wrap");
    bank.step(-1);
    if (bank.current() != bank.count() - 1) throw std::runtime_error("Previous preset wrap");
    bank.load(0);
    std::unique_ptr<juce::AudioProcessorEditor> editor(p.createEditor());
    editor->setVisible(true);
    auto* next = dynamic_cast<juce::Button*>(editor->findChildWithID("preset2"));
    if (!next) throw std::runtime_error("Missing preset selector");
    next->onClick();
    if (bank.displayName() != "Old Rotary") throw std::runtime_error("Preset button");
    for (int width : { 768, 960, 1536 })
    {
        editor->setSize(width, width * 2 / 3);
        for (auto id : { "preset0", "preset1", "preset2" })
        {
            auto* control = editor->findChildWithID(id);
            if (!control || editor->getComponentAt(control->getBounds().getCentre()) != control)
                throw std::runtime_error("Preset hit target");
        }
        if (width == 960 && outputFolder.isNotEmpty())
        {
            auto file = juce::File(outputFolder).getChildFile("Old-Rotary.png");
            file.deleteFile();
            juce::FileOutputStream stream(file);
            if (!stream.openedOk() || !juce::PNGImageFormat().writeImageToStream(
                    editor->createComponentSnapshot(editor->getLocalBounds()), stream))
                throw std::runtime_error("Preset snapshot");
        }
    }
    p.parameters.getParameter("tone")->setValueNotifyingHost(0.9f);
    if (bank.displayName() != "Old Rotary *") throw std::runtime_error("Preset edit marker");
    juce::TemporaryFile temp(".pronto");
    const auto file = temp.getFile();
    if (!bank.saveFile(file)) throw std::runtime_error("Save user preset");
    bank.load(3);
    if (!bank.loadFile(file) || bank.displayName() != file.getFileNameWithoutExtension()
        || std::abs(p.parameters.getParameter("tone")->getValue() - 0.9f) > 0.001f)
        throw std::runtime_error("Load user preset");
    juce::MemoryBlock data;
    p.getStateInformation(data);
    ProntoAudioProcessor copy;
    copy.setStateInformation(data.getData(), static_cast<int>(data.getSize()));
    if (copy.getCurrentProgram() != 0 || copy.presets.current() != -1 || copy.presets.displayName() != bank.displayName()) throw std::runtime_error("Preset state recall");
    file.replaceWithText("<ProntoPreset version='1' mode='2'/>");
    if (bank.loadFile(file) || bank.displayName() != copy.presets.displayName())
        throw std::runtime_error("Invalid preset accepted");
}

int main(int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    try
    {
        checkHostPrograms();
        checkPresets(argc > 1 ? argv[1] : "");
        checkMegaphone();
        checkSwitchState();
        checkTelephoneTone();
        checkDegrade();
        checkDrive();
        checkSquelchFX();
        checkRadio();
        checkWidth();
        checkModeFades();
        checkMixAndOutput();
        compareCustomFilters();
        checkTelephoneFilters();
        ProntoAudioProcessor processor;
        const std::array<const char*, 10> ids { "tone", "drive", "degrade", "mix", "output", "mode", "squelch", "width", "sensitivity", "manualPTT" };
        for (size_t i = 0; i < ids.size(); ++i)
            processor.parameters.getParameter(ids[i])->setValueNotifyingHost(i == 7 ? 0.37f : i >= 5 ? 1.0f : static_cast<float>(i + 1) / 8.0f);
        juce::MemoryBlock state;
        processor.parameters.getParameter("ptt")->setValueNotifyingHost(1.0f);
        processor.getStateInformation(state);
        ProntoAudioProcessor restored;
        restored.setStateInformation(state.getData(), static_cast<int>(state.getSize()));
        if (restored.parameters.getRawParameterValue("ptt")->load() > 0.5f)
            throw std::runtime_error("Preset restored a held radio");
        restored.parameters.getParameter("manualPTT")->setValueNotifyingHost(0.0f);
        restored.setStateInformation(state.getData(), static_cast<int>(state.getSize()));
        for (const auto* id : ids)
            if (std::abs(processor.parameters.getParameter(id)->getValue()
                         - restored.parameters.getParameter(id)->getValue()) > 0.0001f)
                {
                std::cerr << id << ": " << processor.parameters.getParameter(id)->getValue() << " -> " << restored.parameters.getParameter(id)->getValue() << "\n";
                throw std::runtime_error("Parameter state round-trip failed");
            }
        auto legacy = processor.parameters.copyState();
        for (const auto* key : { "manualPTT", "ptt" })
            legacy.removeChild(legacy.getChildWithProperty("id", key), nullptr);
        juce::MemoryBlock oldState;
        juce::AudioProcessor::copyXmlToBinary(*legacy.createXml(), oldState);
        restored.setStateInformation(oldState.getData(), static_cast<int>(oldState.getSize()));
        if (restored.parameters.getRawParameterValue("manualPTT")->load() > 0.5f
            || restored.parameters.getRawParameterValue("sensitivity")->load() < 1.9f)
            throw std::runtime_error("Old HI preset changed");
        restored.parameters.getParameter("width")->setValueNotifyingHost(1.0f);
        restored.parameters.getParameter("sensitivity")->setValueNotifyingHost(0.5f);
        for (int mode = 0; mode < 3; ++mode)
        {
            restored.parameters.getParameter("mode")->setValueNotifyingHost(static_cast<float>(mode) / 2.0f);
            std::unique_ptr<juce::AudioProcessorEditor> editor(restored.createEditor());
            editor->setVisible(true);
            int controls = 0;
            for (auto* child : editor->getChildren())
            {
                const auto name = child->getName();
                if (name != "LO" && name != "MID" && name != "HI" && name != "PTT") continue;
                ++controls;
                if (child->isVisible() != (mode == 1))
                    throw std::runtime_error("Sensitivity visibility");
                if (mode != 1) continue;
                auto* button = dynamic_cast<juce::TextButton*>(child);
                if (!button || button->getToggleState() != (name == "MID"))
                    throw std::runtime_error("Sensitivity selection: " + name.toStdString());
                const auto tip = name == "LO" ? "low" : name == "MID" ? "mid" : name == "HI" ? "high" : "Press to play";
                if (button->getTooltip() != juce::String("Squelch Sensitivity: ") + tip)
                    throw std::runtime_error("Unexpected sensitivity tooltip");
                auto* fx = restored.parameters.getParameter("squelch");
                fx->setValueNotifyingHost(0.0f);
                if (child->isEnabled()) throw std::runtime_error("Sensitivity enabled with FX off");
                fx->setValueNotifyingHost(1.0f);
                if (!child->isEnabled()) throw std::runtime_error("Sensitivity disabled with FX on");
                button->onClick();
                auto* manual = restored.parameters.getParameter("manualPTT");
                if ((manual->getValue() > 0.5f) != (name == "PTT"))
                    throw std::runtime_error("Manual mode selection");
                if (name == "PTT")
                {
                    manual->setValueNotifyingHost(0.0f);
                    continue;
                }
                const float expected = name == "LO" ? 0.0f : name == "MID" ? 0.5f : 1.0f;
                auto* choice = restored.parameters.getParameter("sensitivity");
                if (std::abs(choice->getValue() - expected) > 0.001f)
                    throw std::runtime_error("Sensitivity click");
                choice->setValueNotifyingHost(0.5f);
            }
            if (controls != 4) throw std::runtime_error("Missing sensitivity buttons");
            for (int width : { 768, 960, 1536 })
            {
                editor->setSize(width, width * 2 / 3);
                auto* pad = editor->findChildWithID("radioPad");
                if (!pad || pad->isVisible()) throw std::runtime_error("Unexpected PTT hit target");
                auto* manual = restored.parameters.getParameter("manualPTT");
                auto* ptt = restored.parameters.getParameter("ptt");
                manual->setValueNotifyingHost(1.0f);
                if (pad->isVisible() != (mode == 1)) throw std::runtime_error("PTT visibility");
                if (mode == 1)
                {
                    if (editor->getComponentAt(pad->getBounds().getCentre()) != pad)
                        throw std::runtime_error("Radio not clickable");
                    auto preview = [&](const char* filename)
                    {
                        if (argc < 2 || width != 960) return;
                        auto file = juce::File(argv[1]).getChildFile(filename);
                        file.deleteFile();
                        juce::FileOutputStream stream(file);
                        if (!stream.openedOk() || !juce::PNGImageFormat().writeImageToStream(
                                editor->createComponentSnapshot(editor->getLocalBounds()), stream))
                            throw std::runtime_error("PTT preview failed");
                    };
                    preview("ptt.png");
                    const juce::MouseEvent press(juce::Desktop::getInstance().getMainMouseSource(),
                        { 5, 5 }, juce::ModifierKeys::leftButtonModifier, 1, 0, 0, 0, 0,
                        pad, pad, {}, { 5, 5 }, {}, 1, false);
                    pad->mouseDown(press);
                    if (ptt->getValue() < 0.5f) throw std::runtime_error("PTT press failed");
                    preview("transmit.png");
                    pad->mouseUp(press.withNewPosition(juce::Point<int> { -50, -50 }));
                    if (ptt->getValue() > 0.5f) throw std::runtime_error("PTT release failed");
                    pad->mouseDown(press);
                    manual->setValueNotifyingHost(0.0f);
                    if (ptt->getValue() > 0.5f) throw std::runtime_error("Stuck PTT");
                }
                manual->setValueNotifyingHost(0.0f);
                const auto snapshot = editor->createComponentSnapshot(editor->getLocalBounds());
                if (!snapshot.isValid()) throw std::runtime_error("Editor snapshot failed");
                if (argc > 1 && width == 960)
                {
                    auto file = juce::File(argv[1]).getChildFile("mode-" + juce::String(mode) + ".png");
                    file.deleteFile();
                    juce::FileOutputStream output(file);
                    if (!output.openedOk() || !juce::PNGImageFormat().writeImageToStream(snapshot, output))
                        throw std::runtime_error("Preview write failed");
                }
                auto* info = dynamic_cast<juce::Button*>(editor->findChildWithID("info"));
                auto* popup = dynamic_cast<juce::Button*>(editor->findChildWithID("about"));
                if (!info || !popup || popup->isVisible() || editor->getComponentAt(info->getBounds().getCentre()) != info)
                    throw std::runtime_error("Info button unavailable");
                info->onClick();
                if (!popup->isVisible() || popup->getBounds() != editor->getLocalBounds())
                    throw std::runtime_error("Info popup failed to open");
                if (argc > 1 && width == 960 && mode == 1)
                {
                    auto file = juce::File(argv[1]).getChildFile("about.png");
                    file.deleteFile();
                    juce::FileOutputStream output(file);
                    if (!output.openedOk() || !juce::PNGImageFormat().writeImageToStream(
                            editor->createComponentSnapshot(editor->getLocalBounds()), output))
                        throw std::runtime_error("Info preview write failed");
                }
                if (width == 960) static_cast<juce::Component*>(popup)->keyPressed(juce::KeyPress(juce::KeyPress::escapeKey));
                else popup->onClick();
                if (popup->isVisible()) throw std::runtime_error("Info popup failed to close");
            }
        }
        juce::AudioBuffer<float> audio(2, 64);
        for (int c = 0; c < 2; ++c)
            for (int s = 0; s < 64; ++s) audio.setSample(c, s, 0.25f);
        juce::MidiBuffer midi;
        for (const auto* id : { "tone", "degrade", "mix", "output" })
        {
            auto* parameter = restored.parameters.getParameter(id);
            parameter->setValueNotifyingHost(parameter->getDefaultValue());
        }
        restored.parameters.getParameter("mode")->setValueNotifyingHost(0.5f);
        restored.prepareToPlay(48000, 64);
        restored.processBlock(audio, midi);
        if (audio.getMagnitude(1, 0, 64) < 0.001f) throw std::runtime_error("Radio routing failed");
        restored.parameters.getParameter("mode")->setValueNotifyingHost(0.0f);
        audio.setSize(2, 8192);
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < audio.getNumSamples(); ++i) audio.setSample(c, i, 0.25f);
        restored.processBlock(audio, midi);
        if (std::abs(audio.getSample(0, 8191)) > 0.0001f)
            throw std::runtime_error("Telephone routing did not reject DC in oversized host block");
        ProntoAudioProcessor automated;
        automated.parameters.getParameter("manualPTT")->setValueNotifyingHost(1.0f);
        automated.parameters.getParameter("squelch")->setValueNotifyingHost(1.0f);
        automated.prepareToPlay(48000, 256);
        for (int step = 0; step < 3; ++step)
        {
            automated.parameters.getParameter("ptt")->setValueNotifyingHost(step == 1 ? 1.0f : 0.0f);
            audio.clear();
            automated.processBlock(audio, midi);
            if ((audio.getMagnitude(0, 0, 8192) > 0.01f) != (step != 0))
                throw std::runtime_error("PTT host routing");
        }
        std::cout << "PASS: telephone response, stereo isolation, reset and routing; manual PTT, radio gestures and state verified; three modes rendered at three sizes; radio squelch, width and dry mix verified.\n";
        return 0;
    }
    catch (const std::exception& error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
