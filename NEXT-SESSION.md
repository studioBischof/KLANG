# KLANG - naechste Session (Stand 25.12.2026)

Kurzer Einstieg fuer eine neue Session: aktueller Stand, Verifikationspflichten,
Befehle und die offenen Punkte.

## Ausgangslage

- **Release 1.6.13** (Tag `v1.6.13`): Kontrast-Feinkorrektur fuer Dark,
  Mid-Dark und Cream (Dark-Hauptpanels `#282E37` / Rahmen `#39404A`;
  Mid-Dark-Knob-Flaechen `#343A44` effektiv `#454E5F` + dezentes 3x3-Scope-
  Raster `#3C4452`; Cream-Inaktivkontur `#ABA59A`, Beschreibung `#635F59`,
  inaktive Tabs `#807B73`), aktualisierte Theme-Screenshots/Cache-Keys,
  Landingpage-Mid-Dark-Palette (`--cap: #343a44`), Doku inkl. Shared Design
  Library und SCHLAG-Submodul-Sync. Keine Layout-/Klang-/Preset-Aenderungen.
- Release-Asset: `out/KLANG-1.6.13-win64.zip` (Groesse 9.276.089 Bytes, SHA-256
  `43164C835E4FFF1B5ECBB70F3C6A84C835B77E04F04941E89F3AA1AF63EBD506`).
- Version `1.6.13` in `CMakeLists.txt` / README / Landingpage; Deployt:
  `../VST3/KLANG.vst3` und `../Clap/KLANG.clap` (Release 1.6.13).
- Bitwig-Livetest (CLAP, v1.6.9): Fenster erscheint ~1,5 s nach dem Oeffnen
  (erster Start des Plugin-Hosts inklusive); `set_device_window_open` selbst
  antwortet in ~25 ms. `KLANGRender --check-default`: ~0,28 s.
- **Logo:** Drei Sinuswellen direkt nach dem G ersetzen den roten Vollpunkt
  (`LogoLabel::setShowTitleWaves`, Tokens `headerTitleWave*` in
  `shared/KlangTheme.h`; 24 px hoch, 2,2 px nach dem G, Amplituden 100/74/50,
  Abschwaechung 38/62/100 %, Strichstaerke 12 Einheiten fuer alle drei,
  runde Enden). Vektorquellen und Header-Previews unter `design/logo/`
  (`klang-waves.svg`, `klang-logo-dark.svg`, `klang-logo-cream.svg`,
  `header-preview.html`, `header-preview-thicker.html`, `generate_logo.py`).
  Untertitel bleibt 10,5 px Verdana (Glyphen ab y ~ 44, Wellen-Unterkante
  y ~ 38,7 -> 5,4 px Luft).
- **Standard-Theme:** Mid-Dark (Slot 2) fuer frische Installationen
  (`PluginEditor.cpp` Fallback `polytheme::themeMidDark`, `currentTheme = 2`);
  bestehende `gui-state.json` behalten ihr Theme. Landingpage-Palette und
  Default-Screenshot sind Mid-Dark; Dark/Cream bleiben umschaltbar.
- **Shared UI:** `BrowserPopup` liegt in `shared/ui/BrowserPopup.h`; die
  `shared/`-Header bauen als CMake-Target `klang_ui` (CMake-Optionen
  `KLANG_CUSTOM_FONT`, `KLANG_VIDEO_THEME`, `KLANG_THEME_CUSTOMIZATION` kommen
  aus dem Shared-Target). Vendor-Includes sind `SYSTEM`.
- **Sicherheitsstufen im Audiosignalweg (0 Latenz):** Soft Ceiling (~-0,1
  dBFS), gated 4x DC-/Subsonik-Guard, symmetrischer Tape-Hysterese-Guard,
  NaN/Inf-Guards. Details: `docs/audio-safety.md`,
  `tools/audio-safety-limits.json`. Tape-Loss-Koeffizienten werden in
  `prepare()` gecacht (keine Audio-Thread-Allokation bei `tapeSpeed`-Wechsel).
- Zustandsmaschinen dokumentiert: `docs/state-machines.md`.
- Isolierte Unit-Tests: `KLANGRender --unit-tests` (derzeit 1404 Checks:
  ModelCatalog, ParameterFormatting, Preset-Namen/XML-Reparatur,
  Preset-Migrationen/Idempotenz, Preset-Undo/Host-State-Roundtrip,
  Tape-Hysterese-Invariante). TLA+-Skizze zur History-Timer-Race unter
  `verification/tla/`.
- Statische Analyse/Sanitizer: `.clang-tidy`,
  `tools/run-static-analysis.ps1` (`tidy` / `analyze` / `asan` / `ubsan` /
  `all`), Doku: `docs/static-analysis.md`. Stand 21.12.2026: clang-tidy
  **0 Warnungen / 0 Fehler**, MSVC `/analyze` **0 Warnungen / 0 Fehler**,
  UBSan `own_ubsan=0 vendor_ubsan=0` (Vendor-Funde per
  `tools/ubsan-ignorelist.txt` gefiltert).
