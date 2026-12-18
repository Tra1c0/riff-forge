#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <set>

#include "riffcore/RiffText.h"
#include "riffimport/Corpus.h"
#include "riffimport/Features.h"
#include "riffimport/Profile.h"
#include "riffimport/StyleGenerate.h"
#include "SyntheticCorpus.h"

using namespace riff;
using namespace riff::style;
using namespace riff::test;

namespace
{
/** Profile of the self-made two-band corpus, built once. */
const StyleProfile& profile()
{
    static const StyleProfile p = [] {
        TempCorpus c;
        for (int i = 0; i < 6; ++i)
        {
            c.song ("Metal", "Chug", "Song " + std::to_string (i), chug (i + 2));
            c.song ("Metal", "Hell", "Song " + std::to_string (i), chords (i + 5));
        }
        import::importCorpus (c.path);
        return buildProfile (c.path);
    }();
    return p;
}

StyleRequest request (const std::string& band, std::uint64_t seed = 1)
{
    StyleRequest r;
    r.genre = "Metal";
    r.band = band;
    r.seed = seed;
    return r;
}

bool mentions (const StyleRiff& r, const std::string& what)
{
    return std::any_of (r.explanation.begin(), r.explanation.end(),
                        [&] (const std::string& l) { return l.find (what) != std::string::npos; });
}
}

TEST_CASE ("style generate: unknown genre, band, type and bad settings are reported", "[stylegen]")
{
    auto r = request ("Chug");
    r.genre = "Jazz";
    CHECK_FALSE (generateFromProfile (profile(), r).ok);
    r = request ("Niemand");
    const auto res = generateFromProfile (profile(), r);
    REQUIRE_FALSE (res.ok);
    CHECK (res.problems.front().find ("Niemand") != std::string::npos);
    r = request ("Chug");
    r.type = 7;
    CHECK_FALSE (generateFromProfile (profile(), r).ok);
    r = request ("Chug");
    r.signature = 2.5;
    CHECK_FALSE (generateFromProfile (profile(), r).ok);
}

TEST_CASE ("style generate: a chug riff in the band's frame and vocabulary", "[stylegen]")
{
    const auto res = generateFromProfile (profile(), request ("Chug"));
    REQUIRE (res.ok);
    const auto& riff = res.best.riff;
    CHECK (checkInvariants (riff).empty());
    REQUIRE (! riff.events.empty());
    CHECK (riff.length() % kWhole == 0);
    CHECK (riff.instrument == standardTuning (6));
    for (const auto& e : riff.events)
    {
        CHECK (e.onset >= 0);
        CHECK (e.onset + e.duration <= riff.length());
        // The chug band plays single notes only, no ringing chords, no legato.
        CHECK (e.notes.size() == 1);
        CHECK ((e.artic & (LetRing | HammerOn | PullOff | Tap | Bend)) == 0);
        for (const auto& n : e.notes)
        {
            CHECK (n.string >= 0);
            CHECK (n.fret >= 0);
        }
    }
    const auto f = measureRiff (riff, true, 4, 0);
    for (const auto& [k, w] : f.groups.at ("dauer").counts)
        CHECK ((k == "16" || k == "8" || k == "4"));
    CHECK (res.best.longestCopy <= 5);
    CHECK (res.best.overlap <= 0.6);
    CHECK (mentions (res.best, "Kopierschutz"));
    CHECK (mentions (res.best, "Rahmen aus"));
    CHECK (mentions (res.best, "Vokabular geschlossen"));
}

TEST_CASE ("style generate: a light style gets no syncopation and no palm mute", "[stylegen]")
{
    for (std::uint64_t seed = 1; seed <= 4; ++seed)
    {
        const auto res = generateFromProfile (profile(), request ("Hell", seed));
        REQUIRE (res.ok);
        const auto f = measureRiff (res.best.riff, true, 4, 0);
        for (const auto& [k, w] : f.groups.at ("position").counts)
            CHECK ((k == "schlag" || k == "achtel"));
        for (const auto& [k, w] : f.groups.at ("dauer").counts)
            CHECK ((k == "8" || k == "4"));
        for (const auto& e : res.best.riff.events)
            CHECK ((e.artic & PalmMute) == 0);
    }
}

TEST_CASE ("style generate: deterministic per seed, seeds differ", "[stylegen]")
{
    const auto a = generateFromProfile (profile(), request ("Chug", 3));
    const auto b = generateFromProfile (profile(), request ("Chug", 3));
    REQUIRE (a.ok);
    REQUIRE (b.ok);
    CHECK (a.best.riff == b.best.riff);
    CHECK (a.best.explanation == b.best.explanation);
    std::set<std::string> seen;
    for (std::uint64_t s = 1; s <= 6; ++s)
    {
        const auto r = generateFromProfile (profile(), request ("Chug", s));
        REQUIRE (r.ok);
        seen.insert (printRiffText (r.best.riff, false));
    }
    CHECK (seen.size() >= 3);
}

TEST_CASE ("style generate: the copy guard holds at a tight limit or says why nothing came out", "[stylegen]")
{
    auto r = request ("Chug");
    r.maxCopy = 3;
    const auto res = generateFromProfile (profile(), r);
    if (res.ok)
    {
        CHECK (res.best.longestCopy <= 3);
        for (const auto& o : res.others)
            CHECK (o.longestCopy <= 3);
    }
    else
        CHECK (res.problems.size() >= 2);
}

TEST_CASE ("style generate: signature below 1 opens the genre vocabulary, unlocks are named", "[stylegen]")
{
    auto r = request ("Hell");
    r.signature = 0.3;
    r.unlock = { "technik:m" };
    const auto res = generateFromProfile (profile(), r);
    REQUIRE (res.ok);
    CHECK (mentions (res.best, "Band und Genre"));
    CHECK (mentions (res.best, "Freigeschaltet: technik:m"));
}
