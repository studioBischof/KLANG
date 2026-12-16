# R4 klangneutral machen – Arbeitsplan

Stand: 16.12.2026. Dieser Plan ist für eine neue Session gedacht und fasst
Ausgangslage, Messwerte, Code-Stellen, Vorgehen und Abnahmekriterien zusammen.

## 1. Ziel

Die Idee hinter **R4** ist, den Per-Chunk-Overhead in
`MacroSixAudioProcessor::processBlock` zu halbieren, indem der
Verarbeitungschunk von 16 auf 32 Samples vergrößert wird. Der reine
32-Sample-Chunk bringt ca. 10–13 % CPU-Ersparnis, ändert aber das Verhalten
hörbar (Filterkoeffizienten, Mod-Werte und Envelopes werden nur noch alle 32
statt alle 16 Samples aktualisiert).

**Ziel dieses Vorhabens:** Einen möglichst großen Teil dieser Ersparnis
zurückholen, **ohne** die 16-Sample-Kontrolle zu verändern – idealerweise
bit-exakt (identische WAV-Hashes), mindestens aber ohne hörbare/kritische
Klangabweichung.

Wichtig: Der neue Ansatz darf nicht einfach wieder `filterChunk = 32` setzen.
Die 16-Sample-Auflösung für alles Klangbestimmende bleibt erhalten.

## 2. Aktueller Stand (bereits erledigt)

Arbeitsbaum für die Performance-Arbeit:

`C:\Users\bjoern\Documents\OpenCode\KLANG-clap`

Hauptbaum `C:\Users\bjoern\Documents\OpenCode\KLANG` nicht mit CLAP-/
Performance-Experimenten vermischen. Beide Bäume enthalten derzeit nicht
committete Änderungen.

### Behaltene Optimierungen im Worktree

| Kürzel | Maßnahme | Ergebnis |
|---|---|---|
| R1 | Tape-Hysterese + 2× Oversampling werden bei Saturation 0 komplett übersprungen (`src/MasterFx.cpp`, `hysteresisBypassed`, `tapeHysteresisBypassed`, Reset bei Wiedereintritt) | bit-exakt; 24v-FX-Fall bei sat 0 ca. **2,1 ms → 1,68 ms** min (ca. −21 %) |
| R2 | 32K-Ringpuffer aus `Voice` auf den Heap ausgelagert (`std::unique_ptr<float[]> ring` in `src/PluginProcessor.h`) | bit-exact; ca. 1–2 % |
| R6 | Resampler-Fastpaths für exakte 1:1- und 2:1-Ratios in `readResampled()` (`src/PluginProcessor.cpp`) | bit-exact; ca. 1–2 % |
| Low-Risk 1–5 | Envelope-Fastpath, Scratch-Arrays pro Block, sparse CLAP-Masken/Pending-Cache, `baseCutoffNoteNum`, Makeup-Cache | bit-exact, in vorheriger Runde umgesetzt |
| Benchmark | Neuer Bench-Fall `FX tapeSat0` in `src/RenderTest.cpp` | ermöglicht R1-Messung |

### Getestet, aber nicht übernommen

| Kürzel | Test | Ergebnis |
|---|---|---|
| R3 | Compressor-Gain direkt linear statt dB-Hin-/Rückrechnung | nur ca. 0,4 %, 1 LSB Abweichung → zurückgenommen (bit-exact bleibt) |
| R4 (`filterChunk = 32`) | Per-Chunk-Aufwand halbiert | **10–13 % schneller**, aber deutliche Abweichungen in Nulltests → wieder auf `filterChunk = 16` zurückgesetzt |
| R5 | Braids 96 kHz → 48 kHz | nicht umgesetzt; würde Pitch/Aliasing intern verändern, zu invasiv |

### Aktuelle Nulltest-Basis

Die folgenden Referenz-Renders sind mit dem aktuellen Worktree-Stand
**bit-exakt** identisch zum ursprünglichen Stand (SHA-256, erste 16 Hex-Zeichen;
der `base/`-Ordner unter `C:\Users\bjoern\AppData\Local\Temp\opencode\klang-perf`
enthält die WAVs, kann aber irgendwann aufgeräumt werden):

