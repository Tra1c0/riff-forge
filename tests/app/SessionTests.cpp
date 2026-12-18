#include "state/Session.h"

#include <catch2/catch_test_macros.hpp>

#include <filesystem>
#include <fstream>

using namespace riffapp;
namespace fs = std::filesystem;

namespace
{
struct Counter
{
    std::uint64_t n = 100;
    std::uint64_t operator()() { return n++; }
};

Session makeSession (Counter& c)
{
    Session s ([&c] { return c(); });
    REQUIRE (s.loadPresets (RIFF_PRESETS_DIR).empty());
    return s;
}

struct Spy : Session::Listener
{
    unsigned seen = 0;
    void sessionChanged (unsigned c) override { seen |= c; }
};

std::vector<riff::Tick> onsetsOf (const riff::Riff& r)
{
    std::vector<riff::Tick> v;
    for (const auto& e : r.events) { v.push_back (e.onset); v.push_back (e.duration); }
    return v;
}

std::vector<int> midiOf (const riff::Riff& r, int bar)
{
    std::vector<int> v;
    const auto& b = r.bars[static_cast<size_t> (bar)];
    for (const auto& e : r.events)
        if (e.onset >= b.start && e.onset < b.start + b.sig.barTicks())
            for (const auto& n : e.notes) v.push_back (n.midi);
    return v;
}

fs::path tempDir (const char* name)
{
    auto d = fs::temp_directory_path() / "riff-forge-tests" / name;
    fs::remove_all (d);
    fs::create_directories (d / "genres");
    return d;
}
}

TEST_CASE ("session loads presets and selects one", "[app][session]")
{
    Counter c;
    auto s = makeSession (c);
    const auto ids = s.presetIds();
    for (const char* id : { "thrash", "slam", "djent" })
        REQUIRE (std::find (ids.begin(), ids.end(), id) != ids.end());
    REQUIRE_FALSE (s.hasRiff());
    REQUIRE (s.selectPreset ("thrash"));
    REQUIRE (s.hasRiff());
    REQUIRE (s.request().params.global.bpm == 180);
    REQUIRE_FALSE (s.selectPreset ("nope"));
    REQUIRE (s.preset()->id == "thrash");
}

TEST_CASE ("session regenerate respects locks", "[app][session]")
{
    Counter c;
    auto s = makeSession (c);
    s.selectPreset ("thrash");

    SECTION ("no lock changes the riff")
    {
        const auto before = s.result().riff;
        s.regenerate();
        REQUIRE_FALSE (s.result().riff == before);
    }
    SECTION ("rhythm locked keeps onsets and durations")
    {
        const auto before = onsetsOf (s.result().riff);
        s.setLocks (true, false);
        s.regenerate();
        REQUIRE (onsetsOf (s.result().riff) == before);
    }
    SECTION ("pitch locked keeps the tones per bar")
    {
        const auto r0 = s.result().riff;
        s.setLocks (false, true);
        s.regenerate();
        for (int b = 0; b < static_cast<int> (r0.bars.size()); ++b)
            REQUIRE (midiOf (s.result().riff, b) == midiOf (r0, b));
    }
    SECTION ("both locked")
    {
        s.setLocks (true, true);
        REQUIRE_FALSE (s.canRegenerate());
    }
    SECTION ("single bar leaves the others")
    {
        const auto r0 = s.result().riff;
        REQUIRE (s.canRegenerateBar());
        s.regenerateBar (2);
        const auto& r1 = s.result().riff;
        for (int b : { 0, 1, 3 })
            REQUIRE (midiOf (r1, b) == midiOf (r0, b));
    }
}

