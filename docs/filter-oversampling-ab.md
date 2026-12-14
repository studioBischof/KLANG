# Filter-Oversampling: A/B-Messungen

## Frage

Bringt das 2×-Oversampling der nichtlinearen Filter einen messbaren Vorteil –
und woran würde man erkennen, dass es *schlechter* klingt als ohne?

Die Tests laufen ausschließlich über `KLANGRender` (offline, 48 kHz, 24 Bit),
**nicht** über den `KLANG_CRT`-Build. Es wird kein VST3 gebaut oder deployt.

## Test-Hooks

In `src/PluginProcessor.cpp`, nur für die Offline-Diagnose:

| Variable | Wirkung |
|---|---|
| `KLANG_NO_FILTER_OS=1` | schaltet das Filter-Oversampling ab |
| `KLANG_FORCE_FILTER_OS=1` | erzwingt es auch für lineare Filter |
| `KLANG_OS_PASSTHROUGH=1` | ersetzt den Filter durch eine Wire-Verbindung |
| `KLANG_FILTER_TEST_HZ=<Hz>` | ersetzt Oszillator + Noise durch einen Sinus |

Damit lässt sich der Oversampling-Mantel getrennt vom Filter vermessen.

## 1. Mantel allein (lineares Pass-through, Sinus)

Filter: `KLANG_OS_PASSTHROUGH=1`, Cascade Standard, Sinus 0.9, Pegel im
Steady-State 0.3–0.9 s. Verhältnis OS/ohne OS:

| Frequenz | OS/ohne OS |
|---:|---:|
| 100 Hz | 0,00 dB |
| 1 kHz | 0,00 dB |
| 4 kHz | −0,01 dB |
| 6 kHz | +0,02 dB |
| 8 kHz | −0,33 dB |
| 10 kHz | 0,00 dB |
| 12 kHz | +0,33 dB |
| 16 kHz | −0,05 dB |
| 19,5 kHz | 0,00 dB |

**Ergebnis:** Der Polyphase-IIR-Halfband-Mantel ist von 100 Hz bis 19,5 kHz
innerhalb von ±0,35 dB transparent. Kein hörbarer Höhenverlust, kein
Pegelverlust. Die Latenz beträgt 4 Samples (Kreuzkorrelation OS/ohne OS).

## 2. Alias-Gewinn pro Modell

Saw-Quelle, Energie zwischen den Harmonischen (Inter-Harmonic) relativ zur
Harmonischen-Energie; positiver Wert = OS reduziert das Aliasing.

Drei Einstellungen:

- **A:** Note 84, Cutoff 2 kHz, Resonanz 0,9, Drive 100
- **B:** Note 96, Cutoff 8 kHz, Resonanz 0,5, Drive 50
- **C:** Note 72, Cutoff 1 kHz, Resonanz 0,95, Drive 100

| Modell | A | B | C |
|---|---:|---:|---:|
| K35 LP | **+7,3 dB** | **+7,3 dB** | +0,9 dB |
| Diode | −0,0 | +0,4 | −0,1 |
| OB-Xd 24 dB | −0,2 | +0,8 | −0,0 |
| Xpander LP4 | −0,2 | +0,8 | −0,0 |
| Cascade „Driven“ | 0,0 | +0,5 | 0,0 |
| Vintage Ladder Type 3 | −0,4 | +0,9 | −0,3 |

**Ergebnis:** Nur **K35** zeigt einen robusten, deutlichen Alias-Gewinn
(7 dB in zwei von drei Extremfällen). Bei Diode, OB-Xd, Xpander, Cascade
„Driven“ und Vintage Type 3 liegt der Unterschied bei ≤ 1 dB – im Bereich der
Messunsicherheit. Bei diesen Modellen kostet 2× also vor allem CPU.

Gegenprobe mit einem **reinen Sinus** (2093 Hz, Drive 100): K35 verbessert das
Inter-Harmonic-Verhältnis von −36,3 dB auf −50,5 dB (≈ +14 dB), während die
3. Harmonische praktisch gleich bleibt (−16,3 → −16,7 dB). Das Oversampling
entfernt bei K35 also Alias, nicht die gewollte Verzerrung. Diode, OB-Xd,
Xpander und Cascade Driven bleiben im Sinus-Test unverändert.

Pegel (RMS) ändert sich durch das OS praktisch nicht: K35 −0,09 dB,
Diode +0,05 dB, OB-Xd −0,04 dB, Cascade −0,03 dB.

## 3. CPU (offline, 24 Stimmen, 2 s Audio, inkl. Prozessstart)

| Fall | ohne OS | mit OS | Differenz |
|---|---:|---:|---:|
| K35 | 648 ms | 762 ms | +17,6 % |
| Cascade linear (erzwungen) | 557 ms | 707 ms | +26,9 % |

Die Werte sind relativ zu lesen; Prozessstart und WAV-Schreiben sind enthalten.
Im Host bei 24 Stimmen + Unison muss separat gemessen werden.

## 4. Wann ist 2× „schlechter“?

Aus diesen Messungen folgt **nicht**, dass der Mantel schlechter klingt: Er ist
pegelneutral und im Hörbereich flach. „Schlechter“ kann nur aus drei Richtungen
kommen:

