# Performance-Optimierung (DSP / Audio-Thread)

Stand: 2026-12-15, Version 1.3.0.

Alle Änderungen sind klangneutral ausgelegt und, wo möglich, per Nulltest
(byte-identische WAV-Ausgabe alt vs. neu) abgesichert. Die Compressor- und
Tape-Signalverarbeitung blieb bewusst unverändert.

## 2026-01-02 - Multicore-Voices und bit-exakte Master-FX-Mikrooptimierungen

### Multicore-Voices (Settings -> MULTICORE: Off | On)

- **Arbeitseinheit Note-Stack:** `startNote`/`startVoiceNow` vergeben eine
  `stackId` pro Note-Stack (Unison-Voices teilen sie). Der Render-Innenschleife
  arbeitet pro Stack-Gruppe; Lockstep-Sharing (LFO, Envelopes, Filterkoeffizienten,
  Filterpacks) bleibt innerhalb der Gruppe erhalten. Cross-Stack-Sharing wird
  nur noch gruppenintern genutzt; die per-Voice-Ergebnisse bleiben gleich.
- **Pool/Handoff:** persistenter `klang::MulticorePool` (max. 4 Worker; Pool-
  Threads schlafen zwischen DAW-Blöcken am Condition-Variable). Pro Block läuft
  eine Session; die Chunk-Vorbereitung (Sequencer, Mono-LFOs, gemeinsame
  Smoother) bleibt auf dem Audio-Thread, Gruppen rendern parallel in private
  Puffer, der Audio-Thread mischt in fester Gruppen-/Voice-Reihenfolge und macht
  Master-Fade, Buffer-Write und Spektrum-Tap. Kein Lock/keine Allokation im
  Audio-Thread; heiße Pool-Atomics sind auf eigenen Cache-Lines ausgerichtet.
- **On-Auswahl:** `clamp(physische Kerne - 1, 2, 4)` (Windows: physische Kerne
  über `GetLogicalProcessorInformationEx`, sonst Logical/2-Fallback). Auf einem
  6-Kerner also 4 Worker. `multicoreMode` (`off`/`on`, alte `"auto"`-Werte
  werden gelesen) und `multicoreThreads` (2/4) stehen in
  `Documents/KLANG/ui/gui-state.json`; manueller Override nur intern
  (`"manual"`) für Benchmarks. Presets enthalten die Keys nicht.
- **Fallbacks auf Single-Thread:** <96 Samples, <2 aktive Note-Stacks, aktiver
  Steal/pending Note, paraphonischer Modus, nicht-mono LFO-Zufallsformen
  (S&H/Smooth Random teilen RNG) oder nicht verfügbarer Pool.
- **Wichtiger Fix im Refactor:** Der Fused-Scalar-Pfad muss die gruppen-lokale
  `chunkActive`-Liste verwenden; vorher scannte er bei leerer/kleiner Gruppe
  alle 32 Voices und verursachte Parallel-Duplikate/Störgeräusche.
- **Stabilität:** 8/16-Lanes wurden entfernt/auf 4 geklemmt, weil Oversubscription
  auf 6 Kernen zu Dropouts/Knacksern führte. Audio-Thread wartet ohne frühes
  `yield()`, Pause-Spin im Audio-Thread, Yield-Backoff in Worker-Wartezeiten.
- **Verifikation:** `pwsh tools/run-checks.ps1` -> 40 Gates, Nulltest 11/11,
  Bench 14/14 (Off); zusätzlicher Lauf mit `multicoreMode: "on"` -> 40 Gates
  (`-SkipNulltest`), Bench 14/14, repräsentative Off/On-Renders bit-identisch.

### Master FX - bit-exakte Mikrooptimierungen

- **IR-Crossfade:** `std::cos`/`std::sin` nicht mehr pro Sample im Siedezustand;
  der Mix-Wert wird gecacht und bei Gleichheit wiederverwendet. Pre-Delay- und
  Crossfade-Schleifen nutzen rohe Buffer-Pointer; `wetBuffer.clear()` vor dem
  vollständigen Kopieren entfällt.
- **Tape Wow/Flutter:** Flutter-LFO (`3 x std::cos` pro Sample) wird nur noch
  berechnet, wenn `dSlewFlutter != 0` (in vielen Presets `flutterDepth = 0`);
  Phasen laufen weiter. Wow-Delay nutzt Pointer, ein `++`/Vergleich-Wrapping
  statt Modulo und hoisted Delay-Read/Write-Pointer.
