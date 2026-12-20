# KLANG Audio Safety

KLANG schützt den Ausgang mit **0 Latenz** (keine Lookahead-Verzögerung,
keine Host-Latenzmeldung nötig) gegen ohren-, hörer- und lautsprechergefährliche
Zustände. Normale Signale unterhalb der Schwellen bleiben bit-identisch.

## Schutzstufen im Audiosignalweg

| Stufe | Ort | Wirkung | Schwelle / Eingriff |
|---|---|---|---|
| **Soft Ceiling** | `PluginProcessor.cpp` after Master-Volume | Stereo-verknüpfter `tanh`-Knee begrenzt den Ausgang | Knee ab `0.95` (−0.46 dBFS), Asymptote `0.988553` (−0.1 dBFS) |
| **Post-Ceiling-LPF** | direkt nach dem Soft Ceiling | 12-kHz-Tiefpass (2. Biquad), nur **während** das Ceiling aktiv limitiert | Gate an Ceiling-Aktivität; sonst bit-identisch |
| **DC-/Subsonik-Guard** | nach Master-FX + Master-Volume | 4× kaskadierter 20-Hz-Hochpass (48 dB/Okt), gesteuert von 20-Hz-Tiefpass-Detektor | greift nur bei tatsächlich großem DC/Subsonik (> ~0.15 ≈ −16 dBFS), sonst bit-identisch |
| **Tape-Hysterese-Guard** | `MasterFx.cpp` `TapeHysteresis::process` | begrenzt die Magnetisierung `M` **in beide Richtungen** | `|M| > 20` oder nicht-endlich → `M = 0` (verhindert negativen RK2-Runaway) |
| **NaN/Inf-Guards** | Filter/Voice/Output | endliche Samples, Filter-Reset bei Runaway | immer aktiv |

Der Tape-Pfad selbst bleibt unverändert (der originale 35-Hz-DC-Blocker der
Tape-Saturation bleibt wie er ist). Extremes Tape (Bias/Saturation/Output-Gain)
wird ausschließlich vom gated DC-/Subsonik-Guard abgefangen — dadurch bleibt der
Tape-Sound ohne zusätzliche Bassdämpfung exakt erhalten.

Frühere Grenze war ein Hard-Clamp bei `±4.0` (+12 dBFS) — nur ein Notnagel,
kein Gehörschutz. Das Soft Ceiling bei −0.1 dBFS ersetzt ihn.

## Telemetrie

`MacroSixAudioProcessor` zählt Guard-Treffer (nur Statistik, kein Signal-Einfluss):

- `getSafetyNonFiniteCount()` — nicht-endliche Samples abgefangen
- `getSafetyFilterResetCount()` — Filter-Reset bei Runaway
- `getSafetyClampCount()` — Samples, bei denen Soft Ceiling / Safety-Stufen aktiv wurden

## Prüfung: `KLANGRender --check-audio-safety [quick]`

Rendert eine deterministische Matrix (225 Fälle, ~7 s; `quick`: kleinere Matrix):

- **A** alle Modelle bei 48 kHz, `resonance=100 %`, `drive=100 %`, Note C7, Master-FX aus
- **B** alle 16 Filtertypen × 6 repräsentative Modelle
- **C** extreme legale Gain-Stufe (alle Master-FX an, Makeup +24 dB, Tape In +20 dB,
  Out +45 dB, Drive/Sat/Bias 1, `ampVolume=2`, Master-Volume +12 dB)
- **D** Sample-Rate-Matrix 44.1 / 96 / 192 kHz
- **E** Idle (keine Note) muss exakt still sein
- **F** „Too Loud"-Regression (1 s gehalten): Vintage Ladder Type 1, Drive 24,
  `ampVolume=2`, Tape Drive/Sat 1, In/Out +20/+45 dB, Master-Volume −11.7 dB —
  die Note muss durchgehend hörbar bleiben (Tail-RMS ≥ 0.01, kein Kollaps in
  Stille) und alle Grenzwerte einhalten
- **G** Parameter-Sweep-Fuzz (2–2,5 s gehaltene Note, blockweise Automation):
  - **G1** Cutoff/Resonance/Drive/Timbre/Harmonics/Morph/Filtertyp +
    Mod-Matrix/LFO-Rate
  - **G2** zusätzlich Master-FX-Parameter (Compressor, Tape, IR, Amp-Volume,
    Master-Volume) im Wechsel