| Datei | Hash | Erzeugung |
|---|---|---|
| `klang_render.wav` | `72ABC2F52D3114B7` | `KLANGRender` ohne Args (Default-Render) |
| `render_init.wav` | `ED53277444D914D4` | `KLANGRender --preset-render presets\Init.xml render_init.wav 60 1` |
| `render_ladder.wav` | `D8D1A44BDF1D78C7` | `KLANGRender 500 0.6 0.4 60 render_ladder.wav 2 0 0 0 0.18 0.004 0 1 0 0.4 3 0.746 0.204 12 1 0 0 0 3 0 0.428 0.307 1 0 100 0 0.5 0 3 0 0` |
| `render_plaits.wav` | `B948BBB8A568AD2F` | `KLANGRender 1200 0.5 0.5 60 render_plaits.wav 2 0 0 0 0.18 0.004 0 0 0 0.3 1 0.746 0.204 6 1 0 0 0 3 0 0.428 0.307 1 0 100 47 0.5 0 3 0 0` |
| `render_sat0.wav` | `7A43F2139082C0E6` | Init-Preset-Kopie mit `tapeSaturation=0` + `--preset-render <InitSat0.xml> render_sat0.wav 60 1` |

Zusätzlich vor der ersten Änderung neue Referenzen anlegen für:
- aktive Mod-Matrix-Slots (z. B. LFO → Cutoff, Envelope → Cutoff/Pitch, Vel → Amp),
- langsame und schnelle Attack/Release-Fälle,
- Poly-Chords mit Unison (mehrere `Voice`-Gruppen, nicht nur ein Unison-Stack),
- Paraphonic-Modus (`filterMode = 1`),
- Plaits- und Braids-Fälle mit mehreren Voices.
Die CLI-Parameter stehen in `src/RenderTest.cpp` (ab der normalen Render-/
Preset-Render-Auswertung); am einfachsten ist eine kleine Sammlung zusätzlicher
WAV-Referenzen im Temp-Ordner plus Hash-Liste.

## 3. Warum der 32er-Chunk klanglich abweicht

Bei `filterChunk = 16` passiert pro 16 Samples u. a.:
- LFO-Werte inkl. Divider-LFOs werden aktualisiert,
- Mod-Matrix-Werte werden für den Chunk berechnet,
- Filter-Envelope-/Aux-Envelope-Werte (erster Sample des Chunks) werden
  fortgeschrieben und für die Koeffizienten verwendet,
- `filterNoteSmooth` und `MakeCoeffs` laufen,
- Filter-Packs werden gebaut/gescattert,
- Amp-Envelope-Werte werden pro Sample vorbereitet.

Bei `filterChunk = 32` werden all diese Dinge nur noch halb so oft ausgewertet.
Das ist hörbar/ messbar: Filter cutoff, Resonanz und LFO-Modulation liegen in
einer 0,67-ms-Statt-0,33-ms-Stufung; besonders schnelle Filter-Envelopes und
resonante Filter reagieren darauf mit anderen Phasen/Timbre. Nulltests mit
`filterChunk = 32` zeigten z. B. max. Abweichungen bis ~546k 24-Bit-LSB und
RMS ~39k LSB im Ladder-Render – also kein „nur Rundung“-Unterschied.

Der 24-Voice-Benchmark zeigt aber, dass der **Per-Chunk-Setup-Aufwand** einen
großen Teil der Laufzeit ausmacht (grob ~24 % des Falls; 16 → 32 spart
10–13 %). Genau dieser Aufwand muss reduziert werden, während die
16-Sample-Aktualisierung erhalten bleibt.

## 4. Messwerte / Orientierung

Benchmark-Kommando (im Worktree):

```powershell
$cmake = "C:\Program Files\Microsoft Visual Studio\18\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
& $cmake --build build-vst --config Release --target KLANGRender --parallel 8
& build-vst\KLANGRender_artefacts\Release\KLANGRender.exe --bench 3 512
```

