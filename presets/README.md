# Presets

Ein Genre ist eine JSON-Datei in `genres/`. Neue Genres brauchen keinen Code.

## Aufbau

| Schlüssel | Inhalt |
|---|---|
| `format`, `version`, `id`, `name` | `riff-forge-preset`, `1`, Kennung aus `a-z 0-9 -`, Anzeigename |
| `params` | Abweichungen von den Programm-Defaults, Schlüssel als Pfad, z. B. `rhythm.grid` |
| `tempoRange` | sinnvoller Tempobereich `[von, bis]` in BPM |
| `riffTypeWeights` | je Time Feel die Gewichte der Riff-Typen |
| `schemaWeights` | Gewichte der Schemata (`AAPrime`, `AAAB`, `ABB`, `Sequence`, `Loop`) |
| `cells` | Rhythmuszellen mit `id`, `tokens`, `types`, `class`, `weight`, `source` |
| `targets` | Zielbereiche der Messwerte `[von, bis]` (optional) |

## Werte und Quellen

Jeder Wert ist ein Objekt: `{ "value": 180, "source": "PRAXIS", "basis": "S-GARZA2021", "note": "..." }`.

- `value`: der Wert. `source` (Pflicht): Kürzel aus `sources.json` oder ein Kennzeichen.
- `basis` (optional): Quelle der Regel, wenn nur die Zahl gesetzt ist. `note` (optional): freier Text.
- `PRAXIS`: gesetzter Praxiswert ohne Beleg. `PRAXIS-REF`: an den Referenz-Riffs in `tests/reference` gemessen oder nachgestellt. `DEF`: Definition ohne Ermessen.

Ein Wert ohne bekannte Quelle ist ein Ladefehler. Die Meldung nennt den Pfad.

## Tokens für Zellen

`4` Viertel, `8` Achtel, `16` Sechzehntel, `8d` punktiert, `8t` Triole, `r8` Pause, `8>` mit Akzent. Beispiel Gallop: `["8", "16", "16"]`.

`class` ist `straight`, `gallop`, `tremolo`, `break`, `long` oder `sync`. `types` nennt die Riff-Typen, in denen die Zelle vorkommt.

## Eigenes Preset

1. Eine Datei aus `genres/` kopieren, `id` und `name` ändern.
2. Werte anpassen, eigene Werte mit `PRAXIS` kennzeichnen.
3. Prüfen: `riffcli gen --preset presets/genres/<id>.json --seed 1`.
4. In der App „Presets neu laden“ wählen (kommt mit der Oberfläche).