- **Compressor:** Der separate Input-Meter-Pass ist in den Processing-Loop
  gefaltet (Bypass-Pfad identisch); der Meter liest weiterhin den unbearbeiteten
  Samplewert.
- **Nulltest:** Alle 11 Fälle erzeugen vor/nach diesen Änderungen exakt dieselben
  SHA-256-Hashes; die 11 Referenz-Hashes in `tools/reference-hashes.json` wurden
  auf den bereits im HEAD geänderten Sound-Stand aktualisiert (vorherige
  Referenz-Hashes waren seit dem Per-Voice-Amp/SumVolume-Commit stale).

### Weitere Optimierungsmöglichkeiten (noch offen, nicht umgesetzt)

- **Bit-exakte Restpunkte:** Compressor-Meter-Pass ist umgesetzt; weitere
  Pointer-/Loop-Hygiene in seltenen Pfaden (z. B. Crossfade-/Silence-Pfade).
- **Nicht bit-exakt, großer Hebel:** Tape-Hysterese (`std::tanh`/`coth` in
  double per OS-Sample, ~8 `tanh` pro Stereo-Sample); vektorisierte/approximierte
  `tanh`-/Langevin-Berechnung würde Tape deutlich entlasten, ändert Klangbits.
- **Nicht bit-exakt:** Compressor-Gain in linearer Domäne (ein `pow` statt
  `log10` + `powf`), Wow-LFO als komplexer Rotator/Tabelle statt `std::cos` pro
  Sample, optional Fast-Exp2/Log2-Approximationen - jeweils mit neuer
  Referenz-Hash-Freigabe und Hörcheck.
- **Strukturell:** echter Per-Block-Fork/Join (Driver-Stack erzeugt
  Chunk-Globals, weitere Stacks laufen blockweise parallel) würde die 16
  Chunk-Barrieren pro 256er-Block entfernen und wäre Voraussetzung für >4
  Worker auf Many-Core-CPUs; außerdem Cache-Line-Padding der Shared-Scratch-
  Arrays (`voicePan*`, `voiceNoise*`, `voiceEnv*`, `voiceFilterInput/R`) gegen
  False Sharing.
- **CLAP optional:** `clap.thread-pool`-Backend mit eigenem Pool als Fallback;
  im aktuellen VST3/CLAP-Pfad nicht aktiv.
- **Decke:** Der serielle Master-FX-Anteil (~0,33 ms/256 Samples; Comp/IR/Tape)
  limitiert den Multicore-Gewinn unabhängig von der Stimmenzahl; weitere
  Multicore-Skalierung braucht zuerst eine effizientere Master-FX-Kette.

## 2026-12-28 - Phase-Weave-SSE, Stereo-Filterpack und effektive Unison-Anzeige

- **Phase Weave (`vendor/eurorack/plaits/dsp/engine2/phase_weave_engine.cc`):**
  Die vier phasenversetzten Harmonic-Lanes werden gemeinsam per SSE2
  ausgewertet (Chebyshev-Rekursion über 8 Partials); die Sinus-Lookups und
  alle Ein-/Ausgangsoperationen bleiben unverändert. Ergebnis ist
  byte-identisch (Phase-Weave-Preset-Render-Hash vor/nach der Änderung gleich).
- **Stereo-Filterpack (`src/PluginProcessor.cpp`):** Native/intern stereo
  arbeitende Stimmen (u. a. Phase Weave, Chords/Swarm mit Pan Spread) liefen
  bisher pro Kanal als einzelner 4-Lane-SSE-Aufruf mit drei ungenutzten Lanes
  (12 Stimmen = 24 Aufrufe). Der Filterpack enthält jetzt Kanäle als Lanes
  (linker/rechter Zustand eines oder zweier Lockstep-Voices in einem Aufruf);
  Oversampling-, Keyboard-/Scatter- und NaN-Pfade bleiben pro Lane identisch.
