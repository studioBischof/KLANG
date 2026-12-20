# KLANG — nächste Session (Stand 18.12.2026)

Diese Datei ist als Einstieg für eine neue Session gedacht: kurzer Ausgangsstand,
offene Punkte und der Arbeitsplan für Braidforge / Braids-Algorithmen.

## 1. Ausgangslage

- **KLANG 1.6 ist veröffentlicht:**
  - Commit `cff0de4` (`fix(ui): show AUX OSC title value as a percentage`)
  - Tag `v1.6`
  - GitHub-Release mit `KLANG-1.6-win64.zip`
  - `main` ist gepusht und sauber (`git status` clean)
- **Deployt:** `../VST3/KLANG.vst3` und `../Clap/KLANG.clap` (jeweils aktueller Build).
- **Letzte Fixes in 1.6:**
  - AUX-OSC-Prozentwert erscheint beim Ziehen im Titel (z. B. `50.00%`) –
    Ursache war `SliderAttachment`/`ParameterFormatting.h`; `auxOscLevel` fehlte dort.
  - Keine dauerhafte Prozentanzeige rechts neben dem Titel mehr.
  - Tooltips für NOISE/AUX-OSC entfernt.
  - `FILTER`-Caption wird im AUX-Modus ausgeblendet.
  - Regressionstest `--aux-drag-snapshot` in `src/RenderTest.cpp` prüft die Titelausgabe.

### Plaits: Status

Plaits ist für 1.6 inhaltlich abgeschlossen:

- 59 Modelle: 16 Original + 8 Plaits v1.2 + 34 Plaits Palette + String (stereo)
- Modellmenü mit Trennern: Firmware-Überschrift `PLAITS V1.2`; bei den Palette-Modellen je Projekt-Block eine Projekt-Überschrift (`RUBATO LABS`, `BEES-IN-THE-TREES`, `RENAISSANCE`, `DYLAN BOLINK`, `COMBUST`, `DIRK HOPPMANN`), Autor als Credit am Ende der Beschreibung; `String (stereo)` erscheint unter `PLAITS STEREO`
- Native Stereo für String Machine, stereo-fähige Palette-Engines und String (stereo)
- AUX-OSC-Blend inkl. Chords/Swarm mit Pan Spread
- Beschreibungen, Level-Kalibrierung, Tests und Doku

**Erledigt 18.12.2026 – String (stereo):**
Plaits „String“ (Original-Bank, Modell 11, global 58) bleibt unverändert mono
mit AUX = roher Exciter. Die Stereo-Variante wurde als neues Modell 58
(global 105) angehängt: drei Saiten fest auf links/Mitte/rechts (0,15 / 0,5 /
0,85, Equal-Power-Gains), Exciter entfällt; die String-Engine wird über
Engine-Index 19 wiederverwendet, `isNativeStereoModel`/`hasAuxOscillator`
angepasst, gekoppelter Stereo-Limiter in `voice.cc` ergänzt, `OscLevelCheck`-
Trim gesetzt (6,0 dB) und `KLANGRender --check-string-stereo` als Regression
ergänzt. Modellzählung jetzt 106 (47 Braids + 59 Plaits).

## Auftrag für eine neue Session: Braids + Plaits thematisch neu gliedern, stabile Modell-IDs, alle Presets konvertieren

Beschlossene Richtung (18.12.2026): Beide Familien werden **inhaltlich nach
Synthese-Familie/Thema** gruppiert (analog bei Braids und Plaits), mit
Gruppen-Separtoren im Modellmenü. Die bisherige Herkunfts-/Projekt-
Überschriften-Sortierung bei Plaits (Rubato Labs, Bees-in-the-Trees,
Renaissance, Dylan Bolink, Combust, Dirk Hoppmann) wird dadurch ersetzt.
Die **Herkunft bleibt in jeder Beschreibung sichtbar**: ans Ende jeder
Modellbeschreibung wird `— <Projekt>, <Autor>` angehängt (erst Projekt,
dann Originalautor; wo Projekt = Autor/Label, genügt der Name). Beispiele:
Bytebeat `… — Bees-in-the-Trees, Tim Churches`, Diatonic Chord
`… — Renaissance, Tom Burns`, Rubato-Labs-Modelle `… — Rubato Labs`,
Dylan-Modelle `… — Plaits Palette, Dylan Bolink`, MI-Originale
`… — Mutable Instruments`. Diese Endung gilt für alle 105 Modelle
(Braids + Plaits) und damit automatisch für Menü, Modellbeschreibung und
Tooltip.

