#include "state/Session.h"
#include "ui/TabLayout.h"

#include "riffcore/RiffText.h"
#include "riffcore/Spelling.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <set>

using namespace riffapp;

namespace
{
riff::Riff parse (const std::string& bars, const char* tuning = "E2 A2 D3 G3 B3 E4")
{
    std::vector<riff::RiffTextError> errors;
    const auto r = riff::parseRiffText (std::string ("tuning: ") + tuning + "\nbpm: 120\n" + bars, errors);
    REQUIRE (r.has_value());
    return *r;
}

const std::string gallop = "4/4 | 8:6/0 16:6/0 16:6/0 8:6/0 16:6/0 16:6/0 8:6/0 16:6/0 16:6/0 8:6/0 16:6/0 16:6/0 |\n";

std::string times (const std::string& s, int n)
{
    std::string out;
    for (int i = 0; i < n; ++i)
        out += s;
    return out;
}

Session sessionWith (const char* preset)
{
    Session s ([] { return std::uint64_t { 1 }; });
    REQUIRE (s.loadPresets (RIFF_PRESETS_DIR).empty());
    REQUIRE (s.selectPreset (preset));
    s.setSeeds (1, 1);
    return s;
}

TabLayoutResult layoutOf (const Session& s, float width)
{
    const auto& r = s.result();
    return layoutTab (r.riff, r.layers.rhythm.slots, r.layers.rhythm.cycleStarts, width);
}
}

TEST_CASE ("gallop bar fits one system with even rows", "[app][tablayout]")
{
    const TabMetrics m;
    const auto l = layoutTab (parse (gallop), {}, {}, 900);
    REQUIRE (l.systems.size() == 1);
    const auto& s = l.systems[0];
    REQUIRE (s.stringY.size() == 6);
    REQUIRE (std::is_sorted (s.stringY.begin(), s.stringY.end()));
    REQUIRE (s.frets.size() == 12);
    REQUIRE (s.stems.size() == 12);
    for (const auto& f : s.frets)
    {
        REQUIRE (f.bounds.getCentreY() == Catch::Approx (s.stringY.back()));
        REQUIRE (f.string == 0);
        REQUIRE (f.text == "0");
    }
    for (std::size_t i = 1; i < s.stems.size(); ++i)
        REQUIRE (s.stems[i].x - s.stems[i - 1].x >= m.minGlyphGap);
    // Eighths get more room than sixteenths, at most three times as much.
    const float eighth = s.stems[1].x - s.stems[0].x, sixteenth = s.stems[2].x - s.stems[1].x;
    REQUIRE (eighth > sixteenth);
    REQUIRE (eighth <= 3 * sixteenth);
}

TEST_CASE ("beams join the short notes of one beat", "[app][tablayout]")
{
    const auto l = layoutTab (parse (gallop), {}, {}, 900);
    const auto& st = l.systems[0].stems;
    REQUIRE (st[1].beamGroup >= 0);
    REQUIRE (st[0].beamGroup == st[1].beamGroup);
    REQUIRE (st[1].beamGroup == st[2].beamGroup);
    REQUIRE (st[3].beamGroup != st[2].beamGroup);
    const auto quarters = layoutTab (parse ("4/4 | 4:6/0 4:6/0 4:6/0 4:6/0 |\n"), {}, {}, 900);
    for (const auto& q : quarters.systems[0].stems)
        REQUIRE (q.beamGroup == -1);
}

TEST_CASE ("chord tones stand in one column", "[app][tablayout]")
{
    const auto l = layoutTab (parse ("4/4 | 1:6/3+5/5 |\n"), {}, {}, 900);
    const auto& s = l.systems[0];
    REQUIRE (s.frets.size() == 2);
    REQUIRE (s.frets[0].bounds.getCentreX() == Catch::Approx (s.frets[1].bounds.getCentreX()));
    REQUIRE (std::abs (s.frets[0].bounds.getCentreY() - s.frets[1].bounds.getCentreY()) == Catch::Approx (TabMetrics {}.stringGap));
}

