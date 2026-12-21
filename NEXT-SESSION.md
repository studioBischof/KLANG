# KLANG - naechste Session (Stand 20.12.2026)

Kurzer Einstieg fuer eine neue Session: aktueller Stand, Verifikationspflichten,
Befehle und die naechsten Schritte.

## Ausgangslage

- Version `1.6.7` in `CMakeLists.txt` / README; Release `1.6.7` enthält
  Mid-Dark/Paletten-Update, Audio-Safety, Tape-Hysterese-Fix und die
  Verifikations-Pipeline (CHANGELOG aktualisiert, Factory-Content aus
  `Documents/KLANG/` synchronisiert).
- Deployt: `../VST3/KLANG.vst3` und `../Clap/KLANG.clap` (jeweils aktueller
  Build). Das User-Preset `Documents/KLANG/Presets/Too Loud.xml` ist in VST3
  und CLAP verifiziert (kein Engine-Absturz mehr).
- Neue Sicherheitsstufen im Audiosignalweg (0 Latenz): Soft Ceiling (~-0,1
  dBFS), gated DC-/Subsonik-Guard, symmetrischer Tape-Hysterese-Guard,
  NaN/Inf-Guards. Details und verbindliche Zahlen: `docs/audio-safety.md`,
  `tools/audio-safety-limits.json`.
- Zustandsmaschinen dokumentiert: `docs/state-machines.md` (Voice-Lifecycle/
  Steal, Preset-Read-only/Undo, Migrations-Orders).
- Isolierte Unit-Tests: `KLANGRender --unit-tests` (ModelCatalog,
  ParameterFormatting; Teil der Pipeline).
- Optionale statische Analyse/Sanitizer: `tools/run-static-analysis.ps1`
  (clang-tidy `.clang-tidy`, MSVC `/analyze`, ASan/UBSan-CMake-Optionen),
  siehe `docs/static-analysis.md`.
- Verifikations-Pipeline mit Post-Build-Kopplung (`KLANG_VST3`/`KLANG_CLAP`
  bauen `KLANGRender` mit und starten danach `run-checks.ps1`) und
  Pre-push-Hook (`.githooks/pre-push`, lokal `core.hooksPath=.githooks`).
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
- **Post-Build-Kopplung** abschaltbar mit `-DKLANG_RUN_CHECKS_AFTER_BUILD=OFF`.

## Wichtige Befehle

```powershell
# Builds (fuehren automatisch die Pipeline aus)
& 'C:\Program Files\Microsoft Visual Studio\18\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe' --build build --config Release --target KLANG_VST3
& 'C:\Program Files\Microsoft Visual Studio\18\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe' --build build-clap --config Release --target KLANG_CLAP

# Checks einzeln (build\KLANGRender_artefacts\Release\KLANGRender.exe)
--check-audio-safety [quick]
--validate-content
--verify-layout tools\spacing-expect.json
--check-aux-osc / --check-internal-spread / --check-modmatrix
--osc-switch-test / --check-default
--lfo-check-clap <preset.xml> 64 2.0 out.wav 60   (nur build-clap)
--aux-drag-snapshot out.png preset.xml 0.5
```

Host-Test-Workflow (Bitwig): VST3/CLAP schliessen, bauen/deployen, neuesten
(untersten) KLANG-Eintrag neu einfuegen, Fenster nicht in den Vordergrund
holen; `KLANGRender`-Snapshots headless bevorzugen. `run-checks.ps1` sichert
`Documents/KLANG/ui/gui-state.json` und stellt es wieder her.

## Offen / naechste Schritte

1. **Release 1.6.7 vorbereiten:** CHANGELOG-Eintrag (Audio-Safety,
   Tape-Hysterese-Fix, Pipeline/Nulltest/Post-Build), Version in
   `CMakeLists.txt` und README, Factory-Content-Abgleich mit
   `Documents/KLANG/` (nicht `Too Loud.xml`), VST3/CLAP bauen, Push ueber den
   Pre-push-Hook, Tag + GitHub-Release (nur mit Freigabe).
2. **Optional:** GitHub-Actions-Workflow (Windows-Runner); statische Analyse
   im Alltag laufen lassen (clang-tidy-Installation, MSVC `/analyze`,
   ASan/UBSan-Builds); Unit-Tests um Preset-Namens-/Migrationshelfer und
   Hysterese-Invarianten erweitern.
3. **Aufraeumen:** bei geschlossener DAW alte `.old`-Bundles in `../VST3` /
   `../Clap` entfernen.
