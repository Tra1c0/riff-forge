#include "riffimport/StyleGenerate.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <set>
#include <sstream>

#include "riffcore/Fretboard.h"
#include "riffcore/Playability.h"
#include "riffcore/RiffText.h"
#include "riffcore/Rng.h"
#include "riffimport/Features.h"

namespace riff::style
{
namespace
{
// Starting values (PRAXIS), to be checked against held-back songs and by ear.
constexpr double kDiscount = 0.75;      // absolute discounting of the transition counts
constexpr double kTypeShare = 0.6;      // chosen riff type against the whole band
constexpr int kBranch = 12;             // options tried per stroke
constexpr int kNodeBudget = 4000;       // search steps per candidate
constexpr int kOverlapN = 4;            // figure length for the near-copy test

/** One stroke token as Features writes it: duration, step of the bass, chord, technique letters. */
struct Tok
{
    std::string dur, step, chord, tech;
};

Tok parseTok (const std::string& s)
{
    Tok t;
    std::array<std::string*, 4> f { &t.dur, &t.step, &t.chord, &t.tech };
    std::size_t a = 0;
    for (std::size_t i = 0; i < 4; ++i)
    {
        const auto b = i == 3 ? std::string::npos : s.find (':', a);
        *f[i] = s.substr (a, b == std::string::npos ? std::string::npos : b - a);
        if (b == std::string::npos)
            break;
        a = b + 1;
    }
    return t;
}

std::string rtKey (const Tok& t)
{
    return t.dur + "|" + t.chord + "|" + t.tech;
}

/** Duration plus step: what the copy guard compares, transposition-free. */
std::string pairKey (const std::string& dur, const std::string& step)
{
    return dur + ":" + step;
}

struct CorpusRiff
{
    std::size_t band = 0;           // index into the genre's bands
    int index = 0;                  // index into BandProfile::riffs
    Riff riff;
    RiffFeatures features;
    std::vector<Tok> toks;
    bool aligned = true;
    int bassLo = 99, bassHi = -1;   // bass register above the lowest open string
    int maxFret = 0, maxSpan = 0;
};

/** Interpolated absolute discounting up to order 3 over a closed vocabulary. */
struct Model
{
    std::map<std::string, double> uni;
    double uniTotal = 0;
    std::map<std::string, std::map<std::string, double>> ctx1, ctx2;

    void addCycle (const std::vector<std::string>& seq)
    {
        const auto n = seq.size();
        for (std::size_t i = 0; i < n; ++i)
        {
            const auto& x = seq[i];
            uni[x] += 1;
            uniTotal += 1;
            ctx1[seq[(i + n - 1) % n]][x] += 1;
            ctx2[seq[(i + n - 2) % n] + "\t" + seq[(i + n - 1) % n]][x] += 1;
        }
    }

    static double level (const std::map<std::string, std::map<std::string, double>>& m, const std::string& h,
                         const std::string& x, double lower)
    {
        const auto it = m.find (h);
        if (it == m.end())
            return lower;
        double total = 0;
        for (const auto& [k, v] : it->second)
            total += v;
        const auto c = it->second.find (x);
        const double cx = c == it->second.end() ? 0.0 : c->second;
        const double types = static_cast<double> (it->second.size());
        return std::max (cx - kDiscount, 0.0) / total + kDiscount * types / total * lower;
    }

