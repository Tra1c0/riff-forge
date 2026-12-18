#include <catch2/catch_test_macros.hpp>
#include <functional>
#include <string>
#include <vector>

#include "riffcore/Params.h"
#include "riffcore/Rng.h"

using namespace riff;

namespace
{
struct BoundCase
{
    std::string path;
    std::function<void (Params&)> change;
};

template <class E>
E badEnum() { return static_cast<E> (99); }

std::vector<BoundCase> boundCases()
{
    return {
        { "global.bpm", [] (Params& p) { p.global.bpm = 29; } },
        { "global.bpm", [] (Params& p) { p.global.bpm = 401; } },
        { "global.barSigs", [] (Params& p) { p.global.barSigs.clear(); } },
        { "global.barSigs", [] (Params& p) { p.global.barSigs = { { 4, 4 }, { 5, 3 } }; } },
        { "global.grouping", [] (Params& p) { p.global.grouping = { 2, 0 }; } },
        { "global.feel", [] (Params& p) { p.global.feel = badEnum<Feel>(); } },
        { "global.riffBars", [] (Params& p) { p.global.riffBars = 0; } },
        { "global.riffBars", [] (Params& p) { p.global.riffBars = 33; } },
        { "global.repeats", [] (Params& p) { p.global.repeats = 0; } },
        { "global.repeats", [] (Params& p) { p.global.repeats = 17; } },
        { "global.instrument.tuning", [] (Params& p) { p.global.instrument.openMidi = { 45, 50, 55, 59, 64 }; } },
        { "global.instrument.tuning", [] (Params& p) { p.global.instrument.openMidi = { 25, 30, 35, 40, 45, 50, 55, 59, 64 }; } },
        { "global.instrument.tuning", [] (Params& p) { p.global.instrument.openMidi = { 40, 45, 50, 55, 64, 59 }; } },
        { "global.instrument.tuning", [] (Params& p) { p.global.instrument.openMidi = { 40, 45, 50, 55, 59, 128 }; } },
        { "global.instrument.frets", [] (Params& p) { p.global.instrument.frets = 11; p.playability.maxFret = 12; } },
        { "global.instrument.frets", [] (Params& p) { p.global.instrument.frets = 31; } },

        { "rhythm.riffType", [] (Params& p) { p.rhythm.riffType = badEnum<RiffType>(); } },
        { "rhythm.compoundA", [] (Params& p) { p.rhythm.compoundA = RiffType::Auto; } },
        { "rhythm.compoundB", [] (Params& p) { p.rhythm.compoundB = RiffType::Compound; } },
        { "rhythm.grid", [] (Params& p) { p.rhythm.grid = 1750; } },
        { "rhythm.densityPermille", [] (Params& p) { p.rhythm.densityPermille = -2; } },
        { "rhythm.densityPermille", [] (Params& p) { p.rhythm.densityPermille = 1001; } },
        { "rhythm.syncopationTarget", [] (Params& p) { p.rhythm.syncopationTarget = -2; } },
        { "rhythm.syncopationTarget", [] (Params& p) { p.rhythm.syncopationTarget = 41; } },
        { "rhythm.syncopationTolerance", [] (Params& p) { p.rhythm.syncopationTolerance = -1; } },
        { "rhythm.syncopationTolerance", [] (Params& p) { p.rhythm.syncopationTolerance = 41; } },
        { "rhythm.source", [] (Params& p) { p.rhythm.source = badEnum<RhythmSource>(); } },
        { "rhythm.euclidN", [] (Params& p) { p.rhythm.euclidN = 1; p.rhythm.euclidK = 1; } },
        { "rhythm.euclidN", [] (Params& p) { p.rhythm.euclidN = 65; } },
        { "rhythm.euclidK", [] (Params& p) { p.rhythm.euclidK = 0; } },
        { "rhythm.euclidK", [] (Params& p) { p.rhythm.euclidK = 17; } },
        { "rhythm.euclidRotation", [] (Params& p) { p.rhythm.euclidRotation = -1; } },
        { "rhythm.euclidRotation", [] (Params& p) { p.rhythm.euclidRotation = 16; } },
        { "rhythm.cellLength", [] (Params& p) { p.rhythm.cellLength = -kSixteenth; } },
        { "rhythm.cellLength", [] (Params& p) { p.rhythm.cellLength = 700; } },
        { "rhythm.cellRepeatPermille", [] (Params& p) { p.rhythm.cellRepeatPermille = -1; } },
        { "rhythm.cellRepeatPermille", [] (Params& p) { p.rhythm.cellRepeatPermille = 1001; } },
        { "rhythm.cycleSteps", [] (Params& p) { p.rhythm.cycleSteps = 1; } },
        { "rhythm.cycleSteps", [] (Params& p) { p.rhythm.cycleSteps = 257; } },
        { "rhythm.cycleRotation", [] (Params& p) { p.rhythm.cycleRotation = -1; } },
        { "rhythm.cycleRotation", [] (Params& p) { p.rhythm.cycleRotation = 23; } },
        { "rhythm.seam", [] (Params& p) { p.rhythm.seam = badEnum<Seam>(); } },
        { "rhythm.gallopPermille", [] (Params& p) { p.rhythm.gallopPermille = 1001; } },
        { "rhythm.tremoloPermille", [] (Params& p) { p.rhythm.tremoloPermille = -1; } },
        { "rhythm.restPermille", [] (Params& p) { p.rhythm.restPermille = 1001; } },
        { "rhythm.accentPermille", [] (Params& p) { p.rhythm.accentPermille = -1; } },
        { "rhythm.swingPermille", [] (Params& p) { p.rhythm.swingPermille = 1001; } },
        { "rhythm.swingUnit", [] (Params& p) { p.rhythm.swingUnit = kEighthTriplet; } },
        { "rhythm.humanizeTicks", [] (Params& p) { p.rhythm.humanizeTicks = -1; } },
        { "rhythm.humanizeTicks", [] (Params& p) { p.rhythm.humanizeTicks = 421; } },
        { "rhythm.humanizeVelocity", [] (Params& p) { p.rhythm.humanizeVelocity = -1; } },
        { "rhythm.humanizeVelocity", [] (Params& p) { p.rhythm.humanizeVelocity = 41; } },
        { "rhythm.variationStrength", [] (Params& p) { p.rhythm.variationStrength = -1; } },
        { "rhythm.variationStrength", [] (Params& p) { p.rhythm.variationStrength = 1001; } },
        { "rhythm.allowedOps", [] (Params& p) { p.rhythm.allowedOps = { OpId::RhRotate, OpId::PiInvert }; } },
        { "rhythm.allowedOps", [] (Params& p) { p.rhythm.allowedOps = { badEnum<OpId>() }; } },

        { "pitch.outOfScalePermille", [] (Params& p) { p.pitch.outOfScalePermille = 1001; } },
        { "pitch.intervalWeights", [] (Params& p) { p.pitch.intervalWeights.fill (0); } },
        { "pitch.intervalWeights", [] (Params& p) { p.pitch.intervalWeights[3] = -1; } },
        { "pitch.intervalWeights", [] (Params& p) { p.pitch.intervalWeights[3] = 10001; } },
        { "pitch.stepWeights", [] (Params& p) { p.pitch.stepWeights.fill (0); } },
        { "pitch.stepWeights", [] (Params& p) { p.pitch.stepWeights[12] = 10001; } },
        { "pitch.pedalPermille", [] (Params& p) { p.pitch.pedalPermille = -1; } },
        { "pitch.pedalString", [] (Params& p) { p.pitch.pedalString = -1; } },
        { "pitch.pedalString", [] (Params& p) { p.pitch.pedalString = 6; } },
        { "pitch.chordOn", [] (Params& p) { p.pitch.chordOn = badEnum<ChordPlacement>(); } },
        { "pitch.ambitusLow", [] (Params& p) { p.pitch.ambitusLow = -13; } },
        { "pitch.ambitusLow", [] (Params& p) { p.pitch.ambitusLow = 25; p.pitch.ambitusHigh = 30; } },
        { "pitch.ambitusHigh", [] (Params& p) { p.pitch.ambitusHigh = 0; } },
        { "pitch.ambitusHigh", [] (Params& p) { p.pitch.ambitusHigh = 37; } },
        { "pitch.positionFret", [] (Params& p) { p.pitch.positionFret = -2; } },
        { "pitch.positionFret", [] (Params& p) { p.pitch.positionFret = 25; } },
        { "pitch.contour", [] (Params& p) { p.pitch.contour = badEnum<Contour>(); } },
        { "pitch.regressionPermille", [] (Params& p) { p.pitch.regressionPermille = 1001; } },
        { "pitch.postSkipReversalPermille", [] (Params& p) { p.pitch.postSkipReversalPermille = -1; } },
        { "pitch.skipThreshold", [] (Params& p) { p.pitch.skipThreshold = 0; } },
        { "pitch.skipThreshold", [] (Params& p) { p.pitch.skipThreshold = 13; } },
        { "pitch.strongBeatStabilityPermille", [] (Params& p) { p.pitch.strongBeatStabilityPermille = 1001; } },
        { "pitch.cellLength", [] (Params& p) { p.pitch.cellLength = 0; } },
        { "pitch.cellLength", [] (Params& p) { p.pitch.cellLength = 17; } },
        { "pitch.holdTicks", [] (Params& p) { p.pitch.holdTicks = 0; } },
        { "pitch.holdTicks", [] (Params& p) { p.pitch.holdTicks = 700; } },
        { "pitch.pitchCycleLength", [] (Params& p) { p.pitch.pitchCycleLength = -1; } },
        { "pitch.pitchCycleLength", [] (Params& p) { p.pitch.pitchCycleLength = 257; } },
        { "pitch.rootPlan", [] (Params& p) { p.pitch.rootPlan.clear(); } },
        { "pitch.rootPlan", [] (Params& p) { p.pitch.rootPlan = { 0, 13 }; } },
        { "pitch.sequencePlan", [] (Params& p) { p.pitch.sequencePlan.clear(); } },
        { "pitch.sequencePlan", [] (Params& p) { p.pitch.sequencePlan = { -13 }; } },
        { "pitch.allowedOps", [] (Params& p) { p.pitch.allowedOps = { OpId::RhRotate }; } },

        { "technique.palmMute", [] (Params& p) { p.technique.palmMute = badEnum<PalmMuteRule>(); } },
        { "technique.slidePermille", [] (Params& p) { p.technique.slidePermille = 1001; } },
        { "technique.bendPermille", [] (Params& p) { p.technique.bendPermille = -1; } },
        { "technique.pinchPermille", [] (Params& p) { p.technique.pinchPermille = 1001; } },
        { "technique.legatoPermille", [] (Params& p) { p.technique.legatoPermille = -1; } },
        { "technique.tapPermille", [] (Params& p) { p.technique.tapPermille = 1001; } },
        { "technique.deadPermille", [] (Params& p) { p.technique.deadPermille = -1; } },
        { "technique.picking", [] (Params& p) { p.technique.picking = badEnum<PickingModel>(); } },

        { "form.schema", [] (Params& p) { p.form.schema = badEnum<Schema>(); } },
        { "form.ending", [] (Params& p) { p.form.ending = badEnum<Ending>(); } },

        { "playability.level", [] (Params& p) { p.playability.level = badEnum<SkillLevel>(); } },
        { "playability.maxSpan", [] (Params& p) { p.playability.maxSpan = 1; } },
        { "playability.maxSpan", [] (Params& p) { p.playability.maxSpan = 8; } },
        { "playability.maxFret", [] (Params& p) { p.playability.maxFret = 4; } },
        { "playability.maxFret", [] (Params& p) { p.playability.maxFret = 25; } },
        { "playability.maxShiftsPerBar", [] (Params& p) { p.playability.maxShiftsPerBar = -1; } },
        { "playability.maxShiftsPerBar", [] (Params& p) { p.playability.maxShiftsPerBar = 9; } },
        { "playability.maxDownpickNpsX10", [] (Params& p) { p.playability.maxDownpickNpsX10 = 19; } },
        { "playability.maxDownpickNpsX10", [] (Params& p) { p.playability.maxDownpickNpsX10 = 121; } },
        { "playability.maxAlternateNpsX10", [] (Params& p) { p.playability.maxAlternateNpsX10 = 39; } },
        { "playability.maxAlternateNpsX10", [] (Params& p) { p.playability.maxAlternateNpsX10 = 241; } },
    };
}

template <class E>
E randomEnum (Rng& r) { return static_cast<E> (r.range (-100000, 100000)); }

int randomInt (Rng& r) { return r.range (-100000, 100000); }

std::vector<int> randomInts (Rng& r)
{
    std::vector<int> v (static_cast<std::size_t> (r.range (0, 10)));
    for (auto& x : v)
        x = randomInt (r);
    return v;
}

std::vector<OpId> randomOps (Rng& r)
{
    std::vector<OpId> v (static_cast<std::size_t> (r.range (0, 6)));
    for (auto& x : v)
        x = randomEnum<OpId> (r);
    return v;
}

Params randomParams (Rng& r)
{
    Params p;
    auto& g = p.global;
    g.bpm = randomInt (r);
    g.barSigs.resize (static_cast<std::size_t> (r.range (0, 3)));
    for (auto& s : g.barSigs)
        s = { randomInt (r), randomInt (r) };
    g.grouping = randomInts (r);
    g.feel = randomEnum<Feel> (r);
    g.riffBars = randomInt (r);
    g.repeats = randomInt (r);
    g.instrument.openMidi = randomInts (r);
    g.instrument.frets = randomInt (r);

    auto& h = p.rhythm;
    h.riffType = randomEnum<RiffType> (r);
    h.compoundA = randomEnum<RiffType> (r);
    h.compoundB = randomEnum<RiffType> (r);
    h.grid = randomInt (r);
    h.densityPermille = randomInt (r);
    h.syncopationTarget = randomInt (r);
    h.syncopationTolerance = randomInt (r);
    h.source = randomEnum<RhythmSource> (r);
    h.euclidK = randomInt (r);
    h.euclidN = randomInt (r);
    h.euclidRotation = randomInt (r);
    h.cellLength = randomInt (r);
    h.cellRepeatPermille = randomInt (r);
    h.polymeter = r.chance (500);
    h.cycleSteps = randomInt (r);
    h.cycleRotation = randomInt (r);
    h.seam = randomEnum<Seam> (r);
    h.gallopPermille = randomInt (r);
    h.tremoloPermille = randomInt (r);
    h.restPermille = randomInt (r);
    h.accentPermille = randomInt (r);
    h.swingPermille = randomInt (r);
    h.swingUnit = randomInt (r);
    h.humanizeTicks = randomInt (r);
    h.humanizeVelocity = randomInt (r);
    h.variationStrength = randomInt (r);
    h.allowedOps = randomOps (r);

    auto& t = p.pitch;
    t.rootMidi = randomInt (r);
    t.outOfScalePermille = randomInt (r);
    for (auto& w : t.intervalWeights)
        w = randomInt (r);
    for (auto& w : t.stepWeights)
        w = randomInt (r);
    t.pedalPermille = randomInt (r);
    t.pedalString = randomInt (r);
    t.pedalOpen = r.chance (500);
    t.chordOn = randomEnum<ChordPlacement> (r);
    t.ambitusLow = randomInt (r);
    t.ambitusHigh = randomInt (r);
    t.positionFret = randomInt (r);
    t.contour = randomEnum<Contour> (r);
    t.regressionPermille = randomInt (r);
    t.postSkipReversalPermille = randomInt (r);
    t.skipThreshold = randomInt (r);
    t.strongBeatStabilityPermille = randomInt (r);
    t.cellLength = randomInt (r);
    t.holdTicks = randomInt (r);
    t.pitchCycleLength = randomInt (r);
    t.callResponse = r.chance (500);
    t.rootPlan = randomInts (r);
    t.sequencePlan = randomInts (r);
    t.allowedOps = randomOps (r);

    auto& q = p.technique;
    q.palmMute = randomEnum<PalmMuteRule> (r);
    q.openStrings = r.chance (500);
    q.slidePermille = randomInt (r);
    q.bendPermille = randomInt (r);
    q.pinchPermille = randomInt (r);
    q.legatoPermille = randomInt (r);
    q.tapPermille = randomInt (r);
    q.deadPermille = randomInt (r);
    q.picking = randomEnum<PickingModel> (r);

    p.form.schema = randomEnum<Schema> (r);
    p.form.ending = randomEnum<Ending> (r);
    p.form.breakdown = r.chance (500);

    auto& y = p.playability;
    y.level = randomEnum<SkillLevel> (r);
    y.maxSpan = randomInt (r);
    y.maxFret = randomInt (r);
    y.maxShiftsPerBar = randomInt (r);
    y.maxDownpickNpsX10 = randomInt (r);
    y.maxAlternateNpsX10 = randomInt (r);
    return p;
}

/** A valid set in which many fields differ from the defaults. */
Params validNonDefault()
{
    Params p;
    p.global.bpm = 210;
    p.global.barSigs = { { 4, 4 }, { 7, 8 } };
    p.global.grouping = { 3, 2, 2 };
    p.global.feel = Feel::Double;
    p.global.riffBars = 8;
    p.global.repeats = 2;
    p.global.instrument = standardTuning (8);
    p.global.instrument.frets = 27;
    p.rhythm.riffType = RiffType::Compound;
    p.rhythm.grid = kSixteenthTriplet;
    p.rhythm.densityPermille = 700;
    p.rhythm.syncopationTarget = 6;
    p.rhythm.source = RhythmSource::Euclid;
    p.rhythm.euclidK = 7;
    p.rhythm.euclidN = 23;
    p.rhythm.euclidRotation = 22;
    p.rhythm.cellLength = kHalf;
    p.rhythm.polymeter = true;
    p.rhythm.cycleRotation = 5;
    p.rhythm.seam = Seam::Blend;
    p.rhythm.swingUnit = kSixteenth;
    p.rhythm.allowedOps.clear();
    p.pitch.rootMidi = 30;
    p.pitch.intervalWeights = { 1000, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 };
    p.pitch.pedalString = 7;
    p.pitch.ambitusLow = -12;
    p.pitch.ambitusHigh = 36;
    p.pitch.positionFret = 24;
    p.pitch.holdTicks = kEighth;
    p.pitch.rootPlan = { 0, 1, -12, 12 };
    p.technique.picking = PickingModel::Down;
    p.form.schema = Schema::Loop;
    p.playability.maxFret = 27;
    return p;
}
}

