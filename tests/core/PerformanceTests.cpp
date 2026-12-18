#include <catch2/catch_test_macros.hpp>

#include "riffcore/Performance.h"
#include "riffcore/RiffText.h"

using namespace riff;

namespace
{
Riff parse (const std::string& bars)
{
    std::vector<RiffTextError> errors;
    auto r = parseRiffText ("tuning: E2 A2 D3 G3 B3 E4\nbpm: 120\n" + bars + "\n", errors);
    for (const auto& e : errors)
        UNSCOPED_INFO (e.line << ": " << e.message);
    REQUIRE (r.has_value());
    return *r;
}

const char* kGallop = "4/4 | 8:6/0m 16:6/0m 16:6/0m 8:6/0m 16:6/0m 16:6/0m 8:6/0m 16:6/0m 16:6/0m 8:6/0m 16:6/0m 16:6/0m |";
}

TEST_CASE ("performance: repeats shift the events", "[performance]")
{
    const auto p = buildPerformance (parse (kGallop), Params {}, 2, 1);
    CHECK (p.notes.size() == 24);
    CHECK (p.totalLength() == 53760);
    CHECK (p.bars.size() == 2);
    CHECK (p.bars[1].start == 26880);
    CHECK (p.notes[12].on == 26880);
    CHECK (p.bpm == 120);
}

TEST_CASE ("performance: velocities by marking", "[performance]")
{
    const auto p = buildPerformance (parse ("4/4 | 4:6/0m 4:6/0> 4:6/0x 4:6/0 |"), Params {}, 1, 1);
    REQUIRE (p.notes.size() == 4);
    CHECK (p.notes[0].velocity == 84);
    CHECK (p.notes[1].velocity == 118);
    CHECK (p.notes[2].velocity == 60);
    CHECK (p.notes[3].velocity == 100);
}

TEST_CASE ("performance: staccato eighth ends after 1680 ticks", "[performance]")
{
    const auto p = buildPerformance (parse ("4/4 | 8:6/0. #23520:r |"), Params {}, 1, 1);
    REQUIRE (p.notes.size() == 1);
    CHECK (p.notes[0].off - p.notes[0].on == 1680);
}

TEST_CASE ("performance: notes on one string never overlap", "[performance]")
{
    Params params;
    params.rhythm.swingPermille = 1000;
    params.rhythm.humanizeTicks = 210;
    const auto p = buildPerformance (parse ("4/4 | 8:6/0 8:6/0 8:6/0 8:6/0 8:6/0 8:6/0 8:6/0 8:6/0 |"), params, 2, 3);
    for (std::size_t i = 0; i < p.notes.size(); ++i)
        for (std::size_t j = i + 1; j < p.notes.size(); ++j)
            if (p.notes[i].string == p.notes[j].string)
                CHECK (p.notes[i].off <= p.notes[j].on);
}

TEST_CASE ("performance: event without notes sounds the pedal string muted", "[performance]")
{
    const auto p = buildPerformance (parse ("4/4 | 4:x #20160:r |"), Params {}, 1, 1);
    REQUIRE (p.notes.size() == 1);
    CHECK (p.notes[0].midi == 40);
    CHECK ((p.notes[0].artic & PalmMute) != 0);
    CHECK (p.notes[0].velocity == 84);
}

TEST_CASE ("performance: swing moves odd units back", "[performance]")
{
    Params params;
    params.rhythm.swingPermille = 1000;
    params.rhythm.swingUnit = kEighth;
    const auto p = buildPerformance (parse ("4/4 | 8:6/0 8:6/0 8:6/0 #16800:r |"), params, 1, 1);
    REQUIRE (p.notes.size() == 3);
    CHECK (p.notes[0].on == 0);
    CHECK (p.notes[1].on == 4480);
    CHECK (p.notes[2].on == 6720);
}

TEST_CASE ("performance: swing also moves drums", "[performance]")
{
    Params params;
    params.rhythm.swingPermille = 1000;
    const auto p = buildPerformance (parse ("4/4 | 1:6/0 |\ndrums: K@0 H@3360"), params, 1, 1);
    REQUIRE (p.drums.size() == 2);
    CHECK (p.drums[1].on == 4480);
}

