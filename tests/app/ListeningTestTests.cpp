#include "state/ListeningTest.h"
#include "support/PerformanceFixtures.h"
#include "support/UiTestUtils.h"
#include "ui/TopBar.h"
#include "ui/ListeningTestView.h"
#include "ui/MainComponent.h"

#include "riffcore/RiffText.h"
#include "riffimport/ProfileIo.h"

#include <catch2/catch_approx.hpp>

#include <fstream>
#include <sstream>

using namespace riffapp;
using namespace uitest;
namespace ht = riffapp::hoertest;

namespace
{
juce::File freshFolder (const char* name)
{
    const auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("riff-forge-tests").getChildFile (name);
    dir.deleteRecursively();
    REQUIRE (dir.createDirectory().wasOk());
    return dir;
}

std::string readAll (const std::filesystem::path& p)
{
    std::ifstream in (p, std::ios::binary);
    std::ostringstream o;
    o << in.rdbuf();
    return o.str();
}

/** A 4-bar riff of the shipped presets; different seeds give different riffs. */
riff::Riff someRiff (std::uint64_t seed, const char* preset = "thrash")
{
    // A bare session: a Rig would reset the default look of the test in progress.
    Session session ([] { return std::uint64_t (1); });
    REQUIRE (session.loadPresets (RIFF_PRESETS_DIR).empty());
    REQUIRE (session.selectPreset (preset));
    session.setSeeds (seed, seed + 1);
    return session.result().riff;
}

/** Synthetic profile: band -> real riffs. Song titles are "Lied <band> <n>"; riffs differ by seed. */
riff::style::StyleProfile profileWith (std::vector<std::pair<const char*, int>> bands, int longRiffs = 0)
{
    riff::style::StyleProfile p;
    p.hash = "hash-123";
    riff::style::GenreProfile g;
    g.genre = "thrash";
    std::uint64_t seed = 10;
    for (const auto& [name, riffs] : bands)
    {
        riff::style::BandProfile b;
        b.genre = "thrash";
        b.band = name;
        for (int i = 0; i < riffs + longRiffs; ++i)
        {
            riff::style::ProfileSong s;
            s.titel = std::string ("Lied ") + name + " " + std::to_string (i + 1);
            b.songs.push_back (s);
            riff::style::ProfileRiff r;
            r.song = i;
            r.firstBar = 3 + i;
            const auto riff = someRiff (seed++);
            r.barCount = i < riffs ? (int) riff.bars.size() : 8;    // the last ones are too long
            r.rifftext = riff::printRiffText (riff, false);
            b.riffs.push_back (r);
        }
        g.bands.push_back (b);
    }
    p.genres = { g };
    return p;
}

struct FakeGenerator
{
    int calls = 0;
    int failEvery = 0;                  // every n-th call fails (0 = never)
    std::vector<std::uint64_t> seeds;
    ht::Generator fn()
    {
        return [this] (const riff::style::StyleProfile&, const riff::style::StyleRequest& q)
        {
            ++calls;
            seeds.push_back (q.seed);
            riff::style::StyleResult r;
            if (failEvery > 0 && calls % failEvery == 0)
                return r;
            r.ok = true;
            r.best.riff = someRiff (500 + q.seed, "djent");
            return r;
        };
    }
};

ht::Setup setupFor (std::vector<std::string> bands, int perBand = 4, std::uint64_t seed = 7)
{
    ht::Setup s;
    s.genre = "thrash";
    s.bands = std::move (bands);
    s.perBand = perBand;
    s.seed = seed;
    return s;
}

int count (const ht::Built& b, ht::Source s, const std::string& band = {})
{
    int n = 0;
    for (const auto& t : b.trials)
        n += t.source == s && (band.empty() || t.band == band) ? 1 : 0;
    return n;
}
}

