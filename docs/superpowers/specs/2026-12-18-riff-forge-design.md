# riff-forge: Design (abgenommen 18.12.2026)

Grundlage: `../../research/2026-12-18-riff-generator-research.md` (Quellen dort).

## Absicht
Eine lokale Windows-App, die Gitarrenriffs mit echter Riffing-Logik erzeugt. Nichts wird geraten: Jede Entscheidung folgt benannten Regeln aus Musiktheorie und Genre-Praxis und lässt sich erklären und reproduzieren. Der Autor will Riffs als Ideenquelle für eigene Songs, die er in Cubase weiterverarbeitet. Erfolg heißt: Ein Gitarrist erkennt das Genre, kann das Riff spielen und würde es spielen wollen.

## Ziele
- Drei getrennte Teile, einzeln nutzbar:
  1. Rhythmus-Generierung (nur Anschlagsmuster, Längen, Pausen, Artikulation).
  2. Tonhöhen-Generierung (Melodie, Powerchords, Pedal) auf festem Raster.
  3. Kopplung in beide Richtungen: Rhythmus festhalten und passende Töne erzeugen, oder Töne festhalten und passenden Rhythmus erzeugen.
- Echte Riffing-Logik als Hierarchie: Time Feel/Metrik -> Riff-Typ -> Rhythmuszelle -> benannte Transformationen -> Tonhöhen (Pedal, Intervallsprache, Motivoperatoren, metrisches Gewicht) -> Griffbrett-Solver -> Riff-/Modulform.
- Breite Genreliste als Presets: Heavy Metal, Thrash, Death, Brutal Death/Slam, Black, Doom, Deathcore, Metalcore, Djent/Prog, Nu Metal, Hardcore Punk, Punk, Rock, Blues, Funk, Math Rock, Post-Rock. Jedes Preset ist eine editierbare Datei mit Quellenangabe je Wert; unbelegte Werte sind als Praxis-Default markiert.
- Voll anpassbar: alle Parameter aus Research Abschnitt 7; Genre-Preset setzt nur Defaults.
- Reproduzierbar: gleicher Seed + gleiche Parameter = identisches Ergebnis. Teile sperren (Lock) und gezielt neu erzeugen (nur Rhythmus, nur Töne, nur ein Takt).
- Variation als kleine, benannte, umkehrbare Operatoren (Sioros-Verschiebung, Rotation, Displacement, Sequenz, Umkehrung, Krebs, Augmentation, Fragmentierung), keine Neuwürfelung.
- Gitarre 6, 7 und 8 Saiten, freie Stimmungen, spielbarer Fingersatz (TAB).
- Drum-Guide-Spur: einfaches Kick/Snare/Hi-Hat-Muster nach Time Feel, damit Half-/Double-Time hörbar wird. Kein eigener Drum-Generator.
- Präzise Wiedergabe (sample-genau) mit Metronom, Loop, Tempo. Klang: physikalisch modellierte gezupfte Saite (Karplus-Strong-Familie) mit Palm-Mute und einfacher Verzerrung, Drum-Guide synthetisiert. Keine Samples, keine Lizenzfragen. (Entscheidung Autor)
- Export: MIDI (Gitarre + Drum-Guide, getrennte Spuren), MusicXML mit TAB, ASCII-TAB. Drag-and-drop einer MIDI-Datei nach Cubase. Guitar Pro (.gp) erst später, wenn gegen Guitar Pro prüfbar (dort nicht installiert). (Entscheidung Autor)
- Quelle des festgehaltenen Teils in der Kopplung: ein erzeugtes Riff, dessen Rhythmus oder Töne gesperrt werden. Kein Import und keine Freihand-Eingabe in Version 1. (Entscheidung Autor)
- Version 1 = drei Genres in voller Tiefe: Thrash, Brutal Death/Slam (mit Breakdowns), Djent/Prog (mit Polymeter/Hypermeter). Alle drei Modi, Griffbrett-Solver, Drum-Guide, MIDI/MusicXML/ASCII-Export, Messwerte, Erklärung. Die übrigen 14 Genres folgen als Presets in späteren Phasen; die Engine muss sie ohne Umbau aufnehmen können. (Entscheidung Autor)
- Spielbarkeit: Grenzen (Spannweite, maximale Lage, Downpicking-Tempo, Lagewechsel pro Takt) sind Parameter mit konservativen Defaults; das Spielniveau des Nutzers ist einstellbar. (Claudes Entscheidung)
- Bewertung: App zeigt Messwerte gegen Genre-Zielbereiche; musikalisch abgenommen wird durch die Hörprüfung des Autors. Kein eingebauter A/B-Hörtest in Version 1. Zielbereiche je Genre legt der Plan aus Research und Referenz-Riffs fest, die selbst geschrieben werden (keine fremden Tabs im Repo). (Claudes Entscheidung)
- Erklärung je Riff: welche Regeln, Schema und Operatoren benutzt wurden.
- Messwerte je Riff (Synkopierung LHL/WNBD, IOI-Entropie, Pitch-Class-Entropie, Groove-Konsistenz, Spielbarkeitskosten) gegen Genre-Zielbereiche.

