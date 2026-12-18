#include <catch2/catch_test_macros.hpp>
#include <string>
#include <vector>

#include "riffcore/Json.h"

using namespace riff;

namespace
{
/** Every field differs from its default. Not necessarily valid: the JSON layer does not validate. */
Params allChanged()
{
    Params p;
    p.global.presetId = "thrash";
    p.global.bpm = 211;
    p.global.barSigs = { { 7, 8 }, { 5, 4 }, { 4, 4 } };
    p.global.grouping = { 2, 2, 3 };
    p.global.feel = Feel::Sextuple;
    p.global.riffBars = 8;
    p.global.repeats = 2;
    p.global.instrument.openMidi = { 33, 38, 43, 48, 52, 57, 62 };
    p.global.instrument.frets = 22;

    p.rhythm.riffType = RiffType::Compound;
    p.rhythm.compoundA = RiffType::Tremolo;
    p.rhythm.compoundB = RiffType::Breakdown;
    p.rhythm.grid = kSixteenthTriplet;
    p.rhythm.densityPermille = 640;
    p.rhythm.syncopationTarget = 12;
    p.rhythm.syncopationTolerance = 3;
    p.rhythm.source = RhythmSource::Euclid;
    p.rhythm.euclidK = 7;
    p.rhythm.euclidN = 12;
    p.rhythm.euclidRotation = 3;
    p.rhythm.cellLength = kHalf;
    p.rhythm.cellRepeatPermille = 250;
    p.rhythm.polymeter = true;
    p.rhythm.cycleSteps = 9;
    p.rhythm.cycleRotation = 2;
    p.rhythm.seam = Seam::Blend;
    p.rhythm.gallopPermille = 350;
    p.rhythm.tremoloPermille = 120;
    p.rhythm.restPermille = 80;
    p.rhythm.accentPermille = 220;
    p.rhythm.swingPermille = 150;
    p.rhythm.swingUnit = kSixteenth;
    p.rhythm.humanizeTicks = 84;
    p.rhythm.humanizeVelocity = 9;
    p.rhythm.variationStrength = 777;
    p.rhythm.allowedOps = { OpId::RhAugment, OpId::RhDiminish };

    p.pitch.rootMidi = 38;
    p.pitch.scaleId = "phrygian";
    p.pitch.outOfScalePermille = 90;
    for (std::size_t i = 0; i < p.pitch.intervalWeights.size(); ++i)
        p.pitch.intervalWeights[i] = static_cast<int> (10 * i + 1);
    for (std::size_t i = 0; i < p.pitch.stepWeights.size(); ++i)
        p.pitch.stepWeights[i] = static_cast<int> (7 * i + 2);
    p.pitch.pedalPermille = 900;
    p.pitch.pedalString = 1;
    p.pitch.pedalOpen = false;
    p.pitch.chordId = "minor3";
    p.pitch.chordOn = ChordPlacement::All;
    p.pitch.ambitusLow = -5;
    p.pitch.ambitusHigh = 19;
    p.pitch.positionFret = 7;
    p.pitch.contour = Contour::Arch;
    p.pitch.regressionPermille = 410;
    p.pitch.postSkipReversalPermille = 620;
    p.pitch.skipThreshold = 5;
    p.pitch.strongBeatStabilityPermille = 333;
    p.pitch.cellLength = 6;
    p.pitch.holdTicks = kQuarter;
    p.pitch.pitchCycleLength = 5;
    p.pitch.callResponse = true;
    p.pitch.rootPlan = { 0, 5, -2 };
    p.pitch.sequencePlan = { 3 };
    p.pitch.allowedOps = { OpId::PiAugment };

    p.technique.palmMute = PalmMuteRule::AllButAccents;
    p.technique.openStrings = false;
    p.technique.slidePermille = 11;
    p.technique.bendPermille = 22;
    p.technique.pinchPermille = 33;
    p.technique.legatoPermille = 44;
    p.technique.tapPermille = 55;
    p.technique.deadPermille = 66;
    p.technique.picking = PickingModel::Alternate;

    p.form.schema = Schema::Loop;
    p.form.ending = Ending::Lengthen;
    p.form.breakdown = true;

    p.playability.level = SkillLevel::Custom;
    p.playability.maxSpan = 6;
    p.playability.maxFret = 20;
    p.playability.maxShiftsPerBar = 5;
    p.playability.maxDownpickNpsX10 = 90;
    p.playability.maxAlternateNpsX10 = 200;
    return p;
}

Riff fullRiff()
{
    Riff r;
    r.engineVersion = 3;
    r.instrument = standardTuning (7);
    r.instrument.frets = 22;
    r.bpm = 187;
    r.bars = { Bar { { 4, 4 }, 0 }, Bar { { 7, 8 }, kWhole } };
    Event a;
    a.onset = 0;
    a.duration = kEighth;
    a.notes = { Note { 35, 0, 0 } };
    a.artic = PalmMute | Staccato;
    a.stroke = Stroke::Down;
    a.role = Role::Pedal;
    a.slot = 1;
    Event chord;
    chord.onset = kEighth;
    chord.duration = kQuarter;
    chord.notes = { Note { 42, 1, 2 }, Note { 49, 2, 4 } };
    chord.artic = Accent | Dead | SlideIn | HammerOn | PullOff | Bend | Pinch | Tap | LetRing | Harmonic;
    chord.stroke = Stroke::Up;
    chord.role = Role::Chord;
    chord.slot = 2;
    Event bare;
    bare.onset = kWhole;
    bare.duration = 3 * kSixteenth;
    r.events = { a, chord, bare };
    r.drums = { DrumHit { 0, DrumVoice::Kick, 110 }, DrumHit { kQuarter, DrumVoice::Snare, 90 },
                DrumHit { kHalf, DrumVoice::HatClosed, 70 }, DrumHit { kWhole, DrumVoice::Crash, 127 } };
    r.explanation = { ExplainEntry { "rhythm", "cell-pick", "S-GARZA2021", 1, { { "cell", "gallop" }, { "n", "2" } } },
                      ExplainEntry { "form", "schema", "PRAXIS", -1, {} } };
    return r;
}

bool hasPath (const std::vector<JsonError>& errors, const std::string& path)
{
    for (const auto& e : errors)
        if (e.path == path)
            return true;
    return false;
}
}