Die Maschine ist bei `mean` recht unruhig (Hintergrund-/Scheduler-Einflüsse);
mehrfach laufen lassen und **min/median** sowie die CPU-Cycles/falls separat
vergleichen. Grobe Orientierung (1 Kern, 48 kHz, Block 512, Budget 10,67 ms):

| Fall | vor Optimierungen (min) | aktuell (R1/R2/R6, min) | R4-32-Experiment (nicht übernommen) |
|---|---:|---:|---:|
| 6v unison6 Braids K35-OS noFX | ~422 µs | ~424 µs | ~380 µs |
| 24v unison8x3 Braids K35-OS noFX | ~1445 µs | ~1420 µs | ~1262 µs |
| 24v unison8x3 Diode noFX | ~1162 µs | ~1154–1163 µs | ~992 µs |
| 24v unison8x3 Plaits K35-OS noFX | ~1674 µs | ~1678 µs | ~1495 µs |
| 24v unison8x3 Braids K35-OS FX | ~2115 µs | ~2075–2088 µs | ~1918 µs |
| 24v unison8x3 Braids K35-OS FX tapeSat0 | ~2119 µs | ~1637–1676 µs | ~1475 µs |

Die R4-32-Werte sind nur zur Orientierung: Wie viel der 10–13 % sich
klangneutral zurückholen lässt, muss sich aus den folgenden Schritten ergeben.

## 5. Code-Stellen im Worktree

`src/PluginProcessor.cpp`:
- `constexpr int filterChunk = 16;` (ca. Zeile 3656)
- Chunk-Schleife `for (int offset = 0; offset < numSamples; offset += filterChunk)`
- `// Active voice list for this chunk` (ca. 4077): baut `chunkActive[]` pro Chunk
- Globale LFO-/Sequencer-Auswertung und Scope
- Pro-Voice-Schleife ab ca. 4203:
  - `// Unison voices share identical filter parameters` / `coeffGroupCount`,
    `matchesCoeffMaker`, `MakeCoeffs`, `updateState`
  - `// Pack up to four lockstep voices` / `sameFilterCoeffs`, `filterPacks`,
    `scatterFilterPack`
  - `// Pre-advance the amp envelopes of lockstep unison voices`
  - LFO1/LFO2 + `advanceDividedLfo` pro Voice
  - `voicePanLeft/Right`, Engine-`setParameters`
  - Filter-Envelope-/Aux-Envelope-Gruppierung (`filterEnvLeader`,
    `auxEnvLeader`, `sameState`)
  - CLAP-Mod-Injektion (`clapModMask != 0`, bereits sparse)
- Sample-Phasen ab ca. 5980/6096/6172/6336 (fused scalar, Phase 1–3, SIMD-Pack-Pfad)

`src/PluginProcessor.h`:
- `struct Voice` (ca. 455) – inkl. `std::unique_ptr<float[]> ring` (ca. 621)

`src/MasterFx.cpp`:
- R1-Fastpath: `hysteresisBypassed` (ca. 935), `if (hysteresisBypassed)` (ca. 1019),
  `tapeHysteresisBypassed`-Reset bei Wiedereintritt (ca. 1035)

## 6. Mögliche klangneutrale Hebel (ohne Ratenänderung)

Reihenfolge nach erwartetem Nutzen/Aufwand; **jeden Schritt einzeln**
implementieren, bauen, nulltesten, benchmarken:

### P1 – Filterkoeffizienten über Chunk-Grenzen cachen
- Heute läuft `MakeCoeffs` pro einzigartigem Zustand und Chunk, auch wenn
  `noteNum`/`resonanceValue`/Filtertyp unverändert sind (Sustain-Phasen,
  statische Patches, Benchmark-Fälle).
