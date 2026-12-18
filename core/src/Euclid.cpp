#include "riffcore/Euclid.h"

namespace riff
{
std::vector<bool> euclid (int k, int n, int rotation)
{
    std::vector<bool> out;
    if (n <= 0 || k < 1 || k > n)
        return out;
    // S-TOUSSAINT2005: base form is a rotation of Toussaint's notation (same necklace).
    const int r = ((rotation % n) + n) % n;
    out.resize (static_cast<std::size_t> (n));
    for (int i = 0; i < n; ++i)
    {
        const int j = (i + r) % n;
        out[static_cast<std::size_t> (i)] = static_cast<long long> (j) * k % n < k;
    }
    return out;
}

PatternSpan euclidPattern (int k, int n, int rotation, Tick grid)
{
    PatternSpan p;
    const auto steps = euclid (k, n, rotation);
    p.length = static_cast<Tick> (steps.size()) * grid;
    for (std::size_t i = 0; i < steps.size(); ++i)
        if (steps[i])
            p.onsets.push_back ({ static_cast<Tick> (i) * grid, 0, 0, {} });
    for (std::size_t i = 0; i < p.onsets.size(); ++i)
        p.onsets[i].duration = (i + 1 < p.onsets.size() ? p.onsets[i + 1].onset : p.length) - p.onsets[i].onset;
    return p;
}
}
