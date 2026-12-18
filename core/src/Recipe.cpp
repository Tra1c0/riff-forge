#include "riffcore/Recipe.h"

#include <algorithm>
#include <cstdlib>

#include "PipelineDetail.h"
#include "riffcore/Fretboard.h"
#include "riffcore/PitchCell.h"
#include "riffcore/Scales.h"

namespace riff
{
using namespace detail;

namespace
{
const char* sourceOfOp (OpId id)
{
    switch (id)
    {
        case OpId::RhRotate: case OpId::RhDisplace: return "S-LUCAS2018";
        case OpId::RhSiorosSync: case OpId::RhSiorosDesync: return "S-SIOROS2014";
        case OpId::PiSequence: return "S-EASLEY2015";
        default: return "PRAXIS";
    }
}

/** Rhythm operator on the onsets in [from, to); the tones of the range run on in order. */
bool varyRhythm (Layers& layers, Op op, Tick from, Tick to, const Prepared& prep)
{
    auto& on = layers.rhythm.onsets;
    const auto isBefore = [] (const Onset& o, Tick t) { return o.onset < t; };
    const auto first = std::lower_bound (on.begin(), on.end(), from, isBefore) - on.begin();
    const auto last = std::lower_bound (on.begin(), on.end(), to, isBefore) - on.begin();
    if (first == last)
        return false;

    PatternSpan pattern;
    pattern.length = to - from;
    for (auto i = first; i < last; ++i)
    {
        auto o = on[static_cast<std::size_t> (i)];
        o.onset -= from;
        pattern.onsets.push_back (std::move (o));
    }
    const auto bars = barsWithin (prep.bars, from, to);
    const SteerContext sc { { bars, prep.params.global.grouping, prep.params.rhythm.grid }, prep.minIoi };
    auto varied = applyRhythmOp (pattern, op, sc);
    if (! varied)
        return false;
    // The attack distance to the neighbouring slots stays playable.
    if (first > 0 && from + varied->onsets.front().onset - on[static_cast<std::size_t> (first - 1)].onset < prep.minIoi)
        return false;
    if (static_cast<std::size_t> (last) < on.size()
        && on[static_cast<std::size_t> (last)].onset - from - varied->onsets.back().onset < prep.minIoi)
        return false;

    for (auto& o : varied->onsets)
        o.onset += from;
    const std::size_t count = varied->onsets.size();
    on.erase (on.begin() + first, on.begin() + last);
    on.insert (on.begin() + first, varied->onsets.begin(), varied->onsets.end());
    assignSlots (layers.rhythm);
    if (layers.hasPitch)
    {
        auto& po = layers.pitch.perOnset;
        const std::vector<PitchSlot> old (po.begin() + first, po.begin() + last);
        std::vector<PitchSlot> tones;
        for (std::size_t i = 0; i < count; ++i)
            tones.push_back (old[i % old.size()]);
        po.erase (po.begin() + first, po.begin() + last);
        po.insert (po.begin() + first, tones.begin(), tones.end());
    }
    return true;
}

/** Pitch operator on the degrees of the Break and Chord onsets in [from, to). */
bool varyPitch (Layers& layers, Op op, Tick from, Tick to, const Prepared& prep)
{
    if (! layers.hasPitch)
        return false;
    std::vector<std::size_t> idx;
    PitchCell cell;
    for (std::size_t i = 0; i < layers.rhythm.onsets.size(); ++i)
    {
        const Tick t = layers.rhythm.onsets[i].onset;
        const auto& slot = layers.pitch.perOnset[i];
        if (t < from || t >= to || (slot.role != Role::Break && slot.role != Role::Chord))
            continue;
        idx.push_back (i);
        cell.degrees.push_back (slot.degree);
    }
    if (idx.empty())
        return false;
    Explanation ignored;
    const auto& p = prep.params;
    const auto candidates = candidateDegrees (p.pitch, resolveRoot (p), p.global.instrument, p.playability.maxFret, ignored);
    const auto varied = applyPitchOp (cell, op, candidates);
    for (std::size_t k = 0; k < idx.size(); ++k)
        layers.pitch.perOnset[idx[k]].degree = varied.degrees[k];
    return true;
}
}

int appendStep (Recipe& recipe, const Step& step)
{
    int removed = 0;
    if (! std::holds_alternative<EditStep> (step))
        removed = static_cast<int> (std::erase_if (recipe.steps, [] (const Step& s) { return std::holds_alternative<EditStep> (s); }));
    recipe.steps.push_back (step);
    return removed;
}

Outcome replay (const Recipe& recipe, const Preset& preset)
{
    Outcome state { recipe.base, generate (recipe.base, preset), {} };
    std::vector<std::string> notices;
    std::vector<EditStep> edits;
    for (const auto& step : recipe.steps)
    {
        if (const auto* e = std::get_if<EditStep> (&step))
        {
            edits.push_back (*e);
            continue;
        }
        if (! edits.empty())        // only in files written by hand, see appendStep
        {
            edits.clear();
            notices.push_back ("recipe.editsDropped");
        }
        if (const auto* r = std::get_if<RegenStep> (&step))
            state = regenerate (state.request, state.result, r->scope, r->seed, preset);
        else
            state = applyVariation (state.request, state.result, std::get<VariationStep> (step), preset);
        notices.insert (notices.end(), state.notices.begin(), state.notices.end());
    }
    if (! edits.empty())
    {
        state.result = applyEdits (state.result, edits, state.request, preset);
        const auto& ex = state.result.riff.explanation;
        const auto applied = std::count_if (ex.begin(), ex.end(), [] (const ExplainEntry& e) { return e.ruleId.starts_with ("edit."); });
        if (static_cast<std::size_t> (applied) < edits.size())
            notices.push_back ("edit.skipped");
    }
    state.notices = std::move (notices);
    return state;
}

Outcome applyVariation (const Request& request, const Result& current, const VariationStep& step, const Preset& preset)
{
    const Outcome unchanged { request, current, { "variation.notApplicable" } };
    Explanation ignored;
    const auto prep = prepare (request, ignored);
    Layers layers = current.layers;
    Tick from = 0, to = layers.rhythm.length;
    if (step.slot >= 0 && layers.rhythm.cycleStarts.empty())
    {
        if (static_cast<std::size_t> (step.slot) >= layers.rhythm.slots.size())
            return unchanged;
        const auto& slot = layers.rhythm.slots[static_cast<std::size_t> (step.slot)];
        from = slot.start;
        to = slot.start + slot.length;
    }
    const bool ok = isRhythmOp (step.op.id) ? varyRhythm (layers, step.op, from, to, prep)
                                            : varyPitch (layers, step.op, from, to, prep);
    if (! ok)
        return unchanged;
    auto ex = keepEntries (current.riff.explanation, [] (const ExplainEntry&) { return true; });
    ExplainEntry e { "regen", "variation." + opName (step.op.id), sourceOfOp (step.op.id), -1, {} };
    e.args["slot"] = std::to_string (step.slot);
    e.args["a"] = std::to_string (step.op.a);
    ex.push_back (std::move (e));
    return { request, finish (layers, request, preset, std::move (ex)), {} };
}

Result applyEdits (const Result& current, std::span<const EditStep> edits, const Request& request, const Preset&)
{
    constexpr int kMaxTranspose = 48;       // PRAXIS: wider than any instrument allows
    Result out = current;
    auto& riff = out.riff;
    Explanation ignored;
    const auto prep = prepare (request, ignored);
    const auto& p = prep.params;
    bool changed = false;
    for (const auto& edit : edits)
    {
        if (edit.eventIndex < 0 || static_cast<std::size_t> (edit.eventIndex) >= riff.events.size())
            continue;
        const auto i = static_cast<std::size_t> (edit.eventIndex);
        auto& e = riff.events[i];
        const int bar = barIndexAt (riff.bars, e.onset);
        switch (edit.kind)
        {
            case EditKind::TogglePalmMute: e.artic = static_cast<std::uint16_t> (e.artic ^ PalmMute); break;
            case EditKind::ToggleAccent: e.artic = static_cast<std::uint16_t> (e.artic ^ Accent); break;
            case EditKind::MakeRest: riff.events.erase (riff.events.begin() + edit.eventIndex); break;
            case EditKind::Transpose:
            {
                if (e.notes.empty() || std::abs (edit.value) > kMaxTranspose)
                    continue;
                for (auto& n : e.notes)
                    n = { n.midi + edit.value, -1, -1 };
                std::vector<std::uint8_t> frozen (riff.events.size(), 1);
                frozen[i] = 0;
                solveFretboard (riff.events, p.global.instrument, p.playability, p.pitch, p.technique, frozen, ignored);
                break;
            }
        }
        changed = true;
        ExplainEntry entry { "regen", "edit." + enumName (edit.kind), "PRAXIS", bar, {} };
        entry.args["event"] = std::to_string (edit.eventIndex);
        if (edit.kind == EditKind::Transpose)
            entry.args["value"] = std::to_string (edit.value);
        riff.explanation.push_back (std::move (entry));
    }
    if (! changed)
        return out;
    dropBrokenLegato (riff.events);
    assignPicking (riff.events, riff.bpm, p.technique, p.playability);
    out.playability = analyzePlayability (riff, p);
    out.metrics = computeMetrics (riff, p, out.playability);
    return out;
}
}