### Zielreihenfolge Braids (47) — Anzeige/Gruppen

- **ANALOG & SYNC** (0–7): CSAW, `/\-_`, `//-_`, FOLD, SYN-, SYN/, SUB-, SUB/
- **MULTI-OSC & SUPER** (8–14): uuuu, `//x3`, `-_x3`, `/\x3`, SIx3, `////`, RING
- **FILTER & COMB** (15–19): `//uu`, ZLPF, ZPKF, ZBPF, ZHPF
- **FORMANT & SPEECH** (20–22): VOSM, VOWL, VFOF
  (SAM1/SAM2 würden hier ans Ende gehören — Einbau ist **nicht** Teil
  dieses Auftrags, nur nach ausdrücklicher Freigabe; Quellenlage:
  Burns `boourns/eurorack-renaissance` MIT, Macke-SAM-Original
  lizenzrechtlich Grauzone)
- **ADDITIVE & FM** (23–26): HARM, FM, FBFM, WTFM
- **PHYSICAL & WIND** (27–31): PLUK, BOWD, BLOW, FLUT, BELL
- **DRUMS** (32–35): DRUM, KICK, CYMB, SNAR
- **WAVETABLE** (36–39): WTBL, WMAP, WLIN, WTx4
- **NOISE & GLITCH** (40–46): TOY*, NOIS, TWNQ, CLKN, CLOU, PRTC, QPSK

Alte Braids-Indizes in neuer Reihenfolge:
0,1,2,3,7,8,5,6, 4,9,10,11,12,14,13, 15,17,18,19,20, 21,22,23,
24,25,26,27, 28,29,30,31,32, 33,34,35,36, 37,38,39,40, 16,41,42,43,44,45,46.

### Zielreihenfolge Plaits (58) — Anzeige/Gruppen

(Indizes in Klammern = Stand nach der Palette-Umsortierung vom 18.12.2026.)

- **ANALOG & CLASSIC** (0–4): Classic VA (0), VA + VCF (16), Waveshaping (1),
  Swarm (8), Acid (53)
- **FM & PHASE** (5–10): 2-Op FM (2), Phase Distortion (17), 6-Op FM A (18),
  B (19), C (20), Spectral Spiral (38)
- **ADDITIVE & BANKS** (11–15): Harmonic (4), Phase Weave (32),
  Sideband Bank (33), Undertow (34), Phase Flock (36)
- **WAVETABLE** (16–19): Wavetable (5), Wave Terrain (21),
  Wavetable Diatonic Chord (48), Wavetable Scale Stack (49)
- **CHORDS & STACKS** (20–27): Chords (6), String Machine (22), Chiptune (23),
  Helix (41), Diatonic Chord (46), Scale Stack (47), Supersaw Chords (57),
  BubbleTime (54)
- **SPEECH & FORMANT** (28–31): Formant (3), Speech (7), Natural Speech (24),
  Freshets Formant (52)
- **PHYSICAL & WIND** (32–36): String (11), Modal (12), Scanned (27),
  Reed Pipe (35), Brass (40)
- **DRUMS & PERCUSSION** (37–45): Bass Drum (13), Snare (14), Hi-Hat (15),
  Shakers (39), Skins (42), Circuit Zaps (43), Metalwork (44),
  Analog Clap (50), Analog Percussion (51)
- **NOISE & GRAINS** (46–49): Noise (9), Particle (10), Glisson (25), Pulsar (28)
- **EXPERIMENTAL & BITWISE** (50–57): GENDY (26), Loopback (29), Lockstep (30),
  Tapfield (31), Rulefield (37), Bytebeat (45), ZxPhase48k (55), ZxPulse48k (56)

