# Research: Stil-Profile (Meshuggah, Plini, Manuel Gardner Fernandes, Indie/Atmosphäre) – Stand 18.12.2026

Web-Recherche durch Subagent. Ergänzt `2026-12-18-riff-generator-research.md` (im Folgenden „Basis-Research“) und wiederholt deren Inhalte nicht, sondern verweist darauf.

## 0. Methode und Grenzen

- Kennzeichnung jeder Aussage:
  - **belegt**: Eine genannte Quelle sagt es.
  - **gut gestützt**: Mehrere Quellen sagen dasselbe.
  - **Vermutung**: eigene Ableitung, ohne Quelle.
  - **Praxis-Default**: Programmwert ohne Quelle. Er muss im Preset als `PRAXIS` markiert werden.
- Wichtige Einschränkung: In dieser Sitzung konnte der Abruf-Tool die Volltexte nicht laden. mtosmt.org, core.ac.uk und studylib.es waren im Netzwerk der Sitzung nicht erreichbar. Alle Aussagen stammen daher aus Suchauszügen (Snippets) der Websuche. Wo ein Satz nur aus einem Auszug stammt, steht „(Auszug)“. Solche Aussagen sollten vor dem Einbau in ein Preset am Volltext geprüft werden.
- Keine Transkriptionen, Tabs oder Notenfolgen der Künstler. Beschrieben werden nur Regeln, keine konkreten Riffs (Urheberrecht; das Repo ist öffentlich).
- Konkrete Akkordfolgen aus Fan-Transkriptionen (Chordify u. ä.) werden bewusst nicht übernommen.

## 1. Ist-Stand der Engine (relevant für alle Profile)

Geprüft: `core/include/riffcore/*.h`, `core/src/Scales.cpp`, `core/src/Drums.cpp`, `app/src/audio/GuitarSynth.h`.

- Akkorde (`Scales.cpp`): nur `single`, `power5`, `power58`, `power4`, `octave`, `tritone`. Keine Terz-, Septim-, Optionston- oder Quartenakkorde.
- Skalen: 7 Kirchentonarten, harmonisch Moll, phrygisch-dominant, Moll-Pentatonik, Blues, vermindert HG/GH, Ganzton, chromatisch. Es fehlen Dur-Pentatonik, melodisch Moll und seine Modi sowie harmonisch Dur und seine Modi.
- Artikulationen (`Model.h`): PalmMute, Accent, Staccato, Dead, SlideIn, HammerOn, PullOff, Bend, Pinch, Tap, LetRing. Es fehlen Flageolett (natural/artificial harmonic), Rake/Strum über mehrere Saiten, Volume-Swell und Vibrato.
- Stroke-Richtung (Down/Up) existiert pro Event. Ein Strumming-Muster über mehrere Saiten (Anschlag läuft zeitversetzt über die Saiten) gibt es nicht.
- Tap (`Technique.cpp`): Tap ersetzt nur ein Hammer-on/Pull-off. Es gibt kein zweihändiges Arpeggio-Tapping als eigene Textur.
- Tonhöhe: ein Grundton-Plan (`rootPlan`) und ein Akkordtyp (`chordId`) pro Riff. Es gibt keinen Akkordfolgen-Generator mit harmonischem Rhythmus und keinen Arpeggio-Modus.
- Es gibt nur eine Gitarrenstimme. Eine zweite Stimme (Lead/Melodie über dem Riff) fehlt.
- Tunings: `parseTuning` nimmt beliebige Stimmungen an, auch offene Stimmungen für 6 bis 8 Saiten. Es fehlen benannte Tuning-Presets und eine Drone-Logik für hohe Leersaiten. `pedalString` und `pedalOpen` betreffen den Pedalton.
- Form (`Params.h`): Schemata AAAB, ABB, AA', Sequence, Loop; Breakdown als Schalter. Es gibt keine Abschnitte mit eigener Textur (clean/heavy) und keine Dynamikkurve.
- Drum-Guide (`Drums.cpp`):
  - Kick unisono mit der Gitarre bei Breakdown und Polymeter.
  - Snare auf der halben Periode, bei Half Feel also Schlag 3.
  - Hi-Hat bei Polymeter in Vierteln.
- Klang (`GuitarSynth.h`): String-Voice → Hochpass → Drive (tanh) → Tiefpass. Es gibt keinen Clean-Pfad mit drive = 0 als eigenen Sound, kein Reverb, kein Delay und keinen Chorus.

## 2. Profil Meshuggah (Djent-Ursprung)

### 2.1 Quellenlage

- **Pieslak 2007**: „Re-casting Metal: Rhythm and Meter in the Music of Meshuggah“, *Music Theory Spectrum* 29(2), S. 219–246 (belegt). https://www.researchgate.net/publication/249980443_Re-casting_Metal_Rhythm_and_Meter_in_the_Music_of_Meshuggah , Kopie: http://www.cosmicambience.de/mts_mesh.pdf
- **Capuzzo 2018**: „Rhythmic Deviance in the Music of Meshuggah“ (belegt), DOI 10.1093/mts/mty005. https://academic.oup.com/mts/article-abstract/40/1/121/4976106
  - Korrektur: Die Basis-Research und der Auftrag nennen *Music Theory Online*. Richtig ist *Music Theory Spectrum* 40(1), S. 121–137. Zu diesem Band gibt es ein Erratum auf S. 177.