- Pro Voice/Leader den letzten Eingangszustand + relevanten `coeffMaker`-Zustand
  merken. Wenn sich `noteNum` und `resonanceValue` nicht ändern (und
  Filtertyp/Sample-Rate/Blockgröße gleich bleiben), `MakeCoeffs` und
  `updateState` überspringen.
- Achtung: `filterNoteSmooth` kann trotz gleichem Zielwert noch glätten; erst
  nach `getNextValue()`/`skip()` entscheiden. Zustand bit-exakt prüfen
  (`coeffMakerFirstRun`, `sampleRate`, `filterBlockSize`).
- Danach ggf. auch `filterNeedsCoeffs`/Pack-Aufbau nur bei tatsächlich neuen
  Koeffizienten wiederholen.

### P2 – Filter-Pack-Aufbau cachen
- `sameFilterCoeffs` vergleicht in O(n²) bis zu `n_cm_coeffs` Werte pro
  Chunk; der Pack-Aufbau kopiert Rewrite-/State-Register.
- Wenn die Koeffizienten-/Strukturzugehörigkeit über Chunks gleich bleibt
  (typisch bei Sustain / statischen Mods), Pack-Membership und Pack-State
  cachen und nur bei Dirty-Flags (neue Koeffizienten, Voice-Änderung,
  Family-/Filterwechsel, Steal/Start) neu aufbauen.
- Auf keinen Fall die Sample-Reihenfolge oder SIMD/Scatter-Reihenfolge ändern,
  sonst drohen 1-LSB-Abweichungen.

### P3 – Envelope-Gruppierung stabilisieren
- `filterEnvLeader`-/`auxEnvLeader`-Gruppierung nutzt `sameState()`-Scans pro
  Chunk; `ampEnvGroup` ebenfalls. In Unison/Lockstep bleibt die Gruppierung
  meist identisch, solange Noten nicht starten/stoppen/stealen.
- Kandidat: Gruppierung an stabile Voice-Metadaten koppeln (gleicher Note-On,
  gleiche Unison-Gruppe, gleiche Envelope-Parameter/Startzustand) und
  Leader-Karten nur bei Voice-Events neu berechnen. Exakte
  `sameState`-Semantik und Steal-/Retrigger-Fälle in Tests abdecken.

### P4 – LFO-Auswertung nur für tatsächlich genutzte Quellen
- Pro Voice werden derzeit LFO1/LFO2 inkl. 4 Divider-LFOs pro Chunk geformt
  (`lfoShapeValueWithExponent`, `advanceDividedLfo`), selbst wenn keine
  Mod-Slots aktiv sind und keine direkten LFO-Ziele (`lfoAmount`, `lfoToAmp`,
  `lfo2Amount`, `lfo2ToAmp`, Scope, interne LFO-Delay-/Fade-Ziele) etwas
  konsumieren.
- Phasen/Random-Zustände müssen weiterlaufen, damit ein späteres Aktivieren
  oder ein laufender Scope/Free-LFO identisch bleibt. Eine „nur Phase
  vorschieben“-Abkürzung für nicht genutzte Quellen ist nur zulässig, wenn die
  mathematische Zustandsfolge (inkl. Random bei S&H/Smooth-Random) exakt
  erhalten bleibt → mit Mod-On/Off-Umschaltung testen.
- Wenn vorhandene Quellen nur ein Vielfaches auswerten (z. B. Divider-LFOs),
  kann man die Werte cachen, solange die Phase nicht überläuft; Vorsicht bei
  Rundung der Phaseninkremente.

### P5 – Aktive-Voice-Liste / Setup-Schleifen
- `chunkActive[]` wird pro Chunk durch Scannen aller `kMaxVoices` gebaut.
  Inkrementelle Pflege (nur bei Note-On/Off/Steal/Release-Ende ändern) spart
  bei wenigen aktiven Voices und in Steady-State.
- Häufig wiederholte Kleinberechnungen (z. B. unveränderte Pan-Werte,
  unveränderte Engine-Parameter) auf Dirty-Flags umstellen, aber nur wenn
  Ausgabewerte bit-identisch bleiben.