- **Unison-Wertanzeige:** Bei Modellen mit internen Quellen (Braids `//x3`,
  `-_x3`, `/\x3`, `SIx3`, `uuuu`, `WTx4`; Plaits Chords, Swarm) zeigt der
  Unison-Readout den effektiven Source-Count (`unison × intern`, begrenzt
  durch Voices) statt der reinen Synth-Voice-Anzahl; reine Single-Source-
  Modelle bleiben unverändert.
- **Messung (`--bench 1.0 128`, 48 kHz, 12 Voices, Unison 2, 6-Note-Chord,
  Plaits Phase Weave, ohne Master-FX):** vorher mean ≈ 400 µs/p95 ≈ 443 µs,
  nachher mean ≈ 307 µs/p95 ≈ 350 µs (≈ -23 % CPU); `run-checks` 39/39,
  Nulltest 11/11, Bench 14/14.

## 2026-12-28 - Audio-Mikro-Paket (Master-FX, klangneutral)

- **`prepareTapeLossCoefficients` strikt in `prepare()`:** Die ChowTape-
  Verlustfilter-Koeffizienten (30/15 ips) werden ausschließlich in
  `MasterFxChain::prepare()` gebaut. `configureTapeLoss()` fällt nicht mehr
  rekursiv auf eine Neuerzeugung zurück; ein `reset()` vor `prepare()` lässt
  den Zustand einfach gebypassed.
- **Weitere Koeffizienten ohne Audio-Thread-Allokation:** Der feste
  Tape-Tone-Shelf (7 kHz) wird ebenfalls in `prepare()` gebaut; die
  IR-Low-Cut-Koeffizienten werden einmal vorbereitet und bei Cutoff-Änderungen
  in-place über `ArrayCoefficients::makeHighPass` aktualisiert (gleiche
  Koeffizienten, kein neues `ReferenceCountedObject` pro Block).
- **Tape-Loss-Fastpaths:** Bei `tapeSpeed = Off` wird der Puffer nicht mehr
  Sample für Sample durch die Bypass-Prüfung geschickt; im aktiven Pfad und im
  Crossfade werden Bypass-Flags sowie FIR-/Bump-Filter pro Kanal aus der
  Sample-Schleife gezogen.
- **Verifikation:** `pwsh tools/run-checks.ps1` -> 39/39, Nulltest 11/11
  (byte-identisch), Bench 14/14.

## 2026-12-28 - GPU-Film-Bloom (Zwei-Pass) und CPU-Fallback-Grain

- **GPU-Film-Shader (`shared/film/MonitorEffectGL.h`):** Der bisherige
  24-Tap-Glow (3 Ringe x 8 Samples pro Vollbild-Pixel) ist durch einen
  echten Zwei-Pass-Bloom ersetzt:
  1. Bright-Pass in ein halb aufgelöstes `OpenGLFrameBuffer` (`bloomA`),
     weiterhin mit derselben Luminanz-Schwelle pro Quell-Sample (2x2-Abdeckung
     je Bloom-Texel).
  2. Separabler 9-Tap-Blur horizontal (`bloomA -> bloomB`) und vertikal
     (`bloomB -> bloomA`), Support 8 Design-Pixel.
  3. Finaler Film-Shader liest `bloomA` als eine Textur (Unit 2) und macht
     weiterhin Gamma-Anhebung/Boost, additive Gewichtung (`filmGlow * 0.38`),
     Grain, Dropdown-Halo und Intro-Fade.
  Statt 24 Vollbild-Textursamples pro Pixel laufen nun ein Bright-Pass
  (halbe Auflösung), zwei kleine Blur-Pässe und ein einzelner Bloom-Sample im
  Composite; Buffer werden bei Größenänderung/Kontextschluss sauber
  released. CRT-Legacy-Zweig bleibt unverändert.
- **Dropdown-Halo als eigener begrenzter Pass:** Der 26-Design-px-Halo um
  offene Listen wird nicht mehr pro Vollbild-Pixel (zwei Rect-SDFs + bis zu
  neun Taps) im Composite ausgewertet, sondern in einem separaten Pass nur
  über der Vereinigung der erweiterten Halo-Bounding-Boxen gezeichnet
  (Premultiplied-Alpha-Blending, mathematisch gleiche Mischung). Außerhalb
  des Bandes läuft keine Halo-Berechnung mehr.
