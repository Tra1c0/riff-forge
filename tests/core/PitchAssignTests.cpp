#include <catch2/catch_test_macros.hpp>
#include <algorithm>

#include "riffcore/MetricWeights.h"
#include "riffcore/PitchAssign.h"

using namespace riff;

namespace
{
/** count sixteenths from 0, one slot per bar list given by slotStarts. */
RhythmLayer sixteenths (RiffType type, int bars = 1, std::vector<SlotPlan> slots = {})
{
    RhythmLayer l;
    l.length = bars * kWhole;
    if (slots.empty())
        slots = { { 'A', false, 0, 0, l.length } };
    l.slots = slots;
    for (Tick t = 0; t < l.length; t += kSixteenth)
    {
        l.onsets.push_back ({ t, kSixteenth, 0, "" });
        int s = 0;
        for (std::size_t i = 0; i < slots.size(); ++i)
            if (t >= slots[i].start)
                s = static_cast<int> (i);
        l.slotOfOnset.push_back (s);
    }
    l.typeOfSlot.assign (slots.size(), type);
    l.type = type;
    return l;
}

std::vector<Bar> bars (int n) { return layoutBars (std::vector<TimeSig> { { 4, 4 } }, n); }

PitchLayer assign (const RhythmLayer& l, const Params& p, std::uint64_t seed = 1, int nBars = 1, Explanation* exOut = nullptr)
{
    Explanation ex;
    const auto b = bars (nBars);
    auto r = assignPitches (l, b, p, SeedSet { 1, seed }, ex);
    if (exOut)
        *exOut = ex;
    return r;
}

int countRole (const PitchLayer& pl, Role r)
{
    return static_cast<int> (std::count_if (pl.perOnset.begin(), pl.perOnset.end(), [r] (const PitchSlot& s) { return s.role == r; }));
}
}

TEST_CASE ("pedal-tone riffs break out by pedalPermille", "[passign]")
{
    Params p;
    const auto l = sixteenths (RiffType::PedalTone);
    p.pitch.pedalPermille = 750;
    auto pl = assign (l, p);
    REQUIRE (pl.perOnset.size() == 16);
    REQUIRE (countRole (pl, Role::Break) == 4);
    REQUIRE (countRole (pl, Role::Pedal) == 12);
    p.pitch.pedalPermille = 1000;
    REQUIRE (countRole (assign (l, p), Role::Pedal) == 16);
    p.pitch.pedalPermille = 0;
    pl = assign (l, p);
    REQUIRE (countRole (pl, Role::Pedal) == 1);
    REQUIRE (pl.perOnset[0].role == Role::Pedal);
}

TEST_CASE ("an accent breaks out at neutral stability", "[passign]")
{
    Params p;
    p.pitch.strongBeatStabilityPermille = 500;
    auto l = sixteenths (RiffType::PedalTone);
    l.onsets[5].artic = Accent;
    for (std::uint64_t seed = 1; seed <= 20; ++seed)
        REQUIRE (assign (l, p, seed).perOnset[5].role == Role::Break);
}

TEST_CASE ("strong-beat stability moves breaks to weak or strong positions", "[passign]")
{
    const auto l = sixteenths (RiffType::PedalTone);
    const auto b = bars (1);
    const auto meanWeights = [&] (int sbs)
    {
        Params p;
        p.pitch.strongBeatStabilityPermille = sbs;
        long long wb = 0, nb = 0, wp = 0, np = 0;
        for (std::uint64_t seed = 1; seed <= 100; ++seed)
        {
            const auto pl = assign (l, p, seed);
            for (std::size_t i = 0; i < l.onsets.size(); ++i)
            {
                const int w = weightAt (b, {}, kSixteenth, l.onsets[i].onset);
                if (pl.perOnset[i].role == Role::Break) { wb += w; ++nb; }
                else { wp += w; ++np; }
            }
        }
        REQUIRE (nb > 0);
        REQUIRE (np > 0);
        return std::pair { double (wb) / nb, double (wp) / np };
    };
    const auto [b1, p1] = meanWeights (1000);
    REQUIRE (b1 < p1);
    const auto [b0, p0] = meanWeights (0);
    REQUIRE (b0 > p0);
}

TEST_CASE ("tremolo holds one degree per hold section", "[passign]")
{
    Params p;
    p.pitch.holdTicks = kQuarter;
    const auto pl = assign (sixteenths (RiffType::Tremolo), p);
    for (std::size_t q = 0; q < 4; ++q)
        for (std::size_t i = 1; i < 4; ++i)
            REQUIRE (pl.perOnset[q * 4 + i].degree == pl.perOnset[q * 4].degree);
    REQUIRE (pl.perOnset[0].degree == 0);
}

TEST_CASE ("breakdown without accents stays on the root and ends with a chord", "[passign]")
{
    Params p;
    const auto pl = assign (sixteenths (RiffType::Breakdown), p);
    for (const auto& s : pl.perOnset)
        REQUIRE (s.degree == 0);
    REQUIRE (pl.perOnset.back().chord);
}