TEST_CASE ("trials are balanced per band and short riffs only", "[app][hoertest]")
{
    const auto profile = profileWith ({ { "Alpha", 6 }, { "Beta", 2 } }, 3);   // 3 more riffs of 8 bars each
    FakeGenerator gen;
    const auto built = ht::buildTrials (profile, setupFor ({ "Alpha", "Beta" }), gen.fn());
    CHECK (count (built, ht::Source::Real, "Alpha") == 4);
    CHECK (count (built, ht::Source::Generated, "Alpha") == 4);
    CHECK (count (built, ht::Source::Real, "Beta") == 2);         // only two short riffs: the generated side is cut
    CHECK (count (built, ht::Source::Generated, "Beta") == 2);
    CHECK (built.trials.size() == 12);
    CHECK (built.bands == std::vector<std::string> { "Alpha", "Beta" });
    CHECK_FALSE (built.notes.empty());                             // Beta has fewer than 4 pairs
    for (const auto& t : built.trials)
    {
        CHECK (t.riff.drums.empty());
        if (t.source == ht::Source::Real)
            CHECK (t.barCount <= 4);
    }
    // seeds seed + 1000 * band + i for the requests of each band
    CHECK (gen.calls == 8);
    CHECK (gen.seeds[0] == 7);
    CHECK (gen.seeds[3] == 10);
    CHECK (gen.seeds[4] == 1007);
}

TEST_CASE ("trial building is deterministic per seed", "[app][hoertest]")
{
    const auto profile = profileWith ({ { "Alpha", 8 }, { "Beta", 8 } });
    FakeGenerator g1, g2, g3;
    const auto a = ht::buildTrials (profile, setupFor ({ "Alpha", "Beta" }, 4, 42), g1.fn());
    const auto b = ht::buildTrials (profile, setupFor ({ "Alpha", "Beta" }, 4, 42), g2.fn());
    const auto c = ht::buildTrials (profile, setupFor ({ "Alpha", "Beta" }, 4, 43), g3.fn());
    REQUIRE (a.trials.size() == b.trials.size());
    bool same = true, differs = false;
    for (std::size_t i = 0; i < a.trials.size(); ++i)
    {
        same = same && a.trials[i].band == b.trials[i].band && a.trials[i].source == b.trials[i].source && a.trials[i].riff == b.trials[i].riff
               && a.trials[i].song == b.trials[i].song;
        differs = differs || a.trials[i].song != c.trials[i].song || a.trials[i].source != c.trials[i].source || a.trials[i].band != c.trials[i].band;
    }
    CHECK (same);
    CHECK (differs);
}

TEST_CASE ("failed generator requests are skipped and counted", "[app][hoertest]")
{
    const auto profile = profileWith ({ { "Alpha", 6 } });
    FakeGenerator gen;
    gen.failEvery = 2;                  // 4 requests, 2 fail
    const auto built = ht::buildTrials (profile, setupFor ({ "Alpha" }), gen.fn());
    CHECK (built.failedRequests == 2);
    CHECK (count (built, ht::Source::Generated) == 2);
    CHECK (count (built, ht::Source::Real) == 2);       // cut to the generated side

    FakeGenerator none;
    none.failEvery = 1;
    const auto empty = ht::buildTrials (profile, setupFor ({ "Alpha" }), none.fn());
    CHECK (empty.trials.empty());
    CHECK (empty.failedRequests == 4);
}

