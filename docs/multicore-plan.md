# Multicore-Voices — Umsetzungsplan (Grundlage für die nächste Session)

Stand: 2026-01-02. Status: Etappen A–D umgesetzt (Off|On-Schalter mit
Worker-Anzeige, Note-Stack-Gruppen + Worker-Pool max. 4 Worker, Checks und
Doku). `run-checks.ps1`: 40/40 Gates, Nulltest 11/11, Bench 14/14 (Off- und
On-Lauf).
Kurzfassung: Optionaler Schalter „Multicore“ in den Settings, der aktive
Note-Stacks (Stimmen/Unison) blockweise auf Worker-Threads verteilt.
Default **Aus**; der Single-Thread-Pfad bleibt die bit-exakte Referenz.
Der Schalter ist rein additiv — im Off-Modus wird nichts de-optimiert.

## 1. Ziel und Nicht-Ziele

Ziel:
- Schalter in den Settings (`Aus / Auto / 2…N`), global pro Plugin-Instanz
  (nicht Preset-Parameter), persistiert in `Documents/KLANG/ui/gui-state.json`.
- Unison-lastige Patches (z. B. 24 Stimmen Unison 8×3) laufen auf mehreren
  Kernen schneller; typische Patches bleiben unverändert korrekt und
  bit-identisch, wenn der Schalter aus ist.

Nicht-Ziele (v1):
- Keine Aufteilung *innerhalb* eines Unison-Stacks (Lockstep-Sharing bleibt
  intakt, siehe §3). Ein einzelner gehaltener Unison-Akkord profitiert daher
  nicht — das ist eine mögliche spätere Stufe.
- Keine Parallelisierung der Master-FX-Kette (bleibt seriell; siehe §6).
- Keine Erhöhung von `kMaxVoices` (32 Slots, `src/PluginProcessor.h:1029`).
- Keine Änderung am Klang; Off-Pfad bleibt bit-exakt (11/11 Nulltests).

## 2. Wichtige Code-Anker (Stand jetzt)

- `src/PluginProcessor.cpp:4836–10727`: `processBlock`, monolithisch
  (~5900 Zeilen): Param-Snapshot, MIDI/CLAP-Events, Voice-Allokation
  (`startNote` ab 3759), äußerer Chunk-Loop
  `for (offset … += kFilterChunkSize)` ab 6614 (`kFilterChunkSize = 16`),
  darin geteilte LFO-Auswertung (`evaluateChunkLfos`, 1382),
  Amp-/Filter-/Aux-Envelope-Vorausberechnung für Lockstep-Gruppen (ab ~9116),
  Phase 1 Stimmen, Phase 2 Filter-Packs (`filterPacks`, 4 Voices/SSE-Pack,
  ab 10025), Phase 3 Mixdown pro Sample, danach seriell
  `masterFx.process(...)` (~10467).
- Lockstep-Sharing (CHANGELOG ~1344, `docs/performance-optimization.md`):
  Unison-Voices mit identischem Zustand teilen LFO-Auswertung,
  Envelope-Berechnung, Filterkoeffizienten und Filter-SIMD-Packs. Diese
  Optimierungen dürfen **nicht** zerstört werden.
- Settings-Overlay: `shared/film/GuiSettingsOverlay.h` (dort u. a. MCP-Segment
  Off/On als Muster für ein neues Segment/Steuerelement).
- Persistenz-Muster für nicht-Preset-Settings: `gui-state.json` in
  `Documents/KLANG/ui` (z. B. `mcpEnabled`, `filmCpuFallback`; Helfer-Muster
  in `src/KlangMcp.cpp`, `klangMcpGuiStateFile()`).
- UI-Texte/Layout: `ui/settings.json` (Texte), `tools/spacing-expect.json`
  + `KLANGRender --verify-layout` (Gate, falls Settings-Layout sich ändert).
- Bench/Nulltest: `KLANGRender --bench [sec] [blockSize]`,
  `tools/reference-hashes.json`, `tools/run-checks.ps1`,
  `KLANGRender --check-audio-safety` (225 Fälle). Bench-Baseline:
  `tools/bench-baseline.json`.

Messbasis heute (48 kHz, 512 Samples, `min`):
- 24v Unison 8×3 ohne FX: 1,25 ms; mit FX: 1,90 ms → Master-FX ~0,65 ms
  (seriell, stimmenunabhängig!), Voices 1,25 ms.
- 6v Unison 6 ohne FX: 0,35 ms; 1v: 0,13 ms.
- Erwartung Multicore (Note-Stacks als Einheit): 24v mit 2 Workern ~1,5×,
  mit 4 Workern ~1,9–2× (Decke ~2,9× durch seriellen FX-Anteil); 6v mit
  2 Workern ~1,2×; 1 Stack → kein Gewinn.
