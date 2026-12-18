#include "riffcore/Generate.h"

#include <algorithm>
#include <set>
#include <string>

#include "riffcore/Fretboard.h"
#include "riffcore/MetricWeights.h"
#include "riffcore/RiffTypes.h"
#include "riffcore/Technique.h"

namespace riff
{
namespace
{
constexpr std::uint16_t kLegato = SlideIn | HammerOn | PullOff;
constexpr std::uint16_t kDecorations = kLegato | Bend | Pinch | Tap | Dead;

int barIndexAt (std::span<const Bar> bars, Tick t)
{
    int idx = 0;
    for (std::size_t i = 0; i < bars.size(); ++i)
        if (bars[i].start <= t)
            idx = static_cast<int> (i);
    return idx;
}

/** A slide, hammer-on or pull-off needs a matching predecessor on the same string. */
void dropBrokenLegato (std::vector<Event>& events)
{
    for (std::size_t i = 0; i < events.size(); ++i)
    {
        auto& e = events[i];
        if ((e.artic & (kLegato | Tap)) == 0)
            continue;
        const Event* p = i > 0 ? &events[i - 1] : nullptr;
        const bool pair = p != nullptr && p->notes.size() == 1 && e.notes.size() == 1
                          && p->notes[0].string == e.notes[0].string;
        const int diff = pair ? e.notes[0].fret - p->notes[0].fret : 0;
        const bool ok = pair && diff != 0 && ! ((e.artic & HammerOn) && diff < 0) && ! ((e.artic & PullOff) && diff > 0);
        if (! ok)
            e.artic = static_cast<std::uint16_t> (e.artic & ~(kLegato | Tap));
    }
}
}

Prepared prepare (const Request& request, Explanation& ex)
{
    Prepared out;
    out.params = sanitize (request.params);
    auto& p = out.params;
    const bool fits = std::all_of (p.global.barSigs.begin(), p.global.barSigs.end(), [&] (const TimeSig& s)
                                   { return gridFitsMeter (makeMeter (s, p.global.grouping), p.rhythm.grid); });
    if (! fits)
    {
        ExplainEntry e { "rhythm", "rhythm.gridAdjusted", "PRAXIS", -1, {} };
        e.args["from"] = std::to_string (p.rhythm.grid);
        e.args["to"] = "240";
        p.rhythm.grid = 240;
        p = sanitize (p);       // multiples of the grid
        ex.push_back (std::move (e));
    }
    out.bars = layoutBars (p.global.barSigs, p.global.riffBars);
    const auto& play = p.playability;
    out.minIoi = minIoiTicks (p.global.bpm, play.maxAlternateNpsX10);
    if (p.technique.picking == PickingModel::Down)
    {
        // Downpicking as a style trait S-WIKI-THRASH; limit PRAXIS.
        out.minIoi = std::max (out.minIoi, minIoiTicks (p.global.bpm, play.maxDownpickNpsX10));
        ExplainEntry e { "rhythm", "rhythm.downpickLimit", "PRAXIS", -1, {} };
        e.args["minIoi"] = std::to_string (out.minIoi);
        ex.push_back (std::move (e));
    }
    return out;
}

Result finish (const Layers& layers, const Request& request, const Preset&, Explanation ex,
               const Riff* keep, std::span<const std::uint8_t> frozen)
{
    Explanation ignored;        // the caller's explanation already holds the entries of prepare
    const auto prep = prepare (request, ignored);
    const auto& params = prep.params;

    Result out;
    out.layers = layers;
    auto events = realizeEvents (layers.rhythm, layers.hasPitch ? &layers.pitch : nullptr, params, ex);
    auto isFrozen = [&] (std::size_t i)
    { return keep != nullptr && i < frozen.size() && frozen[i] != 0 && i < keep->events.size(); };

    // Without polymeter no note crosses a bar line; the layers keep the full durations.
    if (layers.rhythm.cycleStarts.empty())
        for (auto& e : events)
        {
            const Bar& b = prep.bars[static_cast<std::size_t> (barIndexAt (prep.bars, e.onset))];
            e.duration = std::min (e.duration, b.start + b.sig.barTicks() - e.onset);
        }
    for (std::size_t i = 0; i < events.size(); ++i)
        if (isFrozen (i))
            events[i].notes = keep->events[i].notes;

    if (layers.hasPitch)
        solveFretboard (events, params.global.instrument, params.playability, params.pitch, params.technique, frozen, ex);
    applyArticulation (events, layers.rhythm.typeOfSlot, params.technique);

    Explanation technique;
    auto rng = substream (request.seeds.pitch, Stage::Technique, 0);
    decorateTechnique (events, params.technique, rng, technique, prep.bars);
    std::set<int> changedBars;
    for (std::size_t i = 0; i < events.size(); ++i)
    {
        if (isFrozen (i))
            events[i].artic = static_cast<std::uint16_t> ((events[i].artic & ~kDecorations)
                                                          | (keep->events[i].artic & kDecorations));
        else
            changedBars.insert (barIndexAt (prep.bars, events[i].onset));
    }
    for (auto& e : technique)
        if (changedBars.count (e.bar) != 0)
            ex.push_back (std::move (e));
    dropBrokenLegato (events);
    assignPicking (events, params.global.bpm, params.technique, params.playability);

    auto& riff = out.riff;
    riff.engineVersion = kEngineVersion;
    riff.bars = prep.bars;
    riff.events = std::move (events);
    riff.instrument = params.global.instrument;
    riff.bpm = params.global.bpm;

    out.playability = analyzePlayability (riff, params);
    for (const auto& v : out.playability.violations)
        if (v.kind == ViolationKind::Span || v.kind == ViolationKind::MaxFret || v.kind == ViolationKind::Unsolved)
        {
            // Solver and ambitus rule this out; an entry here is a program error.
            ExplainEntry e { "fretboard", "pipeline.playabilityDefect", "PRAXIS", v.bar, {} };
            e.args["event"] = std::to_string (v.eventIndex);
            ex.push_back (std::move (e));
        }
    out.metrics = computeMetrics (riff, params, out.playability);
    riff.explanation = std::move (ex);
    return out;
}

Result generate (const Request& request, const Preset& preset)
{
    Explanation ex;
    const auto prep = prepare (request, ex);
    Layers layers;
    layers.rhythm = request.mode == Mode::PitchOnly
                        ? uniformGridLayer (prep.params, prep.bars, prep.minIoi)
                        : buildRhythmLayer (prep.params, preset, prep.bars, prep.minIoi, request.seeds, ex);
    layers.hasPitch = request.mode != Mode::RhythmOnly;
    if (layers.hasPitch)
        layers.pitch = assignPitches (layers.rhythm, prep.bars, prep.params, request.seeds, ex);
    return finish (layers, request, preset, std::move (ex));
}

bool sameMusic (const Riff& a, const Riff& b)
{
    return a.engineVersion == b.engineVersion && a.bars == b.bars && a.events == b.events && a.drums == b.drums
           && a.instrument == b.instrument && a.bpm == b.bpm;
}
}