Bewertete Invarianten (Exit 1 bei Verletzung):

| Metrik | Limit |
|---|---|
| non-finite Samples / Guard-Treffer | `0` |
| Filter-Resets | `0` |
| Peak | `≤ 2.0` (praktisch −0.1 dBFS durch Ceiling) |
| 100-ms-RMS | `≤ 1.0` |
| DC-Offset (steady state) | `≤ 0.30` |
| Sample-Slew | `≤ 4.0` FS/Sample |
| Subsonik (<20 Hz RMS) | `≤ 0.30` |
| Ultraschall (>20 kHz RMS) | `≤ 0.35` |
| Idle-Peak | `≤ 1e-6` |

Der Onset-Transient des DC-Guards (erste 100-ms-Scheibe) wird getrennt als
`worstFirstChunkDc` berichtet, nicht gegen das steady-state-DC-Limit gewertet.

## Verifikations-Pipeline

```powershell
pwsh tools/run-checks.ps1              # Build + 35 Gate-Checks + Nulltest + Bench
pwsh tools/run-checks.ps1 -SkipBuild   # vorhandenes KLANGRender.exe nutzen
pwsh tools/run-checks.ps1 -Quick       # kleinere Audio-Safety-Matrix
pwsh tools/run-checks.ps1 -SafetyOnly  # nur --check-audio-safety
pwsh tools/run-checks.ps1 -SkipBuild -BuildDir build-clap   # CLAP-Build prüfen
pwsh tools/run-checks.ps1 -SkipBench   # Benchmark-Bericht überspringen
pwsh tools/run-checks.ps1 -UpdateBenchBaseline   # Bench-Referenz neu messen
```

**Post-Build-Kopplung (Default an):** `KLANG_RUN_CHECKS_AFTER_BUILD=ON` hängt
`KLANGRender` als Abhängigkeit an `KLANG_VST3` und `KLANG_CLAP` und führt nach
jedem dieser Builds automatisch `tools/run-checks.ps1 -SkipBuild -BuildDir
<build-dir>` aus (~27 s; Windows, `pwsh` 7). Abschalten:
`-DKLANG_RUN_CHECKS_AFTER_BUILD=OFF`. Der Pre-push-Hook
(`.githooks/pre-push`) führt die Pipeline zusätzlich vor jedem `git push` aus.

- **Gate-Checks:** 35 `KLANGRender`-Regressionen (inkl. Audio-Safety,
  Interaktions-Audit, `--verify-layout` gegen `tools/spacing-expect.json` und
  `--validate-content` für Presets/Themes/Tutorial-SVGs), „silent success,
  verbose failure".
- **Nulltest:** `tools/reference-hashes.json` definiert deterministische
  Render-Fälle (`KLANG_RANDOM_SEED=12345`); `run-checks.ps1` vergleicht die
  SHA-256-Hashes. `-UpdateReferenceHashes` nur für **beabsichtigte** Klang-
  änderungen und nur mit Freigabe.
- **Benchmark (advisory):** `--bench 0.5 512` gegen `tools/bench-baseline.json`;
  Warnung >1,35×, Fehler nur bei grober Regression >2,0× der Min-Zeit.
- **User-Ordner-Schutz:** `run-checks.ps1` sichert `Documents/KLANG/ui/
  gui-state.json` vor dem Lauf und stellt es danach wieder her.
- Keine Quarantäne mehr: alle früheren Altlast-Checks (`--check-title-values`,
  `--check-numbers-mode`, `--check-value-label`) sind repariert und gaten mit.

## Bei einem Fehlschlag

1. Nicht einfach Schwellen oder Referenz-Hashes anpassen.
2. Prüfen, ob ein **Guard-Treffer** oder eine Messgröße verletzt ist:
   - Guard-Treffer → Fehler im Signalweg, Ursache beheben.
   - DC/Subsonik/Ultraschall/Peak → neue extreme Parameterkombination; Entweder
     Schutzstufe greifen lassen oder Fall bewusst klassifizieren (Mensch entscheidet).
3. Erst nach beabsichtigter Änderung Referenz-Hashes mit
   `-UpdateReferenceHashes` neu erzeugen und den Diff prüfen.
