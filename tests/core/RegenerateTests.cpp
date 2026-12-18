#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <map>

#include "../support/RiffChecks.h"
#include "../support/TestPresets.h"
#include "riffcore/Generate.h"
#include "riffcore/MetricWeights.h"

using namespace riff;

namespace
{
struct Start
{
    Preset preset = loadFixturePreset ("rhythm-test.json");
    Request request;
    Result result;

    explicit Start (Mode m = Mode::Coupled, std::uint64_t seed = 1, void (*change) (Params&) = nullptr)
    {
        request = { m, preset.defaults, { seed, seed } };
        if (change != nullptr)
            change (request.params);
        result = generate (request, preset);
    }
    Outcome regen (RegenScope s, std::uint64_t seed) const { return regenerate (request, result, s, seed, preset); }
};

int barOf (const Riff& r, Tick t)
{
    int b = 0;
    for (std::size_t i = 0; i < r.bars.size(); ++i)
        if (r.bars[i].start <= t)
            b = static_cast<int> (i);
    return b;
}

using BarTones = std::map<int, std::vector<std::vector<int>>>;
BarTones tonesPerBar (const Riff& r)
{
    BarTones out;
    for (const auto& e : r.events)
    {
        std::vector<int> midi;
        for (const auto& n : e.notes)
            midi.push_back (n.midi);
        std::sort (midi.begin(), midi.end());
        out[barOf (r, e.onset)].push_back (midi);
    }
    return out;
}

std::vector<Tick> onsetsOf (const Riff& r, int bar = -1)
{
    std::vector<Tick> v;
    for (const auto& e : r.events)
        if (bar < 0 || barOf (r, e.onset) == bar)
            v.push_back (e.onset);
    return v;
}

bool hasNotice (const Outcome& o, const std::string& n)
{
    return std::find (o.notices.begin(), o.notices.end(), n) != o.notices.end();
}

constexpr RegenScope kAll { true, true, -1 };
constexpr RegenScope kPitch { false, true, -1 };
constexpr RegenScope kRhythm { true, false, -1 };
}

TEST_CASE ("new tones keep a locked rhythm", "[regen]")
{
    const Start s;
    bool differs = false;
    for (std::uint64_t seed = 2; seed <= 20; ++seed)
    {
        const auto o = s.regen (kPitch, seed);
        REQUIRE (o.request.seeds.pitch == seed);
        REQUIRE (o.result.riff.events.size() == s.result.riff.events.size());
        for (std::size_t i = 0; i < o.result.riff.events.size(); ++i)
        {
            const auto& a = o.result.riff.events[i];
            const auto& b = s.result.riff.events[i];
            REQUIRE ((a.onset == b.onset && a.duration == b.duration && (a.artic & Accent) == (b.artic & Accent)));
            differs = differs || a.notes != b.notes;
        }
        REQUIRE (test::propertyDefect (o.result, o.request) == "");
    }
    REQUIRE (differs);
}

TEST_CASE ("a new rhythm keeps the locked tones per bar", "[regen]")
{
    const Start s;
    const auto tones = tonesPerBar (s.result.riff);
    bool differs = false;
    for (std::uint64_t seed = 2; seed <= 20; ++seed)
    {
        const auto o = s.regen (kRhythm, seed);
        REQUIRE (tonesPerBar (o.result.riff) == tones);
        differs = differs || onsetsOf (o.result.riff) != onsetsOf (s.result.riff);
        REQUIRE (test::propertyDefect (o.result, o.request) == "");
    }
    REQUIRE (differs);
}

TEST_CASE ("the chosen rhythm puts the pedal on strong beats", "[regen]")
{
    // The score also counts accents and break positions, so the means are compared over five start riffs.
    int checked = 0;
    double chosen = 0, average = 0;
    for (std::uint64_t seed = 1; checked < 5; ++seed)
    {
        REQUIRE (seed < 100);
        const Start s (Mode::Coupled, seed, [] (Params& p) { p.pitch.strongBeatStabilityPermille = 1000;
                                                             p.rhythm.riffType = RiffType::PedalTone; });
        auto pedalMean = [&] (const std::vector<Onset>& onsets, const std::vector<PitchSlot>& slots)
        {
            double sum = 0;
            int n = 0;
            for (std::size_t i = 0; i < onsets.size(); ++i)
                if (slots[i].role == Role::Pedal)
                {
                    sum += weightAt (s.result.riff.bars, {}, s.request.params.rhythm.grid, onsets[i].onset);
                    ++n;
                }
            return n == 0 ? 0.0 : sum / n;
        };
        double mean = 0;
        int valid = 0;
        for (const auto& c : rhythmCandidates (s.result.layers, s.request, 500, s.preset))
            if (c.valid)
            {
                mean += pedalMean (c.layers.rhythm.onsets, c.layers.pitch.perOnset);
                ++valid;
            }
        if (valid == 0)
            continue;
        const auto o = s.regen (kRhythm, 500);
        chosen += pedalMean (o.result.layers.rhythm.onsets, o.result.layers.pitch.perOnset);
        average += mean / valid;
        ++checked;
    }
    REQUIRE (chosen >= average);
}

