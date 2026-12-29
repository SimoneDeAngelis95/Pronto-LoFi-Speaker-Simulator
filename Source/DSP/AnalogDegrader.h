#pragma once
#include <random>

namespace pronto
{
class AnalogDegrader
{
public:
    // Generate one shared line condition per stereo frame.
    struct Frame
    {
        double gain = 1.0;
        double noise = 0.0;
    };

    void prepare(double sampleRate) noexcept;
    void reset() noexcept;
    Frame nextFrame(double amount) noexcept;

private:
    double randomUnit() noexcept;
    double flutterGain(double depth) noexcept;
    double dropoutGain(double depth) noexcept;
    double crackleSample(double depth) noexcept;

    std::minstd_rand random { 123457 };
    double rate = 44100.0;
    double flutterStep = 0.0, flutter = 0.0, target = 0.0;
    double crackle = 0.0, decay = 0.0;
    int bounceRemaining = 0;
    int flutterRemaining = 0;
    int dropLength = 0, dropRemaining = 0, fadeLength = 1;
};
}