### Dauerlösung gegen künftige Index-Brüche (Kern des Auftrags)

**Nicht** einfach wieder Indizes verschieben und Presets konvertieren —
das würde bei jeder künftigen Umordnung wieder passieren. Stattdessen:

1. **Stabile Modell-ID je Modell** im Katalog ergänzen
   (z. B. `braids/csaw`, `plaits/rubato-labs/shakers` — Slug aus
   Familie/Projekt/Name, unveränderlich).
2. **Master-Index append-only:** Die Parameter-Index-Reihenfolge
   (`modelcatalog::at`, `shape`-Choice-Reihenfolge) bleibt eine stabile,
   nur am Ende wachsende Registry; entfernte Modelle werden als
   versteckte Tombstones geführt statt gelöscht. Die **thematische
   Reihenfolge wird nur Anzeige-Sortierung** im Modellmenü
   (Gruppe + Position je Modell im Katalog hinterlegen;
   `buildModelTree` sortiert danach, `<`/`>`-Buttons schalten in
   Anzeige-Reihenfolge).
3. **Preset-Format:** KLANG-Presets speichern zusätzlich/zusammen mit dem
   numerischen `shape`-Wert die stabile Modell-ID (z. B. `modelId="…"` am
   `shape`-PARAM oder als Wert). Der Loader löst über die ID auf den
   aktuellen Index auf, Fallback numerisch für Alt-Presetbestände.
   Damit überleben Presets jede künftige Umsortierung/Gruppierung.
4. **DAW-State:** Mindestens dokumentieren, dass in DAW-Projekten
   gespeicherte Parameter-Indizes von der stabilen Registry abhängen
   (sie bleibt ja gültig). Optional als Ziel: Katalog-Version im
   Plugin-State (`get/setStateInformation`) mit Übersetzungstabelle
   für alte States — nur wenn der Aufwand vertretbar ist.

Falls die stabile-ID-Umstellung in der Session zu groß wird: Fallback ist
die einmalige Konvertierung aller Presets per Mapping-Skript (siehe
unten) — aber dann ist der Umbau als Schuldenposten zu vermerken, nicht
als Dauerzustand.

### Preset-Konvertierung (Pflicht)

- Alle Presets in `presets/` (Repo/Factory) und
  `Documents/KLANG/Presets/` (User) auf die neue Zuordnung bringen:
  steckt der `shape`-Wert noch als numerischer Index im XML, per Skript
  über die Mapping-Listen oben remappen (`shape` global; Braids-Basis 0,
  Plaits-Basis 47) inkl. `uiLastBraidsModel`/`uiLastPlaitsModel`.
  **Vorher** Liste der betroffenen Dateien ausgeben, nachher Stichprobe:
  jedes konvertierte Preset laden und Modellnamen vor/nachher vergleichen.
- **Stereo-String-Preset aus der parallelen Session mit einpflegen:**
  In der parallelen Session entsteht ein Stereo-String-Preset
  (Arbeiten an `vendor/eurorack/plaits/dsp/engine/string_engine.*` /
  `string_machine_engine.h` sichtbar). Die Preset-Datei auffinden (kann
  anders heißen, ggf. erst nach Abschluss jener Session vorhanden),
  in `presets/Plaits/` bzw. User-Ordner korrekt ablegen und sicherstellen,
  dass sie nach der Umstellung weiterhin das String-Modell selektiert
  (thematisch: Plaits-Gruppe PHYSICAL & WIND). Nicht verlieren/überschreiben.
- Hinweis: Plugin-States in evtl. geöffneten Bitwig-Sessions können alte
  Indizes enthalten und sind nicht automatisch zu retten.

### Code-Abhängigkeiten (beide Familien)

- `src/engines/braids/ModelInfo.h` + `src/engines/plaits/ModelInfo.h`
  (beide Kopien: auch `src/PlaitsModelInfo.h`) — Reihenfolge/IDs/Gruppen/
  Beschreibungs-Endungen (`— Projekt, Autor`) für alle 105 Modelle.