- **Lucas 2018**: in *Music Theory Online* 24(3), siehe Basis-Research. Titel: „So Complete in Beautiful Deformity: Unexpected Beginnings and Rotated Riffs in Meshuggah's obZen“. https://mtosmt.org/ojs/index.php/mto/article/view/231
- **Hannan**: Keine Meshuggah-Arbeit gefunden. Hannan 2022 (*MTO* 28.1) behandelt Tech-Death (Anomalous). https://www.mtosmt.org/issues/mto.22.28.1/mto.22.28.1.hannan.pdf
  - Die Zuordnung „Hannan → Meshuggah“ im Auftrag ist damit nicht bestätigt.
- Weitere:
  - Smialek 2008, MA-Thesis McGill, über *I* und *Catch Thirtythr33*: https://escholarship.mcgill.ca/downloads/5m60qt84n
  - Lucas 2021, MTO 27.4 („Performing Analysis, Performing Metal“): https://mtosmt.org/ojs/index.php/mto/article/view/803/177
  - Merlini, SMI 2020, über *Catch 33*: https://air.unimi.it/retrieve/7a794924-d2c0-45f9-bc64-562447a62363/%28Paper%20SMI2020%29%20How%20to%20Create%20a%20_Second%20of%20Structured%20Chaos_.%20Meshuggah_s%20Catch%2033%20and%20the%20Representation%20of%20Paradox.pdf
- Bandaussagen:
  - Haake in Miami New Times 2007: https://www.miaminewtimes.com/music/interview-with-meshuggah-6455537/
  - Hagström in Guitar World und Premier Guitar (Links unten).

### 2.2 Regeln

**Metrik und Zyklus**

- R-M1: Die Songs stehen auf einer 4/4-Plattform. Haake nennt das 4/4-Gefühl den wichtigsten Aspekt. „Even if we go into the more complicated signatures, we still feel it as 4/4.“ (belegt, Haake) https://www.miaminewtimes.com/music/interview-with-meshuggah-6455537/
- R-M2: Riffs haben andere Längen als 4, 8 oder 16 Takte. Figuren aus z. B. 13 oder 17 Noten wiederholen sich über die Taktgrenze hinweg (belegt, Haake, Auszug; gleiche Quelle).
  - Ergänzt die Zykluslängen 6/7/9/23 Schläge aus Lucas in der Basis-Research.
  - Generator: `cycleSteps` frei wählbar. Zielmenge {13, 17, 23, 25, …}, ungerade Werte bevorzugt (Praxis-Default für die Gewichtung).
- R-M3: Pieslak beschreibt die Schichten als gleichzeitige, unabhängige Ebenen. Er nennt das metrische Dissonanz nach Krebs, durch „metric superimposition“ (belegt, Auszug). Beispiele laut Sekundärquellen (Auszug):
  - Gitarre und Bass in 5/16, Becken und Snare in Vierteln.
  - Gruppen von 4 × 25/16 plus 1 × 28/16. Der Zyklus muss am Ende wieder auf das 4/4-Raster fallen.
  - Quellen:
    - Inkpen, PhD-Thesis Canterbury, die Pieslak zitiert: https://repository.canterbury.ac.uk/download/b137c5b4b86ef1da3d43cdcc7c3d57a47e15a886c2162332a4b642bcee9c31d7/2930657/Joe%20Inkpen%20-%20PhD%20Submission.pdf
    - Academia-Kopie: https://www.academia.edu/11931494/Jonathan_Pieslak_Re_casting_Metal_Rhythm_and_Meter_in_the_Music_of_Meshuggah
  - Generator-Regel (gut gestützt, Pieslak + Lucas): Eine Folge aus n Zykluswiederholungen plus einer abweichenden Schlusswiederholung, deren Länge die Summe auf ein Vielfaches des Hypermeters bringt.
    - Das entspricht dem Hinweis in Lucas' Fußnote 6, die in `djent.json` schon steht.
    - Neu wäre ein Seam-Modus „Fill“, der die letzte Wiederholung gezielt verlängert statt sie abzuschneiden. Bisher gibt es nur Cut, Pad und Blend.
- R-M4: Capuzzo fasst den Kern als Verschmelzung quadratischer Hypermeter-Strukturen mit wiederholten Rhythmusfiguren zusammen. Die Abweichung liegt auf der Mikroebene. Er analysiert sechs Songs (belegt, Abstract und Auszug). https://academic.oup.com/mts/article-abstract/40/1/121/4976106
- R-M5: Hagström sagt, die Noten eines Riffs legen manchmal einen Schluss nahe, den das Rhythmusmuster nicht stützt (belegt, Auszug). https://www.premierguitar.com/artists/interview-meshuggahs-marten-hagstrom-on-koloss
  - Das stützt getrennte Tonhöhen- und Rhythmuszyklen (`pitchCycleLength` ≠ 0). Siehe Lucas in der Basis-Research. Gut gestützt.

**Schlagzeug**

- R-M6: Becken (Ride/Crash) und Snare halten einen 4/4-Viertelpuls. Die Snare liegt dabei auf „Schlag 3“ eines 4/4-Takts, nicht auf 2 und 4. Die Kick verdoppelt den Gitarren- und Bassrhythmus.
  - Belegt laut Pieslak-Beispiel in Inkpens Thesis (Auszug), Link siehe R-M3.
  - Gleiches Muster in einer studentischen Analyse von *Catch 33*: Becken in 4/4 bei 120 BPM, Kick und Snare in der überlagerten Metrik. https://www.urinieto.com/wp-content/uploads/2013/08/RhythmSeminar-FinalProject-Nieto2013.pdf
  - Gesamturteil: gut gestützt.
  - Die Engine macht das schon fast so: Half Feel, Kick unisono, Hi-Hat in Vierteln.
