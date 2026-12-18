#pragma once

#include <cmath>
#include <cstddef>
#include <span>

namespace audiotest
{
// Root mean square of a block; 0 for an empty block.
inline double rms (std::span<const float> x)
{
    if (x.empty())
        return 0.0;
    double sum = 0.0;
    for (const float v : x)
        sum += double (v) * double (v);
    return std::sqrt (sum / double (x.size()));
}

inline bool allFinite (std::span<const float> x)
{
    for (const float v : x)
        if (! std::isfinite (v))
            return false;
    return true;
}

// Normalised autocorrelation searched only within +-6 % of the expected
// frequency, refined with a parabola through the peak and its neighbours.
// Returns 0 if no usable peak exists.
inline double estimateFrequency (std::span<const float> x, double sampleRate, double expectedHz)
{
    if (x.empty() || sampleRate <= 0.0 || expectedHz <= 0.0)
        return 0.0;

    const auto minLag = (std::ptrdiff_t) std::floor (sampleRate / (expectedHz * 1.06)) - 1;
    const auto maxLag = (std::ptrdiff_t) std::ceil (sampleRate / (expectedHz * 0.94)) + 1;
    const auto n = (std::ptrdiff_t) x.size();
    if (minLag < 1 || maxLag >= n / 2)
        return 0.0;

    auto corr = [&] (std::ptrdiff_t lag)
    {
        double xy = 0.0, xx = 0.0, yy = 0.0;
        for (std::ptrdiff_t i = 0; i + lag < n; ++i)
        {
            const double a = x[(std::size_t) i];
            const double b = x[(std::size_t) (i + lag)];
            xy += a * b;
            xx += a * a;
            yy += b * b;
        }
        const double d = std::sqrt (xx * yy);
        return d > 0.0 ? xy / d : 0.0;
    };

    std::ptrdiff_t best = -1;
    double bestValue = -2.0;
    double prev = 0.0, cur = 0.0, bestPrev = 0.0, bestNext = 0.0;
    for (std::ptrdiff_t lag = minLag; lag <= maxLag; ++lag)
    {
        prev = cur;
        cur = corr (lag);
        if (lag - 1 == best)
            bestNext = cur;
        if (lag > minLag && lag < maxLag && cur > bestValue)
        {
            bestValue = cur;
            best = lag;
            bestPrev = prev;
        }
    }
    if (best < 0)
        return 0.0;

    const double denom = bestPrev - 2.0 * bestValue + bestNext;
    const double shift = denom != 0.0 ? 0.5 * (bestPrev - bestNext) / denom : 0.0;
    const double period = double (best) + shift;
    return period > 0.0 ? sampleRate / period : 0.0;
}
} // namespace audiotest
