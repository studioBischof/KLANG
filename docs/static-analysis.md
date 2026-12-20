# Statische Analyse und Sanitizer

Optionale, zusaetzliche Sensoren neben der normalen `run-checks.ps1`-Pipeline.
Alle laufen in eigenen Build-Verzeichnissen; der Release-Build bleibt unberuehrt.

## clang-tidy

- Konfiguration: `.clang-tidy` im Repo-Root (`bugprone-*`, `performance-*`,
  `portability-*`; `vendor/`/Build-Ordner ausgeschlossen).
- Aufruf: `pwsh tools/run-static-analysis.ps1 -Mode tidy`
- Benoetigt `clang-tidy` im `PATH` und eine `compile_commands.json`
  (z. B. `build-tidy` mit Ninja + clang-cl oder Makefile-Generator,
  `-DCMAKE_EXPORT_COMPILE_COMMANDS=ON`). Fehlt das Tool, meldet das Skript
  `SKIP` und den Installationshinweis.

## MSVC `/analyze`

- CMake-Option: `-DKLANG_MSVC_ANALYZE=ON` (Default `OFF`). Sie setzt `/analyze`
  nur auf die eigenen Quelldateien (`src/*.cpp`), nicht auf JUCE/Vendor.
- Aufruf: `pwsh tools/run-static-analysis.ps1 -Mode analyze`
  konfiguriert `build-analyze` und baut `KLANGRender`; das Log liegt unter
  `build-analyze/msvc-analyze.log`.

## Adress-/Undefined-Behavior-Sanitizer

- CMake-Optionen:
  - `KLANG_SANITIZE_ADDRESS=ON` (MSVC `/fsanitize=address` bzw. Clang
    `-fsanitize=address`), Default `OFF`.
  - `KLANG_SANITIZE_UNDEFINED=ON` (`-fsanitize=undefined`, nur Clang/GCC;
    unter reinem MSVC wird die Option ignoriert und gewarnt).
- Aufruf: `pwsh tools/run-static-analysis.ps1 -Mode asan` konfiguriert
  `build-asan`, baut `KLANGRender` und fuehrt `--unit-tests`,
  `--validate-content` und `--check-audio-safety quick` aus; Logs unter
  `build-asan/asan-build.log` und `build-asan/asan-run.log`. Das Skript sucht
  die MSVC-ASan-Runtime (`clang_rt.asan_dynamic-x86_64.dll`) im
  Visual-Studio-Tools-Verzeichnis und legt sie fuer die Smoke-Checks in den
  `PATH`. Verifiziert: Build und Smoke-Checks laufen mit ASan gruen.
- Fuer einen vollstaendigen Sanitizer-Lauf kann anschliessend
  `build-asan/KLANGRender_artefacts/Release/KLANGRender.exe --check-audio-safety`
  bzw. `pwsh tools/run-checks.ps1 -SkipBuild -BuildDir build-asan -SkipBench`
  verwendet werden.

## Alle Modi

```powershell
pwsh tools/run-static-analysis.ps1 -Mode all
pwsh tools/run-static-analysis.ps1 -Mode analyze -Reconfigure
```
