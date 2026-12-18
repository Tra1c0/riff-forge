#pragma once

// TEMPORARY placeholders for riffcore types that phase 1 (P1.1 Rng.h, P1.3 Model.h)
// will provide. Phase 6 audio was built before those exist. When merging with
// phase 1, delete this file and include <riffcore/Rng.h> and <riffcore/Model.h>
// instead. The definitions follow the phase 1 plan word for word so the audio
// output does not change after the swap.

#include <cstdint>

namespace riff
{
enum class Stage : std::uint32_t { Form = 1, RiffType, RhythmCell, RhythmSteer, RhythmOps, Polymeter,
                                   PitchCell, PitchAssign, PitchOps, Technique, Coupling, Humanize, Synth };

enum class DrumVoice : std::uint8_t { Kick, Snare, HatClosed, Crash };

// PCG32 XSH-RR after pcg_basic.c (DEF). Only next() is needed by the audio code.
class Rng
{
public:
    Rng (std::uint64_t seed, std::uint64_t stream) noexcept : state_ (0), inc_ ((stream << 1u) | 1u)
    {
        next();
        state_ += seed;
        next();
    }

    std::uint32_t next() noexcept
    {
        const std::uint64_t old = state_;
        state_ = old * 6364136223846793005ULL + inc_;
        const auto xorshifted = static_cast<std::uint32_t> (((old >> 18u) ^ old) >> 27u);
        const auto rot = static_cast<std::uint32_t> (old >> 59u);
        return (xorshifted >> rot) | (xorshifted << ((0u - rot) & 31u));
    }

private:
    std::uint64_t state_;
    std::uint64_t inc_;
};
} // namespace riff
