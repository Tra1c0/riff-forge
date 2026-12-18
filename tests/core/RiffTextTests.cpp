#include <catch2/catch_test_macros.hpp>
#include <string>
#include <vector>

#include "riffcore/RiffText.h"

using namespace riff;

namespace
{
const std::string kHead = "tuning: E2 A2 D3 G3 B3 E4\nbpm: 180\n";
const std::string kBar44 = "4/4 | 8:6/0m 16:6/0m 16:6/0m 8:5/2+4/4> 8:6/0m 4:6/1m 4:r |\n";
const std::string kBar78 = "7/8 | 8:x 8:x 4:x 8d:x 16:x 8:r |\n";
const std::string kDrums = "drums: K@0 H@0 S@6720\n";

std::optional<Riff> parse (const std::string& text, std::vector<RiffTextError>& errors)
{
    errors.clear();
    return parseRiffText (text, errors);
}
}

TEST_CASE ("rifftext parses the 4/4 example", "[rifftext]")
{
    std::vector<RiffTextError> errors;
    const auto r = parse (kHead + kBar44, errors);
    REQUIRE (errors.empty());
    REQUIRE (r.has_value());
    REQUIRE (r->bpm == 180);
    REQUIRE (r->instrument.openMidi == std::vector<int> { 40, 45, 50, 55, 59, 64 });
    REQUIRE (r->length() == 26880);
    REQUIRE (r->events.size() == 6);
    REQUIRE ((r->events[0].artic & PalmMute) != 0);
    REQUIRE (r->events[0].notes.size() == 1);
    REQUIRE (r->events[0].notes[0].midi == 40);
    REQUIRE (r->events[0].notes[0].string == 0);
    REQUIRE (r->events[0].notes[0].fret == 0);
    REQUIRE (r->events[3].notes.size() == 2);
    REQUIRE (r->events[3].notes[0].midi == 47);
    REQUIRE (r->events[3].notes[1].midi == 54);
    REQUIRE ((r->events[3].artic & Accent) != 0);
    REQUIRE (r->events[3].onset == 6720);
    REQUIRE (r->events[5].onset == 13440);
    REQUIRE (r->events[5].duration == 6720);
    REQUIRE (checkInvariants (*r).empty());
}

TEST_CASE ("rifftext parses a 7/8 bar of pitchless attacks", "[rifftext]")
{
    std::vector<RiffTextError> errors;
    const auto r = parse (kHead + kBar78, errors);
    REQUIRE (errors.empty());
    REQUIRE (r.has_value());
    REQUIRE (r->events.size() == 5);
    for (const auto& e : r->events)
        REQUIRE (e.notes.empty());
    REQUIRE (r->length() == 23520);
    REQUIRE (r->events[3].duration == 5040);
}

TEST_CASE ("rifftext parses mixed meters and drums", "[rifftext]")
{
    std::vector<RiffTextError> errors;
    const auto r = parse (kHead + kBar44 + kBar78 + kDrums, errors);
    REQUIRE (errors.empty());
    REQUIRE (r.has_value());
    REQUIRE (r->bars.size() == 2);
    REQUIRE (r->bars[1].start == 26880);
    REQUIRE (r->length() == 50400);
    REQUIRE (r->drums.size() == 3);
    REQUIRE (r->drums[0].voice == DrumVoice::Kick);
    REQUIRE (r->drums[1].voice == DrumVoice::HatClosed);
    REQUIRE (r->drums[2].voice == DrumVoice::Snare);
    REQUIRE (r->drums[2].onset == 6720);
    REQUIRE (r->drums[2].velocity == 100);
}

TEST_CASE ("rifftext several bars on one line and drum velocity", "[rifftext]")
{
    std::vector<RiffTextError> errors;
    const auto r = parse (kHead + "4/4 | 1:6/0 | 2:6/0 2:r |\ndrums: C@0/127 K@6720/80\n", errors);
    REQUIRE (errors.empty());
    REQUIRE (r.has_value());
    REQUIRE (r->bars.size() == 2);
    REQUIRE (r->events.size() == 2);
    REQUIRE (r->events[1].onset == 26880);
    REQUIRE (r->drums[0].voice == DrumVoice::Crash);
    REQUIRE (r->drums[0].velocity == 127);
    REQUIRE (r->drums[1].velocity == 80);
}

