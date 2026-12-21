# Statische Analyse und Sanitizer

Optionale, zusaetzliche Sensoren neben der normalen `run-checks.ps1`-Pipeline.
Alle laufen in eigenen Build-Verzeichnissen; der Release-Build bleibt unberuehrt.

## clang-tidy

- Konfiguration: `.clang-tidy` im Repo-Root (`bugprone-*`, `performance-*`,
  `portability-*`; `vendor/`/Build-Ordner ausgeschlossen).
- Aufruf: `pwsh tools/run-static-analysis.ps1 -Mode tidy`
- Das Skript findet `clang-tidy`, `clang-cl` und `ninja` auch in der
  Visual-Studio-Installation (`VC\Tools\Llvm\x64\bin`,
  `Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja`), ohne dass sie im
  `PATH` stehen muessen. Fehlt `clang-cl`, meldet es `SKIP` mit Hinweis.
- Benoetigt `clang-cl` (Komponente **C++ Clang tools for Windows**) und eine
  `compile_commands.json`; das Skript konfiguriert bei Bedarf automatisch
  `build-tidy` (Ninja + clang-cl, `-DCMAKE_EXPORT_COMPILE_COMMANDS=ON`) und
  erzeugt die Binary-Data-Header (`KlangIRsData.h` etc.), bevor `clang-tidy`
  auf die sieben Projektquelldateien laeuft. Log: `build-tidy/clang-tidy.log`.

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
- **UBSan ueber Clang-cl:** `pwsh tools/run-static-analysis.ps1 -Mode ubsan`
  konfiguriert `build-ubsan` mit `-T ClangCL` und
  `-DKLANG_SANITIZE_UNDEFINED=ON` und
  `-DCMAKE_MSVC_RUNTIME_LIBRARY=MultiThreaded` (statische CRT, weil Clangs
  `ubsan_standalone_cxx` unter Windows gegen /MT gebaut ist; ohne ASan, weil
  Clang-ASan unter Windows/JUCE falsche `global-buffer-overflow`-Treffer auf
  String-Literalen meldet), baut `KLANGRender`
  und fuehrt dieselben Smoke-Checks aus; Logs unter
  `build-ubsan/ubsan-build.log` bzw. `build-ubsan/ubsan-run.log`. Erfordert
  die VS-Komponente **C++ Clang tools for Windows** (liefert `clang-cl`).
  Die vendorierten stmlib-/Plaits-Header schuetzen ihre
  `__attribute__`-Kompatibilitaetsmakros mit `!_MSC_VER || __clang__`, damit
  clang-cl die Clang-Intrinsics-Header nicht beschaedigt.
  UBSan laeuft mit `halt_on_error=0`; das Skript ordnet jeden Bericht nach
  Quelldatei ein und schlaegt nur bei Funden in `src/` oder `shared/` fehl.
  Bekannte Funde in Drittcode (JUCE-`ULARGE_INTEGER`-Alignment in
  `juce_Files_windows.cpp`, Signed-Overflow in Braids-DSP) werden gezaehlt
  (`vendor_ubsan`) und im Log festgehalten.

## Alle Modi

```powershell
pwsh tools/run-static-analysis.ps1 -Mode all
pwsh tools/run-static-analysis.ps1 -Mode analyze -Reconfigure
```
