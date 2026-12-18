#pragma once

#include <cstddef>
#include <cstdint>
#include <span>

namespace riff
{
/** Independent random streams, one per generator stage. */
enum class Stage : std::uint32_t { Form = 1, RiffType, RhythmCell, RhythmSteer, RhythmOps, Polymeter,
                                   PitchCell, PitchAssign, PitchOps, Technique, Coupling, Humanize, Synth };

/** PCG32 XSH-RR (DEF, after pcg_basic.c by M. O'Neill). Platform independent. */
class Rng
{
public:
    Rng (std::uint64_t seed, std::uint64_t stream) noexcept;

    std::uint32_t next() noexcept;
    /** Uniform in [0, bound), bound > 0. */
    std::uint32_t below (std::uint32_t bound) noexcept;
    /** Uniform in [lo, hi], lo <= hi. */
    int range (int lo, int hi) noexcept;
    /** <=0 never, >=1000 always. */
    bool chance (int permille) noexcept;
    /** Weighted index. Negative counts as 0; all zero -> 0. Sum must be < 2^32. */
    std::size_t pick (std::span<const int> weights) noexcept;

private:
    std::uint64_t state_ = 0;
    std::uint64_t inc_ = 1;
};

Rng substream (std::uint64_t seed, Stage stage, std::uint32_t index = 0) noexcept;
}