TEST_CASE ("json round trip of default parameters", "[json]")
{
    const Params p;
    Params back;
    back.global.bpm = 1;                    // must be overwritten
    std::vector<JsonError> errors;
    REQUIRE (fromJson (toJson (p), back, errors));
    REQUIRE (errors.empty());
    REQUIRE (back == p);
}

TEST_CASE ("json round trip of parameters with every field changed", "[json]")
{
    const Params p = allChanged();
    REQUIRE_FALSE (p == Params {});
    Params back;
    std::vector<JsonError> errors;
    REQUIRE (fromJson (toJson (p), back, errors));
    REQUIRE (errors.empty());
    REQUIRE (back == p);
}

TEST_CASE ("json round trip survives text serialisation", "[json]")
{
    const Params p = allChanged();
    const Json parsed = Json::parse (toJson (p).dump (2));
    Params back;
    std::vector<JsonError> errors;
    REQUIRE (fromJson (parsed, back, errors));
    REQUIRE (back == p);
}

TEST_CASE ("json shape of parameters", "[json]")
{
    const Json j = toJson (Params {});
    REQUIRE (j["global"]["bpm"] == 120);
    REQUIRE (j["global"]["barSigs"][0] == "4/4");
    REQUIRE (j["global"]["instrument"]["tuning"] == "E2 A2 D3 G3 B3 E4");
    REQUIRE (j["global"]["instrument"]["frets"] == 24);
    REQUIRE (j["rhythm"]["riffType"] == "Auto");
    REQUIRE (j["rhythm"]["compoundA"] == "PedalTone");
    REQUIRE (j["rhythm"]["allowedOps"][0] == "RhRotate");
}

TEST_CASE ("json round trip of a riff", "[json]")
{
    const Riff r = fullRiff();
    Riff back;
    std::vector<JsonError> errors;
    REQUIRE (fromJson (toJson (r), back, errors));
    REQUIRE (errors.empty());
    REQUIRE (back == r);

    const Json j = toJson (r);
    REQUIRE (j["events"][1]["artic"].size() == 10);
    REQUIRE (j["events"][0]["artic"][0] == "PalmMute");
    REQUIRE (j["bars"][1]["sig"] == "7/8");

    Riff viaText;
    REQUIRE (fromJson (Json::parse (j.dump()), viaText, errors));
    REQUIRE (viaText == r);
}

