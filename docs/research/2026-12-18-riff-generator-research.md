# Research: Riff-Generator (Stand 18.12.2026)

Web-Recherche durch Subagent. Belegte Aussagen mit URL; Praxisquellen und ungeprüfte Angaben sind markiert.

## Kernaussage
Belastbare Grundlage: Metal-Musiktheorie in Music Theory Online (Garza 2021 Time Feels/Riff-Typen, Lucas 2018 rotierte Meshuggah-Riffs, Easley 2015 Hardcore-Riff-Schemata, Hudson 2021 Compound AABA), Rhythmus-Mathematik (Toussaint, Longuet-Higgins & Lee, Sioros/Guedes) und Erwartungsmodelle (IDyOM, Huron). Daraus: regelbasierte, gewichtete Hierarchie Feel/Metrik -> Riff-Typ -> Rhythmuszelle + Transformationen -> Tonhöhen (Pedal/Intervall/Motiv) -> Griffbrett-Solver -> Riff-/Modulform. Slam/Doom-Tempi und Djent-Tunings kaum wissenschaftlich belegt (Praxisquellen).

## 1. Bausteine je Genrefamilie
- Garza 2021: Kick/Snare-Verhältnis bestimmt Time Feel (quarter, half, normal, double, triple, quadruple, sextuple, octuple) bei gleichem Tempo. Riff-Typen: straight open divisions (normal), breakdown (half; PM, staccato, Pausen, unisono mit Kick), long durations (quarter/half), pedal-tone (normal/double), weak-beat syncopation (double), tremolo (quadruple/sextuple mit Blast), compound. Riff kann Feel reinforce/clarify/contradict. https://mtosmt.org/ojs/index.php/mto/article/view/648/144
- Thrash: Chromatik, Tritonus, verminderte Intervalle; PM, Downpicking, Gallop/Reverse Gallop. https://en.wikipedia.org/wiki/Thrash_metal , https://www.premierguitar.com/lessons/cram-session-thrash-metal-rhythms
- Klassischer Heavy Metal: Aeolisch/Phrygisch über Powerchords, modale Dichotomie (Lilja, nur Abstract). https://uis.brage.unit.no/uis-xmlui/handle/11250/3047843
- Death Metal: tief, Tremolo-PM, chromatische Akkordfolgen, Tempo-/Taktwechsel, Moll/atonal. https://en.wikipedia.org/wiki/Death_metal
- Black Metal: offenes Tremolo, dissonante Intervalle, Tempi bis ~300 BPM. https://en.wikipedia.org/wiki/Black_metal
- Deathcore: DM-Tremolo + Breakdowns aus wiederholten PM-Leersaiten. https://en.wikipedia.org/wiki/Deathcore
- Brutal Death/Slam: atonal, schnell, unterbrochen von Slam/Breakdowns; Slam = Mid-Tempo-Grooves. https://www.premierguitar.com/mort-deaths-apprentice-brutal-death-metal-riffs , https://wikiwand.com/en/articles/Slam_metal . Praxis (unverifiziert, Snippet): Blasts 180–240 BPM, Half-Time-Slams ~60–95 BPM gefühlt. https://www.riffhard.com/?p=39044
- Djent/Prog: PM, Synkopen, Polymeter; Extended Range verbreitet. https://en.wikipedia.org/wiki/Djent
- Meshuggah (Lucas 2018): Zyklen ungerader Länge (6/7/9/23 Beats) über 4/4-Hypermeter (8/16/32 Takte); Tonhöhen- und Rhythmuszyklus getrennt; Rotation via Akzent/längste Dauer; Naht aligned/denied/blended. https://mtosmt.org/issues/mto.18.24.3/mto.18.24.3.lucas.html (Pieslak 2007, Capuzzo 2018 nicht gelesen)
- Metalcore: Breakdown zentraler Formteil (Hudson); Gamble 2019, „More Than Moshing“ nur Abstract.
- Nu Metal: 7-Saiter, tief, synkopierte Powerchords, Dorisch/Aeolisch/Phrygisch, 4/4. https://en.wikipedia.org/wiki/Nu_metal
- Doom (Praxis): ~40–80 BPM, C# Standard. https://www.melodigging.com/genre/doom-metal
- Hardcore Punk (Easley): ~160–190 BPM, D-Beat 3+3+2. https://mtosmt.org/issues/mto.15.21.1/mto.15.21.1.easley.html
- Math Rock: 5/4, 7/8, 11/8, 13/8, Stop-Start, Tapping, erweiterte Akkorde. https://en.wikipedia.org/wiki/Math_rock
- Funk: 16tel + Ghost Notes, „The One“, Chank, 9/Dom7, Dorisch/Mixolydisch, Call-and-Response. https://en.wikipedia.org/wiki/Funk
- Blues: 12-Takt I I I I | IV IV I I | V IV I I, Quick Change, Turnaround, AA'B. https://en.wikipedia.org/wiki/Twelve-bar_blues
- Post-Rock: Tremolo-Swells, Dynamik statt Riffs.
- Ohne Quelle: konkrete Tunings je Genre, Pinch/Slides/Bends je Genre -> nur editierbare Defaults.