- Voice-Registrierung/Index-Mapping: `vendor/eurorack/braids/`
  (`voice.cc`, `digital_oscillator`) und
  `vendor/eurorack/plaits/dsp/voice.cc`/`.h` (Engine-Index == Katalog-Index
  für Palette bleibt nur bei Master-Order-Regel erhalten — mit stabiler
  Registry neu prüfen!).
- Per-Modell-Tabellen, deren Werte mit dem Modell wandern:
  `src/engines/plaits/PlaitsEngine.h` (`kModelGainDb`, `kTriggeredModel`),
  `src/engines/braids/BraidsEngine.h` (entsprechende Tabellen prüfen),
  `src/core/ModelCatalog.cpp` (`isNativeStereoModel`, `auxOscDescription`,
  `internalSourceCount`).
- `src/PluginEditor.cpp`: `buildModelTree` (Gruppen-Separatortitel für
  beide Familien aus der Anzeige-Sortierung), Step-Buttons in
  Anzeige-Reihenfolge, `klangModelNames()`/Master-Order in
  `src/PluginProcessor.cpp` (Choice-Reihenfolge = Master-Index).
- `src/RenderTest.cpp`: harte Modell-Index-Referenzen remappen
  (z. B. Helix-Referenz, Braids-Tests).
- `tools/osc_level_check.cpp` folgt dem Katalog automatisch; bei
  neuen/umgezogenen Modellen Pegelstichprobe der geänderten Modelle machen.

### Doku

- Manual per `@doc-curator`: Braids- und Plaits-Abschnitte in der neuen
  thematischen Reihenfolge/Nummerierung (Ankerkette + TOC-Gruppenblöcke),
  Beschreibungs-Endungen (Projekt, Autor) konsistent übernehmen.
- README/CHANGELOG: Sätze zu Modellordnung/„append-only“ und den
  Menu-Überschriften auf das neue System ziehen; `docs/merge-status.md`
  und `docs/current-status.md` falls sie Reihenfolgen nennen.

### Verifikation

- Builds `KLANG_VST3` + `KLANGRender` (Release) fehlerfrei.
- Preset-Konvertierung: Vorher/Nachher-Modellnamen je Preset vergleichen
  (kein Preset darf sein Modell wechseln), Stereo-String-Preset lädt und
  selektiert String.
- Modellmenü-Snapshot beider Familien (Gruppen-Überschriften, keine
  Wiederholungen, `<`/`>`-Reihenfolge = Anzeige-Reihenfolge).

## 2. Fokus der nächsten Session: Braidforge 1.0.1 → Braids-Algorithmen

Ziel: Braidforge 1.0.1 **privat lokal** als Test-Prototyp bauen, die Algorithmen
anhören und eine Auswahl treffen. Danach **Clean-Room** in KLANG umsetzen.

### Status 18.12.2026 (laufende Session)

- **Quelle gefunden:** `C:\Users\bjoern\AppData\Local\Temp\opencode\braidforge`
  (BRAIDFORGE 1.0.1, git `84bdff9`, alleinige `docs`-Änderung).
- **Privater Prototyp gebaut** (außerhalb KLANG):
  `C:\Users\bjoern\Documents\OpenCode\braidforge-prototype`
  - Offline-Renderer `bin/braidforge_render.exe` + Vergleichsrenderer
    `bin/klang_render.exe`.
  - Audition-WAVs unter `out/braidforge` (Fokus: ZDRV, INHR, FMBS, 2XM, KSTR,
    EBSM, BASM, CURS in WLSH/FOUR/DAUB) und `out/klang` (Vergleich).
  - Hörseite `audition.html` (im Browser öffnen).
  - Privates VST3/Standalone `Braidforge Audition` für Bitwig gebaut unter
    `build-vst/BraidforgeAudition_artefacts/Release/...`.
  - Beschreibung, Build-Befehle und Lizenzhinweise: `README.md` im Prototyp.
- **Abgleich:** BRAIDFORGEs 31 auswählbare Shapes = 24 bestehende Braids-Shapes
  (größtenteils bereits in KLANG) + geändertes ZDRV (ID 18, Variante von KLANG
  ZPKF) + 7 neue Engines (IDs 48, 49, 50, 51, 57, 59, 60).
