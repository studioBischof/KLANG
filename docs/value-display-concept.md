# KLANG — Konzept: Einheitliche Werteanzeige

Stand: 27.12.2026. Ziel dieses Dokuments ist eine einzige, verständliche
Sprache für alle Zahlenwerte in KLANG (Film-Theme): Knobs, Slider, Readouts,
Drag-Wert-Flash, Tooltips und die Host-/Automation-Anzeige sollen denselben
Wert in derselben Einheit und mit denselben Nachkommastellen zeigen.

## 1. Ist-Befund (Kurzfassung)

Es gibt aktuell **zwei unabhängige Formatter**:

- Host/Daw: `shared/ParameterFormatting.h` (`formatValue`/`parseValue`,
  verwendet von `PolyFloatParameter`)
- Editor: `MacroSixSlider::getTextFromValue` (`shared/UiTheme.h`) plus
  zahlreiche Sonderfälle/Overrides in `shared/ui/PolyWidgets.h`

Dadurch weichen UI und Host zum Teil deutlich ab, z. B.:

| Parameter | Host | Editor aktuell |
|---|---|---|
| `cutoff` | `Hz` (z. B. `1240 Hz`) | Normalisiert 0..100 mit 2 Dezimalen, ohne Einheit |
| `drive` | dB (`value * 0.18`, `9.0 dB`) | Rohwert 0..100 (`50`) |
| `ampVolume` | dB (`0.0 dB`, unten `-60.0 dB`) | Linearer Prozentwert 0..100 (`50`) |
| `flutterRate` | logarithmisch gemappte Hz (`0.79 Hz`) | Rohwert 0..1 (`0.30`) |
| `irMix` | `10` (0 Dezimalen, keine Einheit) | `10.0 %` |
| `spread` | `25` (0 Dezimalen) | `25.0` (1 Dezimal, kein `%`) |
| `lfoRate` / `wowRate` | mit ` Hz` | 2 Dezimalen ohne Einheit |
| `compThr` / `compAttack` / `compRelease` | mit `dB`/`ms` | ohne Einheit |
| `tuning` / `fineTuning` / `bendRange` | `st`/`ct`/`st` | Integer ohne Einheit (Center-Readout) |
| `harmonics`/`timbre`/`morph`/`color`/`noiseLevel` | Rohwert 0..1/-1..1 mit 3 Dezimalen | genauso roh |
| Envelope-Zeiten | normalisiert 0..100 | normalisiert 0..100 |
| `seqStep1..5` | 3 Dezimalen | 1 Dezimal |
| `mod1..10Amount` | Integer -100..100 ohne `%` | Integer -100..100 ohne `%` |

Zusätzlich gibt es unterschiedliche Prozent-Konventionen (mal `50.00%`, mal
`25.0`, mal `25`), mal mit/ohne Leerzeichen vor `%`, und Legacy-Formatierer
für IDs, die im aktuellen Parameter-Layout nicht mehr vorkommen.

## 2. Grundregeln (Zielbild)

1. **Ein Parameter = eine Anzeige.** UI und Host/Automation verwenden künftig
   dieselbe zentrale Formatierfunktion. Rohe Normalwerte (`0.000`, `0.500`,
   `-0.250`) erscheinen im UI nicht mehr; sie sind nur noch interne
   Speicherwerte.
2. **Physikalische Einheit vor Rohwert.** Wo eine Einheit fachlich existiert,
   wird sie immer angezeigt:
   - **dB** für Pegel/Verstärkung (inkl. Vorzeichen bei positiven Werten)
   - **Hz / kHz** für Frequenzen und Raten
   - **ms / s** für Zeiten
   - **st / ct** für Tonhöhe/Detune (Semitones/Cents)
   - **:1** für Kompressor-Ratio
3. **Prozent für dimensionslose Anteile.**
   - Unipolar: **0–100 %** (ohne `+`, mit Leerzeichen vor `%`, z. B. `50 %`)
   - Bipolar: **−100–+100 %** (mit Vorzeichen, z. B. `-50 %`, `+50 %`)
   - Kein `-1…+1` oder `0…1` als UI-Wert.