TEST_CASE ("one new bar leaves the other bars untouched", "[regen]")
{
    const Start s;
    bool differs = false;
    for (std::uint64_t seed = 2; seed <= 20; ++seed)
        for (const RegenScope scope : { RegenScope { true, true, 2 }, RegenScope { false, true, 2 }, RegenScope { true, false, 2 } })
        {
            const auto o = s.regen (scope, seed);
            for (const int bar : { 0, 1, 3 })
            {
                std::vector<Event> a, b;
                for (const auto& e : s.result.riff.events)
                    if (barOf (s.result.riff, e.onset) == bar)
                        a.push_back (e);
                for (const auto& e : o.result.riff.events)
                    if (barOf (o.result.riff, e.onset) == bar)
                        b.push_back (e);
                REQUIRE (a.size() == b.size());
                for (std::size_t i = 0; i < a.size(); ++i)
                    REQUIRE ((a[i].onset == b[i].onset && a[i].duration == b[i].duration && a[i].notes == b[i].notes));
            }
            if (! scope.rhythm)
                REQUIRE (onsetsOf (o.result.riff) == onsetsOf (s.result.riff));
            if (! scope.pitch)
                REQUIRE (tonesPerBar (o.result.riff) == tonesPerBar (s.result.riff));
            REQUIRE (test::propertyDefect (o.result, o.request) == "");
            differs = differs || ! sameMusic (o.result.riff, s.result.riff);
        }
    REQUIRE (differs);
}

TEST_CASE ("a single bar is not available with polymeter", "[regen]")
{
    const Start s (Mode::Coupled, 1, [] (Params& p) { p.rhythm.polymeter = true; p.global.riffBars = 8; });
    const auto o = s.regen ({ true, true, 2 }, 5);
    REQUIRE (hasNotice (o, "regen.barUnavailablePolymeter"));
    REQUIRE (o.result.riff == s.result.riff);
    const auto r = s.regen (kRhythm, 5);
    REQUIRE (test::propertyDefect (r.result, r.request) == "");
    REQUIRE (onsetsOf (r.result.riff) != onsetsOf (s.result.riff));
}

TEST_CASE ("a new rhythm without tones is a plain new rhythm", "[regen]")
{
    const Start s (Mode::RhythmOnly);
    const auto o = s.regen (kRhythm, 9);
    auto q = s.request;
    q.seeds.rhythm = 9;
    REQUIRE (o.request == q);
    REQUIRE (sameMusic (o.result.riff, generate (q, s.preset).riff));
}

TEST_CASE ("tones for a rhythm-only riff make it coupled", "[regen]")
{
    const Start s (Mode::RhythmOnly);
    const auto o = s.regen (kPitch, 9);
    REQUIRE (o.request.mode == Mode::Coupled);
    REQUIRE (o.result.layers.hasPitch);
    REQUIRE (onsetsOf (o.result.riff) == onsetsOf (s.result.riff));
}

TEST_CASE ("everything new equals a fresh request", "[regen]")
{
    const Start s;
    const auto o = s.regen (kAll, 33);
    REQUIRE (o.request.seeds == SeedSet { 33, 33 });
    REQUIRE (o.result.riff == generate (o.request, s.preset).riff);
}

TEST_CASE ("regeneration is deterministic", "[regen]")
{
    const Start s;
    for (const RegenScope scope : { kAll, kPitch, kRhythm, RegenScope { true, true, 1 }, RegenScope { true, false, 1 } })
    {
        const auto a = s.regen (scope, 4);
        const auto b = s.regen (scope, 4);
        REQUIRE (a.request == b.request);
        REQUIRE (a.result.riff == b.result.riff);
        REQUIRE (a.result.layers == b.result.layers);
        REQUIRE (a.notices == b.notices);
    }
}