### P6 – Wenn bit-exakt nicht genug bringt
- Split-Rate-Variante: 32-Sample-Schleife für Audio/Sample-Phasen, aber
  weiterhin zwei 16er-Updates für Filter-/Mod-/Envelope-Zustand; bringt
  voraussichtlich wenig, weil der Setup-Aufwand dann bleibt.
- Alternative: 16→32 nur für Teile, die nachweislich keinen Einfluss auf den
  Klang haben (z. B. reine UI-/Scope-Zustände), oder mit expliziter
  Zustimmung eine Interpolation der Mod-/Cutoff-Werte zwischen 32er-Punkten.
  Das wäre klanglich erneut zu prüfen und keine „klangneutral“-Lösung im
  strengen Sinn.

## 7. Arbeitsweise / Prüfprotokoll

1. Vor der ersten Änderung:
   - `git -C KLANG-clap status --short` prüfen (Worktree enthält bereits
     uncommittete Änderungen; nichts überschreiben).
   - Referenz-WAVs + Hash-Liste mit dem aktuellen `KLANGRender` erzeugen
     (siehe Abschnitt 2) und im Temp-Ordner sichern.
   - Benchmark-Baseline mehrfach messen (`--bench 3 512`, min/median
     notieren).
2. Pro Optimierung:
   - Nur eine Änderung; Quellcode eng halten.
   - `KLANGRender` bauen und Referenz-Renders neu erzeugen.
   - `SHA-256` aller Referenz-WAVs vergleichen; bei Abweichung sofort
     zurückrollen oder Ursache beheben.
   - Benchmark 2–3× laufen lassen; min/median und CPU verifizieren.
   - Bei nicht reproduzierbaren 1-LSB-Rundungen: begründen, ob akzeptabel;
     Ziel bleibt bit-exakt.
3. Nach Auswahl der Änderungen:
   - `KLANG_CLAP` und ggf. `KLANG_VST3` bauen. Vorher VST im Host schließen,
     neuesten Build einfügen.
   - CLAP nach `C:\Users\bjoern\Documents\OpenCode\CLAP\KLANG.clap` und
     `%LOCALAPPDATA%\Programs\Common\CLAP\KLANG.clap` deployen (bei Lock
     notfalls alte Datei umbenennen).
   - Patch-Dokumentation unter
     `C:\Users\bjoern\Documents\OpenCode\polyMutable\klang-clap-src\clap-prototype.patch`
     aktualisieren, falls Prototyp-Änderungen betroffen sind.
   - Keine Commits/Pushes ohne ausdrückliche Freigabe.
4. Nicht mit dem Hauptbaum vermischen; UI-/Manual-/Preset-Arbeiten im
   Hauptbaum bleiben unberührt.

## 8. Akzeptanzkriterien

- **Pflicht:** Alle Referenz-WAVs bleiben bit-identisch (gleicher SHA-256).
- Keine Änderungen an `filterChunk`-Timing, LFO-/Envelope-Werten, Randomfolgen,
  Voice-Reihenfolge oder Filter-Pack-Auswertungsreihenfolge.
- CPU-Gewinn messbar in mindestens 24v-noFX und 24v-FX; kein Rückschritt bei
  6v, Diode, Plaits, FX-sat0. Ein Teil der R4-32-Ersparnis (Größenordnung
  5–10 % auf 24v) wäre ein gutes Ziel, sofern bit-exakt erreichbar.
- Code kommentiert, keine Debug-Ausgaben im Release, Build für `KLANGRender`,
  `KLANG_VST3` und `KLANG_CLAP` erfolgreich.
- Kurzer Abschlussbericht mit:
  - welcher Hebel wie viel brachte (min/median, vorher/nachher),
  - Nulltest-Ergebnis,
  - geänderten Dateien,
  - Build-/Deploy-Stand.

## 9. Einstieg für die neue Session