- R-M7: Haake sagt, er spiele meist Achtel auf der Hi-Hat, damit alle headbangen können (belegt, Auszug). https://www.miaminewtimes.com/music/interview-with-meshuggah-6455537/
  - Widerspricht dem Praxis-Default „Viertel bei Polymeter“ in `Drums.cpp` nicht ganz: Becken in Vierteln (Pieslak), Hi-Hat in Achteln (Haake).
  - Vorschlag: Becken-Raster als Preset-Parameter, Werte 960 oder 480.

**Tonhöhe**

- R-M8: Laut Suchauszug aus einer Kopie von Pieslak 2007 zeigt die Musik eine Vorliebe für Chromatik bzw. Halbtonbewegung um die kleine Terz über dem Grundton. Sie ruht auf einem Tonzentrum und ist lokrisch gerahmt (belegt, Auszug; Volltext ungelesen).
  - Generator:
    - `scaleId = locrian` oder `chromatic`.
    - `intervalWeights`: kleine Sekunde und Tritonus hoch.
    - Kleine Terz über dem Grundton als zweites Ziel.
- R-M9: Capuzzo nennt als Abweichungen von Metal-Normen weite Sprünge um eine kleine None und Riffs aus nur zwei Tönen (belegt, Auszug aus einer Zweitkopie; am Original prüfen).
  - Generator: `ambitusHigh ≥ 13`, ein Gewicht für den Sprung um die kleine None und eine Option „Tonvorrat = 2“.
- R-M10: Merlini (SMI 2020) organisiert *Catch 33* um die Vorherrschaft der kleinen Sekunde und um verzerrte 8-Saiter (belegt, Titel und Auszug).
- R-M11: Pieslak behandelt verzerrte Powerchords auf einzelnen Tonhöhen (belegt, Auszug).
  - Generator: Pedalton als Einzelton, Powerchord nur auf Akzenten. Das ist im djent-Preset schon so.

**Instrument und Tempo**

- R-M12: Mit *Nothing* (2002) kam der 8-Saiter. Hagström: Die Instrumente hätten das Riff-Schreiben bestimmt, die Band sei „more single string oriented“ geworden (belegt). https://www.guitarworld.com/features/meshuggah-martin-hagstrom-animals-as-leaders-tosin-abasi
- R-M13: Tunings, uneinheitlich:
  - Premier Guitar 2013: 8-Saiter einen Halbton tiefer (belegt). https://www.premierguitar.com/articles/Rig_Rundown_Meshuggahs_Fredrik_Thordendal_Marten_Hagstrom_Dick_Lovgren
  - Hagström in Guitar World: oft „drop E“ auf der tiefsten Saite (belegt, gleicher GW-Link wie R-M12).
  - Händlerblog: F Bb Eb Ab Db Gb Bb Eb; je nach Song tiefste Saite auf E, Eb oder D (belegt, Händlerquelle, schwach). https://pmtonline.co.uk/blog/2022/08/16/meshuggah-guitars-guide
  - Generator: Tuning-Presets „8 F (Halbton tiefer)“ und „8 Drop E“. Quelle jeweils angeben und den Widerspruch im Preset notieren.
- R-M14: Tempo. Es wurde keine wissenschaftliche Angabe gefunden.
  - BPM-Datenbanken nennen für einen Song 115 BPM, gefühlt halb 57,5 (Tool-Schätzung, schwach). https://songbpm.com/@meshuggah/bleed
  - Die Analyse zu *Catch 33* nennt 120 BPM (siehe R-M6).
  - Preset-Bereich 110–125 BPM mit Half Feel ist ein Praxis-Default mit Bezug auf diese zwei Werte, kein Beleg.
- R-M15: Hagström programmiert beim Schreiben zuerst die Drums als „Blueprint“ und nimmt darauf auf. Laut Haake kann ein Song mit einem Riff oder einem Drumbeat beginnen (belegt, Auszug). https://blabbermouth.net/news/meshuggah-guitarist-we-never-write-technical-music-for-the-sake-of-being-weird
  - Für den Generator nur Kontext.

### 2.3 Fehlende Features für Meshuggah

1. Seam-Modus „Fill“: Die letzte Zykluswiederholung wird so verlängert oder verändert, dass sie die Hypermeter-Grenze trifft (R-M3, Lucas Fn. 6).
2. Becken- und Hi-Hat-Raster getrennt einstellbar: Becken in Vierteln, Hi-Hat in Achteln (R-M6, R-M7).
3. Option „Tonvorrat begrenzen“ (z. B. 2 Tonklassen pro Riff) und eigenes Gewicht für Sprünge um die kleine None (R-M9).
4. Tuning-Presets für 8 Saiten mit Quellenangabe (R-M13).
5. Sonst ist das Profil weitgehend abbildbar. Das djent-Preset deckt Polymeter, Pedal, Phrygisch/Lokrisch und Kick unisono ab.

## 3. Profil Plini (instrumentaler Prog)

### 3.1 Quellenlage

Nur Interviews, Magazin-Lektionen und Herstellerseiten. Keine wissenschaftliche Analyse gefunden.

### 3.2 Regeln

**Harmonik**

