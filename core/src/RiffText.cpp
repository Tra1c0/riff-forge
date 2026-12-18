#include "riffcore/RiffText.h"

#include <algorithm>
#include <charconv>
#include <cstdint>

namespace riff
{
namespace
{
// Mark characters in their fixed order, then the stroke character.
constexpr struct { char c; std::uint16_t flag; } kMarks[] = {
    { 'm', PalmMute }, { '>', Accent }, { '.', Staccato }, { 'x', Dead }, { 's', SlideIn }, { 'h', HammerOn },
    { 'p', PullOff }, { 'b', Bend }, { '*', Pinch }, { 't', Tap }, { 'l', LetRing }, { 'o', Harmonic } };

std::string_view trim (std::string_view s)
{
    while (! s.empty() && (s.front() == ' ' || s.front() == '\t' || s.front() == '\r'))
        s.remove_prefix (1);
    while (! s.empty() && (s.back() == ' ' || s.back() == '\t' || s.back() == '\r'))
        s.remove_suffix (1);
    return s;
}

std::vector<std::string_view> splitWords (std::string_view s)
{
    std::vector<std::string_view> out;
    std::size_t i = 0;
    while (i < s.size())
    {
        while (i < s.size() && (s[i] == ' ' || s[i] == '\t'))
            ++i;
        std::size_t j = i;
        while (j < s.size() && s[j] != ' ' && s[j] != '\t')
            ++j;
        if (j > i)
            out.push_back (s.substr (i, j - i));
        i = j;
    }
    return out;
}

bool parseInt (std::string_view s, int& out)
{
    if (s.empty())
        return false;
    const auto r = std::from_chars (s.data(), s.data() + s.size(), out);
    return r.ec == std::errc() && r.ptr == s.data() + s.size();
}

/** One token body (after the colon): note list or x, then marks. Returns an error text or empty. */
std::string parseBody (std::string_view body, const Instrument& inst, Event& ev)
{
    std::size_t i = 0;
    if (body.empty())
        return "missing body after ':'";

    if (body[0] == 'x')
        i = 1;
    else
    {
        for (;;)
        {
            std::size_t a = i;
            while (i < body.size() && body[i] >= '0' && body[i] <= '9')
                ++i;
            int str = 0, fret = 0;
            if (! parseInt (body.substr (a, i - a), str) || i >= body.size() || body[i] != '/')
                return "expected string/fret like 6/0";
            ++i;
            a = i;
            while (i < body.size() && body[i] >= '0' && body[i] <= '9')
                ++i;
            if (! parseInt (body.substr (a, i - a), fret))
                return "expected string/fret like 6/0";

            const int strings = inst.strings();
            if (str < 1 || str > strings)
                return "string " + std::to_string (str) + " outside 1.." + std::to_string (strings);
            if (fret < 0 || fret > inst.frets)
                return "fret " + std::to_string (fret) + " outside 0.." + std::to_string (inst.frets);
            Note n;
            n.string = strings - str;
            n.fret = fret;
            n.midi = inst.openMidi[static_cast<std::size_t> (n.string)] + fret;
            for (const auto& other : ev.notes)
                if (other.string == n.string)
                    return "two notes on string " + std::to_string (str);
            ev.notes.push_back (n);

            if (i < body.size() && body[i] == '+')
            {
                ++i;
                continue;
            }
            break;
        }
    }

    std::size_t next = 0;      // index into kMarks: marks must come in table order
    for (; i < body.size(); ++i)
    {
        const char c = body[i];
        if (c == 'd' || c == 'u')
        {
            if (i + 1 != body.size())
                return "stroke d/u must be the last character";
            ev.stroke = c == 'd' ? Stroke::Down : Stroke::Up;
            break;
        }
        std::size_t k = next;
        while (k < std::size (kMarks) && kMarks[k].c != c)
            ++k;
        if (k == std::size (kMarks))
        {
            const bool known = std::any_of (std::begin (kMarks), std::end (kMarks), [c] (const auto& m) { return m.c == c; });
            return known ? std::string ("marks out of order or repeated: '") + c + "'"
                         : std::string ("unknown mark '") + c + "'";
        }
        ev.artic = static_cast<std::uint16_t> (ev.artic | kMarks[k].flag);
        next = k + 1;
    }
    return {};
}

struct Parser
{
    std::vector<RiffTextError>& errors;
    Riff riff;
    bool haveTuning = false, haveBpm = false;
    struct DrumAt { int line; DrumHit hit; };
    std::vector<DrumAt> drums;

    void err (int line, std::string msg) { errors.push_back ({ line, std::move (msg) }); }

    void header (int line, std::string_view rest)
    {
        if (haveTuning)
            return err (line, "tuning: given twice");
        const auto t = parseTuning (rest);
        if (! t)
            return err (line, "not a tuning like \"E2 A2 D3 G3 B3 E4\"");
        riff.instrument.openMidi = t->openMidi;
        haveTuning = true;
    }

