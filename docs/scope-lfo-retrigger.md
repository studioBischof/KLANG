# Scope: Zahn-/Sprungmuster beim LFO-Retrigger (z. B. „Vibrato 2“)

Untersucht anhand des Videos `BitwigPluginHost-X64-AVX2_n2Bcuzm1Sx.mp4`
(ShareX, 31.12.2026). Ursachenforschung, danach Brücken-Rampe im
Display umgesetzt (siehe „Abhilfe — umgesetzt“).

## Beobachtung

Im LFO-Scope („LFO“-Tab) zeigt sich nach jedem Note-On bzw. bei
wiederholtem Drücken dasselbe Muster:

- Rechts (neueste Samples) erscheint eine dicht gezackte Zone: Plateau
  oberhalb der Nulllinie (~0,65) mit schmalen Abbrüchen Richtung 0.
- Links (ältere Historie) läuft dieselbe MSEG-Kurve glatt und groß
  über/unter die Nulllinie.
- Die gezackte Zone scrollt mit der Zeit nach links und wird von der
  glatten Kurve abgelöst; beim nächsten Retrigger erscheint sie erneut
  rechts. Das wirkt wie ein Hin-und-her-Springen der Kurve.

## Fazit

Kein Rendering-/Aliasing-Fehler des Scopes. Das Scope zeigt den
tatsächlichen Signalverlauf: Jeder Note-On setzt die Phase des
Mono-LFO hart auf 0 zurück, und der Ringpuffer behält die alte
Historie. Beides zusammen erzeugt das Muster.

## Mechanik im Preset „Vibrato 2“

Relevante Parameter (User-Ordner `Documents/KLANG/Presets/Vibrato 2.xml`):

| Parameter | Wert | Bedeutung |
|---|---|---|
| `lfoMode` | 1 | LFO1 = Mono/Global |
| `lfoShape` | 7 | MSEG-Shape |
| `lfoRate` | ~0,85 Hz | Periode ≈ 1,18 s |
| `lfoFade` / `lfoDelay` | 0 / 0 | Kein Fade-in, kein Delay |
| `lfoFadeOut` | 5,82 s | Fade-out-Zeit (hier nicht ursächlich) |
| `scopeLfo` | 1 | Scope zeigt LFO1 |

MSEG-Kurve `mseg1`: 13 Punkte, u. a.
`0.000 → +1.000 @ 0.0833 → 0.000 @ 0.1667 → −1.000 @ 0.2500 → …`
Das erste Segment (0 → +1) dauert bei 0,849 Hz ≈ 98 ms; die drei
Positivgipfel pro Zyklus liegen bei Phase 0,083 / 0,417 / 0,750.

## Kausalkette

### 1. Note-On setzt Phase und Fade-Gain zurück

`src/PluginProcessor.cpp`, Mono-LFO-Retrigger im Note-On-Handling
(Z. 3921 ff.):

```cpp
globalLfoPhase = 0.0;
globalLfoFadeGain = 0.0f;
globalLfoDelayRemaining = cachedParam.p_lfoDelay->load();
globalLfoOutGain = 1.0f;
globalLfoFadingOut = false;
```

Das läuft bei **jedem** Note-On (auch bei erneutem Drücken derselben
Note, Voice-Reuse über `takeVoice`-Pfad). Weil `lfoFade = 0` ist, gilt
für den Fade-In-Inkrement: Zeit ≤ 0,0001 s → `inc = 1.0` pro Sample.
Der Gain ist also nach dem ersten Chunk wieder 1 — der Sprung auf den
MSEG-Startwert 0 ist in voller Höhe sichtbar.

### 2. Wiederholtes Drücken zeigt nur das erste Segment

Bei Pressen im Takt (gemessene Zahnperiode ≈ 0,13 s ≈ 16tel bei
120 BPM) kommt die Phase nie über das erste Segment hinaus:
Anstieg 0 → Richtung +1 (≈ 98 ms), dann Reset auf ~0 beim nächsten
Note-On. Im Bild: Plateau bei ~0,65 mit schmalen Dips — genau die
„Zähne“. Hält man eine Note lange, läuft die MSEG ungestört durch
→ glatte Kurve (die Abschnitte links im Video).

### 3. Ringpuffer wird beim Retrigger nicht geleert

`resetScopeHistory()` läuft nur bei

- Quellenwechsel PRE/POST/LFO (`PluginProcessor.cpp:5376ff`),
- Subsample-Wechsel (`PluginProcessor.cpp:6542ff`).

Beim Note-On/Retrigger bleibt die Historie stehen. Der neue
Abschnitt (Zähne) wird rechts an die alten, glatten Zyklen
angeschrieben; die Sprungkante scrollt mit dem Fenster durchs Bild.

