# KLANG — Konzept: Einheitliche Werteanzeige

Stand: 27.12.2026, **umgesetzt 28.12.2026** in
`shared/core/ParameterFormatting.h` + `MacroSixKnob` (`shared/core/ui/PolyWidgets.h`).
Entscheidungen aus dem Design-Review vom 27.12.2026 sind eingearbeitet:
**keine Prozentdarstellung im UI**, **rein numerische Werte mit Einheit wo
sinnvoll**, **Nachkommastellen aus der tatsächlich erreichbaren Feinheit**.
Editor und Host/DAW nutzen `formatValue`/`parseValue`; die kompakten
Center-Readouts für Coarse/Fine/Bend nutzen `formatValueCompact` (ohne Einheit,
Host behält `st`/`ct`). Tabellen- und Roundtrip-Tests liegen in
`src/UnitTests.cpp` (`testParameterFormatting`).

## 1. Ist-Befund (Kurzfassung)

Es gibt aktuell **zwei unabhängige Formatter**:

- Host/DAW: `shared/core/ParameterFormatting.h` (`formatValue`/`parseValue`,
  verwendet von `PolyFloatParameter`)
- Editor: `MacroSixSlider::getTextFromValue` (`shared/core/UiTheme.h`) plus
  zahlreiche Sonderfälle/Overrides in `shared/core/ui/PolyWidgets.h`

Abweichungen (Auswahl):

| Parameter | Host | Editor aktuell |
|---|---|---|
| `cutoff` | `12000 Hz` | normalisiert 0..100 mit 2 Dezimalen |
| `drive` | `9.0 dB` | Rohwert 0..100 (`50`) |
| `ampVolume` | `0.0 dB` / `-60.0 dB` | linearer Prozentwert 0..100 (`50`) |
| `flutterRate` | logarithmisch gemappte Hz (`0.79 Hz`) | Rohwert 0..1 (`0.30`) |
| `irMix` | `10` | `10.0 %` |
| `spread` | `25` | `25.0` |
| `lfoRate`/`wowRate` | mit `Hz` | ohne Einheit |
| `compThr`/`compAttack`/`compRelease` | mit `dB`/`ms` | ohne Einheit |
| `tuning`/`fineTuning`/`bendRange` | `st`/`ct`/`st` | Integer ohne Einheit |
| `harmonics`/`timbre`/`morph`/`color` | Rohwert 0..1/-1..1 (3 Dezimalen) | genauso roh |
| Envelope-Zeiten | normalisiert 0..100 | normalisiert 0..100 |
| `seqStep1..5` | 3 Dezimalen | 1 Dezimal |

## 2. Grundregeln (Entscheidung)

1. **Ein Parameter = eine Anzeige.** UI und Host/Automation verwenden dieselbe
   zentrale Formatierfunktion (`formatValue`/`parseValue`).
2. **Rein numerischer Wert statt Prozent.**
   - Es gibt **kein `%`-Zeichen und keine Prozent-Skalierung** mehr in der
     Anzeige.
   - Dimensionslose kontinuierliche Parameter werden als **normierte reine
     Zahlen** dargestellt:
     - unipolar/0..1-Parameter: `0.000` … `1.000`
     - bipolar/-1..+1-Parameter: `-1.000` … `+1.000` (mit `+` bei positiven
       Werten)
   - Bisherige 0..100-Parameter (`modAmount`, `lfoAmount`, `seqStep`,
     `drive`, …) werden auf ihre natürliche Einheit oder auf 0..1/-1..+1
     abgebildet (siehe Tabelle).
3. **Einheit wo fachlich sinnvoll:**
   - **dB** für alle Pegel/Verstärkungen (inkl. Vorzeichen bei positiven Werten)
   - **Hz / kHz** für Frequenzen und Raten
   - **ms / s** für Zeiten
   - **st / ct** für Tonhöhe/Detune
   - **:1** für Kompressor-Ratio
   - Diskrete Zähler (`VOICES`, `UNISON`, `SEQ RANGE`) bleiben ganze Zahlen.
