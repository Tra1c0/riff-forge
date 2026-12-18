#include <catch2/catch_test_macros.hpp>

#include "../support/GenreChecks.h"
#include "riffcore/MusicXml.h"
#include "riffcore/RiffText.h"

using namespace riff;

namespace
{
Riff parse (const std::string& text)
{
    std::vector<RiffTextError> errors;
    auto r = parseRiffText (text, errors);
    for (const auto& e : errors)
        UNSCOPED_INFO (e.line << ": " << e.message);
    REQUIRE (r.has_value());
    return *r;
}

Riff parseStd (const std::string& bars)
{
    return parse ("tuning: E2 A2 D3 G3 B3 E4\nbpm: 120\n" + bars + "\n");
}

std::size_t count (const std::string& s, const std::string& what)
{
    std::size_t n = 0;
    for (auto p = s.find (what); p != std::string::npos; p = s.find (what, p + what.size()))
        ++n;
    return n;
}

/** Text between <tag> and </tag> starting at pos, or "" if absent. */
std::string inner (const std::string& s, const std::string& tag, std::size_t pos = 0, std::size_t* end = nullptr)
{
    const auto a = s.find ("<" + tag + ">", pos);
    if (a == std::string::npos)
        return {};
    const auto from = a + tag.size() + 2;
    const auto b = s.find ("</" + tag + ">", from);
    if (end != nullptr)
        *end = b;
    return s.substr (from, b - from);
}

std::vector<std::string> blocks (const std::string& s, const std::string& tag)
{
    std::vector<std::string> out;
    const std::string open = "<" + tag;
    const std::string close = "</" + tag + ">";
    for (auto p = s.find (open + ">"); p != std::string::npos; p = s.find (open + ">", p))
    {
        const auto e = s.find (close, p);
        out.push_back (s.substr (p, e + close.size() - p));
        p = e;
    }
    for (auto p = s.find (open + " "); p != std::string::npos; p = s.find (open + " ", p))
    {
        const auto e = s.find (close, p);
        out.push_back (s.substr (p, e + close.size() - p));
        p = e;
    }
    return out;
}

int pitchToMidi (const std::string& note)
{
    static const std::string names = "C D EF G A B";
    const auto step = inner (note, "step");
    const auto alterText = inner (note, "alter");
    const int alter = alterText.empty() ? 0 : std::stoi (alterText);
    const int pc = static_cast<int> (names.find (step[0]));
    return (std::stoi (inner (note, "octave")) + 1) * 12 + pc + alter;
}

/** Well-formedness by tag balance (the app test also parses with JUCE). */
bool balanced (const std::string& x)
{
    std::vector<std::string> stack;
    for (std::size_t i = 0; i < x.size();)
    {
        const auto a = x.find ('<', i);
        if (a == std::string::npos)
            return stack.empty();
        const auto b = x.find ('>', a);
        if (b == std::string::npos)
            return false;
        const auto tag = x.substr (a + 1, b - a - 1);
        i = b + 1;
        if (tag.empty() || tag[0] == '?')
            continue;
        if (tag[0] == '/')
        {
            if (stack.empty() || stack.back() != tag.substr (1))
                return false;
            stack.pop_back();
        }
        else if (tag.back() != '/')
            stack.push_back (tag.substr (0, tag.find_first_of (" \t\n")));
    }
    return stack.empty();
}

/** Structure checks of the phase plan: balance, bar sums, paired ties/tuplets/techniques, string and fret fit the pitch. */
void checkStructure (const std::string& xml, const Riff& riff)
{
    REQUIRE (balanced (xml));
    for (const char* kind : { "tie type=", "tied type=", "tuplet type=", "hammer-on type=", "pull-off type=", "slide type=" })
    {
        const auto starts = count (xml, std::string ("<") + kind + "\"start\"");
        const auto stops = count (xml, std::string ("<") + kind + "\"stop\"");
        INFO (kind);
        REQUIRE (starts == stops);
    }
    const auto measures = blocks (xml, "measure");
    REQUIRE (measures.size() == riff.bars.size());
    for (std::size_t m = 0; m < measures.size(); ++m)
    {
        int sum = 0;
        for (const auto& n : blocks (measures[m], "note"))
        {
            if (n.find ("<chord/>") == std::string::npos)
                sum += std::stoi (inner (n, "duration"));
            if (n.find ("<rest/>") != std::string::npos)
                continue;
            const int string = std::stoi (inner (n, "string"));
            const int fret = std::stoi (inner (n, "fret"));
            REQUIRE (string >= 1);
            REQUIRE (string <= riff.instrument.strings());
            REQUIRE (riff.instrument.openMidi[static_cast<std::size_t> (riff.instrument.strings() - string)] + fret == pitchToMidi (n));
        }
        REQUIRE (sum == riff.bars[m].sig.barTicks());
    }
}
}