- **GPU-Kontext:** Der Fullscreen-GraphicsContext bleibt bewusst pro Frame
  frisch: sein Clip-Zustand darf nicht über Frames persistieren (der Halo-Pass
  verengt den Clip), und ein Cache über Host-Resizes hielt zuvor einen alten
  Framebuffer. Nach einem Kontextverlust (`openGLContextClosing` nach bereits
  präsentierten Frames) wechselt der Editor temporär auf den CPU-Film-Effekt
  und verbindet den GL-Kontext per `reconnect()` erneut, statt dauerhaft auf
  CPU zu bleiben.
- **CPU/GPU-Parität (umgesetzt, 28.12.2026):** `FilmEffect` (CPU/Snapshot)
  bildet den GPU-Bloom jetzt mit denselben Schritten nach: halb aufgelöster
  2x2-Bright-Pass mit Luminanz-Schwelle pro Quell-Sample (`0.55`, Divisor
  `0.35`), separabler 9-Tap-Gaussian in H/V (`0.224 / 0.192 / 0.121 / 0.056 /
  0.019`, Support 8 Design-px bei 1x) und bilineares Upsampling im Composite
  mit demselben Gamma-Boost (`pow(luma, 0.55)`). Grain nutzt wie der Shader
  die Design-Koordinaten (`designSize`) inkl. GL-basierter Y-Orientierung
  (CPU-Tile-Zeile gespiegelt zur Top-down-Bildzeile). Der Dropdown-Halo läuft
  auf der CPU nur noch innerhalb der 26-Design-px-Bounding-Box der offenen
  Rects (wie der begrenzte GPU-Pass), mit bilinearen Taps und derselben
  premultiplied-Mischung; der Intro-Fade wird vor dem Halo angewandt wie im
  GPU-Blend. Der schlanke Live-CPU-Fallback (GPU nicht verfügbar oder
  `filmCpuFallback`) bleibt bewusst ohne Bloom/Halo (nur gecachtes Grain-Tile).
  Restunterschiede: GPU-Float-/GL-Filter-Rundung und die im GPU-Pfad
  dokumentierte Skalierung der Halo/Bloom-Supportbreite bei HiDPI; Snapshots
  sind die CPU-Referenz.

- **Scope-Publishing:** Der Scope-Ring (32.768 Samples) ist bereits lock-free:
  der Audio-Thread schreibt pro Sample atomar und veröffentlicht Schreib-/
  Gültigkeitsposition einmal pro Block per Release; die UI liest in höchstens
  zwei zusammenhängenden Läufen mit Acquire. Kein Mutex und kein zusätzlicher
  Triple-Buffer nötig (Single-Writer, UI kopiert nur ein kurzes Fenster).
- **CPU-Fallback:** Statt eines vollflächigen `ImageEffectFilter`
  (Full-Editor-Offscreen + Per-Pixel-Grain bei jedem Scope-/Graph-Repaint)
  wird ein einmaliges 256x256-ARGB-Grain-Tile gecacht und in
  `paintOverChildren` nur noch gekachelt geblittet; Intro-Fade ist ein
  Alpha-Overlay. Glow/Halo bleiben im CPU-Fallback aus.
- **Verifikation:** `KLANGRender --check-film-cpu` als Gate (JSON-Force,
  Settings-Hinweis, Normalmodus); `run-checks` 39/39 in Default- und
  CLAP-Build, Nulltest 11/11, Bench 14/14. GPU-Shader wurden zusätzlich per
  WebGL-GLSL-Compile/Link geprüft.

## Messmethode

- `KLANGRender --bench 2 512` (48 kHz, 512 Samples, 2 s Audio pro Fall,
  64 Warm-up-Blöcke, nur `processBlock`).
- Ausgegeben werden Wall-Clock-Zeiten pro Block (`mean`, `min`, `median`,
  `p95`) sowie Thread-CPU-Zyklen; die stabilsten Vergleiche liefert die
  minimale Blockzeit (`min`), weil sie Preemption-Spitzen ausblendet.
- Vergleichsbasis: Commit `abf125c` (`HEAD` vor diesen Änderungen) in einem
  separaten Worktree, mit identischem Benchmark-Harness und identischem
  IR-Pfad. Median aus zwei Läufen.
- `--bench`-Fälle: 1 Stimme; 6 Stimmen Unison; 24 Stimmen Unison (3 Noten ×
  Unison 8), Braids K35 mit/ohne Oversampling, Diode, Plaits sowie mit
  Master-FX (IR + Compressor + Tape).