    /** h1 the previous token, h2 the one before ("" at the start: shorter context). */
    double p (const std::string& x, const std::string& h1, const std::string& h2, std::size_t vocab) const
    {
        const auto u = uni.find (x);
        const double pu = ((u == uni.end() ? 0.0 : u->second) + 0.5) / (uniTotal + 0.5 * static_cast<double> (std::max<std::size_t> (1, vocab)));
        if (h1.empty())
            return pu;
        const double pb = level (ctx1, h1, x, pu);
        if (h2.empty())
            return pb;
        return level (ctx2, h2 + "\t" + h1, x, pb);
    }
};

/** Voicing above the bass for a chord name; intervals in semitones. Thirds, sixths and sevenths take the size
    that fits the allowed scale degrees. */
std::vector<int> voicing (const std::string& chord, int bassRel, const std::set<int>& allowed)
{
    auto fits = [&] (int i) { return allowed.count ((bassRel + i) % 12) != 0; };
    auto either = [&] (int a, int b) { return fits (a) || ! fits (b) ? a : b; };
    static const std::map<std::string, std::vector<int>> fixed {
        { "einzel", { 0 } },        { "oktave", { 0, 12 } },        { "power", { 0, 7 } },
        { "quarte", { 0, 5 } },     { "tritonus", { 0, 6 } },       { "dur", { 0, 7, 16 } },
        { "moll", { 0, 7, 15 } },   { "sus2", { 0, 7, 14 } },       { "sus4", { 0, 7, 17 } },
        { "add9", { 0, 7, 14, 16 } }, { "madd9", { 0, 7, 14, 15 } }, { "maj7", { 0, 7, 11, 16 } },
        { "m7", { 0, 7, 10, 15 } }, { "7", { 0, 7, 10, 16 } },      { "maj9", { 0, 4, 11, 14 } },
        { "m9", { 0, 3, 10, 14 } }, { "mmaj7", { 0, 7, 11, 15 } },  { "quarten", { 0, 5, 10 } },
        { "vermindert", { 0, 3, 6 } }, { "uebermaessig", { 0, 4, 8 } }, { "7sus2", { 0, 7, 10, 14 } },
        { "7sus4", { 0, 5, 10 } },  { "6add9", { 0, 7, 9, 14 } },   { "cluster", { 0, 1 } },
        { "andere", { 0, 7 } },
    };
    if (chord == "terz")
        return { 0, either (3, 4) };
    if (chord == "sekunde")
        return { 0, either (2, 1) };
    if (chord == "sexte")
        return { 0, either (8, 9) };
    if (chord == "septime")
        return { 0, either (10, 11) };
    const auto it = fixed.find (chord);
    return it == fixed.end() ? std::vector<int> { 0 } : it->second;
}

std::uint16_t articOf (const std::string& tech)
{
    std::uint16_t a = 0;
    for (const char c : tech)
        switch (c)
        {
            case 'm': a |= PalmMute; break;
            case '>': a |= Accent; break;
            case 'x': a |= Dead; break;
            case 's': a |= SlideIn; break;
            case 'h': a |= HammerOn; break;
            case 'p': a |= PullOff; break;
            case 'b': a |= Bend; break;
            case '*': a |= Pinch; break;
            case 't': a |= Tap; break;
            case 'o': a |= Harmonic; break;
            case 'l': a |= LetRing; break;
            default: break;
        }
    return a;
}

int stepValue (const std::string& s)
{
    return std::atoi (s.c_str());   // "+3" -> 3, "-5" -> -5
}

std::string positionOf (Tick onset, const std::vector<Bar>& bars)
{
    std::size_t b = 0;
    while (b + 1 < bars.size() && bars[b + 1].start <= onset)
        ++b;
    const Tick r = (onset - bars[b].start) % kQuarter;
    if (r == 0)
        return "schlag";
    if (r == kEighth)
        return "achtel";
    if (r % kSixteenth == 0)
        return "16tel";
    if (r % kSixteenthTriplet == 0)
        return "triole";
    return "andere";
}

/** Windows of duration:step pairs over a cyclic token list, the first step blanked (it lies outside). */
std::vector<std::string> windows (const std::vector<std::pair<std::string, std::string>>& seq, int len)
{
    std::vector<std::string> out;
    const auto n = seq.size();
    if (n == 0)
        return out;
    for (std::size_t i = 0; i < n; ++i)
    {
        std::string key = pairKey (seq[i].first, "-");
        for (int j = 1; j < len; ++j)
        {
            const auto& [d, s] = seq[(i + static_cast<std::size_t> (j)) % n];
            key += " " + pairKey (d, s);
        }
        out.push_back (std::move (key));
    }
    return out;
}

/** Distinct bass notes per bar of a cycle. */
double distinctBassPerBar (const Riff& r)
{
    std::set<int> bass;
    for (const auto& e : r.events)
        if (! e.notes.empty() && (e.artic & Dead) == 0)
        {
            int b = e.notes.front().midi;
            for (const auto& n : e.notes)
                b = std::min (b, n.midi);
            bass.insert (b);
        }
    return static_cast<double> (bass.size()) / static_cast<double> (std::max<std::size_t> (1, r.bars.size()));
}

std::string fmt (double v, int decimals)
{
    std::ostringstream s;
    s.setf (std::ios::fixed);
    s.precision (decimals);
    s << v;
    return s.str();
}

std::string join (const std::set<std::string>& s)
{
    std::string out;
    for (const auto& x : s)
        out += (out.empty() ? "" : ", ") + x;
    return out;
}

double gumbel (Rng& rng)
{
    const double u = (static_cast<double> (rng.next()) + 0.5) / 4294967296.0;
    return -std::log (-std::log (u));
}

/** What the generator may use, closed: from the band (or type), from the genre below signature 1, plus unlocks. */
struct Vocab
{
    std::set<std::string> dur, tech, chord, position, pc;
};

struct Choice
{
    std::string rt;
    Tok tok;
    Tick onset = 0;
    Tick ticks = 0;
    int bass = -1;          // bass midi after this stroke (unchanged for strokes without pitch)
};

struct Candidate
{
    bool valid = false;
    StyleRiff out;
    double score = -1e300;
    std::string why;        // reason when invalid
};

struct Generator
{
    const StyleProfile& prof;
    const GenreProfile& genre;
    const BandProfile& band;
    std::size_t bandIndex;
    const StyleRequest& req;
    std::vector<CorpusRiff> corpus;
    std::vector<std::size_t> bandRiffs, typeRiffs;
    Model gRt, bRt, tRt, gStep, bStep, tStep;
    Vocab vocab;
    std::vector<Tok> units;                     // rhythm/chord/technique units the search may use
    std::vector<std::string> steps;             // bass steps the search may use
    std::set<std::string> forbidden;            // windows of maxCopy + 1 pairs found in the corpus
    std::vector<std::set<std::string>> copySets;    // per length 2..maxCopy+1
    std::vector<std::set<std::string>> figures; // per corpus riff: its 4-stroke figures
    std::vector<double> sd;                     // band standard deviation per feature
    double stillShare = 0;
    bool typeChosen = false;

    Generator (const StyleProfile& p, const GenreProfile& g, const BandProfile& b, std::size_t bi, const StyleRequest& r)
        : prof (p), genre (g), band (b), bandIndex (bi), req (r)
    {
    }