- Hinweis: Tape-Sättigung wurde bereits optimiert (gemeinsames `coth`,
  SSE2-L/R-Paar in `src/MasterFx.cpp`); vor Messreihen Bench-Baseline
  neu ziehen bzw. mit dem aktuellen Stand vergleichen.

## 3. Architekturentscheidungen (vorab festgelegt)

1. **Arbeitseinheit = Note-Stack** (nicht rohe Voice, nicht SIMD-Pack).
   Grund: Lockstep-Sharing läuft innerhalb eines Stacks. Ein Worker, der
   einen Stack besitzt, behält LFO-/Envelope-Sharing und die
   Filter-Pack-Zuordnung vollständig.
2. **Fork/Join pro DAW-Block**, nicht pro 16-Sample-Chunk (Sync-Overhead).
   Worker rechnen die Ausgaben ihres Stacks für den ganzen Block in private
   Puffer; der Haupt-Thread mischt in fester Voice-Reihenfolge (deterministisch,
   damit auch der Multicore-Pfad bit-stabil bleibt).
3. **Globale/Mono-Zustände** (Mono-LFOs, freilaufende LFO-Clocks,
   Mod-Matrix-/Parameter-Snapshot) werden vor dem Fork einmal auf dem
   Haupt-Thread berechnet und den Workern read-only übergeben. Voice-Allokation,
   Note-On/Off, Stealing, Glide bleiben vollständig vor dem Fork auf dem
   Audio-Thread. Worker fassen nur die Audio-Renderphase an.
4. **Kein Lock/keine Allokation im Audio-Thread:** fester Worker-Pool, in
   `prepareToPlay` erzeugt (Größe nach Setting, gedeckelt auf Anzahl aktiver
   Note-Stacks bzw. Hardware-Kerne), Abbruch/Join in `prepareToPlay` /
   `releaseResources`; Job-Dispatch über atomare Queue/Countdown-Latch,
   Spin-Phase mit Event-Fallback; Worker-Priorität hoch (MMCSS/„Audio“-ähnlich).
5. **Oversubscription:** Default konservativ (z. B. `Auto` = min(2–4, Kerne-1);
   manuell 2…N), Hinweis in der UI; optional später prozessweiter Pool.
6. **Heuristik/Fallback:** Bei < 2 aktiven Stacks, kleinen Blöcken (64)
   oder laufendem Stealing bleibt der Single-Thread-Pfad (immer korrekt).
7. **Schalter ist additiv:** Off = heutiger Code-Pfad, keine zusätzlichen
   Tasks/Puffer/Threads; entweder Pool schläft oder existiert gar nicht.
8. **Format:** Setting-Wert z. B. `multicoreMode` (`off`/`on`) und
   `multicoreThreads` (int) in `gui-state.json`; Lesen über die bestehende
   GUI-State-Persistenz, Anwendung ohne Rebuild (Rescan bzw. nächstes
   `prepareToPlay`). Gegen ein Preset-XML absichern (kein Preset-Parameter,
   `--validate-content`/Preset-Roundtrip unverändert).

## 4. Etappen (MVP zuerst, jede einzeln rücknehmbar)

### Etappe A — Schalter in den Settings („anlegen und testen“)
- `GuiSettingsOverlay`: Multikern-Segment `OFF | ON` mit Tooltip,
  Statuszeile und Strings (`ui/settings.json` Schema 34 + eingebetteter
  Fallback). Auto wählt anhand der physischen Kerne 2..4 Worker
  (`clamp(physische Kerne - 1, 2, 4)`; auf 6-Kern-CPUs also 4), Maximal 4
  Worker (8/16 entfernt, da Oversubscription Störgeräusche/Dropouts
  verursachte). Manuelle Thread-Zahlen bleiben nur als interner
  `gui-state.json`-Override (`"multicoreMode": "manual"`,
  `"multicoreThreads": 2|4`) für Benchmarks erhalten und werden auf 2..4
  geklemmt.
- Speichern/Laden in `gui-state.json` analog `mcpEnabled`; Benachrichtigung
  an den Processor (setter, thread-safe, nimmt Effekt ab nächstem Block /
  `prepareToPlay`). Format: `"multicoreMode": "off" | "on" | "manual"`,
  `"multicoreThreads": 4` (Default Off / 4); Presets enthalten die Keys nicht.
- Processor-Feld + Getter/Setter + Statusanzeige; noch **ohne** Worker-Wirkung
  (nur Zustand + Persistenz + Log/Anzeige). Layout-Check (`--verify-layout`)
  und Content-Check anpassen.
- Akzeptanz: Schalter umlegen (wirkt sofort im Processor-Zustand und wird
  sofort in `gui-state.json` geschrieben), Plugin schließen/öffnen → Zustand
  bleibt (Persistenztest, kein Neustart für die Anwendung nötig); Presets
  ändern den Schalter nicht; Off-Pfad unverändert.