TEST_CASE ("default parameters are valid", "[params]")
{
    REQUIRE (validate (Params {}).empty());
    REQUIRE (validate (validNonDefault()).empty());
}

TEST_CASE ("each bound violation yields exactly one issue with its path", "[params]")
{
    for (const auto& c : boundCases())
    {
        Params p;
        c.change (p);
        const auto issues = validate (p);
        INFO (c.path);
        REQUIRE (issues.size() == 1);
        REQUIRE (issues.front().path == c.path);
        REQUIRE_FALSE (issues.front().message.empty());
        REQUIRE (validate (sanitize (p)).empty());
    }
}

TEST_CASE ("sanitize leaves valid parameters unchanged", "[params]")
{
    REQUIRE (sanitize (Params {}) == Params {});
    REQUIRE (sanitize (validNonDefault()) == validNonDefault());
}

TEST_CASE ("sanitize clamps and replaces invalid values", "[params]")
{
    Params p;
    p.global.bpm = 9000;
    p.rhythm.grid = 1750;
    p.rhythm.densityPermille = -7;
    p.pitch.stepWeights.fill (0);
    p.global.instrument.openMidi = { 45, 50 };
    p.global.barSigs = { { 4, 4 }, { 5, 3 } };
    p.rhythm.allowedOps = { OpId::PiInvert, OpId::RhRotate };
    const auto s = sanitize (p);
    REQUIRE (s.global.bpm == 400);
    REQUIRE (s.rhythm.grid == kSixteenth);
    REQUIRE (s.rhythm.densityPermille == -1);
    for (const int w : s.pitch.stepWeights)
        REQUIRE (w == 1000);
    REQUIRE (s.global.instrument.openMidi == standardTuning (6).openMidi);
    REQUIRE (s.global.barSigs == std::vector<TimeSig> { { 4, 4 }, { 4, 4 } });
    REQUIRE (s.rhythm.allowedOps == std::vector<OpId> { OpId::RhRotate });
}

TEST_CASE ("sanitize makes any random parameter set valid", "[params]")
{
    Rng r (1, 1);
    for (int i = 0; i < 500; ++i)
    {
        const Params p = randomParams (r);
        const auto issues = validate (sanitize (p));
        INFO ("set " << i << (issues.empty() ? std::string() : ": " + issues.front().path));
        REQUIRE (issues.empty());
    }
}