    void load()
    {
        for (std::size_t bi = 0; bi < genre.bands.size(); ++bi)
            for (std::size_t i = 0; i < genre.bands[bi].riffs.size(); ++i)
            {
                const auto& pr = genre.bands[bi].riffs[i];
                std::vector<RiffTextError> errs;
                const auto r = parseRiffText (pr.rifftext, errs);
                if (! r || r->events.empty())
                    continue;
                CorpusRiff c;
                c.band = bi;
                c.index = static_cast<int> (i);
                c.riff = *r;
                c.aligned = pr.vector.size() <= 15 || pr.vector[15] == 0;
                c.features = measureRiff (c.riff, c.aligned, pr.plays, -1);
                for (const auto& t : c.features.tokens)
                    c.toks.push_back (parseTok (t));
                const int low = c.riff.instrument.openMidi.empty() ? 40 : c.riff.instrument.openMidi.front();
                for (const auto& e : c.riff.events)
                {
                    if (e.notes.empty())
                        continue;
                    int bass = 999, lo = 99, hi = -1;
                    for (const auto& n : e.notes)
                    {
                        bass = std::min (bass, n.midi);
                        c.maxFret = std::max (c.maxFret, n.fret);
                        if (n.fret > 0)
                        {
                            lo = std::min (lo, n.fret);
                            hi = std::max (hi, n.fret);
                        }
                    }
                    if ((e.artic & Dead) == 0)
                    {
                        c.bassLo = std::min (c.bassLo, bass - low);
                        c.bassHi = std::max (c.bassHi, bass - low);
                    }
                    if (hi >= 0)
                        c.maxSpan = std::max (c.maxSpan, hi - lo);
                }
                corpus.push_back (std::move (c));
            }
        for (std::size_t i = 0; i < corpus.size(); ++i)
            if (corpus[i].band == bandIndex)
            {
                bandRiffs.push_back (i);
                const auto& pr = band.riffs[static_cast<std::size_t> (corpus[i].index)];
                if (req.type >= 0 && pr.type == req.type)
                    typeRiffs.push_back (i);
            }
        typeChosen = req.type >= 0 && ! typeRiffs.empty();
    }

    void buildModels()
    {
        for (std::size_t i = 0; i < corpus.size(); ++i)
        {
            std::vector<std::string> rt, st;
            for (const auto& t : corpus[i].toks)
            {
                rt.push_back (rtKey (t));
                if (t.step != "x")
                    st.push_back (t.step);
            }
            gRt.addCycle (rt);
            gStep.addCycle (st);
            if (corpus[i].band == bandIndex)
            {
                bRt.addCycle (rt);
                bStep.addCycle (st);
                if (std::find (typeRiffs.begin(), typeRiffs.end(), i) != typeRiffs.end())
                {
                    tRt.addCycle (rt);
                    tStep.addCycle (st);
                }
            }
        }
        if (const auto it = band.raw.find ("klang"); it != band.raw.end())
            stillShare = it->second.p ("still");
    }