- Reproduzierbares Release-Paket: `pwsh tools/release.ps1` (baut
  `out/KLANG-<version>-win64.zip` aus VST3/CLAP/Manuals/Screenshots).
  GitHub-Actions-Workflow unter `.github/workflows/checks.yml`.
- Verifikations-Pipeline mit optionaler Post-Build-Kopplung
  (`KLANG_RUN_CHECKS_AFTER_BUILD`, Default `OFF`; nur bei Bedarf/CI
  einschalten) und Pre-push-Hook (`.githooks/pre-push`, lokal
  `core.hooksPath=.githooks`).
- Historische Dokumente liegen unter `docs/archive/`.

## Verifikation (Pflicht vor Abschluss)

```powershell
pwsh tools\run-checks.ps1
# Erwartet: run-checks: pass=37 fail=0 known-fail=0 nulltest=11/11 bench=14/14 ...
```

- **Audio-Safety ist Gate:** `KLANGRender --check-audio-safety` (225 Faelle).
- **Single Source fuer Schwellen:** `tools/audio-safety-limits.json` -> CMake
  generiert `build/generated/AudioSafetyLimits.h`; `tools/sync-safety-docs.ps1`
  haelt die Tabelle in `docs/audio-safety.md` synchron (Gate-Check).
  Schwellen nur mit Freigabe aendern, danach `pwsh tools/sync-safety-docs.ps1`.
- **Referenz-Hashes** (`tools/reference-hashes.json`) und **Bench-Baseline**
  (`tools/bench-baseline.json`) nur bei beabsichtigten Aenderungen und mit
  Freigabe aktualisieren (`-UpdateReferenceHashes`, `-UpdateBenchBaseline`).
- **Post-Build-Kopplung** ist standardmaessig aus; bei Bedarf mit
  `-DKLANG_RUN_CHECKS_AFTER_BUILD=ON` einschalten (oder `run-checks.ps1`
  separat/ueber GitHub Actions laufen lassen).

## Wichtige Befehle

```powershell
# Builds
& 'C:\Program Files\Microsoft Visual Studio\18\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe' --build build --config Release --target KLANG_VST3
& 'C:\Program Files\Microsoft Visual Studio\18\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe' --build build-clap --config Release --target KLANG_CLAP

# Statische Analyse / Sanitizer (eigene Build-Verzeichnisse, gitignored)
pwsh tools\run-static-analysis.ps1 -Mode tidy      # build-tidy/clang-tidy.log
pwsh tools\run-static-analysis.ps1 -Mode analyze   # build-analyze/msvc-analyze.log
pwsh tools\run-static-analysis.ps1 -Mode asan      # build-asan
pwsh tools\run-static-analysis.ps1 -Mode ubsan     # build-ubsan (ClangCL, UBSan only, /MT)
pwsh tools\run-static-analysis.ps1 -Mode all

# Release-Paket
pwsh tools\release.ps1

# Checks einzeln (build\KLANGRender_artefacts\Release\KLANGRender.exe)
--unit-tests
--check-audio-safety [quick]
--validate-content
--verify-layout tools\spacing-expect.json
--check-aux-osc / --check-internal-spread / --check-modmatrix
--osc-switch-test / --check-default
--lfo-check-clap <preset.xml> 64 2.0 out.wav 60   (nur build-clap)
--aux-drag-snapshot out.png preset.xml 0.5

# Theme-Snapshots (0 Dark, 1 Cream, 2 Mid-Dark; optional 3 Video)
& build\KLANGRender_artefacts\Release\KLANGRender.exe --theme-snapshot out.png 2
& build\KLANGRender_artefacts\Release\KLANGRender.exe --preset-snapshot out.png presets/Plaits/Winterlike.xml 1524 868
```

Host-Test-Workflow (Bitwig): VST3/CLAP schliessen, bauen/deployen, neuesten
(untersten) KLANG-Eintrag neu einfuegen, Fenster nicht in den Vordergrund
holen; `KLANGRender`-Snapshots headless bevorzugen. `run-checks.ps1` sichert
`Documents/KLANG/ui/gui-state.json` und stellt es wieder her.

## Erledigt am 25.12.2026 (1.6.13)

- **Kontrast-Feinkorrektur (nur Theme-Farben/Paint, kein Layout/Klang):**
  Dark-Hauptpanels `darkAlpha 0.118` (`#282E37`, Rahmen `#39404A`); Mid-Dark
  Knob-Caps `#343A44` (effektiv `#454E5F`) + dezentes 3x3-Scope-Raster im
  Ruhezustand (`scopeGrid #3C4452`, 75 % Alpha, nur Mid-Dark); Cream
  Inaktiv-Kontur `#ABA59A`, `labelGray #635F59`, `mutedGray #807B73`.
  Dropdowns, Kurven-Wells und Cream/Steingrau-Balance unveraendert.
