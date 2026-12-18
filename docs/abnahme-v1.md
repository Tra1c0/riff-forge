# Abnahme Version 1

Diese Liste prüft, was nur ein Mensch beurteilen kann: Klang, Genre-Gefühl, Spielbarkeit und den Weg in die DAW.
Die automatischen Tests (427 auf Linux, Windows im CI) prüfen Regeln, Messwerte, Reproduzierbarkeit und Bedienung,
aber nicht, ob ein Riff gut klingt.

Hörbeispiele erzeugen: `build\Release\RiffAppTests.exe "[.samples]"`, Ausgabe in `build\samples\audio\`.

## 1. Referenz-Riffs (maßgeblich für die Zielbereiche)

Ohne eigenen Build: Das CI-Artefakt `hoerbeispiele` (GitHub Actions, Workflow „Build and test“) enthält alle WAV-Dateien.

Die 18 Referenz-Riffs hat ein KI-Agent komponiert. Aus ihnen stammen die Zielbereiche der Messwerte.

- [ ] `ref-thrash-1.wav` bis `ref-thrash-6.wav`: klingt jedes nach Thrash? Würdest du es spielen?
- [ ] `ref-slam-1.wav` bis `ref-slam-6.wav`: dasselbe für Slam
- [ ] `ref-djent-1.wav` bis `ref-djent-6.wav`: dasselbe für Djent

Durchgefallene Riffs mit Nummer notieren: ______________________

Fällt ein Referenz-Riff durch, werden Riff und Zielbereiche neu erstellt (Aufgabe P4.8). Erst danach gilt Version 1 als abgenommen.

## 2. Erzeugte Riffs

Je Preset zehnmal „Neu erzeugen“ drücken und anhören:

- [ ] Thrash: Ist das Genre erkennbar? Auf der eigenen Gitarre spielbar? Ist mindestens ein Riff dabei, das du spielen würdest?
- [ ] Slam: dasselbe
- [ ] Djent: dasselbe

## 3. Genre-Merkmale

- [ ] Djent: Hört man, wie die Drums im 4/4 gegen den Zyklus der Gitarre laufen?
- [ ] Slam: Hört man das Half-Time-Feel?
- [ ] Thrash: Stimmen die Gallops und die Anschlagsrichtung?

## 4. DAW und Notation

- [ ] „MIDI ziehen“ in Cubase: zwei Spuren (Gitarre, Drums), richtige Länge, richtiges Tempo
- [ ] MusicXML in MuseScore (falls installiert): Die TAB stimmt mit der App überein

## 5. Verständlichkeit

- [ ] Erklärung und Messwerte: Verstehst du, warum das Riff so ist?

## 6. Bedienung (nur auf einem echten Windows-PC möglich)

- [ ] Abspielen mit Loop und Metronom, Tempo ändern, Audiogerät wählen (auch ASIO, falls vorhanden)
- [ ] Projekt speichern, App neu starten, Projekt öffnen: dasselbe Riff
- [ ] Stimmung auf 8 Saiten stellen und erzeugen

## Bekannte offene Punkte

- Audio ist nur offline gerendert, nicht auf einem echten Gerät abgespielt. ASIO ist ungetestet.
- Einzelne Audioblöcke brauchten im Render-Test bis zu 20 % ihres Zeitbudgets, im Mittel unter 1 %. Auf einer geteilten
  Cloud-Maschine gemessen; vermutlich Planungsrauschen des Systems, nicht geprüft.
- Thrash- und Djent-Tempi, Stimmungen und der Djent-Akzent haben keine Quelle (Praxis-Default).
- Der Slam-Groove trifft 78,5 % statt etwa 80 %. Djent erzeugt fast nur Pedalton-Riffs.
- MusicXML ist nur auf Struktur geprüft, nicht gegen das Schema.