- R-P1: Plini mag Lydisch und Dorisch und arbeitete damals viel mit dem vierten Modus von harmonisch Dur (belegt, Guitar Techniques, Auszug). https://www.pressreader.com/australia/guitar-techniques/20181219/281758450378571
  - Vierter Modus von harmonisch Dur, Intervalle 0 2 3 6 7 9 11. Die Herleitung aus harmonisch Dur ist Theorie (Vermutung im Sinne „eigene Rechnung“, nicht aus der Quelle).
- R-P2: Zur Zeit von *Mirage*: „There's still a lot of Lydian in there“. Zusätzlich chromatische und „uglier tonalities“ (belegt). https://www.guitarworld.com/features/plini-mirage-ep
- R-P3: In einer Guitar-World-Lektion stammen fast alle Töne aus D-Lydisch. In den letzten zwei Takten ersetzt er die große durch die kleine Terz. So entstehen m(maj7)- und m(maj7)13-Klänge, die er „polytonal“ und verunsichernd nennt (belegt). https://www.guitarworld.com/lessons/building-a-complex-riff-from-a-simple-melody
  - Generator-Regel: Lydisch als Grundskala und ein „Terz-Tausch“-Operator gegen Ende der Phrase, also eine Modusmischung am Phrasenende.
- R-P4: „One chord I use way too much is the major ninth“ (belegt, Auszug aus Video-Zusammenfassung; Original nicht gesehen). https://www.youtube.com/watch?v=ysv8Kt2WN-I
- R-P5: Akkordbau: erst die einfache Progression spielen, dann Töne obendrauf schichten, später die ursprünglichen Töne teils weglassen, bis es abstrakter klingt (belegt, Auszug; Quelle unter den Plini-Interviews der Suche, genaue Seite nicht eindeutig zugeordnet).
  - Generator: Voicing-Operator „add top, drop core“ auf einer Grundprogression (Vermutung zur Umsetzung).

**Melodie und Form**

- R-P6: „I usually write everything but the melody first“. Die Melodie kommt zuletzt und ist einfach, damit das Stück wie ein Song wirkt und nicht wie eine Matheübung (belegt). https://www.loudersound.com/bands-artists/interviews/plini-doja-cat-copying-controversy
  - Generator: zuerst Rhythmusgitarre und Harmonik, dann eine einfache Melodie als zweite Stimme. Melodie mit wenig Tönen und Bezug auf Akkordtöne (Praxis-Default).
- R-P7: Solos „dance around the root“. Einen Trick setzt er pro Solo nur einmal ein, damit er hervorsticht (belegt). https://www.musicradar.com/news/plini-talks-technique-creative-solos-and-that-vai-endorsement
  - Generator: Lead-Regel „Grundton als Gravitationszentrum“ und Technik-Budget „jede Spezialtechnik höchstens einmal pro Abschnitt“.

**Rhythmus und Technik**

- R-P8: Phrasierung in ungeraden Gruppen, z. B. sieben, dann fünf, dann drei oder sechs Töne (belegt). https://www.musicradar.com/news/plini-satch-has-been-hugely-inspirational-to-me-so-its-very-cool-when-im-told-people-can-hear-that-in-there
  - Generator: Gruppierungsfolgen mit ungeraden Teilen über geradem Takt. Das ist mit `grouping` und Polymeter teilweise da.
- R-P9: Er wechselt zwischen Legato, Wechselschlag und String-Skipping, ohne dass eine Technik dominiert. Er wählt, was am bequemsten ist (belegt). https://www.musicradar.com/news/plini-talks-technique-creative-solos-and-that-vai-endorsement
- R-P10: Lektion „5 game-changing techniques“ (belegt, nur Auszug; nicht alle fünf Techniken bestätigt). https://www.guitarworld.com/lessons/plini-5-game-changing-guitar-techniques
  - Erstes Beispiel: Tapping der Anschlagshand plus Arpeggio der Greifhand in A-Lydisch, übertragbar auf jede Tonart.
  - Septakkord-Formen (maj7, m7, übermäßig, vermindert), getappte Töne obendrauf.
  - Leersaiten-Geräusche dämpfen.
  - Pickup- und Soundwechsel innerhalb eines Songs.
- R-P11: Hybrid Picking wird ihm in einer Guitar-World-Lektion zugeschrieben (belegt, Auszug). https://guitarworld.com/lessons/hybrid-picking-primer

**Instrument und Tempo**

- R-P12: 7-Saiter (Strandberg Boden). Auf *An Unnameable Desire* ein 7-Saiter mit tiefster Saite C# (belegt). https://www.guitarworld.com/artists/guitarists/plini-an-unnameable-desire , https://strandbergguitars.com/artists/plini/
  - Für frühere Alben nichts Belastbares zur Stimmung gefunden.
- R-P13: Tempo und Taktarten: Keine Quelle mit Zahlen gefunden. Tempi müssen Praxis-Default bleiben.
- R-P14: Kontrast clean/atmosphärisch gegen heavy: Keine direkte Aussage von Plini gefunden. Belegt sind nur die Sound- und Pickup-Wechsel innerhalb eines Songs (R-P10).
  - Eine Aussage „Meshuggah-Groove plus Pop-Akkorde“ tauchte in einem Suchauszug auf, ließ sich aber keiner Quelle sicher zuordnen. Sie wurde deshalb nicht verwendet.

### 3.3 Fehlende Features für Plini

