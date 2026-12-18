#include <catch2/catch_test_macros.hpp>

#include <algorithm>

#include "../support/TestPresets.h"
#include "riffcore/Drums.h"
#include "riffcore/Generate.h"

using namespace riff;

namespace
{
struct Setup
{
    Params params;
    std::vector<Bar> bars;
    RhythmLayer layer;
    std::vector<DrumHit> hits;
    Explanation ex;

    Setup (Feel feel, int barCount = 1, RiffType type = RiffType::PedalTone, TimeSig sig = { 4, 4 })
    {
        params.global.feel = feel;
        params.global.barSigs = { sig };
        params.rhythm.riffType = type;
        bars = layoutBars (params.global.barSigs, barCount);
        layer = uniformGridLayer (params, bars, 480);
        run();
    }
    void run() { hits = buildDrumGuide (layer, bars, params, ex); }
    std::vector<Tick> times (DrumVoice v) const
    {
        std::vector<Tick> t;
        for (const auto& h : hits)
            if (h.voice == v)
                t.push_back (h.onset);
        return t;
    }
};

using Ticks = std::vector<Tick>;
}

TEST_CASE ("normal and half time feel", "[drums]")
{
    const Setup n (Feel::Normal);
    REQUIRE (n.times (DrumVoice::Snare) == Ticks { 960, 2880 });
    REQUIRE (n.times (DrumVoice::Kick) == Ticks { 0, 1920 });
    REQUIRE (n.times (DrumVoice::Crash) == Ticks { 0 });
    REQUIRE (n.times (DrumVoice::HatClosed) == Ticks { 480, 960, 1440, 1920, 2400, 2880, 3360 });
    const Setup h (Feel::Half);
    REQUIRE (h.times (DrumVoice::Snare) == Ticks { 1920 });
    REQUIRE (h.times (DrumVoice::Kick) == Ticks { 0 });
    REQUIRE (h.ex.size() == 1);
    REQUIRE (h.ex[0].ruleId == "drums.pattern");
    REQUIRE (h.ex[0].source == "S-GARZA2021");
    REQUIRE (h.ex[0].args.at ("feel") == "Half");
}

TEST_CASE ("fast feels and quarter time", "[drums]")
{
    const Setup d (Feel::Double);
    REQUIRE (d.times (DrumVoice::Snare) == Ticks { 480, 1440, 2400, 3360 });
    REQUIRE (d.times (DrumVoice::Kick) == Ticks { 0, 960, 1920, 2880 });
    REQUIRE (d.times (DrumVoice::HatClosed) == Ticks { 960, 1920, 2880 });
    const Setup q (Feel::Quadruple);
    REQUIRE (q.times (DrumVoice::Kick) == Ticks { 0, 480, 960, 1440, 1920, 2400, 2880, 3360 });
    REQUIRE (q.times (DrumVoice::Snare) == Ticks { 240, 720, 1200, 1680, 2160, 2640, 3120, 3600 });
    const Setup slow (Feel::Quarter, 2);
    REQUIRE (slow.times (DrumVoice::Snare) == Ticks { 3840 });
    REQUIRE (slow.times (DrumVoice::Kick) == Ticks { 0 });
}

TEST_CASE ("breakdown kick doubles the guitar", "[drums]")
{
    const Setup s (Feel::Half, 2, RiffType::Breakdown);
    Ticks guitar;
    for (const auto& o : s.layer.onsets)
        guitar.push_back (o.onset);
    REQUIRE (s.times (DrumVoice::Kick) == guitar);
    REQUIRE (s.times (DrumVoice::Snare) == Ticks { 1920, 5760 });
}

TEST_CASE ("polymeter keeps an audible 4/4", "[drums]")
{
    Setup s (Feel::Half, 8);
    s.layer.onsets = { { 0, 720, 0, {} }, { 720, 720, 0, {} }, { 5520, 720, 0, {} } };
    s.layer.cycleStarts = { 0, 5520 };
    s.run();
    REQUIRE (s.times (DrumVoice::Kick) == Ticks { 0, 720, 5520 });
    auto hats = s.times (DrumVoice::HatClosed);
    hats.insert (hats.begin(), s.times (DrumVoice::Crash).front());
    REQUIRE (hats.size() == 32);
    for (std::size_t i = 0; i < hats.size(); ++i)
        REQUIRE (hats[i] == static_cast<Tick> (i) * 960);
    const auto snare = s.times (DrumVoice::Snare);
    REQUIRE (snare.size() == 8);
    for (std::size_t b = 0; b < snare.size(); ++b)
        REQUIRE (snare[b] == static_cast<Tick> (b) * 3840 + 1920);
}

TEST_CASE ("odd meters stay inside the bar, hits are sorted", "[drums]")
{
    const Setup s (Feel::Normal, 2, RiffType::PedalTone, { 7, 8 });
    REQUIRE (s.times (DrumVoice::Snare) == Ticks { 960, 2880, 4320, 6240 });
    for (const auto& h : s.hits)
        REQUIRE ((h.onset >= 0 && h.onset < 6720));
    REQUIRE (std::is_sorted (s.hits.begin(), s.hits.end(), [] (const DrumHit& a, const DrumHit& b)
                             { return a.onset != b.onset ? a.onset < b.onset : a.voice < b.voice; }));
}

TEST_CASE ("generate adds the drum guide", "[drums]")
{
    const auto p = loadFixturePreset ("rhythm-test.json");
    for (const auto m : { Mode::Coupled, Mode::RhythmOnly, Mode::PitchOnly })
    {
        const Request q { m, p.defaults, {} };
        const auto r = generate (q, p);
        REQUIRE_FALSE (r.riff.drums.empty());
        REQUIRE (r.riff.drums == generate (q, p).riff.drums);
    }
}
