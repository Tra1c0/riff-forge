#pragma once

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace riff
{
using Tick = std::int32_t;
/** Ticks per quarter note (PRAXIS: 6720 = 2^6 * 3 * 5 * 7, so 32nd notes, triplets, quintuplets and septuplets
    down to the 32nd stay whole ticks). Engine 1 used 960; project files of version 1 are scaled by kLegacyTickFactor. */
inline constexpr Tick kPpq = 6720;
inline constexpr Tick kLegacyPpq = 960;
inline constexpr Tick kLegacyTickFactor = kPpq / kLegacyPpq;
static_assert (kPpq % kLegacyPpq == 0);

// Note values in ticks.
inline constexpr Tick kWhole = 4 * kPpq;
inline constexpr Tick kHalf = 2 * kPpq;
inline constexpr Tick kQuarter = kPpq;
inline constexpr Tick kEighth = kPpq / 2;
inline constexpr Tick kEighthTriplet = kPpq / 3;
inline constexpr Tick kSixteenth = kPpq / 4;
inline constexpr Tick kSixteenthTriplet = kPpq / 6;
inline constexpr Tick k32nd = kPpq / 8;

struct TimeSig
{
    int num = 4;
    int den = 4;
    Tick beatTicks() const;
    Tick barTicks() const;
    bool operator== (const TimeSig&) const = default;
};

/** Bar-signature check: den in {2,4,8,16}, num 1..32. */
bool isValidTimeSig (const TimeSig&);

/** grouping is in beats; sum == sig.num. */
struct Meter
{
    TimeSig sig;
    std::vector<int> grouping;
};

/** Empty or invalid grouping falls back to the default grouping. */
Meter makeMeter (TimeSig sig, std::span<const int> grouping = {});

/** "4", "8d" (dotted), "16t" (triplet), "#600" (raw ticks). */
std::optional<Tick> parseDuration (std::string_view token);
/** Token for the tick count, or the "#" form if there is no token. */
std::string durationToken (Tick ticks);

struct Bar
{
    TimeSig sig;
    Tick start = 0;
    bool operator== (const Bar&) const = default;
};

/** The pattern repeats until barCount bars exist. */
std::vector<Bar> layoutBars (std::span<const TimeSig> pattern, int barCount);
}