1. Akkordformen als Daten: maj7, maj9, add9, m7, m9, m(maj7), sus2, 7sus4, maj7#11 (R-P3, R-P4, R-P10).
2. Akkordfolgen-Generator mit harmonischem Rhythmus, z. B. 1–2 Akkorde pro Takt. Dazu Voicing-Operatoren „Ton oben hinzufügen“ und „Kernton weglassen“ (R-P5).
3. Arpeggio-Modus: ein Akkordton pro Onset, LetRing, Tapping-Töne oben als Fortsetzung des Arpeggios (R-P10).
4. Skalen: Modi von harmonisch Dur, mindestens Modus 4 (R-P1). Melodisch Moll und Modi (Vermutung: naheliegend, nicht belegt).
5. Operator „Terz-Tausch“ bzw. Modusmischung am Phrasenende (R-P3).
6. Zweite Stimme: Lead/Melodie über der Begleitung, einfach und grundtonbezogen (R-P6, R-P7).
7. Abschnittstextur und Klangwechsel pro Formteil (R-P10, R-P14).
8. Clean-Sound plus Reverb/Delay im Synth (Vermutung, aus Klangbild abgeleitet; keine Quelle zu Plinis Effekten gefunden).

## 4. Profil Manuel Gardner Fernandes (Unprocessed)

### 4.1 Quellenlage

Magazin-Interviews und -Lektionen sowie Herstellerseiten. Keine wissenschaftliche Quelle gefunden. Mehrere Kernlektionen waren nur als Auszug sichtbar.

### 4.2 Regeln

**Perkussive Spielweise**

- R-G1: Er verbindet dunklere Akkorde und Melodien mit perkussivem Strumming. Die Idee stammt aus dem Flamenco. Er spielt es mit Plektrum und überträgt den Flamenco-Umgang mit Dead Notes in eine Metal-Fassung (belegt, Total Guitar via GuitarWorld/Readly, Auszug). https://guitarworld.com/features/manuel-gardner-fernandes-unprocessed-and-everything-in-between , https://gb.readly.com/magazines/total-guitar/2023-12-15/6577a35557abfe62aeaac989
- R-G2: Dead Notes entstehen durch leicht aufgelegte Greiffinger ohne Bunddruck. Mit beiden Händen dämpfen ergibt einen sehr toten Klang. Das Dämpfen ist von Spieler zu Spieler verschieden (belegt, Auszüge). https://www.musicradar.com/news/if-you-are-good-at-something-go-big-on-it-rising-guitar-star-manuel-gardner-fernandes-talks-tonetechnique-and-controversy , https://www.guitarworld.com/lessons/artist-lessons/manuel-gardner-fernandes-the-5-techniques-that-define-my-sound
  - Generator: gedämpfte Akkordanschläge (Dead über alle Akkordsaiten) im 16tel-Raster zwischen klingenden Akkorden, mit Stroke-Wechsel Down/Up (Vermutung zur Umsetzung, Regel belegt).
- R-G3: Schnelle gedämpfte Strums gelten als Kern seines perkussiven Sounds (belegt). https://guitarplayer.com/players/real-or-fake-witness-the-mind-blowing-right-hand-technique-of-manuel-gardner-fernandes
- R-G4: Ein Suchauszug nannte „tiefe Saiten als Kick, hohe als Snare“. Eine zweite Suche fand dafür keinen Beleg bei Fernandes, nur in allgemeinen Percussive-Guitar-Lektionen anderer Autoren. Status: nicht belegt.
  - Als Vermutung trotzdem eine brauchbare Generator-Regel: Bass-Saiten-Anschläge auf Kick-Positionen, Anschläge der hohen Saiten auf Snare-Positionen des Drum-Guides.

**Die Lektion „5 techniques that define my sound“** (belegt, Auszug; nicht alle fünf Punkte bestätigt) https://www.guitarworld.com/lessons/artist-lessons/manuel-gardner-fernandes-the-5-techniques-that-define-my-sound

- R-G5: Downpicking-Übung nach James Hetfield, nur Abschläge plus Hammer-ons, leichter Palm Mute auf der Leersaite.
- R-G6: Hybrid Picking und Selective Picking mit Akkorden.
- R-G7: Tapping-Positionen über das Griffbrett verteilt bilden eine Akkordfolge. Das macht schnelle Wechsel zwischen benachbarten Saiten effizienter.
  - Generator: Tapping-Arpeggio, das einer Akkordfolge folgt.

**Sound und Albumcharakter**

- R-G8: Zur *Gold*-Zeit ging die Band zu cleaneren Sounds. Perkussives Strumming und „Tapping-Harmonics“ machten ihn in sozialen Medien bekannt (belegt, deutsches Interview, nur Auszug). https://www.gitarrebass.de/stories/sound-innovator-unprocessed-gitarrist-manuel-gardner-fernandes-im-interview/
- R-G9: *…And Everything in Between* beschreibt er als dunkel, heavy und technisch, *Gold* als poppiger (belegt, Total Guitar, Auszug). https://pocketmags.com/us/total-guitar-magazine/january-2024/articles/02-unprocessed-and-everything-in-between
  - Hauptinstrument war ein 8-saitiges Ibanez RG Custom, für cleanere Töne andere Ibanez-Modelle und eine Telecaster (belegt). https://www.guitarworld.com/features/manuel-gardner-fernandes-unprocessed-and-everything-in-between
  - Generator: Stilprofil braucht zwei Texturen, heavy auf 8 Saiten und clean, je nach Formteil (gut gestützt, R-G8 + R-G9).

**Instrument, Einflüsse, Tempo**