TEST_CASE ("many bars break into systems", "[app][tablayout]")
{
    const auto riff = parse (times (gallop, 8));
    const auto l = layoutTab (riff, {}, {}, 900);
    REQUIRE (l.systems.size() > 1);
    riff::Tick at = 0;
    for (const auto& s : l.systems)
    {
        REQUIRE (s.bounds.getRight() <= 900.01f);
        REQUIRE (s.startTick == at);
        at = s.endTick;
    }
    REQUIRE (at == riff.length());
    REQUIRE (l.totalHeight == Catch::Approx (l.systems.back().bounds.getBottom()));
}

TEST_CASE ("rows hold an even number of bars", "[app][tablayout]")
{
    const auto l = layoutTab (parse (times (gallop, 4)), {}, {}, 1000);
    REQUIRE (l.systems.size() == 2);
    REQUIRE (l.systems[0].bars.size() == 2);
    REQUIRE (l.systems[1].bars.size() == 2);
    REQUIRE (layoutTab (parse (times (gallop, 3)), {}, {}, 1200).systems.size() == 1);
}

TEST_CASE ("a bar wider than the view is squeezed, then sticks out", "[app][tablayout]")
{
    const TabMetrics m;
    const auto sixteenths = parse ("4/4 | " + times ("16:6/0 ", 16) + "|\n");
    const auto squeezed = layoutTab (sixteenths, {}, {}, 270);
    REQUIRE (squeezed.systems[0].bounds.getRight() <= 270.01f);
    const auto tiny = layoutTab (sixteenths, {}, {}, 100);
    REQUIRE (tiny.systems[0].bounds.getRight() > 100);
    const auto& st = tiny.systems[0].stems;
    REQUIRE (st[1].x - st[0].x == Catch::Approx (m.minGlyphGap * 0.6f));
}

TEST_CASE ("strings and time signatures", "[app][tablayout]")
{
    const auto eight = layoutTab (parse ("4/4 | 1:8/0 |\n", "F#1 B1 E2 A2 D3 G3 B3 E4"), {}, {}, 900);
    REQUIRE (eight.systems[0].stringY.size() == 8);

    const auto l = layoutTab (parse ("4/4 | 1:6/0 |\n4/4 | 1:6/0 |\n7/8 | 8:6/0 8:6/0 8:6/0 8:6/0 8:6/0 8:6/0 8:6/0 |\n"), {}, {}, 1400);
    std::vector<bool> shown;
    for (const auto& s : l.systems)
        for (const auto& b : s.bars)
            shown.push_back (b.showSig);
    REQUIRE (shown == std::vector<bool> { true, false, true });
}

TEST_CASE ("slot names stand over their part", "[app][tablayout]")
{
    const auto riff = parse (times (gallop, 4));
    std::vector<riff::SlotPlan> slots;
    for (int i = 0; i < 4; ++i)
        slots.push_back ({ i == 3 ? 'B' : 'A', i == 2, 0, i * riff::kWhole, riff::kWhole });
    const auto l = layoutTab (riff, slots, {}, 900);
    juce::StringArray labels;
    for (const auto& s : l.systems)
        for (const auto& slot : s.slots)
        {
            labels.add (slot.label);
            REQUIRE (slot.x1 > slot.x0);
        }
    REQUIRE (labels == juce::StringArray { "A", "A", "A'", "B" });
}

TEST_CASE ("cycle marks of the polymeter", "[app][tablayout]")
{
    const auto s = sessionWith ("djent");
    const auto l = layoutOf (s, 900);
    std::size_t marks = 0;
    for (const auto& sys : l.systems)
        marks += sys.cycleMarks.size();
    REQUIRE (marks == s.result().layers.rhythm.cycleStarts.size());
    REQUIRE (marks == 6);
}

TEST_CASE ("playhead moves steadily", "[app][tablayout]")
{
    const auto riff = parse (times (gallop, 4));
    const auto l = layoutTab (riff, {}, {}, 900);
    REQUIRE (playheadAt (l, 0)->x == Catch::Approx (l.systems[0].stems[0].x));
    REQUIRE_FALSE (playheadAt (l, riff.length()).has_value());
    REQUIRE_FALSE (playheadAt (l, -1).has_value());
    for (const auto& s : l.systems)
    {
        float last = 0;
        for (riff::Tick t = s.startTick; t < s.endTick; t += 280)
        {
            const auto p = playheadAt (l, t);
            REQUIRE (p.has_value());
            REQUIRE (p->y == s.bounds.getY());
            REQUIRE (p->x > last);
            REQUIRE (p->x <= s.bounds.getRight());
            last = p->x;
        }
    }
}

