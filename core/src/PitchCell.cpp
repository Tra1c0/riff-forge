#include "riffcore/PitchCell.h"

#include <algorithm>
#include <cstdlib>
#include <string>

#include "riffcore/Scales.h"

namespace riff
{
int baseWeight (int degree, const PitchParams& p)
{
    const Scale* scale = findScale (p.scaleId);
    if (scale == nullptr)
        scale = findScale ("aeolian");
    const int pc = ((degree % 12) + 12) % 12;
    const std::int64_t inside = inScale (*scale, degree) ? 1000 : p.outOfScalePermille;
    return static_cast<int> (inside * p.intervalWeights[static_cast<std::size_t> (pc)] / 1000);
}

std::vector<int> candidateDegrees (const PitchParams& p, int rootMidi, const Instrument& inst, int maxFret,
                                   Explanation& ex)
{
    std::vector<int> out;
    if (! inst.openMidi.empty())
    {
        const int lo = inst.openMidi.front();
        const int hi = inst.openMidi.back() + maxFret;
        for (int s = p.ambitusLow; s <= p.ambitusHigh; ++s)
        {
            const int m = rootMidi + s;
            if (baseWeight (s, p) > 0 && m >= lo && m <= hi)
                out.push_back (s);
        }
    }
    if (out.empty())
    {
        out.push_back (0);
        ex.push_back ({ "pitch", "pitch.noCandidates", "PRAXIS", -1, {} });
    }
    return out;
}

std::vector<int> toPickWeights (std::span<const std::uint64_t> w)
{
    std::vector<std::uint64_t> v (w.begin(), w.end());
    const auto sum = [&] { std::uint64_t s = 0; for (auto x : v) s += x; return s; };
    while (sum() >= (std::uint64_t { 1 } << 31))
        for (auto& x : v)
            x = x > 0 ? std::max<std::uint64_t> (1, x / 1024) : 0;
    std::vector<int> out;
    out.reserve (v.size());
    for (auto x : v)
        out.push_back (static_cast<int> (x));
    return out;
}

PitchCell generatePitchCell (int length, const PitchParams& p, std::span<const int> candidates, Rng& rng,
                             Explanation& ex)
{
    PitchCell cell;
    if (candidates.empty() || length <= 0)
        return cell;

    const int mid = candidates[candidates.size() / 2];
    std::vector<std::uint64_t> w (candidates.size());

    for (int i = 0; i < length; ++i)
    {
        const auto n = cell.degrees.size();
        for (std::size_t c = 0; c < candidates.size(); ++c)
        {
            const int s = candidates[c];
            std::uint64_t x = static_cast<std::uint64_t> (std::max (0, baseWeight (s, p)));
            if (n > 0)
            {
                const int prev = cell.degrees[n - 1];
                x = x * static_cast<std::uint64_t> (p.stepWeights[static_cast<std::size_t> (std::min (std::abs (s - prev), 12))]) / 1000;
                // Regression to the middle (S-HURON).
                if (std::abs (s - mid) < std::abs (prev - mid))
                    x = x * static_cast<std::uint64_t> (1000 + p.regressionPermille) / 1000;
                // Post-skip reversal (S-HURON).
                if (n >= 2)
                {
                    const int jump = prev - cell.degrees[n - 2];
                    const int next = s - prev;
                    if (std::abs (jump) >= p.skipThreshold && ((jump > 0 && next < 0) || (jump < 0 && next > 0)))
                        x = x * static_cast<std::uint64_t> (1000 + p.postSkipReversalPermille) / 1000;
                }
                // Contour (PRAXIS).
                const bool firstHalf = i < length / 2;
                const bool up = p.contour == Contour::Ascending || (p.contour == Contour::Arch && firstHalf);
                const bool down = p.contour == Contour::Descending || (p.contour == Contour::Arch && ! firstHalf);
                if ((up && s < prev) || (down && s > prev))
                    x = x * 250 / 1000;
            }
            w[c] = x;
        }

        const bool allZero = std::all_of (w.begin(), w.end(), [] (std::uint64_t x) { return x == 0; });
        if (allZero && n > 0)
        {
            cell.degrees.push_back (cell.degrees[n - 1]);
            continue;
        }
        const auto weights = toPickWeights (w);
        cell.degrees.push_back (candidates[rng.pick (weights)]);
    }

    std::string list;
    for (std::size_t i = 0; i < cell.degrees.size(); ++i)
        list += (i ? "," : "") + std::to_string (cell.degrees[i]);
    ex.push_back ({ "pitch", "pitch.cell", "S-HURON", -1, { { "degrees", list } } });
    return cell;
}
}