4. **Konsequente Nachkommastellen:**
   - Prozent: **0 Dezimalen** (Ausnahme Sequencer-Schritte: 1 Dezimal)
   - dB: **1 Dezimal**
   - Hz: `< 1000` → ganze Hz, `≥ 1000` → `kHz` mit 2 Dezimalen
   - Zeit: `< 1000 ms` → `ms` (unter 10 ms 1 Dezimal, sonst ganzzahlig),
     `≥ 1 s` → `s` mit 2 Dezimalen
   - Ratio: **1 Dezimal** + `:1`
   - `st`: ganze Semitones; `ct`: ganze Cents (Detune: 1 Dezimal)
5. **Vorzeichen:** Bipolare Werte (dB, `st`, `ct`, Pan, bipolare Prozente)
   zeigen bei positiven Werten ein `+`; Null bleibt `0`. Unipolare Prozent-
   werte tragen kein `+`.
6. **Trenner:** zwischen Zahl und Einheit ein Leerzeichen (`50 %`,
   `-6.0 dB`, `1.24 kHz`, `120 ms`); Kompressor-Ratio ohne Leerzeichen
   (`4.0:1`).
7. **Eingabe/Parse spiegelt Anzeige:** `parseValue` akzeptiert dieselben
   Suffixe/Einheiten (mit/ohne Leerzeichen) und klemmt auf den Parameterbereich;
   UI und Host rufen dieselbe Logik auf.

## 3. Zuordnung nach Parametergruppen

| Gruppe / Parameter | Anzeige | Beispiel |
|---|---|---|
| **OSC-Makros:** `harmonics`, `timbre`, `morph` (-1..1) | bipolar Prozent | `-100 %` … `0 %` … `+100 %` |
| `color`, `noiseLevel` (0..1) | unipolar Prozent | `0 %` … `100 %` |
| `noiseTilt` (Noise Filter) | unipolar Prozent | `0 %` … `100 %` |
| `auxOscLevel` (Aux Osc) | unipolar Prozent | `50 %` |
| `oscTrim`, `drive` (Filter Drive) | dB | `+3.0 dB`, `0.0 dB`, `9.0 dB` |
| `tuning` (Coarse), `bendRange` | `st` | `+12 st`, `-7 st`, `2 st` |
| `fineTuning` | `ct` | `-100 ct` … `+100 ct` |
| `detune` | `ct` (1 Dezimal) | `28.0 ct` |
| `cutoff`, `irLowCut` | Hz / kHz | `70 Hz`, `1.24 kHz`, `20.00 kHz` |
| `resonance` | Prozent | `42.5 %` → gerundet `43 %` |
| `keytrack`, `filterEnvAmount`, `velocityToCutoff`, `velocityToAmp`, `lfoAmount`/`lfoToAmp` (×3), `pan`, Mod-Matrix-`Amount` | bipolar Prozent | `+50 %`, `-100 %`, `0 %` |
| Envelope `Attack/Decay/Release` | echte Zeit (ms/s) | `4 ms`, `180 ms`, `2.36 s` |
| Envelope `Sustain` | Prozent | `31 %` |
| LFO `Rate` (Hz) | Hz | `0.42 Hz`, `12.50 Hz` |
| LFO `Delay`/`Fade`/`FadeOut` | ms/s | `0 ms`, `500 ms`, `1.50 s` |
| `glideTime` | ms/s | `100 ms`, `2.00 s` |
| `voiceCount`, `unison` | Ganzzahl | `12`, `2` |
| `spread` (Pan Spread) | Prozent | `25 %` |
| `ampVolume`, `voiceAmp` | dB | `0.0 dB`, `-6.0 dB`, `+6.0 dB` |
| `gain` (Master Volume) | dB | `-6.0 dB` |
| `irMix` | Prozent (0..25) | `10 %` |
| `irPreDelay` | ms | `15.0 ms` |
| `compThrMid`, `compMakeupMid` | dB | `-15.9 dB`, `+1.1 dB` |
| `compRatioMid` | Ratio | `5.1:1` |
| `compAttackMid`, `compReleaseMid` | ms | `21 ms`, `601 ms` |
| `tapeDrive`, `tapeSaturation`, `tapeBias` | Prozent | `50 %`, `25 %`, `0 %` |
| `tapeInGain`, `tapeOutGain` | dB (Output relativ zur +15-dB-Neutralstellung) | `0.0 dB`, `-15.0 dB` |
| `wowDepth`, `flutterDepth`, `wowVariance`, `wowDrift` | Prozent | `30 %` |
| `wowRate`, `flutterRate` | Hz | `1.00 Hz`, `0.79 Hz` |
| `seqRate` | Hz | `2.00 Hz` |
| `seqStep1..5`, `seqRange` | Prozent (1 Dezimal) / Ganzzahl | `50.0 %`, `5` |
| Choice-Parameter (Shape, Filtertyp, Division, Speed, Sync, Mode …) | Choice-Name | `1/4`, `30 IPS`, `Free` |
| Center-Readouts (Tuning, Fine, Bend, Voices, Unison) | kompakte Zahl **ohne Einheit** als dokumentierte Platz-Ausnahme (Host behält Einheit) | `-12`, `2`, `12` |
| Entfernte/legacy IDs (`noise`, `fxFilter`, `compLink`, `fxMix`, `fxIrMix`, `tapeMix`, `compOutput*`, `fxIrLevel`, `tapeAmount` …) | Formatierer-Code entfernen oder als Legacy kennzeichnen | – |