TEST_CASE ("session undo and redo walk through the states", "[app][session]")
{
    Counter c;
    auto s = makeSession (c);
    s.selectPreset ("thrash");
    std::vector<riff::Riff> states { s.result().riff };
    s.regenerate();      states.push_back (s.result().riff);
    s.regenerate();      states.push_back (s.result().riff);
    s.setParam ("global.bpm", 200);   states.push_back (s.result().riff);
    for (int i = 2; i >= 0; --i)
    {
        REQUIRE (s.canUndo());
        s.undo();
        REQUIRE (s.result().riff == states[static_cast<size_t> (i)]);
    }
    for (size_t i = 1; i < states.size(); ++i)
    {
        REQUIRE (s.canRedo());
        s.redo();
        REQUIRE (s.result().riff == states[i]);
    }
    REQUIRE_FALSE (s.canRedo());
}

TEST_CASE ("session setParam", "[app][session]")
{
    Counter c;
    auto s = makeSession (c);
    s.selectPreset ("thrash");
    s.regenerate();
    const auto steps = s.recipe().steps.size();
    REQUIRE (s.setParam ("global.bpm", 200));
    REQUIRE (s.request().params.global.bpm == 200);
    REQUIRE (s.recipe().steps.size() == steps);

    const auto before = s.recipe();
    REQUIRE_FALSE (s.setParam ("global.gibtsnicht", 1));
    REQUIRE_FALSE (s.setParam ("global.bpm", "schnell"));
    REQUIRE_FALSE (s.setParam ("global.presetId", "x"));
    REQUIRE (s.recipe() == before);

    REQUIRE (s.setParam ("global.bpm", 99999));
    REQUIRE (s.request().params.global.bpm == 400);
}

TEST_CASE ("session seeds and mode drop the steps", "[app][session]")
{
    Counter c;
    auto s = makeSession (c);
    s.selectPreset ("thrash");
    s.regenerate();
    REQUIRE_FALSE (s.recipe().steps.empty());
    s.setSeeds (7, 8);
    REQUIRE (s.recipe().steps.empty());
    REQUIRE (s.request().seeds.rhythm == 7);
    s.regenerate();
    s.setMode (riff::Mode::RhythmOnly);
    REQUIRE (s.recipe().steps.empty());
    REQUIRE (s.request().mode == riff::Mode::RhythmOnly);
}

TEST_CASE ("session edits and variations", "[app][session]")
{
    Counter c;
    auto s = makeSession (c);
    s.selectPreset ("thrash");
    REQUIRE (s.editsAtRisk() == 0);
    s.edit ({ riff::EditKind::ToggleAccent, 0, 0 });
    REQUIRE (s.editsAtRisk() == 1);
    s.regenerate();
    REQUIRE (s.editsAtRisk() == 0);

    s.applyVariation ({ riff::OpId::RhRotate, 1 }, -1);
    REQUIRE_FALSE (s.recipe().steps.empty());
}

TEST_CASE ("session rhythm-only riff switches to coupled for new tones", "[app][session]")
{
    Counter c;
    auto s = makeSession (c);
    s.selectPreset ("thrash");
    s.setMode (riff::Mode::RhythmOnly);
    s.setLocks (true, false);
    s.regenerate();
    REQUIRE (s.request().mode == riff::Mode::Coupled);
}

TEST_CASE ("session hand edits keep the drum guide", "[app][session]")
{
    Counter c;
    auto s = makeSession (c);
    s.selectPreset ("thrash");
    const auto drums = s.result().riff.drums;
    s.edit ({ riff::EditKind::MakeRest, 1, 0 });
    REQUIRE (s.result().riff.drums == drums);
}

TEST_CASE ("session notices are German", "[app][session]")
{
    for (const char* id : { "regen.noPitch", "regen.barOutOfRange", "edit.skipped", "recipe.editsDropped",
                            "regen.p2r.noFit", "regen.barUnavailablePolymeter", "variation.notApplicable" })
        REQUIRE (noticeText (id) != id);
    REQUIRE (noticeText ("unknown.thing") == "unknown.thing");

    Counter c;
    auto s = makeSession (c);
    s.selectPreset ("thrash");
    s.edit ({ riff::EditKind::ToggleAccent, 99999, 0 });     // skipped
    REQUIRE (s.notice().find ("Handänderung") != std::string::npos);
}

