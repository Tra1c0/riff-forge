#include "riffcore/Fretboard.h"

#include <algorithm>
#include <climits>
#include <cstdlib>
#include <string>

namespace riff
{
namespace
{
struct Grip
{
    std::vector<int> strings;
    std::vector<int> frets;
    int pos = -1;       // lowest fretted fret, -1 = open strings only
    int low = 0;        // lowest string
    int node = 0;
};

ExplainEntry fbEntry (const char* rule, const char* source, std::size_t event)
{
    return { "fretboard", rule, source, -1, { { "event", std::to_string (event) } } };
}

int spanOf (const std::vector<int>& frets, std::uint16_t artic)
{
    if (artic & Tap)
        return 0;   // tapped tones do not count for the hand span
    int lo = INT_MAX, hi = INT_MIN;
    for (int f : frets)
        if (f > 0)
        {
            lo = std::min (lo, f);
            hi = std::max (hi, f);
        }
    return lo == INT_MAX ? 0 : hi - lo;
}

int positionOf (const std::vector<int>& frets)
{
    int lo = INT_MAX;
    for (int f : frets)
        if (f > 0)
            lo = std::min (lo, f);
    return lo == INT_MAX ? -1 : lo;
}

int nodeCost (const Grip& g, const Event& e, const PitchParams& pp, const SolverWeights& w)
{
    int c = w.spanPerFret * spanOf (g.frets, e.artic);
    if (g.pos >= 0)
        c += w.positionPerFret * g.pos;
    for (std::size_t j = 1; j < g.strings.size(); ++j)
        c += w.splitChord * (g.strings[j] - g.strings[j - 1] - 1);
    if (e.role == Role::Pedal)
        for (std::size_t j = 0; j < g.strings.size(); ++j)
            if (g.strings[j] == pp.pedalString && g.frets[j] == 0)
            {
                c -= w.openPedalBonus;
                break;
            }
    if (pp.positionFret >= 0 && g.pos >= 0)
        c += w.preferredPositionPerFret * std::abs (g.pos - pp.positionFret);
    return c;
}

int transitionCost (const Grip& g, int carried, int prevLow, const SolverWeights& w)
{
    int c = 0;
    if (g.pos >= 0 && carried >= 0)
        c += w.shiftPerFret * std::abs (g.pos - carried);
    if (prevLow >= 0)
        c += w.stringSkip * std::max (0, std::abs (g.low - prevLow) - 1);
    return c;
}

Grip makeGrip (std::vector<int> strings, std::vector<int> frets)
{
    Grip g;
    g.pos = positionOf (frets);
    g.low = strings.empty() ? 0 : *std::min_element (strings.begin(), strings.end());
    g.strings = std::move (strings);
    g.frets = std::move (frets);
    return g;
}

/** Strictly ascending string assignments of the sorted midi notes, lexicographic order. */
std::vector<Grip> enumerate (const std::vector<int>& midi, const Instrument& inst, int fretLimit, bool open,
                             int maxSpan, std::uint16_t artic)
{
    std::vector<Grip> out;
    const int n = inst.strings();
    const int m = static_cast<int> (midi.size());
    if (m == 0 || m > n)
        return out;
    std::vector<int> s (static_cast<std::size_t> (m));
    auto rec = [&] (auto&& self, int j, int from) -> void
    {
        if (j == m)
        {
            std::vector<int> frets;
            for (int k = 0; k < m; ++k)
                frets.push_back (midi[static_cast<std::size_t> (k)] - inst.openMidi[static_cast<std::size_t> (s[static_cast<std::size_t> (k)])]);
            if (spanOf (frets, artic) <= maxSpan)
                out.push_back (makeGrip (s, std::move (frets)));
            return;
        }
        for (int str = from; str <= n - (m - j); ++str)
        {
            const int f = midi[static_cast<std::size_t> (j)] - inst.openMidi[static_cast<std::size_t> (str)];
            if (f < 0 || f > fretLimit || (f == 0 && ! open))
                continue;
            s[static_cast<std::size_t> (j)] = str;
            self (self, j + 1, str + 1);
        }
    };
    rec (rec, 0, 0);
    return out;
}

std::vector<int> sortedMidi (const Event& e)
{
    std::vector<int> v;
    for (const auto& n : e.notes)
        v.push_back (n.midi);
    std::sort (v.begin(), v.end());
    return v;
}
}

int fingeringCost (std::span<const Event> events, const PitchParams& pp, const SolverWeights& w)
{
    int cost = 0;
    int carried = -1, prevLow = -1;
    for (const auto& e : events)
    {
        if (e.notes.empty())
            continue;
        std::vector<int> strings, frets;
        for (const auto& n : e.notes)
        {
            strings.push_back (n.string);
            frets.push_back (n.fret);
        }
        const Grip g = makeGrip (std::move (strings), std::move (frets));
        cost += nodeCost (g, e, pp, w) + transitionCost (g, carried, prevLow, w);
        if (g.pos >= 0)
            carried = g.pos;
        prevLow = g.low;
    }
    return cost;
}

SolveResult solveFretboard (std::vector<Event>& events, const Instrument& inst, const PlayabilityParams& play,
                            const PitchParams& pp, const TechniqueParams& tech, std::span<const std::uint8_t> frozen,
                            Explanation& ex, const SolverWeights& w)
{
    SolveResult result;
    if (inst.openMidi.empty())
        return result;
    const int fretLimit = std::min (inst.frets, play.maxFret);
    const int lowest = inst.openMidi.front();
    const int highest = inst.openMidi.back() + fretLimit;

    std::vector<std::size_t> idx;                 // events with notes
    std::vector<std::vector<Grip>> cands;
    for (std::size_t i = 0; i < events.size(); ++i)
    {
        Event& e = events[i];
        if (e.notes.empty())
            continue;
        idx.push_back (i);
        std::vector<Grip> c;
        const bool isFrozen = i < frozen.size() && frozen[i] != 0
                              && std::all_of (e.notes.begin(), e.notes.end(), [] (const Note& n) { return n.string >= 0 && n.fret >= 0; });
        if (isFrozen)
        {
            std::vector<int> strings, frets;
            for (const auto& n : e.notes)
            {
                strings.push_back (n.string);
                frets.push_back (n.fret);
            }
            c.push_back (makeGrip (std::move (strings), std::move (frets)));
        }
        else
        {
            auto midi = sortedMidi (e);
            c = enumerate (midi, inst, fretLimit, tech.openStrings, play.maxSpan, e.artic);
            // (1) Only the open-string ban is in the way (PRAXIS).
            if (c.empty() && ! tech.openStrings)
            {
                c = enumerate (midi, inst, fretLimit, true, play.maxSpan, e.artic);
                if (! c.empty())
                    ex.push_back (fbEntry ("fretboard.openForced", "PRAXIS", i));
            }
            // (2) Octave folding of tones outside the instrument (PRAXIS).
            if (c.empty())
            {
                bool folded = false;
                for (auto& m : midi)
                {
                    const int before = m;
                    while (m < lowest)
                        m += 12;
                    while (m > highest)
                        m -= 12;
                    if (m != before)
                    {
                        ++result.foldedNotes;
                        folded = true;
                    }
                }
                if (folded)
                {
                    std::sort (midi.begin(), midi.end());
                    ex.push_back (fbEntry ("fretboard.octaveFold", "PRAXIS", i));
                    c = enumerate (midi, inst, fretLimit, tech.openStrings, play.maxSpan, e.artic);
                    if (c.empty())
                        c = enumerate (midi, inst, fretLimit, true, play.maxSpan, e.artic);
                }
            }
            // (3) Drop the highest chord tone until a grip exists (PRAXIS).
            if (c.empty() && midi.size() > 1)
            {
                while (c.empty() && midi.size() > 1)
                {
                    midi.pop_back();
                    c = enumerate (midi, inst, fretLimit, tech.openStrings, play.maxSpan, e.artic);
                    if (c.empty())
                        c = enumerate (midi, inst, fretLimit, true, play.maxSpan, e.artic);
                }
                ++result.reducedChords;
                ex.push_back (fbEntry ("fretboard.chordReduced", "PRAXIS", i));
            }
            e.notes.clear();
            for (int m : midi)
                e.notes.push_back ({ m, -1, -1 });
        }
        for (auto& g : c)
            g.node = nodeCost (g, e, pp, w);
        cands.push_back (std::move (c));
    }

    // Dynamic programming over (grip, carried position); ties keep the smaller index.
    const int maxCarried = std::max (fretLimit, inst.frets);
    const int Ls = maxCarried + 2;
    constexpr long long kInf = LLONG_MAX / 4;
    std::vector<std::vector<long long>> dp (idx.size());
    std::vector<std::vector<int>> back (idx.size());
    auto key = [Ls] (std::size_t c, int carried) { return c * static_cast<std::size_t> (Ls) + static_cast<std::size_t> (carried + 1); };
    for (std::size_t k = 0; k < idx.size(); ++k)
    {
        const auto& ck = cands[k];
        dp[k].assign (std::max<std::size_t> (1, ck.size()) * static_cast<std::size_t> (Ls), kInf);
        back[k].assign (dp[k].size(), -1);
        struct State { std::size_t grip; int carried; long long cost; };
        std::vector<State> reachable;                 // of the previous event, in key order
        if (k > 0)
            for (std::size_t pc = 0; pc < cands[k - 1].size(); ++pc)
                for (int pL = -1; pL <= maxCarried; ++pL)
                    if (const long long base = dp[k - 1][key (pc, pL)]; base < kInf)
                        reachable.push_back ({ pc, pL, base });
        for (std::size_t c = 0; c < ck.size(); ++c)
        {
            const Grip& g = ck[c];
            if (k == 0)
            {
                const int newL = std::min (g.pos, maxCarried);
                dp[k][key (c, newL)] = g.node;
                continue;
            }
            for (const auto& s : reachable)
            {
                const long long cost = s.cost + g.node + transitionCost (g, s.carried, cands[k - 1][s.grip].low, w);
                const int newL = g.pos >= 0 ? std::min (g.pos, maxCarried) : s.carried;
                auto& slot = dp[k][key (c, newL)];
                if (cost < slot)
                {
                    slot = cost;
                    back[k][key (c, newL)] = static_cast<int> (key (s.grip, s.carried));
                }
            }
        }
    }

    if (! idx.empty())
    {
        const std::size_t last = idx.size() - 1;
        long long best = kInf;
        int bestKey = -1;
        for (std::size_t c = 0; c < cands[last].size(); ++c)
            for (int l = -1; l <= maxCarried; ++l)
                if (dp[last][key (c, l)] < best)
                {
                    best = dp[last][key (c, l)];
                    bestKey = static_cast<int> (key (c, l));
                }
        for (std::size_t k = idx.size(); k-- > 0 && bestKey >= 0;)
        {
            const auto c = static_cast<std::size_t> (bestKey) / static_cast<std::size_t> (Ls);
            const Grip& g = cands[k][c];
            Event& e = events[idx[k]];
            // Grip notes follow the sorted midi order; frozen events keep their own note order.
            for (std::size_t j = 0; j < e.notes.size() && j < g.strings.size(); ++j)
            {
                e.notes[j].string = g.strings[j];
                e.notes[j].fret = g.frets[j];
                e.notes[j].midi = inst.openMidi[static_cast<std::size_t> (g.strings[j])] + g.frets[j];
            }
            bestKey = back[k][static_cast<std::size_t> (bestKey)];
        }
    }

    result.cost = fingeringCost (events, pp, w);
    auto e = fbEntry ("fretboard.solved", "S-TABSOLVER", 0);
    e.args.erase ("event");
    e.args["cost"] = std::to_string (result.cost);
    ex.push_back (std::move (e));
    return result;
}
}
