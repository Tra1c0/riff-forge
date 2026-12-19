#include "state/ExplainText.h"

#include <cctype>
#include <cmath>
#include <functional>
#include <map>

#include "riffcore/Json.h"
#include "riffcore/Ops.h"
#include "state/ParamTable.h"

namespace riffapp
{
namespace
{
using Entry = riff::ExplainEntry;
using Fn = std::function<juce::String (const Entry&)>;

juce::String de (const char* utf8) { return juce::String (juce::CharPointer_UTF8 (utf8)); }

juce::String arg (const Entry& e, const char* name)
{
    const auto it = e.args.find (name);
    return it == e.args.end() ? juce::String ("?") : juce::String (juce::CharPointer_UTF8 (it->second.c_str()));
}

/** Ticks as quarter notes with a decimal comma, e.g. 10080 -> "1,5". */
juce::String quarters (const juce::String& ticks)
{
    const double q = ticks.getDoubleValue() / riff::kPpq;
    auto text = juce::String (q, 2);
    while (text.contains (".") && (text.endsWithChar ('0') || text.endsWithChar ('.')))
        text = text.dropLastCharacters (1);
    return text.replaceCharacter ('.', ',');
}

/** Ticks as a note value: "Achtel", "Sechzehntel", or "n Viertel" for anything else. */
juce::String noteValue (const juce::String& ticks)
{
    static const std::pair<int, const char*> known[] = { { riff::kHalf, "Halbe" }, { riff::kQuarter, "Viertel" }, { riff::kEighth, "Achtel" },
                                                         { riff::kEighthTriplet, "Achteltriole" }, { riff::kSixteenth, "Sechzehntel" },
                                                         { riff::kSixteenthTriplet, "Sechzehnteltriole" }, { riff::k32nd, "Zweiunddreißigstel" } };
    for (const auto& [t, name] : known)
        if (ticks.getIntValue() == t)
            return de (name);
    return quarters (ticks) + de (" Viertel");
}

/** Semitones above the root as interval names: "8,3" -> "kleine Sexte, kleine Terz". */
juce::String intervals (const juce::String& list)
{
    static const char* names[] = { "Grundton", "kleine Sekunde", "große Sekunde", "kleine Terz", "große Terz", "Quarte",
                                   "Tritonus", "Quinte", "kleine Sexte", "große Sexte", "kleine Septime", "große Septime" };
    juce::StringArray out;
    for (const auto& item : juce::StringArray::fromTokens (list, ",", ""))
    {
        if (! item.trim().containsOnly ("-0123456789") || item.trim().isEmpty())
        {
            out.add (item.trim()); // unexpected value: show it as it is
            continue;
        }
        const int semis = item.trim().getIntValue();
        const int octave = semis >= 0 ? semis / 12 : -((11 - semis) / 12);
        auto text = de (names[semis - octave * 12]);
        if (octave > 0)
            text << " + " << octave << (octave == 1 ? " Oktave" : " Oktaven");
        else if (octave < 0)
            text << de (" − ") << -octave << (octave == -1 ? " Oktave" : " Oktaven");
        out.add (text);
    }
    return out.joinIntoString (", ");
}

juce::String position (const Entry& e, const char* name = "tick")
{
    const auto it = e.args.find (name);
    if (it == e.args.end())
        return {};
    return de ("bei Viertel ") + quarters (juce::String (it->second)) + de (" (ab Riffbeginn gezählt, 0 = Anfang)");
}

}
namespace
{
juce::String enumDe (const juce::String& raw) { return enumNameDe (raw.toStdString()); }
juce::String opDe (const juce::String& raw) { return operatorNameDe (raw.toStdString()); }
juce::String cellDe (const juce::String& raw);

juce::String quote (const juce::String& s) { return de ("„") + s + de ("“"); }

juce::String scopeText (const Entry& e)
{
    const auto it = e.args.find ("slot");
    if (it == e.args.end() || it->second == "-1")
        return de ("das ganze Riff");
    return de ("Formteil ") + juce::String (it->second.empty() ? 0 : std::stoi (it->second) + 1);
}

juce::String plural (const juce::String& n, const char* one, const char* many)
{
    return n + " " + de (n == "1" ? one : many);
}

std::map<std::string, Fn> buildSentences()
{
    std::map<std::string, Fn> m;
    const auto put = [&m] (const char* id, Fn f) { m[id] = std::move (f); };
    const auto fixed = [&put] (const char* id, const char* text)
    {
        const auto t = de (text);
        put (id, [t] (const Entry&) { return t; });
    };

    // Form
    put ("form.schema", [] (const Entry& e) { return de ("Formschema ") + quote (enumDe (arg (e, "schema"))) + de (" gewählt."); });
    put ("form.fallback", [] (const Entry& e)
         { return de ("Das Schema ") + quote (enumDe (arg (e, "from"))) + de (" passt nicht zur Taktzahl; stattdessen ")
                  + quote (enumDe (arg (e, "to"))) + de (" genommen."); });
    fixed ("form.polymeterLoop", "Polymeter: Der Zyklus läuft als Schleife über die Takte.");
    fixed ("form.ending.lengthen", "Schluss: Die letzte Note wurde verlängert.");

    // Rhythm
    put ("rhythm.cell", [] (const Entry& e) { return de ("Rhythmuszelle ") + quote (cellDe (arg (e, "cell"))) + de (" gewählt."); });
    put ("rhythm.fill", [] (const Entry& e)
         { return e.args.count ("tied") != 0
                      ? de ("Der Rest des Takts (") + quarters (arg (e, "ticks")) + de (" Viertel) war zu kurz für einen Anschlag; die letzte Note klingt hinein.")
                  : e.args.count ("rest") != 0
                      ? de ("Der Rest des Takts (") + quarters (arg (e, "ticks")) + de (" Viertel) war zu kurz für einen Anschlag und bleibt Pause.")
                      : de ("Der Rest des Takts wurde mit einer langen Note (") + quarters (arg (e, "ticks")) + de (" Viertel) gefüllt."); });
    put ("rhythm.cycleRounded", [] (const Entry& e)
         { return de ("Die Zellen füllen den Zyklus nicht genau; seine Länge wurde von ") + quarters (arg (e, "from")) + de (" auf ")
                  + quarters (arg (e, "to")) + de (" Viertel gerundet."); });
    fixed ("rhythm.rest", "Eine Pause wurde gesetzt.");
    put ("rhythm.euclid", [] (const Entry& e)
         { return de ("Euklidischer Rhythmus E(") + arg (e, "k") + "," + arg (e, "n") + de (") gewählt, um ") + arg (e, "rotation")
                  + de (" Schritte gedreht."); });
    fixed ("rhythm.euclid.tooFast", "Der euklidische Rhythmus wäre für das Tempo zu schnell; stattdessen wurden Rhythmuszellen genommen.");
    put ("rhythm.gridAdjusted", [] (const Entry& e)
         { return de ("Das Raster passte nicht zu den Taktarten; statt ") + noteValue (arg (e, "from")) + de (" wird ") + noteValue (arg (e, "to")) + de (" genutzt."); });
    put ("rhythm.downpickLimit", [] (const Entry& e)
         { return de ("Nur Abschlag: Der kürzeste Abstand zwischen Anschlägen wurde auf ") + noteValue (arg (e, "minIoi")) + de (" begrenzt."); });
    put ("rhythm.minIoi.drop", [] (const Entry& e)
         { return de ("Ein Anschlag ") + position (e) + de (" entfiel, weil er zu dicht auf den vorigen folgte."); });
    put ("rhythm.op", [] (const Entry& e)
         { return de ("Rhythmus-Operator ") + quote (opDe (arg (e, "op"))) + de (" (Wert ") + arg (e, "a") + de (") angewendet."); });
    fixed ("rhythm.op.none", "Kein Rhythmus-Operator ließ sich anwenden.");
    put ("rhythm.accents", [] (const Entry& e)
         { const auto n = arg (e, "added");
           return n == "0" ? de ("Es wurden keine Akzente gesetzt.") : plural (n, "Akzent", "Akzente") + de (" gesetzt."); });
    put ("rhythm.thin", [] (const Entry& e) { return de ("Ein Anschlag ") + position (e) + de (" wurde entfernt, um die Dichte zu senken."); });
    put ("rhythm.fill.split", [] (const Entry& e) { return de ("Eine lange Note wurde ") + position (e) + de (" geteilt, um die Dichte zu erhöhen."); });
    put ("rhythm.sioros.sync", [] (const Entry& e) { return de ("Ein Anschlag wurde ") + position (e, "tick") + de (" verschoben: mehr Synkope."); });
    put ("rhythm.sioros.desync", [] (const Entry& e) { return de ("Ein Anschlag wurde ") + position (e, "tick") + de (" verschoben: weniger Synkope."); });
    put ("rhythm.steer.partial", [] (const Entry& e) { return de ("Das Synkopenziel wurde nur teilweise erreicht (Synkopenwert ") + arg (e, "lhl") + de (")."); });
    put ("polymeter.cycle", [] (const Entry& e)
         { return de ("Polymeter: Ein Zyklus von ") + arg (e, "steps") + de (" Schritten läuft gegen den Takt (") + arg (e, "copies")
                  + de (" volle Durchläufe, Rest ") + arg (e, "remainder") + de ("; Naht ") + quote (enumDe (arg (e, "seam"))) + de (")."); });

    // Riff type
    put ("type.chosen", [] (const Entry& e)
         { return de ("Riff-Typ ") + quote (enumDe (arg (e, "type"))) + de (" bei Time Feel ") + quote (enumDe (arg (e, "feel"))) + de (" gewählt."); });
    fixed ("type.breakdownGenerator", "Breakdown: Das Riff entsteht aus Pausen und langen Noten.");
    fixed ("type.noWeightsForFeel", "Für dieses Time Feel gibt das Preset keine Gewichte; die Gewichte aller Time Feels wurden zusammengezählt.");
    put ("type.breakdown.rest", [] (const Entry& e) { return de ("Der Breakdown brauchte eine Pause; ein Anschlag ") + position (e) + de (" wurde zur Pause."); });
    put ("type.tremolo.slowed", [] (const Entry& e) { return de ("Das Tremolo war für das Tempo zu schnell und läuft in Schritten von ") + noteValue (arg (e, "step")) + de ("."); });

    // Pitch
    put ("pitch.cell", [] (const Entry& e) { return de ("Tonmotiv gebildet: ") + intervals (arg (e, "degrees")) + de (" (über dem Grundton)."); });
    fixed ("pitch.noCandidates", "Keine passenden Töne gefunden; der Grundton wurde genommen.");
    put ("pitch.op", [] (const Entry& e)
         { return de ("Ton-Operator ") + quote (opDe (arg (e, "op"))) + de (" (Wert ") + arg (e, "a") + de (") angewendet."); });
    put ("pitch.roles", [] (const Entry& e)
         {
             const auto pedal = arg (e, "pedal"), breaks = arg (e, "breaks");
             const auto type = de (" (Riff-Typ ") + quote (enumDe (arg (e, "type"))) + de (").");
             if (pedal == "0" && breaks == "0")
                 return de ("Weder Pedaltöne noch Break-Noten nötig") + type;
             if (breaks == "0")
                 return plural (pedal, "Pedalton", "Pedaltöne") + de (" verteilt") + type;
             if (pedal == "0")
                 return plural (breaks, "Break-Note", "Break-Noten") + de (" verteilt") + type;
             return plural (pedal, "Pedalton", "Pedaltöne") + de (" und ") + plural (breaks, "Break-Note", "Break-Noten") + de (" verteilt") + type;
         });
    fixed ("pitch.callResponse", "Call and Response: Die Phrase antwortet und endet auf dem Grundton.");
    fixed ("pitch.pedal.openString", "Der Pedalton wird auf der leeren Saite gespielt.");

    // Fretboard
    fixed ("fretboard.solved", "Griffe gesucht: möglichst wenig Lagenwechsel und kurze Wege.");
    fixed ("fretboard.openForced", "Für eine Note blieb nur die leere Saite, obwohl leere Saiten ausgeschaltet sind.");
    fixed ("fretboard.octaveFold", "Ein Ton lag außerhalb des Instruments und wurde um eine Oktave verschoben.");
    fixed ("fretboard.chordReduced", "Ein Akkord war nicht greifbar; der höchste Ton wurde weggelassen.");
    fixed ("pipeline.playabilityDefect", "Programmfehler: Ein Griff verletzt die Spielbarkeit. Bitte melden.");

    // Drums
    put ("drums.pattern", [] (const Entry& e)
         { return de ("Drum-Guide zum Time Feel ") + quote (enumDe (arg (e, "feel")))
                  + (arg (e, "kickUnison") == "true" ? de (" gebaut; die Bassdrum spielt im Einklang mit der Gitarre.") : de (" gebaut.")); });

    // Regeneration
    put ("regen.pitchForLockedRhythm", [] (const Entry& e) { return de ("Neue Töne (Seed ") + arg (e, "seed") + de (") auf den gesperrten Rhythmus gelegt."); });
    put ("regen.rhythmForLockedPitch", [] (const Entry& e)
         { return de ("Neuer Rhythmus für die gesperrten Töne: Von ") + arg (e, "candidates") + de (" Kandidaten wurde Nr. ") + arg (e, "chosen")
                  + de (" gewählt (Passung ") + arg (e, "score") + de (")."); });
    put ("regen.bar", [] (const Entry& e)
         { return de ("Takt ") + arg (e, "bar") + de (" neu erzeugt (Rhythmus: ") + (arg (e, "rhythm") == "true" ? de ("ja") : de ("nein"))
                  + de (", Töne: ") + (arg (e, "pitch") == "true" ? de ("ja") : de ("nein")) + de (")."); });

    // Technique
    fixed ("technique.slide", "Ein Slide in den Ton wurde eingefügt.");
    fixed ("technique.bend", "Ein Ton wird gezogen (Bend).");
    fixed ("technique.pinch", "Eine Pinch-Harmonic wurde gesetzt.");
    fixed ("technique.dead", "Ein Ton wird nur gedämpft angedeutet (Dead Note).");
    fixed ("technique.tap", "Ein Ton wird mit der Greifhand angeschlagen (Tapping).");

    // Variation operators and hand edits
    for (int i = 0; i <= static_cast<int> (riff::OpId::PiFragment); ++i)
    {
        const auto name = riff::opName (static_cast<riff::OpId> (i));
        put (("variation." + name).c_str(), [name] (const Entry& e)
             { return de ("Variation ") + quote (opDe (juce::String (name))) + de (" (Wert ") + arg (e, "a") + de (") auf ") + scopeText (e) + de (" angewendet."); });
    }
    const auto event = [] (const Entry& e) { return juce::String (arg (e, "event").getIntValue() + 1); };
    put ("edit.TogglePalmMute", [event] (const Entry& e) { return de ("Von Hand: Palm-Mute an Ereignis ") + event (e) + de (" umgeschaltet."); });
    put ("edit.ToggleAccent", [event] (const Entry& e) { return de ("Von Hand: Akzent an Ereignis ") + event (e) + de (" umgeschaltet."); });
    put ("edit.MakeRest", [event] (const Entry& e) { return de ("Von Hand: Ereignis ") + event (e) + de (" wurde zur Pause."); });
    put ("edit.Transpose", [event] (const Entry& e)
         { return de ("Von Hand: Ereignis ") + event (e) + de (" um ") + arg (e, "value") + de (" Halbtöne verschoben."); });
    return m;
}

const std::map<std::string, Fn>& sentences()
{
    static const auto m = buildSentences();
    return m;
}

juce::String cellDe (const juce::String& raw) { return cellNameDe (raw.toStdString()); }

juce::String sourceText (const std::string& key, const riff::SourceRegistry& reg)
{
    const auto name = sourceName (key);
    if (name != juce::String (key) || reg.entries.find (key) == reg.entries.end())
        return name;
    return juce::String (juce::CharPointer_UTF8 (reg.entries.at (key).citation.c_str())).upToFirstOccurrenceOf (", http", false, false);
}
}

juce::String explainText (const Entry& e, const riff::SourceRegistry& reg)
{
    juce::String body;
    const auto it = sentences().find (e.ruleId);
    if (it != sentences().end())
        body = it->second (e);
    else
    {
        body = juce::String (juce::CharPointer_UTF8 (e.ruleId.c_str()));
        for (const auto& [k, v] : e.args)
            body << " " << juce::String (juce::CharPointer_UTF8 (k.c_str())) << "=" << juce::String (juce::CharPointer_UTF8 (v.c_str()));
        body << ".";
    }
    if (body.endsWithChar ('.'))
        body = body.dropLastCharacters (1);
    return body + de (" (Quelle: ") + sourceText (e.source, reg) + ").";
}

juce::String enumNameDe (const std::string& raw)
{
    auto name = raw;
    if (! name.empty())
        name[0] = static_cast<char> (std::toupper (static_cast<unsigned char> (name[0])));
    for (const auto& d : paramTable())
        if (d.kind == ParamKind::Choice)
            for (std::size_t i = 0; i < d.values.size(); ++i)
                if (d.values[i].is_string() && d.values[i].get<std::string>() == name)
                    return d.choices[static_cast<int> (i)];
    return juce::String (juce::CharPointer_UTF8 (raw.c_str()));
}

namespace
{
using NameTable = std::map<std::string, const char*>;

/** Names after what the cell holds: 8 = eighth, 16 = sixteenth, d = dotted, t = triplet, r = rest. In the djent
    cells the counting words are sixteenths: 3 = dotted eighth, 2 = eighth, 5 = dotted eighth plus eighth. */
const NameTable& cellNames()
{
    static const NameTable names {
        { "gallop", "Galopp (Achtel, zwei Sechzehntel)" }, { "revgallop", "Umgekehrter Galopp (zwei Sechzehntel, Achtel)" },
        { "eighths", "Zwei Achtel" }, { "sixteenths", "Vier Sechzehntel" }, { "quarter", "Viertelnote" },
        { "push", "3-3-2-Gruppe (zwei punktierte Achtel, Achtel)" },
        { "chug", "Zwei Achtel" }, { "chug-gap", "Drei Achtel mit Achtelpause" }, { "stab", "Zwei Sechzehntel, Achtelpause" },
        { "hold", "Viertel, Viertelpause" }, { "three-three-two", "3-3-2-Gruppe (zwei punktierte Achtel, Achtel)" },
        { "drag", "Achteltriole" }, { "long", "Halbe Note" },
        { "three", "Dreiergruppe (punktierte Achtel)" }, { "two", "Zweiergruppe (Achtel)" },
        { "two-split", "Zweiergruppe, geteilt (zwei Sechzehntel)" }, { "three-split", "Dreiergruppe, geteilt (Achtel, Sechzehntel)" },
        { "three-rest", "Dreiergruppe mit Pause (Sechzehntel, Achtelpause)" },
        { "five", "Fünfergruppe (punktierte Achtel, Achtel)" } };
    return names;
}

const NameTable& operatorNames()
{
    static const NameTable names {
        { "rotate", "Drehen" }, { "displace", "Verschieben" }, { "augment", "Dehnen" }, { "diminish", "Stauchen" },
        { "fragment", "Fragment" }, { "sioros-sync", "Synkope hinzufügen" }, { "sioros-desync", "Synkope entfernen" },
        { "sequence", "Sequenz" }, { "invert", "Umkehrung" }, { "retrograde", "Krebs" },
        { "pitch-augment", "Töne dehnen" }, { "pitch-fragment", "Tonfragment" } };
    return names;
}

juce::String lookup (const NameTable& t, const std::string& id)
{
    const auto it = t.find (id);
    return it == t.end() ? juce::String (juce::CharPointer_UTF8 (id.c_str())) : de (it->second);
}
}

bool cellNameKnown (const std::string& id) { return cellNames().count (id) != 0; }
juce::String cellNameDe (const std::string& id) { return lookup (cellNames(), id); }
bool operatorNameKnown (const std::string& id) { return operatorNames().count (id) != 0; }
juce::String operatorNameDe (const std::string& id) { return lookup (operatorNames(), id); }

const std::vector<std::string>& knownRuleIds()
{
    static const auto ids = [] { std::vector<std::string> v; for (const auto& [k, f] : sentences()) v.push_back (k); return v; }();
    return ids;
}
}