    void buildVocab (std::vector<std::string>& lines)
    {
        const auto& own = typeChosen ? typeRiffs : bandRiffs;
        auto collect = [&] (const CorpusRiff& c, Vocab& v) {
            for (const auto& t : c.toks)
            {
                v.dur.insert (t.dur);
                v.chord.insert (t.chord);
                if (t.tech == "-")
                    v.tech.insert ("-");
                else
                    for (const char ch : t.tech)
                        v.tech.insert (std::string (1, ch));
            }
            if (const auto it = c.features.groups.find ("position"); it != c.features.groups.end())
                for (const auto& [k, w] : it->second.counts)
                    v.position.insert (k);
            if (const auto it = c.features.groups.find ("tonklasse"); it != c.features.groups.end())
                for (const auto& [k, w] : it->second.counts)
                    v.pc.insert (k);
        };
        for (const auto i : own)
            collect (corpus[i], vocab);
        if (req.signature < 0.999)
        {
            // Below the band's own signature the genre's vocabulary is open, weighted by the transitions.
            for (const auto& c : corpus)
                collect (c, vocab);
            lines.push_back ("Vokabular: Band und Genre (Signatur-Stärke unter 1)");
        }
        else
            lines.push_back (std::string ("Vokabular geschlossen auf ") + (typeChosen ? "die Riff-Art" : "die Band"));
        std::set<std::string> unlocked;
        for (const auto& u : req.unlock)
        {
            const auto colon = u.find (':');
            if (colon == std::string::npos)
                continue;
            const auto g = u.substr (0, colon), k = u.substr (colon + 1);
            if (g == "dauer" && durationTicks (k) > 0)
                vocab.dur.insert (k);
            else if (g == "technik")
                for (const char ch : k)
                    vocab.tech.insert (std::string (1, ch));
            else if (g == "akkord")
                vocab.chord.insert (k);
            else if (g == "position")
                vocab.position.insert (k);
            else if (g == "tonklasse")
                vocab.pc.insert (k);
            else
                continue;
            unlocked.insert (u);
        }
        if (! unlocked.empty())
            lines.push_back ("Freigeschaltet: " + join (unlocked));
        std::set<std::string> durNames, techNames, chordNames, pcNames;
        for (const auto& d : vocab.dur)
            durNames.insert (keyName ("dauer", d));
        for (const auto& t : vocab.tech)
            techNames.insert (t == "-" ? "ohne Technik" : keyName ("technik", t));
        for (const auto& c : vocab.chord)
            if (c != "x")
                chordNames.insert (keyName ("akkord", c));
        for (const auto& p : vocab.pc)
            pcNames.insert (keyName ("tonklasse", p));
        lines.push_back ("Notenwerte: " + join (durNames));
        lines.push_back ("Techniken: " + join (techNames));
        lines.push_back ("Klänge: " + join (chordNames));
        lines.push_back ("Tonstufen: " + join (pcNames));

        // Units: every combination seen in the genre whose parts are all allowed; unlocked durations join with
        // the band's most common chord and technique.
        std::set<std::string> seen;
        auto allowedTok = [&] (const Tok& t) {
            if (vocab.dur.count (t.dur) == 0 || durationTicks (t.dur) <= 0)
                return false;
            if (t.chord != "x" && vocab.chord.count (t.chord) == 0)
                return false;
            if (t.tech == "-")
                return vocab.tech.count ("-") != 0;
            for (const char ch : t.tech)
                if (vocab.tech.count (std::string (1, ch)) == 0)
                    return false;
            return true;
        };
        std::map<std::string, int> chordTech;
        for (const auto& c : corpus)
            for (const auto& t : c.toks)
            {
                if (c.band == bandIndex)
                    ++chordTech[t.chord + "|" + t.tech];
                if (allowedTok (t) && seen.insert (rtKey (t)).second)
                    units.push_back (t);
            }
        std::string common = "einzel|-";
        int best = 0;
        for (const auto& [k, n] : chordTech)
            if (n > best)
            {
                best = n;
                common = k;
            }
        for (const auto& d : vocab.dur)
        {
            const auto bar = common.find ('|');
            Tok t { d, "0", common.substr (0, bar), common.substr (bar + 1) };
            if (allowedTok (t) && seen.insert (rtKey (t)).second)
                units.push_back (t);
        }
        std::set<std::string> stepSet;
        for (const auto& c : corpus)
            if (c.band == bandIndex || req.signature < 0.999)
                for (const auto& t : c.toks)
                    if (t.step != "x" && t.step.find_first_of ("<>") == std::string::npos)
                        stepSet.insert (t.step);
        stepSet.insert ("0");
        steps.assign (stepSet.begin(), stepSet.end());
    }

    void buildGuards()
    {
        const int maxLen = std::max (2, req.maxCopy + 1);
        copySets.assign (static_cast<std::size_t> (maxLen + 1), {});
        for (const auto& c : corpus)
        {
            std::vector<std::pair<std::string, std::string>> seq;
            for (const auto& t : c.toks)
                seq.push_back ({ t.dur, t.step });
            for (int len = 2; len <= maxLen; ++len)
                for (auto& w : windows (seq, len))
                    copySets[static_cast<std::size_t> (len)].insert (std::move (w));
            std::set<std::string> fig;
            for (auto& w : windows (seq, kOverlapN))
                fig.insert (std::move (w));
            figures.push_back (std::move (fig));
        }
        forbidden = copySets[static_cast<std::size_t> (maxLen)];

        // Spread of each feature in the band, for the distance to the type's centre.
        const auto dims = featureNames().size();
        sd.assign (dims, 1.0);
        if (bandRiffs.size() > 1)
            for (std::size_t k = 0; k < dims; ++k)
            {
                double m = 0, s = 0;
                for (const auto i : bandRiffs)
                    m += corpus[i].features.vector[k];
                m /= static_cast<double> (bandRiffs.size());
                for (const auto i : bandRiffs)
                    s += (corpus[i].features.vector[k] - m) * (corpus[i].features.vector[k] - m);
                s = std::sqrt (s / static_cast<double> (bandRiffs.size()));
                sd[k] = s > 1e-9 ? s : 1.0;
            }
    }

    /** log p of a unit after two units, mixed between genre and band by the signature strength. */
    double rtLog (const std::string& x, const std::string& h1, const std::string& h2) const
    {
        const auto v = units.size();
        double pb = bRt.p (x, h1, h2, v);
        if (typeChosen)
            pb = kTypeShare * tRt.p (x, h1, h2, v) + (1 - kTypeShare) * pb;
        const double pg = gRt.p (x, h1, h2, v);
        return (1 - req.signature) * std::log (pg) + req.signature * std::log (pb);
    }

    double stepLog (const std::string& x, const std::string& h1, const std::string& h2) const
    {
        const auto v = steps.size();
        double pb = bStep.p (x, h1, h2, v);
        if (typeChosen)
            pb = kTypeShare * tStep.p (x, h1, h2, v) + (1 - kTypeShare) * pb;
        const double pg = gStep.p (x, h1, h2, v);
        return (1 - req.signature) * std::log (pg) + req.signature * std::log (pb);
    }

