# Performance-Optimierung (DSP / Audio-Thread)

Stand: 2026-12-15, Version 1.3.0.

Alle Änderungen sind klangneutral ausgelegt und, wo möglich, per Nulltest
(byte-identische WAV-Ausgabe alt vs. neu) abgesichert. Die Compressor- und
Tape-Signalverarbeitung blieb bewusst unverändert.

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
  (`KLANG`, `KLANGRender`, `plaits_dsp`, `braids_dsp`). Optionale AVX2-Option
  `KLANG_AVX2` (Default `OFF`, siehe unten).

## Gemessene, aber nicht umgesetzte Optionen

- **AVX2 (`/arch:AVX2`):** im Benchmark nur ca. 0–1,6 % Unterschied (im
  Rauschen), daher standardmäßig aus; als Option `-DKLANG_AVX2=ON` vorhanden.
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
