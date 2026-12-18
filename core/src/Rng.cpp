#include "riffcore/Rng.h"

namespace riff
{
Rng::Rng (std::uint64_t seed, std::uint64_t stream) noexcept : state_ (0), inc_ ((stream << 1u) | 1u)
{
    next();
    state_ += seed;
    next();
}

std::uint32_t Rng::next() noexcept
{
    const std::uint64_t old = state_;
    state_ = old * 6364136223846793005ULL + inc_;
    const auto xorshifted = static_cast<std::uint32_t> (((old >> 18u) ^ old) >> 27u);
    const auto rot = static_cast<std::uint32_t> (old >> 59u);
    return (xorshifted >> rot) | (xorshifted << ((0u - rot) & 31u));
}

std::uint32_t Rng::below (std::uint32_t bound) noexcept
{
    const std::uint32_t threshold = (0u - bound) % bound;
    for (;;)
    {
        const auto r = next();
        if (r >= threshold)
            return r % bound;
    }
}

int Rng::range (int lo, int hi) noexcept
{
    return lo + static_cast<int> (below (static_cast<std::uint32_t> (hi - lo) + 1u));
}

bool Rng::chance (int permille) noexcept
{
    return static_cast<int> (below (1000)) < permille;
}

std::size_t Rng::pick (std::span<const int> weights) noexcept
{
    std::uint64_t sum = 0;
    for (const int w : weights)
        if (w > 0)
            sum += static_cast<std::uint64_t> (w);
    if (sum == 0)
        return 0;

    const std::uint64_t r = below (static_cast<std::uint32_t> (sum));
    std::uint64_t running = 0;
    for (std::size_t i = 0; i < weights.size(); ++i)
    {
        if (weights[i] > 0)
            running += static_cast<std::uint64_t> (weights[i]);
        if (running > r)
            return i;
    }
    return 0;
}

Rng substream (std::uint64_t seed, Stage stage, std::uint32_t index) noexcept
{
    return Rng (seed, (static_cast<std::uint64_t> (stage) << 32) | index);
}
}