TEST_CASE ("performance: humanisation is bounded, ordered and seeded", "[performance]")
{
    Params params;
    params.rhythm.humanizeTicks = 70;
    params.rhythm.humanizeVelocity = 5;
    const auto riff = parse (kGallop);
    const auto plain = buildPerformance (riff, Params {}, 2, 1);
    const auto a = buildPerformance (riff, params, 2, 7);
    const auto b = buildPerformance (riff, params, 2, 7);
    const auto c = buildPerformance (riff, params, 2, 8);
    REQUIRE (a.notes.size() == plain.notes.size());
    bool same = true, differs = false;
    for (std::size_t i = 0; i < a.notes.size(); ++i)
    {
        CHECK (std::abs (a.notes[i].on - plain.notes[i].on) <= 70);
        CHECK (a.notes[i].on >= 0);
        if (i > 0)
            CHECK (a.notes[i].on >= a.notes[i - 1].on);
        same = same && a.notes[i].on == b.notes[i].on && a.notes[i].velocity == b.notes[i].velocity;
        differs = differs || a.notes[i].on != c.notes[i].on || a.notes[i].velocity != c.notes[i].velocity;
    }
    CHECK (same);
    CHECK (differs);
}

TEST_CASE ("performance: without swing and humanisation times are the model's", "[performance]")
{
    const auto riff = parse (kGallop);
    const auto p = buildPerformance (riff, Params {}, 1, 99);
    for (const auto& n : p.notes)
    {
        const auto& e = riff.events[static_cast<std::size_t> (n.eventIndex)];
        CHECK (n.on == e.onset);
        CHECK (n.off == e.onset + e.duration);
    }
}

TEST_CASE ("performance: General MIDI drum notes", "[performance]")
{
    CHECK (gmDrumNote (DrumVoice::Kick) == 36);
    CHECK (gmDrumNote (DrumVoice::Snare) == 38);
    CHECK (gmDrumNote (DrumVoice::HatClosed) == 42);
    CHECK (gmDrumNote (DrumVoice::Crash) == 49);
}

TEST_CASE ("performance: harmonics sound at the pitch of their node", "[performance]")
{
    const auto p = buildPerformance (parse ("4/4 | 8:6/12o 8:6/7o 8:5/5o 8:6/3o 8:5/5to 8:6/0o 4:6/12 |"), Params {}, 1, 1);
    REQUIRE (p.notes.size() == 7);
    CHECK (p.notes[0].midi == 52);    // octave
    CHECK (p.notes[1].midi == 59);    // octave + fifth
    CHECK (p.notes[2].midi == 69);    // two octaves over A2
    CHECK (p.notes[3].midi == 55);    // no natural node: an octave over the fretted note
    CHECK (p.notes[4].midi == 62);    // tapped: an octave over the fretted note
    CHECK (p.notes[5].midi == 40);    // open string: unchanged
    CHECK (p.notes[6].midi == 52);    // without the mark the fretted pitch
}

TEST_CASE ("performance: let ring sounds until the string is struck again or the riff ends", "[performance]")
{
    const auto ring = buildPerformance (parse ("4/4 | 8:6/0l 8:5/2l 2:4/2l 4:6/3 |"), Params {}, 2, 1);
    const auto dry = buildPerformance (parse ("4/4 | 8:6/0 8:5/2 2:4/2 4:6/3 |"), Params {}, 1, 1);
    REQUIRE (ring.notes.size() == 8);
    CHECK (ring.notes[0].off == 3 * kQuarter);                 // next note on string 6 at beat 4
    CHECK (ring.notes[1].off == ring.riffLength);              // rings to the end of the first repeat
    CHECK (ring.notes[2].off == ring.riffLength);
    CHECK (ring.notes[5].off == 2 * ring.riffLength);
    CHECK (dry.notes[1].off == dry.notes[1].on + kEighth);
}

TEST_CASE ("performance: the texture chooses clean or distorted", "[performance]")
{
    CHECK (prefersCleanTone (buildPerformance (parse ("4/4 | 8:6/0l 8:4/2l 8:3/2l 8:2/0l 8:3/2l 8:4/2l 4:5/2l |"), Params {}, 1, 1)));
    CHECK (prefersCleanTone (buildPerformance (parse ("4/4 | 8:2/12o 8:3/12o 8:4/12o 8:2/7o 2:1/0 |"), Params {}, 1, 1)));
    CHECK_FALSE (prefersCleanTone (buildPerformance (parse (kGallop), Params {}, 1, 1)));
    CHECK_FALSE (prefersCleanTone (buildPerformance (parse ("4/4 | 8:6/0m 8:6/0ml 8:6/0m 8:6/0m 8:6/0ml 8:6/0m 4:6/3 |"), Params {}, 1, 1)));
    CHECK_FALSE (prefersCleanTone (Performance {}));
}
