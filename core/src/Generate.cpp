#include "riffcore/Generate.h"

#include <algorithm>
#include <set>
#include <string>

#include "riffcore/Fretboard.h"
#include "riffcore/MetricWeights.h"
#include "riffcore/RiffTypes.h"
#include "riffcore/Steer.h"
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

namespace
{
constexpr int kCandidates = 16;     // PRAXIS (phase 4 plan, P4.2)

/** Entries that stay when finish runs again: it writes fretboard, technique and drums anew. */
template <class Keep> Explanation keepEntries (const Explanation& ex, Keep keep)
{
    Explanation out;
    for (const auto& e : ex)
        if (e.stage != "fretboard" && e.stage != "technique" && e.stage != "drums"
            && e.ruleId != "pitch.pedal.openString" && keep (e))
            out.push_back (e);
    return out;
}

void append (Explanation& dst, const Explanation& src) { dst.insert (dst.end(), src.begin(), src.end()); }

Tick barEnd (const Bar& b) { return b.start + b.sig.barTicks(); }

std::vector<std::size_t> onsetsInBar (const RhythmLayer& r, const Bar& b)
{
    std::vector<std::size_t> idx;
    for (std::size_t i = 0; i < r.onsets.size(); ++i)
        if (r.onsets[i].onset >= b.start && r.onsets[i].onset < barEnd (b))
            idx.push_back (i);
    return idx;
}

/** The onsets of one bar as a pattern of its own, durations cut at the bar end. */
PatternSpan barPattern (const RhythmLayer& r, const Bar& b)
{
    PatternSpan p;
    p.length = b.sig.barTicks();
    for (const auto i : onsetsInBar (r, b))
    {
        auto o = r.onsets[i];
        o.onset -= b.start;
        o.duration = std::min (o.duration, p.length - o.onset);
        p.onsets.push_back (std::move (o));
    }
    return p;
}

bool fitBarToCount (PatternSpan& p, const Bar& bar, int count, const Prepared& prep, Rng rng, Explanation& ex)
{
    if (count == 0)
    {
        p.onsets.clear();
        return true;
    }
    const std::vector<Bar> one { { bar.sig, 0 } };
    const SteerContext sc { { one, prep.params.global.grouping, prep.params.rhythm.grid }, prep.minIoi };
    return forceOnsetCount (p, sc, count, rng, ex);
}

void assignSlots (RhythmLayer& r)
{
    r.slotOfOnset.clear();
    for (const auto& o : r.onsets)
    {
        int slot = 0;
        for (std::size_t s = 0; s < r.slots.size(); ++s)
            if (o.onset >= r.slots[s].start)
                slot = static_cast<int> (s);
        r.slotOfOnset.push_back (slot);
    }
}

/** Agreement of metric weight and role (research section 7, "metric weight steers the tone"; numbers PRAXIS). */
long long fitScore (const Layers& l, const Prepared& prep)
{
    const auto& grouping = prep.params.global.grouping;
    const Tick grid = prep.params.rhythm.grid;
    std::vector<int> lowest;
    for (const auto& b : prep.bars)
    {
        int lo = 0;
        for (Tick t = b.start; t < barEnd (b); t += grid)
            lo = std::min (lo, weightAt (prep.bars, grouping, grid, t));
        lowest.push_back (lo);
    }
    const int d = (prep.params.pitch.strongBeatStabilityPermille - 500) / 100;
    long long score = 0;
    for (std::size_t i = 0; i < l.rhythm.onsets.size(); ++i)
    {
        const auto& o = l.rhythm.onsets[i];
        const Role role = l.pitch.perOnset[i].role;
        const bool away = role == Role::Break || role == Role::Chord;
        const int strength = weightAt (prep.bars, grouping, grid, o.onset)
                             - lowest[static_cast<std::size_t> (barIndexAt (prep.bars, o.onset))];
        score += (away ? -1 : 1) * static_cast<long long> (strength) * d;
        if (((o.artic & Accent) != 0) == away)
            score += 5;
    }
    return score;
}

Outcome unchanged (const Request& request, const Result& current, std::string notice)
{
    return { request, current, { std::move (notice) } };
}

Outcome newPitchForRhythm (Request request, const Result& current, std::uint64_t newSeed, const Preset& preset)
{
    request.seeds.pitch = newSeed;
    if (request.mode == Mode::RhythmOnly)
        request.mode = Mode::Coupled;
    Explanation ignored;
    const auto prep = prepare (request, ignored);
    auto ex = keepEntries (current.riff.explanation, [] (const ExplainEntry& e) { return e.stage != "pitch"; });
    Layers layers = current.layers;
    layers.hasPitch = true;
    layers.pitch = assignPitches (layers.rhythm, prep.bars, prep.params, request.seeds, ex);
    ex.push_back ({ "regen", "regen.pitchForLockedRhythm", "PRAXIS", -1, { { "seed", std::to_string (newSeed) } } });
    auto result = finish (layers, request, preset, std::move (ex));
    return { std::move (request), std::move (result), {} };
}

Outcome newRhythmForPitch (Request request, const Result& current, std::uint64_t newSeed, const Preset& preset)
{
    auto candidates = rhythmCandidates (current.layers, request, newSeed, preset);
    const RhythmCandidate* best = nullptr;
    for (const auto& c : candidates)
        if (c.valid && (best == nullptr || c.score > best->score))
            best = &c;
    if (best == nullptr)
        return unchanged (request, current, "regen.p2r.noFit");

    request.seeds.rhythm = best->seed;
    if (request.mode == Mode::PitchOnly)
        request.mode = Mode::Coupled;
    auto ex = best->explanation;
    append (ex, keepEntries (current.riff.explanation, [] (const ExplainEntry& e)
                             { return e.stage != "form" && e.stage != "rhythm"; }));
    ExplainEntry e { "regen", "regen.rhythmForLockedPitch", "PRAXIS", -1, {} };
    e.args["candidates"] = std::to_string (kCandidates);
    e.args["chosen"] = std::to_string (best - candidates.data());
    e.args["score"] = std::to_string (best->score);
    ex.push_back (std::move (e));
    auto result = finish (best->layers, request, preset, std::move (ex));
    return { std::move (request), std::move (result), {} };
}

Outcome newBar (const Request& request, const Result& current, RegenScope scope, std::uint64_t newSeed, const Preset& preset)
{
    Explanation ignored;
    const auto prep = prepare (request, ignored);
    if (! current.layers.rhythm.cycleStarts.empty())
        return unchanged (request, current, "regen.barUnavailablePolymeter");
    if (scope.bar >= static_cast<int> (prep.bars.size()))
        return unchanged (request, current, "regen.barOutOfRange");
    const bool hasPitch = current.layers.hasPitch;
    if (! scope.rhythm && ! hasPitch)
        return unchanged (request, current, "regen.noPitch");

    const auto barIndex = static_cast<std::size_t> (scope.bar);
    const Bar bar = prep.bars[barIndex];
    const auto& old = current.layers;

    // One-bar order with the type of the slot in which the bar starts.
    Request one = request;
    one.params = prep.params;
    one.params.global.riffBars = 1;
    one.params.global.barSigs = { bar.sig };
    one.params.form.schema = Schema::Loop;
    one.params.form.ending = Ending::None;
    one.params.pitch.rootPlan = { prep.params.pitch.rootPlan[barIndex % prep.params.pitch.rootPlan.size()] };
    one.params.rhythm.polymeter = false;
    for (std::size_t s = 0; s < old.rhythm.slots.size() && s < old.rhythm.typeOfSlot.size(); ++s)
        if (old.rhythm.slots[s].start <= bar.start)
            one.params.rhythm.riffType = old.rhythm.typeOfSlot[s];
    one.seeds = { newSeed, newSeed };
    Explanation barEx;
    const auto onePrep = prepare (one, barEx);
    barEx.clear();

    const auto oldIdx = onsetsInBar (old.rhythm, bar);
    const std::size_t first = oldIdx.empty()
        ? static_cast<std::size_t> (std::count_if (old.rhythm.onsets.begin(), old.rhythm.onsets.end(),
                                                   [&] (const Onset& o) { return o.onset < bar.start; }))
        : oldIdx.front();
    const std::size_t after = first + oldIdx.size();

    RhythmLayer barRhythm;
    if (scope.rhythm)
    {
        barRhythm = request.mode == Mode::PitchOnly && scope.pitch
                        ? uniformGridLayer (onePrep.params, onePrep.bars, onePrep.minIoi)
                        : buildRhythmLayer (onePrep.params, preset, onePrep.bars, onePrep.minIoi, one.seeds, barEx);
        auto pattern = barPattern (barRhythm, onePrep.bars.front());
        if (hasPitch && ! scope.pitch
            && ! fitBarToCount (pattern, bar, static_cast<int> (oldIdx.size()), prep,
                                substream (newSeed, Stage::Coupling, static_cast<std::uint32_t> (scope.bar)), barEx))
            return unchanged (request, current, "regen.p2r.noFit");
        // The attack distance to the neighbouring bars stays playable.
        const auto before = pattern.onsets.size();
        while (first > 0 && ! pattern.onsets.empty()
               && bar.start + pattern.onsets.front().onset - old.rhythm.onsets[first - 1].onset < prep.minIoi)
            pattern.onsets.erase (pattern.onsets.begin());
        while (after < old.rhythm.onsets.size() && ! pattern.onsets.empty()
               && old.rhythm.onsets[after].onset - bar.start - pattern.onsets.back().onset < prep.minIoi)
            pattern.onsets.pop_back();
        if (pattern.onsets.empty() ? before != 0 : (hasPitch && ! scope.pitch && before != pattern.onsets.size()))
            return unchanged (request, current, "regen.p2r.noFit");
        barRhythm.onsets = std::move (pattern.onsets);
        assignSlots (barRhythm);
    }
    else
    {
        barRhythm.onsets = barPattern (old.rhythm, bar).onsets;
        barRhythm.length = bar.sig.barTicks();
        barRhythm.slots = { { 'A', false, 0, 0, barRhythm.length } };
        barRhythm.type = onePrep.params.rhythm.riffType;
        barRhythm.typeOfSlot = { barRhythm.type };
        assignSlots (barRhythm);
    }

    std::vector<PitchSlot> barPitch;
    if (hasPitch)
    {
        if (scope.pitch)
            barPitch = assignPitches (barRhythm, onePrep.bars, onePrep.params, one.seeds, barEx).perOnset;
        else
            for (const auto i : oldIdx)
                barPitch.push_back (old.pitch.perOnset[i]);
    }

    Layers layers = old;
    const auto f = static_cast<std::ptrdiff_t> (first), a = static_cast<std::ptrdiff_t> (after);
    if (scope.rhythm)
    {
        auto& on = layers.rhythm.onsets;
        on.erase (on.begin() + f, on.begin() + a);
        for (auto& o : barRhythm.onsets)
            o.onset += bar.start;
        on.insert (on.begin() + f, barRhythm.onsets.begin(), barRhythm.onsets.end());
        assignSlots (layers.rhythm);
    }
    if (hasPitch)
    {
        auto& po = layers.pitch.perOnset;
        po.erase (po.begin() + f, po.begin() + a);
        po.insert (po.begin() + f, barPitch.begin(), barPitch.end());
    }

    // The old riff with the new bar's event count, so that indices match.
    const std::size_t fresh = scope.rhythm ? barRhythm.onsets.size() : oldIdx.size();
    Riff aligned = current.riff;
    std::vector<std::uint8_t> frozen;
    if (aligned.events.size() == old.rhythm.onsets.size())
    {
        aligned.events.erase (aligned.events.begin() + f, aligned.events.begin() + a);
        aligned.events.insert (aligned.events.begin() + f, fresh, Event {});
        frozen.assign (aligned.events.size(), 1);
        std::fill_n (frozen.begin() + f, fresh, std::uint8_t { 0 });
    }

    auto ex = keepEntries (current.riff.explanation, [&] (const ExplainEntry& e)
                           { return e.bar != scope.bar || (e.stage == "rhythm" && ! scope.rhythm)
                                    || (e.stage == "pitch" && ! scope.pitch) || e.stage == "regen"; });
    for (const auto& e : current.riff.explanation)
        if (e.stage == "technique" && e.bar != scope.bar)
            ex.push_back (e);
    for (auto& e : barEx)
        if (e.stage != "form")
        {
            e.bar = scope.bar;
            ex.push_back (std::move (e));
        }
    ExplainEntry e { "regen", "regen.bar", "PRAXIS", scope.bar, {} };
    e.args["bar"] = std::to_string (scope.bar + 1);
    e.args["rhythm"] = scope.rhythm ? "true" : "false";
    e.args["pitch"] = scope.pitch ? "true" : "false";
    ex.push_back (std::move (e));

    Request next = request;
    if (next.mode == Mode::PitchOnly && scope.rhythm && ! scope.pitch)
        next.mode = Mode::Coupled;
    auto result = finish (layers, next, preset, std::move (ex), &aligned, frozen);
    return { std::move (next), std::move (result), {} };
}
}