1. Plan lesen (`docs/r4-klangneutral-plan.md`).
2. In den Worktree wechseln: `C:\Users\bjoern\Documents\OpenCode\KLANG-clap`.
3. Aktuellen Stand bauen/messen und Referenz-WAVs erzeugen.
4. Mit **P1** (Filterkoeffizienten-Cache über 16er-Chunks) beginnen, da der
   geringste Klangrisikopunkt mit klarer Bit-exakt-Prüfung.
5. Danach P2/P3/P4/P5 nach Messung entscheiden; nach jedem Schritt Nulltest +
   Benchmark.

## 10. Fortsetzung / Ergebnis (16.12.2026)

Dieser Abschnitt dokumentiert die Umsetzung der Session nach Abschluss des
ursprünglichen Plans. Worktree `KLANG-clap`, Branch `clap-prototype`.

### Behaltene Änderungen

- **Commit `bc9a70c` (Basis-R4, bereits in `main`):**
  - P1: Filterkoeffizienten-Cache über `FromDirect` mit gecachtem Ziel-N.
  - `SurgeVoiceEnvelope::copyStateFrom`: kompakte Struct-Kopie (bit-exakt).
  - `renderEngineBlock`: direkter Engine-Aufruf ohne virtuellen Dispatch,
    direkte Ausgabe in den Ringpuffer (Wrap-Fallback), Bitmaske bei
    `availableSamples`.
  - `FilterOversampler`: feste 6 Allpass-Stufen (3+3) unrolled, generischer
    Fallback bleibt; größter Einzelgewinn der Runde.
  - Engine-Adapters: gemeinsame Int16→Float-Blockkonvertierung (SSE2,
    bit-identisch zu `/ 32768.0f`).
- **Commit `24fb319` (auf `clap-prototype`, nach Fast-Forward auf
  `09a1a99`):**
  - P4 LFO-Sharing: pro-Chunk-Vorpass `evaluateChunkLfos()` wertet die
    per-Voice-LFOs einmal pro Chunk aus. Lockstep-Stimmen mit identischem,
    nicht-randomisiertem Zustand (Shape nicht S&H/Random Smooth, kein
    CLAP-Per-Voice-Mod, gleicher Key aus Phase/Rate/Fade/Delay/Divider-Phasen)
    übernehmen danach nur Phase/Fade-/Out-Gain-/Divider-Zustand und die
    fertigen LFO-Werte. Random-Zustände werden nicht überschrieben, bleiben
    also für spätere Umschaltung auf S&H/Random erhalten. Ungenutzte
    LFO-Produkte und Divider werden weiter state-exakt fortgeschrieben
    (inkl. Random-Draws bei Wrap), aber ohne Wellenform-Auswertung; bei nur
    einer aktiven Stimme entfällt der Key-Aufbau.
  - **LTCG/IPO abgeschaltet:** In `CMakeLists.txt` ist
    `INTERPROCEDURAL_OPTIMIZATION_RELEASE` für `KLANG`, `KLANGRender`,
    `plaits_dsp` und `braids_dsp` auf `FALSE` gesetzt. Mit MSVC 19.52 war
    /GL + /LTCG auf diesem Projekt ca. 10–12 % langsamer; der Effekt wurde
    besonders deutlich, sobald P4 den großen `processBlock` veränderte.
    Getestet wurden: P4 in separater TU mit LTCG (weiter ~8–11 % langsamer),
    separate TU mit `/GL-` (ebenfalls langsam), P4 mit IPO aus (deutlicher
    Gewinn). Per-TU-Codegen ist daher der neue Release-Standard.

### Getestete und verworfene Hebel

- **P2 Filter-Pack-Cache:** Persistente Packs mit `filterResetEpoch`,
  Validierung über aktive Stimmliste/Koeffizientengruppe und direktem
  `coeffMaker.C`-Sync implementiert. Funktionierte bit-exakt (99,97 % Cache-
  Treffer im Bench), blieb im A/B gegen `bc9a70c` aber bei ±0–1 % (Rauschen).
  Ursache: Im Steady-State kostet die Gruppierung ohnehin nur ~18
  Koeffizientenvergleiche; der Wegfall von R-Gather/Scatter wird durch
  Validierung, C/dC/DB/active/WP-Reset und Maker-Sync fast vollständig
  aufgewogen. Wegen Komplexität zurückgerollt.