    /** Band-only log probability per stroke, the yardstick for candidates. */
    double bandLogProb (const std::vector<Choice>& ch) const
    {
        double sum = 0;
        std::vector<std::string> st;
        for (std::size_t i = 0; i < ch.size(); ++i)
        {
            const auto h1 = rtKeyAt (ch, i, 1), h2 = rtKeyAt (ch, i, 2);
            sum += std::log (bRt.p (ch[i].rt, h1, h2, units.size()));
            if (ch[i].tok.step != "x" && ch[i].tok.step != "-")
            {
                const auto s1 = st.empty() ? std::string() : st.back();
                const auto s2 = st.size() < 2 ? std::string() : st[st.size() - 2];
                sum += std::log (bStep.p (ch[i].tok.step, s1, s2, steps.size()));
            }
            if (ch[i].tok.step != "x")
                st.push_back (ch[i].tok.step);
        }
        return ch.empty() ? 0.0 : sum / static_cast<double> (ch.size());
    }

    static std::string rtKeyAt (const std::vector<Choice>& ch, std::size_t i, std::size_t back)
    {
        return i >= back ? ch[i - back].rt : std::string();
    }

    /** True if the last maxCopy + 1 strokes form a corpus window. */
    bool copies (const std::vector<Choice>& ch) const
    {
        const auto len = static_cast<std::size_t> (req.maxCopy + 1);
        if (ch.size() < len)
            return false;
        std::string key = pairKey (ch[ch.size() - len].tok.dur, "-");
        for (std::size_t j = ch.size() - len + 1; j < ch.size(); ++j)
            key += " " + pairKey (ch[j].tok.dur, ch[j].tok.step);
        return forbidden.count (key) != 0;
    }

    Candidate attempt (int index)
    {
        Candidate cand;
        auto rng = substream (req.seed, Stage::Coupling, static_cast<std::uint32_t> (index));
        // Frame from a riff of the type (or of the band, when searching further out).
        const auto& pool = typeChosen && req.distance <= 0.5 ? typeRiffs : bandRiffs;
        const auto& frame = corpus[pool[rng.below (static_cast<std::uint32_t> (pool.size()))]];
        const auto& bars = frame.riff.bars;
        const Tick L = frame.riff.length();
        const auto& inst = frame.riff.instrument;
        const int low = inst.openMidi.empty() ? 40 : inst.openMidi.front();
        const int tonic = frame.features.tonic;
        int bassLo = 99, bassHi = -1, maxFret = 0, maxSpan = 0;
        for (const auto i : bandRiffs)
        {
            bassLo = std::min (bassLo, corpus[i].bassLo);
            bassHi = std::max (bassHi, corpus[i].bassHi);
            maxFret = std::max (maxFret, corpus[i].maxFret);
            maxSpan = std::max (maxSpan, corpus[i].maxSpan);
        }
        if (bassHi < bassLo)
        {
            bassLo = 0;
            bassHi = 12;
        }
        int startBass = -1;
        for (const auto& e : frame.riff.events)
            if (! e.notes.empty() && (e.artic & Dead) == 0)
            {
                startBass = e.notes.front().midi;
                for (const auto& n : e.notes)
                    startBass = std::min (startBass, n.midi);
                break;
            }
        if (startBass < 0)
            startBass = low;
        Tick minTicks = L;
        for (const auto& u : units)
            minTicks = std::min (minTicks, durationTicks (u.dur));

        const double temperature = 1.0 + 2.0 * req.distance;
        struct Option
        {
            std::size_t unit;
            std::string step;
            double key;
        };
        struct Node
        {
            std::vector<Option> options;
            std::size_t next = 0;
        };
        std::vector<Choice> chosen;
        std::vector<Node> stack;
        int budget = kNodeBudget;

        auto lastBass = [&] {
            for (auto it = chosen.rbegin(); it != chosen.rend(); ++it)
                if (it->bass >= 0)
                    return it->bass;
            return -1;
        };
        auto stepHistory = [&] (std::size_t back) {
            std::size_t seen = 0;
            for (auto it = chosen.rbegin(); it != chosen.rend(); ++it)
                if (it->tok.step != "x")
                    if (++seen == back)
                        return it->tok.step == "-" ? std::string() : it->tok.step;
            return std::string();
        };
        auto expand = [&] {
            Node node;
            const Tick onset = chosen.empty() ? 0 : chosen.back().onset + chosen.back().ticks;
            if (vocab.position.count (positionOf (onset, bars)) == 0 && ! vocab.position.empty())
                return node;
            const auto h1 = chosen.empty() ? std::string() : chosen.back().rt;
            const auto h2 = chosen.size() < 2 ? std::string() : chosen[chosen.size() - 2].rt;
            const auto s1 = stepHistory (1), s2 = stepHistory (2);
            const int prevBass = lastBass();
            for (std::size_t u = 0; u < units.size(); ++u)
            {
                const Tick t = durationTicks (units[u].dur);
                const Tick rest = L - onset - t;
                if (t <= 0 || rest < 0 || (rest > 0 && rest < minTicks))
                    continue;
                const double lr = rtLog (rtKey (units[u]), h1, h2) / temperature;
                if (units[u].chord == "x")
                {
                    node.options.push_back ({ u, "x", lr + gumbel (rng) });
                    continue;
                }
                if (prevBass < 0)
                {
                    node.options.push_back ({ u, "-", lr + gumbel (rng) });
                    continue;
                }
                for (const auto& s : steps)
                {
                    const int bass = prevBass + stepValue (s);
                    if (bass - low < bassLo || bass - low > bassHi)
                        continue;
                    if (vocab.pc.count (std::to_string (((bass - tonic) % 12 + 12) % 12)) == 0)
                        continue;
                    node.options.push_back ({ u, s, lr + stepLog (s, s1, s2) / temperature + gumbel (rng) });
                }
            }
            std::sort (node.options.begin(), node.options.end(), [] (const Option& a, const Option& b) {
                return a.key != b.key ? a.key > b.key : a.unit < b.unit;
            });
            if (node.options.size() > static_cast<std::size_t> (kBranch))
                node.options.resize (static_cast<std::size_t> (kBranch));
            return node;
        };

        bool done = false;
        stack.push_back (expand());
        while (! stack.empty() && budget-- > 0)
        {
            auto& node = stack.back();
            if (node.next >= node.options.size())
            {
                stack.pop_back();
                if (! chosen.empty())
                    chosen.pop_back();
                continue;
            }
            const auto& o = node.options[node.next++];
            Choice c;
            c.tok = units[o.unit];
            c.tok.step = o.step;
            c.rt = rtKey (units[o.unit]);
            c.onset = chosen.empty() ? 0 : chosen.back().onset + chosen.back().ticks;
            c.ticks = durationTicks (c.tok.dur);
            const int prevBass = lastBass();
            c.bass = o.step == "x" ? -1 : o.step == "-" ? startBass : prevBass + stepValue (o.step);
            chosen.push_back (c);
            if (copies (chosen))
            {
                chosen.pop_back();
                continue;
            }
            if (c.onset + c.ticks == L)
            {
                if (finishable (chosen))
                {
                    done = true;
                    break;
                }
                chosen.pop_back();
                continue;
            }
            stack.push_back (expand());
        }
        if (! done)
        {
            cand.why = "Suche ohne Ergebnis";
            return cand;
        }
        return render (chosen, frame, low, tonic, maxFret, maxSpan, rng);
    }