## Ergebnis alte vs. neue Version

Minimale CPU-Zeit pro 512-Sample-Block (kleiner ist besser):

| Fall | Alt | Neu | Gewinn |
|---|---:|---:|---:|
| 1 Stimme, Braids K35, ohne Master-FX | 348,8 µs | 133,2 µs | −61,8 % |
| 6 Stimmen Unison, Braids K35, ohne Master-FX | 765,6 µs | 410,4 µs | −46,4 % |
| 24 Stimmen Unison, Braids K35, ohne Master-FX | 2328,6 µs | 1399,0 µs | −39,9 % |
| 24 Stimmen Unison, Braids Diode, ohne Master-FX | 1907,4 µs | 1090,5 µs | −42,8 % |
| 24 Stimmen Unison, Plaits K35, ohne Master-FX | 2564,2 µs | 1624,8 µs | −36,6 % |
| 24 Stimmen Unison, Braids K35, mit Master-FX | 2868,2 µs | 2071,3 µs | −27,8 % |

Hinweis: In den „ohne Master-FX“-Fällen enthält der Gewinn zusätzlich den
neuen IR-Bypass, da die alte Version die IR-Faltung auch bei deaktiviertem
Master-FX ausgeführt hat. Der reine DSP-Gewinn mit eingeschaltetem
Master-FX liegt bei ca. 28 %.

## Umgesetzte Maßnahmen

- **Realtime-Safety / Parameterzugriff:** Sequencer-Parameter (`seqStep*`,
  `seqStepOn*`) werden über vorab aufgelöste `std::atomic<float>*` gelesen
  statt alle 16 Samples per String-Konkatenation + Map-Lookup. Alle statischen
  APVTS-Parameter sind im Konstruktor als Pointer gecacht.
- **Hoisting pro Chunk/Block:** Noise-Tilt-Gains und `lpCoeff`, Pan-Gains,
  `filterMakeupFor`, LFO-Kurvenexponent und `scopeVoice`-Atomic werden nicht
  mehr pro Sample/Stimme neu berechnet; `renderEngineBlock` ohne unnötige
  Zero-Initialisierung.
- **Filter-Koeffizienten-Sharing:** `MakeCoeffs` läuft pro Chunk nur einmal
  je identischer Koeffizienten-Konfiguration (Unison-Lockstep). Die Freigabe
  prüft Note, Resonanz, `FirstRun` und den kompletten `coeffMaker`-Zustand;
  sonst Einzelpfad.
- **4-Voice-SIMD-Filterpack:** Bis zu vier Stimmen mit identischen
  Filterkoeffizienten werden in die vier unabhängigen sst-Filter-Lanes gepackt
  (Lane = Stimme, nicht 4 aufeinanderfolgende Samples). Oversampling packt
  Even/Odd in der gleichen Auswertungsreihenfolge wie der Skalar-Code;
  pro Lane eigene Zustände/`DB`/`active`/`WP`. Fallback auf Skalar bei
  abweichenden Koeffizienten, Voice-Stealing, NaN-Reset oder Block-Ende.
- **Unison-Lockstep-Envelopes:** Filter- und Aux-Envelope werden pro Chunk
  einmal pro Gruppe mit identischem Zustand berechnet; die Amp-Envelope wird
  pro Gruppe vorausberechnet und im Sample-Loop abgespielt. Strenge
  Zustandsgleichheit, Fallback/Live-Verarbeitung bei Stealing.
- **Aktive-Stimmen-Liste + Fused Path:** Pro Chunk einmalige Liste aktiver
  Stimmen; wenn kein SIMD-Pack existiert, läuft der ursprüngliche fused
  Single-Pass-Pfad, damit kleine Stimmenzahlen nicht durch die Phasen-Aufteilung
  teurer werden. Für den Pack-Pfad werden Pre-/Filter-/Post-Phase über eine
  gemeinsame Post-Funktion bedient.
- **Mod-Matrix:** Kompakte Enabled-Slot-Liste pro Block; deaktivierte Slots
  kosten keine Schleifen-Iterationen mehr.
- **IR-Bypass:** `processIr` überspringt Faltung, Pre-Delay, Low-Cut und
  Crossfade, sobald der Mix auf 0 ausgefadet ist (50 ms Anti-Klick-Fade).
  Beim Re-Engage werden Convolution, Delay-Line und Filter zurückgesetzt.
