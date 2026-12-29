#pragma once

namespace pronto
{
class Saturator
{
public:
    enum class Mode { SoftClip, HardClip, Asymmetric };

    void prepare(double sampleRate, Mode mode) noexcept;
    void reset() noexcept;
    void setDrive(double normalizedDrive) noexcept;
    double processSample(double input) noexcept;

private:
    Mode mode = Mode::Asymmetric;
    double hardness = 0.25;
    double compensation = 4.0;
    double dcRate = 0.0;
    double dc = 0.0;
};
}
