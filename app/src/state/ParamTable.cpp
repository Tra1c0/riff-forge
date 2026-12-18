#include "state/ParamTable.h"

#include <map>

#include "riffcore/Ops.h"
#include "riffcore/Scales.h"

namespace riffapp
{
namespace
{
juce::String de (const char* utf8) { return juce::String (juce::CharPointer_UTF8 (utf8)); }

ParamDesc num (const char* path, const char* label, const char* group, int lo, int hi, const char* unit, const char* help)
{
    ParamDesc d;
    d.path = path;
    d.label = de (label);
    d.group = de (group);
    d.kind = ParamKind::Int;
    d.min = lo;
    d.max = hi;
    d.unit = de (unit);
    d.help = de (help);
    return d;
}

/** Share of events etc.; the file holds permille, the screen shows percent. */
/** The value that means "decided by the rule" instead of a number; the UI offers it as a switch. */
ParamDesc withAuto (ParamDesc d, int value = -1)
{
    d.autoValue = value;
    return d;
}

ParamDesc inTicks (ParamDesc d, TickDisplay how)
{
    d.ticks = how;
    d.unit = de (how == TickDisplay::Quarters ? "Viertel" : "ms");
    return d;
}

ParamDesc pct (const char* path, const char* label, const char* group, int lo, const char* help)
{
    return num (path, label, group, lo, 1000, "%", help);
}

ParamDesc other (const char* path, const char* label, const char* group, ParamKind kind, const char* help)
{
    ParamDesc d;
    d.path = path;
    d.label = de (label);
    d.group = de (group);
    d.kind = kind;
    d.help = de (help);
    return d;
}

/** names[i] belongs to the enumerator with the value i. */
template <class E>
ParamDesc choice (const char* path, const char* label, const char* group, std::initializer_list<const char*> names, const char* help)
{
    auto d = other (path, label, group, ParamKind::Choice, help);
    int i = 0;
    for (const auto* n : names)
    {
        d.choices.add (de (n));
        d.values.push_back (riff::enumName (static_cast<E> (i++)));
    }
    return d;
}

ParamDesc numericChoice (const char* path, const char* label, const char* group,
                         std::initializer_list<std::pair<int, const char*>> items, const char* help)
{
    auto d = other (path, label, group, ParamKind::Choice, help);
    for (const auto& [v, n] : items)
    {
        d.choices.add (de (n));
        d.values.push_back (v);
    }
    return d;
}

ParamDesc opList (const char* path, const char* label, const char* group, bool rhythm, const char* help)
{
    static const char* names[] = { "Drehen", "Verschieben", "Dehnen", "Stauchen", "Fragment", "Synkope hinzufügen",
                                   "Synkope entfernen", "Sequenz", "Umkehrung", "Krebs", "Töne dehnen", "Tonfragment" };
    auto d = other (path, label, group, ParamKind::OpList, help);
    for (int i = 0; i <= static_cast<int> (riff::OpId::PiFragment); ++i)
    {
        const auto id = static_cast<riff::OpId> (i);
        if (riff::isRhythmOp (id) == rhythm)
        {
            d.choices.add (de (names[i]));
            d.values.push_back (riff::enumName (id));
        }
    }
    return d;
}

std::vector<ParamDesc> build()
{
    using namespace riff;
    std::vector<ParamDesc> t;
    const char* G = "Global";
    const char* R = "Rhythmus";
    const char* P = "Tonhöhe";
    const char* T = "Technik";
    const char* F = "Form";
    const char* S = "Spielbarkeit";

    // --- Global ---
    t.push_back (num ("global.bpm", "Tempo", G, 30, 400, "BPM", "Wie schnell das Riff gespielt wird, in Schlägen pro Minute."));
    t.push_back (other ("global.barSigs", "Taktarten", G, ParamKind::TimeSigList,
                        "Die Taktarten, zum Beispiel 4/4 oder 7/8. Mehrere werden der Reihe nach wiederholt."));
    t.push_back (other ("global.grouping", "Gruppierung", G, ParamKind::IntList,
                        "Wie die Schläge eines Takts zusammengefasst werden, zum Beispiel 3 2 2 in 7/8. Leer heißt: Standard der Taktart."));
    t.push_back (choice<Feel> ("global.feel", "Time Feel", G,
                               { "Viertel", "Halb", "Normal", "Doppelt", "Dreifach", "Vierfach", "Sechsfach", "Achtfach" },
                               "Wie schnell Bass- und Snare-Drum im Verhältnis zum Tempo wirken; es bestimmt, welche Riff-Typen gut passen."));
    t.push_back (num ("global.riffBars", "Riff-Länge", G, 1, 32, "Takte", "Wie viele Takte das Riff lang ist."));
    t.push_back (num ("global.repeats", "Wiederholungen", G, 1, 16, "mal", "Wie oft das Riff beim Export hintereinander steht."));
    t.push_back (other ("global.instrument.tuning", "Stimmung", G, ParamKind::Tuning,
                        "Die Stimmung der Saiten in Notennamen von tief nach hoch, zum Beispiel E2 A2 D3 G3 B3 E4. Sechs bis acht Saiten."));
    t.push_back (num ("global.instrument.frets", "Bünde", G, 12, 30, "Bünde", "Wie viele Bünde das Griffbrett hat."));

    // --- Rhythmus ---
    t.push_back (choice<RiffType> ("rhythm.riffType", "Riff-Typ", R,
                                   { "Automatisch", "Gerade, offen", "Breakdown", "Lange Notenwerte", "Pedalton",
                                     "Synkope auf schwachen Zählzeiten", "Tremolo", "Zusammengesetzt" },
                                   "Die Grundart des Riffs. Automatisch wählt passend zum Time Feel."));
    t.push_back (choice<RiffType> ("rhythm.compoundA", "Zusammengesetzt, Teil A", R,
                                   { "Automatisch", "Gerade, offen", "Breakdown", "Lange Notenwerte", "Pedalton",
                                     "Synkope auf schwachen Zählzeiten", "Tremolo", "Zusammengesetzt" },
                                   "Erste Hälfte, wenn der Riff-Typ „Zusammengesetzt“ ist."));
    t.push_back (choice<RiffType> ("rhythm.compoundB", "Zusammengesetzt, Teil B", R,
                                   { "Automatisch", "Gerade, offen", "Breakdown", "Lange Notenwerte", "Pedalton",
                                     "Synkope auf schwachen Zählzeiten", "Tremolo", "Zusammengesetzt" },
                                   "Zweite Hälfte, wenn der Riff-Typ „Zusammengesetzt“ ist."));
    // Raster in ticks at riff::kPpq per quarter note.
    t.push_back (numericChoice ("rhythm.grid", "Raster", R,
                                { { riff::kEighth, "Achtel" }, { riff::kEighthTriplet, "Achteltriole" }, { riff::kSixteenth, "Sechzehntel" },
                                  { riff::kSixteenthTriplet, "Sechzehnteltriole" }, { riff::k32nd, "Zweiunddreißigstel" } },
                                "Das kleinste Zeitraster, auf dem Anschläge liegen dürfen."));
    t.push_back (withAuto (num ("rhythm.densityPermille", "Dichte", R, 0, 1000, "%",
                      "Wie viele Rasterpunkte einen Anschlag bekommen. -1 heißt: die Rhythmuszellen bestimmen es.")));
    t.push_back (withAuto (num ("rhythm.syncopationTarget", "Synkopenziel", R, 0, 40, "",
                      "Wie stark der Rhythmus gegen den Schlag gespielt wird (Zielwert je Takt). -1 heißt: nicht gesteuert.")));
    t.push_back (num ("rhythm.syncopationTolerance", "Synkopen-Toleranz", R, 0, 40, "", "Wie weit der Wert vom Synkopenziel abweichen darf."));
    t.push_back (choice<RhythmSource> ("rhythm.source", "Rhythmus-Quelle", R, { "Rhythmuszellen", "Euklidisch" },
                                       "Woher der Rhythmus kommt: aus fertigen Zellen oder aus einem gleichmäßig verteilten Euklid-Muster."));
    t.push_back (num ("rhythm.euclidK", "Euklid: Anschläge", R, 1, 64, "", "Wie viele Anschläge im Euklid-Muster liegen (k)."));
    t.push_back (num ("rhythm.euclidN", "Euklid: Schritte", R, 2, 64, "", "Auf wie viele Schritte das Euklid-Muster verteilt wird (n)."));
    t.push_back (num ("rhythm.euclidRotation", "Euklid: Drehung", R, 0, 63, "", "Um wie viele Schritte das Euklid-Muster verschoben wird."));
    t.push_back (inTicks (num ("rhythm.cellLength", "Zellenlänge", R, 0, 4 * riff::kWhole, "",
                      "Wie lang eine Rhythmuszelle ist, in Viertelnoten (1 = eine Viertelnote, 0,5 = eine Achtel). Der Schalter heißt: ein Takt."), TickDisplay::Quarters));
    t.push_back (pct ("rhythm.cellRepeatPermille", "Zellenwiederholung", R, 0, "Wie oft dieselbe Zelle direkt wiederholt wird."));
    t.push_back (other ("rhythm.polymeter", "Polymeter", R, ParamKind::Bool,
                        "Der Gitarrenzyklus läuft gegen die Taktart und beginnt nicht mit jedem Takt neu."));
    t.push_back (num ("rhythm.cycleSteps", "Zykluslänge", R, 2, 256, "Schritte", "Wie viele Rasterschritte der Polymeter-Zyklus lang ist."));
    t.push_back (num ("rhythm.cycleRotation", "Zyklusdrehung", R, 0, 255, "Schritte", "Um wie viele Schritte der Zyklus verschoben beginnt."));
    t.push_back (choice<Seam> ("rhythm.seam", "Naht", R, { "Abschneiden", "Auffüllen", "Überblenden" },
                               "Was am Ende passiert, wenn der Zyklus nicht aufgeht: abschneiden, auffüllen oder überblenden."));
    t.push_back (pct ("rhythm.gallopPermille", "Gallop-Anteil", R, 0, "Wie oft der typische Galopp-Rhythmus (lang-kurz-kurz) vorkommt."));
    t.push_back (pct ("rhythm.tremoloPermille", "Tremolo-Anteil", R, 0, "Wie oft Töne schnell hintereinander wiederholt werden."));
    t.push_back (pct ("rhythm.restPermille", "Pausen-Anteil", R, 0, "Wie oft Pausen statt Anschläge stehen."));
    t.push_back (pct ("rhythm.accentPermille", "Akzent-Anteil", R, 0, "Wie viele Anschläge betont gespielt werden."));
    t.push_back (pct ("rhythm.swingPermille", "Swing", R, 0, "Wie stark jeder zweite Schlag nach hinten rutscht. 0 ist gerade."));
    t.push_back (numericChoice ("rhythm.swingUnit", "Swing-Einheit", R, { { riff::kEighth, "Achtel" }, { riff::kSixteenth, "Sechzehntel" } },
                                "Auf welchen Notenwert der Swing wirkt."));
    t.push_back (inTicks (num ("rhythm.humanizeTicks", "Menschlichkeit: Timing", R, 0, riff::kPpq / 16, "",
                      "Wie weit Anschläge zufällig vor oder hinter dem Raster liegen, in Millisekunden beim aktuellen Tempo (nur beim Abspielen und Export)."), TickDisplay::Milliseconds));
    t.push_back (num ("rhythm.humanizeVelocity", "Menschlichkeit: Anschlagstärke", R, 0, 40, "", "Wie stark die Lautstärke zufällig schwankt (nur beim Abspielen und Export)."));
    t.push_back (num ("rhythm.variationStrength", "Variationsstärke", R, 0, 1000, "%", "Wie stark ein Variations-Operator den Rhythmus verändert."));
    t.push_back (opList ("rhythm.allowedOps", "Erlaubte Rhythmus-Operatoren", R, true, "Welche Veränderungen der Rhythmus bei Variationen erfahren darf."));

    // --- Tonhöhe ---
    t.push_back (withAuto (num ("pitch.rootMidi", "Grundton", P, 12, 88, "MIDI", "Der tiefste Bezugston als MIDI-Nummer (60 ist C4). -1 heißt: die tiefste leere Saite."), -1));
    {
        auto d = other ("pitch.scaleId", "Skala", P, ParamKind::Choice, "Die Tonleiter, aus der die Töne stammen.");
        for (const auto& s : riff::allScales())
        {
            d.choices.add (juce::String (juce::CharPointer_UTF8 (s.nameDe.c_str())));
            d.values.push_back (s.id);
        }
        t.push_back (std::move (d));
    }
    t.push_back (pct ("pitch.outOfScalePermille", "Anteil außerhalb der Skala", P, 0, "Wie oft Töne bewusst nicht zur Skala gehören."));
    t.push_back (other ("pitch.intervalWeights", "Intervallgewichte", P, ParamKind::Weights,
                        "Wie gern welcher Abstand (0 bis 11 Halbtöne) gewählt wird. 0 verbietet ihn."));
    t.push_back (other ("pitch.stepWeights", "Schrittgewichte", P, ParamKind::Weights,
                        "Wie gern welcher Sprung zwischen zwei Tönen (0 bis 12 Halbtöne) gewählt wird."));
    t.push_back (pct ("pitch.pedalPermille", "Pedalton-Anteil", P, 0, "Wie oft der gleichbleibende tiefe Ton (Pedalton) erklingt."));
    t.push_back (num ("pitch.pedalString", "Pedalton-Saite", P, 0, 7, "", "Auf welcher Saite der Pedalton liegt. 0 ist die tiefste."));
    t.push_back (other ("pitch.pedalOpen", "Pedalton auf leerer Saite", P, ParamKind::Bool, "Der Pedalton wird als leere Saite gespielt."));
    {
        auto d = other ("pitch.chordId", "Akkord", P, ParamKind::Choice, "Die Form der Akkorde, zum Beispiel Powerchord.");
        for (const auto& c : riff::allChords())
        {
            d.choices.add (juce::String (juce::CharPointer_UTF8 (c.nameDe.c_str())));
            d.values.push_back (c.id);
        }
        t.push_back (std::move (d));
    }
    t.push_back (choice<ChordPlacement> ("pitch.chordOn", "Akkorde auf", P, { "Nie", "Break-Noten", "Akzenten", "Überall" },
                                         "An welchen Stellen Akkorde statt Einzeltönen gespielt werden."));
    t.push_back (num ("pitch.ambitusLow", "Ambitus unten", P, -12, 24, "Halbtöne", "Wie weit die Töne unter den Grundton gehen dürfen."));
    t.push_back (num ("pitch.ambitusHigh", "Ambitus oben", P, -11, 36, "Halbtöne", "Wie weit die Töne über den Grundton gehen dürfen."));
    t.push_back (withAuto (num ("pitch.positionFret", "Lage", P, 0, 24, "Bund", "Um welchen Bund herum gespielt wird. -1 heißt: automatisch."), -1));
    t.push_back (choice<Contour> ("pitch.contour", "Kontur", P, { "Frei", "Aufsteigend", "Absteigend", "Bogen" },
                                  "Die Gesamtrichtung der Melodie."));
    t.push_back (pct ("pitch.regressionPermille", "Rückkehr zur Mitte", P, 0, "Wie stark die Melodie nach einem Sprung zur Mitte zurückkehrt."));
    t.push_back (pct ("pitch.postSkipReversalPermille", "Richtungswechsel nach Sprung", P, 0, "Wie oft nach einem großen Sprung die Richtung wechselt."));
    t.push_back (num ("pitch.skipThreshold", "Sprung ab", P, 1, 12, "Halbtöne", "Ab welchem Abstand ein Schritt als Sprung zählt."));
    t.push_back (pct ("pitch.strongBeatStabilityPermille", "Gewicht starker Schläge", P, 0, "Wie oft auf betonten Schlägen ein stabiler Ton (Grundton oder Pedal) steht."));
    t.push_back (num ("pitch.cellLength", "Tonzellenlänge", P, 1, 16, "Töne", "Wie viele Töne ein Motiv lang ist, bevor es wiederholt oder verändert wird."));
    t.push_back (inTicks (num ("pitch.holdTicks", "Haltedauer", P, riff::kSixteenth, 4 * riff::kWhole, "",
                      "Wie lang gehaltene Töne mindestens sind, in Viertelnoten (1 = eine Viertelnote, 4 = ein ganzer 4/4-Takt)."), TickDisplay::Quarters));
    t.push_back (num ("pitch.pitchCycleLength", "Tonzyklus", P, 0, 256, "Töne", "Wie lang der Tonzyklus gegen den Rhythmus läuft. 0 heißt: wie der Rhythmuszyklus."));
    t.push_back (other ("pitch.callResponse", "Call and Response", P, ParamKind::Bool, "Eine Phrase fragt, die nächste antwortet und endet auf dem Grundton."));
    t.push_back (other ("pitch.rootPlan", "Grundtonplan", P, ParamKind::IntList, "Um wie viele Halbtöne der Grundton von Takt zu Takt wandert; die Liste wiederholt sich."));
    t.push_back (other ("pitch.sequencePlan", "Sequenzplan", P, ParamKind::IntList, "Um wie viele Halbtöne eine Sequenz das Motiv jeweils verschiebt."));
    t.push_back (opList ("pitch.allowedOps", "Erlaubte Ton-Operatoren", P, false, "Welche Veränderungen die Töne bei Variationen erfahren dürfen."));

    // --- Technik ---
    t.push_back (choice<PalmMuteRule> ("technique.palmMute", "Palm-Mute", T, { "Aus", "Nur Pedalton", "Alles außer Akzente", "Alles" },
                                       "Wo mit dem Handballen gedämpft wird."));
    t.push_back (other ("technique.openStrings", "Leere Saiten", T, ParamKind::Bool, "Leere Saiten dürfen gespielt werden."));
    t.push_back (pct ("technique.slidePermille", "Slides", T, 0, "Wie oft in einen Ton hineingeslidet wird."));
    t.push_back (pct ("technique.bendPermille", "Bends", T, 0, "Wie oft ein Ton gezogen wird."));
    t.push_back (pct ("technique.pinchPermille", "Pinch-Harmonics", T, 0, "Wie oft ein Oberton (Pinch) erklingt."));
    t.push_back (pct ("technique.legatoPermille", "Hammer-on und Pull-off", T, 0, "Wie oft Töne ohne neuen Anschlag gebunden werden."));
    t.push_back (pct ("technique.tapPermille", "Tapping", T, 0, "Wie oft Töne mit der Greifhand angeschlagen werden."));
    t.push_back (pct ("technique.deadPermille", "Dead Notes", T, 0, "Wie oft ein Ton nur gedämpft angedeutet wird."));
    t.push_back (choice<PickingModel> ("technique.picking", "Anschlagsmodell", T, { "Automatisch", "Nur Abschlag", "Wechselschlag" },
                                       "Wie mit dem Plektrum angeschlagen wird."));

    // --- Form ---
    t.push_back (choice<Schema> ("form.schema", "Schema", F, { "Automatisch", "AAAB", "ABB", "AA'", "Sequenz", "Schleife" },
                                 "Wie sich Teile des Riffs wiederholen: gleiche Buchstaben sind gleiche Teile, A' ist eine Abwandlung."));
    t.push_back (choice<Ending> ("form.ending", "Schluss", F, { "Keiner", "Letzte Note verlängern" }, "Wie das Riff endet."));
    t.push_back (other ("form.breakdown", "Breakdown", F, ParamKind::Bool, "Das Riff wird ein Breakdown mit Pausen und langen Noten."));

    // --- Spielbarkeit ---
    t.push_back (choice<SkillLevel> ("playability.level", "Spielniveau", S, { "Anfänger", "Fortgeschritten", "Profi", "Eigene" },
                                     "Setzt die Grenzwerte darunter. Wer einen Grenzwert ändert, landet bei „Eigene“."));
    t.push_back (num ("playability.maxSpan", "Größte Spannweite", S, 2, 7, "Bünde", "Wie viele Bünde die Greifhand höchstens überspannt."));
    t.push_back (num ("playability.maxFret", "Höchster Bund", S, 5, 30, "Bund", "Der höchste Bund, der verwendet wird."));
    t.push_back (num ("playability.maxShiftsPerBar", "Lagenwechsel je Takt", S, 0, 8, "", "Wie oft die Greifhand pro Takt die Lage wechselt."));
    t.push_back (num ("playability.maxDownpickNpsX10", "Tempo Abschlag", S, 20, 120, "x0,1 Töne/s", "Schnellste Folge nur mit Abschlägen, in Zehntel Tönen pro Sekunde."));
    t.push_back (num ("playability.maxAlternateNpsX10", "Tempo Wechselschlag", S, 40, 240, "x0,1 Töne/s", "Schnellste Folge mit Wechselschlag, in Zehntel Tönen pro Sekunde."));
    return t;
}

/** Short names are taken from the citations in presets/sources.json; keys without a name there fall back to the key. */
const std::map<std::string, const char*>& shortNames()
{
    static const std::map<std::string, const char*> names {
        { "S-GARZA2021", "Garza 2021" }, { "S-LUCAS2018", "Lucas 2018" }, { "S-EASLEY2015", "Easley 2015" },
        { "S-HUDSON2021", "Hudson 2021" }, { "S-TOUSSAINT2005", "Toussaint 2005" },
        { "S-LHL", "Longuet-Higgins & Lee" }, { "S-WITEK2014", "Witek et al. 2014" },
        { "S-WNBD2005", "Gómez et al. 2005" }, { "S-SIOROS2014", "Sioros & Guedes 2014" },
        { "S-HURON", "Huron" }, { "S-TABSOLVER", "Sayegh 1989 u. a." }, { "S-MUSPY", "MusPy" },
        { "S-WIKI-THRASH", "Wikipedia: Thrash Metal" }, { "S-PG-THRASH", "Premier Guitar, Thrash-Rhythmen" },
        { "S-WIKI-DEATH", "Wikipedia: Death Metal" }, { "S-WIKI-DEATHCORE", "Wikipedia: Deathcore" },
        { "S-PG-MORT", "Premier Guitar, Brutal-Death-Riffs" }, { "S-WIKI-SLAM", "Wikipedia: Slam Metal" },
        { "S-RIFFHARD", "Riffhard" }, { "S-WIKI-DJENT", "Wikipedia: Djent" }, { "S-WIKI-FUNK", "Wikipedia: Funk" },
        { "S-LILJA", "Lilja" },
        { "PRAXIS", "Praxis-Default" }, { "PRAXIS-REF", "aus Referenz-Riffs" }, { "DEF", "Definition" } };
    return names;
}
}

const std::vector<ParamDesc>& paramTable()
{
    static const std::vector<ParamDesc> table = build();
    return table;
}

const ParamDesc* findParam (std::string_view path)
{
    for (const auto& d : paramTable())
        if (d.path == path)
            return &d;
    return nullptr;
}

juce::String sourceName (const std::string& key)
{
    const auto it = shortNames().find (key);
    return it == shortNames().end() ? juce::String (key) : de (it->second);
}

juce::String sourceDetails (const riff::SourceRegistry& reg, const std::string& key)
{
    if (const auto it = reg.entries.find (key); it != reg.entries.end())
        return juce::String (juce::CharPointer_UTF8 (it->second.citation.c_str())) + ".";
    if (key == "PRAXIS")
        return de ("Praxis-Default: vom Programm gesetzter, frei änderbarer Startwert ohne Beleg in der Recherche.");
    if (key == "PRAXIS-REF")
        return de ("Aus den selbst komponierten Referenz-Riffs gemessen.");
    if (key == "DEF")
        return de ("Definition: feste Größe ohne Ermessen, zum Beispiel Standardstimmung oder Intervalle einer Skala.");
    return juce::String (key);
}

juce::String sourceBadge (const riff::Preset& preset, std::string_view path)
{
    return sourceName (preset.sourceOf (path));
}

juce::String sourceTooltip (const riff::Preset& preset, const riff::SourceRegistry& reg, std::string_view path)
{
    auto text = sourceDetails (reg, preset.sourceOf (path));

    if (const auto b = preset.basis.find (std::string (path)); b != preset.basis.end())
    {
        juce::String name = sourceName (b->second);
        if (const auto it = reg.entries.find (b->second); it != reg.entries.end())
            name = juce::String (juce::CharPointer_UTF8 (it->second.citation.c_str()));
        text << de (" Regel belegt durch: ") << name << ".";
    }
    if (const auto n = preset.notes.find (std::string (path)); n != preset.notes.end())
        text << de (" Notiz: ") << juce::String (juce::CharPointer_UTF8 (n->second.c_str()));
    return text;
}
}
