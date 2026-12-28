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
- Stand 21.12.2026: **0 Warnungen / 0 Fehler** auf den sieben Projektdateien.
  Umgebungsvariablen laufen ueber `shared/core/EnvVar.h` (`_dupenv_s` statt
  `std::getenv`), CLI-Argumente in `KLANGRender` ueber gepruefte
  `strtol`/`strtod`-Helfer, JUCE-Deprecations sind auf die aktuellen APIs
  umgestellt.

## MSVC `/analyze`

- CMake-Option: `-DKLANG_MSVC_ANALYZE=ON` (Default `OFF`). Sie setzt die
  Analyzer-Flags nur auf die eigenen Quelldateien (`src/*.cpp`), nicht auf
  JUCE/Vendor.
- Die Vendor-Include-Pfade (`vendor/eurorack`, `vendor/sst-filters/include`,
  `vendor/sst-basic-blocks/include`) sind als `SYSTEM` markiert; zusaetzlich
  setzen die Analyzer-Flags `/analyze:external-`, `/external:templates-`,
  `/external:W0` und `/external:anglebrackets`, damit Header-Findings aus
  Drittcode nicht im Log landen (`tools/run-static-analysis.ps1` setzt
  zusaetzlich `CAExcludePath` auf `vendor/`).
- Bewusst gesetzt: `/analyze:stacksize 32768` (die rund 28 KB Scratch-Arrays
  in `processBlock` und die ~18 KB in `runKlangRender` passen in den
  Standard-1-MB-Stack und sind reviewed) und `/wd6326` (beabsichtigte
  Konstantenvergleiche in Katalog-Selbstchecks und defensiven
  Resource-/BinaryData-Guards).
- Aufruf: `pwsh tools/run-static-analysis.ps1 -Mode analyze`
  konfiguriert `build-analyze` und baut `KLANGRender`; das Log liegt unter
  `build-analyze/msvc-analyze.log`. Ein frischer Lauf mit `-Reconfigure` wird
  empfohlen, wenn sich Header/Includes aendern.
- Triage 21.12.2026: Shadowing (`C6246`), `data`-Kollisionen mit dem
  Vendor-Global aus `braids/dsp/wordlist.h` (`C6244`), Stack-Hinweise
  (`C6262`), `std::fill`-Konvertierungen in Vendor-Templates (`C4244`) und
  der falsch-positive Null-Zeiger-Hinweis in `RenderTest.cpp` (`C28182`) sind
  behoben bzw. durch die SYSTEM-/Extern-Flags beseitigt. Stand 21.12.2026:
  **0 Warnungen / 0 Fehler** (vorher 382 Warnzeilen).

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
  - Optional (Default `ON`): `KLANG_SANITIZE_IGNORELIST` bindet
    `tools/ubsan-ignorelist.txt` per `-fsanitize-ignorelist=` ein. Die Liste
    filtert nur die bekannten Vendor-Funde nach Kategorie und Dateiname
    (`[alignment]` fuer `juce_Files_windows.cpp`; `[signed-integer-overflow]`
    fuer `digital_oscillator.cc` und `svf.h`). Eigener Code bleibt ungefiltert;
    mit `-DKLANG_SANITIZE_IGNORELIST=OFF` werden die Vendor-Funde wieder
    einzeln gezaehlt.

## Alle Modi

```powershell
pwsh tools/run-static-analysis.ps1 -Mode all
pwsh tools/run-static-analysis.ps1 -Mode analyze -Reconfigure
```