## 4. Sonderfälle / zu bestätigende Entscheidungen

1. **Cutoff-Einheit im UI:** Vorschlag `Hz` unter 1000 und `kHz` ab 1000
   (passt in die 42-px-Reglerbeschriftung/Drag-Anzeige und ist fachlich
   eindeutig). Host zeigt identisch (nicht mehr zusätzlich Prozent).
2. **Envelope-Zeiten:** echte Zeit statt 0..100. Damit werden Attack/Decay/
   Release direkt mit LFO-Delay/Glide-Time vergleichbar; die zugrunde liegende
   logarithmische Range bleibt unverändert.
3. **`ampVolume` vs. `voiceAmp`:** beide auf dB vereinheitlichen (Amp-Volume
   0..2 → -60..+6 dB; Voice-Amp ebenso), da beide lineare Gains sind.
4. **Drive-Werte:** Filter-`drive` bleibt dB (`0..+18.0 dB`); Tape-`tapeDrive`
   ist ein Charakter-Steller (0.2..1.0) und wird als `20..100 %` gezeigt;
   `tapeSaturation`/`tapeBias` als `0..100 %`.
5. **Prozent-Nachkommastellen:** Standard 0; nur Sequencer-Schritte 1
   (0,1-%-Auflösung). Falls feinere Auflösung bei `auxOscLevel`/`irMix`
   gewünscht ist, dort 1 Dezimal – dann aber für die ganze Prozentklasse
   einheitlich.
6. **Pan-Darstellung:** alternativ zu `-100..+100 %` ist `L 50` / `C` / `R 50`
   möglich; aktuell ist Pan nur Host-/Mod-Ziel, kein eigener Knob. Vorschlag:
   bei Einführung als sichtbarer Regler `L/C/R`, sonst bipolare Prozent.

## 5. Umsetzungsvorschlag

1. **Eine Quelle:** `polyparam::formatValue` um eine deklarative Tabelle
   (Klasse + Einheit + Dezimalregel) erweitern; `MacroSixSlider` ruft sie
   über einen Callback auf, statt eigene `setNormalisedDisplay`-/
   `setDisplayScale`-Zweige zu pflegen. Host und Editor teilen sich denselben
   Text.
2. **Editor-Overrides entfernen:** die Sonderfälle in
   `PolyWidgets.h:523-788` (z. B. `cutoff`, `drive`, `ampVolume`,
   `flutterRate`, `tuning`) durch die zentrale Tabelle ersetzen; nur
   Center-Readout-Kompaktierung bleibt eine UI-Ausnahme.
3. **Legacy-Formatter aufräumen:** nicht mehr vorhandene Parameter-IDs aus
   `ParameterFormatting.h`/`PolyWidgets.h` entfernen.
4. **Tests:** `--unit-tests` erhält einen Tabellentest „Host-Text ==
   Editor-Text" für alle Float-Parameter (inkl. typischer Extremwerte);
   zusätzlich `parseValue(formatValue(v)) ≈ v` je Klasse. Snapshots prüfen
   die sichtbaren Einheiten in Tooltip/Drag-Flash.
5. **Ausrollen:** zuerst KLANG/Film (neues Film-Theme), damit die neue
   Anzeige nicht mit Legacy-Theme-Sonderfällen kollidiert; SCHLAG behält
   seine Legacy-Themes und kann denselben Formatter später übernehmen, ohne
   Theme-Pfade zu ändern.
