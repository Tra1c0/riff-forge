#pragma once

#include <cmath>

namespace riffapp
{
// Second-order IIR section, coefficients after R. Bristow-Johnson, "Audio EQ
// Cookbook" (W3C Note, https://www.w3.org/TR/audio-eq-cookbook/), DEF.
// Direct form 1, mono, one sample at a time, no allocation.
class Biquad
{
public:
    enum class Type { LowPass, HighPass, BandPass };

    void set (Type type, double sampleRate, double hz, double q)
    {
        constexpr double pi = 3.14159265358979323846;
        const double w0 = 2.0 * pi * hz / sampleRate;
        const double cw = std::cos (w0);
        const double alpha = std::sin (w0) / (2.0 * q);
        double b0 = 0.0, b1 = 0.0, b2 = 0.0;
        switch (type)
        {
            case Type::LowPass:  b0 = (1.0 - cw) / 2.0; b1 = 1.0 - cw;    b2 = b0; break;
            case Type::HighPass: b0 = (1.0 + cw) / 2.0; b1 = -(1.0 + cw); b2 = b0; break;
            case Type::BandPass: b0 = alpha;            b1 = 0.0;         b2 = -alpha; break; // 0 dB peak
        }
        const double a0 = 1.0 + alpha;
        b0_ = float (b0 / a0);
        b1_ = float (b1 / a0);
        b2_ = float (b2 / a0);
        a1_ = float (-2.0 * cw / a0);
        a2_ = float ((1.0 - alpha) / a0);
    }

    void reset() { x1_ = x2_ = y1_ = y2_ = 0.0f; }

    float process (float x)
    {
        const float y = b0_ * x + b1_ * x1_ + b2_ * x2_ - a1_ * y1_ - a2_ * y2_;
        x2_ = x1_;
        x1_ = x;
        y2_ = y1_;
        y1_ = y;
        return y;
    }

private:
    float b0_ = 1.0f, b1_ = 0.0f, b2_ = 0.0f, a1_ = 0.0f, a2_ = 0.0f;
    float x1_ = 0.0f, x2_ = 0.0f, y1_ = 0.0f, y2_ = 0.0f;
};
} // namespace riffapp