std::vector<RhythmCandidate> rhythmCandidates (const Layers& current, const Request& request, std::uint64_t newSeed,
                                               const Preset& preset)
{
    std::vector<RhythmCandidate> out (static_cast<std::size_t> (kCandidates));
    for (int k = 0; k < kCandidates; ++k)
    {
        auto& c = out[static_cast<std::size_t> (k)];
        c.seed = newSeed + static_cast<std::uint64_t> (k);
        const auto prep = prepare (request, c.explanation);
        auto seeds = request.seeds;
        seeds.rhythm = c.seed;
        c.layers.hasPitch = true;
        auto& r = c.layers.rhythm;
        r = buildRhythmLayer (prep.params, preset, prep.bars, prep.minIoi, seeds, c.explanation);
        auto& po = c.layers.pitch.perOnset;
        const auto& old = current.pitch.perOnset;
        if (! r.cycleStarts.empty())
        {
            // S-LUCAS2018: separate cycles, the tones run on over the new rhythm.
            for (std::size_t i = 0; i < r.onsets.size() && ! old.empty(); ++i)
                po.push_back (old[i % old.size()]);
            c.valid = ! po.empty();
        }
        else
        {
            c.valid = true;
            std::vector<Onset> onsets;
            for (std::size_t b = 0; b < prep.bars.size() && c.valid; ++b)
            {
                const auto oldIdx = onsetsInBar (current.rhythm, prep.bars[b]);
                auto pattern = barPattern (r, prep.bars[b]);
                c.valid = fitBarToCount (pattern, prep.bars[b], static_cast<int> (oldIdx.size()), prep,
                                         substream (c.seed, Stage::Coupling, static_cast<std::uint32_t> (b)), c.explanation);
                for (auto& o : pattern.onsets)
                {
                    o.onset += prep.bars[b].start;
                    onsets.push_back (std::move (o));
                }
                for (const auto i : oldIdx)
                    po.push_back (old[i]);
            }
            for (std::size_t i = 1; i < onsets.size() && c.valid; ++i)
                c.valid = onsets[i].onset - onsets[i - 1].onset >= prep.minIoi;
            r.onsets = std::move (onsets);
            assignSlots (r);
        }
        if (c.valid)
            c.score = fitScore (c.layers, prep);
    }
    return out;
}

Outcome regenerate (const Request& request, const Result& current, RegenScope scope, std::uint64_t newSeed,
                    const Preset& preset)
{
    if (! scope.rhythm && ! scope.pitch)
        return { request, current, {} };
    if (scope.bar >= 0)
        return newBar (request, current, scope, newSeed, preset);
    if (scope.pitch && ! scope.rhythm)
        return newPitchForRhythm (request, current, newSeed, preset);
    if (! scope.pitch && current.layers.hasPitch)
        return newRhythmForPitch (request, current, newSeed, preset);
    Request next = request;
    next.seeds.rhythm = newSeed;
    if (scope.pitch)
        next.seeds.pitch = newSeed;
    auto result = generate (next, preset);
    return { std::move (next), std::move (result), {} };
}
}
