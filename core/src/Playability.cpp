#include "riffcore/Playability.h"

#include <algorithm>
#include <climits>

#include "riffcore/Fretboard.h"

namespace riff
{
namespace
{
constexpr std::uint16_t kNoPick = HammerOn | PullOff | Tap | SlideIn;

bool picked (const Event& e) { return (e.artic & kNoPick) == 0; }

int barOf (const Riff& r, Tick t)
{
    int idx = 0;
    for (std::size_t i = 0; i < r.bars.size(); ++i)
        if (r.bars[i].start <= t)
            idx = static_cast<int> (i);
    return idx;
}

/** Lowest fretted fret and span of the fretted notes; tapped events have span 0. */
std::pair<int, int> positionAndSpan (const Event& e)
{
    int lo = INT_MAX, hi = INT_MIN;
    for (const auto& n : e.notes)
        if (n.fret > 0)
        {
            lo = std::min (lo, n.fret);
            hi = std::max (hi, n.fret);
        }
    if (lo == INT_MAX)
        return { -1, 0 };
    return { lo, (e.artic & Tap) ? 0 : hi - lo };
}
}

Tick minIoiTicks (int bpm, int npsX10)
{
    const long long num = static_cast<long long> (kPpq) * bpm * 10;
    const long long den = 60LL * std::max (1, npsX10);
    return static_cast<Tick> ((num + den - 1) / den);
}

PlayabilityParams playabilityDefaults (SkillLevel level)
{
    // All values PRAXIS (phase 3 plan, P3.6); downpicking as a style trait S-WIKI-THRASH.
    PlayabilityParams p;
    p.level = level;
    switch (level)
    {
        case SkillLevel::Beginner: p.maxSpan = 3; p.maxFret = 12; p.maxShiftsPerBar = 1; p.maxDownpickNpsX10 = 50; p.maxAlternateNpsX10 = 80; break;
        case SkillLevel::Advanced: p.maxSpan = 5; p.maxFret = 24; p.maxShiftsPerBar = 4; p.maxDownpickNpsX10 = 73; p.maxAlternateNpsX10 = 160; break;
        default: p.maxSpan = 4; p.maxFret = 15; p.maxShiftsPerBar = 2; p.maxDownpickNpsX10 = 60; p.maxAlternateNpsX10 = 120; break;
    }
    return p;
}

void assignPicking (std::vector<Event>& events, int bpm, const TechniqueParams& tech, const PlayabilityParams& play)
{
    const Tick downTicks = minIoiTicks (bpm, play.maxDownpickNpsX10);
    std::vector<std::size_t> idx;
    for (std::size_t i = 0; i < events.size(); ++i)
    {
        events[i].stroke = Stroke::None;
        if (picked (events[i]))
            idx.push_back (i);
    }
    switch (tech.picking)
    {
        case PickingModel::Down:
            for (auto i : idx)
                events[i].stroke = Stroke::Down;
            break;
        case PickingModel::Alternate:
        {
            bool down = true;
            for (std::size_t k = 0; k < idx.size(); ++k)
            {
                if (k > 0)
                {
                    const Event& p = events[idx[k - 1]];
                    const Event& e = events[idx[k]];
                    const bool restart = e.onset > p.onset + p.duration || e.onset - p.onset >= kPpq;   // PRAXIS
                    // Two downstrokes in a row only down to the downpick limit.
                    down = restart && e.onset - p.onset >= downTicks ? true : ! down;
                }
                events[idx[k]].stroke = down ? Stroke::Down : Stroke::Up;
            }
            break;
        }
        case PickingModel::Auto:
        {
            bool down = true;
            for (std::size_t k = 0; k < idx.size(); ++k)
            {
                const bool inRunWithPrev = k > 0 && events[idx[k]].onset - events[idx[k - 1]].onset < downTicks;
                down = inRunWithPrev ? ! down : true;
                events[idx[k]].stroke = down ? Stroke::Down : Stroke::Up;
            }
            break;
        }
    }
}

bool PlayabilityReport::playable() const
{
    return std::all_of (violations.begin(), violations.end(),
                        [] (const Violation& v) { return v.kind == ViolationKind::ShiftsPerBar; });
}

double PlayabilityReport::costPerNote() const
{
    return static_cast<double> (cost) / std::max (1, noteEvents);
}

PlayabilityReport analyzePlayability (const Riff& riff, const Params& params)
{
    PlayabilityReport rep;
    const auto& play = params.playability;
    const int bpm = riff.bpm;
    const Tick downTicks = minIoiTicks (bpm, play.maxDownpickNpsX10);
    const Tick altTicks = minIoiTicks (bpm, play.maxAlternateNpsX10);
    const auto& ev = riff.events;
    // The bonus for open pedals only steers the solver. Without it the cost is a difficulty >= 0 that does not
    // depend on roles, so generated riffs and parsed reference riffs compare.
    SolverWeights difficulty;
    difficulty.openPedalBonus = 0;
    rep.cost = fingeringCost (ev, params.pitch, difficulty);

    std::vector<int> shifts (std::max<std::size_t> (1, riff.bars.size()), 0);
    int carried = -1;
    Tick minGap = 0;
    int prevPicked = -1;
    for (std::size_t i = 0; i < ev.size(); ++i)
    {
        const Event& e = ev[i];
        const int bar = barOf (riff, e.onset);
        const int ei = static_cast<int> (i);
        if (! e.notes.empty())
        {
            ++rep.noteEvents;
            bool unsolved = false;
            for (const auto& n : e.notes)
            {
                unsolved = unsolved || n.string < 0;
                rep.maxFret = std::max (rep.maxFret, n.fret);
            }
            if (unsolved)
                rep.violations.push_back ({ ViolationKind::Unsolved, bar, ei });
            const auto [pos, span] = positionAndSpan (e);
            rep.maxSpan = std::max (rep.maxSpan, span);
            if (span > play.maxSpan)
                rep.violations.push_back ({ ViolationKind::Span, bar, ei });
            if (std::any_of (e.notes.begin(), e.notes.end(), [&] (const Note& n) { return n.fret > play.maxFret; }))
                rep.violations.push_back ({ ViolationKind::MaxFret, bar, ei });
            if (pos >= 0)
            {
                if (carried >= 0 && pos != carried)
                    ++shifts[static_cast<std::size_t> (bar) % shifts.size()];
                carried = pos;
            }
        }
        if (picked (e))
        {
            if (prevPicked >= 0)
            {
                const Event& p = ev[static_cast<std::size_t> (prevPicked)];
                const Tick gap = e.onset - p.onset;
                if (gap > 0 && (minGap == 0 || gap < minGap))
                    minGap = gap;
                if (gap < altTicks)
                    rep.violations.push_back ({ ViolationKind::AlternateSpeed, bar, ei });
                if (e.stroke == Stroke::Down && p.stroke == Stroke::Down && gap < downTicks)
                    rep.violations.push_back ({ ViolationKind::DownpickSpeed, bar, ei });
            }
            prevPicked = ei;
        }
    }
    for (std::size_t b = 0; b < shifts.size(); ++b)
    {
        rep.maxShiftsInBar = std::max (rep.maxShiftsInBar, shifts[b]);
        if (shifts[b] > play.maxShiftsPerBar)
            rep.violations.push_back ({ ViolationKind::ShiftsPerBar, static_cast<int> (b), -1 });
    }
    if (minGap > 0)
        rep.peakNpsX10 = static_cast<int> (static_cast<long long> (bpm) * kPpq * 10 / (60LL * minGap));
    return rep;
}
}