TEST_CASE ("summary numbers for hand-made ratings", "[app][hoertest]")
{
    ht::Built b;
    b.bands = { "A", "B" };
    const auto add = [&b] (ht::Source s, const char* band, const char* song)
    {
        ht::Trial t;
        t.source = s;
        t.band = band;
        t.song = song;
        t.firstBar = 5;
        t.barCount = 2;
        b.trials.push_back (t);
    };
    add (ht::Source::Real, "A", "Echtlied");
    add (ht::Source::Generated, "A", "");
    add (ht::Source::Real, "B", "Zweitlied");
    add (ht::Source::Generated, "B", "");
    ht::Test test (b, setupFor ({ "A", "B" }), "h");
    const auto rate = [&test] (std::size_t i, int s, int g, int p, int e, int play, const char* guess)
    {
        auto& r = test.ratings (i);
        r.score = { s, g, p, e };
        r.wouldPlay = play;
        r.guess = guess;
    };
    rate (0, 5, 4, 3, 2, 1, "A");               // real A, right
    rate (1, 3, 2, 1, 1, 0, "B");               // generated A, wrong
    rate (2, 3, 4, 5, 4, 1, ht::kDontKnow);     // real B, don't know = wrong
    rate (3, 1, 2, 3, 4, 0, "B");               // generated B, right

    const auto s = test.summarize();
    CHECK (s.chance == Catch::Approx (0.5));
    const auto R = (std::size_t) ht::Source::Real, G = (std::size_t) ht::Source::Generated;
    CHECK (s.overall.mean[R][0] == Catch::Approx (4.0));
    CHECK (s.overall.mean[R][1] == Catch::Approx (4.0));
    CHECK (s.overall.mean[R][2] == Catch::Approx (4.0));
    CHECK (s.overall.mean[R][3] == Catch::Approx (3.0));
    CHECK (s.overall.mean[G][0] == Catch::Approx (2.0));
    CHECK (s.overall.mean[G][3] == Catch::Approx (2.5));
    CHECK (s.overall.playShare[R] == Catch::Approx (1.0));
    CHECK (s.overall.playShare[G] == Catch::Approx (0.0));
    CHECK (s.overall.guessRight[R] == 1);
    CHECK (s.overall.guessAnswers[R] == 2);
    CHECK (s.overall.guessRight[G] == 1);
    CHECK (s.overall.guessAnswers[G] == 2);
    REQUIRE (s.bands.size() == 2);
    CHECK (s.bands[0].mean[R][0] == Catch::Approx (5.0));
    CHECK (s.bands[1].mean[G][0] == Catch::Approx (1.0));
    CHECK (s.bands[1].guessRight[R] == 0);
    CHECK (test.incomplete() == 0);

    const auto text = test.summaryText();
    CHECK (text.find ("Echtlied") != std::string::npos);      // reveal
    CHECK (text.find ("ab Takt 5") != std::string::npos);
    CHECK (text.find ("Zufall: 50 %") != std::string::npos);
    CHECK (text.find ("4,00") != std::string::npos);
    CHECK (text.find ("Riff 3 von 4: echt, B") != std::string::npos);
}

TEST_CASE ("unrated trials are left out of the means", "[app][hoertest]")
{
    ht::Built b;
    b.bands = { "A" };
    for (int i = 0; i < 2; ++i)
    {
        ht::Trial t;
        t.source = ht::Source::Real;
        t.band = "A";
        b.trials.push_back (t);
    }
    ht::Test test (b, setupFor ({ "A" }), "h");
    test.ratings (0).score = { 4, 4, 4, 4 };
    CHECK (test.incomplete() == 2);
    const auto s = test.summarize();
    CHECK (s.overall.mean[0][0] == Catch::Approx (4.0));
    CHECK (s.overall.mean[1][0] == Catch::Approx (-1.0));
    CHECK (s.chance < 0);
    CHECK_FALSE (test.asksBand());
}

TEST_CASE ("the json holds no riffs and no song titles", "[app][hoertest]")
{
    const auto profile = profileWith ({ { "Alpha", 4 }, { "Beta", 4 } });
    FakeGenerator gen;
    auto built = ht::buildTrials (profile, setupFor ({ "Alpha", "Beta" }), gen.fn());
    ht::Test test (std::move (built), setupFor ({ "Alpha", "Beta" }), profile.hash);
    test.ratings (0).score = { 1, 2, 3, 4 };
    test.ratings (0).wouldPlay = 1;
    test.ratings (0).guess = "Alpha";
    const auto json = test.toJson ("2026-01-02 03-04");
    const auto firstRifftext = profile.genres[0].bands[0].riffs[0].rifftext;
    CHECK (json.find (firstRifftext.substr (0, firstRifftext.find ('\n'))) == std::string::npos);
    CHECK (json.find ("Lied") == std::string::npos);
    CHECK (json.find ("rifftext") == std::string::npos);
    CHECK (json.find ("hash-123") != std::string::npos);
    const auto j = riff::Json::parse (json);
    CHECK (j["trials"].size() == 16);
    CHECK (j["settings"]["perBand"] == 4);
    const auto& t0 = j["trials"][0];
    CHECK (t0.contains ("source"));
    CHECK (t0.contains ("band"));
    CHECK (t0["ratings"]["groove"] == 2);
    CHECK (t0["wouldPlay"] == true);
    CHECK (t0["guess"] == "Alpha");
    CHECK (j["trials"][1]["wouldPlay"].is_null());
}

