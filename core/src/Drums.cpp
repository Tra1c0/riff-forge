#include "riffcore/Drums.h"

#include <algorithm>

#include "riffcore/Json.h"
#include "riffcore/RiffTypes.h"

namespace riff
{
namespace
{
/** One kick/snare cycle in ticks: 2 beats at normal time, scaled by the rate of the feel.
    Rates S-GARZA2021 (par. 5, 13, 18, 22-26). The text gives the snare position for normal (2 and 4),
    half (3) and quarter time (every second bar); the even split for the faster feels is PRAXIS. */
Tick periodOf (Feel f)
{
    switch (f)
    {
        case Feel::Quarter: return 2 * kWhole;
        case Feel::Half: return kWhole;
        case Feel::Double: return kQuarter;
        case Feel::Triple: return kHalf / 3;
        case Feel::Quadruple: return kEighth;
        case Feel::Sextuple: return kEighthTriplet;
        case Feel::Octuple: return kSixteenth;
        default: return kHalf;
    }
}
}

std::vector<DrumHit> buildDrumGuide (const RhythmLayer& layer, std::span<const Bar> bars, const Params& params,
                                     Explanation& ex)
{
    std::vector<DrumHit> hits;
    if (bars.empty())
        return hits;
    constexpr std::uint8_t kKick = 110, kSnare = 110, kHat = 70, kHatBeat = 90, kCrash = 115;   // PRAXIS
    const Feel feel = params.global.feel;
    const Tick period = periodOf (feel);
    const bool slow = feel == Feel::Quarter || feel == Feel::Half;
    const bool cyclic = ! layer.cycleStarts.empty();
    const Tick total = bars.back().start + bars.back().sig.barTicks();

    // Kick in unison with the guitar: breakdowns (S-GARZA2021, par. 12: guitar, bass and sometimes kick),
    // polymeter (PRAXIS: S-LUCAS2018 has no general rule).
    auto unisonSlot = [&] (int slot)
    {
        const auto s = static_cast<std::size_t> (std::max (0, slot));
        return cyclic || (s < layer.typeOfSlot.size() && rulesFor (layer.typeOfSlot[s]).kickUnison);
    };
    auto slotAt = [&] (Tick t)
    {
        int slot = 0;
        for (std::size_t s = 0; s < layer.slots.size(); ++s)
            if (layer.slots[s].start <= t)
                slot = static_cast<int> (s);
        return slot;
    };
    bool unison = false;
    for (std::size_t i = 0; i < layer.onsets.size(); ++i)
        if (unisonSlot (slotAt (layer.onsets[i].onset)))
        {
            hits.push_back ({ layer.onsets[i].onset, DrumVoice::Kick, kKick });
            unison = true;
        }

    auto kickAndSnare = [&] (Tick from, Tick to)
    {
        for (Tick t = from; t < to; t += period)
        {
            if (! unisonSlot (slotAt (t)))
                hits.push_back ({ t, DrumVoice::Kick, kKick });
            if (t + period / 2 < to)
                hits.push_back ({ t + period / 2, DrumVoice::Snare, kSnare });
        }
    };
    if (slow)
        kickAndSnare (0, total);
    else
        for (const auto& b : bars)
            kickAndSnare (b.start, b.start + b.sig.barTicks());

    // Hi-hat PRAXIS: eighths up to normal time, quarters above; with polymeter running quarters.
    const Tick hat = cyclic || period < kHalf ? kQuarter : kEighth;
    auto hatHit = [&] (Tick t, const Bar& b)
    {
        if (t == 0)
            hits.push_back ({ 0, DrumVoice::Crash, kCrash });
        else
            hits.push_back ({ t, DrumVoice::HatClosed, (t - b.start) % b.sig.beatTicks() == 0 ? kHatBeat : kHat });
    };
    for (const auto& b : bars)
    {
        const Tick first = cyclic ? (b.start + hat - 1) / hat * hat : b.start;
        for (Tick t = first; t < b.start + b.sig.barTicks(); t += hat)
            hatHit (t, b);
    }

    std::sort (hits.begin(), hits.end(), [] (const DrumHit& a, const DrumHit& b)
               { return a.onset != b.onset ? a.onset < b.onset : a.voice < b.voice; });
    ExplainEntry e { "drums", "drums.pattern", "S-GARZA2021", -1, {} };
    e.args["feel"] = enumName (feel);
    e.args["kickUnison"] = unison ? "true" : "false";
    ex.push_back (std::move (e));
    return hits;
}
}