TEST_CASE ("json round trip of an empty riff", "[json]")
{
    const Riff r;
    Riff back;
    std::vector<JsonError> errors;
    REQUIRE (fromJson (toJson (r), back, errors));
    REQUIRE (back == r);
}

TEST_CASE ("missing keys keep defaults", "[json]")
{
    Params p;
    std::vector<JsonError> errors;
    REQUIRE (fromJson (Json::parse (R"({"rhythm":{"grid":1120}})"), p, errors));
    REQUIRE (p.rhythm.grid == kSixteenthTriplet);
    REQUIRE (p.global.bpm == 120);
    REQUIRE (p.pitch.scaleId == "aeolian");
    REQUIRE (fromJson (Json::object(), p, errors));
    REQUIRE (p.rhythm.grid == kSixteenthTriplet);   // still what it was
}

TEST_CASE ("unknown key gives an error with path", "[json]")
{
    Params p;
    std::vector<JsonError> errors;
    REQUIRE_FALSE (fromJson (Json::parse (R"({"rhythm":{"grdi":1680}})"), p, errors));
    REQUIRE (errors.size() == 1);
    REQUIRE (errors[0].path == "rhythm.grdi");
    REQUIRE (p == Params {});

    errors.clear();
    REQUIRE_FALSE (fromJson (Json::parse (R"({"bogus":1})"), p, errors));
    REQUIRE (hasPath (errors, "bogus"));
}

TEST_CASE ("wrong type gives an error with path", "[json]")
{
    Params p;
    std::vector<JsonError> errors;
    REQUIRE_FALSE (fromJson (Json::parse (R"({"global":{"bpm":"schnell"}})"), p, errors));
    REQUIRE (errors.size() == 1);
    REQUIRE (errors[0].path == "global.bpm");

    errors.clear();
    REQUIRE_FALSE (fromJson (Json::parse (R"({"global":5})"), p, errors));
    REQUIRE (hasPath (errors, "global"));

    errors.clear();
    REQUIRE_FALSE (fromJson (Json::parse (R"({"global":{"bpm":1.5}})"), p, errors));
    REQUIRE (hasPath (errors, "global.bpm"));

    errors.clear();
    REQUIRE_FALSE (fromJson (Json::parse (R"({"rhythm":{"allowedOps":["RhRotate",7]}})"), p, errors));
    REQUIRE (hasPath (errors, "rhythm.allowedOps[1]"));
}

TEST_CASE ("bad enum names, tunings and signatures give errors with path", "[json]")
{
    Params p;
    std::vector<JsonError> errors;
    REQUIRE_FALSE (fromJson (Json::parse (R"({"rhythm":{"riffType":"Pedaltone"}})"), p, errors));
    REQUIRE (hasPath (errors, "rhythm.riffType"));

    errors.clear();
    REQUIRE_FALSE (fromJson (Json::parse (R"({"global":{"instrument":{"tuning":"H2 A2"}}})"), p, errors));
    REQUIRE (hasPath (errors, "global.instrument.tuning"));

    errors.clear();
    REQUIRE_FALSE (fromJson (Json::parse (R"({"global":{"barSigs":["4/4","7/0"]}})"), p, errors));
    REQUIRE (hasPath (errors, "global.barSigs[1]"));

    errors.clear();
    REQUIRE_FALSE (fromJson (Json::parse (R"({"global":{"barSigs":["x"]}})"), p, errors));
    REQUIRE (hasPath (errors, "global.barSigs[0]"));

    errors.clear();
    REQUIRE_FALSE (fromJson (Json::parse (R"({"pitch":{"stepWeights":[1,2,3]}})"), p, errors));
    REQUIRE (hasPath (errors, "pitch.stepWeights"));
}

