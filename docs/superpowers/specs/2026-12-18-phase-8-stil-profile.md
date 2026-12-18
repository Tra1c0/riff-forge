# riff-forge Phase 8: Stil-Signaturen aus eigenen Tabs (Entwurf 2, wartet auf Abnahme)

Grundlagen:
- `../../research/2026-12-18-stil-profile-research.md` (Literatur zu Meshuggah, Plini, Unprocessed, Indie)
- zwei externe Forschungsberichte vom 18.12.2026 (Deep Research, liegen beim Autor; Kernaussagen hier übernommen)

Ergänzt das Design `2026-12-18-riff-forge-design.md`. Dessen Ziele und Anti-Ziele gelten weiter, mit den Änderungen
unter „Entscheidungen des Autors“.

## Absicht
Der Autor gibt der App Tabs der Künstler, deren Stil er will, sortiert nach Stil. Die App misst daraus die Signatur des
Spielstils und erzeugt neue Riffs in dieser Handschrift, ohne Originale nachzubauen. Wichtig ist Vielfalt. Nicht jeder
Stil ist komplex: Helle, leichte, einfache Stile dürfen keine Synkopen, ungeraden Pulse oder Techniken bekommen, die in
ihren Tabs nicht vorkommen. Vorbilder reichen von Meshuggah über Plini und Unprocessed (Manuel Gardner Fernandes:
melodisch und perkussiv in einem Stück) bis zu Indie, Math Rock und Midwest Emo mit Atmosphäre.

Erfolg heißt: Der Autor erkennt beim Hören die Richtung des Stils, kann das Riff spielen und würde es spielen. Kein Riff
ist eine Kopie eines Originals.

## Entscheidungen des Autors (18.12.2026)
- Import und Auswertung eigener Tab-Sammlungen sind erlaubt. Das hebt das Nicht-Ziel „kein Import“ und „kein
  Trainingsdatensatz“ aus dem Design von Version 1 für diesen Zweck auf.
- Quelle sind Tabs, die der Autor für sich herunterlädt, vor allem Songsterr-Exporte als PDF. Nach Stand des Autors
  erlaubt Songsterr die private Nutzung und verbietet die Veröffentlichung. Daher gilt:
  - Tabs liegen nur in `privat/korpus/<stil>/`.
  - Daraus berechnete Profile liegen nur in `privat/profile/`.
  - `privat/` steht in `.gitignore`. Ins öffentliche Repo kommen nur Code, das leere Profilformat, selbst komponierte
    Test-Riffs und die Literatur-Presets. Keine Tabs, keine Kennzahlen aus Tabs, keine N-Gramm-Listen.
- Ein Ordner ist ein Stil. Der Autor sortiert; die App trennt Stile nicht selbst.
- Bewertung bleibt das Hören des Autors. Die App misst, er entscheidet.

## Festgelegtes Wie (Claudes Entscheidungen, aus beiden Berichten)
- Kein neuronales Netz im Generator. Regeln plus Markov-Statistik niedriger Ordnung mit Nebenbedingungen nach Pachet &
  Roy. Beide Berichte: für 10 bis 50 Songs robuster und erklärbar. (gut gestützt)
- Determinismus und Erklärung bleiben: gleicher Seed, gleiches Profil, gleiche Version ergeben dasselbe Riff. Jede
  Zahl im Profil nennt die Songs, aus denen sie stammt.
- Zeitraster: 6720 Ticks pro Viertel statt 960. 6720 ist durch 3, 5 und 7 teilbar und deckt Triolen, Quintolen und
  Septolen auf allen üblichen Notenwerten exakt ab (960 ist nicht durch 7 teilbar). Ganze Zahlen bleiben, der Code
  bleibt gleich gebaut. Alte Projektdateien werden beim Laden umgerechnet (Ticks mal 7). Die Engine-Version steigt.

## Bausteine

### A. Ausdrucksmittel der Engine (Voraussetzung für alles Weitere)
Beide Berichte: Ohne diese Basis sieht der Analysator bei Plini, Unprocessed und Indie nichts.
- Akkordformen als Daten: sus2, sus4, add9, maj7, maj9, m7, m9, m(maj7), 7, Quartenakkord, offene Voicings mit
  Leersaiten.
- Akkordfolgen mit harmonischem Rhythmus.
- Texturen je Formteil: perkussiv (Chug, Palm-Mute, Dead Notes), Arpeggio (ein Akkordton je Anschlag, Let-Ring, Melodie
  oben), akkordisch (Strum, auch gedämpfter „Chick“), Tapping-Arpeggio, Drone, Lead-Linie.
