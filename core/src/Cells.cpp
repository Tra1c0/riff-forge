#include "riffcore/Cells.h"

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