TEST_CASE ("several errors are all reported", "[json]")
{
    Params p;
    std::vector<JsonError> errors;
    REQUIRE_FALSE (fromJson (Json::parse (R"({"global":{"bpm":"x"},"rhythm":{"grdi":1,"grid":true}})"), p, errors));
    REQUIRE (hasPath (errors, "global.bpm"));
    REQUIRE (hasPath (errors, "rhythm.grdi"));
    REQUIRE (hasPath (errors, "rhythm.grid"));
}

TEST_CASE ("riff json errors carry indexed paths", "[json]")
{
    Riff r;
    std::vector<JsonError> errors;
    const auto bad = Json::parse (R"({"events":[{"onset":0,"duration":70},{"onset":"x","artic":["Nope"],"notes":[{"fret":"y"}]}]})");
    REQUIRE_FALSE (fromJson (bad, r, errors));
    REQUIRE (hasPath (errors, "events[1].onset"));
    REQUIRE (hasPath (errors, "events[1].artic[0]"));
    REQUIRE (hasPath (errors, "events[1].notes[0].fret"));
    REQUIRE (r == Riff {});
}

TEST_CASE ("no call throws on foreign input", "[json]")
{
    Params p;
    Riff r;
    std::vector<JsonError> errors;
    const Json inputs[] = { Json::parse ("[1,2]"), Json::parse ("null"), Json::parse ("42"), Json::parse ("\"x\""),
                            Json::parse ("{\"global\":null}"), Json::parse ("{\"events\":{}}"),
                            Json::parse ("{\"events\":[null]}"), Json::parse ("{\"bars\":[1]}"),
                            Json::parse ("{\"global\":{\"bpm\":99999999999999999999}}") };
    for (const auto& in : inputs)
    {
        errors.clear();
        REQUIRE_NOTHROW (fromJson (in, p, errors));
        errors.clear();
        REQUIRE_NOTHROW (fromJson (in, r, errors));
    }
    errors.clear();
    REQUIRE_FALSE (fromJson (Json::parse ("[1,2]"), p, errors));
    REQUIRE_FALSE (errors.empty());
    REQUIRE_NOTHROW (flatten (Json::parse ("[1,2]")));
}

TEST_CASE ("flatten", "[json]")
{
    const auto flat = flatten (toJson (Params {}));
    REQUIRE (flat.count ("pitch.pedalPermille") == 1);
    REQUIRE (flat.at ("pitch.pedalPermille") == 600);
    REQUIRE (flat.count ("global.barSigs") == 1);
    REQUIRE (flat.at ("global.barSigs").is_array());
    REQUIRE (flat.count ("global.instrument.tuning") == 1);
    REQUIRE (flat.count ("global") == 0);
    REQUIRE (flat.at ("rhythm.grid") == kSixteenth);
}

TEST_CASE ("enum names round trip", "[json]")
{
    REQUIRE (enumName (RiffType::PedalTone) == "PedalTone");
    REQUIRE (enumFromName<RiffType> ("PedalTone") == RiffType::PedalTone);
    REQUIRE (enumFromName<RiffType> ("pedaltone") == std::nullopt);
    REQUIRE (enumFromName<Feel> ("Octuple") == Feel::Octuple);
    REQUIRE (enumFromName<OpId> ("PiFragment") == OpId::PiFragment);
    REQUIRE (enumFromName<DrumVoice> ("Crash") == DrumVoice::Crash);
    REQUIRE (enumName (Stroke::Up) == "Up");
    REQUIRE (enumFromName<Role> ("Chord") == Role::Chord);
    REQUIRE (enumFromName<Seam> ("") == std::nullopt);

    for (int i = 0; i <= static_cast<int> (OpId::PiFragment); ++i)
    {
        const auto op = static_cast<OpId> (i);
        REQUIRE (enumFromName<OpId> (enumName (op)) == op);
    }
    for (int i = 0; i <= static_cast<int> (RiffType::Compound); ++i)
    {
        const auto t = static_cast<RiffType> (i);
        REQUIRE (enumFromName<RiffType> (enumName (t)) == t);
    }
    for (int i = 0; i <= static_cast<int> (Feel::Octuple); ++i)
    {
        const auto f = static_cast<Feel> (i);
        REQUIRE (enumFromName<Feel> (enumName (f)) == f);
    }
}