TEST_CASE ("session project round trip and legacy files", "[app][session]")
{
    Counter c;
    auto s = makeSession (c);
    s.selectPreset ("thrash");
    s.regenerate();
    s.edit ({ riff::EditKind::TogglePalmMute, 2, 0 });
    const auto project = s.toProject();
    const auto riff0 = s.result().riff;

    Counter c2;
    auto t = makeSession (c2);
    REQUIRE (t.loadProject (project).empty());
    REQUIRE (t.result().riff == riff0);
    REQUIRE (t.recipe() == s.recipe());
    REQUIRE_FALSE (t.legacyRiff());
    REQUIRE_FALSE (t.dirty());

    auto old = project;
    old.engineVersion += 1;
    REQUIRE (t.loadProject (old).empty());
    REQUIRE (t.legacyRiff());
    REQUIRE (t.notice() == "Diese Datei stammt von einem anderen Programmstand. Angezeigt wird das gespeicherte Riff. Neu erzeugen ersetzt es.");
    REQUIRE (t.result().riff == riff0);

    SECTION ("changes are blocked, regenerate replaces")
    {
        REQUIRE_FALSE (t.setParam ("global.bpm", 200));
        t.setMode (riff::Mode::PitchOnly);
        t.edit ({ riff::EditKind::ToggleAccent, 0, 0 });
        REQUIRE (t.result().riff == riff0);
        REQUIRE_FALSE (t.canRegenerateBar());
        REQUIRE (t.canRegenerate());
        t.regenerate();
        REQUIRE_FALSE (t.legacyRiff());
        REQUIRE_FALSE (t.result().riff == riff0);
    }

    SECTION ("a differing cached riff counts as legacy")
    {
        auto p = project;
        p.cachedRiff = riff0;
        p.cachedRiff->bpm += 1;
        REQUIRE (t.loadProject (p).empty());
        REQUIRE (t.legacyRiff());
        REQUIRE (t.result().riff.bpm == riff0.bpm + 1);
    }
}

TEST_CASE ("session rejects projects with an unknown preset", "[app][session]")
{
    Counter c;
    auto s = makeSession (c);
    s.selectPreset ("thrash");
    auto p = s.toProject();
    p.presetId = "unbekannt";
    const auto before = s.recipe();
    REQUIRE_FALSE (s.loadProject (p).empty());
    REQUIRE (s.recipe() == before);
    REQUIRE_FALSE (s.notice().empty());
}

TEST_CASE ("session dirty flag", "[app][session]")
{
    Counter c;
    auto s = makeSession (c);
    s.selectPreset ("thrash");
    REQUIRE (s.dirty());
    s.markSaved();
    REQUIRE_FALSE (s.dirty());
    s.regenerate();
    REQUIRE (s.dirty());
    s.undo();
    REQUIRE_FALSE (s.dirty());
}

TEST_CASE ("session loadPresets reports broken files and keeps usable ones", "[app][session]")
{
    const auto dir = tempDir ("session-presets");
    fs::copy_file (fs::path (RIFF_PRESETS_DIR) / "sources.json", dir / "sources.json");
    fs::copy_file (fs::path (RIFF_PRESETS_DIR) / "genres" / "thrash.json", dir / "genres" / "thrash.json");
    std::ofstream (dir / "genres" / "kaputt.json") << "{ nicht json";

    Counter c;
    Session s ([&c] { return c(); });
    const auto errors = s.loadPresets (dir);
    REQUIRE_FALSE (errors.empty());
    REQUIRE (s.presetIds() == std::vector<std::string> { "thrash" });

    const auto empty = tempDir ("session-empty");
    REQUIRE_FALSE (s.loadPresets (empty).empty());
    REQUIRE (s.presetIds() == std::vector<std::string> { "thrash" });
}