TEST_CASE ("results go next to the profile folder and never overwrite", "[app][hoertest]")
{
    const auto dir = freshFolder ("hoertestOut");
    const auto profileFile = dir.getChildFile ("profile").getChildFile ("profil.json");
    const auto out = ht::resultsDirFor (std::filesystem::path (profileFile.getFullPathName().toStdString()));
    CHECK (out.filename() == "hoertest");
    CHECK (out.parent_path() == std::filesystem::path (dir.getFullPathName().toStdString()));

    ht::Built b;
    ht::Test test (b, setupFor ({}), "h");
    const auto first = ht::writeResult (test, out, "2026-01-02 03-04");
    const auto second = ht::writeResult (test, out, "2026-01-02 03-04");
    REQUIRE_FALSE (first.empty());
    REQUIRE_FALSE (second.empty());
    CHECK (first != second);
    CHECK (first.filename() == "hoertest 2026-01-02 03-04.json");
    CHECK (std::filesystem::exists (first));
    CHECK (std::filesystem::exists (second));
}

TEST_CASE ("the performance has no drums and two passes", "[app][hoertest]")
{
    ht::Trial t;
    t.riff = someRiff (3);
    t.riff.bpm = 143;
    const auto p = ht::performanceFor (t);
    CHECK (p->drums.empty());
    CHECK (p->repeats == 2);
    CHECK (p->bpm == 143);
    CHECK_FALSE (p->notes.empty());
}

namespace
{
struct ViewRig : Rig
{
    explicit ViewRig (const char* folder, std::vector<std::pair<const char*, int>> bands = { { "Alpha", 6 }, { "Beta", 6 } })
        : dir (freshFolder (folder)), profile (profileWith (std::move (bands)))
    {
        ctx.profile = profile;
        ctx.genre = "thrash";
        ctx.signature = 1.2;
        ctx.distance = 0.3;
        ctx.seed = 5;
        ctx.generator = gen.fn();
        ctx.resultsDir = std::filesystem::path (dir.getFullPathName().toStdString()) / "hoertest";
        ctx.timestamp = [] { return std::string ("2026-05-06 07-08"); };
        ctx.player.play = [this] (std::shared_ptr<const riff::Performance> p, int bpm)
        {
            ++plays;
            lastBpm = bpm;
            lastPerformance = std::move (p);
            isPlaying = true;
        };
        ctx.player.stop = [this] { ++stops; isPlaying = false; };
        ctx.player.playing = [this] { return isPlaying; };
    }

    std::unique_ptr<ListeningTestView> view()
    {
        auto v = std::make_unique<ListeningTestView> (ctx);
        v->setSize (640, 640);
        return v;
    }

    juce::File dir;
    riff::style::StyleProfile profile;
    FakeGenerator gen;
    ht::Context ctx;
    int plays = 0, stops = 0, lastBpm = 0;
    bool isPlaying = false;
    std::shared_ptr<const riff::Performance> lastPerformance;
};

void rateAll (ListeningTestView& v, juce::Component& root, int score, bool yes)
{
    for (int c = 0; c < ht::kCriteria; ++c)
        click (get<AppButton> (root, "ltScore" + juce::String (c) + "_" + juce::String (score)));
    click (get<AppButton> (root, yes ? "ltYes" : "ltNo"));
    (void) v;
}
}