- Umschalten im Betrieb: Ab Etappe C wirkt die Änderung ab dem nächsten
  Audio-Block ohne Editor-/Plugin-Neustart. Der Worker-Pool wird in
  `prepareToPlay` fest (Maximalgröße) angelegt; Modus/aktive Workerzahl liest
  der Audio-Thread atomar pro Block (keine Allokation/kein Lock im Audio-Thread).

### Etappe B — Refactoring (verhaltensgleich)
- Die Render-Innenschleife pro Note-Stack in eine aufrufbare Funktion ziehen
  (Stack-Kontext: Voice-Liste, Scratch-Puffer, geteilte Vorausberechnungen),
  zunächst rein sequenziell für den Single-Thread-Pfad.
- Akzeptanz: Nulltests 11/11 bit-exakt, Bench `min` unverändert (±Messrauschen),
  Audio-Safety 225/225.

### Etappe C — Worker-Pool + Multicore-Pfad
- Pool-Lebenszyklus in `prepareToPlay`/`releaseResources`; Task-Verteilung
  über Stacks, private Puffer, geordnete Summierung; Heuristik/Fallback.
- Schalter ist erst jetzt wirksam; Default Aus.
- Akzeptanz: `--bench`-Fälle (24v Unison, 6v, 1v, mit/ohne FX, Block 64/128/512)
  zeigen erwarteten Gewinn bei ≥2 Stacks; Off-Pfad bit-exakt; On-Pfad
  klanggleich (nach Möglichkeit ebenfalls bit-exakt über feste Summenreihenfolge
  — sonst dokumentiert „gleicher Klang, andere Bits“); Audio-Safety in beiden
  Modi; keine Dropouts/Deadlocks bei Noten-Stakkato, Stealing, Glide,
  Preset-Wechsel mitten im Block, `prepareToPlay`-Wechsel (SR/Blockgröße),
  mehrere Instanzen.
- Umsetzung: Ein Worker-Session pro DAW-Block (Threads schlafen zwischen
  Blöcken am Condition-Variable), im Block selbst kooperative Chunk-Übergabe
  alle 16 Samples (Chunk-Vorbereitung/Mixdown auf dem Audio-Thread, Gruppen in
  privaten Puffern, geordnete Summe). Fallback auf den Single-Thread-Pfad bei
  <96 Samples, <2 aktiven Note-Stacks, Stealing/pending Note, paraphonischem
  Modus, nicht-mono LFO-Zufallsformen (S&H/Smooth Random teilen RNG) oder
  nicht verfügbarem Pool. Note-Stack-IDs (`Voice::stackId`) werden in
  `startNote`/`startVoiceNow` vergeben. Der Fused-Scalar-Pfad läuft ebenfalls
  nur über die Voices der eigenen Gruppe (Fix gegen Mehrfachverarbeitung bei
  leerer/kleiner Gruppe).

### Etappe D — Verifikation/Release
- `pwsh tools/run-checks.ps1` (40 Gates, Nulltests, Bench) mit
  Default-Einstellung **Aus**; zusätzlich manueller/automatisierter Lauf mit
  Multicore an. Referenz-Hashes nur bei beabsichtigter Änderung aktualisieren
  (soll nicht nötig sein). Doku: `docs/performance-optimization.md`,
  `CHANGELOG.md`, Manual-Settings-Abschnitt.

## 5. Testfälle für die Session

- Schalter persistiert (Neustart), Default Aus, Preset-Wechsel neutral.
- 1 Stack (Unison 8, 1 Note): fällt auf Single-Thread zurück (kein Gewinn,
  keine Fehler).
- 3 Stacks (Unison 8×3, 24v): Benchmark-Vergleich Off vs. 2/4 Threads.
- 64er-Block: Heuristik/Fallback prüfen.
- Mehrere Instanzen gleichzeitig (Oversubscription), während Noten laufen.
- Noten-Stakkato/Stealing/Glide/All-Sound-Off mit Multicore an.
- Audio-Safety 225 Fälle (beide Modi), `--verify-layout`, `--validate-content`.

## 6. Offene Punkte / Risiken

- Serieller Master-FX-Anteil (~0,65 ms/Block) deckelt den Nutzen; er ist
  unabhängig von Stimmenzahl. Zusätzliche FX-Optimierung lohnt separat
  (Tape-Sättigung ist bereits verbessert; Rest Comp/IR/Wow-Flutter).
- Aufteilung *innerhalb* großer Stacks (SIMD-Pack als Einheit, doppelte
  Envelope-/LFO-Berechnung) ist eine spätere Option, nicht v1.
- Pflegeaufwand zweier Render-Pfade → klare Trennung, Off-Pfad als Referenz
  in der Testpipeline verankert.
- Thread-Priorität/Oversubscription unter Windows/Host prüfen; kein
  Affinity-Gefrickel.
- Kein Commit/Push ohne Freigabe; Experimente in eigenem Worktree.