- **Build:** LTCG (`/GL` + `/LTCG`) und `/Gy` für MSVC-Release-Targets
  (`KLANG`, `KLANGRender`, `plaits_dsp`, `braids_dsp`).

## Gemessene, aber nicht umgesetzte Optionen

- **AVX2 (`/arch:AVX2`):** im Benchmark kein Vorteil (Unterschied im
  Messrauschen, Tendenz eher etwas langsamer), daher verworfen und als
  Build-Option entfernt.
- **Ringgröße `kRingSize` 32768 → 2048:** kein messbarer CPU-Unterschied
  (±0,7 %); nur Speicherbedarf sinkt (128 KB → 8 KB pro Stimme). 32768 bleibt
  wegen Sicherheitsmarge für große Host-Blöcke.
- **AoS→SoA:** Ringverkleinerung ohne Effekt; zusätzlich Test mit +256 KB
  Padding pro `Voice` (ca. 3× Footprint/Stride) ergab nur 0,3–2,8 %
  Unterschied. Cache-/Stride-Lokalität ist kein Engpass; kompletter
  SoA-Umbau lohnt sich nicht.
- **Mod-Matrix-Sharing:** Kosten der 10-Slot-Matrix liegen im Messrauschen
  (< ~1 %); Sharing der Ergebniswerte lohnt den Aufwand nicht.
- **Compressor-/Tape-Vereinfachung:** bewusst nicht angefasst (klangrelevant,
  Tape bewusst „warm gehalten“).

## Verifikation / Nulltests

Byte-identische WAV-Ausgabe (alt vs. neu bzw. mit/ohne Diagnose-Schalter):

- „Epic Saw Pad Unison“ mit 24 Stimmen, Unison 8×3, Filter K35 (OS),
  Vintage Ladder, Diode, Cascade und Plaits.
- Stealing-/Stimmenmangel-Szenarien.
- Presets mit aktiven Mod-Matrix-Routen bzw. IR aus: Chip Cymbals, Dirty
  Pulse, High Modem Sounds, Epic Saw Pad, Init.
- IR aktiv: Convolution-Reset beim ersten Block verändert die Ausgabe nicht.

## Diagnose-Schalter und Benchmark

- `KLANGRender --bench [secondsPerCase] [blockSize]` — Benchmark-Matrix
  (inkl. `modOff`/`modOnZero`).
- `KLANG_NO_FILTER_OS=1`, `KLANG_FORCE_FILTER_OS=1`, `KLANG_FILTER_TEST_HZ`
  — bestehende Filter-/OS-Diagnose.
- `KLANG_NO_COEFF_SHARING=1`, `KLANG_NO_FILTER_PACK=1`,
  `KLANG_NO_ENV_SHARING=1` — A/B-Nulltests der neuen Pfade.

## Host-Test

VST3-Release-Build (LTCG, AVX2 aus) in Bitwig Studio geladen, Akkord auf
Track 0 gespielt: Master-Peak 0,357 / RMS 0,338, Audio-Engine aktiv, keine
Fehler; Gerät danach entfernt und GUI-State/Trackname wiederhergestellt.

## Runde 27.12.2026 (Scope, MasterFX, GPU-Pfad, Filterpack)

- **Scope-Anzeige:** neuester Trigger statt ältestem im 8192-Sample-Verlauf;
  Audio-Lesefenster auf `window + 2*Periode + 8` reduziert (kein 8192-Minimum
  mehr); Audio-/LFO-Trace auf ~2 Punkte/Pixel dezimiert; `juce::Path` als
  Member; Scope-APVTS-Switches (`getScopeMode`) gecacht; VBlank-/Timer-Arbeit
  pausiert bei verdecktem Editor.
- **Scope-Publishing:** Ringcursor/Valid-Count/Revision werden nur noch einmal
  pro Block veröffentlicht (`publishScopeHistory`), nicht mehr pro Sample;
  die Audio-Historie bleibt dabei dieselbe. Der Filter-Spektrum-Ring wird nur
  noch beschrieben, solange `FilterResponseGraph::setAnimationEnabled(true)`
  einen Konsumenten aktiviert hat.