    void bpm (int line, std::string_view rest)
    {
        int v = 0;
        if (haveBpm)
            return err (line, "bpm: given twice");
        if (! parseInt (trim (rest), v) || v <= 0)
            return err (line, "bpm must be a positive whole number");
        riff.bpm = v;
        haveBpm = true;
    }

    void drumLine (int line, std::string_view rest)
    {
        for (const auto w : splitWords (rest))
        {
            DrumHit h;
            switch (w[0])
            {
                case 'K': h.voice = DrumVoice::Kick; break;
                case 'S': h.voice = DrumVoice::Snare; break;
                case 'H': h.voice = DrumVoice::HatClosed; break;
                case 'C': h.voice = DrumVoice::Crash; break;
                default: err (line, "unknown drum voice in '" + std::string (w) + "'"); continue;
            }
            if (w.size() < 3 || w[1] != '@')
            {
                err (line, "expected a drum hit like K@0 in '" + std::string (w) + "'");
                continue;
            }
            auto spec = w.substr (2);
            int vel = 100;
            if (const auto slash = spec.find ('/'); slash != std::string_view::npos)
            {
                if (! parseInt (spec.substr (slash + 1), vel) || vel < 1 || vel > 127)
                {
                    err (line, "velocity must be 1..127 in '" + std::string (w) + "'");
                    continue;
                }
                spec = spec.substr (0, slash);
            }
            int tick = 0;
            if (! parseInt (spec, tick) || tick < 0)
            {
                err (line, "tick must be a whole number >= 0 in '" + std::string (w) + "'");
                continue;
            }
            h.onset = tick;
            h.velocity = static_cast<std::uint8_t> (vel);
            drums.push_back ({ line, h });
        }
    }

    void barLine (int line, std::string_view text)
    {
        const auto bar = text.find ('|');
        if (bar == std::string_view::npos)
            return err (line, "expected '|' after the time signature");
        if (! haveTuning || ! haveBpm)
            return err (line, "tuning: and bpm: must come before the first bar");

        const auto sigText = trim (text.substr (0, bar));
        const auto slash = sigText.find ('/');
        TimeSig sig;
        if (slash == std::string_view::npos || ! parseInt (sigText.substr (0, slash), sig.num)
            || ! parseInt (sigText.substr (slash + 1), sig.den) || ! isValidTimeSig (sig))
            return err (line, "invalid time signature '" + std::string (sigText) + "'");

        std::string_view rest = text.substr (bar + 1);
        if (const auto last = rest.rfind ('|'); last == std::string_view::npos || ! trim (rest.substr (last + 1)).empty())
            return err (line, "bar must end with '|'");
        rest = rest.substr (0, rest.rfind ('|') + 1);

        std::size_t pos = 0;
        while (pos < rest.size())
        {
            const auto end = rest.find ('|', pos);
            oneBar (line, sig, rest.substr (pos, end - pos));
            pos = end + 1;
        }
    }

    void oneBar (int line, const TimeSig& sig, std::string_view body)
    {
        const Tick start = riff.bars.empty() ? 0 : riff.bars.back().start + riff.bars.back().sig.barTicks();
        const Tick barLen = sig.barTicks();
        Tick cursor = start;
        bool ok = true;
        std::size_t index = 0;
        std::vector<Event> evs;
        Tick tie = 0;                // duration merged into the previous bar's last event

        for (const auto tok : splitWords (body))
        {
            const auto colon = tok.find (':');
            if (colon == std::string_view::npos)
            {
                err (line, "expected DURATION:BODY in '" + std::string (tok) + "'");
                ok = false;
                ++index;
                continue;
            }
            const auto dur = parseDuration (tok.substr (0, colon));
            if (! dur || *dur <= 0)
            {
                err (line, "unknown duration in '" + std::string (tok) + "'");
                ok = false;
                ++index;
                continue;
            }
            const auto what = tok.substr (colon + 1);

            if (what == "r")
            {
                cursor += *dur;
            }
            else if (what == "~")
            {
                if (index != 0)
                {
                    err (line, "'~' is only allowed at the start of a bar");
                    ok = false;
                }
                else if (riff.events.empty() || riff.events.back().onset + riff.events.back().duration != start)
                {
                    err (line, "'~' has no note ending at the bar line to continue");
                    ok = false;
                }
                else
                    tie += *dur;
                cursor += *dur;
            }
            else
            {
                Event e;
                e.onset = cursor;
                e.duration = *dur;
                const auto problem = parseBody (what, riff.instrument, e);
                if (! problem.empty())
                {
                    err (line, problem + " in '" + std::string (tok) + "'");
                    ok = false;
                }
                else
                    evs.push_back (std::move (e));
                cursor += *dur;
            }
            ++index;
        }

        if (ok && cursor - start != barLen)
        {
            err (line, "durations add up to " + std::to_string (cursor - start) + " ticks, a " + std::to_string (sig.num)
                           + "/" + std::to_string (sig.den) + " bar has " + std::to_string (barLen));
            ok = false;
        }
        if (! ok)
        {
            riff.bars.push_back (Bar { sig, start });      // keep going so later bars still get checked
            failed = true;
            return;
        }
        if (tie > 0)
            riff.events.back().duration += tie;
        riff.bars.push_back (Bar { sig, start });
        for (auto& e : evs)
            riff.events.push_back (std::move (e));
    }