## 2. Rhythmus
- Euklidisch E(k,n) + Rotation (Toussaint). https://archive.bridgesmathart.org/2005/bridges2005-47.html , https://ar5iv.labs.arxiv.org/html/0705.4085
- LHL-Gewichte + Synkopenmaß. https://web.uvic.ca/~aschloss/course_mat/MUS%20511/ARTICLES%20AND%20REFS%20FOR%20320/FitchRosenfeld20071.pdf
- Witek 2014: mittlere Synkopierung = meister Groove (umgekehrtes U). https://pmc.ncbi.nlm.nih.gov/articles/PMC3989225/
- WNBD, Keith, Off-beatness. https://archive.bridgesmathart.org/2005/bridges2005-73.html
- Sioros & Guedes 2014: Synkopierung als Transformation (Onset-Verschiebung, Baum von Varianten, auch Entsynkopieren). Hörstudie: Varianten nicht besser bewertet als Original. https://bpb-us-e1.wpmucdn.com/wp.nyu.edu/dist/4/23414/files/2022/01/SiorosGuedes2014.pdf
- Variable-Order-Markov / IDyOM (nur bei Korpus). https://pmc.ncbi.nlm.nih.gov/articles/PMC4171990
- Motiv: Zelle -> Wiederholung -> Transformation; Displacement/Rotation (Lucas); Feel-Wechsel (Garza).

## 3. Tonhöhe
- Skala/Modus je Genre; Thrash/Death chromatische und Tritonus-Zellen.
- Pedal-Logik (Garza pedal-tone): Pedalanteil, Ausbruchstöne.
- Powerchord-Parallelbewegung; Grundtonschritte b2, Tritonus, kl. Terz (Easley).
- Motivoperatoren: Sequenz/Transposition gleicher Saitenmuster, Umkehrung, Krebs, Augmentation, Fragmentierung.
- Kontur: Regression zur Mitte, Post-Skip-Reversal (Huron). https://mutor-2.github.io/ScienceOfMusic/units/10
- Bespielbarkeit: Tab-Zuordnung als Kostenminimierung (Sayegh 1989 kürzester Pfad, Burlet & Fujinaga A*, Bontempi 2024 https://www.arxiv.org/pdf/2407.09052). Viterbi/A* mit Kosten für Lagewechsel, Spannweite, Saitensprung, Bonus Leersaiten-Pedal.

## 4. Form
- Easley (267 Riffs, 60 % schematisch): AAAB, ABB, AA' (27 %, häufigste), Sequenz. Statement + Kontrast; >= 4 Takte; Modul ~4 Wiederholungen; Schluss durch Verlängerung.
- Hudson 2021: Compound AABA (87 %), Module 2/4/8. https://www.mtosmt.org/ojs/index.php/mto/article/view/639/143
- Djent: Schleife über Hypermeter, abgeschnitten an Grenze.

## 5. Prior Art / Bibliotheken
- DadaGP (26.181 GP-Songs, nur auf Anfrage, Forschung): https://arxiv.org/abs/2107.14653 ; ProgGP https://arxiv.org/pdf/2307.05328
- Produkte (Herstellertext, ungetestet): Toontrack EZbass Edit Play Style, Audiomodern Riffer 4, R-GEN-X Groove Utility, Ample Metal Hellrazer.
- music21 10.5.2 (28.10.2026, BSD-3, Py>=3.11); PyGuitarPro 0.11 (LGPL-3.0, nur GP3–5); alphaTab MPL-2.0, rendert/spielt GP3–8, AlphaTex, MusicXML; neueste Release v1.9.0 (Jahr ungeprüft); GP7/8 = ZIP mit Content/score.gpif, undokumentiert; mido MIT; pretty_midi MIT; MusPy (Metriken).
- GP7-Export durch alphaTab: ungeprüft.

## 6. Evaluation
- MusPy: pitch-class entropy, scale consistency, groove consistency.
- MGEval (Yang & Lerch): Feature-Verteilungen, KL/Overlap; Autoren: Hörtests vorziehen.
- Rhythmus: LHL, WNBD, Off-beatness, IOI-Entropie je Genre-Zielbereich.
- Struktur: Easley-Schemata, Modullängen, Spielbarkeitskosten.
- Hörtest: Blind gegen echte Riffs, Gitarristen bewerten Stiltreue, Spielbarkeit, „würde ich spielen“.

## 7. Parameter
Global: Genre-Preset, Tempo, Takt/Taktwechsel, Time Feel, Hypermeter, Riff-/Modullänge, Saitenzahl, Tuning.
Rhythmus: Raster, Dichte, Synkopenziel, Euklid k/n/Rotation, Zellenlänge, Polymeter-Zyklus, Naht-Verhalten, Gallop-/Tremolo-Anteil, Pausen, Akzente, Swing, Humanisierung, Variationsstärke.
Tonhöhe: Grundton, Skala/Modus/chromatisch, erlaubte/verbotene Intervallklassen, Pedalanteil/-saite, Akkordtyp, Ambitus/Lage, Kontur, Motivoperatoren, Call-and-Response.
Technik: PM, Leersaiten, Slides, Bends, Pinch, HO/PO, Tapping, Picking-Modell.
Form: Schema, Wiederholungen 2/4/8, Schlussbildung, Breakdown-Generator.
Determinismus: Seed, Teil neu würfeln, Sperren.
Modus 3: metrisches Gewicht steuert Tonwahl (stark: Pedal/Grundton, schwach: Spannung).

## Risiken
Einzelnoten würfeln = Rauschen; Synkopen-Regler mit Sweet Spot; Polymeter braucht hörbare Verankerung; Tab-Solver + Downpicking-Tempogrenzen nötig; Genre-Defaults als editierbare Presets mit Quellen; Feel hängt am Kick/Snare -> Drum-Guide fast zwingend; Lizenzen (PyGuitarPro LGPL, alphaTab MPL-2.0, DadaGP nur Forschung); Volltexte Pieslak/Capuzzo/Gamble ungelesen.