TEST_CASE ("rifftext marks and strokes", "[rifftext]")
{
    std::vector<RiffTextError> errors;
    const auto r = parse (kHead + "4/4 | 4:6/0m>.xshpb*tlod 4:5/3u 4:x> 4:r |\n", errors);
    REQUIRE (errors.empty());
    REQUIRE (r.has_value());
    const std::uint16_t all = PalmMute | Accent | Staccato | Dead | SlideIn | HammerOn | PullOff | Bend | Pinch | Tap | LetRing | Harmonic;
    REQUIRE (r->events[0].artic == all);
    REQUIRE (r->events[0].stroke == Stroke::Down);
    REQUIRE (r->events[1].stroke == Stroke::Up);
    REQUIRE (r->events[2].artic == Accent);
}

TEST_CASE ("rifftext round trips the example in normal form", "[rifftext]")
{
    std::vector<RiffTextError> errors;
    const std::string text = kHead + kBar44 + kBar78 + kDrums;
    const auto r = parse (text, errors);
    REQUIRE (r.has_value());
    REQUIRE (printRiffText (*r) == text);
    REQUIRE (printRiffText (*r, false) == kHead + kBar44 + kBar78);

    const auto again = parse (printRiffText (*r), errors);
    REQUIRE (again.has_value());
    REQUIRE (again->events == r->events);
    REQUIRE (again->bars == r->bars);
}

TEST_CASE ("rifftext bar sum must match the meter", "[rifftext]")
{
    std::vector<RiffTextError> errors;
    // 7 x 3360 + 1680 = 25200 instead of 26880
    const auto r = parse (kHead + "\n4/4 | 8:6/0 8:6/0 8:6/0 8:6/0 8:6/0 8:6/0 8:6/0 16:6/0 |\n", errors);
    REQUIRE_FALSE (r.has_value());
    REQUIRE (errors.size() == 1);
    REQUIRE (errors[0].line == 4);
}

TEST_CASE ("rifftext rejects strings and frets outside the instrument", "[rifftext]")
{
    std::vector<RiffTextError> errors;
    REQUIRE_FALSE (parse (kHead + "4/4 | 8:9/0 8:6/0 4:r 2:r |\n", errors).has_value());
    REQUIRE (errors.size() == 1);
    REQUIRE (errors[0].line == 3);
    REQUIRE_FALSE (parse (kHead + "4/4 | 8:0/0 8:6/0 4:r 2:r |\n", errors).has_value());
    REQUIRE_FALSE (parse (kHead + "4/4 | 8:6/25 8:6/0 4:r 2:r |\n", errors).has_value());
    REQUIRE_FALSE (parse (kHead + "4/4 | 8:6/0+6/1 8:6/0 4:r 2:r |\n", errors).has_value());
}