TEST_CASE ("the test window runs from setup to summary", "[app][hoertest][ui]")
{
    ViewRig r ("hoertestView");
    auto v = r.view();
    REQUIRE (v->page() == ListeningTestView::Page::Setup);
    CHECK (v->shownText().contains ("Alpha"));
    CHECK (v->shownText().contains ("Beta"));

    // Deselect Beta: single band, no band question.
    click (get<AppButton> (*v, "ltBand1"));
    click (get<AppButton> (*v, "ltStart"));
    REQUIRE (v->page() == ListeningTestView::Page::Trial);
    REQUIRE (v->test() != nullptr);
    CHECK (v->test()->size() == 8);
    CHECK_FALSE (v->test()->asksBand());
    CHECK_FALSE (get<juce::ComboBox> (*v, "ltGuess").isVisible());
    CHECK (r.gen.seeds.front() == 5);

    for (std::size_t i = 0; i < v->test()->size(); ++i)
    {
        CHECK (get<TextLabel> (*v, "ltTrialLabel").text() == juce::String ("Riff ") + juce::String ((int) i + 1) + " von 8");
        click (get<AppButton> (*v, "ltPlay"));
        CHECK (r.isPlaying);
        CHECK (r.lastBpm == v->test()->trial (i).riff.bpm);
        rateAll (*v, *v, 1 + (int) i % 5, i % 2 == 0);
        if (i + 1 < v->test()->size())
            click (get<AppButton> (*v, "ltNext"));
    }
    CHECK (r.plays == 8);
    CHECK (r.stops >= 7);               // every change of the trial stops the sound
    // ratings can be changed before "Auswerten"
    click (get<AppButton> (*v, "ltBack"));
    click (get<AppButton> (*v, "ltScore0_5"));
    CHECK (v->test()->ratings (6).score[0] == 5);
    CHECK (v->test()->incomplete() == 0);

    click (get<AppButton> (*v, "ltEvaluate"));
    REQUIRE (v->page() == ListeningTestView::Page::Summary);
    auto& summary = get<juce::TextEditor> (*v, "ltSummary");
    CHECK (summary.isReadOnly());
    CHECK (summary.getText().contains ("Aufdeckung"));
    CHECK (summary.getText().contains ("Lied Alpha"));
    REQUIRE_FALSE (v->savedTo().empty());
    CHECK (std::filesystem::exists (v->savedTo()));
    CHECK (juce::String (v->savedTo().filename().string()) == "hoertest 2026-05-06 07-08.json");
    CHECK (readAll (v->savedTo()).find ("rifftext") == std::string::npos);
}

TEST_CASE ("the trial page shows nothing about the source", "[app][hoertest][ui]")
{
    ViewRig r ("hoertestLeak");
    auto v = r.view();
    click (get<AppButton> (*v, "ltStart"));
    REQUIRE (v->page() == ListeningTestView::Page::Trial);
    CHECK (v->test()->asksBand());
    for (std::size_t i = 0; i < v->test()->size(); ++i)
    {
        const auto text = v->shownText();
        INFO (text.toStdString());
        CHECK (text.contains ("Riff " + juce::String ((int) i + 1) + " von 16"));
        CHECK_FALSE (text.contains ("Lied"));
        CHECK_FALSE (text.containsIgnoreCase ("echt"));
        CHECK_FALSE (text.containsIgnoreCase ("erzeugt"));
        CHECK_FALSE (text.containsIgnoreCase ("generated"));
        CHECK_FALSE (text.contains ("Takt "));
        CHECK_FALSE (text.contains (".json"));
        // the band question lists the bands in the test and "weiß nicht"
        auto& guess = get<juce::ComboBox> (*v, "ltGuess");
        CHECK (guess.getNumItems() == 3);
        CHECK (guess.isVisible());
        if (i + 1 < v->test()->size())
            click (get<AppButton> (*v, "ltNext"));
    }
    // answering the band question reaches the ratings
    auto& guess = get<juce::ComboBox> (*v, "ltGuess");
    guess.setSelectedId (2, juce::sendNotificationSync);
    CHECK (v->test()->ratings (15).guess == v->test()->bands()[1]);
    guess.setSelectedId (3, juce::sendNotificationSync);
    CHECK (v->test()->ratings (15).guess == ht::kDontKnow);
    click (get<AppButton> (*v, "ltBack"));
    CHECK (get<juce::ComboBox> (*v, "ltGuess").getSelectedId() == 0);
    click (get<AppButton> (*v, "ltNext"));
    CHECK (get<juce::ComboBox> (*v, "ltGuess").getSelectedId() == 3);
}

TEST_CASE ("a test without any pair stays on the setup page", "[app][hoertest][ui]")
{
    ViewRig r ("hoertestNone");
    r.gen.failEvery = 1;
    r.ctx.generator = r.gen.fn();
    auto v = r.view();
    click (get<AppButton> (*v, "ltStart"));
    CHECK (v->page() == ListeningTestView::Page::Setup);
    CHECK (get<TextLabel> (*v, "ltMessage").text().isNotEmpty());
    CHECK (v->test() == nullptr);
}

