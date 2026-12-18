#include "riffcore/Time.h"

#include <charconv>
#include <numeric>

namespace riff
{
Tick TimeSig::beatTicks() const { return 4 * kPpq / den; }
Tick TimeSig::barTicks() const { return num * beatTicks(); }

bool isValidTimeSig (const TimeSig& s)
{
    return (s.den == 2 || s.den == 4 || s.den == 8 || s.den == 16) && s.num >= 1 && s.num <= 32;
}

namespace
{
std::vector<int> defaultGrouping (const TimeSig& s)
{
    // PRAXIS: common groupings of the usual meters
    switch (s.num * 100 + s.den)
    {
        case 404: return { 2, 2 };
        case 204: return { 2 };
        case 304: return { 3 };
        case 504: return { 3, 2 };
        case 608: return { 3, 3 };
        case 708: return { 2, 2, 3 };
        case 908: return { 3, 3, 3 };
        case 1208: return { 3, 3, 3, 3 };
        case 508: return { 3, 2 };
        case 1108: return { 3, 3, 3, 2 };
        case 1308: return { 3, 3, 3, 2, 2 };
        default: break;
    }
    std::vector<int> g (static_cast<std::size_t> (s.num / 2), 2);
    if (s.num % 2 != 0)
    {
        if (g.empty())
            g.push_back (s.num);          // num == 1
        else
            g.back() = 3;
    }
    return g;
}

struct Token { const char* text; Tick ticks; };
constexpr Token kBase[] { { "1", kWhole }, { "2", kHalf }, { "4", kQuarter }, { "8", kEighth }, { "16", kSixteenth }, { "32", k32nd } };
}

Meter makeMeter (TimeSig sig, std::span<const int> grouping)
{
    Meter m { sig, {} };
    if (! grouping.empty())
    {
        bool ok = true;
        for (const int g : grouping)
            ok = ok && g > 0;
        if (ok && std::accumulate (grouping.begin(), grouping.end(), 0) == sig.num)
        {
            m.grouping.assign (grouping.begin(), grouping.end());
            return m;
        }
    }
    m.grouping = defaultGrouping (sig);
    return m;
}

std::optional<Tick> parseDuration (std::string_view token)
{
    if (token.empty())
        return std::nullopt;

    if (token.front() == '#')
    {
        const auto digits = token.substr (1);
        if (digits.empty())
            return std::nullopt;
        Tick v = 0;
        const auto r = std::from_chars (digits.data(), digits.data() + digits.size(), v);
        if (r.ec != std::errc() || r.ptr != digits.data() + digits.size() || v <= 0)
            return std::nullopt;
        return v;
    }

    int mod = 0;   // 0 plain, 1 dotted, 2 triplet
    if (token.back() == 'd') mod = 1;
    else if (token.back() == 't') mod = 2;
    const auto base = mod ? token.substr (0, token.size() - 1) : token;

    for (const auto& b : kBase)
    {
        if (base == b.text)
        {
            if (mod == 1) return b.ticks * 3 / 2;
            if (mod == 2) return b.ticks * 2 / 3;
            return b.ticks;
        }
    }
    return std::nullopt;
}

std::string durationToken (Tick ticks)
{
    for (const auto& b : kBase)
    {
        if (ticks == b.ticks) return b.text;
        if (ticks == b.ticks * 3 / 2 && b.ticks % 2 == 0) return std::string (b.text) + "d";
        if (ticks == b.ticks * 2 / 3 && b.ticks % 3 == 0) return std::string (b.text) + "t";
    }
    return "#" + std::to_string (ticks);
}

std::vector<Bar> layoutBars (std::span<const TimeSig> pattern, int barCount)
{
    std::vector<Bar> bars;
    if (pattern.empty() || barCount <= 0)
        return bars;
    Tick start = 0;
    for (int i = 0; i < barCount; ++i)
    {
        const TimeSig sig = pattern[static_cast<std::size_t> (i) % pattern.size()];
        bars.push_back ({ sig, start });
        start += sig.barTicks();
    }
    return bars;
}
}
