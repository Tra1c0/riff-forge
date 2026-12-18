#include "riffcore/Model.h"

#include <charconv>
#include <set>

namespace riff
{
namespace
{
// DEF: pitch-class names, sharps for printing.
constexpr const char* kSharpNames[12] { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };

std::optional<int> parseNoteName (std::string_view s)
{
    if (s.empty())
        return std::nullopt;

    int pc = 0;
    switch (s.front())
    {
        case 'C': pc = 0; break;
        case 'D': pc = 2; break;
        case 'E': pc = 4; break;
        case 'F': pc = 5; break;
        case 'G': pc = 7; break;
        case 'A': pc = 9; break;
        case 'B': pc = 11; break;
        default: return std::nullopt;
    }
    s.remove_prefix (1);
    if (! s.empty() && (s.front() == '#' || s.front() == 'b'))
    {
        pc += s.front() == '#' ? 1 : -1;
        s.remove_prefix (1);
    }
    if (s.empty())
        return std::nullopt;

    int octave = 0;
    const auto r = std::from_chars (s.data(), s.data() + s.size(), octave);
    if (r.ec != std::errc() || r.ptr != s.data() + s.size() || octave < -1 || octave > 9)
        return std::nullopt;

    const int midi = 12 * (octave + 1) + pc;      // DEF: C4 = 60
    if (midi < 0 || midi > 127)
        return std::nullopt;
    return midi;
}

std::string noteName (int midi)
{
    const int pc = ((midi % 12) + 12) % 12;
    const int octave = (midi - pc) / 12 - 1;
    return std::string (kSharpNames[pc]) + std::to_string (octave);
}
}

int Instrument::strings() const { return static_cast<int> (openMidi.size()); }

Instrument standardTuning (int strings)
{
    // DEF: E2 A2 D3 G3 B3 E4; 7 strings add B1, 8 strings add F#1 below.
    Instrument i;
    if (strings == 8)
        i.openMidi = { 30, 35, 40, 45, 50, 55, 59, 64 };
    else if (strings == 7)
        i.openMidi = { 35, 40, 45, 50, 55, 59, 64 };
    else
        i.openMidi = { 40, 45, 50, 55, 59, 64 };
    return i;
}

std::optional<Instrument> parseTuning (std::string_view text)
{
    Instrument inst;
    std::size_t pos = 0;
    while (pos < text.size())
    {
        while (pos < text.size() && (text[pos] == ' ' || text[pos] == '\t'))
            ++pos;
        if (pos >= text.size())
            break;
        auto end = pos;
        while (end < text.size() && text[end] != ' ' && text[end] != '\t')
            ++end;
        const auto midi = parseNoteName (text.substr (pos, end - pos));
        if (! midi)
            return std::nullopt;
        inst.openMidi.push_back (*midi);
        pos = end;
    }
    if (inst.openMidi.empty())
        return std::nullopt;
    return inst;
}

std::string tuningText (const Instrument& inst)
{
    std::string s;
    for (const int m : inst.openMidi)
    {
        if (! s.empty())
            s += ' ';
        s += noteName (m);
    }
    return s;
}

Tick Riff::length() const
{
    if (bars.empty())
        return 0;
    return bars.back().start + bars.back().sig.barTicks();
}

std::vector<std::string> checkInvariants (const Riff& riff)
{
    std::vector<std::string> out;
    const auto ev = [] (std::size_t i) { return "events[" + std::to_string (i) + "]"; };

    for (std::size_t b = 0; b < riff.bars.size(); ++b)
    {
        const Tick expected = b == 0 ? 0 : riff.bars[b - 1].start + riff.bars[b - 1].sig.barTicks();
        if (riff.bars[b].start != expected)
            out.push_back ("bars[" + std::to_string (b) + "]: does not start where the previous bar ends");
    }

    const Tick length = riff.length();
    const int strings = riff.instrument.strings();

    for (std::size_t i = 0; i < riff.events.size(); ++i)
    {
        const Event& e = riff.events[i];
        if (e.onset < 0)
            out.push_back (ev (i) + ": negative onset");
        if (i > 0)
        {
            const Event& prev = riff.events[i - 1];
            if (e.onset < prev.onset)
                out.push_back (ev (i) + ": onset before previous event");
            else if (prev.duration > 0 && e.onset < prev.onset + prev.duration)
                out.push_back (ev (i) + ": overlaps previous event");
        }
        if (e.duration <= 0)
            out.push_back (ev (i) + ": duration must be positive");
        else if (e.onset + e.duration > length)
            out.push_back (ev (i) + ": ends after riff length");

        std::set<int> used;
        for (std::size_t n = 0; n < e.notes.size(); ++n)
        {
            const Note& note = e.notes[n];
            const auto where = ev (i) + ".notes[" + std::to_string (n) + "]";
            if (note.string < 0)
            {
                if (note.fret != -1)
                    out.push_back (where + ": fret set without string");
                continue;
            }
            if (note.string >= strings)
            {
                out.push_back (where + ": string outside 0.." + std::to_string (strings - 1));
                continue;
            }
            if (! used.insert (note.string).second)
                out.push_back (ev (i) + ": two notes on string " + std::to_string (note.string));
            if (note.fret < 0 || note.fret > riff.instrument.frets)
                out.push_back (where + ": fret outside 0.." + std::to_string (riff.instrument.frets));
            else if (note.midi != riff.instrument.openMidi[static_cast<std::size_t> (note.string)] + note.fret)
                out.push_back (where + ": midi does not match string and fret");
        }
    }
    return out;
}
}