- **Lizenz-/Provenienz-Warnungen:** KSTR = Plaits-String-Derivat (MIT,
  Überschneidung mit KLANG Plaits String/String Machine); EBSM-Sample-Provenienz
  unvollständig (CC0-Quelle, Roots belegen/ersetzen); BASM/CURS sind laut
  `THIRD_PARTY_NOTICES.md` Iteritas-abgeleitet mit personal-use-only und ohne
  Redistribution-Grant → nicht kopieren, ggf. Clean-Room prüfen.
- **Entscheidung des Nutzers (18.12.2026):** Nach Anhören der acht Kandidaten
  in `audition.html` / VST3 wirken alle acht nicht originell genug; der
  bestehende Braids/Plaits-Bestand in KLANG deckt das ab. **Keine BRAIDFORGE-
  Modelle werden übernommen.** Kein Clean-Room, keine Änderungen an KLANG-Code,
  -Presets oder Modellindizes. Der private Prototyp bleibt außerhalb KLANG unter
  `C:\Users\bjoern\Documents\OpenCode\braidforge-prototype` (nicht ins Repo
  übernehmen; BRAIDFORGE bleibt privat) und kann bei Bedarf gelöscht werden.

### Regeln (wichtig)

- **Braidforge-Code bleibt privat:** nicht committen, nicht pushen, nicht
  veröffentlichen, nicht in das KLANG-Repo kopieren.
- Testprojekt **außerhalb des Hauptbaums** anlegen, z. B.
  `C:\Users\bjoern\Documents\OpenCode\braidforge-prototype` oder im Temp-Ordner.
- Keine Braidforge-Quellen in KLANG übernehmen; die spätere KLANG-Implementierung
  entsteht eigenständig anhand von Verhalten, Messungen und Anforderungen.
- Keine Pro-/Qwen-Modelle ohne ausdrückliche Freigabe des Nutzers starten.
- Keine Commits/Pushes ohne Freigabe (gilt weiterhin laut `AGENTS.md`).

### Schritt 1 — Quelle beschaffen (erledigt 18.12.2026)

- Braidforge 1.0.1 wurde gefunden unter
  `C:\Users\bjoern\AppData\Local\Temp\opencode\braidforge`.
- Lizenz/README/Buildsystem geprüft (ARM/STM32-Firmware, kein Windows-Build;
  für den Test wurde ein eigener Windows-Renderer/VST-Prototyp verwendet).

### Schritt 2 — Privaten Test-Prototyp bauen

- Separates Verzeichnis und separater Build-Ordner, getrennt von KLANG.
- Standalone oder VST3 bauen und in Bitwig/Standalone öffnen.
- Sicherstellen, dass sich alle Braidforge-Algorithmen umschalten und mit
  gleichen Testnoten/Parametern anhören lassen.
- Ggf. kleine Test-Presets/Notizen anlegen (privat, nicht im KLANG-Repo).

### Schritt 3 — Inventar & Abgleich mit KLANG-Braids

- Aktueller KLANG-Braids-Bestand: **47 Modelle** (`braidsCount = 47` in
  `src/core/ModelCatalog.h`).
- Relevante Stellen:
  - `src/engines/braids/BraidsEngine.h`
  - `src/engines/braids/ModelInfo.h`
  - `src/core/ModelCatalog.*`
  - `vendor/eurorack/braids/` (DSP)
- Für jeden Braidforge-Algorithmus notieren:
  - Name und Quellkategorie
  - Parameter/Makros (3 Regler, Morph, Timbre, Color …)
  - Klangcharakter und Einsatzbereich
  - Besonderheiten: Stereo, Noise/AUX, Trigger-Verhalten, Antialiasing, Pegel
  - Mapping auf bestehende KLANG-Parameter / vorhandene Braids-Modelle
- Ergebnisliste: bereits vorhanden / Variante / neu.

### Schritt 4 — Audition & Auswahl

- Vergleichshören mit einheitlichen Testfällen:
  - kurze und lange Noten, tiefe und hohe Lagen, Morph-/Parameter-Sweeps
  - ggf. mit/ohne Filter und mit gleicher Lautheit