TEST_CASE ("session notifies listeners and builds performances", "[app][session]")
{
    Counter c;
    auto s = makeSession (c);
    Spy spy;
    s.addListener (&spy);
    s.selectPreset ("thrash");
    REQUIRE ((spy.seen & Session::RiffChanged) != 0);
    spy.seen = 0;
    s.regenerate();
    REQUIRE ((spy.seen & Session::RiffChanged) != 0);
    spy.seen = 0;
    s.setParam ("global.bpm", 150);
    REQUIRE ((spy.seen & Session::ParamsChanged) != 0);
    s.removeListener (&spy);
    spy.seen = 0;
    s.regenerate();
    REQUIRE (spy.seen == 0);

    REQUIRE (s.playbackPerformance()->repeats == 1);
    REQUIRE (s.exportPerformance().repeats == s.request().params.global.repeats);
}

TEST_CASE ("session survives hostile project contents", "[app][session]")
{
    Counter c;
    auto s = makeSession (c);
    s.selectPreset ("thrash");
    const auto good = s.toProject();

    SECTION ("indices and arguments far out of range")
    {
        auto p = good;
        p.recipe.steps = {
            riff::EditStep { riff::EditKind::ToggleAccent, INT_MAX, 0 },
            riff::EditStep { riff::EditKind::MakeRest, INT_MIN, 0 },
            riff::EditStep { riff::EditKind::Transpose, 0, INT_MAX },
        };
        p.recipe.steps.insert (p.recipe.steps.begin(), {
            riff::RegenStep { { true, true, INT_MAX }, 1 }, riff::RegenStep { { true, false, -7 }, 2 },
            riff::VariationStep { { riff::OpId::RhRotate, INT_MAX }, INT_MAX },
            riff::VariationStep { { riff::OpId::PiSequence, INT_MIN }, -50 },
            riff::VariationStep { { riff::OpId::RhDiminish, INT_MIN }, 3 } });
        Counter c2;
        auto t = makeSession (c2);
        REQUIRE (t.loadProject (p).empty());
        REQUIRE (t.hasRiff());
        REQUIRE (riff::checkInvariants (t.result().riff).empty());
    }

    SECTION ("garbage parameters are repaired")
    {
        auto p = good;
        p.recipe.base.params.global.bpm = 0;
        p.recipe.base.params.global.instrument.openMidi.clear();
        p.recipe.base.params.global.barSigs.clear();
        p.recipe.base.params.rhythm.grid = 7;
        p.recipe.base.params.pitch.rootPlan.clear();
        Counter c2;
        auto t = makeSession (c2);
        REQUIRE (t.loadProject (p).empty());
        REQUIRE (riff::validate (t.request().params).empty());
        REQUIRE_FALSE (t.notice().empty());
    }

    SECTION ("a dropped cached riff is replaced by the replayed one, with a notice")
    {
        auto p = good;
        p.cachedRiff.reset();
        p.cachedRiffDropped = true;
        Counter c2;
        auto t = makeSession (c2);
        REQUIRE (t.loadProject (p).empty());
        REQUIRE_FALSE (t.legacyRiff());
        REQUIRE (t.result().riff == good.cachedRiff);
        REQUIRE (t.notice().find ("ungültig") != std::string::npos);
    }

    SECTION ("a real load error leaves the session unchanged")
    {
        auto p = good;
        p.presetId = "gibts-nicht";
        const auto before = s.recipe();
        REQUIRE_FALSE (s.loadProject (p).empty());
        REQUIRE (s.recipe() == before);
        REQUIRE (s.result().riff == good.cachedRiff);
    }
}

TEST_CASE ("session sets several parameters in one undo step", "[app][session]")
{
    Counter c;
    auto s = makeSession (c);
    s.selectPreset ("thrash");
    const auto before = s.request().params;
    REQUIRE (s.setParams ({ { "playability.maxSpan", 3 }, { "playability.maxFret", 12 } }));
    REQUIRE (s.request().params.playability.maxSpan == 3);
    REQUIRE (s.request().params.playability.maxFret == 12);
    s.undo();
    REQUIRE (s.request().params == before);
    REQUIRE_FALSE (s.setParams ({ { "playability.maxSpan", 3 }, { "playability.nope", 12 } }));
    REQUIRE (s.request().params == before);
}