TEST_CASE ("the style area opens the listening test with its values", "[app][hoertest][ui]")
{
    const auto dir = freshFolder ("hoertestMain");
    Rig r;
    AppSettings settings;
    const auto profile = profileWith ({ { "Alpha", 5 }, { "Beta", 5 } });
    const auto file = dir.getChildFile ("profile").getChildFile ("profil.json");
    file.getParentDirectory().createDirectory();
    REQUIRE (file.replaceWithText (juce::String::fromUTF8 (riff::style::profileToJson (profile).c_str())));
    settings.profilePath = file.getFullPathName();
    auto owned = std::make_unique<FakeDialogs>();
    auto* dialogs = owned.get();
    MainComponent main (r.session, r.engine, settings, std::move (owned));
    main.setSize (1280, 800);
    get<AppButton> (main, "styleHeader").onClick();
    main.setStyleGenerator ([] (const riff::style::StyleProfile&, const riff::style::StyleRequest&) { return riff::style::StyleResult {}; });

    click (get<AppButton> (main, "styleListening"));
    REQUIRE (dialogs->listeningShown == 1);
    CHECK (dialogs->lastTest.genre == "thrash");
    CHECK (dialogs->lastTest.signature == Catch::Approx (1.0));
    CHECK (dialogs->lastTest.profile.hash == "hash-123");
    CHECK (dialogs->lastTest.resultsDir.filename() == "hoertest");
    CHECK (dialogs->lastTest.resultsDir.parent_path() == std::filesystem::path (dir.getFullPathName().toStdString()));
    CHECK (dialogs->lastTest.generator != nullptr);
    CHECK (dialogs->lastTest.player.play != nullptr);
}

TEST_CASE ("the listening test plays with automatic voice and fixed space, then restores the settings", "[app][hoertest][ui]")
{
    const auto dir = freshFolder ("hoertestTone");
    Rig r;
    AppSettings settings;
    settings.toneMode = 1;      // the user wants distorted everywhere
    settings.space = 0.9f;
    const auto profile = profileWith ({ { "Alpha", 5 }, { "Beta", 5 } });
    const auto file = dir.getChildFile ("profile").getChildFile ("profil.json");
    file.getParentDirectory().createDirectory();
    REQUIRE (file.replaceWithText (juce::String::fromUTF8 (riff::style::profileToJson (profile).c_str())));
    settings.profilePath = file.getFullPathName();
    auto owned = std::make_unique<FakeDialogs>();
    auto* dialogs = owned.get();
    MainComponent main (r.session, r.engine, settings, std::move (owned));
    main.setSize (1280, 800);
    get<AppButton> (main, "styleHeader").onClick();
    main.setStyleGenerator ([] (const riff::style::StyleProfile&, const riff::style::StyleRequest&) { return riff::style::StyleResult {}; });
    click (get<AppButton> (main, "styleListening"));
    REQUIRE (dialogs->listeningShown == 1);

    // A let-ring texture is clean under Automatisch; the user's fixed "Verzerrt" must not matter during the test.
    auto ring = perftest::band();
    for (auto& n : ring.notes)
        n.artic = riff::LetRing;
    auto& seq = r.engine.sequencer();
    applySound (settings, seq);
    auto& player = dialogs->lastTest.player;
    player.play (std::make_shared<const riff::Performance> (ring), 120);
    CHECK (seq.cleanTone());
    player.stop();
    CHECK_FALSE (seq.cleanTone());      // the user's fixed choice is back
}

TEST_CASE ("screenshots of the listening test", "[app][screenshot][hoertest]")
{
    ViewRig r ("hoertestShot");
    auto v = r.view();
    savePng (snapshot (*v, 640, 640), "hoertest-setup");
    click (get<AppButton> (*v, "ltStart"));
    click (get<AppButton> (*v, "ltScore0_4"));
    click (get<AppButton> (*v, "ltScore1_2"));
    click (get<AppButton> (*v, "ltYes"));
    get<juce::ComboBox> (*v, "ltGuess").setSelectedId (1, juce::sendNotificationSync);
    savePng (snapshot (*v, 640, 640), "hoertest-trial");
    for (std::size_t i = 0; i < v->test()->size(); ++i)
    {
        v->test()->ratings (i).score = { 1 + (int) i % 5, 3, 4, 2 };
        v->test()->ratings (i).wouldPlay = (int) i % 2;
        v->test()->ratings (i).guess = v->test()->bands()[i % 2];
    }
    click (get<AppButton> (*v, "ltEvaluate"));
    savePng (snapshot (*v, 640, 640), "hoertest-summary");
}