- **Doku/Screenshots/Release:** CHANGELOG, README, Landingpage (v1.6.13,
  neue Screenshots/Cache-Keys, `--cap: #343a44`), Manual, Design-System und
  `design/DESIGN_COLOURS_CREAM.md` aktualisiert; `docs/screenshot-*.png` neu
  erzeugt. Shared Design Library in KLANG gepflegt und SCHLAG-Submodul auf
  diesen Stand gehoben.
- **Verifikation:** `run-checks.ps1` = `pass=37 fail=0 known-fail=0 nulltest=11/11
  bench=14/14`; KLANG_VST3 und KLANG_CLAP gebaut/deployt; Release-ZIP
  `out/KLANG-1.6.13-win64.zip` (9.276.089 Bytes, SHA-256
  `43164C835E4FFF1B5ECBB70F3C6A84C835B77E04F04941E89F3AA1AF63EBD506`),
  GitHub-Release `v1.6.13`.

## Erledigt am 25.12.2026 (1.6.12)

- **Layout:** VOICES buendelt VOICE PHASE, STEAL MODE FILTER+AMP, GLIDE und
  HOLD (eigene GLIDE-/VOICE-HOLD-Sektionen entfernt); Spalten 2-4 mit
  338/260-Raster (Filter/FilterEnv/AmpEnv oben, FilterMods/LFO/ModMatrix
  unten); LFO ein 4-Knob-Row (Rate, Delay, Fade In, Fade Out); AMP mit
  Vel > Amp / LFO1 > Amp gestapelt (28 px) und Volume rechts (44 px + Ring);
  Mod Matrix 260 px fuer fuenf Zeilen; Filter-/Envelope-Graphen 128 px.
- **Themes:** Sektions-Highlighting fuer OSC, FILTER, FILTER ENVELOPE/AUX,
  AMP ENVELOPE/SEQUENCER und VOICES; Dark/Mid-Dark per Overlay-Tint
  (`#262C34` / `#3F4757`), Cream primaer `#F4F1EC` mit um 10 % gedimmten
  Nebensektionen (`#D7D4CF`) und Grafik-Wells `#E4E1DB`; Settings- und
  Master-FX-Overlay nutzen die jeweilige Highlight-Flaeche. Dropdown-/Popup-/
  Tooltip-Overlays bleiben auf den bisherigen Sheets.
- **UI-Konfiguration:** Staleness-Migrationen fuer voices, filter, filterEnv,
  auxEnv, ampEnv, amp, lfo, lfo2 und lfo3; `spacing_model.py`/`spacing-expect`
  auf das neue Raster aktualisiert.
- **Doku/Release:** CHANGELOG, README, Landingpage (v1.6.12, neue Screenshots
  und Cache-Keys), Manual, Design-Doku, drei Theme-Screenshots; Asset
  `out/KLANG-1.6.12-win64.zip` (9.274.332 Bytes, SHA-256
  `B51A16846738E90DE47F0FE1502B8841525803148D254BBB2A1F4506FB13ACE7`).
- Verifikation: `run-checks.ps1` = `pass=37 fail=0 known-fail=0 nulltest=11/11
  bench=14/14`; KLANG_VST3 und KLANG_CLAP gebaut und deployed.

## Erledigt am 23.12.2026 (1.6.10)

- **Tastaturbedienung:** Geschlossene Dropdowns schrittet man mit Pfeilen und
  Home/End; die Reihenfolge folgt der Anzeige (Presets, Filter, Modelle,
  Mod Source/Dest, Choices). Browser-Fokus wird nach Schliessen an das
  Dropdown zurueckgegeben, Auswahlbalken in Akzentrot.
- **Preset-/Shared-Browser:** Root-Trenner vor Root-Presets, Hover-Guards;
  `BrowserPopup` kann hierarchische Ordner-Spalten (bis 4, pointer-verankert).
- **Content:** Factory-Presets auf Init + Factory-Unterordner begrenzt,
  Tutorial-Ordner entfernt, Manual/README/Landingpage und Keyboard-Doku
  aktualisiert; TRIM-Text gekuerzt.
- Verifikation: `run-checks.ps1` = `pass=37 fail=0 known-fail=0 nulltest=11/11
  bench=14/14`; Release-ZIP 1.6.10 gebaut.

## Erledigt am 21.12.2026 (1.6.9)