- Pro Algorithmus kurze Notiz mit Empfehlung.
- **Nutzer entscheidet**, welche Algorithmen in KLANG übernommen werden.
- Auswahl und Notizen in dieser Datei oder einem neuen Planungsdokument
  festhalten.

### Schritt 5 — Clean-Room-Implementierung in KLANG

- Neue Braids-Engine(s) in `src/engines/braids/` bzw. `vendor/eurorack/braids/`
  ergänzen; **bestehende 47 Modell-Indizes nicht verschieben** (Preset-Kompatibilität).
- `src/core/ModelCatalog.*` und `src/engines/braids/ModelInfo.h` erweitern
  (Name, Beschreibung, Makros, ggf. AUX-Beschreibung).
- Parameter-/CLAP-/Mod-Matrix-Anbindung nur ergänzen, wenn nötig.
- Level-Kalibrierung mit `tools/osc_level_check.cpp` / vorhandenen Trims prüfen.
- `src/RenderTest.cpp` um Klang-/Pegel-Checks erweitern.
- Doku aktualisieren: `docs/KLANG-Manual.md`, `CHANGELOG.md`, ggf.
  `docs/Clap+Mod-Matrix-Desitinations.md`.
- Release-Vorbereitung: Content aus `Documents/KLANG` in Repo-Factory übernehmen
  (Presets/Themes/Tutorials), Version in `CMakeLists.txt` setzen, VST3/CLAP bauen
  und deployen, Release `v1.7` (bzw. nächste Version) vorbereiten.

## 3. Wichtige Befehle

Im Repo `C:\Users\bjoern\Documents\OpenCode\KLANG`:

```powershell
# KLANGRender bauen
& 'C:\Program Files\Microsoft Visual Studio\18\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe' --build build --config Release --target KLANGRender

# VST3 bauen + deployen (nach ../VST3)
& 'C:\Program Files\Microsoft Visual Studio\18\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe' --build build --config Release --target KLANG_VST3

# CLAP bauen + deployen (nach ../Clap)
& 'C:\Program Files\Microsoft Visual Studio\18\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe' --build build-clap --config Release --target KLANG_CLAP
```

Wichtige Checks mit `build\KLANGRender_artefacts\Release\KLANGRender.exe`:

- **Komplette Pipeline:** `pwsh tools\run-checks.ps1` (33 Gate-Checks + 11
  Nulltest-Hashes; `-SkipBuild` für vorhandenes Binary)
- `--check-audio-safety` (Audio-Safety-Gate, 222 Fälle; `quick` für kleine Matrix)
- `--check-aux-osc`
- `--check-internal-spread`
- `--check-modmatrix`
- `--osc-switch-test`
- `--check-default`
- `--aux-drag-snapshot out.png preset.xml 0.5` (AUX-Titelprozentwert)

Details zu Schutzstufen und Schwellen: `docs/audio-safety.md`.

Host-Test-Workflow:

1. VST3 in Bitwig schließen (Gerät entfernen/Fenster zu).
2. Bauen und deployen.
3. Neuesten (untersten) KLANG-Eintrag neu einfügen/öffnen.
4. Fenster nicht in den Vordergrund holen; Snapshots headless über `KLANGRender`.

Deploy-Ordner (`../VST3`, `../Clap`) enthalten ausschließlich Plugin-Bundles.

## 4. Bekannte Stolpersteine

- `--check-title-values`, `--check-numbers-mode` und `--check-value-label` sind
  repariert (an die dynamischen Makro-Titel bzw. das aktuelle Zahlen-Modus-
  Verhalten angepasst) und laufen als Gate-Checks in `run-checks.ps1` mit.
- Der Tag `v1.6` und das Release-Asset wurden mehrfach per Force-Update
  aktualisiert. Nach neuen Fixes jeweils `--force` und Asset neu hochladen.
- GPU-/CRT-Rendering und Screenshots: siehe Regeln in `AGENTS.md` (kein Fokusklau,
  WGC/`PrintWindow`-Fallback, headless zuerst).
