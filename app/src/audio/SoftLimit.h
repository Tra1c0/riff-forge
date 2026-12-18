#pragma once

#include <cmath>

namespace riffapp
{
// Linear up to 0.9, then a tanh knee that never exceeds 1 (PRAXIS).
inline float softLimit (float x)
{
    const float a = std::abs (x);
    if (a <= 0.9f)
        return x;
    const float y = 0.9f + 0.1f * std::tanh ((a - 0.9f) / 0.1f);
    return std::copysign (y, x);
}
} // namespace riffapp