- **Preset-Parser-Performance:** `parsePresetXmlFile()` scannt Bytes auf `&`
  (kein String-Rebuild fuer Presets ohne `&`), repariert nackte `&` linear in
  Chunks; `refreshPresetList()` im Editor-Konstruktor 6,2 s -> 0,08 s
  (Editor gesamt ~0,28 s). VST3/CLAP-Fenster oeffnen wieder sofort.
- **Logo-Abstand:** `headerTitleWaveGapScale = 0.0846` (2,2 px zum G) in
  Plugin, SVG-Quellen, Docs, Screenshots; Landingpage-Wellen (Brand + Hero)
  mit Synth-Proportionen (1,54 x Versalhoehe, auf Cap-Mitte zentriert,
  0,154 x Versalhoehe Abstand).
- Verifikation: `run-checks.ps1` = `pass=37 fail=0 known-fail=0 nulltest=11/11
  bench=14/14`; Unit-Tests 1393 OK; Release-ZIP 1.6.9 gebaut.

## Erledigt am 21.12.2026 (1.6.8)

- **Sinuswellen-Logo:** `LogoLabel::setShowTitleWaves` malt drei Sinuswellen
  per `juce::Path` (Rundkappen) mit den Theme-Akzentfarben; Header-Klickbreite
  um die Wellen erweitert; Vollpunkt-Code bleibt inaktiv erhalten. SVG-Lockups
  (Verdana-Konturen) + Header-Previews unter `design/logo/`.
- **Mid-Dark Standard:** Fresh-Install-Fallback auf Slot 2, Landingpage in
  Mid-Dark-Palette mit Wellen-Mark in Header/Hero/Favicon, README/Manual/
  Design-Doku/Screenshots aktualisiert (`docs/screenshot-*.png` neu erzeugt).
- **Preset/Undo:** History-Timer setzt `historyStepPending` auch bei
  ueberholtem Load zurueck, prueft Generation und "Load Preset"-Beschreibung;
  Host-State-Restore entwertet alte Preset-Timer; globale UI-Schluessel lecken
  nicht mehr in wiederhergestellte Zustaende; Monitor-Schluessel werden beim
  Preset-Save entfernt.
- **Audio/DSP:** Family-Fade behaelt Gain bei Shape-Wechsel mitten im Fade
  (Rueckkehr zur aktuellen Family bricht ab); Tape-Loss-Koeffizienten gecacht;
  Preset-Fade-Alter saturiert; tote Zweige/Konstanten entfernt.
- **Refactor/Tooling:** `klang_ui`-Target, `shared/EnvVar.h`,
  `src/PresetFileUtils.h`, Unit-Tests 1243 -> 1385 Checks, clang-tidy/
  `/analyze`/UBSan sauber, `tools/release.ps1`, `.github/workflows/checks.yml`,
  `KLANG_RUN_CHECKS_AFTER_BUILD` Default OFF.
- Verifikation: `run-checks.ps1` = `pass=37 fail=0 known-fail=0 nulltest=11/11
  bench=14/14`; Release-ZIP gebaut (9.416.012 Bytes, SHA-256 `16E127B9...`).

## Offene Punkte fuer die naechste Session

Kein bekannter Codefehler oder Release-Blocker ist offen. Die folgenden Punkte
sind Qualitaets-/Komfortausbau:

1. **GitHub-Release-Upload.**
   - Release `v1.6.13` mit `out/KLANG-1.6.13-win64.zip` ist veroeffentlicht
     (`gh` ist eingeloggt; Landingpage-/README-Links zeigen auf `v1.6.13`).
2. **GitHub-Actions-Workflow validieren (optional).**
   - `.github/workflows/checks.yml` ist angelegt (Windows-Runner: Configure,
     `KLANGRender` bauen, `run-checks.ps1 -SkipBuild`). Erster Push/PR zeigt,
     ob Runner-Generator (`Visual Studio 17 2022`) und Benchmark/Nulltest dort
     durchlaufen.
   - Bitwig-/Host-Tests bleiben lokal.
3. **Aufraeumen (optional, nur bei geschlossener DAW).**
   - In `../VST3` liegen ggf. `KLANG.vst3.old`/`SCHLAG.vst3.old` (fremdes
     Projekt, nicht anfassen ohne Absprache); in `../Clap` ggf. Altlasten
     pruefen.
   - `out/`, `build-asan/`, `build-analyze/`, `build-tidy/`, `build-ubsan/`
     sind gitignored und koennen bei Bedarf geloescht werden.
4. **Vendor-Pflege (optional).**
   - Die 4 UBSan-Funde (JUCE `juce_Files_windows.cpp:102`, Braids
     `digital_oscillator.cc`/`svf.h`) sind per Ignorelist gefiltert, nicht
     gepatcht; Upstream-Meldungen oder Patches waeren die saubere
     Langfrist-Loesung. Die 3 `std::fill`-Praezisierungen in
     `vendor/eurorack` sind lokale, verhaltensgleiche Aenderungen.