## Nicht-Ziele
- Kein Bass, keine eigenen Drum-Kompositionen, keine Gesangsmelodien.
- Kein ML-Modell und kein Trainingsdatensatz (DadaGP nur Forschung).
- Kein vollständiger Notensatz-Editor; Anzeige ist TAB mit Rhythmus-Notation, Bearbeitung beschränkt auf Sperren, Neu-Erzeugen und einfache Zellbearbeitung.
- Kein realistischer Gitarrensound als Ziel; Klang kommt in Cubase.
- Kein Plugin in Version 1 (Architektur lässt VST3 später zu).
- Keine Netzwerkverbindung, keine Telemetrie.

## Anti-Ziele (Fehlschlag, auch wenn es technisch läuft)
- Riffs klingen nach zufälligen Noten in einer Skala.
- Unspielbare Griffe oder Downpicking über realistischem Tempo.
- Genre-Presets mit erfundenen Werten ohne Kennzeichnung.
- Polymeter/Djent ohne hörbare Verankerung.
- Gleicher Seed liefert unterschiedliche Ergebnisse.

## Rahmenbedingungen
- Lokal, offline, Windows 11 x64.
- Repo öffentlich (wie die anderen Repos des Autors): nur erfundene Testdaten, keine persönlichen Daten; `privat/` in .gitignore.
- Lizenzen: nur Bausteine mit klarer, freier Lizenz; Samples nur CC0 oder gleichwertig.
- Vorhandene Toolchain nutzen (strata): Visual Studio 2022, CMake 4.4, JUCE 9.0.7 und Catch2 per CMake geholt, C++20.

## Ansätze
1. **C++20 + JUCE 9, nativ (gewählt).** Generator-Kern als reine C++-Bibliothek ohne JUCE (wie `strata_core`), App als JUCE-Standalone. Vorteile: nativ, schnell, sample-genaue Wiedergabe mit ASIO, gleiche Toolchain und Muster wie strata, später als VST3/MIDI-Plugin in Cubase möglich. Nachteil: TAB-Anzeige und GP-Export selbst bauen.
2. **TypeScript + alphaTab in Electron.** Fertige TAB-/Noten-Anzeige und Wiedergabe, aber nicht nativ, Web-Schicht, ~150 MB, ungenauere Audio-Zeit. Verworfen: Der Autor will nativ und höchste Präzision.
3. **C#/.NET (WPF) + DryWetMIDI.** Nativ, aber keine vorhandene Toolchain-Erfahrung im Umfeld, TAB und Audio ebenfalls selbst gebaut, Audio-Latenz unter Windows schwächer als JUCE/ASIO. Verworfen.
Der Autor hat die Wahl der Bauweise an Claude übergeben ("schnell, zuverlässig, nativ, höchste Präzision, auf Vorhandenem aufbauen, wenig Aufwand, kaum Kompromisse").

## Festgelegtes Wie (Claudes Entscheidungen)
- Zwei Schichten: `riffcore` (reines C++20, deterministisch, eigener PRNG mit festem Algorithmus statt `std::`-Verteilungen, da diese nicht plattformstabil sind) und `app` (JUCE: UI, Audio, Export, Dateien).
- Ein internes Datenmodell (Riff: Takte, Ereignisse mit Onset in Ticks, Dauer, Tonhöhe(n), Saite/Bund, Artikulation; Metadaten: Seed, Parameter, Erklärung). Exporte lesen nur dieses Modell.
- Genre-Presets als JSON-Dateien im Repo, mit Quellenfeld je Wert.
- Wiedergabe: Synth-Saite und synthetische Drums (siehe Ziele); Lautstärke, Metronom, Loop.
- Kein Code aus strata übernehmen; nur Toolchain, CMake-Presets und Teststil als Vorbild. Damit ist die Lizenz frei wählbar. (Claudes Entscheidung)
- Tests: Catch2, Golden-Tests (Seed -> erwartetes Riff), Eigenschaftstests (Spielbarkeit, Takt-Summen, Determinismus), Metrik-Tests gegen Genre-Zielbereiche.
- Projektdatei: eigenes JSON-Format (Parameter + Seed + Sperren + Ergebnis).

## Dem Planer überlassen
- Konkrete Algorithmen und Gewichte je Stufe, Reihenfolge der Phasen.
- Genaue UI-Aufteilung (der Autor prüft sie vor dem Bauen; UI wird vor "fertig" mit Impeccable geprüft).
- MusicXML-TAB-Kompatibilität: prüfbar gegen MuseScore (kostenlos, offiziell), falls der Autor der Installation zustimmt.
- Reihenfolge, in der die 14 weiteren Genres nach Version 1 kommen.

## Entschieden nach Abnahme (18.12.2026)
- Öffentliches GitHub-Repo `riff-forge`.
- Lizenz: MIT.
