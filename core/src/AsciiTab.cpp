#include "riffcore/AsciiTab.h"

#include <algorithm>
#include <map>
#include <sstream>

#include "riffcore/MetricWeights.h"
#include "riffcore/Spelling.h"

namespace riff
{
namespace
{
struct NoteCell
{
    int string = 0;
    char prefix = 0;
    char suffix = 0;
    std::string digits;
};

struct EventCell
{
    int step = 0;
    std::vector<NoteCell> notes;
    bool palmMute = false;
    bool accent = false;
    char letter = '-';
    char extra = '-';
};

struct BarCells
{
    int cells = 0;
    std::vector<EventCell> events;
    bool wide = false;              // a fret >= 10 or a technique mark needs more room
    int content = 0;                // longest cell content in wide-free terms
};

char letterOf (int type)
{
    switch (type)
    {
        case 1: return 'W';
        case 2: return 'H';
        case 4: return 'Q';
        case 8: return 'E';
        case 16: return 'S';
        default: return 'T';
    }
}

char prefixOf (std::uint16_t a)
{
    if ((a & HammerOn) != 0) return 'h';
    if ((a & PullOff) != 0) return 'p';
    if ((a & SlideIn) != 0) return '/';
    if ((a & Tap) != 0) return 't';
    if ((a & Harmonic) != 0) return '<';
    return 0;
}

char suffixOf (std::uint16_t a)
{
    if ((a & Bend) != 0) return 'b';
    if ((a & Pinch) != 0) return '*';
    if ((a & Harmonic) != 0) return '>';
    return 0;
}

std::string noteName (const std::string& token)
{
    auto end = token.size();
    while (end > 0 && (std::isdigit (static_cast<unsigned char> (token[end - 1])) != 0 || token[end - 1] == '-'))
        --end;
    return token.substr (0, end);
}

std::string fit (std::string s, int width)
{
    s.resize (static_cast<std::size_t> (width), '-');
    return s;
}
}

std::string toAsciiTab (const Riff& riff, const AsciiOptions& options)
{
    std::ostringstream out;
    out << "# " << (options.title.empty() ? "Riff" : options.title) << " | " << riff.bpm << " BPM | Tuning "
        << tuningText (riff.instrument) << "\n\n";
    if (riff.bars.empty())
        return out.str();

    const int strings = riff.instrument.strings();
    std::vector<std::string> labels;
    {
        std::istringstream tokens (tuningText (riff.instrument));
        for (std::string t; tokens >> t;)
            labels.push_back (noteName (t));
    }

    // First glyph of each event gives the rhythm letter.
    const auto notated = spell (riff);
    std::map<int, const Glyph*> firstGlyph;
    for (const auto& nb : notated)
        for (const auto& g : nb.glyphs)
            if (g.eventIndex >= 0 && firstGlyph.count (g.eventIndex) == 0)
                firstGlyph[g.eventIndex] = &g;

    std::vector<BarCells> bars;
    for (const auto& bar : riff.bars)
    {
        const Tick len = bar.sig.barTicks();
        std::vector<Tick> ticks;
        for (const auto& e : riff.events)
            if (e.onset >= bar.start && e.onset < bar.start + len)
            {
                ticks.push_back (e.onset - bar.start);
                ticks.push_back (std::min (e.duration, bar.start + len - e.onset));
            }
        Tick g = analysisGrid (ticks, bar.sig.beatTicks());
        if (g % kSixteenth == 0)
            g = kSixteenth;
        BarCells bc;
        bc.cells = static_cast<int> (len / g);
        for (std::size_t i = 0; i < riff.events.size(); ++i)
        {
            const auto& e = riff.events[i];
            if (e.onset < bar.start || e.onset >= bar.start + len)
                continue;
            EventCell ec;
            ec.step = static_cast<int> ((e.onset - bar.start) / g);
            ec.palmMute = (e.artic & PalmMute) != 0;
            ec.accent = (e.artic & Accent) != 0;
            if (const auto f = firstGlyph.find (static_cast<int> (i)); f != firstGlyph.end())
            {
                ec.letter = letterOf (f->second->type);
                ec.extra = f->second->triplet ? '3' : f->second->dots > 0 ? '.' : '-';
            }
            const char pre = prefixOf (e.artic), suf = suffixOf (e.artic);
            if (pre != 0 || suf != 0)
                bc.wide = true;
            if (e.notes.empty())
                ec.notes.push_back ({ 0, 0, 0, "x" });
            for (const auto& n : e.notes)
            {
                std::string digits = (e.artic & Dead) != 0 ? "x" : std::to_string (n.fret);
                if (n.fret >= 10 && (e.artic & Dead) == 0)
                    bc.wide = true;
                ec.notes.push_back ({ n.string, pre, suf, digits });
            }
            bc.events.push_back (std::move (ec));
        }
        bars.push_back (std::move (bc));
    }

    auto widthOf = [] (const BarCells* first, const BarCells* last)
    {
        bool wide = false;
        for (auto* b = first; b != last; ++b)
            wide = wide || b->wide;
        int w = wide ? 3 : 2;
        for (auto* b = first; b != last; ++b)
            for (const auto& e : b->events)
                for (const auto& n : e.notes)
                    w = std::max (w, (wide ? 1 : 0) + static_cast<int> (n.digits.size()) + (n.suffix != 0 ? 1 : 0));
        return std::pair { w, wide };
    };

    bool first = true;
    for (std::size_t from = 0; from < bars.size();)
    {
        // As many bars as fit into maxWidth, at least one.
        std::size_t to = from + 1;
        for (; to < bars.size(); ++to)
        {
            const auto [w, wide] = widthOf (&bars[from], &bars[to] + 1);
            int total = 3;
            for (std::size_t b = from; b <= to; ++b)
                total += bars[b].cells * w + 1;
            if (total > options.maxWidth)
                break;
        }
        const auto [w, wide] = widthOf (&bars[from], &bars[to - 1] + 1);

        bool anyPm = false, anyAccent = false;
        for (std::size_t b = from; b < to; ++b)
            for (const auto& e : bars[b].events)
            {
                anyPm = anyPm || e.palmMute;
                anyAccent = anyAccent || e.accent;
            }

        // lines: 0 PM, 1 accent, 2.. strings top to bottom, last rhythm
        std::vector<std::string> labelsOf, rows;
        auto addLine = [&] (std::string label) { labelsOf.push_back (std::move (label)); rows.emplace_back(); };
        if (anyPm) addLine ("PM");
        if (anyAccent) addLine ("> ");
        const std::size_t stringBase = rows.size();
        for (int s = strings - 1; s >= 0; --s)
        {
            auto l = labels[static_cast<std::size_t> (s)];
            l.resize (2, ' ');
            addLine (l);
        }
        addLine ("  ");
        const std::size_t rhythmRow = rows.size() - 1;
        const std::size_t pmRow = 0, accRow = anyPm ? 1 : 0;

        for (std::size_t b = from; b < to; ++b)
        {
            std::vector<std::string> cells (rows.size(), std::string (static_cast<std::size_t> (bars[b].cells * w), '-'));
            for (const auto& e : bars[b].events)
            {
                const auto at = static_cast<std::size_t> (e.step * w);
                if (anyPm && e.palmMute) cells[pmRow][at] = 'M';
                if (anyAccent && e.accent) cells[accRow][at] = '>';
                cells[rhythmRow][at] = e.letter;
                if (w > 1) cells[rhythmRow][at + 1] = e.extra;
                for (const auto& n : e.notes)
                {
                    std::string c;
                    if (wide) c += n.prefix != 0 ? n.prefix : '-';
                    c += n.digits;
                    if (n.suffix != 0) c += n.suffix;
                    cells[stringBase + static_cast<std::size_t> (strings - 1 - n.string)].replace (at, static_cast<std::size_t> (w), fit (c, w));
                }
            }
            for (std::size_t r = 0; r < rows.size(); ++r)
                rows[r] += cells[r] + "|";
        }
        if (! first)
            out << "\n";
        first = false;
        for (std::size_t r = 0; r < rows.size(); ++r)
            out << labelsOf[r] << "|" << rows[r] << "\n";
        from = to;
    }
    return out.str();
}
}