1. **Klangcharakter:** Aliasing ist bei manchen Modellen Teil des gewünschten
   „Grit“. Wenn 2× das Aliasing entfernt, klingt der Filter sauberer, aber
   weniger aggressiv – eine Geschmacksfrage, kein Messfehler.
2. **Subjektiv/BLIND:** Pegelangeglichene ABX-Tests müssten zeigen, ob die
   saubere Version bevorzugt wird. Das steht noch aus.
3. **Betrieb:** +18–27 % CPU und 4 Samples Latenz ohne PDC. Bei vielen Stimmen
   können Dropouts oder Phasenversatz in paralleler Verarbeitung entstehen.

Für Modelle ohne messbaren Alias-Gewinn (Diode, OB-Xd, Xpander, Cascade,
Vintage Type 3) ist 2× derzeit **Kosten ohne messbaren Nutzen** – das ist der
einzige belastbare „schlechter“-Befund.

## 5. Entscheidung

Nach den Messungen und dem Blindtest:

- **K35 LP/HP:** 2× bleibt aktiv. Der Alias-Gewinn ist reproduzierbar
  (7 dB Saw, 14 dB Sinus), auch wenn er subjektiv nicht stark auffällt.
- **Diode, OB-Xd, Xpander, Cascade, Vintage Type 3:** **kein** Oversampling
  mehr. Kein messbarer Alias-Gewinn, subjektiv höchstens minimal; die
  CPU-Kosten (+18–27 %) und 4 Samples Latenz lohnen sich dort nicht.
- Damit gibt es auch keinen „HQ“-Schalter für die übrigen Modelle; die
  Test-Hooks (`KLANG_FORCE_FILTER_OS`) bleiben nur für Diagnosezwecke.
- **Latenz:** 4 Samples im K35-Pfad; entweder als PDC melden oder
  dokumentieren, dass der Filterpfad keine parallele trockene Referenz hat.

Umsetzung: `filterNeedsOversampling()` gibt nur noch für
`fut_k35_lp`/`fut_k35_hp` true zurück.

## 6. Subjektiver Blindtest (musikalische Quellen)

Setup: 7 Paare, OS vs. kein OS, pegelangeglichen, Latenz ausgerichtet, A/B
randomisiert. Quellen: Flöte/K35, Harmonium/Diode, Pad/OB-Xd, Brass/Cascade
Driven, Pluck/Vintage Type 3, Selbstoszillation/K35, lineares Cascade als
Control. Eine Hörerin/ein Hörer, Confidence überwiegend 3/5.

| Paar | Quelle | A war | Präferenz |
|---|---|---|---|
| 01 | Flöte / K35 | OS | kein Unterschied |
| 02 | Harmonium / Diode | kein OS | kein Unterschied |
| 03 | Pad / OB-Xd | kein OS | kein Unterschied |
| 04 | Brass / Cascade Driven | OS | **A (leicht)** |
| 05 | Pluck / Vintage Type 3 | OS | **A (leicht)** |
| 06 | Selbstoszillation / K35 | kein OS | kein Unterschied |
| 07 | Control / lineares Cascade | kein OS | kein Unterschied |

**Auswertung:** Zwei von sieben Paaren gingen minimal in Richtung OS
(Cascade Driven, Vintage Type 3); bei K35 – dem Modell mit dem größten
messbaren Alias-Gewinn – gab es keinen Unterschied, ebenso wenig beim
Control-Paar (gute Validierung der Pegelung). Die Präferenzen waren als
„ganz minimal“ und mit Confidence 3/5 beschrieben. Das ist zu schwach für
einen Default; ein Zufallstreffer ist nicht auszuschließen.

**Konsequenz:** Der technische Alias-Gewinn bei K35 überträgt sich auf
musikalischem Material nicht in eine deutliche Präferenz. Für die übrigen
Modelle war der Effekt noch schwächer. Deshalb bleibt 2× nur bei K35 aktiv;
die anderen Modelle laufen wieder auf Hostrate.

## 7. Offene Punkte

- ~~Blindvergleich mit pegelangeglichenen Ausschnitten~~ – erledigt, siehe
  Abschnitt 6 (eine Hörerin/ein Hörer).
- Wiederholung des fokussierten ABX für Cascade Driven / Vintage Type 3, um
  die minimalen Präferenzen zu bestätigen oder zu verwerfen.
- Weitere Cutoff/Resonanz-Kombinationen, besonders Diode und OB-Xd bei
  Cutoff > 10 kHz.
- CPU im Host (24 Stimmen, Unison, mehrere Instanzen).
- Prüfen, ob der Alias-Messwert bei den nichtlinearen Modellen von der
  Oszillatorquelle dominiert wird; ein reiner Sinus mit höherer Amplitude und
  ein Zwei-Ton-IMD-Test wären die nächste Stufe.

## Reproduktion

```powershell
# Mantel: Sinus durch Wire-Filter, OS an/aus
$env:KLANG_OS_PASSTHROUGH="1"; $env:KLANG_FILTER_TEST_HZ="1000"
$env:KLANG_FORCE_FILTER_OS="1"   # OS-Variante
# ... KLANGRender <cutoff> <res> ... 10 0 0 1 .3 .2 1 1 0 0 0 3 0 0 100 0

# Alias: Saw, K35, OS an/aus
$env:KLANG_FILTER_TEST_HZ=""     # entfernen
$env:KLANG_NO_FILTER_OS="1"      # ohne OS
```