TEST_CASE ("straight open riffs realise power chords", "[passign]")
{
    Params p;
    p.pitch.chordId = "power5";
    const auto l = sixteenths (RiffType::StraightOpen);
    const auto pl = assign (l, p);
    Explanation ex;
    const auto ev = realizeEvents (l, &pl, p, ex);
    REQUIRE (ev.size() == 16);
    for (const auto& e : ev)
    {
        REQUIRE (e.notes.size() == 2);
        REQUIRE (e.notes[1].midi - e.notes[0].midi == 7);
        REQUIRE (e.notes[0].string == -1);
    }
}

TEST_CASE ("the root plan shifts non-pedal tones per bar", "[passign]")
{
    Params p;
    p.pitch.rootPlan = { 0, 3 };
    const auto l = sixteenths (RiffType::StraightOpen, 2);
    const auto pl = assign (l, p, 1, 2);
    Explanation ex;
    const auto ev = realizeEvents (l, &pl, p, ex);
    for (std::size_t i = 0; i < ev.size(); ++i)
    {
        const int offset = i < 16 ? 0 : 3;
        REQUIRE (pl.perOnset[i].rootOffset == offset);
        REQUIRE (ev[i].notes[0].midi == 40 + offset + pl.perOnset[i].degree);
    }
}

TEST_CASE ("schema sequence transposes the second slot", "[passign]")
{
    Params p;
    p.pitch.scaleId = "chromatic";
    p.pitch.sequencePlan = { 0, 2 };
    p.pitch.strongBeatStabilityPermille = 0;
    p.pitch.ambitusHigh = 24;
    const auto l = sixteenths (RiffType::StraightOpen, 2, { { 'A', false, 0, 0, kWhole }, { 'A', false, 2, kWhole, kWhole } });
    int checked = 0;
    for (std::uint64_t seed = 1; seed <= 50; ++seed)
    {
        const auto pl = assign (l, p, seed, 2);
        int top = 0;
        for (std::size_t i = 0; i < 16; ++i)
            top = std::max (top, pl.perOnset[i].degree);
        if (top > 22)
            continue;   // would snap at the ambitus edge
        ++checked;
        for (std::size_t i = 0; i < 16; ++i)
            REQUIRE (pl.perOnset[i + 16].degree == pl.perOnset[i].degree + 2);
    }
    REQUIRE (checked > 10);
}

TEST_CASE ("a pitch cycle length repeats the entries", "[passign]")
{
    Params p;
    p.pitch.pitchCycleLength = 5;
    const auto l = sixteenths (RiffType::StraightOpen, 2);
    const auto pl = assign (l, p, 3, 2);
    for (std::size_t i = 0; i + 5 < pl.perOnset.size(); ++i)
        REQUIRE (pl.perOnset[i] == pl.perOnset[i + 5]);
}

TEST_CASE ("realizeEvents without pitches gives events without notes", "[passign]")
{
    Params p;
    const auto l = sixteenths (RiffType::PedalTone);
    Explanation ex;
    const auto ev = realizeEvents (l, nullptr, p, ex);
    REQUIRE (ev.size() == 16);
    for (const auto& e : ev)
    {
        REQUIRE (e.notes.empty());
        REQUIRE (e.role == Role::Unassigned);
    }
}

TEST_CASE ("all realised notes lie on the instrument", "[passign]")
{
    Params p;
    for (RiffType t : { RiffType::PedalTone, RiffType::Tremolo, RiffType::Breakdown, RiffType::StraightOpen,
                        RiffType::LongDurations, RiffType::WeakBeatSyncopation })
        for (std::uint64_t seed = 1; seed <= 20; ++seed)
        {
            const auto l = sixteenths (t);
            const auto pl = assign (l, p, seed);
            Explanation ex;
            for (const auto& e : realizeEvents (l, &pl, p, ex))
            {
                REQUIRE (! e.notes.empty());
                for (const auto& n : e.notes)
                {
                    REQUIRE (n.midi >= 40);
                    REQUIRE (n.midi <= 64 + p.playability.maxFret);
                }
            }
        }
}

TEST_CASE ("pitch layers depend only on the pitch seed", "[passign]")
{
    Params p;
    const auto l = sixteenths (RiffType::PedalTone);
    const auto copy = l;
    const auto b = bars (1);
    Explanation ex;
    const auto a = assignPitches (l, b, p, SeedSet { 1, 1 }, ex);
    REQUIRE (a == assignPitches (l, b, p, SeedSet { 1, 1 }, ex));
    REQUIRE (a == assignPitches (l, b, p, SeedSet { 99, 1 }, ex));
    bool differs = false;
    for (std::uint64_t seed = 2; seed <= 10; ++seed)
        differs = differs || ! (a == assignPitches (l, b, p, SeedSet { 1, seed }, ex));
    REQUIRE (differs);
    REQUIRE (l == copy);
}