TEST_CASE ("musicxml: gallop bar", "[musicxml]")
{
    const auto riff = parseStd ("4/4 | 8:6/0m 16:6/0m 16:6/0m 8:6/0m 16:6/0m 16:6/0m 8:6/0m 16:6/0m 16:6/0m 8:6/0m 16:6/0m 16:6/0m |");
    const auto x = toMusicXml (riff);
    CHECK (count (x, "<measure") == 1);
    CHECK (count (x, "<note>") == 12);
    CHECK (count (x, "<divisions>6720</divisions>") == 1);
    CHECK (count (x, "<sign>TAB</sign>") == 1);
    CHECK (count (x, "<staff-tuning") == 6);
    CHECK (count (x, "<mute>palm</mute>") == 12);
    CHECK (count (x, "<words>P.M.</words>") == 1);
    const auto firstNote = x.substr (x.find ("<note>"), 600);
    CHECK (firstNote.find ("<string>6</string>") != std::string::npos);
    CHECK (firstNote.find ("<fret>0</fret>") != std::string::npos);
    checkStructure (x, riff);
}

TEST_CASE ("musicxml: power chord has one chord element", "[musicxml]")
{
    const auto riff = parseStd ("4/4 | 4:5/2+4/4 #20160:r |");
    const auto x = toMusicXml (riff);
    CHECK (count (x, "<chord/>") == 1);
    checkStructure (x, riff);
}

TEST_CASE ("musicxml: note over the bar line is tied", "[musicxml]")
{
    const auto riff = parseStd ("4/4 | #23520:r 8:6/0 |\n4/4 | 8:~ #23520:r |");
    const auto x = toMusicXml (riff);
    CHECK (count (x, "<tie type=\"start\"/>") == 1);
    CHECK (count (x, "<tie type=\"stop\"/>") == 1);
    checkStructure (x, riff);
}

TEST_CASE ("musicxml: seven strings, escaped title, meter change", "[musicxml]")
{
    const auto seven = parse ("tuning: B1 E2 A2 D3 G3 B3 E4\nbpm: 120\n4/4 | 4:7/0 #20160:r |\n7/8 | #23520:7/0 |\n");
    const auto x = toMusicXml (seven, { "A & B", 1 });
    CHECK (x.find ("<staff-lines>7</staff-lines>") != std::string::npos);
    CHECK (x.find ("<work-title>A &amp; B</work-title>") != std::string::npos);
    CHECK (count (x, "<time>") == 2);
    checkStructure (x, seven);
}

TEST_CASE ("musicxml: triplets, dead notes, techniques and repeats", "[musicxml]")
{
    const auto riff = parseStd ("4/4 | 8t:6/0 8t:6/3x 8t:6/5 4:6/5h 4:6/7pb 4:6/9s* |\n4/4 | 4:6/0> 4:6/0. 2:x |");
    const auto x = toMusicXml (riff, { "t", 3 });
    CHECK (count (x, "<time-modification>") == 3);
    CHECK (count (x, "<notehead>x</notehead>") >= 2);
    CHECK (count (x, "<hammer-on") == 2);
    CHECK (count (x, "<pull-off") == 2);
    CHECK (count (x, "<slide") == 2);
    CHECK (x.find ("<repeat direction=\"backward\" times=\"3\"/>") != std::string::npos);
    CHECK (x.find ("<accent/>") != std::string::npos);
    CHECK (x.find ("<staccato/>") != std::string::npos);
    CHECK (x.find ("<bend-alter>1</bend-alter>") != std::string::npos);
    checkStructure (x, riff);
}

TEST_CASE ("musicxml: generated riffs are structurally valid", "[musicxml]")
{
    for (const std::string id : { "thrash", "slam", "djent" })
    {
        const auto preset = test::loadGenre (id);
        for (std::uint64_t seed = 1; seed <= 50; ++seed)
        {
            const auto r = generate ({ Mode::Coupled, preset.defaults, { seed, seed } }, preset);
            checkStructure (toMusicXml (r.riff), r.riff);
        }
    }
}
