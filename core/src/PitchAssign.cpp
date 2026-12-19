#include "riffcore/PitchAssign.h"

#include <algorithm>
#include <numeric>
#include <string>

#include "riffcore/MetricWeights.h"
#include "riffcore/Ops.h"
#include "riffcore/PitchCell.h"
#include "riffcore/Scales.h"

namespace riff
{
namespace
{
ExplainEntry pitchEntry (const char* rule, const char* source, int bar = -1)
{
    return { "pitch", rule, source, bar, {} };
}

int barIndexAt (std::span<const Bar> bars, Tick t)
{
    int idx = 0;
    for (std::size_t i = 0; i < bars.size(); ++i)
        if (bars[i].start <= t)
            idx = static_cast<int> (i);
    return idx;
}

bool onBarStart (std::span<const Bar> bars, Tick t)
{
    return std::any_of (bars.begin(), bars.end(), [t] (const Bar& b) { return b.start == t; });
}

/** Operator drawn for label B and for varied slots (phase 3 plan, P3.4 rule 1). */
Op drawOp (const PitchParams& pp, const PitchCell& a, Rng& rng)
{
    const auto& ops = pp.allowedOps;
    const OpId id = ops[rng.below (static_cast<std::uint32_t> (ops.size()))];
    int arg = 0;
    switch (id)
    {
        case OpId::PiSequence:
            arg = pp.sequencePlan.empty() ? 2 : pp.sequencePlan[1 % pp.sequencePlan.size()];
            if (arg == 0)
                arg = 2;
            break;
        case OpId::PiInvert:
            arg = a.degrees.empty() ? 0 : a.degrees.front();
            break;
        case OpId::PiFragment:
            arg = rng.range (1, std::max (1, static_cast<int> (a.degrees.size()) / 2));
            break;
        default:
            break;
    }
    return { id, arg };
}

void pushOpEntry (Explanation& ex, Op op, int bar)
{
    auto e = pitchEntry ("pitch.op", op.id == OpId::PiSequence ? "S-EASLEY2015" : "PRAXIS", bar);
    e.args["op"] = opName (op.id);
    e.args["a"] = std::to_string (op.a);
    ex.push_back (std::move (e));
}

const char* typeName (RiffType t)
{
    switch (t)
    {
        case RiffType::StraightOpen: return "straightOpen";
        case RiffType::Breakdown: return "breakdown";
        case RiffType::LongDurations: return "longDurations";
        case RiffType::PedalTone: return "pedalTone";
        case RiffType::WeakBeatSyncopation: return "weakBeatSyncopation";
        case RiffType::Tremolo: return "tremolo";
        case RiffType::Compound: return "compound";
        default: return "auto";
    }
}
}

PitchLayer assignPitches (const RhythmLayer& layer, std::span<const Bar> bars, const Params& params,
                          const SeedSet& seeds, Explanation& ex)
{
    const auto& pp = params.pitch;
    const auto& onsets = layer.onsets;
    const std::size_t count = onsets.size();
    PitchLayer out;
    out.perOnset.resize (count);
    if (count == 0)
        return out;

    const int root = resolveRoot (params);
    const auto cands = candidateDegrees (pp, root, params.global.instrument, params.playability.maxFret, ex);
    const Tick grid = params.rhythm.grid;
    const std::span<const int> grouping (params.global.grouping);
    const int sbs = pp.strongBeatStabilityPermille;
    const bool stable = sbs >= 500;

    // Onsets that the rules see: the first cycle copy (S-LUCAS2018), at least P onsets.
    std::size_t ruleCount = count;
    if (layer.cycleStarts.size() >= 2)
    {
        ruleCount = 0;
        while (ruleCount < count && onsets[ruleCount].onset < layer.cycleStarts[1])
            ++ruleCount;
        ruleCount = std::max<std::size_t> (1, ruleCount);
    }
    const std::size_t P = static_cast<std::size_t> (std::max (0, pp.pitchCycleLength));
    ruleCount = std::min (count, std::max (ruleCount, P));

    // 1. Cells per label.
    auto cellRng = substream (seeds.pitch, Stage::PitchCell, 0);
    const PitchCell cellA = generatePitchCell (pp.cellLength, pp, cands, cellRng, ex);
    auto cellOfLabel = [&, cache = std::vector<std::pair<char, PitchCell>> {}] (char label) mutable -> PitchCell
    {
        if (label == 'A')
            return cellA;
        for (const auto& [l, c] : cache)
            if (l == label)
                return c;
        PitchCell c;
        bool done = false;
        if (label == 'B')
        {
            auto opsRng = substream (seeds.pitch, Stage::PitchOps, 0);
            if (opsRng.chance (500) && ! pp.allowedOps.empty())   // PRAXIS
            {
                const Op op = drawOp (pp, cellA, opsRng);
                c = applyPitchOp (cellA, op, cands);
                pushOpEntry (ex, op, -1);
                done = true;
            }
        }
        if (! done)
        {
            auto rng = substream (seeds.pitch, Stage::PitchCell, static_cast<std::uint32_t> (label - 'A'));
            c = generatePitchCell (pp.cellLength, pp, cands, rng, ex);
        }
        cache.push_back ({ label, c });
        return c;
    };

    const auto& slots = layer.slots;
    for (std::size_t si = 0; si < std::max<std::size_t> (1, slots.size()); ++si)
    {
        const SlotPlan slot = slots.empty() ? SlotPlan { 'A', false, 0, 0, layer.length } : slots[si];
        const RiffType type = si < layer.typeOfSlot.size() ? layer.typeOfSlot[si] : layer.type;
        std::vector<std::size_t> idx;
        for (std::size_t i = 0; i < ruleCount; ++i)
        {
            const int s = i < layer.slotOfOnset.size() ? layer.slotOfOnset[i] : 0;
            if (static_cast<std::size_t> (s) == si)
                idx.push_back (i);
        }
        if (idx.empty())
            continue;
        const int slotBar = barIndexAt (bars, slot.start);

        // 2. Slot variants: sequence transposition (S-EASLEY2015), varied tail, call and response.
        PitchCell base = cellOfLabel (slot.label);
        if (slot.transpose != 0)
            base = applyPitchOp (base, Op { OpId::PiSequence, slot.transpose }, cands);
        if (base.degrees.empty())
            base.degrees = { 0 };
        PitchCell tailCell = base;
        Tick tailStart = slot.start + slot.length;
        if (slot.varied && ! pp.allowedOps.empty())
        {
            const Bar& lastBar = bars.empty() ? Bar {} : bars[static_cast<std::size_t> (barIndexAt (bars, slot.start + slot.length - 1))];
            Tick tailLen = std::max (lastBar.sig.beatTicks(), (slot.length / 4) / grid * grid);   // as in P2.9
            tailLen = std::min (tailLen, slot.length);
            tailStart = slot.start + slot.length - tailLen;
            auto opsRng = substream (seeds.pitch, Stage::PitchOps, 1);
            const Op op = drawOp (pp, base, opsRng);
            tailCell = applyPitchOp (base, op, cands);
            pushOpEntry (ex, op, slotBar);
        }
        const Tick half = slot.start + slot.length / 2;
        auto cellFor = [&] (Tick onset) -> PitchCell
        {
            PitchCell c = onset >= tailStart ? tailCell : base;
            if (pp.callResponse && onset >= half)   // S-WIKI-FUNK term, rule PRAXIS
                c = applyPitchOp (c, Op { OpId::PiInvert, base.degrees.front() }, cands);
            return c;
        };
        auto toneAt = [&] (std::size_t i, std::size_t k)
        {
            const auto c = cellFor (onsets[i].onset);
            return c.degrees[k % c.degrees.size()];
        };
        // A slot shorter than two holds still changes pitch once in its middle; otherwise a short slot (fast feel,
        // short form parts) would hold the root throughout and its motif would never sound (PRAXIS).
        const Tick hold = std::max<Tick> (1, std::min (pp.holdTicks, slot.length / 2));
        auto holdIndex = [&] (std::size_t i) { return static_cast<std::size_t> ((onsets[i].onset - slot.start) / hold); };

        // 3. Roles per riff type (S-GARZA2021); all numbers PRAXIS.
        auto rng = substream (seeds.pitch, Stage::PitchAssign, static_cast<std::uint32_t> (si));
        std::size_t next = 0;
        auto& po = out.perOnset;
        const std::size_t n = idx.size();
        switch (type)
        {
            case RiffType::PedalTone:
            {
                std::size_t breaks = (n * static_cast<std::size_t> (1000 - pp.pedalPermille) + 500) / 1000;
                if (pp.pedalPermille < 1000 && n >= 2)
                    breaks = std::max<std::size_t> (breaks, 1);
                std::vector<Tick> durs;
                for (auto i : idx)
                    durs.push_back (onsets[i].duration);
                std::sort (durs.begin(), durs.end());
                const Tick median = durs[durs.size() / 2];
                std::vector<std::pair<long long, std::size_t>> scored;   // (score, position in idx)
                for (std::size_t j = 0; j < n; ++j)
                {
                    const auto& o = onsets[idx[j]];
                    long long score = (o.artic & Accent) ? 400 : 0;
                    if (o.duration >= 2 * median)
                        score += 200;
                    const int w = weightAt (bars, grouping, grid, o.onset);
                    score += static_cast<long long> (-w) * (sbs - 500) / 5;
                    score += rng.below (100);
                    if (! (stable && onBarStart (bars, o.onset)))
                        scored.push_back ({ score, j });
                }
                std::stable_sort (scored.begin(), scored.end(), [] (const auto& x, const auto& y) { return x.first > y.first; });
                std::vector<bool> isBreak (n, false);
                for (std::size_t b = 0; b < std::min (breaks, scored.size()); ++b)
                    isBreak[scored[b].second] = true;
                for (std::size_t j = 0; j < n; ++j)
                {
                    auto& ps = po[idx[j]];
                    if (isBreak[j])
                        ps = { Role::Break, toneAt (idx[j], next++), 0, false };
                    else
                        ps = { Role::Pedal, 0, 0, false };
                }
                break;
            }
            case RiffType::Tremolo:
                for (auto i : idx)
                {
                    const auto k = holdIndex (i);
                    po[i] = stable && k == 0 ? PitchSlot { Role::Root, 0, 0, false } : PitchSlot { Role::Break, toneAt (i, k), 0, false };
                }
                break;
            case RiffType::Breakdown:
            {
                std::size_t breaks = 0;
                for (auto i : idx)
                {
                    po[i] = { Role::Root, 0, 0, false };
                    if ((onsets[i].artic & Accent) && rng.chance (1000 - pp.pedalPermille))
                    {
                        po[i] = { Role::Break, toneAt (i, next++), 0, false };
                        ++breaks;
                    }
                }
                // A breakdown of four or more hits sounds its motif at least once (PRAXIS): its last accent leaves the
                // root. Without it the drawn motif would never sound. Unaccented hits stay on the root (S-GARZA2021).
                if (breaks == 0 && n >= 4 && pp.pedalPermille < 1000)
                    for (auto it = idx.rbegin(); it != idx.rend(); ++it)
                        if ((onsets[*it].artic & Accent) != 0)
                        {
                            po[*it] = { Role::Break, toneAt (*it, next++), 0, false };
                            break;
                        }
                if (si + 1 == std::max<std::size_t> (1, slots.size()))
                    po[idx.back()].chord = true;
                break;
            }
            case RiffType::LongDurations:
                for (std::size_t j = 0; j < n; ++j)
                {
                    const int d = toneAt (idx[j], next++);
                    po[idx[j]] = { Role::Chord, j == 0 && stable ? 0 : d, 0, false };
                }
                break;
            default:   // StraightOpen, WeakBeatSyncopation
                for (auto i : idx)
                {
                    const auto k = holdIndex (i);
                    po[i] = { Role::Chord, stable && k == 0 ? 0 : toneAt (i, k), 0, false };
                }
                break;
        }

        if (pp.callResponse)
        {
            for (auto it = idx.rbegin(); it != idx.rend(); ++it)
                if (po[*it].role == Role::Break || po[*it].role == Role::Chord)
                {
                    po[*it].degree = 0;
                    break;
                }
            ex.push_back (pitchEntry ("pitch.callResponse", "S-WIKI-FUNK", slotBar));
        }

        // 4. Root plan, 5. chords.
        int nBreaks = 0, nPedal = 0;
        for (auto i : idx)
        {
            auto& ps = po[i];
            const auto bar = static_cast<std::size_t> (barIndexAt (bars, onsets[i].onset));
            ps.rootOffset = pp.rootPlan.empty() ? 0 : pp.rootPlan[bar % pp.rootPlan.size()];
            switch (pp.chordOn)
            {
                case ChordPlacement::None: ps.chord = false; break;
                case ChordPlacement::All: ps.chord = true; break;
                case ChordPlacement::Breaks: ps.chord = ps.chord || ps.role == Role::Break || ps.role == Role::Chord; break;
                case ChordPlacement::Accents: ps.chord = ps.chord || (onsets[i].artic & Accent) != 0; break;
            }
            nBreaks += ps.role == Role::Break ? 1 : 0;
            nPedal += ps.role == Role::Pedal ? 1 : 0;
        }
        auto e = pitchEntry ("pitch.roles", "S-GARZA2021", slotBar);
        e.args["breaks"] = std::to_string (nBreaks);
        e.args["pedal"] = std::to_string (nPedal);
        e.args["type"] = typeName (type);
        ex.push_back (std::move (e));
    }

    // 6. Pitch cycle separate from the rhythm cycle (S-LUCAS2018).
    if (P > 0)
    {
        for (std::size_t i = P; i < count; ++i)
            out.perOnset[i] = out.perOnset[i % P];
    }
    else if (ruleCount < count)
    {
        // Every cycle copy repeats the entries of the first one, by index inside the copy.
        std::size_t copyStart = 0;
        for (std::size_t c = 1, i = ruleCount; i < count; ++i)
        {
            while (c < layer.cycleStarts.size() && onsets[i].onset >= layer.cycleStarts[c])
            {
                copyStart = i;
                ++c;
            }
            out.perOnset[i] = out.perOnset[(i - copyStart) % ruleCount];
        }
    }
    return out;
}

std::vector<Event> realizeEvents (const RhythmLayer& layer, const PitchLayer* pitches, const Params& params, Explanation& ex)
{
    std::vector<Event> events;
    events.reserve (layer.onsets.size());
    const auto& inst = params.global.instrument;
    const int root = resolveRoot (params);
    const int highest = (inst.openMidi.empty() ? 64 : inst.openMidi.back()) + params.playability.maxFret;
    const ChordShape* chord = findChord (params.pitch.chordId);
    if (chord == nullptr)
        chord = findChord ("power5");
    bool openLogged = false;

    for (std::size_t i = 0; i < layer.onsets.size(); ++i)
    {
        const auto& o = layer.onsets[i];
        Event e;
        e.onset = o.onset;
        e.duration = o.duration;
        e.artic = o.artic;
        e.slot = i < layer.slotOfOnset.size() ? layer.slotOfOnset[i] : 0;
        if (pitches == nullptr || i >= pitches->perOnset.size())
        {
            e.role = Role::Unassigned;
            events.push_back (std::move (e));
            continue;
        }
        const auto& ps = pitches->perOnset[i];
        e.role = ps.role;
        const auto ps_ = static_cast<std::size_t> (params.pitch.pedalString);
        if (ps.role == Role::Pedal && params.pitch.pedalOpen && ps_ < inst.openMidi.size())
        {
            e.notes.push_back ({ inst.openMidi[ps_], -1, -1 });
            if (! openLogged)
            {
                ex.push_back (pitchEntry ("pitch.pedal.openString", "PRAXIS"));
                openLogged = true;
            }
        }
        else
        {
            const int base = root + ps.rootOffset + ps.degree;
            e.notes.push_back ({ base, -1, -1 });
            if (ps.chord)
                for (int iv : chord->intervals)
                    if (iv != 0 && base + iv <= highest)   // the lowest tone always stays
                        e.notes.push_back ({ base + iv, -1, -1 });
        }
        events.push_back (std::move (e));
    }
    return events;
}
}