- **Filterpack:** Kandidaten werden über die bereits vorhandene
  `coeffGroups`-Zuordnung vorgefiltert, statt pro Chunk alle Paare über
  `n_cm_coeffs` zu vergleichen; `sameFilterCoeffs` bleibt als exakte Absicherung.
- **Per-Sample-Overhead:** `voiceReady`/`filteredByPack` als 32-bit-Masken
  statt 24er-Bool-Fills; aktive Stimmenliste pro Sample aus dem
  `chunkActive`-Snapshot statt Vollscan über alle Stimmen.
- **MasterFX:** APVTS-Zeiger einmalig im Konstruktor gecacht (`readParam`/
  `readBool` ohne Parameter-Map-Lookup pro Block).
- **GPU/CPU-Film:** `FilmEffect`-Prefix-Puffer als Member (keine
  Neu-Allokation pro Frame); `MonitorEffectGL` cached die Bloom-FBOs pro
  Geometrie, hält den Fullscreen-Graphics-Context aber pro Frame frisch
  (Clip-Zustand darf nicht über Frames persistieren, siehe 28.12.2026).
- **Verifikation:** `tools/run-checks.ps1` 37/37, Nulltest 11/11,
  Bench 14/14; `--check-scope-clock`, `--check-scope-switch` OK.

---

## 2026-12-16 — Idle-Bypass, Master-FX- und Prolog-Optimierungen (klangneutral)

Alle Änderungen sind per Nulltest bit-exakt abgesichert: 14 Referenz-WAVs
(SHA-256; u. a. `idle_render`: Note → 5 s Stille → Re-Entry), verglichen
gegen den pristine Release-Stand `658bc82`. Hashliste und Kommandos:
`%TEMP%\opencode\klang-perf\k1refs\hashes.txt`.

### Messbasis (pristine `658bc82`, 48 kHz, Block 512, min)

| Fall | min | Bemerkung |
|---|---:|---|
| Idle, FX default (IR + Comp + Tape) | 452,3 µs | ≈ 4,2 % eines Kerns pro stiller Instanz |
| Idle, FX tapeSat0 | 230,8 µs | |
| Idle noFX | 34,4 µs | Chunk-Loop + Prolog auf Stille |
| Fixkosten pro Block | ≈ 11,4 µs | aus Blockgrößen 64/128/512 abgeleitet |

Der Idle-Fall war der größte Hebel: die Master-FX-Kette arbeitet
signalunabhängig weiter (FFT-Faltung, Hysterese auf Nullsignal).

### K1 — Idle-Bypass für IR und Tape (`src/MasterFx.cpp`)

- `process()` scannt den Voice-Mix bitwise auf 0.0 (Early-Exit auf dem
  ersten Nichtnull-Sample); nach `kIdleGateSeconds = 2,0 s` Stille werden
  IR- und Tape-Stage übersprungen, Amp- und Compressor-Stage laufen weiter
  (die Compressor-Envelope braucht ~27 s bis exakt 0,0).
- `advanceIrSilence()`/`advanceTapeSilence()` replizieren den
  zustandsbewegenden Teil des vollen Pfades exakt: Wow/Flutter-Phasen pro
  Sample (inkl. Per-Block-Drift-Draw und OU-Noise-Draws bei Varianz > 0),
  Delay-Line-Nullschreiben + Write-Index, Warmup-Zähler, alle
  setTargetValue/skip-Aufrufe. Bei laufendem Smoother-Ramp oder
  Stage-Re-Enable läuft derselbe Block komplett über den vollen Pfad
  (skip(n) ist während eines Ramps nicht sample-identisch zu n ×
  getNextValue()).
- Bit-exakt-Argument: bei Engagement sind alle übersprungenen Zustände
  exakt 0.0 (FTZ): IR-Puffer nach ≤ 0,565 s, Pre-Delay-Linie, Hysterese und
  Oversampler bei H = 0, DC/Tone/Loss-/Head-Bump-Filter ≤ ~0,6 s. Langsamer
  Zustand ist der 20-Hz-IR-LowCut mit ≤ 1,55 s → 2,0 s Schwelle mit ~30 %
  Margin.
- A/B-Schalter `KLANG_NO_IDLE_BYPASS=1`; `idle_render`/`idle_sat0` mit und
  ohne Bypass hash-identisch.