4. **Nachkommastellen = Auflösung der feinsten Regelung.**
   - Bestimmt wird die kleinste Wertänderung, die im **Feinmodus**
     (Shift/Rechtsklick-Drag bzw. Pfeiltasten-Feinschritt) überhaupt eine
     sichtbare Änderung erzeugen kann — aus Parameter-`interval` bzw. dem
     feinsten Drag-Schritt (normal 180 px, fein ×4 = 720 px Vollausschlag).
   - So viele Dezimalstellen, wie nötig sind, um diesen kleinsten Schritt
     abzubilden; **keine zusätzlichen Null-Nachkommastellen**, die sich im
     Feinmodus nicht ändern können. Obergrenze: 3 Dezimalen.
   - Beispiele:
     - `0..1` mit Schritt `0.001` → 3 Dezimalen (`0.001`)
     - `-1..+1` mit Schritt `0.001` → 3 Dezimalen (`+0.001`)
     - `±100` mit Schritt `1`, auf ±1 abgebildet (Schritt `0.01`) → 2 Dezimalen
     - `0..100` mit Schritt `0.1`, auf 0..1 abgebildet (Schritt `0.001`) → 3 Dezimalen
     - Master-Gain `-60..+12 dB`, Schritt `0.1 dB` → 1 Dezimal
     - Filter-Drive `0..100` mit Schritt `1` → `0.18 dB`/Schritt → 2 Dezimalen
     - `ampVolume` linear `0..2`, Schritt `0.001` (um 1.0 ≈ `0.01 dB`) → 2 Dezimalen
     - LFO-Rate `0.01..50 Hz`, Schritt `0.001 Hz` → 3 Dezimalen
     - Cutoff `20..20000 Hz`, kontinuierlich, Fein-Schritt ≈ `0.5 Hz` →
       ganze Hz unter 1000, `kHz` mit 2 Dezimalen ab 1000 (oder durchgehend
       ganze Hz; siehe offene Punkte)
5. **Vorzeichen:** bipolare Werte (dB, `st`, `ct`, normierte ±1) zeigen bei
   positiven Werten ein `+`; Null bleibt `0`. Unipolare 0..1-Werte tragen
   kein `+`.
6. **Trenner:** zwischen Zahl und Einheit ein Leerzeichen (`-6.0 dB`,
   `1.24 kHz`, `120 ms`); Ratio ohne Leerzeichen (`4.0:1`).
7. **Eingabe/Parse spiegelt Anzeige:** `parseValue` akzeptiert dieselben
   Suffixe/Einheiten (mit/ohne Leerzeichen) und klemmt auf den
   Parameterbereich.

## 3. Zuordnung nach Parametergruppen