- Artikulationen ergänzen: natürliche und getappte Flageoletts, Strum mit Richtung, Vibrato.
- Picking-Art als Merkmal: Downpicking, Wechselschlag, Hybrid, Selective Picking.
- Skalen ergänzen: Dur-Pentatonik, Modi von harmonisch Dur und melodisch Moll.
- Polymeter nach Lucas 2018 (Volltext geprüft): feste 4/4-Abschnitte von 8, 16, 24 oder 32 Takten, harter Schnitt
  des überlagerten Riffs an der Abschnittsgrenze, getrennte Ton- und Rhythmuszyklen (Isorhythmik), Rotation mit
  Dauer-Anker.
- Anzeige und Export tragen alles Neue (Akkordsymbole, neue Zeichen, mehrstimmige Akkorde in MusicXML und MIDI).

### B. Import
- Eigenes Kommandozeilen-Tool `riffimport` und dieselbe Funktion in der App.
- Primär: Songsterr-PDF. Geprüft am Beispiel: Vektor-PDF, Bundzahlen als immer gleiche Glyphen-Umrisse (exakt
  erkennbar), Taktnummern, Tempo, Abschnittsnamen, P.M. und Saitennamen als Text, Saiten, Hälse, Balken und Bögen als
  Linien. Schwierig und daher zuerst an mehreren Beispielen zu prüfen: Notenwerte, Pausen, Triolen, Taktwechsel,
  mehrstimmige Takte.
- Zusätzlich, wo vorhanden: Guitar Pro (.gp, .gp5) und MusicXML. Das Datenmodell wird dafür gebaut; PDF ist ein Weg
  dorthin.
- Prüfung beim Import, als Fehlerliste mit Takt und Saite: Taktlänge gegen Taktart, Bünde außerhalb des Griffbretts,
  unspielbare Griffe, unklare Zeichen. Eine falsche Bundzahl erkennt die Prüfung nicht; dafür hört der Autor nach.
- Nachbessern in der lesbaren Textdatei (`.rifftext`, eine Zeile je Takt) und erneut einlesen.
- Jede Datei trägt ein Qualitätskennzeichen: offiziell, von Hand geprüft, Community, KI-Tab. Die Statistik gewichtet
  danach.

### C. Analyse und Profil
- Riffs aus Songs lösen: Abschnittsnamen aus dem Tab, Wiederholungserkennung (mindestens zwei Vorkommen, auch
  verschoben oder transponiert), kompakte Länge. Soli, Fills und Übergänge kommen in eine Prüfansicht und zählen nicht
  ins Riff-Profil. Wiederholungen derselben Riff-Familie zählen einmal.
- Merkmale (12 bis 20 robuste Gruppen als Start):
  - Rhythmus: Zellen, Anschläge je Schlag, Pausen, Akzente, Palm-Mute-Muster, Synkopierung (LHL, WNBD), Tuplets,
    Zykluslänge, Gleichmäßigkeit der Takte.
  - Tonhöhe: Intervalle und Übergänge, Tonklassen zum Grundton, Kontur, Akkordtypen, Voicings, Arpeggio-Anteil.
  - Griffbrett und Technik: Stimmung, Lage, Saitensprünge, Lagenwechsel, Spannweite, Leersaiten, Techniken,
    Picking-Art.
  - Textur und Form: Textur je Teil, Riff-Länge, Wiederholung und Variation, Tempo, Taktarten.
  - „Unbekannt“ wird getrennt von „nicht vorhanden“ gespeichert.
- Riff-Arten innerhalb eines Stils: K-Medoids oder hierarchisches Clustering, kein K-Means. Gruppenzahl über Silhouette
  und Bootstrap-Stabilität. Gruppen aus 2 oder 3 Riffs sind nur Vorlagen, keine Statistik. Der Autor kann Gruppen
  benennen, zusammenlegen und trennen.
- Getrennte Achsen statt einem Regler: hell/dunkel, ruhig/energisch, einfach/verschachtelt, leicht/schwer zu spielen.
  „Hell“ hängt laut Forschung stärker am Register als an Dur/Moll; enge Intervalle unter etwa C3 klingen rau.
- Sättigung messen statt Mindestzahl raten: Kurve, wie stark sich Profil und Vokabular je weiterem Song ändern.

### D. Erzeugen
- Vokabular hart geschlossen: Techniken, Taktarten, Tonklassen und Rhythmuszellen nur, wenn sie in der gewählten
  Riff-Art vorkommen oder der Autor sie freischaltet. So bekommt ein leichter Stil keine fremden Synkopen.
- Übergänge geglättet: Neue Kombinationen bekannter Bausteine sind erlaubt (Rückfall auf kürzeren Kontext,
  Kneser-Ney-Glättung). Sonst entstünden nur Kopien.
