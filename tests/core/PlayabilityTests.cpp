#include <catch2/catch_test_macros.hpp>
#include <algorithm>

#include "riffcore/Playability.h"

using namespace riff;

namespace
{
std::vector<Event> picks (std::vector<Tick> durations, int times)
{
    std::vector<Event> v;
    Tick t = 0;
    for (int k = 0; k < times; ++k)
        for (Tick d : durations)
        {
            Event e;
            e.onset = t;
            e.duration = d;
            e.notes.push_back ({ 40, 0, 0 });
            v.push_back (e);
            t += d;
        }
    return v;
}

std::vector<Stroke> strokes (const std::vector<Event>& v)
{
    std::vector<Stroke> s;
    for (const auto& e : v)
        s.push_back (e.stroke);
    return s;
}

bool hasKind (const PlayabilityReport& r, ViolationKind k)
{
    return std::any_of (r.violations.begin(), r.violations.end(), [k] (const Violation& v) { return v.kind == k; });
}

Riff riffOf (std::vector<Event> events, int bpm, int bars = 1)
{
    Riff r;
    r.bars = layoutBars (std::vector<TimeSig> { { 4, 4 } }, bars);
    r.events = std::move (events);
    r.bpm = bpm;
    return r;
}
}

TEST_CASE ("minimum inter-onset interval from notes per second", "[playability]")
{
    REQUIRE (minIoiTicks (180, 120) == kSixteenth);
    REQUIRE (minIoiTicks (200, 120) == 1867);      // 1866.67 rounded up
    REQUIRE (minIoiTicks (300, 80) == 4200);
}

TEST_CASE ("skill level defaults", "[playability]")
{
    const auto b = playabilityDefaults (SkillLevel::Beginner);
    REQUIRE ((b.maxSpan == 3 && b.maxFret == 12 && b.maxShiftsPerBar == 1 && b.maxDownpickNpsX10 == 50 && b.maxAlternateNpsX10 == 80));
    const auto i = playabilityDefaults (SkillLevel::Intermediate);
    REQUIRE ((i.maxSpan == 4 && i.maxFret == 15 && i.maxShiftsPerBar == 2 && i.maxDownpickNpsX10 == 60 && i.maxAlternateNpsX10 == 120));
    const auto a = playabilityDefaults (SkillLevel::Advanced);
    REQUIRE ((a.maxSpan == 5 && a.maxFret == 24 && a.maxShiftsPerBar == 4 && a.maxDownpickNpsX10 == 73 && a.maxAlternateNpsX10 == 160));
    REQUIRE (a.level == SkillLevel::Advanced);
    auto c = playabilityDefaults (SkillLevel::Custom);
    REQUIRE (c.level == SkillLevel::Custom);
    c.level = SkillLevel::Intermediate;
    REQUIRE (c == i);
}

TEST_CASE ("auto picking: gallops downpick the eighth", "[playability]")
{
    auto v = picks ({ kEighth, kSixteenth, kSixteenth }, 4);
    TechniqueParams t;
    t.picking = PickingModel::Auto;
    assignPicking (v, 180, t, playabilityDefaults (SkillLevel::Advanced));
    const auto D = Stroke::Down, U = Stroke::Up;
    REQUIRE (strokes (v) == std::vector<Stroke> { D, D, U, D, D, U, D, D, U, D, D, U });
}

TEST_CASE ("auto picking: eighths are downpicked up to the limit", "[playability]")
{
    TechniqueParams t;
    const auto play = playabilityDefaults (SkillLevel::Intermediate);
    auto v = picks ({ kEighth }, 8);
    assignPicking (v, 180, t, play);
    for (const auto& e : v)
        REQUIRE (e.stroke == Stroke::Down);
    assignPicking (v, 200, t, play);
    for (std::size_t i = 0; i < v.size(); ++i)
        REQUIRE (v[i].stroke == (i % 2 == 0 ? Stroke::Down : Stroke::Up));
}

TEST_CASE ("downpicked sixteenths at 180 BPM are too fast", "[playability]")
{
    TechniqueParams t;
    t.picking = PickingModel::Down;
    Params p;
    auto v = picks ({ kSixteenth }, 16);
    assignPicking (v, 180, t, p.playability);
    const auto rep = analyzePlayability (riffOf (v, 180), p);
    REQUIRE (hasKind (rep, ViolationKind::DownpickSpeed));
    REQUIRE (! rep.playable());
}

TEST_CASE ("legato events are not picked", "[playability]")
{
    auto v = picks ({ kEighth }, 2);
    v[1].artic = HammerOn;
    assignPicking (v, 120, TechniqueParams {}, PlayabilityParams {});
    REQUIRE (v[0].stroke == Stroke::Down);
    REQUIRE (v[1].stroke == Stroke::None);
}

TEST_CASE ("a grip over five frets breaks the span limit", "[playability]")
{
    Params p;
    p.playability.maxSpan = 4;
    Event e;
    e.duration = kQuarter;
    e.notes = { { 41, 0, 1 }, { 51, 1, 6 } };
    const auto rep = analyzePlayability (riffOf ({ e }, 120), p);
    REQUIRE (hasKind (rep, ViolationKind::Span));
    REQUIRE (rep.maxSpan == 5);
    REQUIRE (! rep.playable());
}

TEST_CASE ("position shifts per bar are only a warning", "[playability]")
{
    Params p;
    p.playability.maxShiftsPerBar = 2;
    std::vector<Event> v;
    int k = 0;
    for (int fret : { 1, 5, 9, 1 })
    {
        Event e;
        e.onset = kQuarter * k++;
        e.duration = kQuarter;
        e.notes = { { 40 + fret, 0, fret } };
        v.push_back (e);
    }
    const auto rep = analyzePlayability (riffOf (v, 120), p);
    REQUIRE (hasKind (rep, ViolationKind::ShiftsPerBar));
    REQUIRE (rep.maxShiftsInBar == 3);
    REQUIRE (rep.playable());
}

TEST_CASE ("an empty riff costs nothing per note", "[playability]")
{
    const auto rep = analyzePlayability (riffOf ({}, 120), Params {});
    REQUIRE (rep.costPerNote() == 0.0);
    REQUIRE (rep.playable());
}
