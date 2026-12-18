# riff-forge Phase 8: Stil-Profile (Entwurf, wartet auf Abnahme)

Grundlage: `../../research/2026-12-18-stil-profile-research.md` (Quellen dort). Ergänzt das Design
`2026-12-18-riff-forge-design.md`; dessen Ziele, Nicht-Ziele und Anti-Ziele gelten weiter.

## Absicht
Der Autor will neben Genres konkrete Stile: Riffs, die nach bestimmten Künstlern klingen, und Riffs, die melodisch,
atmosphärisch und perkussiv zugleich sein können. Vorbilder: Meshuggah (Djent-Ursprung), Plini (instrumentaler Prog),
Manuel Gardner Fernandes von Unprocessed (melodisch und heavy in einem Stück), dazu Indie mit Atmosphäre (Math Rock,
Midwest Emo, Nähe zu Post-Rock). Erfolg heißt: Ein Gitarrist, der den Künstler kennt, erkennt die Richtung, ohne dass ein
Riff des Künstlers nachgebaut ist.

## Ziele
- Vier Stil-Profile als Preset-Dateien, in der Preset-Auswahl als eigene Gruppe „Stile“ neben „Genres“:
  „Im Stil von Meshuggah“, „Im Stil von Plini“, „Im Stil von Unprocessed“, „Indie / Atmosphäre“.
  Jeder Wert trägt eine Quelle oder ist als Praxis-Default markiert, wie bei den Genres.
- Textur je Formteil: Jeder Teil des Formschemas bekommt eine Textur. Damit entsteht „melodisch und perkussiv in einem
  Riff“ aus der Form, nicht aus Zufall. Texturen:
  1. Perkussiv: Chugs, Palm-Mute, Dead Notes, gedämpfte Anschläge (heutiges Verhalten).
  2. Arpeggio: ein Akkordton je Anschlag, Let-Ring, Melodie oben (Top-Line).
  3. Akkordisch: Anschlag über mehrere Saiten (Strum), auch gedämpft als perkussiver „Chick“.
  4. Tapping-Arpeggio: zweihändig entlang der Akkordfolge, Let-Ring.
- Akkordformen als Daten: sus2, sus4, add9, maj7, maj9, m7, m9, m(maj7), 7, Quartenakkord, dazu offene Voicings mit
  Leersaiten über den Griffbrett-Solver.
- Akkordfolgen: Ein Harmonie-Schritt erzeugt Akkorde mit harmonischem Rhythmus (je Takt oder halber Takt) aus dem Modus.
  Belegte Regeln aus der Research (z. B. Terz-Tausch zu m(maj7) am Phrasenende bei Plini) als benannte Regeln.
- Skalen ergänzen: Dur-Pentatonik, Modi von harmonisch Dur, Modi von melodisch Moll.
- Artikulationen ergänzen: Flageolett (natürlich), Strum mit Richtung und gedämpfter Variante.
- Stimmungen als Vorlagen mit Quelle: 8 Saiten (F und Drop E), offene Stimmungen aus dem Midwest Emo (z. B. FACGCE).
- Meshuggah genauer: Zyklus-Naht „Auffüllen bis zur Hypermeter-Grenze“, begrenzter Tonvorrat, Becken- und Hi-Hat-Raster
  getrennt im Drum-Guide (Snare auf Schlag 3 des 4/4).
- Klang: zweite Stimme „Clean“ der Synth-Saite mit Hall und Delay. Die Textur wählt den Klang (perkussiv: verzerrt,
  Arpeggio, Akkordisch und Tapping: clean). Im Audio-Dialog umschaltbar.
- Anzeige und Export tragen alles Neue: Akkordsymbole über der TAB, Flageolett- und Strum-Zeichen, MusicXML und MIDI mit
  mehrstimmigen Akkorden.
- Erklärung nennt Textur, Akkordfolge und die Regeln je Profil mit Quelle.

## Nicht-Ziele (Phase 8)
- Keine Riffs, Tabs oder Notenfolgen der Künstler im Repo, auch nicht als Referenz-Riffs. Referenz-Riffs werden wie
  bisher selbst komponiert und vom Autor abgehört.
- Keine zweite Melodie- oder Lead-Stimme, kein Solo-Generator (später).
- Keine Dynamikkurve und kein Formschema „Aufbau bis Plateau“ (Post-Rock, später).
- Kein realistischer Clean-Sound; Hall und Delay nur so weit, dass Arpeggien und Let-Ring hörbar zusammenklingen.

## Rahmenbedingungen
- Wie Version 1: lokal, offline, öffentliches Repo, Determinismus, Tests vor Code, Quelle je Wert.
- Profile mit schwacher Quellenlage (Plini, Unprocessed: keine Tempo- und Taktzahlen) bekommen ihre Zahlen als
  Praxis-Default aus selbst komponierten Referenz-Riffs. Die Erklärung zeigt das an.
- Offener Prüfschritt: Pieslak 2007 und Capuzzo 2018 sind nur als Auszug gelesen. Vor dem Meshuggah-Preset werden die
  Volltexte geprüft. Dafür stellt der Autor die PDFs in `privat/` bereit oder erlaubt die Hosts im Netzwerk der Sitzung.

## Reihenfolge (dem Planer überlassen, Vorschlag)
1. Datenmodell: Akkordformen, Skalen, Artikulationen, Textur, Stimmungsvorlagen.
2. Harmonie-Schritt (Akkordfolge) und Texturen (Arpeggio, Akkordisch, Tapping).
3. Klang Clean mit Hall und Delay.
4. Anzeige und Export der neuen Zeichen.
5. Profile mit Referenz-Riffs und Zielbereichen: Meshuggah, Plini, Unprocessed, Indie.
6. Hörprüfung durch den Autor.

Die Genre-Designs (eigenes Aussehen je Genre und Stil) folgen danach als Phase 9.