TEST_CASE ("points lead back to events and bars", "[app][tablayout]")
{
    const auto s = sessionWith ("thrash");
    const auto l = layoutOf (s, 696);
    for (const auto& sys : l.systems)
    {
        for (const auto& f : sys.frets)
            REQUIRE (eventAt (l, f.bounds.getCentre()) == f.eventIndex);
        for (const auto& b : sys.bars)
            REQUIRE (barHeaderAt (l, b.header.getCentre()) == b.barIndex);
    }
    REQUIRE (eventAt (l, { 1, 1 }) == -1);
    REQUIRE (barHeaderAt (l, { 1, 1 }) == -1);
}

TEST_CASE ("attacks without pitch and dead notes are crosses", "[app][tablayout]")
{
    auto riff = parse ("4/4 | 2:6/0 2:5/3 |\n");
    riff.events[0].notes.clear();
    riff.events[1].artic |= riff::Dead;
    const auto l = layoutTab (riff, {}, {}, 900);
    const auto& f = l.systems[0].frets;
    REQUIRE (f.size() == 2);
    REQUIRE (f[0].text == "x");
    REQUIRE (f[0].string == 0);
    REQUIRE (f[1].text == "x");
    REQUIRE (f[1].string == 1);
}

TEST_CASE ("palm mute brackets end at bar lines and at open notes", "[app][tablayout]")
{
    auto riff = parse (times ("4/4 | 4:6/0 4:6/0 4:6/0 4:6/0 |\n", 2));
    for (int i : { 0, 1, 3, 4 })
        riff.events[(std::size_t) i].artic |= riff::PalmMute;
    const auto l = layoutTab (riff, {}, {}, 1400);
    std::size_t n = 0;
    for (const auto& s : l.systems)
        n += s.palmMutes.size();
    REQUIRE (n == 3);                           // 0-1, 3 | 4
}

TEST_CASE ("nothing overlaps for many riffs and widths", "[app][tablayout]")
{
    for (const char* preset : { "thrash", "slam", "djent" })
    {
        auto s = sessionWith (preset);
        for (std::uint64_t seed = 1; seed <= 50; ++seed)
        {
            s.setSeeds (seed, seed);
            for (const float width : { 600.0f, 900.0f, 1400.0f })
            {
                const auto l = layoutOf (s, width);
                INFO (preset << " seed " << seed << " width " << width);
                bool inside = true, apart = true;
                std::set<int> seen;
                for (const auto& sys : l.systems)
                {
                    const auto area = sys.bounds.expanded (0.01f);
                    for (const auto& b : sys.bars)
                        inside = inside && area.contains (b.bounds) && area.contains (b.header);
                    for (std::size_t i = 0; i < sys.frets.size(); ++i)
                    {
                        seen.insert (sys.frets[i].eventIndex);
                        inside = inside && area.contains (sys.frets[i].bounds);
                        for (std::size_t k = i + 1; k < sys.frets.size(); ++k)
                            if (sys.frets[i].string == sys.frets[k].string)
                                apart = apart && ! sys.frets[i].bounds.intersects (sys.frets[k].bounds);
                    }
                    for (float y : sys.stringY)
                        inside = inside && y > sys.bounds.getY() && y < sys.bounds.getBottom();
                }
                REQUIRE (inside);
                REQUIRE (apart);
                REQUIRE (seen.size() == s.result().riff.events.size());
            }
        }
    }
}

TEST_CASE ("an empty riff gives an empty layout", "[app][tablayout]")
{
    const auto l = layoutTab (riff::Riff {}, {}, {}, 900);
    REQUIRE (l.systems.empty());
    REQUIRE (l.totalHeight == 0.0f);
    REQUIRE_FALSE (playheadAt (l, 0).has_value());
}
