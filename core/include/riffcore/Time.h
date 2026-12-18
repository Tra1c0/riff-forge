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
/** Ticks per quarter note (PRAXIS: divisible by 2^6, 3 and 5). */
inline constexpr Tick kPpq = 960;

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