    bool failed = false;
};
}

std::optional<Riff> parseRiffText (std::string_view text, std::vector<RiffTextError>& errors)
{
    const std::size_t before = errors.size();
    try
    {
        Parser p { errors, {}, false, false, {} };
        int lineNo = 0;
        std::size_t pos = 0;
        while (pos <= text.size())
        {
            auto nl = text.find ('\n', pos);
            if (nl == std::string_view::npos)
                nl = text.size();
            const auto line = trim (text.substr (pos, nl - pos));
            ++lineNo;
            pos = nl + 1;
            if (line.empty())
                continue;

            if (line.starts_with ("tuning:"))
                p.header (lineNo, line.substr (7));
            else if (line.starts_with ("bpm:"))
                p.bpm (lineNo, line.substr (4));
            else if (line.starts_with ("drums:"))
                p.drumLine (lineNo, line.substr (6));
            else if (line[0] >= '0' && line[0] <= '9')
                p.barLine (lineNo, line);
            else
                p.err (lineNo, "unrecognised line");
        }

        if (! p.haveTuning)
            p.err (0, "missing 'tuning:' line");
        if (! p.haveBpm)
            p.err (0, "missing 'bpm:' line");
        if (p.riff.bars.empty())
            p.err (0, "no bars");

        const Tick length = p.riff.length();
        for (const auto& d : p.drums)
        {
            if (d.hit.onset >= length)
                p.err (d.line, "drum hit at tick " + std::to_string (d.hit.onset) + " is outside the riff");
            else
                p.riff.drums.push_back (d.hit);
        }

        if (errors.size() != before)
            return std::nullopt;
        for (const auto& msg : checkInvariants (p.riff))
            errors.push_back ({ 0, msg });
        if (errors.size() != before)
            return std::nullopt;
        return std::move (p.riff);
    }
    catch (...)
    {
        errors.push_back ({ 0, "unexpected failure while parsing" });
        return std::nullopt;
    }
}

namespace
{
std::string restToken (Tick t) { return durationToken (t) + ":r"; }

std::string eventBody (const Event& e, int strings)
{
    std::string s;
    for (const auto& n : e.notes)
    {
        if (n.string < 0 || n.string >= strings || n.fret < 0)
            continue;
        if (! s.empty())
            s += '+';
        s += std::to_string (strings - n.string) + "/" + std::to_string (n.fret);
    }
    if (s.empty())
        s = "x";
    for (const auto& m : kMarks)
        if ((e.artic & m.flag) != 0)
            s += m.c;
    if (e.stroke == Stroke::Down)
        s += 'd';
    else if (e.stroke == Stroke::Up)
        s += 'u';
    return s;
}
}

std::string printRiffText (const Riff& riff, bool includeDrums)
{
    std::string out = "tuning: " + tuningText (riff.instrument) + "\nbpm: " + std::to_string (riff.bpm) + "\n";
    const int strings = riff.instrument.strings();

    for (const auto& bar : riff.bars)
    {
        const Tick start = bar.start;
        const Tick end = bar.start + bar.sig.barTicks();
        Tick cursor = start;
        std::string line = std::to_string (bar.sig.num) + "/" + std::to_string (bar.sig.den) + " |";

        for (const auto& e : riff.events)
        {
            const Tick eEnd = e.onset + e.duration;
            if (e.onset >= end || eEnd <= start || e.duration <= 0)
                continue;
            if (e.onset >= start)
            {
                if (e.onset < cursor)
                    continue;                                   // overlap: not valid, skip
                if (e.onset > cursor)
                    line += " " + restToken (e.onset - cursor);
                const Tick piece = std::min (eEnd, end) - e.onset;
                line += " " + durationToken (piece) + ":" + eventBody (e, strings);
                cursor = e.onset + piece;
            }
            else if (cursor == start)
            {
                const Tick piece = std::min (eEnd, end) - start;
                line += " " + durationToken (piece) + ":~";
                cursor = start + piece;
            }
        }
        if (cursor < end)
            line += " " + restToken (end - cursor);
        out += line + " |\n";
    }

    if (includeDrums && ! riff.drums.empty())
    {
        out += "drums:";
        for (const auto& d : riff.drums)
        {
            constexpr char kVoice[] = { 'K', 'S', 'H', 'C' };
            out += std::string (" ") + kVoice[static_cast<std::size_t> (d.voice)] + "@" + std::to_string (d.onset);
            if (d.velocity != 100)
                out += "/" + std::to_string (d.velocity);
        }
        out += "\n";
    }
    return out;
}
}
