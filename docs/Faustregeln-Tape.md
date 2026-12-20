# Faustregeln Tape — ChowTape-Bereiche und der KLANG-Tape-Bereich

Dieses Dokument fasst zusammen, wie die Tape-Regler in KLANG im Vergleich zum
ChowTape-Plugin (Jatin Chowdhury, `AnalogTapeModel`) dimensioniert sind, warum
die KLANG-Tape-Stufe auf den ersten Eindruck milder wirkt und wie man Drive
und Saturation hörbar einsetzt. Es ergänzt den Tape-Abschnitt im
[KLANG-Manual](KLANG-Manual.md).

---

## Kurzantwort

**ChowTape hat keine breiteren Regler.** Drive, Saturation und Bias sind dort
**genauso 0 … 1 normiert** wie in KLANG, und die Hysterese-Formeln sind 1:1
übernommen:

```text
M_s = 0.5 + 1.5 * (1 - sat)
a   = M_s / (0.01 + 6 * drive)
c   = sqrt(1 - width) - 0.01
```

Der Eindruck „zu mild“ kommt nicht von engeren Reglergrenzen, sondern von
**Default-Werten, Bias-Richtung und Signalpegel** in KLANG.

---

## Vergleich der Bereiche und Defaults

| Regler | ChowTape | KLANG | Anmerkung |
|---|---|---|---|
| **Drive** | `0 … 1`, Default `0.5` | `0.2 … 1`, Default `0.5` (Init-Preset: `0.2`) | KLANG floor at 0.2 keeps the signal audible |
| **Saturation** | `0 … 1`, Default `0.5` | `0 … 1`, Default `0.25` | **KLANG-Default ist deutlich milder**; `0` schaltet die Hysterese in KLANG komplett auf Bypass |
| **Bias** | `0 … 1`, Default `0.5`; **0 = weiteste Schleife**, 1 = engste | `0 … 1`, Default `0.0`; **0 = engste/clean**, 1 = weiteste | **Bedeutung invertiert!** KLANG `0.5` entspricht ChowTape `0.5`; KLANG `0.0` entspricht ChowTape `1.0` |
| **Input Gain** | `−30 … +6 dB`, Default `0 dB` | `−20 … +20 dB`, Default `0 dB` | KLANG kann positiv **weiter** aussteuern |
| **Output Gain** | `−30 … +30 dB`, Default `0 dB` | `−15 … +45 dB` (Anzeige `−30 … +30 dB`), Default `+15 dB` | KLANG tickt hier anders (Presets nutzen oft `+4 … +15 dB`); Anzeige relativ zum +15-dB-Nullpunkt |

ChowTape selbst startet also mit **Drive 0.5 / Saturation 0.5 / Bias 0.5**
(mittlere Sättigung, mittlere Schleifenbreite), während die KLANG-Factory-
Presets überwiegend **Drive 0.2–0.5 / Saturation 0.25 / Bias 0–0.5** verwenden.
Bei KLANG-Default `Bias = 0` ist die Schleife am engsten (clean), und
`Saturation = 0.25` bedeutet `M_s = 1.625` gegenüber `1.25` bei ChowTape — das
Signal muss also deutlich höher ausgesteuert werden, bevor die Hysterese
sichtbar zupackt. Das erklärt den milden Eindruck sehr gut.

---

## Warum es auch sonst milder wirken kann

- **ChowTape hat mehr Stufen um die Hysterese herum** (Input-Filter, Tone/EQ,
  Compression, Chew/Degrade). Deren Klangfärbung und Pegel-Gain-Staging fehlen
  in der KLANG-Tape-Stufe — es gibt nur Hysterese, Speed-Loss, 7-kHz-Shelf und
  Wow/Flutter.
- **KLANGs Tape-Output-Default `+15 dB`** (Regler-/Host-Anzeige `0 dB`)
  kann den Eindruck verwischen: Die
  Stufe macht insgesamt lauter, und ohne Pegelabgleich klingt „mehr Output“
  nicht automatisch nach „mehr Sättigung“.
- **Das Manual ist an einer Stelle irreführend:** Bei „Hot/compressed“ steht
  `Saturation 0.1–0.2` — laut Formel ist `Saturation` aber umso stärker, **je
  höher** der Wert ist (`M_s` sinkt von `2.0` bei 0 auf `0.5` bei 1). Für mehr
  Sättigung also `Saturation` **erhöhen**, nicht senken.

---

## Die Bandbreite voll ausnutzen

Die Regler können in KLANG genauso extrem wie in ChowTape — man muss nur die
Defaults verlassen und ggf. den Input Gain nutzen:

| Ziel | Drive | Saturation | Bias | Input | Output |
|---|---|---|---|---|---|
| **ChowTape-ähnlicher Default** | 0.5 | 0.5 | 0.5 | 0 dB | Pegel angleichen |
| **Hörbare Sättigung / Glue** | 0.7–0.9 | 0.5–0.7 | 0.4–0.6 | 0 … +3 dB | so trimmen, dass es nicht lauter wird |
| **Deutlich old tape** | 0.8–1.0 | 0.7–0.9 | 0.7–0.9 | 0 … +6 dB | Pegel abgleichen |
| **Extrem / fast Fuzz** | 1.0 | 1.0 | 1.0 | +10 … +15 dB | stark absenken |

### Faustregeln

- **Drive** verändert die Nichtlinearität selbst (Faktor 6 im Nenner von `a`),
  **Saturation** senkt die Sättigungsgrenze `M_s`, **Bias** öffnet die
  Hysterese-Schleife (in KLANG: höher = mehr Charakter).
- Wenn Drive/Saturation allein nicht reichen: **Tape Input Gain** hochziehen —
  das ist der eigentliche „Drive in die Hysterese“-Regler (in KLANG bis
  +20 dB, in ChowTape nur bis +6 dB). Der Delay-/Loss-Pfad bleibt davon
  unberührt.
- Immer mit **COMP/ER aus und Ausgangspegel angeglichen** vergleichen, sonst
  täuscht der Lautheitsunterschied.
- Bei extremen Einstellungen arbeitet KLANG fest mit **2× Oversampling**
  (ChowTape erlaubt höhere Faktoren); zu viel Drive/Sat kann dann eher
  rau/aliasen als „weich“ klingen.
