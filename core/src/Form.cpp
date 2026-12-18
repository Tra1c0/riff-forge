#include "riffcore/Form.h"

#include <algorithm>
#include <string>

#include "riffcore/Cells.h"
#include "riffcore/Json.h"
#include "riffcore/Ops.h"
#include "riffcore/Polymeter.h"
#include "riffcore/RiffTypes.h"
#include "riffcore/Steer.h"

namespace riff
{
namespace
{
ExplainEntry formEntry (std::string ruleId, std::string source)
{
    return { "form", std::move (ruleId), std::move (source), -1, {} };
}

ExplainEntry rhythmEntry (std::string ruleId, std::string source)
{
    return { "rhythm", std::move (ruleId), std::move (source), -1, {} };
}

Tick totalLength (std::span<const Bar> bars)
{
    return bars.empty() ? 0 : bars.back().start + bars.back().sig.barTicks();
}

const Bar* barAt (std::span<const Bar> bars, Tick t)
{
    for (const auto& b : bars)
        if (t >= b.start && t < b.start + b.sig.barTicks())
            return &b;
    return nullptr;
}

bool onBarLine (std::span<const Bar> bars, Tick t)
{
    if (t == totalLength (bars))
        return true;
    const Bar* b = barAt (bars, t);
    return b != nullptr && b->start == t;
}

bool onBeat (std::span<const Bar> bars, Tick t)
{
    const Bar* b = barAt (bars, t);
    return b != nullptr && (t - b->start) % b->sig.beatTicks() == 0;
}

std::vector<TimeSig> sigsOf (std::span<const Bar> bars, Tick from, Tick to)
{
    std::vector<TimeSig> s;
    for (const auto& b : barsWithin (bars, from, to))
        s.push_back (b.sig);
    return s;
}

std::vector<SlotPlan> slotsFor (Schema s, Tick t, const Params& p, int barCount)
{
    std::vector<SlotPlan> v;
    switch (s)
    {
        case Schema::AAAB:
            for (int i = 0; i < 4; ++i)
                v.push_back ({ i < 3 ? 'A' : 'B', false, 0, i * (t / 4), t / 4 });
            break;
        case Schema::ABB:
            v = { { 'A', false, 0, 0, t / 2 }, { 'B', false, 0, t / 2, t / 4 }, { 'B', false, 0, 3 * (t / 4), t / 4 } };
            break;
        case Schema::AAPrime:
            v = { { 'A', false, 0, 0, t / 2 }, { 'A', true, 0, t / 2, t / 2 } };
            break;
        case Schema::Sequence:
        {
            const int n = barCount >= 4 ? 4 : 2;
            const auto& plan = p.pitch.sequencePlan;
            for (int i = 0; i < n; ++i)
                v.push_back ({ 'A', false, plan.empty() ? 0 : plan[static_cast<std::size_t> (i) % plan.size()],
                               i * (t / n), t / n });
            break;
        }
        default:
            v = { { 'A', false, 0, 0, t } };
            break;
    }
    return v;
}

bool possible (Schema s, const Params& p, std::span<const Bar> bars)
{
    const Tick t = totalLength (bars);
    if (t <= 0)
        return false;
    if (s == Schema::Loop)
        return true;
    const int barCount = static_cast<int> (bars.size());
    bool sameBars = true;
    for (const auto& b : bars)
        sameBars = sameBars && b.sig == bars.front().sig;
    auto quarterOk = [&]
    {
        if (t % 4 != 0)
            return false;
        if (onBarLine (bars, t / 4) && onBarLine (bars, t / 2) && onBarLine (bars, 3 * (t / 4)))
            return true;
        return barCount <= 2 && sameBars && (t / 4) % bars.front().sig.beatTicks() == 0;
    };
    auto halfOk = [&] { return t % 2 == 0 && (onBarLine (bars, t / 2) || onBeat (bars, t / 2)); };
    bool ok = false;
    switch (s)
    {
        case Schema::AAAB: case Schema::ABB: ok = quarterOk(); break;
        case Schema::AAPrime: ok = halfOk(); break;
        case Schema::Sequence: ok = barCount >= 4 ? quarterOk() : halfOk(); break;
        default: break;
    }
    if (! ok)
        return false;
    // Every repeated label holds the same sequence of meters.
    const auto slots = slotsFor (s, t, p, barCount);
    for (std::size_t i = 0; i < slots.size(); ++i)
        for (std::size_t j = i + 1; j < slots.size(); ++j)
            if (slots[i].label == slots[j].label
                && sigsOf (bars, slots[i].start, slots[i].start + slots[i].length)
                       != sigsOf (bars, slots[j].start, slots[j].start + slots[j].length))
                return false;
    return true;
}

void append (PatternSpan& dst, const PatternSpan& src, Tick offset)
{
    for (auto o : src.onsets)
    {
        o.onset += offset;
        dst.onsets.push_back (std::move (o));
    }
}

bool sameAttacks (const PatternSpan& a, const PatternSpan& b)
{
    return std::equal (a.onsets.begin(), a.onsets.end(), b.onsets.begin(), b.onsets.end(),
                       [] (const Onset& x, const Onset& y) { return x.onset == y.onset; });
}

int segmentCount (const PatternSpan& p)
{
    int n = 0;
    Tick pos = 0;
    for (const auto& o : p.onsets)
    {
        n += (o.onset > pos ? 1 : 0) + 1;
        pos = o.onset + o.duration;
    }
    return n + (p.length > pos ? 1 : 0);
}

Tick stepAtLeast (Tick grid, Tick minIoi)
{
    Tick s = std::max<Tick> (grid, 1);
    while (s < minIoi)
        s += std::max<Tick> (grid, 1);
    return s;
}
}

std::vector<Bar> barsWithin (std::span<const Bar> bars, Tick from, Tick to)
{
    std::vector<Bar> out;
    for (const auto& b : bars)
    {
        const Tick a = std::max (from, b.start);
        const Tick e = std::min (to, b.start + b.sig.barTicks());
        if (a >= e)
            continue;
        TimeSig sig = b.sig;
        if (e - a != b.sig.barTicks())
            sig.num = std::max (1, (e - a) / b.sig.beatTicks());
        out.push_back ({ sig, a - from });
    }
    return out;
}

std::vector<SlotPlan> planForm (const Params& p, const Preset& preset, std::span<const Bar> bars, Rng& rng,
                                Explanation& ex, Schema* chosen)
{
    const Tick t = totalLength (bars);
    Schema s = p.form.schema;
    std::string source = preset.sourceOf ("form.schema");
    if (p.rhythm.polymeter)
    {
        s = Schema::Loop;      // S-LUCAS2018
        ex.push_back (formEntry ("form.polymeterLoop", "S-LUCAS2018"));
        source = "S-LUCAS2018";
    }
    else if (s == Schema::Auto)
    {
        std::vector<Schema> cand;
        std::vector<int> w;
        for (const auto& [schema, weight] : preset.schemaWeights)
            if (schema != Schema::Auto && weight > 0 && possible (schema, p, bars))
            {
                cand.push_back (schema);
                w.push_back (weight);
            }
        s = cand.empty() ? Schema::Loop : cand[rng.pick (w)];
        source = cand.empty() ? std::string ("PRAXIS") : preset.sourceOf ("schemaWeights." + enumName (s));
    }
    else if (! possible (s, p, bars))
    {
        auto e = formEntry ("form.fallback", "PRAXIS");
        e.args["from"] = enumName (s);
        s = possible (Schema::AAPrime, p, bars) ? Schema::AAPrime : Schema::Loop;
        e.args["to"] = enumName (s);
        ex.push_back (std::move (e));
    }
    auto e = formEntry ("form.schema", source);
    e.args["schema"] = enumName (s);
    ex.push_back (std::move (e));
    if (chosen != nullptr)
        *chosen = s;
    return slotsFor (s, t, p, static_cast<int> (bars.size()));
}

RhythmLayer buildRhythmLayer (const Params& params, const Preset& preset, std::span<const Bar> bars, Tick minIoi,
                              const SeedSet& seeds, Explanation& ex)
{
    RhythmLayer layer;
    const Tick total = totalLength (bars);
    layer.length = total;
    if (total <= 0)
        return layer;
    const auto& rp = params.rhythm;
    const Tick grid = rp.grid;
    const std::span<const int> grouping (params.global.grouping);
    const std::span<const CellDef> cells (preset.cells);

    // 1. Form and riff type.
    auto formRng = substream (seeds.rhythm, Stage::Form, 0);
    layer.slots = planForm (params, preset, bars, formRng, ex, &layer.schema);
    auto typeRng = substream (seeds.rhythm, Stage::RiffType, 0);
    layer.type = chooseRiffType (preset, params, typeRng, ex);
    auto typeOf = [&] (char label)
    {
        if (layer.type != RiffType::Compound)
            return layer.type;
        return label == 'A' ? rp.compoundA : rp.compoundB;
    };

    PatternSpan all;
    all.length = total;
    if (rp.polymeter)
    {
        // 2. Polymeter (S-LUCAS2018): one cycle, steered and accented, unrolled over the riff.
        auto rng = substream (seeds.rhythm, Stage::Polymeter, 0);
        auto cycle = buildCycle (cells, typeOf ('A'), rp, minIoi, rng, ex);
        std::vector<Bar> prefix;
        for (const auto& b : bars)
            if (b.start < cycle.length)
                prefix.push_back (b);
        const SteerContext sc { { prefix, grouping, grid }, minIoi };
        steer (cycle, sc, rp, rng, ex);
        applyAccents (cycle, typeOf ('A'), sc, rp, rng, ex);
        auto unrolled = unrollCycle (cycle, total, rp.seam, grid, minIoi, ex);
        all = std::move (unrolled.span);
        layer.cycleStarts = std::move (unrolled.cycleStarts);
    }
    else
    {
        std::vector<PatternSpan> material (layer.slots.size());
        std::vector<int> firstOfLabel (layer.slots.size(), -1);
        for (std::size_t si = 0; si < layer.slots.size(); ++si)
        {
            const auto& slot = layer.slots[si];
            const int labelIdx = slot.label - 'A';
            for (std::size_t sj = 0; sj < si; ++sj)
                if (layer.slots[sj].label == slot.label)
                {
                    firstOfLabel[si] = static_cast<int> (sj);
                    break;
                }
            const auto local = barsWithin (bars, slot.start, slot.start + slot.length);
            const SteerContext sc { { local, grouping, grid }, minIoi };
            if (firstOfLabel[si] < 0)
            {
                // 3. Material: one phrase per unit (bar piece, or cellLength section inside it).
                PatternSpan pat;
                pat.length = slot.length;
                std::vector<std::pair<Tick, Tick>> units;
                for (const auto& b : local)
                {
                    const Tick end = b.start + b.sig.barTicks();
                    const Tick step = rp.cellLength > 0 ? rp.cellLength : b.sig.barTicks();
                    for (Tick a = b.start; a < end; a += step)
                        units.push_back ({ a, std::min (end, a + step) - a });
                }
                // A new label contrasts with the first one (S-EASLEY2015 schemata): drawn again while its attacks
                // equal the start of slot A (PRAXIS, at most 3 times; uniform types cannot differ).
                const Explanation before = ex;
                for (std::uint32_t draw = 0; draw < 4; ++draw)
                {
                    ex = before;
                    pat.onsets.clear();
                    PatternSpan firstUnit;
                    for (std::size_t u = 0; u < units.size(); ++u)
                    {
                        const auto [at, len] = units[u];
                        const auto uIdx = static_cast<std::uint32_t> (u);
                        if (u > 0)
                        {
                            auto rep = substream (seeds.rhythm, Stage::Form,
                                                  100 + static_cast<std::uint32_t> (labelIdx) * 1000 + uIdx);
                            if (rep.chance (rp.cellRepeatPermille) && len == firstUnit.length)
                            {
                                append (pat, firstUnit, at);
                                continue;
                            }
                        }
                        auto rng = substream (seeds.rhythm, Stage::RhythmCell, static_cast<std::uint32_t> (labelIdx) * 1000 + uIdx
                                                                                    + draw * 100000);
                        const Bar* bar = barAt (bars, slot.start + at);
                        const int barIndex = bar == nullptr ? -1 : static_cast<int> (bar - bars.data());
                        const PhraseContext pc { typeOf (slot.label), len, grid, minIoi, barIndex };
                        auto phrase = buildPhrase (cells, pc, rp, rng, ex);
                        if (u == 0)
                            firstUnit = phrase;
                        append (pat, phrase, at);
                    }
                    PatternSpan first = material[0];
                    std::erase_if (first.onsets, [&] (const Onset& o) { return o.onset >= slot.length; });
                    if (si == 0 || ! sameAttacks (pat, first))
                        break;
                }
                // 4. Type rules, steering and accents over the whole slot.
                auto rng = substream (seeds.rhythm, Stage::RhythmSteer, static_cast<std::uint32_t> (labelIdx));
                applyTypeRules (pat, typeOf (slot.label), sc, rng, ex);
                steer (pat, sc, rp, rng, ex);
                applyAccents (pat, typeOf (slot.label), sc, rp, rng, ex);
                material[si] = std::move (pat);
                continue;
            }

            // 5. Repeated slot: copy; a varied slot changes its tail by named operators.
            PatternSpan pat = material[static_cast<std::size_t> (firstOfLabel[si])];
            pat.length = slot.length;
            if (slot.varied)
            {
                const Tick beat = local.empty() ? kPpq : local.back().sig.beatTicks();
                Tick tailLen = std::max (beat, (slot.length / 4) / grid * grid);
                tailLen = std::min (tailLen, slot.length);
                const Tick tailStart = slot.length - tailLen;
                PatternSpan head, tail;
                head.length = tailStart;
                tail.length = tailLen;
                for (auto o : pat.onsets)
                {
                    if (o.onset < tailStart)
                    {
                        o.duration = std::min (o.duration, tailStart - o.onset);
                        head.onsets.push_back (std::move (o));
                    }
                    else
                    {
                        o.onset -= tailStart;
                        tail.onsets.push_back (std::move (o));
                    }
                }
                const auto tailBars = barsWithin (bars, slot.start + tailStart, slot.start + slot.length);
                const SteerContext tc { { tailBars, grouping, grid }, minIoi };
                const Tick lastHead = head.onsets.empty() ? -minIoi : head.onsets.back().onset;
                auto fits = [&] (const PatternSpan& t)
                { return t.onsets.empty() || t.onsets.front().onset + tailStart - lastHead >= minIoi; };
                // A' differs from A in its attacks (S-EASLEY2015); an operator without effect does not count.
                const PatternSpan plainTail = tail;
                auto changes = [&] (const PatternSpan& t) { return ! sameAttacks (t, plainTail); };
                // A syncopation target also holds for the varied slot: at most the target plus tolerance,
                // but always room for one step, else no variation would be left (PRAXIS).
                auto keepsTarget = [&] (const PatternSpan& t)
                {
                    if (rp.syncopationTarget < 0)
                        return true;
                    PatternSpan whole = head;
                    whole.length = slot.length;
                    append (whole, t, tailStart);
                    const int n = static_cast<int> (local.size());
                    return lhlSyncopation (whole, sc.metric) <= rp.syncopationTarget * n + std::max (1, rp.syncopationTolerance * n);
                };
                const int count = 1 + rp.variationStrength / 400;
                bool any = false;
                const auto& ops = rp.allowedOps;
                for (int k = 0; k < count && ! ops.empty(); ++k)
                {
                    auto rng = substream (seeds.rhythm, Stage::RhythmOps, static_cast<std::uint32_t> (k));
                    const auto first = rng.below (static_cast<std::uint32_t> (ops.size()));
                    auto argFor = [&] (OpId id)
                    {
                        const int segs = segmentCount (tail);
                        switch (id)
                        {
                            case OpId::RhRotate: return rng.range (1, std::max (1, segs - 1));
                            case OpId::RhDisplace: return static_cast<int> (grid);
                            case OpId::RhFragment: return rng.range (1, std::max (1, segs / 2));
                            case OpId::RhSiorosSync: case OpId::RhSiorosDesync: return static_cast<int> (rng.below (16));
                            default: return 0;
                        }
                    };
                    std::vector<OpId> order { ops[first] };
                    for (std::size_t i = 0; i < ops.size(); ++i)
                        if (i != first)
                            order.push_back (ops[i]);
                    for (const auto id : order)
                    {
                        Op op { id, argFor (id) };
                        auto r = applyRhythmOp (tail, op, tc);
                        // With a target the Sioros operators try their other shifts as well.
                        const bool sioros = id == OpId::RhSiorosSync || id == OpId::RhSiorosDesync;
                        for (int retry = 0; sioros && retry < 15 && r && ! (fits (*r) && keepsTarget (*r) && changes (*r)); ++retry)
                        {
                            ++op.a;
                            r = applyRhythmOp (tail, op, tc);
                        }
                        if (! r || ! fits (*r) || ! keepsTarget (*r) || ! changes (*r))
                            continue;
                        tail = std::move (*r);
                        auto e = rhythmEntry ("rhythm.op", id == OpId::RhSiorosSync || id == OpId::RhSiorosDesync
                                                               ? "S-SIOROS2014" : (id == OpId::RhRotate || id == OpId::RhDisplace
                                                                                       ? "S-LUCAS2018" : "PRAXIS"));
                        e.args["op"] = opName (id);
                        e.args["a"] = std::to_string (op.a);
                        ex.push_back (std::move (e));
                        any = true;
                        break;
                    }
                }
                if (! any)
                    ex.push_back (rhythmEntry ("rhythm.op.none", "PRAXIS"));
                // An operator may multiply an accent; a breakdown tail keeps the limit of applyAccents (PRAXIS).
                if (any && typeOf (slot.label) == RiffType::Breakdown)
                {
                    std::size_t room = tail.onsets.size() / 4;
                    for (auto& o : tail.onsets)
                        if ((o.artic & Accent) != 0 && (room == 0 || room-- == 0))
                            o.artic = static_cast<std::uint16_t> (o.artic & ~Accent);
                }
                pat = head;
                pat.length = slot.length;
                append (pat, tail, tailStart);
            }
            material[si] = std::move (pat);
        }
        for (std::size_t si = 0; si < layer.slots.size(); ++si)
            append (all, material[si], layer.slots[si].start);

        // 6. Closing by lengthening (S-EASLEY2015).
        if (params.form.ending == Ending::Lengthen && ! layer.slots.empty())
        {
            const Tick lastStart = layer.slots.back().start;
            std::size_t inLast = 0;
            for (const auto& o : all.onsets)
                inLast += o.onset >= lastStart ? 1 : 0;
            if (inLast >= 2)
            {
                auto& prev = all.onsets[all.onsets.size() - 2];
                const auto& last = all.onsets.back();
                prev.duration = last.onset + last.duration - prev.onset;
                all.onsets.pop_back();
                ex.push_back (formEntry ("form.ending.lengthen", "S-EASLEY2015"));
            }
        }
    }

    // 7. Clean-up and bookkeeping. Without polymeter no note crosses a bar line.
    std::vector<Onset> clean;
    for (auto o : all.onsets)
    {
        if (! rp.polymeter)
            if (const Bar* b = barAt (bars, o.onset))
                o.duration = std::min (o.duration, b->start + b->sig.barTicks() - o.onset);
        o.duration = std::min (o.duration, total - o.onset);
        if (o.duration <= 0 || o.onset < 0)
            continue;
        if (! clean.empty() && (o.onset - clean.back().onset < minIoi || o.onset < clean.back().onset + clean.back().duration))
        {
            auto e = rhythmEntry ("rhythm.minIoi.drop", "PRAXIS");
            e.args["tick"] = std::to_string (o.onset);
            ex.push_back (std::move (e));
            continue;
        }
        clean.push_back (std::move (o));
    }
    layer.onsets = std::move (clean);
    for (const auto& o : layer.onsets)
    {
        int slot = 0;
        for (std::size_t si = 0; si < layer.slots.size(); ++si)
            if (o.onset >= layer.slots[si].start)
                slot = static_cast<int> (si);
        layer.slotOfOnset.push_back (slot);
    }
    for (const auto& s : layer.slots)
        layer.typeOfSlot.push_back (typeOf (s.label));
    return layer;
}

RhythmLayer uniformGridLayer (const Params& params, std::span<const Bar> bars, Tick minIoi)
{
    RhythmLayer layer;
    layer.length = totalLength (bars);
    layer.schema = Schema::Loop;
    layer.type = params.rhythm.riffType == RiffType::Auto ? RiffType::PedalTone : params.rhythm.riffType;
    layer.slots = { { 'A', false, 0, 0, layer.length } };
    layer.typeOfSlot = { layer.type };
    const Tick s = stepAtLeast (params.rhythm.grid, minIoi);
    for (const auto& b : bars)
    {
        const Tick end = b.start + b.sig.barTicks();
        const auto first = layer.onsets.size();
        // Bars shorter than the step are passed over until the interval is long enough again.
        if (! layer.onsets.empty() && b.start - layer.onsets.back().onset < minIoi)
            continue;
        for (Tick t = b.start; t + s <= end; t += s)
            layer.onsets.push_back ({ t, s, 0, {} });
        if (layer.onsets.size() > first)
            layer.onsets.back().duration = end - layer.onsets.back().onset;
        else
            layer.onsets.push_back ({ b.start, end - b.start, 0, {} });
    }
    layer.slotOfOnset.assign (layer.onsets.size(), 0);
    return layer;
}
}