### 4. Fenster = 3 Perioden ≈ 3,5 s

`shared/film/ScopeComponent.h:352ff`:
`window = 3 × sampleRate/frequency`, bei 0,849 Hz und
Chunk-Rate 3000 Hz (48 kHz / 16er-Chunk) ≈ 10 600 Samples.
Das Fenster hält daher mehrere abgebrochene und ungestörte Zyklen
gleichzeitig — das verstärkt den „springenden“ Eindruck über
~3,5 s nach jedem Retrigger.

### 5. Feed ist unauffällig

Mono-LFO-Scope-Feed (`PluginProcessor.cpp:6735ff`, Push bei 6863ff
über `pushMonoLfoScope`, 6550ff):

- Ein Push pro 16-Sample-Chunk (`filterChunk = 16`, Z. 6278).
- `wantedSubsample = ceil(rate × 320 / chunkRate)` (Z. 6537ff)
  ergibt bei 0,85 Hz → **1**; es läuft der `heldValue`-Pfad
  (ein Wert pro Chunk am Chunk-Anfang), keine analytischen
  Subsamples.
- Audio-Pushes (PRE/POST) sind hinter `scopeLfoMode == 0` gegated
  (Z. 9529, 10272, 10328) — kein Durchmischen von Audio- und
  LFO-Samples.
- Publish einmal pro Block (`publishScopeHistory()`, Z. 10644);
  der GUI-Reader arbeitet auf dem publizierten Snapshot.

Beleg, dass die Zähne echte Daten sind: Sie scrollen stabil mit der
Historie nach links; ein Decimation-Aliasing würde pro Frame
flackern bzw. die Form beim Scrollen verändern.

## Messung aus dem Video

- Zahnperiode (Autokorrelation auf Frame `z030`): ≈ 33 px bei
  3×-Upscale ≈ 11 px im Original.
- Hump-Periode der glatten Kurve (FFT): ≈ 90–112 px upscale;
  ein Hump = ⅓ MSEG-Zyklus ≈ 0,393 s.
- Daraus: Zahnperiode ≈ 0,13 s ≈ 125 ms (16tel bei 120 BPM),
  konsistent mit rhythmischem Retriggern und mit dem ersten
  MSEG-Segment (98 ms Anstieg + ~25 ms bis zum nächsten Press).

## Abhilfe — umgesetzt: Brücken-Rampe im Display

Historie löschen kam nicht in Frage (die Historie soll sichtbar
bleiben). Umgesetzt wurde stattdessen eine rein grafische
Eingrenzung der Sprungkanten in `ScopeComponent::paint()`
(LFO-Zweig, nach `readScopeSamples()`, vor dem Pfadbau):

- **Erkennung**: `|samples[i+1] − samples[i]| > 0,12` auf der
  Display-Kopie. Echte MSEG-Flanken bewegen sich bei der
  subsampelten Scope-Rate um ≤ ~0,08 pro Sample, ein
  Retrigger-Sprung um ~0,65 in einem Sample — die Schwelle trennt
  beide Fälle sauber.
- **Behandlung**: Die Kante wird über ≈ 10 Screen-Spalten
  (≈ 180 Ring-Samples ≈ 60 ms bei Vibrato 2) linear verrampft —
  steil, aber kontinuierlich. Keine Vertikale mehr, kein
  spaltenwanderndes Flackern, keine optischen Abbrüche.
  (Erste Ausbaustufe waren 2 Spalten, dann 6 — auf Nutzerrückmeldung
  „schon weniger, etwas Flackern kommt noch durch“ auf 10 verbreitert.)
- **Unangetastet**: Ringpuffer, Historie, Audio-Pfad, alle echten
  MSEG-Ecken. Die Anzeige ist an Reset-Stellen ~60 ms
  „ungefähr“ statt exakt — bewusst in Kauf genommen.

Verifiziert mit `cmake --build build --config Release --target
KLANG_VST3` (erfolgreich; nur vorbestehende sst-filters-Warnungen).

**Nachtrag nach erstem Re-Test:** Die Brücken-Rampe allein brachte
keine sichtbare Verbesserung. Das zweite Video zeigt: Die „Zähne“
sind keine einzelnen Reset-Sprünge Richtung 0, sondern
Sägezahn-Verläufe zwischen ~0,45 und ~0,65 mit ~160 ms Periode —
also wiederholtes Drücken, bei dem die Phase jeweils vor dem
ersten Gipfel zurückspringt; die Brücke glättet nur die
Absturzkante. Ergänzt wurden daraufhin zwei weitere
Display-Maßnahmen (ebenfalls nur `ScopeComponent::paint()`, LFO-Zweig):