- R-G10: Signaturmodell Ibanez MGFM10: 6 Saiten, headless, Multiscale, ab Werk E-Standard, ca. .010–.046 (belegt, Händlerangaben). https://www.chicagomusicexchange.com/en-ca/products/ibanez-mgfm10obl-manuel-gardner-fernandes-signature-2142205
  - Tuning der Unprocessed-Alben: nichts Belastbares gefunden.
- R-G11: Vorbilder auf Instagram: Ichika, Mateus Asato, Tim Henson (belegt). https://www.musicradar.com/news/if-you-are-good-at-something-go-big-on-it-rising-guitar-star-manuel-gardner-fernandes-talks-tonetechnique-and-controversy
  - Ein Händlerprofil nennt Metal, Fusion, Jazz, Soul und Funk als Einflüsse (schwach). https://www.jtcguitar.com/store/artist/manuel-gardner-fernandes
  - „Neo-Soul-Akkorde“ als Begriff von ihm selbst: nicht gefunden. Die Nähe ist Vermutung, nahegelegt durch die genannten Vorbilder.
- R-G12: Tempi und Taktarten: keine Quelle gefunden. Polyrhythmik und Djent-Chugs sind aus den Quellen nicht konkret belegt.
  - Belegt sind nur „technical“ und „heavy“ (R-G9) und die Bezeichnung als „tech-metal outfit“. https://www.theguitarmagazine.com/features/interviews/unprocessed-german-tech-metal-guitar/

### 4.3 Fehlende Features für Manuel Gardner Fernandes

1. Strum-Event: Akkordanschlag über N Saiten mit Richtung (Down/Up) und Zeitversatz. Dazu eine gedämpfte Variante (Dead über den ganzen Akkord) als perkussive „chick“-Zelle (R-G1–R-G3).
2. Rhythmuszellen für Strumming im 16tel-Raster mit festem Down/Up-Wechsel. Klingende Akkorde auf Akzenten, gedämpfte dazwischen (R-G2).
3. Erweiterte Akkordformen wie in Abschnitt 3.3, für „dunklere Akkorde“ (R-G1). Welche Typen genau, ist nicht belegt.
4. Tapping-Arpeggio über eine Akkordfolge (R-G7) und Akkordfolgen-Generator.
5. Flageolett (natural/tapped harmonic) als Artikulation (R-G8).
6. Abschnittstextur clean gegen heavy, inklusive Saitenzahl bzw. Instrumentwechsel je Teil (R-G9).
7. Clean-Sound im Synth. Hörbare Dead-Strums brauchen ein glaubhaftes Geräusch statt eines leisen Tons; der Synth hat `dead` schon als noteOn-Parameter, die Wirkung ist zu prüfen.

## 5. Profil Indie / Atmosphäre (Indie Rock, Math Rock, Midwest Emo, Post-Rock-Nähe)

### 5.1 Quellenlage

- Mittel. Akademisch gibt es Arbeiten zu Metrik und Form:
  - Osborn 2010 (*Gamut*)
  - Osborn 2011 (*MTO*)
  - Osborn 2013
  - Chiu 2020
  - Brachet 2021
- Zu Gitarrentechnik und Klang gibt es nur Wikipedia, Interviews und Händler-Ratgeber.

### 5.2 Regeln

**Metrik und Form**

- R-I1: Math Rock: zyklische Wiederholung von Grooves mit wechselnder und ungerader Taktart (belegt).
  - Osborn führt einen „pivot pulse“ ein: die langsamste Pulsebene, die über einen Taktwechsel erhalten bleibt. Sie ist der Puls, zu dem Hörer und Spieler sich bewegen.
  - Quelle: Osborn 2010, „Beats that Commute“, *Gamut* 3(1). https://trace.tennessee.edu/gamut/vol3/iss1/4
  - Generator-Regel: Taktwechsel nur so, dass eine gemeinsame Pulsebene erhalten bleibt, z. B. Achtel bei 7/8 → 4/4. Die Folge als Zyklus wiederholen.
- R-I2: Ungerade und gemischte Taktarten sind laut Cateforis das auffälligste Merkmal von Math Rock (belegt, zitiert in KU-Essay). https://kuscholarworks.ku.edu/server/api/core/bitstreams/a6ea2441-9107-484d-bfc5-485259e36959/content
  - Konkrete Taktarten 5/4, 7/8, 11/8, 13/8: siehe Basis-Research (Wikipedia Math Rock).
- R-I3: Chiu 2020 analysiert Math-Rock-Metrik mit DFT, u. a. an American Football (belegt). https://arts.unco.edu/music/rocky-mountain-society-music-theory/2020_conference_Chiu.pdf
- R-I4: Post-Rock-Form (belegt):
  - Osborn: durchkomponierte Formen; ein Melodiethema, falls vorhanden, liegt meist in Leadgitarre oder Keyboard. https://mtosmt.org/issues/mto.11.17.3/mto.11.17.3.osborn.html
  - Osborn 2013: „terminally climactic forms“ mit dem Höhepunkt am Ende. https://kuscholarworks.ku.edu/bitstream/handle/1808/19147/OSBORN_paradigm2013_AFD.pdf
  - Brachet 2021: Klimax als ausgedehntes, wiederholbares Plateau statt als Spitze. https://doaj.org/article/44c5e57f486c48a48f69d95027fb19d0
  - Generator: Formschema „Aufbau → Plateau“ mit steigender Dichte und Lautstärke über 2–4 Module, dann ein wiederholtes Höhepunktmodul (Umsetzung Praxis-Default; Formprinzip gut gestützt).