| Gruppe / Parameter | Anzeige | Beispiel |
|---|---|---|
| **OSC-Makros:** `harmonics`, `timbre`, `morph` | normiert bipolar (3 Dez.) | `-1.000` … `0.000` … `+1.000` |
| `color`, `noiseLevel`, `noiseTilt` (logisch 0..1), `auxOscLevel`, `resonance`, `spread` | normiert unipolar (Auflösung: 3 bzw. 2 Dez.) | `0.425`, `0.25` |
| `oscTrim` | dB (1 Dez.) | `+4.2 dB`, `0.0 dB` |
| `drive` (Filter) | dB (2 Dez., Schritt 0.18 dB) | `+9.00 dB` |
| `tuning` (Coarse), `bendRange` | `st` | `+12 st`, `-7 st`, `2 st` |
| `fineTuning` | `ct` | `-100 ct` … `+100 ct` |
| `detune` | `ct` (1 Dez.) | `28.0 ct` |
| `cutoff`, `irLowCut` | Hz / kHz | `70 Hz`, `1.24 kHz`, `20.00 kHz` |
| `keytrack`, `filterEnvAmount`, `velocityToCutoff`, `velocityToAmp`, `pan`, `lfoAmount`/`lfoToAmp` (×3), Mod-Matrix-`Amount` | normiert bipolar; Schrittweite bestimmt Dezimalen (`±100`-Params → 2 Dez.) | `+0.500`, `-0.27` → `-0.270`, `+0.50` |
| Envelope `Attack/Decay/Release` | echte Zeit (ms/s) | `4 ms`, `180 ms`, `2.36 s` |
| Envelope `Sustain` | normiert unipolar (0..1) | `0.31` |
| LFO `Rate` (Hz) | Hz (3 Dez. wegen 0.001-Hz-Schritt) | `0.420 Hz`, `12.500 Hz` |
| LFO `Delay`/`Fade`/`FadeOut`, `glideTime` | ms/s | `0 ms`, `500 ms`, `1.50 s` |
| `voiceCount`, `unison` | Ganzzahl | `12`, `2` |
| `ampVolume`, `voiceAmp`, `gain` | dB | `0.00 dB`, `-6.0 dB`, `+1.10 dB` |
| `irMix` | normiert (0..1) | `0.10` (bei Schritt 0.5/25 = 0.02 → 2 Dez.) |
| `irPreDelay` | ms | `15.0 ms` |
| `compThrMid`, `compMakeupMid` | dB | `-15.9 dB`, `+1.1 dB` |
| `compRatioMid` | Ratio | `5.1:1` |
| `compAttackMid`, `compReleaseMid` | ms | `20.8 ms`, `601 ms` |
| `tapeDrive`, `tapeSaturation`, `tapeBias`, `wowDepth`, `flutterDepth`, `wowVariance`, `wowDrift` | normiert unipolar (Auflösung 2–3 Dez.) | `0.50`, `0.25` |
| `tapeInGain`, `tapeOutGain` | dB (Output relativ zur +15-dB-Neutralstellung) | `0.0 dB`, `-15.0 dB` |
| `wowRate`, `flutterRate` | Hz | `1.00 Hz`, `0.79 Hz` |
| `seqRate` | Hz (0.01-Hz-Schritt → 2 Dez.) | `2.00 Hz` |
| `seqStep1..5` | normiert unipolar (Schritt 0.1/100 = 0.001 → 3 Dez.) | `0.500` |
| `seqRange` | Ganzzahl | `5` |
| Choice-Parameter (Shape, Filtertyp, Division, Speed, Sync, Mode …) | Choice-Name | `1/4`, `30 IPS`, `Free` |
| Center-Readouts (Tuning, Fine, Bend, Voices, Unison) | gleiche Zahl/Dezimalen; Einheit nur weggelassen, wenn der 36-px-Readout sie nicht fasst (dokumentierte UI-Ausnahme; Host behält Einheit) | `-12`, `2`, `12` |
| Entfernte/legacy IDs (`noise`, `fxFilter`, `compLink`, `compMix`, `fxIrMix`, `tapeMix`, `compOutput*`, `fxIrLevel`, `tapeAmount` …) | Formatierer-Code entfernen oder als Legacy kennzeichnen | – |

## 4. Entscheidungen zu den offenen Punkten

- **Prozent:** entfällt vollständig; dimensionslose Werte werden als reine
  normierte Zahlen (0..1 bzw. -1..+1) gezeigt.
- **Pan:** numerisch bipolar `-1.00 … +1.00` (kein `L/C/R`, kein `%`).
- **Cutoff:** `Hz` unter 1000, `kHz` mit 2 Dezimalen ab 1000 (oder ganze Hz
  durchgehend, falls die UI-Breite es verlangt).
- **Envelope-Zeiten:** echte Zeit (`ms`/`s`) statt 0..100.
- **Nachkommastellen:** aus der feinsten erreichbaren Änderung im Feinmodus
  (siehe Regel 4), nicht pauschal pro Einheit.

## 5. Umsetzungsvorschlag

1. **Eine Quelle:** `polyparam::formatValue`/`parseValue` als einzige
   Formatierung für UI und Host; deklarative Tabelle pro Parameterklasse
   (Wertetyp, Einheit, Dezimalregel aus `interval`/Feinschritt).
2. **Editor-Overrides entfernen:** Sonderfälle in `PolyWidgets.h:523-788`
   (`cutoff`, `drive`, `ampVolume`, `flutterRate`, `tuning` …) durch die
   zentrale Tabelle ersetzen; Center-Readout-Kompaktierung bleibt die einzige
   UI-Ausnahme.
3. **Legacy-Formatter aufräumen:** nicht mehr vorhandene Parameter-IDs aus
   `ParameterFormatting.h`/`PolyWidgets.h` entfernen.
4. **Tests:** Tabellentest „Host-Text == Editor-Text" für alle Float-Parameter
   (inkl. Grenzwerte und Feinmodus-Schritt), `parseValue(formatValue(v)) ≈ v`;
   Snapshots prüfen sichtbare Einheiten in Tooltip/Drag-Flash.
5. **Ausrollen:** im neuen **Film-Shared-Library**-Kontext (KLANG/Film) zuerst;
   SCHLAG behält seine Legacy-Theme-Library und kann den Formatter später
   übernehmen.
