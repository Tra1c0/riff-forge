#include "riffcore/Cells.h"

#include <algorithm>
#include <numeric>

#include "riffcore/Euclid.h"

namespace riff
{
Tick CellDef::length() const
{
    Tick sum = 0;
    for (const auto& e : elems)
        sum += e.duration;
    return sum;
}

Tick CellDef::shortestNote() const
{
    Tick best = 0;
    for (const auto& e : elems)
        if (! e.rest && (best == 0 || e.duration < best))
            best = e.duration;
    return best;
}

std::optional<CellElem> parseCellToken (std::string_view token)
{
    CellElem e;
    if (! token.empty() && token.front() == 'r')
    {
        e.rest = true;
        token.remove_prefix (1);
    }
    if (! token.empty() && token.back() == '>')
    {
        e.accent = true;
        token.remove_suffix (1);
    }
    if (e.rest && e.accent)
        return std::nullopt;
    const auto d = parseDuration (token);
    if (! d || *d <= 0)
        return std::nullopt;
    e.duration = *d;
    return e;
}
}

namespace riff
{
namespace
{
ExplainEntry entry (std::string ruleId, std::string source, int bar)
{
    return { "rhythm", std::move (ruleId), std::move (source), bar, {} };
}

bool sparse (const CellDef& c)
{
    std::size_t attacks = 0;
    for (const auto& el : c.elems)
        attacks += el.rest ? 0 : 1;
    return static_cast<Tick> (attacks) * kQuarter < c.length();
}

bool hasType (const CellDef& c, RiffType t)
{
    return std::find (c.types.begin(), c.types.end(), t) != c.types.end();
}

PatternSpan cellPhrase (std::span<const CellDef> cells, const PhraseContext& ctx, const RhythmParams& rp, Rng& rng,
                        Explanation& ex)
{
    // Motif logic "cell -> repetition" (research section 2); class preferences PRAXIS.
    PatternSpan out;
    out.length = ctx.length;
    Tick pos = 0;
    const CellDef* prev = nullptr;

    // Lengths that the usable cells can fill without a remainder (additive filling, PRAXIS).
    Tick unit = ctx.length;
    std::vector<Tick> lengths;
    for (const auto& c : cells)
        if (hasType (c, ctx.type) && c.weight > 0 && c.shortestNote() >= ctx.minIoi && c.length() > 0)
        {
            lengths.push_back (c.length());
            unit = std::gcd (unit, c.length());
        }
    std::vector<bool> fillable (unit > 0 ? static_cast<std::size_t> (ctx.length / unit) + 1 : 1, false);
    fillable[0] = true;
    for (std::size_t r = 1; r < fillable.size(); ++r)
        for (const Tick l : lengths)
            if (const auto n = static_cast<std::size_t> (l / unit); n <= r && fillable[r - n])
                fillable[r] = true;
    auto leavesFillable = [&] (const CellDef* c)
    { return c->weight > 0 && fillable[static_cast<std::size_t> ((ctx.length - pos - c->length()) / unit)]; };

    while (pos < ctx.length)
    {
        std::vector<const CellDef*> fit;
        for (const auto& c : cells)
            if (hasType (c, ctx.type) && c.length() <= ctx.length - pos && c.shortestNote() >= ctx.minIoi)
                fit.push_back (&c);

        if (fit.empty())
        {
            const Tick r = ctx.length - pos;
            auto e = entry ("rhythm.fill", "PRAXIS", ctx.bar);
            e.args["ticks"] = std::to_string (r);
            if (r >= ctx.minIoi)
                out.onsets.push_back ({ pos, r, 0, {} });
            else if (! out.onsets.empty() && out.onsets.back().onset + out.onsets.back().duration == pos)
            {
                // Too short for a note: the last note rings into it instead of leaving a sliver of rest that no player
                // reads (PRAXIS).
                out.onsets.back().duration += r;
                e.args["tied"] = "true";
            }
            else
                e.args["rest"] = "true";
            ex.push_back (std::move (e));
            break;
        }

        if (std::any_of (fit.begin(), fit.end(), leavesFillable))
            std::erase_if (fit, [&] (const CellDef* c) { return ! leavesFillable (c); });

        // A sparse cell (fewer attacks than beats, e.g. quarter + quarter rest) is a breather, not a motif: it does not
        // follow itself while another cell fits, so a phrase never turns into hit-pause-hit-pause (PRAXIS).
        if (prev != nullptr && sparse (*prev) && fit.size() > 1)
            std::erase_if (fit, [&] (const CellDef* c) { return c == prev; });

        const CellDef* cell = nullptr;
        if (prev != nullptr && std::find (fit.begin(), fit.end(), prev) != fit.end() && rng.chance (rp.cellRepeatPermille))
            cell = prev;
        else
        {
            auto ofClass = [&] (const char* cls)
            {
                std::vector<const CellDef*> v;
                for (const auto* c : fit)
                    if (c->cls == cls)
                        v.push_back (c);
                return v;
            };
            std::vector<const CellDef*> pool = fit;
            const auto gallops = ofClass ("gallop");
            const auto tremolos = ofClass ("tremolo");
            if (! gallops.empty() && rng.chance (rp.gallopPermille))
                pool = gallops;
            else if (! tremolos.empty() && rng.chance (rp.tremoloPermille))
                pool = tremolos;
            std::vector<int> weights;
            for (const auto* c : pool)
                weights.push_back (c->weight);
            cell = pool[rng.pick (weights)];
        }

        const auto first = out.onsets.size();
        Tick t = pos;
        for (const auto& el : cell->elems)
        {
            if (! el.rest)
                out.onsets.push_back ({ t, el.duration, static_cast<std::uint16_t> (el.accent ? Accent : 0), cell->id });
            t += el.duration;
        }
        if (out.onsets.size() - first >= 2 && rng.chance (rp.restPermille))
        {
            out.onsets.pop_back();
            ex.push_back (entry ("rhythm.rest", "PRAXIS", ctx.bar));
        }
        auto e = entry ("rhythm.cell", cell->source, ctx.bar);
        e.args["cell"] = cell->id;
        ex.push_back (std::move (e));
        pos += cell->length();
        prev = cell;
    }
    return out;
}
}

PatternSpan buildPhrase (std::span<const CellDef> cells, const PhraseContext& ctx, const RhythmParams& rp, Rng& rng,
                         Explanation& ex)
{
    if (rp.source == RhythmSource::Euclid && rp.euclidK >= 1 && rp.euclidK <= rp.euclidN && ctx.grid > 0)
    {
        // S-TOUSSAINT2005: E(k,n) repeated and cut at the phrase length.
        const auto unit = euclidPattern (rp.euclidK, rp.euclidN, rp.euclidRotation, ctx.grid);
        PatternSpan out;
        out.length = ctx.length;
        for (Tick base = 0; base < ctx.length; base += unit.length)
            for (const auto& o : unit.onsets)
            {
                const Tick on = base + o.onset;
                if (on >= ctx.length)
                    break;
                out.onsets.push_back ({ on, std::min (o.duration, ctx.length - on), 0, {} });
            }
        bool tooFast = false;
        for (std::size_t i = 1; i < out.onsets.size(); ++i)
            tooFast = tooFast || out.onsets[i].onset - out.onsets[i - 1].onset < ctx.minIoi;
        if (! tooFast && ! out.onsets.empty())
        {
            auto e = entry ("rhythm.euclid", "S-TOUSSAINT2005", ctx.bar);
            e.args["k"] = std::to_string (rp.euclidK);
            e.args["n"] = std::to_string (rp.euclidN);
            e.args["rotation"] = std::to_string (rp.euclidRotation);
            ex.push_back (std::move (e));
            return out;
        }
        ex.push_back (entry ("rhythm.euclid.tooFast", "PRAXIS", ctx.bar));
    }
    return cellPhrase (cells, ctx, rp, rng, ex);
}
}