**Gitarre und Klang**

- R-I5: Post-Rock nutzt Gitarren eher für Textur und Atmosphäre als für Melodie oder Riffs. Mittel: alternative Tunings, Delay, Verzerrung, EBow, Looping (belegt, Wikipedia). https://en.wikipedia.org/wiki/Post-rock
  - Händler-Ratgeber: Volume-Swells mit Delay und Reverb (schwach). https://reverb.com/news/how-to-build-a-post-rock-pedalboard
- R-I6: Midwest Emo nutzt arpeggierte Melodien und eigenständige Gitarrenriffs statt Hardcore-Akkordarbeit, gespeist aus Indie und Math Rock. Das „twinkly“ Gitarrenspiel ist Markenzeichen (belegt, Wikipedia). https://en.wikipedia.org/wiki/Midwest_emo
- R-I7: Für Bands nach American Football steht der Stil für offene Stimmungen und ungerade Taktarten (belegt, Crack Magazine). https://crackmagazine.net/article/long-reads/decoding-midwest-emo/
  - Kinsella und Holmes spielen selten im selben offenen Tuning (belegt, Premier Guitar). https://www.premierguitar.com/videos/rig-rundowns/american-football
- R-I8: Tuning FACGCE (tief nach hoch) wird mit American Football und der Midwest-Emo/Math-Szene verbunden. Laut einem Tab-Hinweis nennen die Liner Notes es für Steve Holmes' Parts (belegt, schwache Quellen). https://www.guitartabsexplorer.com/american-football-Tabs/stay-home-tab.php , https://ragajunglism.org/tunings/menu/math-rock-f/
- R-I9: Yvette Young (Covet) (belegt, Interviews; Zuordnung der Einzelaussagen zu den zwei Links nur über Suchauszüge):
  - Tunings: DADF#AE und FACGAE. In FACGAE schreibe sie viel „Lydian-sounding stuff“, das habe viel Midwest-Emo- und Math-Rock-Flair.
  - Ein späteres Covet-Album ist größtenteils in FACGCE.
  - Quellen: https://musicradar.com/news/covets-yvette-young-my-12-top-tips-for-guitar-players , https://reverb.com/news/video-yvette-young-on-creating-songs-with-guitar-tapping-and-open-tunings
- R-I10: Youngs Schreibweise (belegt, gleiche Quellen, Auszug):
  - Sie beginnt mit Leersaiten, „to color the canvas“.
  - Die tiefen Saiten behandelt sie als Drones bzw. Harmoniefarbe.
  - Zuerst wählt sie die Melodie auf der hohen Saite, dann Grundton und Bass.
  - Beim Tapping lässt sie Töne bewusst klingen. Getappte Linien haben viele Töne, aber nicht die Breite eines Akkords; Leersaiten füllen das auf.
  - Overdrive klinge bei dieser Spielweise nicht gut.
  - Kompression ist für cleanes Tapping wichtig.
  - Generator-Regeln:
    - Melodie oben zuerst, Bass danach.
    - Leersaiten-Drone mit LetRing.
    - Tapping plus LetRing.
    - Clean-Sound ohne Drive.
- R-I11: Akkordtypen add9 und sus2 sowie DADGAD werden in Genre-Ratgebern genannt (schwach, ohne konkreten Link im Suchauszug; nicht als Beleg verwenden).
  - Gestützt ist nur „harmonisch reichere Voicings statt Powerchords“ durch R-I6 (Wikipedia) und R-I9 (Lydisch).
- R-I12: Tempi und Taktarten-Häufigkeiten: Keine belastbare Quelle gefunden. Praxis-Default.

### 5.3 Fehlende Features für Indie/Atmosphäre