    /** The wrap-around of the cycle: the first pitched stroke steps from the last one, and no window across the
        end may be a corpus window. */
    bool finishable (const std::vector<Choice>& ch) const
    {
        int first = -1, last = -1;
        for (const auto& c : ch)
            if (c.bass >= 0)
            {
                if (first < 0)
                    first = c.bass;
                last = c.bass;
            }
        std::vector<std::pair<std::string, std::string>> seq;
        bool firstPitched = true;
        for (const auto& c : ch)
        {
            std::string step = c.tok.step;
            if (c.bass >= 0 && firstPitched)
            {
                const int s = first - last;
                step = s > 12 ? ">+12" : s < -12 ? "<-12" : (s > 0 ? "+" : "") + std::to_string (s);
                firstPitched = false;
            }
            seq.push_back ({ c.tok.dur, step });
        }
        for (const auto& w : windows (seq, req.maxCopy + 1))
            if (forbidden.count (w) != 0)
                return false;
        return true;
    }

    Candidate render (const std::vector<Choice>& ch, const CorpusRiff& frame, int low, int tonic, int maxFret,
                      int maxSpan, Rng& rng)
    {
        Candidate cand;
        Riff r;
        r.bars = frame.riff.bars;
        r.instrument = frame.riff.instrument;
        r.bpm = frame.riff.bpm;
        std::set<int> allowedPcs;
        for (const auto& p : vocab.pc)
            allowedPcs.insert (std::atoi (p.c_str()));
        int bass = -1;
        for (const auto& c : ch)
        {
            Event e;
            e.onset = c.onset;
            e.duration = c.ticks;
            e.artic = articOf (c.tok.tech);
            if (c.bass >= 0)
                bass = c.bass;
            const int b = bass >= 0 ? bass : low;
            const int rel = ((b - tonic) % 12 + 12) % 12;
            const auto chord = c.tok.chord == "x" ? std::string ("einzel") : c.tok.chord;
            for (const int i : voicing (chord, rel, allowedPcs))
                e.notes.push_back ({ b + i, -1, -1 });
            // Rests as often as the band leaves them, only on longer values.
            if (c.ticks >= kEighth && rng.chance (static_cast<int> (std::lround (stillShare * 1000))))
                e.duration = c.ticks / 2;
            r.events.push_back (std::move (e));
        }
        Params params;
        params.global.bpm = r.bpm;
        params.global.instrument = r.instrument;
        params.playability.maxFret = std::max (params.playability.maxFret, maxFret);
        params.playability.maxSpan = std::max (params.playability.maxSpan, maxSpan);
        // Speed limits from the band: what it plays is playable for this style.
        params.playability.maxDownpickNpsX10 = std::max (params.playability.maxDownpickNpsX10, 200);
        params.playability.maxAlternateNpsX10 = std::max (params.playability.maxAlternateNpsX10, 250);
        Explanation ex;
        solveFretboard (r.events, r.instrument, params.playability, params.pitch, params.technique, {}, ex);
        // Techniques the chosen fret cannot carry: an open string cannot be bent, slid into or hammered on.
        for (auto& e : r.events)
            if (! e.notes.empty() && std::all_of (e.notes.begin(), e.notes.end(), [] (const Note& n) { return n.fret == 0; }))
                e.artic = static_cast<std::uint16_t> (e.artic & ~(Bend | SlideIn | HammerOn));
        const auto play = analyzePlayability (r, params);
        if (! play.playable())
        {
            cand.why = "nicht spielbar";
            return cand;
        }

        // Copy guard, measured on the finished riff as the profile would see it.
        const auto f = measureRiff (r, frame.aligned, 4, -1);
        std::vector<std::pair<std::string, std::string>> seq;
        for (const auto& t : f.tokens)
        {
            const auto tk = parseTok (t);
            seq.push_back ({ tk.dur, tk.step });
        }
        int longest = 0;
        for (int len = 2; len < static_cast<int> (copySets.size()); ++len)
        {
            bool any = false;
            for (const auto& w : windows (seq, len))
                if (copySets[static_cast<std::size_t> (len)].count (w) != 0)
                {
                    any = true;
                    break;
                }
            if (! any)
                break;
            longest = len;
        }
        double overlap = 0;
        std::size_t nearest = 0;
        {
            std::set<std::string> mine;
            for (auto& w : windows (seq, kOverlapN))
                mine.insert (std::move (w));
            for (std::size_t i = 0; i < figures.size() && ! mine.empty(); ++i)
            {
                int shared = 0;
                for (const auto& w : mine)
                    shared += figures[i].count (w) != 0 ? 1 : 0;
                const double o = static_cast<double> (shared) / static_cast<double> (mine.size());
                if (o > overlap)
                {
                    overlap = o;
                    nearest = i;
                }
            }
        }
        if (longest > req.maxCopy)
        {
            cand.why = "zu lange Übernahme";
            return cand;
        }
        if (overlap > req.maxOverlap)
        {
            cand.why = "zu nah an einem Original";
            return cand;
        }

        // Typical range: a Markov chain likes to repeat its likeliest step, so features that make a riff (density,
        // syncopation, palm mute, chords, bass movement, distinct bass notes) must stay near what the riffs of the
        // pool show; the margin grows with the distance setting.
        const auto& pool = typeChosen ? typeRiffs : bandRiffs;
        {
            static constexpr std::array<std::size_t, 6> checked { 0, 2, 3, 7, 11, 13 };
            for (const auto k : checked)
            {
                double lo = 1e300, hi = -1e300;
                for (const auto i : pool)
                {
                    lo = std::min (lo, corpus[i].features.vector[k]);
                    hi = std::max (hi, corpus[i].features.vector[k]);
                }
                const double margin = (0.15 + 0.5 * req.distance) * (hi - lo) + 0.05 * std::abs (hi) + 0.01;
                if (f.vector[k] < lo - margin || f.vector[k] > hi + margin)
                {
                    cand.why = "untypisch: " + featureNames()[k];
                    return cand;
                }
            }
            double minDistinct = 1e300;
            for (const auto i : pool)
                minDistinct = std::min (minDistinct, distinctBassPerBar (corpus[i].riff));
            if (distinctBassPerBar (r) < minDistinct * (1.0 - 0.5 * req.distance) - 1e-9)
            {
                cand.why = "untypisch: zu wenig verschiedene Basstöne";
                return cand;
            }
        }

        // Distance to the centre of the riff type (or band) in band standard deviations.
        double dist = 0;
        {
            std::vector<double> centre (sd.size(), 0.0);
            for (const auto i : pool)
                for (std::size_t k = 0; k < centre.size(); ++k)
                    centre[k] += corpus[i].features.vector[k];
            for (auto& x : centre)
                x /= static_cast<double> (std::max<std::size_t> (1, pool.size()));
            for (std::size_t k = 0; k < centre.size() && k < f.vector.size(); ++k)
                dist += (f.vector[k] - centre[k]) * (f.vector[k] - centre[k]) / (sd[k] * sd[k]);
            dist = std::sqrt (dist / static_cast<double> (std::max<std::size_t> (1, centre.size())));
        }

        cand.valid = true;
        auto& o = cand.out;
        o.riff = r;
        o.templateRiff = frame.index;
        o.type = typeChosen ? req.type : band.riffs[static_cast<std::size_t> (frame.index)].type;
        o.logProb = bandLogProb (ch);
        o.longestCopy = longest;
        o.overlap = overlap;
        // Close to the typical riff first; the likelihood only breaks ties, since it rewards monotony.
        cand.score = -(1.0 - req.distance) * dist + 0.25 * o.logProb;

        const auto& pr = band.riffs[static_cast<std::size_t> (frame.index)];
        const auto& song = pr.song >= 0 && pr.song < static_cast<int> (band.songs.size()) ? band.songs[static_cast<std::size_t> (pr.song)] : ProfileSong {};
        std::string sigs;
        for (const auto& b : r.bars)
        {
            const auto s = std::to_string (b.sig.num) + "/" + std::to_string (b.sig.den);
            if (sigs.find (s) == std::string::npos)
                sigs += (sigs.empty() ? "" : ", ") + s;
        }
        o.explanation.push_back ("Rahmen aus " + (song.titel.empty() ? song.path : song.titel) + ", Takt "
                                 + std::to_string (pr.firstBar) + ": " + std::to_string (r.bars.size()) + " Takt(e) " + sigs
                                 + ", " + std::to_string (r.bpm) + " BPM, " + tuningKey (r.instrument)
                                 + (frame.aligned ? "" : ", Zyklus gegen die Taktstriche"));
        o.explanation.push_back ("Abstand zur Mitte der " + std::string (typeChosen ? "Riff-Art" : "Band") + ": "
                                 + fmt (dist, 2) + " Standardabweichungen");
        const auto& near = corpus[nearest];
        const auto& nearBand = genre.bands[near.band];
        const auto& nearRiff = nearBand.riffs[static_cast<std::size_t> (near.index)];
        const auto& nearSong = nearRiff.song >= 0 && nearRiff.song < static_cast<int> (nearBand.songs.size())
                                   ? nearBand.songs[static_cast<std::size_t> (nearRiff.song)] : ProfileSong {};
        o.explanation.push_back ("Kopierschutz: längste Übernahme " + std::to_string (longest) + " Anschläge (Grenze "
                                 + std::to_string (req.maxCopy) + "), ähnlichstes Original " + nearBand.band + " – "
                                 + (nearSong.titel.empty() ? nearSong.path : nearSong.titel) + " Takt "
                                 + std::to_string (nearRiff.firstBar) + " mit " + std::to_string (static_cast<int> (std::lround (overlap * 100)))
                                 + " % gleichen Viererfiguren (Grenze " + std::to_string (static_cast<int> (std::lround (req.maxOverlap * 100))) + " %)");
        return cand;
    }
};
}

StyleResult generateFromProfile (const StyleProfile& prof, const StyleRequest& req)
{
    StyleResult res;
    const GenreProfile* genre = nullptr;
    for (const auto& g : prof.genres)
        if (g.genre == req.genre)
            genre = &g;
    if (genre == nullptr)
    {
        res.problems.push_back ("Genre „" + req.genre + "“ steht nicht im Profil");
        return res;
    }
    std::size_t bi = genre->bands.size();
    for (std::size_t i = 0; i < genre->bands.size(); ++i)
        if (genre->bands[i].band == req.band)
            bi = i;
    if (bi == genre->bands.size())
    {
        res.problems.push_back ("Band „" + req.band + "“ steht nicht im Genre " + req.genre);
        return res;
    }
    const auto& band = genre->bands[bi];
    if (req.type >= static_cast<int> (band.types.size()))
    {
        res.problems.push_back ("Riff-Art " + std::to_string (req.type + 1) + " gibt es bei " + req.band + " nicht");
        return res;
    }
    if (req.signature < 0 || req.signature > 2 || req.distance < 0 || req.distance > 1 || req.maxCopy < 1 || req.candidates < 1)
    {
        res.problems.push_back ("Einstellung außerhalb des Bereichs (Signatur-Stärke 0 bis 2, Abstand 0 bis 1)");
        return res;
    }

    Generator gen (prof, *genre, band, bi, req);
    gen.load();
    if (gen.bandRiffs.empty())
    {
        res.problems.push_back ("Im Profil von " + req.band + " gibt es keine lesbaren Riffs");
        return res;
    }
    std::vector<std::string> lines;
    lines.push_back ("Band " + req.band + " (" + req.genre + "), "
                     + (gen.typeChosen ? band.types[static_cast<std::size_t> (req.type)].name + " mit " + std::to_string (gen.typeRiffs.size()) + " Riffs"
                                       : "alle Riff-Arten, " + std::to_string (gen.bandRiffs.size()) + " Riffs"));
    lines.push_back ("Signatur-Stärke " + fmt (req.signature, 2) + ", Abstand " + fmt (req.distance, 2) + ", Seed "
                     + std::to_string (req.seed));
    gen.buildModels();
    gen.buildVocab (lines);
    gen.buildGuards();
    if (gen.units.empty())
    {
        res.problems.push_back ("Kein erlaubter Baustein: das Vokabular ist leer");
        return res;
    }

    std::vector<Candidate> valid;
    std::map<std::string, int> reasons;
    for (int i = 0; i < req.candidates; ++i)
    {
        auto c = gen.attempt (i);
        if (c.valid)
            valid.push_back (std::move (c));
        else
            ++reasons[c.why];
    }
    if (valid.empty())
    {
        res.problems.push_back ("Kein gültiges Riff aus " + std::to_string (req.candidates) + " Versuchen:");
        for (const auto& [why, n] : reasons)
            res.problems.push_back ("  " + std::to_string (n) + "× " + why);
        res.problems.push_back ("Abhilfe: Abstand erhöhen, Signatur-Stärke senken, Vokabular freischalten oder mehr Songs");
        return res;
    }
    std::stable_sort (valid.begin(), valid.end(), [] (const Candidate& a, const Candidate& b) { return a.score > b.score; });
    std::string rejected;
    for (const auto& [why, n] : reasons)
        rejected += ", " + std::to_string (n) + "× " + why;
    lines.push_back ("Kandidaten: " + std::to_string (valid.size()) + " gültig von " + std::to_string (req.candidates) + rejected);
    lines.push_back ("Was in keinem Tab steht (Klang, Mikrotiming, Drums), kann das Profil nicht wissen");

    auto finish = [&] (Candidate& c) {
        auto out = std::move (c.out);
        auto all = lines;
        all.insert (all.end(), out.explanation.begin(), out.explanation.end());
        out.explanation = std::move (all);
        return out;
    };
    res.ok = true;
    res.best = finish (valid.front());
    for (std::size_t i = 1; i < valid.size() && res.others.size() < 4; ++i)
        res.others.push_back (finish (valid[i]));
    return res;
}
}