- **Slope-Klemme pro Spalte**: Die y-Differenz aufeinanderfolgender
  Spalten wird auf ~10 % der Plot-Höhe begrenzt. Fast senkrechte
  Segmente (schwer zu rasterisieren, krabbeln mit der
  Scroll-Position) werden zu kurzen stabilen Rampen. Echte
  MSEG-Slopes (≤ ~0,06 Wert/Spalte ≈ 3 % der Plot-Höhe) liegen
  weit unter der Klemme. Nach dem Re-Test (Flackern nur beim
  schnellen Retrigger, nicht beim Halten) wurden Brücke und Klemme
  entsprechend verschärft (10 statt 2 Spalten, 10 statt 22 %).
- **Leichter Box-Blur** (~1 Spaltenbreite, zentriert, nur
  Display-Kopie): nimmt den verbleibenden Sub-Pixel-Crawl an
  MSEG-Spitzen. Verfälschung vernachlässigbar: Sine < 0,1 %
  Amplitude (≥ 320 Samples/Zyklus im Ring), MSEG-Spitzen
  ~1–2 % Abrundung über ~½ Spalte. PRE/POST unberührt.
- **Fraktional geglättetes Scrollen**: Die Scroll-Position
  (`smoothedScrollNewest`) wird mit der verstrichenen Zeit ×
  Scope-Sample-Rate weiter bewegt statt auf den zuletzt
  publizierten Block-Sprung zu schnappen; Re-Sync bei
  Quellenwechsel/Reset. Block-Publishing-Hüpfer waren an steilen
  Flanken als Ruckeln/Flickern sichtbar.

Beide Maßnahmen sind im Display, nicht im Signal: Bei
wiederholtem Drücken bleibt der Sägezahn als solcher sichtbar
(so verläuft der LFO tatsächlich), aber ohne Vertikalen,
Abbrüche und Scroll-Flackern. Rebuild `KLANG_VST3` erfolgreich,
deployed nach `../VST3`. Visueller Gegencheck im Host steht aus.

### Verworfene Alternativen

1. **Ring beim Mono-LFO-Retrigger leeren**: im Reset-Block bei
   Z. 3921 `resetScopeHistory()` ausführen — verworfen, weil die
   Historie erhalten bleiben soll.
2. **Fenster verkürzen**: 1 statt 3 Perioden im LFO-Modus – die
   Sprungkante verlässt das Bild schneller, ändert aber nichts am
   Flackern selbst.
3. **Display auf Phase triggern**: Fenster an der LFO-Phase statt
   an „neuester Sample rechts“ ausrichten.
4. **Min-Max-Spalten**: würden Ecken verdicken; stattdessen kam
   die Slope-Klemme als Ergänzung zur Brücken-Rampe dazu (siehe
   Nachtrag oben).

## Hinweise zum Verfahren

- Die Anzeige ist an vier Stellen bewusst approximativ (Brücke
  ~60 ms, Slope-Klemme 10 %/Spalte, Blur ~1 Spalte, fraktionales
  Scrollen mit ≤ ~1 Frame Nachlauf) — nur LFO-Ansicht, nicht
  PRE/POST-Audio. Signal und Historie bleiben unverändert.
- Die Slope-Klemme ist bildschirm-kausal (links→rechts): Bei
  extrem steilen echten MSEG-Segmenten (Minimal-Punktabstand)
  wird die Anzeige zur Rampe — gewollt, aber nicht 1:1.
- Blur-Ränder nutzen ein schrumpfendes Fenster; am rechten Rand
  (neueste Samples) ist die Glättung minimal geringer —
  kosmetisch.
- Performance: O(n) über ≤ 32k Samples pro Paint, keine
  Allokation (Scratch-Member `scopeSmooth`) — unkritisch.
- Testabdeckung: nur Build + Host-Gegencheck (kein automatisierter
  GUI-Test für `paint()`). Volle Pipeline (`run-checks.ps1`) via
  Pre-push-Hook bzw. Release.

## Commit-Umfang

Committet werden nur `shared/film/ScopeComponent.h` (Fixed-Column-
Sampling + die vier Display-Maßnahmen oben) und diese Datei.
`PluginProcessor.cpp` (analytische Subsamples) bleibt uncommitted
 — die Datei enthält fremde Hunks (Mod-Dests/Matrix-Specs/Layout)
und wird separat committet; der committete Stand läuft mit dem alten
Processor-Feed (API-kompatibel).

## Hinweis zum Code-Stand

Die Scope-Anpassungen (feste Screen-Spalten in
`ScopeComponent.h`, analytische Subsamples/`pushMonoLfoScope` im
Processor) liegen im Working Tree **uncommitted** vor; das Video
wurde mit diesem Stand aufgenommen. Die Analyse oben bezieht sich
auf den Working-Tree-Code.