1. Arpeggio-Modus mit LetRing und offenen Saiten als Drone. Auch hohe Leersaiten als Drone, nicht nur ein tiefer Pedalton (R-I6, R-I10).
2. Voicing-Regel „Melodie oben zuerst, Bass danach“, d. h. Top-Line-gesteuerte Akkordwahl im Griffbrett-Solver (R-I10).
3. Tuning-Presets für offene Stimmungen (FACGCE, FACGAE, DADF#AE) mit Quellen (R-I8, R-I9). Der Parser kann das schon.
4. Erweiterte Akkordformen (wie in 3.3), passend zu offenen Stimmungen (R-I9, R-I11).
5. Clean-Sound und Delay/Reverb im Synth, dazu Volume-Swell als Artikulation (R-I5, R-I10).
6. Formschema „Aufbau → Plateau“ mit Dynamik- und Dichtekurve über die Module (R-I4).
7. Taktwechsel-Folgen mit Pivot-Puls-Prüfung (R-I1). `barSigs` kann Taktfolgen schon; die Prüfung fehlt.
8. Tapping als eigene Arpeggio-Textur mit LetRing (R-I10). Wie bei Plini.

## 6. Querschnitt: Feature-Lücken nach Zahl der Profile

| Rang | Feature | Profile | Anzahl |
|---|---|---|---|
| 1 | Erweiterte Akkordformen als Daten (maj7, maj9, add9, sus2, m7, m9, m(maj7), 7sus4, maj7#11) | Plini, MGF, Indie | 3 |
| 1 | Arpeggio-Modus (ein Akkordton pro Onset, LetRing, Tapping-Fortsetzung) | Plini, MGF, Indie | 3 |
| 1 | Akkordfolgen-Generator mit harmonischem Rhythmus und Voicing-Operatoren | Plini, MGF, Indie | 3 |
| 1 | Abschnittstextur pro Formteil (perkussiv/heavy gegen melodisch/clean), inkl. Klangwechsel | Plini, MGF, Indie | 3 |
| 1 | Clean-Voice plus Reverb/Delay im Synth | Plini, MGF, Indie | 3 |
| 1 | Tapping-Arpeggio als eigene Textur (nicht nur Ersatz für Legato) | Plini, MGF, Indie | 3 |
| 7 | Zweite Stimme: Lead/Melodie über der Begleitung, bzw. Top-Line-Voicing | Plini, Indie | 2 |
| 7 | Tuning-Presets mit Quellen (8-Saiter F/Drop E; offene Stimmungen) | Meshuggah, Indie | 2 |
| 9 | Strum-Event mit Richtung und gedämpfter Variante (perkussives „chick“) | MGF | 1 |
| 9 | Flageolett als Artikulation | MGF | 1 |
| 9 | Skalen: Modi von harmonisch Dur (und melodisch Moll, Vermutung) | Plini | 1 |
| 9 | Seam-Modus „Fill“ für Zyklusende an der Hypermeter-Grenze | Meshuggah | 1 |
| 9 | Becken- und Hi-Hat-Raster getrennt | Meshuggah | 1 |
| 9 | Tonvorrat-Begrenzung und Gewicht für Sprünge um die kleine None | Meshuggah | 1 |
| 9 | Formschema Aufbau → Plateau mit Dynamikkurve; Volume-Swell | Indie | 1 |
| 9 | Pivot-Puls-Prüfung bei Taktwechseln | Indie | 1 |

## 7. Offene Punkte

- Volltexte von Pieslak 2007 und Capuzzo 2018 lesen. Dafür müssen mtosmt.org und core.ac.uk im Netzwerk der Sitzung erlaubt sein, oder die PDFs werden lokal bereitgestellt. Danach R-M3, R-M8 und R-M9 verifizieren.
- Für Plini und MGF gibt es keine Tempo- oder Taktartzahlen aus Quellen. Möglicher Weg: eigene Auswertung lizenzfreier Lehrmaterialien oder offizieller Playthroughs (nur Kennzahlen, keine Noten übernehmen).
- Zur Lektion „5 game-changing techniques“ (Plini) und zur MusicRadar-Seite mit sechs Tipps (MGF) waren nur Auszüge sichtbar. Volltexte prüfen.
- Die Zuordnung „Meshuggah-Groove plus Pop-Akkorde“ zu Plini ist ungeklärt und wird nicht verwendet.

## 8. Übersicht

| Profil | Kernregeln | Fehlende Features | Quellenqualität |
|---|---|---|---|
| Meshuggah | 4/4-Plattform; Zyklen ungerader Länge (13/17/23/25 Einheiten) über Hypermeter, Schlusswiederholung passt an; Becken/Snare 4/4 (Snare Schlag 3), Kick unisono, Hi-Hat Achtel; ein Tonzentrum, Chromatik, lokrisch, kleine Sekunde, Sprünge um die kleine None, 2-Ton-Riffs; 8-Saiter einzelsaitig, Halbton tiefer bzw. Drop E | Seam „Fill“, Becken-/Hat-Raster getrennt, Tonvorrat-Limit, 8-Saiter-Tuning-Presets | stark (Pieslak, Capuzzo, Lucas, Bandinterviews); Volltexte hier nur als Auszug |
| Plini | Lydisch/Dorisch, Modus 4 von harmonisch Dur, später Chromatik; Terz-Tausch zu m(maj7) am Phrasenende; maj9 häufig; Begleitung zuerst, einfache Melodie zuletzt, Solo um den Grundton, Trick nur einmal; ungerade Gruppierungen; Tapping-Arpeggios auf Septakkorden; 7-Saiter | Akkordformen, Akkordfolgen, Arpeggio/Tapping-Textur, harmonisch-Dur-Modi, zweite Stimme, Abschnittstextur, Clean+FX | mittel (Interviews, Lektionen; keine Tempo-/Taktzahlen) |
| Manuel Gardner Fernandes | Perkussives Strumming mit Dead Notes (Flamenco-Ableitung, Plektrum), Beidhand-Dämpfung; Downpicking, Hybrid- und Selective Picking; Tapping entlang einer Akkordfolge; Tapping-Harmonics; Wechsel clean (*Gold*) und dunkel-heavy auf 8 Saiten | Strum-Event inkl. gedämpft, Strumming-Zellen, Akkordformen, Tapping-Arpeggio, Flageolett, Abschnittstextur, Clean-Sound | schwach bis mittel (Magazin-Auszüge; keine Tempo-/Tuningzahlen für Alben) |
| Indie/Atmosphäre | Math Rock: zyklische Grooves in wechselnden/ungeraden Takten mit Pivot-Puls; Post-Rock: Textur vor Riff, Klimax als Plateau am Ende; Midwest Emo: arpeggiert, „twinkly“, offene Tunings (FACGCE u. a.); Leersaiten-Drones, Melodie oben zuerst, Tapping mit LetRing, clean ohne Overdrive | Arpeggio/Drone, Top-Line-Voicing, offene Tuning-Presets, Akkordformen, Clean+Delay/Reverb, Swell, Aufbau→Plateau-Form, Pivot-Puls-Prüfung | mittel (Osborn/Chiu/Brachet zu Metrik und Form; Technik nur Wikipedia und Interviews) |