- Ergebnis: **Idle FX 452,3 → 54–62 µs min (−86 %)**, Idle tapeSat0
  230,8 → 54–63 µs; aktive Fälle unverändert. Eine stille KLANG-Instanz
  lastet die DAW damit von ~4,2 % auf < 1 % eines Kerns.

### K2 — Master-FX-Micro-Paket (`src/MasterFx.cpp/.h`)

- **K2a** IIR-Koeffizienten-Cache: `makeHighPass`/`makeHighShelf` haben
  pro Block neue ReferenceCountedObjects allokliert (IR-LowCut + Tape-Tone)
  → einmalig bauen/cachen; keine Heap-Allokation mehr auf dem Audio-Thread.
- **K2b** Compressor-Makeup: 2 × `decibelsToGain` (powf) pro Sample nur bei
  laufendem Smoother, sonst 1 × pro Block (Idle-Floor 62 → 54 µs).
- **K2c** `processAmp`: DC-Dead-Stores nur beim Übergang sat→linear; die
  zwei eingangsunabhängigen tanh-Terme nur bei geändertem Gain/Sat
  (Ersparnis nur bei Amp > 0 dB).
- **K2e** `tapeDryBuffer`/`tapeDoubleBuffer` `setSize` ohne clear (werden
  sofort vollständig überschrieben).

### K3 — processBlock-Prolog (`src/PluginProcessor.cpp/.h`)

- 40 Mod-Matrix-String-Lookups pro Block (10 Slots × 4 ×
  `getRawParameterValue`, je eine `std::map`-Baumsuche) → gecachte
  `std::atomic<float>*`-Pointer.
- `lfoRate`/`lfo2Rate`-Ranges, `cutoff`-Parameter und die 10 CLAP-only
  Ranges einmal in `cacheParameterPointers()` cachen.
- `setShapes`-Early-Out im Envelope (216 jlimits pro Block entfallen).
- Ergebnis: **Fixkosten 11,4 → ~4,5 µs pro Block**; 1v@64: 23,1 → 16,0 µs
  (−31 %). Wichtig für kleine Host-Puffer und CLAP-Subblocks bei
  polyphoner Host-Modulation (der Wrapper splittet bei PARAM-MOD-Events
  auf das 64er-Raster, `CLAP_ALWAYS_SPLIT_BLOCK` bleibt 0).

### Getestet und verworfen (16.12.2026)

| Hebel | Test | Ergebnis |
|---|---|---|
| **K4** 4-lane-SSE-Oversampler im Filterpack (Gather/Scatter analog zu den Filterregistern) | bit-exakt (14/14) | nur ~10–17 µs auf 24v K35-OS (≈ 1–1,5 %; `KLANG_OS_PASSTHROUGH`-Diagnose 957,5 → 940 µs). Die skalaren Allpässe waren bereits register-resident mit 24 unabhängigen ILP-Ketten → wegen Komplexität + AVX2-FMA-Vorbehalt zurückgerollt. |
| **K5** PGO (`/GL` + `/LTCG:PGInstrument`, Bench-Profil, `/LTCG:PGUpdate`) | Interleave-A/B gegen per-TU-Codegen | konsistent ~1,5–2 % **langsamer** (6v +7,8 %) → bestätigt die LTCG-Diagnose aus `24fb319`; verworfen. Hinweis: das instrumentierte Binary startet nur mit dem MSVC-bin-Verzeichnis im PATH (`pgort140.dll`). |
| **K2d** Wow/Flutter-Fastpath bei Gate 0 | nicht umgesetzt | hilft nur bei Wow+Flutter = 0 (Default flutter 0,3) → kein Bench-Nachweis; optionaler Kandidat, falls Bedarf. |

### Neue Testwerkzeuge (bleiben im Baum)

- Bench-Fälle `idle FX default` / `idle FX tapeSat0` / `idle noFX`
  (`KLANGRender --bench`).
- `KLANGRender --idle-render [out.wav] [preset.xml]`: Akkord → Release →
  ≥ 3 s digitale Stille (Bypass greift) → Re-Entry; Referenz für den
  Nulltest des Idle-Bypass.
- Die 5 dokumentierten Basisrenders reproduzieren mit dem neuen Binary die
  Release-Hashes; `refset-*`-Renders laufen mit `--preset-render … 60 1`.
