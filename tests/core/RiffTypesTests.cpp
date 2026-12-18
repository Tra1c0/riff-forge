#include <catch2/catch_test_macros.hpp>
#include <algorithm>
#include <vector>

#include "riffcore/MetricWeights.h"
#include "riffcore/RiffTypes.h"
#include "../support/TestPresets.h"

using namespace riff;

namespace
{
const Preset& preset()
{
    static const Preset p = loadFixturePreset ("rhythm-test.json");
    return p;
}

const std::vector<Bar>& oneBar()
{
    static const std::vector<Bar> bars = layoutBars (std::vector<TimeSig> { { 4, 4 } }, 1);
    return bars;
}

SteerContext ctx (Tick minIoi = 240) { return { { oneBar(), {}, 240 }, minIoi }; }

const PatternSpan g = patternFromSteps ("x.xxx.xxx.xxx.xx", 240);

bool has (const Explanation& ex, const char* id)
{
    return std::any_of (ex.begin(), ex.end(), [&] (const ExplainEntry& e) { return e.ruleId == id; });
}

Event ev (Tick on, Tick dur, Role role, std::uint16_t artic = 0)
{
    Event e;
    e.onset = on;
    e.duration = dur;
    e.role = role;
    e.artic = artic;
    return e;
}
}

TEST_CASE ("riff type choice", "[types]")
{
    Params p;
    p.form.breakdown = true;
    for (std::uint64_t seed = 1; seed <= 20; ++seed)
    {
        Rng rng (seed, 0);
        Explanation ex;
        REQUIRE (chooseRiffType (preset(), p, rng, ex) == RiffType::Breakdown);
    }
    p.form.breakdown = false;
    p.rhythm.riffType = RiffType::Tremolo;
    Rng rng (1, 0);
    Explanation ex;
    REQUIRE (chooseRiffType (preset(), p, rng, ex) == RiffType::Tremolo);

    p.rhythm.riffType = RiffType::Auto;
    p.global.feel = Feel::Half;     // Breakdown 750, LongDurations 250
    int first = 0;
    for (std::uint64_t seed = 1; seed <= 2000; ++seed)
    {
        Rng r (seed, 0);
        Explanation e;
        const auto t = chooseRiffType (preset(), p, r, e);
        REQUIRE (t != RiffType::Auto);
        first += t == RiffType::Breakdown ? 1 : 0;
        REQUIRE (has (e, "type.chosen"));
    }
    REQUIRE (first >= 1400);
    REQUIRE (first <= 1600);

    p.global.feel = Feel::Octuple;  // no weights for this feel
    Rng r2 (1, 0);
    Explanation e2;
    REQUIRE (chooseRiffType (preset(), p, r2, e2) != RiffType::Auto);
    REQUIRE (has (e2, "type.noWeightsForFeel"));
}

TEST_CASE ("type rules", "[types]")
{
    Rng rng (1, 0);
    Explanation ex;
    auto l = g;
    applyTypeRules (l, RiffType::LongDurations, ctx(), rng, ex);
    for (const auto& o : l.onsets)
        REQUIRE (o.duration >= 1920);

    auto t = g;
    applyTypeRules (t, RiffType::Tremolo, ctx (240), rng, ex);
    REQUIRE (t.onsets.size() == 16);
    Explanation ex2;
    auto s = g;
    applyTypeRules (s, RiffType::Tremolo, ctx (300), rng, ex2);
    REQUIRE (s.onsets.size() == 8);
    REQUIRE (has (ex2, "type.tremolo.slowed"));
    REQUIRE (s.length == 3840);
}

TEST_CASE ("accents", "[types]")
{
    RhythmParams rp;
    rp.accentPermille = 1000;
    Rng rng (1, 0);
    Explanation ex;
    auto a = g;
    applyAccents (a, RiffType::PedalTone, ctx(), rp, rng, ex);
    for (const auto& o : a.onsets)
        REQUIRE (((o.artic & Accent) != 0) == (o.onset % 960 == 0));

    rp.accentPermille = 0;
    auto b = g;
    b.onsets[1].artic = Accent;     // from a cell
    applyAccents (b, RiffType::PedalTone, ctx(), rp, rng, ex);
    for (std::size_t i = 0; i < b.onsets.size(); ++i)
        REQUIRE (((b.onsets[i].artic & Accent) != 0) == (i == 1));

    auto w = patternFromSteps ("..x...x...x...x.", 240);
    applyAccents (w, RiffType::WeakBeatSyncopation, ctx(), rp, rng, ex);
    for (const auto& o : w.onsets)
        REQUIRE ((o.artic & Accent) != 0);
}

TEST_CASE ("articulation", "[types]")
{
    TechniqueParams tp;
    tp.palmMute = PalmMuteRule::PedalOnly;
    std::vector<Event> e { ev (0, 480, Role::Pedal), ev (480, 480, Role::Break), ev (960, 480, Role::Pedal) };
    const std::vector<RiffType> pedal { RiffType::PedalTone };
    applyArticulation (e, pedal, tp);
    REQUIRE ((e[0].artic & PalmMute) != 0);
    REQUIRE ((e[1].artic & PalmMute) == 0);
    REQUIRE ((e[2].artic & PalmMute) != 0);

    tp.palmMute = PalmMuteRule::All;
    std::vector<Event> o { ev (0, 480, Role::Pedal), ev (480, 480, Role::Break) };
    const std::vector<RiffType> open { RiffType::StraightOpen };
    applyArticulation (o, open, tp);
    for (const auto& x : o)
    {
        REQUIRE ((x.artic & PalmMute) == 0);
        REQUIRE ((x.artic & LetRing) != 0);
    }

    std::vector<Event> b { ev (0, 480, Role::Pedal), ev (480, 240, Role::Pedal), ev (960, 480, Role::Pedal) };
    const std::vector<RiffType> bd { RiffType::Breakdown };
    applyArticulation (b, bd, tp);
    REQUIRE ((b[0].artic & Staccato) == 0);
    REQUIRE ((b[1].artic & Staccato) != 0);
    REQUIRE ((b[1].artic & PalmMute) != 0);
}