TEST_CASE ("rifftext rejects malformed input with a line number", "[rifftext]")
{
    std::vector<RiffTextError> errors;
    REQUIRE_FALSE (parse ("bpm: 120\n4/4 | 1:r |\n", errors).has_value());          // no tuning
    REQUIRE_FALSE (errors.empty());
    REQUIRE_FALSE (parse ("tuning: E2 A2 D3 G3 B3 E4\n4/4 | 1:r |\n", errors).has_value());   // no bpm
    REQUIRE_FALSE (parse ("tuning: E2 A2 D3 G3 B3 E4\nbpm: 120\n", errors).has_value());      // no bars
    REQUIRE_FALSE (parse ("tuning: H2\nbpm: 120\n4/4 | 1:r |\n", errors).has_value());
    REQUIRE (errors[0].line == 1);
    REQUIRE_FALSE (parse (kHead + "4/4 | 1:q |\n", errors).has_value());
    REQUIRE_FALSE (parse (kHead + "4/4 | 7:r |\n", errors).has_value());
    REQUIRE_FALSE (parse (kHead + "4/4 | 1:6/0y |\n", errors).has_value());
    REQUIRE_FALSE (parse (kHead + "4/4 | 1:6/0>m |\n", errors).has_value());          // wrong order
    REQUIRE_FALSE (parse (kHead + "4/4 | 4:r 4:~ 2:r |\n", errors).has_value());      // ~ not at bar start
    REQUIRE_FALSE (parse (kHead + "4/4 | 1:~ |\n", errors).has_value());              // nothing to continue
    REQUIRE_FALSE (parse (kHead + "3/16 | 1:r |\n", errors).has_value());
    REQUIRE_FALSE (parse (kHead + "4/4 8:r\n", errors).has_value());
    REQUIRE_FALSE (parse (kHead + "4/4 | 1:r\n", errors).has_value());
    REQUIRE_FALSE (parse (kHead + "4/4 | 1:r |\ndrums: X@0\n", errors).has_value());
    REQUIRE_FALSE (parse (kHead + "4/4 | 1:r |\ndrums: K@69993\n", errors).has_value());
    REQUIRE_FALSE (parse (kHead + "4/4 | 1:r |\nnonsense\n", errors).has_value());
    REQUIRE_FALSE (parse ("", errors).has_value());
    REQUIRE_FALSE (parse ("\xff\x00|:~@", errors).has_value());
}

TEST_CASE ("rifftext joins a note across the bar line", "[rifftext]")
{
    std::vector<RiffTextError> errors;
    const auto r = parse (kHead + "4/4 | 4:6/0 4:r 4:r 8:6/0 8:6/2 |\n4/4 | 4d:~ 2:r 8:6/3 |\n", errors);
    REQUIRE (errors.empty());
    REQUIRE (r.has_value());
    REQUIRE (r->events.size() == 4);
    REQUIRE (r->events[2].onset == 23520);
    REQUIRE (r->events[2].duration == 3360 + 10080);
    REQUIRE (r->events[2].notes[0].fret == 2);
    REQUIRE (checkInvariants (*r).empty());
}

TEST_CASE ("rifftext prints a note across the bar line as a tie token", "[rifftext]")
{
    Riff r;
    r.instrument = standardTuning (6);
    r.bpm = 140;
    r.bars = { Bar { { 4, 4 }, 0 }, Bar { { 4, 4 }, 26880 } };
    Event e;
    e.onset = 23520;
    e.duration = 13440;
    e.notes = { Note { 40, 0, 0 } };
    r.events = { e };
    REQUIRE (checkInvariants (r).empty());

    const std::string text = printRiffText (r);
    REQUIRE (text == "tuning: E2 A2 D3 G3 B3 E4\nbpm: 140\n"
                     "4/4 | #23520:r 8:6/0 |\n"
                     "4/4 | 4d:~ #16800:r |\n");
    std::vector<RiffTextError> errors;
    const auto back = parse (text, errors);
    REQUIRE (back.has_value());
    REQUIRE (back->events == r.events);
}

TEST_CASE ("rifftext prints other tunings and string counts", "[rifftext]")
{
    std::vector<RiffTextError> errors;
    const std::string text = "tuning: B1 E2 A2 D3 G3 B3 E4\nbpm: 100\n4/4 | 4:7/0m 4:1/3 2:r |\n";
    const auto r = parse (text, errors);
    REQUIRE (r.has_value());
    REQUIRE (r->events[0].notes[0].string == 0);
    REQUIRE (r->events[0].notes[0].midi == 35);
    REQUIRE (r->events[1].notes[0].string == 6);
    REQUIRE (r->events[1].notes[0].midi == 67);
    REQUIRE (printRiffText (*r) == text);
}

TEST_CASE ("rifftext every accepted result passes the invariants", "[rifftext]")
{
    std::vector<RiffTextError> errors;
    const std::string inputs[] = { kHead + kBar44, kHead + kBar78, kHead + kBar44 + kBar78 + kDrums,
                                   kHead + "5/4 | 4d:6/0 4d:6/1 4:r 4:r |\n" };
    for (const auto& in : inputs)
    {
        const auto r = parse (in, errors);
        REQUIRE (r.has_value());
        REQUIRE (checkInvariants (*r).empty());
    }
}
