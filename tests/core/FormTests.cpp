#include <catch2/catch_test_macros.hpp>
#include <algorithm>
#include <memory>
#include <vector>

#include "riffcore/Form.h"
#include "../support/TestPresets.h"

using namespace riff;

namespace
{
const Preset& preset()
{
    static const Preset p = loadFixturePreset ("rhythm-test.json");
    return p;
}

std::vector<Bar> bars (std::vector<TimeSig> sigs, int count)
{
    return layoutBars (sigs, count);
}

bool has (const Explanation& ex, const char* id)
{
    return std::any_of (ex.begin(), ex.end(), [&] (const ExplainEntry& e) { return e.ruleId == id; });
}

RhythmLayer layer (const Params& p, const std::vector<Bar>& b, std::uint64_t seed, Explanation* ex = nullptr)
{
    Explanation local;
    return buildRhythmLayer (p, preset(), b, kSixteenth, SeedSet { seed, 99 }, ex != nullptr ? *ex : local);
}

/** Onset ticks of one slot, relative to the slot start. */
std::vector<Tick> slotOnsets (const RhythmLayer& l, int slot, Tick upTo = -1)
{
    std::vector<Tick> v;
    const auto& s = l.slots[static_cast<std::size_t> (slot)];
    for (std::size_t i = 0; i < l.onsets.size(); ++i)
        if (l.slotOfOnset[i] == slot && (upTo < 0 || l.onsets[i].onset - s.start < upTo))
            v.push_back (l.onsets[i].onset - s.start);
    return v;
}

Params withSchema (Schema s)
{
    Params p = preset().defaults;
    p.form.schema = s;
    return p;
}
}

TEST_CASE ("AAAB repeats A three times", "[form]")
{
    const auto b = bars ({ { 4, 4 } }, 4);
    for (std::uint64_t seed = 1; seed <= 20; ++seed)
    {
        const auto l = layer (withSchema (Schema::AAAB), b, seed);
        REQUIRE (l.schema == Schema::AAAB);
        REQUIRE (l.slots.size() == 4);
        REQUIRE (slotOnsets (l, 0) == slotOnsets (l, 1));
        REQUIRE (slotOnsets (l, 0) == slotOnsets (l, 2));
    }
}

TEST_CASE ("ABB and AA'", "[form]")
{
    const auto b = bars ({ { 4, 4 } }, 4);
    for (std::uint64_t seed = 1; seed <= 20; ++seed)
    {
        const auto abb = layer (withSchema (Schema::ABB), b, seed);
        REQUIRE (abb.slots.size() == 3);
        REQUIRE (slotOnsets (abb, 1) == slotOnsets (abb, 2));
        REQUIRE (abb.slots[0].length == 2 * abb.slots[1].length);

        Explanation ex;
        const auto aa = layer (withSchema (Schema::AAPrime), b, seed, &ex);
        REQUIRE (aa.slots.size() == 2);
        REQUIRE (aa.slots[1].varied);
        const Tick head = aa.slots[0].length * 3 / 4;
        REQUIRE (slotOnsets (aa, 0, head) == slotOnsets (aa, 1, head));
        REQUIRE ((has (ex, "rhythm.op") || has (ex, "rhythm.op.none")));
    }
}

TEST_CASE ("impossible schema falls back", "[form]")
{
    Explanation ex;
    const auto l = layer (withSchema (Schema::AAAB), bars ({ { 4, 4 } }, 3), 1, &ex);
    REQUIRE (l.schema != Schema::AAAB);
    REQUIRE (has (ex, "form.fallback"));
}

TEST_CASE ("polymeter forces Loop", "[form]")
{
    Params p = withSchema (Schema::AAAB);
    p.rhythm.polymeter = true;
    Explanation ex;
    const auto l = layer (p, bars ({ { 4, 4 } }, 8), 1, &ex);
    REQUIRE (l.schema == Schema::Loop);
    REQUIRE_FALSE (l.cycleStarts.empty());
    REQUIRE (has (ex, "form.polymeterLoop"));
}

TEST_CASE ("lengthened ending merges the last two onsets", "[form]")
{
    const auto b = bars ({ { 4, 4 } }, 4);
    for (std::uint64_t seed = 1; seed <= 20; ++seed)
    {
        Params p = withSchema (Schema::AAAB);
        const auto plain = layer (p, b, seed);
        p.form.ending = Ending::Lengthen;
        Explanation ex;
        const auto longer = layer (p, b, seed, &ex);
        const auto n = slotOnsets (plain, 3).size();
        if (n < 2)
            continue;
        REQUIRE (slotOnsets (longer, 3).size() == n - 1);
        REQUIRE (has (ex, "form.ending.lengthen"));
    }
}

TEST_CASE ("rhythm layers are valid for odd and mixed meters", "[form]")
{
    const std::vector<std::vector<Bar>> layouts {
        bars ({ { 4, 4 } }, 4), bars ({ { 7, 8 } }, 4), bars ({ { 5, 4 } }, 2),
        bars ({ { 4, 4 }, { 7, 8 } }, 4) };
    const Params p = withSchema (Schema::Auto);
    for (const auto& b : layouts)
    {
        const Tick total = b.back().start + b.back().sig.barTicks();
        for (std::uint64_t seed = 1; seed <= 200; ++seed)
        {
            const auto l = layer (p, b, seed);
            REQUIRE (l.length == total);
            REQUIRE (l.slotOfOnset.size() == l.onsets.size());
            REQUIRE (l.typeOfSlot.size() == l.slots.size());
            REQUIRE_FALSE (l.onsets.empty());
            for (std::size_t i = 0; i < l.onsets.size(); ++i)
            {
                const auto& o = l.onsets[i];
                REQUIRE (o.duration > 0);
                REQUIRE (o.onset + o.duration <= total);
                if (i > 0)
                {
                    REQUIRE (o.onset >= l.onsets[i - 1].onset + l.onsets[i - 1].duration);
                    REQUIRE (o.onset - l.onsets[i - 1].onset >= kSixteenth);
                }
                const auto bar = std::find_if (b.begin(), b.end(), [&] (const Bar& x)
                                               { return o.onset >= x.start && o.onset < x.start + x.sig.barTicks(); });
                REQUIRE (bar != b.end());
                REQUIRE (o.onset + o.duration <= bar->start + bar->sig.barTicks());
            }
            REQUIRE (layer (p, b, seed) == l);
            REQUIRE (buildRhythmLayer (p, preset(), b, kSixteenth, SeedSet { seed, 12345 }, *std::make_unique<Explanation>()) == l);
        }
    }
}

TEST_CASE ("uniform grid layer", "[form]")
{
    const auto l = uniformGridLayer (preset().defaults, bars ({ { 4, 4 } }, 2), kSixteenth);
    REQUIRE (l.onsets.size() == 32);
    REQUIRE (l.slots.size() == 1);
    REQUIRE (l.type == RiffType::PedalTone);
}
