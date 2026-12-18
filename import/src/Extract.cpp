#include "riffimport/Extract.h"

#include <algorithm>
#include <cctype>
#include <map>
#include <optional>

namespace riff::import
{
std::string partKindName (PartKind k)
{
    switch (k)
    {
        case PartKind::Riff:    return "Riff";
        case PartKind::Lead:    return "Lead";
        case PartKind::Solo:    return "Solo";
        case PartKind::Fill:    return "Fill";
        case PartKind::Unclear: return "Unklar";
    }
    return "Unklar";
}

namespace
{
// Starting points, to be calibrated on the corpus.
constexpr double kFirstRepeat = 0.85;       // the first repeat must match this closely
constexpr double kPolymeterRepeat = 0.95;   // a cycle against the bar lines must repeat this exactly
constexpr double kFurtherRepeat = 0.8;      // later repeats may vary a little (fills at the end)
constexpr double kFamily = 0.8;             // two units are one riff family from here
constexpr int kMaxBars = 8;                 // longest cycle looked for

struct Ev
{
    Tick on = 0, dur = 0;
    std::vector<int> pitches;               // sorted
    std::uint16_t artic = 0;
};

bool sameShape (const Ev& a, const Ev& b, int transpose)
{
    if (a.dur != b.dur || a.pitches.size() != b.pitches.size())
        return false;
    for (std::size_t i = 0; i < a.pitches.size(); ++i)
        if (a.pitches[i] + transpose != b.pitches[i])
            return false;
    return true;
}

int lowest (const Ev& e)
{
    return e.pitches.empty() ? 0 : e.pitches.front();
}

class SongView
{
public:
    SongView (const Riff& r) : riff_ (r)
    {
        for (const auto& e : r.events)
        {
            Ev v;
            v.on = e.onset;
            v.dur = e.duration;
            for (const auto& n : e.notes)
                v.pitches.push_back (n.midi);
            std::sort (v.pitches.begin(), v.pitches.end());
            v.artic = e.artic;
            evs_.push_back (std::move (v));
        }
        std::sort (evs_.begin(), evs_.end(), [] (const Ev& a, const Ev& b) { return a.on < b.on; });
    }

    const std::vector<Ev>& events() const { return evs_; }
    const Riff& riff() const { return riff_; }

    /** Index of the first event at or after t. */
    std::size_t firstAt (Tick t) const
    {
        return static_cast<std::size_t> (std::lower_bound (evs_.begin(), evs_.end(), t, [] (const Ev& e, Tick x) { return e.on < x; })
                                         - evs_.begin());
    }

    const Ev* at (Tick t) const
    {
        const auto i = firstAt (t);
        return i < evs_.size() && evs_[i].on == t ? &evs_[i] : nullptr;
    }

    /** How well [a0, a0+len) is played again shifted by `shift`: matched events of both windows
        over all events of both windows. 0 if both are empty. */
    double repeatRatio (Tick a0, Tick len, Tick shift, bool halfCredit = true) const
    {
        // Same attack with other pitches counts half: riffs answer a fixed figure with changing notes.
        int total = 0;
        double matched = 0;
        auto credit = [halfCredit] (const Ev& a, const Ev* b) {
            if (b == nullptr || a.dur != b->dur)
                return 0.0;
            return sameShape (a, *b, 0) ? 1.0 : halfCredit ? 0.5 : 0.0;
        };
        for (auto i = firstAt (a0); i < evs_.size() && evs_[i].on < a0 + len; ++i)
        {
            ++total;
            matched += credit (evs_[i], at (evs_[i].on + shift));
        }
        for (auto i = firstAt (a0 + shift); i < evs_.size() && evs_[i].on < a0 + shift + len; ++i)
        {
            ++total;
            matched += credit (evs_[i], at (evs_[i].on - shift));
        }
        return total == 0 ? 0.0 : matched / total;
    }

    int barIndexAt (Tick t) const
    {
        const auto& bars = riff_.bars;
        auto it = std::upper_bound (bars.begin(), bars.end(), t, [] (Tick x, const Bar& b) { return x < b.start; });
        return it == bars.begin() ? 0 : static_cast<int> (it - bars.begin()) - 1;
    }