- **P3 Envelope-Gruppierung:** Nicht weiter vertieft; der Hauptanteil ist die
  echte Envelope-Berechnung, nicht `sameState`/`copyStateFrom`.
- **Weitere Kleinversuche ohne stabilen Gewinn:** Engine-Parameter-Cache,
  LFO-Rate-Hoisting, SampleRate-Cache, `fillEngineRing`, SIMD-Int16-Konvertierung
  in den Engine-Adapters (letztere nur als Teil von `bc9a70c` im Build).

### Messwerte (A/B, `KLANGRender --bench`, 48 kHz, Block 512)

Minima in µs; Maschine bei Medians teils stark belastet, daher A/B im Wechsel:

| Fall | `bc9a70c` (LTCG) | ohne LTCG (`09a1a99`-Quellen) | `24fb319` (P4 + kein LTCG) | Δ gesamt |
|---|---:|---:|---:|---:|
| 1v Braids K35-OS noFX | 125 | 106 | 105 | −16 % |
| 6v unison6 Braids K35-OS noFX | 394 | 331 | 318 | −19 % |
| 24v unison8x3 Braids K35-OS noFX | 1313 | 1175 | 1117 | −15 % |
| 24v unison8x3 Braids K35-OS noFX modOff | 1302 | 1171 | 1117 | −14 % |
| 24v unison8x3 Braids K35-OS noFX modOnZero | 1407 | 1209 | 1148 | −18 % |
| 24v unison8x3 Braids K35-OS FX | 1989 | 1843 | 1791 | −10 % |
| 24v unison8x3 Braids K35-OS FX tapeSat0 | 1550 | 1412 | 1356 | −13 % |
| 24v unison8x3 Braids Diode noFX | 1087 | 941 | 872 | −20 % |
| 24v unison8x3 Plaits K35-OS noFX | 1604 | 1471 | 1427 | −11 % |

P4-Anteil auf dem Nicht-LTCG-Stand: ca. −3 bis −7 % in 24v/6v, 1v neutral.

### Nulltest

13 Referenz-WAVs, alle **bit-exakt** (SHA-256):

- Bestehend: `klang_render.wav` `72ABC2F52D3114B7`, `render_init.wav`
  `ED53277444D914D4`, `render_ladder.wav` `D8D1A44BDF1D78C7`,
  `render_plaits.wav` `B948BBB8A568AD2F`, `render_sat0.wav`
  `7A43F2139082C0E6`.
- Zusätzlich: `ref_mod_active.wav` `A005E42A85C76FA1`,
  `ref_lfo_sh_random.wav` `18E4A61D87D8F1CE`,
  `ref_slow_env.wav` `2459EA5243EBFB90`, `ref_fast_env.wav`
  `E4892B1332219739`, `ref_poly_unison.wav` `27B5AB9C8F0ED02D`,
  `ref_paraphonic.wav` `DCD43A5F3C4F80A0`, `ref_plaits_multi.wav`
  `E7E6F3D777797FCC`, `ref_braids_fx.wav` `CB75984D3D426188`.
  (Test-Presets/Referenzen liegen unter
  `%TEMP%\opencode\klang-perf\refset\`.)

### Build-/Deploy-Stand

- `KLANGRender`, `KLANG_VST3`, `KLANG_CLAP` (Release) erfolgreich gebaut.
- VST3 nach `..\VST3\KLANG.vst3` deployt (SHA-256-Präfix `DCA6A9D0D48E`).
- CLAP nach `..\CLAP\KLANG.clap` und
  `%LOCALAPPDATA%\Programs\Common\CLAP\KLANG.clap` deployt
  (SHA-256-Präfix `62FDB86F2ACD`).
- Branch `clap-prototype` ist auf `09a1a99` fast-forwarded und enthält
  `24fb319`; ein Merge in `main` steht noch aus.