- Harte Regeln vor der Auswahl: Taktlänge, Sperren, Stimmung, Spielbarkeit. Suche mit Rückverfolgung statt bloßem
  Würfeln und Verwerfen. Unlösbare Sperren werden gemeldet, nie heimlich gelockert.
- Schutz gegen Abkupfern direkt beim Erzeugen: keine längere zusammenhängende Folge aus dem Korpus, transpositions-
  unabhängig auf Intervall und Rhythmus (MaxOrder nach Papadopoulos, Roy & Pachet 2014). Dazu ein Ähnlichkeitstest gegen
  leicht veränderte Kopien. Grenzwerte sind Startwerte; ein rechtlich gültiger Grenzwert existiert nicht.
- Regler „Abstand“: auf Wunsch gezielt etwas außerhalb des Üblichen der Riff-Art suchen, damit Überraschung möglich
  bleibt.
- Die Literatur-Presets (Thrash, Slam, Djent und die Regeln aus der Stil-Research) bleiben als Startpunkte ohne Korpus.

### E. Bewertung
- Verteilungsvergleich je Riff-Art nach MGEval: überlappende Fläche und symmetrisierte KL-Divergenz, Jensen-Shannon für
  Kategorien. Einzelne Songs werden zurückgehalten und nur zum Prüfen benutzt.
- Vielfalt messen: Zu ähnliche erzeugte Riffs sind ein Warnzeichen.
- Blinder Hörvergleich in der App: erzeugte und echte Riffs mit gleichem Klang, zufällig gemischt, bewertet nach
  Stiltreue, Groove, Spielbarkeit, Eigenständigkeit und „würde ich spielen?“.

### F. Klang
- Clean-Stimme der Synth-Saite mit Hall und Delay; die Textur wählt verzerrt oder clean. Kein Ziel ist ein
  realistischer Klang.

## Nicht-Ziele (Phase 8)
- Kein neuronales Netz, keine Cloud-Dienste, keine Audio-LLMs als Messinstrument.
- Kein automatisches Herunterladen von Tabs (keine Downloader-Tools); der Autor lädt selbst herunter.
- Keine Veröffentlichung von Tabs oder daraus berechneten Daten.
- Audioanalyse (Demucs, Beat This!, Basic Pitch) erst später und nur als getrennt geprüfte Ergänzung.
- Keine eigene Notensatz- oder Tab-Bearbeitung über die Textdatei hinaus.

## Startwerte zum Kalibrieren (Vermutungen aus den Berichten, am Korpus prüfen)
- Markov-Ordnung 0 bis 2, höher nur bei besserem Ergebnis auf zurückgehaltenen Songs.
- Gruppenzahl je Stil höchstens min(6, Riffs/8); Bootstrap-Stabilität Jaccard ab 0,75.
- Glättung: 5 bis 20 Pseudobeobachtungen für das übergeordnete Modell.
- Kopierschutz: keine exakte Übernahme von mehr als 4 bis 6 aufeinanderfolgenden Intervall-Dauer-Paaren.
- Sättigung: drei Stufen zu je 5 Songs mit Jensen-Shannon unter 0,02 und keiner neuen stabilen Gruppe.
- 32 bis 128 Kandidaten je Erzeugungsversuch.

## Offene Punkte
- Wie zuverlässig Songsterr-PDFs Triolen, Pausen und Taktwechsel zeichnen: an 3 bis 5 Beispiel-PDFs prüfen (Meshuggah,
  Plini, ein leichter Indie-Song), bevor der Importer fertig gebaut wird.
- Volltexte Pieslak 2007 und Capuzzo 2018; Capuzzos Zykluszahlen aus dem SMT-Vortrag 2014 bestätigen.
- Keine belegten Tempo- und Taktartzahlen zu Plini und Unprocessed in der Literatur: Sie kommen aus dem Korpus.

## Reihenfolge
1. Zeitraster 6720 und Datenmodell (Akkorde, Texturen, Artikulationen, Picking, Herkunft und Qualität je Note).
2. PDF-Import mit Fehlerliste, an den Beispiel-PDFs des Autors; Guitar Pro und MusicXML, sobald Dateien vorliegen.
3. Ausdrucksmittel: Akkordfolgen, Texturen, Lucas-Polymeter, Anzeige und Export.
4. Analyse: Riff-Extraktion, Merkmale, Riff-Arten, Achsen, Sättigung.
5. Erzeugen aus Profil: Vokabular, Glättung, Suche, Kopierschutz, Abstand-Regler.
6. Bewertung und blinder Hörvergleich; Clean-Klang.
7. Hörprüfung durch den Autor.

Die Genre-Designs (eigenes Aussehen je Stil) folgen als Phase 9.