    Tick barStart (int i) const { return riff_.bars[static_cast<std::size_t> (i)].start; }
    Tick barEnd (int i) const
    {
        return static_cast<std::size_t> (i) + 1 < riff_.bars.size() ? riff_.bars[static_cast<std::size_t> (i) + 1].start : riff_.length();
    }
    Tick barLength (int i) const { return barEnd (i) - barStart (i); }

    /** Events of [a, a+len), onsets relative to a. */
    std::vector<Ev> slice (Tick a, Tick len) const
    {
        std::vector<Ev> out;
        for (auto i = firstAt (a); i < evs_.size() && evs_[i].on < a + len; ++i)
        {
            auto e = evs_[i];
            e.on -= a;
            out.push_back (std::move (e));
        }
        return out;
    }

private:
    const Riff& riff_;
    std::vector<Ev> evs_;
};

/** Best match of v against u (same cycle length), over transpositions and rotations. */
struct Likeness { double score = 0; int transpose = 0; Tick rotate = 0; };

Likeness compare (const std::vector<Ev>& u, const std::vector<Ev>& v, Tick len)
{
    Likeness best;
    if (u.empty() || v.empty())
        return best;
    const auto& u0 = u.front();
    for (const auto& anchor : v)
    {
        const int t = lowest (anchor) - lowest (u0);
        if (! sameShape (u0, anchor, t))
            continue;
        const Tick r = ((anchor.on - u0.on) % len + len) % len;
        int matched = 0;
        for (const auto& e : u)
        {
            const Tick target = (e.on + r) % len;
            const bool hit = std::any_of (v.begin(), v.end(), [&] (const Ev& w) { return w.on == target && sameShape (e, w, t); });
            matched += hit;
        }
        const double score = static_cast<double> (matched) / static_cast<double> (std::max (u.size(), v.size()));
        if (score > best.score)
            best = { score, t, r };
    }
    return best;
}

struct Unit
{
    Tick onset = 0, length = 0, frame = 0;
    int repeats = 1;
    bool once = false;
    bool barAligned = true;
    std::string section;
};

std::string lower (std::string s)
{
    for (auto& c : s)
        c = static_cast<char> (std::tolower (static_cast<unsigned char> (c)));
    return s;
}

/** Cuts a stretch out of the song as a riff of its own, starting at tick 0. */
Riff cut (const SongView& song, Tick onset, Tick length)
{
    const auto& src = song.riff();
    Riff r;
    r.instrument = src.instrument;
    r.bpm = src.bpm;
    const int b0 = song.barIndexAt (onset);
    const TimeSig sig = src.bars.empty() ? TimeSig {} : src.bars[static_cast<std::size_t> (b0)].sig;
    // Whole bars of the meter at the start, the rest as one shorter bar where it can be written.
    Tick t = 0;
    while (length - t >= sig.barTicks())
    {
        r.bars.push_back ({ sig, t });
        t += sig.barTicks();
    }
    if (length > t)
    {
        const Tick rest = length - t;
        std::optional<TimeSig> tail;
        for (const int den : { 4, 8, 16 })
            if (rest % (kWhole / den) == 0 && rest / (kWhole / den) <= 32)
            {
                tail = TimeSig { static_cast<int> (rest / (kWhole / den)), den };
                break;
            }
        if (tail)
            r.bars.push_back ({ *tail, t });
        else
            r.bars.push_back ({ sig, t });      // triplet remainder: kept in a full bar, rest of it silent
    }
    for (const auto& e : src.events)
        if (e.onset >= onset && e.onset < onset + length)
        {
            auto c = e;
            c.onset -= onset;
            c.duration = std::min (c.duration, length - c.onset);
            r.events.push_back (std::move (c));
        }
    return r;
}
}

Extraction extractParts (const Riff& riffIn, const std::vector<Section>& sections)
{
    Extraction out;
    SongView song (riffIn);
    const auto& evs = song.events();
    if (evs.empty() || riffIn.bars.empty())
        return out;

    // Section ranges in ticks; without sections the whole song is one.
    struct Range { Tick a, b; std::string name; };
    std::vector<Range> ranges;
    {
        std::vector<std::pair<int, std::string>> starts;
        for (const auto& s : sections)
            if (s.firstBar >= 1 && s.firstBar <= static_cast<int> (riffIn.bars.size()))
                starts.push_back ({ s.firstBar - 1, s.name });
        std::sort (starts.begin(), starts.end());
        if (starts.empty() || starts.front().first != 0)
            starts.insert (starts.begin(), { 0, "" });
        for (std::size_t i = 0; i < starts.size(); ++i)
        {
            const Tick a = song.barStart (starts[i].first);
            const Tick b = i + 1 < starts.size() ? song.barStart (starts[i + 1].first) : riffIn.length();
            if (b > a)
                ranges.push_back ({ a, b, starts[i].second });
        }
    }

    // Units: runs of a repeated cycle, and bars played once.
    std::vector<Unit> units;
    for (const auto& range : ranges)
    {
        Tick pos = range.a;
        while (pos < range.b)
        {
            const auto first = song.firstAt (pos);
            if (first >= evs.size() || evs[first].on >= range.b)
                break;
            const int bar = song.barIndexAt (pos);
            const Tick barLen = song.barLength (bar);
            if (evs[first].on >= song.barEnd (bar))
            {
                // Silent bar: belongs to nothing.
                pos = std::min (song.barStart (song.barIndexAt (evs[first].on)), range.b);
                continue;
            }
            const Tick maxLen = std::min<Tick> (barLen * kMaxBars, (range.b - pos) / 2);

            // A shift fits if the music stays the same under it for at least one cycle and, where the
            // section allows, two bars: an opening chug played twice is no cycle.
            auto fits = [&] (Tick p, bool halfCredit, double need) {
                if (pos + 2 * p > range.b)
                    return false;
                const Tick window = std::max (p, std::min (2 * barLen, range.b - pos - p));
                return song.repeatRatio (pos, window, p, halfCredit) >= need;
            };
            // Bar-aligned cycles first: whole bars, 1 to 8.
            Tick cycle = 0;
            {
                Tick p = 0;
                for (int k = 0; k < kMaxBars && bar + k < static_cast<int> (riffIn.bars.size()); ++k)
                {
                    p += song.barLength (bar + k);
                    if (p > maxLen)
                        break;
                    if (fits (p, true, kFirstRepeat))
                    {
                        cycle = p;
                        break;
                    }
                }
            }
            // A cycle against the bar lines (polymeter) must repeat exactly and be shorter than the
            // aligned one; distances to later events shaped like the first one are the candidates.
            {
                std::vector<Tick> candidates;
                for (auto i = first + 1; i < evs.size() && evs[i].on - pos <= maxLen; ++i)
                    if (sameShape (evs[first], evs[i], 0) && evs[i].on - evs[first].on >= kQuarter)
                        candidates.push_back (evs[i].on - evs[first].on);
                std::sort (candidates.begin(), candidates.end());
                candidates.erase (std::unique (candidates.begin(), candidates.end()), candidates.end());
                for (const Tick p : candidates)
                {
                    if (cycle > 0 && p >= cycle)
                        break;
                    if (p % barLen == 0)
                        continue;
                    // A pulse of one repeated attack fits every shift; a cycle needs at least two shapes.
                    bool varied = false;
                    for (auto i = first + 1; i < evs.size() && evs[i].on < pos + p && ! varied; ++i)
                        varied = ! sameShape (evs[first], evs[i], 0);
                    if (! varied)
                        continue;
                    // A figure that divides the bar: three plays in a row are enough (motifs).
                    if (barLen % p == 0)
                    {
                        if (cycle == 0 && pos + 3 * p <= range.b && song.repeatRatio (pos, 2 * p, p) >= kFirstRepeat)
                        {
                            cycle = p;
                            break;
                        }
                        continue;
                    }
                    if (fits (p, false, kPolymeterRepeat))
                    {
                        cycle = p;
                        break;
                    }
                }
            }
            if (cycle == 0)
            {
                // Played once here: one bar, matched against the rest of the song below.
                const Tick end = std::min (song.barEnd (bar), range.b);
                Unit u;
                u.once = true;
                u.onset = pos;
                u.length = end - pos;
                u.section = range.name;
                units.push_back (u);
                pos = end;
                continue;
            }

            // A figure shorter than the bar that divides it: the riff is the bar.
            Tick unitLen = cycle;
            if (cycle < barLen && barLen % cycle == 0)
                unitLen = barLen;
            const bool aligned = song.barStart (song.barIndexAt (pos + unitLen)) == pos + unitLen || pos + unitLen >= riffIn.length();

            int repeats = 1;
            while (pos + (repeats + 1) * unitLen <= range.b && song.repeatRatio (pos, unitLen, repeats * unitLen) >= kFurtherRepeat)
                ++repeats;
            if (repeats == 1 && unitLen != cycle)
            {
                // The bar does not come again, but a figure inside it does, three times or more: that
                // figure is the unit (short motifs in finger-style and clean parts).
                int inner = 1;
                while (pos + (inner + 1) * cycle <= range.b && song.repeatRatio (pos, cycle, inner * cycle) >= kFurtherRepeat)
                    ++inner;
                if (inner >= 3)
                {
                    unitLen = cycle;
                    repeats = inner;
                }
            }
            if (repeats == 1 && aligned)
            {
                // Repeats only inside the bar, the next bar differs: this bar is played once.
                const Tick end = std::min (song.barEnd (bar), range.b);
                Unit u;
                u.once = true;
                u.onset = pos;
                u.length = end - pos;
                u.section = range.name;
                units.push_back (u);
                pos = end;
                continue;
            }
            Tick end = pos + repeats * unitLen;
            if (! aligned && end < range.b)
            {
                // A cycle against the bar lines is cut where its frame ends (Lucas 2018): take the
                // matching beginning of one more cycle, up to the next bar line.
                const int endBar = song.barIndexAt (end);
                const Tick cutAt = std::min (song.barEnd (endBar), range.b);
                if (cutAt - end < unitLen && song.repeatRatio (pos, cutAt - end, repeats * unitLen) >= kFurtherRepeat)
                    end = cutAt;
            }
            Unit u;
            u.onset = pos;
            u.length = unitLen;
            u.repeats = repeats;
            u.barAligned = aligned;
            u.frame = end - pos;
            u.section = range.name;
            units.push_back (u);
            // Continue at the next bar line at or after the end.
            const int endBar = song.barIndexAt (end);
            pos = song.barStart (endBar) == end ? end : std::min (song.barEnd (endBar), range.b);
        }
    }

    // Families across the song.
    struct Family { std::vector<std::size_t> members; std::vector<Ev> shape; Tick length = 0; };
    std::vector<Family> families;
    std::vector<int> familyOf (units.size(), -1);
    std::vector<Likeness> likeness (units.size());
    auto join = [&] (std::size_t i) {
        const auto shape = song.slice (units[i].onset, units[i].length);
        for (std::size_t f = 0; f < families.size(); ++f)
        {
            if (families[f].length != units[i].length)
                continue;
            const auto l = compare (families[f].shape, shape, units[i].length);
            if (l.score >= kFamily)
            {
                families[f].members.push_back (i);
                familyOf[i] = static_cast<int> (f);
                likeness[i] = l;
                return true;
            }
        }
        return false;
    };
    for (std::size_t i = 0; i < units.size(); ++i)
        if (! units[i].once && ! join (i))
        {
            families.push_back ({ { i }, song.slice (units[i].onset, units[i].length), units[i].length });
            familyOf[i] = static_cast<int> (families.size()) - 1;
        }
    // Bars played once may be a riff heard elsewhere, or the same as other bars played once. Runs of
    // adjacent once-bars in one section are searched for windows of 4, 2 and 1 bars, longest first.
    {
        std::vector<std::vector<std::size_t>> runs;
        for (std::size_t i = 0; i < units.size(); ++i)
        {
            if (! units[i].once)
                continue;
            const bool extends = ! runs.empty() && units[runs.back().back()].onset + units[runs.back().back()].length == units[i].onset
                                 && units[runs.back().back()].section == units[i].section;
            if (extends)
                runs.back().push_back (i);
            else
                runs.push_back ({ i });
        }
        std::vector<bool> used (units.size(), false);
        auto windowOf = [&] (const std::vector<std::size_t>& run, std::size_t at, std::size_t n) {
            Unit w = units[run[at]];
            w.once = false;
            w.length = units[run[at + n - 1]].onset + units[run[at + n - 1]].length - w.onset;
            w.frame = w.length;
            return w;
        };
        auto free = [&] (const std::vector<std::size_t>& run, std::size_t at, std::size_t n) {
            for (std::size_t k = at; k < at + n; ++k)
                if (used[run[k]])
                    return false;
            return true;
        };
        auto take = [&] (const std::vector<std::size_t>& run, std::size_t at, std::size_t n) {
            for (std::size_t k = at; k < at + n; ++k)
                used[run[k]] = true;
        };
        auto addUnit = [&] (const Unit& u, int family, const Likeness& l) {
            units.push_back (u);
            familyOf.push_back (family);
            likeness.push_back (l);
            if (family >= 0)
                families[static_cast<std::size_t> (family)].members.push_back (units.size() - 1);
        };
        for (std::size_t r = 0; r < runs.size(); ++r)
            for (std::size_t at = 0; at < runs[r].size(); ++at)
                for (std::size_t n = std::min<std::size_t> (4, runs[r].size() - at); n >= 1; --n)
                {
                    if (! free (runs[r], at, n))
                        continue;
                    const auto w = windowOf (runs[r], at, n);
                    const auto shape = song.slice (w.onset, w.length);
                    bool matched = false;
                    for (std::size_t f = 0; f < families.size() && ! matched; ++f)
                        if (families[f].length == w.length)
                            if (const auto l = compare (families[f].shape, shape, w.length); l.score >= kFamily)
                            {
                                take (runs[r], at, n);
                                addUnit (w, static_cast<int> (f), l);
                                matched = true;
                            }
                    for (std::size_t r2 = r; r2 < runs.size() && ! matched; ++r2)
                        for (std::size_t at2 = r2 == r ? at + n : 0; at2 + n <= runs[r2].size() && ! matched; ++at2)
                        {
                            if (! free (runs[r2], at2, n))
                                continue;
                            const auto w2 = windowOf (runs[r2], at2, n);
                            if (w2.length != w.length)
                                continue;
                            if (const auto l = compare (shape, song.slice (w2.onset, w2.length), w.length); l.score >= kFamily)
                            {
                                take (runs[r], at, n);
                                take (runs[r2], at2, n);
                                families.push_back ({ {}, shape, w.length });
                                const int f = static_cast<int> (families.size()) - 1;
                                addUnit (w, f, {});
                                addUnit (w2, f, l);
                                matched = true;
                            }
                        }
                    if (matched)
                    {
                        at += n - 1;
                        break;
                    }
                }
        // What is left stays played once, in stretches of up to four bars.
        for (const auto& run : runs)
        {
            std::size_t at = 0;
            while (at < run.size())
            {
                if (used[run[at]])
                {
                    ++at;
                    continue;
                }
                std::size_t n = 0;
                while (at + n < run.size() && ! used[run[at + n]] && n < 4)
                    ++n;
                auto w = windowOf (run, at, n);
                w.once = true;
                addUnit (w, -1, {});
                at += n;
            }
        }
        // The single once-bars themselves are replaced by the windows above.
        for (std::size_t i = 0; i < used.size(); ++i)
            if (units[i].once)
                units[i].length = 0;
    }

    const int low = riffIn.instrument.openMidi.empty() ? 40 : riffIn.instrument.openMidi.front();
    auto classify = [&] (Part& p, const std::vector<Ev>& shape, int plays, const std::vector<std::string>& names) {
        int single = 0, legato = 0, muted = 0;
        std::vector<int> pitches;
        for (const auto& e : shape)
        {
            single += e.pitches.size() == 1;
            legato += (e.artic & (HammerOn | PullOff | Tap | Bend)) != 0;
            muted += (e.artic & PalmMute) != 0;
            pitches.insert (pitches.end(), e.pitches.begin(), e.pitches.end());
        }
        const double n = std::max<double> (1, static_cast<double> (shape.size()));
        std::sort (pitches.begin(), pitches.end());
        const int height = pitches.empty() ? 0 : pitches[pitches.size() / 2] - low;
        // Rhythm tracks keep playing the riff under a solo: the section name decides only for most
        // occurrences and only away from the lowest register.
        const auto inSolo = std::count_if (names.begin(), names.end(), [] (const std::string& s) { return lower (s).find ("solo") != std::string::npos; });
        const bool soloName = inSolo * 2 > static_cast<long> (names.size()) && height >= 12;
        const bool soloPlaying = single / n >= 0.9 && legato / n >= 0.25 && height >= 19;
        if (soloName)
            p.reasons.push_back ("Abschnitt heißt Solo.");
        if (soloPlaying)
            p.reasons.push_back ("Einzeltöne hoch oben mit vielen Bindungen, Taps oder Bends.");
        if (soloName || soloPlaying)
            p.kind = PartKind::Solo;
        else if (plays >= 2)
        {
            if (single / n >= 0.9 && height >= 31 && muted / n < 0.2)
            {
                p.kind = PartKind::Lead;
                p.reasons.push_back ("Wiederholt, aber Einzeltöne hoch oben: Melodie- oder Zweitgitarre.");
            }
            else
            {
                p.kind = PartKind::Riff;
                p.reasons.push_back ("Wird " + std::to_string (plays) + "-mal gespielt.");
            }
        }
        else if (p.barCount <= 1)
        {
            p.kind = PartKind::Fill;
            p.reasons.push_back ("Einmal gespielt, höchstens ein Takt.");
        }
        else
        {
            p.kind = PartKind::Unclear;
            p.reasons.push_back ("Einmal gespielt: Übergang, durchkomponierter Teil oder Lesefehler.");
        }
    };

    auto partOf = [&] (const Unit& u) {
        Part p;
        p.section = u.section;
        p.onset = u.onset;
        p.length = u.length;
        p.firstBar = song.barIndexAt (u.onset) + 1;
        p.barCount = song.barIndexAt (u.onset + u.length - 1) - song.barIndexAt (u.onset) + 1;
        p.barAligned = u.barAligned;
        p.frame = u.barAligned ? 0 : u.frame;
        p.riff = cut (song, u.onset, u.length);
        return p;
    };

    std::vector<std::pair<Tick, Part>> ordered;
    for (std::size_t f = 0; f < families.size(); ++f)
    {
        const auto& fam = families[f];
        auto p = partOf (units[fam.members.front()]);
        p.family = static_cast<int> (f);
        int plays = 0;
        std::vector<std::string> names;
        for (const auto m : fam.members)
        {
            const auto& u = units[m];
            p.occurrences.push_back ({ u.onset, song.barIndexAt (u.onset) + 1, u.repeats, m == fam.members.front() ? 0 : likeness[m].transpose });
            plays += u.repeats;
            names.push_back (u.section);
        }
        if (! p.barAligned)
            p.reasons.push_back ("Zyklus läuft gegen die Taktstriche (Polymeter).");
        classify (p, fam.shape, plays, names);
        ordered.push_back ({ p.onset, std::move (p) });
    }
    for (std::size_t i = 0; i < units.size(); ++i)
        if (familyOf[i] < 0 && units[i].length > 0)
        {
            auto p = partOf (units[i]);
            p.occurrences.push_back ({ units[i].onset, p.firstBar, 1, 0 });
            classify (p, song.slice (units[i].onset, units[i].length), 1, { units[i].section });
            ordered.push_back ({ p.onset, std::move (p) });
        }
    std::stable_sort (ordered.begin(), ordered.end(), [] (const auto& a, const auto& b) { return a.first < b.first; });
    // Family numbers in song order.
    std::map<int, int> renumber;
    for (auto& [t, p] : ordered)
    {
        if (p.family >= 0)
        {
            const auto it = renumber.find (p.family);
            if (it != renumber.end())
                p.family = it->second;
            else
            {
                const int next = static_cast<int> (renumber.size());
                renumber[p.family] = next;
                p.family = next;
            }
        }
        out.parts.push_back (std::move (p));
    }
    out.families = static_cast<int> (renumber.size());
    return out;
}
}
