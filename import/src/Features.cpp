#include "riffimport/Features.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <map>
#include <set>
#include <sstream>

namespace riff::style
{
namespace
{
/** Named note values, longest first; tuplets by their kind letter (T triplet, Q quintuplet, S septuplet). */
struct Named
{
    Tick ticks;
    const char* key;
};

constexpr std::array kDurations {
    Named { kWhole, "1" },           Named { kHalf + kQuarter, "2." }, Named { kHalf, "2" },
    Named { kQuarter + kEighth, "4." }, Named { kQuarter, "4" },    Named { kHalf / 3, "4T" },
    Named { kEighth + kSixteenth, "8." }, Named { kEighth, "8" },   Named { kQuarter * 2 / 5, "8Q" },
    Named { kEighthTriplet, "8T" },  Named { kSixteenth + k32nd, "16." }, Named { kSixteenth, "16" },
    Named { kQuarter / 5, "16Q" },   Named { kSixteenthTriplet, "16T" }, Named { kQuarter / 7, "16S" },
    Named { k32nd, "32" },           Named { kQuarter / 12, "32T" },
};

std::string durationKey (Tick t)
{
    for (const auto& d : kDurations)
        if (d.ticks == t)
            return d.key;
    if (t > kWhole)
        return "lang";
    // Ties of plain values (five sixteenths, seven eighths, ...) count by their grid.
    if (t % kSixteenth == 0)
        return std::to_string (t / kSixteenth) + "x16";
    return "andere";
}

bool isTuplet (const std::string& key)
{
    return key.find_first_of ("TQS") != std::string::npos;
}

std::string bucket (double v, std::initializer_list<std::pair<double, const char*>> upper, const char* rest)
{
    for (const auto& [limit, name] : upper)
        if (v < limit)
            return name;
    return rest;
}

/** Scales every group of g to sum 1 (groups that were filled per event or per note). */
void normalise (Groups& g)
{
    for (auto& [name, d] : g)
    {
        const double t = d.total();
        if (t <= 0)
            continue;
        for (auto& [k, v] : d.counts)
            v /= t;
        for (auto& [k, songs] : d.sources)
            for (auto& [s, w] : songs)
                w /= t;
    }
}

int pitchClass (int midi)
{
    return ((midi % 12) + 12) % 12;
}

/** Chord name of a set of pitch classes measured from the bass (0 always included). */
std::string chordName (const std::set<int>& rel, int notes)
{
    if (rel.size() == 1)
        return notes > 1 ? "oktave" : "einzel";
    if (rel.size() == 2)
    {
        const int i = *std::next (rel.begin());
        switch (i)
        {
            case 7: return "power";
            case 5: return "quarte";
            case 3: case 4: return "terz";
            case 1: case 2: return "sekunde";
            case 6: return "tritonus";
            case 8: case 9: return "sexte";
            default: return "septime";
        }
    }
    static const std::map<std::set<int>, std::string> chords {
        { { 0, 4, 7 }, "dur" },          { { 0, 3, 7 }, "moll" },       { { 0, 2, 7 }, "sus2" },
        { { 0, 5, 7 }, "sus4" },         { { 0, 2, 4, 7 }, "add9" },    { { 0, 2, 3, 7 }, "madd9" },
        { { 0, 4, 7, 11 }, "maj7" },     { { 0, 3, 7, 10 }, "m7" },     { { 0, 4, 7, 10 }, "7" },
        { { 0, 2, 4, 7, 11 }, "maj9" },  { { 0, 2, 3, 7, 10 }, "m9" },  { { 0, 3, 7, 11 }, "mmaj7" },
        { { 0, 5, 10 }, "quarten" },     { { 0, 3, 5, 10 }, "quarten" }, { { 0, 3, 6 }, "vermindert" },
        { { 0, 4, 8 }, "uebermaessig" }, { { 0, 2, 7, 10 }, "7sus2" },  { { 0, 5, 7, 10 }, "7sus4" },
        { { 0, 4, 11 }, "maj7" },        { { 0, 3, 10 }, "m7" },        { { 0, 4, 10 }, "7" },
        { { 0, 7, 11 }, "maj7" },        { { 0, 7, 10 }, "m7" },        { { 0, 2, 4, 11 }, "maj9" },
        { { 0, 2, 7, 11 }, "maj9" },     { { 0, 2, 3, 10 }, "m9" },     { { 0, 2, 7, 9 }, "6add9" },
    };
    if (const auto it = chords.find (rel); it != chords.end())
        return it->second;
    // Inversions: try every pitch class as the root.
    for (const int root : rel)
    {
        std::set<int> r;
        for (const int pc : rel)
            r.insert ((pc - root + 12) % 12);
        if (const auto it = chords.find (r); it != chords.end())
            return it->second;
    }
    for (const int pc : rel)
        if (rel.count ((pc + 1) % 12) != 0)
            return "cluster";
    return "andere";
}

std::string techLetters (std::uint16_t a)
{
    static constexpr std::array<std::pair<std::uint16_t, char>, 11> letters { {
        { PalmMute, 'm' }, { Accent, '>' }, { Dead, 'x' }, { SlideIn, 's' }, { HammerOn, 'h' }, { PullOff, 'p' },
        { Bend, 'b' }, { Pinch, '*' }, { Tap, 't' }, { Harmonic, 'o' }, { LetRing, 'l' },
    } };
    std::string s;
    for (const auto& [flag, c] : letters)
        if ((a & flag) != 0)
            s += c;
    return s.empty() ? "-" : s;
}

const std::map<std::string, std::string>& groupNames()
{
    static const std::map<std::string, std::string> names {
        { "dauer", "Notenwerte" },          { "position", "Lage im Schlag" },   { "jeSchlag", "Anschläge je Schlag" },
        { "klang", "Klingen und Pausen" },  { "technik", "Techniken" },         { "anschlag", "Anschlagsrichtung" },
        { "tonklasse", "Tonstufen zum Grundton" }, { "grundton", "Grundton zur tiefsten Saite" },
        { "intervall", "Schritte im Bass" }, { "akkord", "Klänge" },            { "stimmen", "Töne je Anschlag" },
        { "register", "Lage über der tiefsten Saite" }, { "satz", "Satz" },     { "lage", "Bünde" },
        { "saitensprung", "Saitensprünge" }, { "lagenwechsel", "Lagenwechsel" }, { "spannweite", "Spannweite im Griff" },
        { "stimmung", "Stimmung" },         { "taktart", "Taktarten" },         { "taktwechsel", "Taktwechsel" },
        { "zyklus", "Zyklus" },             { "laenge", "Riff-Länge" },         { "wiederholung", "Wiederholungen" },
        { "tempo", "Tempo" },               { "textur", "Textur" },             { "dichte", "Dichte" },
    };
    return names;
}

std::string durationName (const std::string& k)
{
    static const std::map<std::string, std::string> n {
        { "1", "Ganze" }, { "2.", "punktierte Halbe" }, { "2", "Halbe" }, { "4.", "punktierte Viertel" },
        { "4", "Viertel" }, { "4T", "Vierteltriole" }, { "8.", "punktierte Achtel" }, { "8", "Achtel" },
        { "8Q", "Achtelquintole" }, { "8T", "Achteltriole" }, { "16.", "punktierte Sechzehntel" },
        { "16", "Sechzehntel" }, { "16Q", "Sechzehntelquintole" }, { "16T", "Sechzehnteltriole" },
        { "16S", "Sechzehntelseptole" }, { "32", "Zweiunddreißigstel" }, { "32T", "Zweiunddreißigsteltriole" },
        { "lang", "länger als ein Ganzes" }, { "andere", "anderer Wert" },
    };
    if (const auto it = n.find (k); it != n.end())
        return it->second;
    if (k.size() > 3 && k.ends_with ("x16"))
        return k.substr (0, k.size() - 3) + " Sechzehntel";
    return k;
}

std::string techName (const std::string& letters)
{
    static const std::map<char, std::string> n {
        { 'm', "Palm-Mute" }, { '>', "Akzent" }, { 'x', "Dead Note" }, { 's', "Slide" }, { 'h', "Hammer-on" },
        { 'p', "Pull-off" }, { 'b', "Bend" }, { '*', "Pinch Harmonic" }, { 't', "Tapping" }, { 'o', "Flageolett" },
        { 'l', "Let Ring" },
    };
    if (letters == "-")
        return "";
    std::string s;
    for (const char c : letters)
        if (const auto it = n.find (c); it != n.end())
            s += (s.empty() ? "" : " + ") + it->second;
    return s;
}

std::string stepName (const std::string& step)
{
    if (step == "x")
        return "ohne Ton";
    if (step == "0")
        return "gleicher Ton";
    return step + " Halbtöne";
}
}

const std::vector<std::string>& featureNames()
{
    static const std::vector<std::string> names {
        "Anschläge je Viertel", "Synkopen (WNBD)", "Anteil neben dem Achtelraster", "Palm-Mute-Anteil",
        "Akzent-Anteil", "Dead-Note-Anteil", "Legato-Anteil", "Akkord-Anteil", "Arpeggio-Anteil",
        "Register (Halbtöne über tiefster Saite)", "Leersaiten-Anteil", "mittlerer Bass-Schritt", "Tuplet-Anteil",
        "Pausen-Anteil", "Zykluslänge (log2 Viertel)", "gegen die Taktstriche", "mittlerer Lagenwechsel",
        "mittlere Spannweite", "Tempo (BPM)", "Effekt-Anteil (Bend, Pinch, Flageolett)",
    };
    return names;
}

std::string groupName (const std::string& group)
{
    const auto& n = groupNames();
    const auto it = n.find (group);
    return it == n.end() ? group : it->second;
}

std::string keyName (const std::string& group, const std::string& key)
{
    if (group == "dauer")
        return durationName (key);
    if (group == "technik")
        return key == "keine" ? "ohne Technik" : techName (key);
    if (group == "position")
    {
        static const std::map<std::string, std::string> n { { "schlag", "auf dem Schlag" },
            { "achtel", "auf der Achtel dazwischen" }, { "16tel", "auf Sechzehnteln neben dem Schlag" },
            { "triole", "auf Triolenpositionen" }, { "andere", "auf anderen Positionen" } };
        if (const auto it = n.find (key); it != n.end())
            return it->second;
    }
    if (group == "tonklasse")
    {
        static const std::array<const char*, 12> n { "Grundton", "kleine Sekunde", "große Sekunde", "kleine Terz",
            "große Terz", "Quarte", "Tritonus", "Quinte", "kleine Sexte", "große Sexte", "kleine Septime",
            "große Septime" };
        const int i = std::atoi (key.c_str());
        if (i >= 0 && i < 12)
            return n[static_cast<std::size_t> (i)];
    }
    if (group == "intervall")
        return key == "0" ? "Tonwiederholung im Bass" : "Bass-Schritt " + key;
    if (group == "akkord")
    {
        static const std::map<std::string, std::string> n { { "einzel", "Einzelton" }, { "oktave", "Oktave" },
            { "power", "Powerchord" }, { "quarte", "Quarte" }, { "terz", "Terz" }, { "sekunde", "Sekunde" },
            { "tritonus", "Tritonus" }, { "sexte", "Sexte" }, { "septime", "Septime" }, { "dur", "Dur" },
            { "moll", "Moll" }, { "uebermaessig", "übermäßig" }, { "vermindert", "vermindert" },
            { "quarten", "Quartenakkord" }, { "cluster", "Cluster" }, { "andere", "anderer Klang" } };
        if (const auto it = n.find (key); it != n.end())
            return it->second;
    }
    if (group == "jeSchlag")
        return key + " Anschläge je Viertel";
    if (group == "stimmen")
        return key + (key == "1" ? " Ton" : " Töne") + " je Anschlag";
    if (group == "register")
        return key + " Halbtöne über der tiefsten Saite";
    if (group == "lage")
        return key == "leer" ? "Leersaite" : "Bund " + key;
    if (group == "saitensprung")
        return key == "0" ? "gleiche Saite" : "Sprung um " + key + " Saiten";
    if (group == "lagenwechsel")
        return key == "0" ? "keine Lagenwechsel" : "Lagenwechsel um " + key + " Bünde";
    if (group == "spannweite")
        return "Griff über " + key + " Bünde";
    if (group == "zyklus")
        return key == "polymeter" ? "Zyklus gegen die Taktstriche" : "Zyklus auf den Taktstrichen";
    if (group == "laenge")
        return key + " Takte";
    if (group == "wiederholung")
        return key + "-mal gespielt";
    if (group == "tempo")
        return key + " BPM";
    if (group == "dichte")
        return key + " Anschläge je Viertel";
    if (group == "grundton")
        return key == "0" ? "Grundton auf der tiefsten Saite" : "Grundton " + key + " Halbtöne über der tiefsten Saite";
    return key;
}

std::string gestureText (const std::string& key)
{
    std::istringstream in (key);
    std::string token, out;
    while (in >> token)
    {
        // <dauer>:<schritt>:<klang>:<technik>
        std::array<std::string, 4> f;
        std::size_t a = 0;
        for (std::size_t i = 0; i < 4; ++i)
        {
            const auto b = i == 3 ? std::string::npos : token.find (':', a);
            f[i] = token.substr (a, b == std::string::npos ? std::string::npos : b - a);
            if (b == std::string::npos)
                break;
            a = b + 1;
        }
        std::string part = durationName (f[0]);
        if (f[1] != "-")
            part += ", " + stepName (f[1]);
        if (f[2] != "einzel" && ! f[2].empty())
            part += ", " + keyName ("akkord", f[2]);
        if (const auto t = techName (f[3]); ! t.empty())
            part += ", " + t;
        out += (out.empty() ? "" : " | ") + part;
    }
    return out;
}

Tick durationTicks (const std::string& key)
{
    for (const auto& d : kDurations)
        if (key == d.key)
            return d.ticks;
    if (key.size() > 3 && key.ends_with ("x16"))
    {
        const int n = std::atoi (key.c_str());
        return n > 0 ? n * kSixteenth : 0;
    }
    return 0;
}

std::string tuningKey (const Instrument& inst)
{
    const auto& o = inst.openMidi;
    if (o.empty())
        return "unbekannt";
    static const std::array<const char*, 12> names { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    const std::string low = std::string (names[static_cast<std::size_t> (pitchClass (o[0]))]) + std::to_string (o[0] / 12 - 1);
    // Standard-like: fourths with one third; drop: the lowest step is a fifth.
    bool standard = true;
    int thirds = 0;
    for (std::size_t i = 2; i < o.size(); ++i)
    {
        const int step = o[i] - o[i - 1];
        thirds += step == 4 ? 1 : 0;
        if (step != 5 && step != 4)
            standard = false;
    }
    const int first = o.size() > 1 ? o[1] - o[0] : 5;
    std::string kind = "eigene Stimmung";
    if (standard && thirds <= 1)
        kind = first == 5 ? "Standard" : first == 7 ? "Drop" : "eigene Stimmung";
    return std::to_string (o.size()) + " Saiten, " + kind + ", " + low;
}

RiffFeatures measureRiff (const Riff& cycle, bool barAligned, int plays, int song)
{
    RiffFeatures f;
    auto& g = f.groups;
    const Tick L = cycle.length();
    std::vector<const Event*> ev;
    for (const auto& e : cycle.events)
        if (e.onset >= 0 && e.onset < L)
            ev.push_back (&e);
    std::sort (ev.begin(), ev.end(), [] (const Event* a, const Event* b) { return a->onset < b->onset; });
    const int lowOpen = cycle.instrument.openMidi.empty() ? 40 : cycle.instrument.openMidi.front();
    const auto n = ev.size();
    f.vector.assign (featureNames().size(), 0.0);
    if (n == 0 || L <= 0)
    {
        f.unknown.push_back ("anschlag");
        return f;
    }

    auto add = [&] (const char* group, const std::string& key, double w = 1.0) { g[group].add (key, w, song); };
    auto ioiOf = [&] (std::size_t i) { return i + 1 < n ? ev[i + 1]->onset - ev[i]->onset : L - ev[i]->onset + ev[0]->onset; };
    auto barOf = [&] (Tick t) -> const Bar& {
        std::size_t b = 0;
        while (b + 1 < cycle.bars.size() && cycle.bars[b + 1].start <= t)
            ++b;
        return cycle.bars[b];
    };
    auto pitched = [] (const Event& e) { return ! e.notes.empty() && (e.artic & Dead) == 0; };
    auto bassOf = [] (const Event& e) {
        int m = e.notes.front().midi;
        for (const auto& nt : e.notes)
            m = std::min (m, nt.midi);
        return m;
    };

    // Tonic: duration-weighted pitch classes, the bass counting double; the lowest open string breaks ties.
    std::array<double, 12> pcWeight {};
    for (std::size_t i = 0; i < n; ++i)
    {
        if (! pitched (*ev[i]))
            continue;
        const double w = static_cast<double> (std::min (ev[i]->duration, ioiOf (i))) / kQuarter;
        const int bass = bassOf (*ev[i]);
        for (const auto& nt : ev[i]->notes)
            pcWeight[static_cast<std::size_t> (pitchClass (nt.midi))] += nt.midi == bass ? 2 * w : w;
    }
    pcWeight[static_cast<std::size_t> (pitchClass (lowOpen))] *= 1.1;
    f.tonic = static_cast<int> (std::max_element (pcWeight.begin(), pcWeight.end()) - pcWeight.begin());

    int offGrid = 0, tuplets = 0, pm = 0, accents = 0, dead = 0, legato = 0, chords = 0, arps = 0, effects = 0;
    int pitchedCount = 0, singleCount = 0, strokes = 0;
    double wnbd = 0, sounding = 0, bassSteps = 0, shifts = 0, spans = 0;
    int bassStepCount = 0, shiftCount = 0, spanCount = 0;
    std::vector<int> regs;
    std::map<int, int> bassCount;
    int openNotes = 0, notesTotal = 0;
    const Event* prevPitched = nullptr;
    // The previous pitched stroke before the first one, for the wrap-around of the cycle.
    for (std::size_t i = n; i-- > 0;)
        if (pitched (*ev[i]))
        {
            prevPitched = ev[i];
            break;
        }

    for (std::size_t i = 0; i < n; ++i)
    {
        const Event& e = *ev[i];
        const Tick ioi = ioiOf (i);
        const auto dk = durationKey (ioi);
        add ("dauer", dk);
        tuplets += isTuplet (dk) ? 1 : 0;

        // Position in the beat (quarter) from the start of the bar.
        const Tick r = (e.onset - barOf (e.onset).start) % kQuarter;
        std::string pos = "andere";
        if (r == 0)
            pos = "schlag";
        else if (r == kEighth)
            pos = "achtel";
        else if (r % kSixteenth == 0)
            pos = "16tel";
        else if (r % kSixteenthTriplet == 0)
            pos = "triole";
        add ("position", pos);
        offGrid += (pos == "schlag" || pos == "achtel") ? 0 : 1;

        // Weighted note-to-beat distance (Gomez et al. 2005), beats measured in quarters.
        if (r != 0)
        {
            const double d = static_cast<double> (std::min (r, kQuarter - r)) / kQuarter;
            const bool crosses = r + ioi > kQuarter;
            wnbd += (crosses ? 2.0 : 1.0) / std::max (d, 1.0 / 12);
        }

        const Tick sound = std::min (e.duration, ioi);
        sounding += sound;
        add ("klang", "klingt", static_cast<double> (sound));
        if (ioi > sound)
            add ("klang", "still", static_cast<double> (ioi - sound));

        // Techniques, one count per stroke spread over its marks.
        const auto letters = techLetters (e.artic);
        if (letters == "-")
            add ("technik", "keine");
        else
            for (const char c : letters)
                add ("technik", std::string (1, c), 1.0 / static_cast<double> (letters.size()));
        pm += (e.artic & PalmMute) != 0 ? 1 : 0;
        accents += (e.artic & Accent) != 0 ? 1 : 0;
        dead += (e.artic & Dead) != 0 ? 1 : 0;
        legato += (e.artic & (HammerOn | PullOff | SlideIn | Tap)) != 0 ? 1 : 0;
        effects += (e.artic & (Bend | Pinch | Harmonic)) != 0 ? 1 : 0;

        if (e.stroke != Stroke::None)
            ++strokes;
        add ("anschlag", e.stroke == Stroke::Down ? "ab" : e.stroke == Stroke::Up ? "auf" : "ohne");

        std::string chord = "x", step = "x";
        if (pitched (e))
        {
            ++pitchedCount;
            const int bass = bassOf (e);
            ++bassCount[bass];
            std::set<int> rel;
            for (const auto& nt : e.notes)
            {
                rel.insert ((pitchClass (nt.midi) - pitchClass (bass) + 12) % 12);
                add ("tonklasse", std::to_string ((pitchClass (nt.midi) - f.tonic + 12) % 12));
                const int above = nt.midi - lowOpen;
                regs.push_back (above);
                add ("register", bucket (above, { { 5, "0-4" }, { 12, "5-11" }, { 19, "12-18" }, { 25, "19-24" } }, "25+"));
                if (nt.fret >= 0)
                {
                    ++notesTotal;
                    openNotes += nt.fret == 0 ? 1 : 0;
                    add ("lage", nt.fret == 0 ? "leer" : bucket (nt.fret, { { 5, "1-4" }, { 10, "5-9" }, { 15, "10-14" } }, "15+"));
                }
            }
            chord = chordName (rel, static_cast<int> (e.notes.size()));
            add ("akkord", chord);
            add ("stimmen", e.notes.size() >= 4 ? "4+" : std::to_string (e.notes.size()));
            if (rel.size() >= 2)
                ++chords;

            if (prevPitched != nullptr)
            {
                const int s = bass - bassOf (*prevPitched);
                bassSteps += std::abs (s);
                ++bassStepCount;
                step = s > 12 ? ">+12" : s < -12 ? "<-12" : (s > 0 ? "+" : "") + std::to_string (s);
                add ("intervall", step);
            }

            // Texture of the line: a single note while the previous one still rings is an arpeggio.
            std::string satz = "akkord";
            if (e.notes.size() == 1)
            {
                ++singleCount;
                satz = "einzel";
                if (prevPitched != nullptr && prevPitched->notes.size() == 1 && prevPitched != &e)
                {
                    const bool rings = (prevPitched->artic & LetRing) != 0
                                       || (prevPitched->onset < e.onset && prevPitched->onset + prevPitched->duration > e.onset);
                    if (rings && prevPitched->notes.front().string != e.notes.front().string)
                    {
                        satz = "arpeggio";
                        ++arps;
                    }
                }
                if (prevPitched != nullptr && prevPitched->notes.size() == 1 && prevPitched->notes.front().string >= 0
                    && e.notes.front().string >= 0)
                {
                    const int jump = std::abs (e.notes.front().string - prevPitched->notes.front().string);
                    add ("saitensprung", jump >= 3 ? "3+" : std::to_string (jump));
                }
            }
            add ("satz", satz);

            // Fretting hand: lowest fretted fret against the previous stroke, span of the grip.
            int lo = 99, hi = -1;
            for (const auto& nt : e.notes)
                if (nt.fret > 0)
                {
                    lo = std::min (lo, nt.fret);
                    hi = std::max (hi, nt.fret);
                }
            if (hi >= 0 && e.notes.size() >= 2)
            {
                const int span = hi - lo;
                spans += span;
                ++spanCount;
                add ("spannweite", bucket (span, { { 1, "0" }, { 3, "1-2" }, { 5, "3-4" } }, "5+"));
            }
            if (hi >= 0 && prevPitched != nullptr)
            {
                int plo = 99;
                for (const auto& nt : prevPitched->notes)
                    if (nt.fret > 0)
                        plo = std::min (plo, nt.fret);
                if (plo < 99)
                {
                    const int sh = std::abs (lo - plo);
                    shifts += sh;
                    ++shiftCount;
                    add ("lagenwechsel", bucket (sh, { { 1, "0" }, { 3, "1-2" }, { 5, "3-4" } }, "5+"));
                }
            }
            prevPitched = &e;
        }
        f.tokens.push_back (dk + ":" + step + ":" + (chord == "x" ? std::string ("x") : chord) + ":" + letters);
    }

    // Strokes per quarter, counted per beat of the cycle.
    const Tick beats = std::max<Tick> (1, (L + kQuarter - 1) / kQuarter);
    {
        std::vector<int> per (static_cast<std::size_t> (beats), 0);
        for (const auto* e : ev)
            ++per[static_cast<std::size_t> (e->onset / kQuarter)];
        for (const int c : per)
            add ("jeSchlag", c >= 7 ? "7+" : std::to_string (c));
    }

    // Once per riff.
    add ("grundton", std::to_string ((f.tonic - pitchClass (lowOpen) + 12) % 12));
    add ("stimmung", tuningKey (cycle.instrument));
    std::set<std::string> sigs;
    for (std::size_t b = 0; b < cycle.bars.size(); ++b)
    {
        const auto& bar = cycle.bars[b];
        const Tick end = b + 1 < cycle.bars.size() ? cycle.bars[b + 1].start : L;
        const auto key = std::to_string (bar.sig.num) + "/" + std::to_string (bar.sig.den);
        sigs.insert (key);
        add ("taktart", key, static_cast<double> (end - bar.start) / static_cast<double> (L));
    }
    add ("taktwechsel", sigs.size() > 1 ? "wechselnd" : "gleich");
    add ("zyklus", barAligned ? "taktgleich" : "polymeter");
    add ("laenge", bucket (static_cast<double> (cycle.bars.size()), { { 2, "1" }, { 3, "2" }, { 5, "3-4" } }, "5-8"));
    add ("wiederholung", bucket (plays, { { 3, "2" }, { 5, "3-4" }, { 9, "5-8" } }, "9+"));
    add ("tempo", bucket (cycle.bpm, { { 90, "unter 90" }, { 120, "90-119" }, { 150, "120-149" }, { 180, "150-179" }, { 210, "180-209" } }, "210+"));
    const double density = static_cast<double> (n) / (static_cast<double> (L) / kQuarter);
    add ("dichte", bucket (density, { { 1, "unter 1" }, { 2, "1-2" }, { 3, "2-3" }, { 4, "3-4" } }, "4+"));

    std::sort (regs.begin(), regs.end());
    const double reg = regs.empty() ? 0.0 : regs[regs.size() / 2];
    const double dn = static_cast<double> (n);
    const double pn = std::max (1, pitchedCount);
    const double pmShare = pm / dn, deadShare = dead / dn, chordShare = chords / pn, arpShare = arps / pn;

    // Texture of the whole riff.
    int topBass = 0;
    for (const auto& [m, c] : bassCount)
        topBass = std::max (topBass, c);
    std::string texture = "gemischt";
    if (pmShare + deadShare >= 0.4 && reg < 12)
        texture = "perkussiv";
    else if (arpShare >= 0.35)
        texture = "arpeggio";
    else if (chordShare >= 0.5)
        texture = "akkordisch";
    else if (pitchedCount > 0 && topBass >= 0.5 * pitchedCount && bassCount.size() >= 3)
        texture = "pedal";
    else if (pitchedCount > 0 && singleCount >= 0.9 * pitchedCount && reg >= 19)
        texture = "linie";
    add ("textur", texture);

    if (strokes == 0)
    {
        g.erase ("anschlag");
        f.unknown.push_back ("anschlag");
    }
    if (pitchedCount == 0)
        f.unknown.push_back ("tonklasse");

    auto& v = f.vector;
    v[0] = density;
    v[1] = wnbd / dn;
    v[2] = offGrid / dn;
    v[3] = pmShare;
    v[4] = accents / dn;
    v[5] = deadShare;
    v[6] = legato / dn;
    v[7] = chordShare;
    v[8] = arpShare;
    v[9] = reg;
    v[10] = notesTotal > 0 ? static_cast<double> (openNotes) / notesTotal : 0.0;
    v[11] = bassStepCount > 0 ? bassSteps / bassStepCount : 0.0;
    v[12] = tuplets / dn;
    v[13] = 1.0 - sounding / static_cast<double> (L);
    v[14] = std::log2 (static_cast<double> (L) / kQuarter);
    v[15] = barAligned ? 0.0 : 1.0;
    v[16] = shiftCount > 0 ? shifts / shiftCount : 0.0;
    v[17] = spanCount > 0 ? spans / spanCount : 0.0;
    v[18] = cycle.bpm;
    v[19] = effects / dn;

    normalise (g);
    return f;
}
}
