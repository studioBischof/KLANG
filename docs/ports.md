# Ports (macOS / Linux)

KLANG wird offiziell nur für **Windows x64** gebaut und getestet. Ports sind
willkommen — der Quellcode steht unter AGPL-3.0, Forks mit Änderungen müssen
die Lizenz und den Quellcode (inklusive der eigenen Änderungen) verfügbar
halten. Diese Notiz sammelt, was beim Forken und Bauen auf macOS oder Linux
schon vorbereitet ist und welche Baustellen bekannt sind.

## Was für Ports schon vorbereitet ist

- **CMake-Deploy:** Der `POST_BUILD`-Schritt mit
  `cmake/deploy-vst3.ps1` und der Kopie nach `../VST3` läuft nur noch unter
  `WIN32`. Auf macOS/Linux baut `KLANG_VST3` ohne PowerShell und ohne
  Schreibzugriff außerhalb des Build-Ordners.
- **Manuelles/Referenz-Doku wird weiter in den Artefakt-Ordner kopiert**
  (`KLANG_artefacts/<Config>/KLANG-Manual.md`,
  `Clap+Mod-Matrix-Desitinations.md`).
- **IR-Ordner fehlt in einem frischen Klon:** `POLY_DEFAULT_IR_DIR` zeigt
  standardmäßig auf `../polyMutable/IRs` (außerhalb des Repositories). Fehlt
  der Ordner, gibt CMake nur einen Status-Hinweis aus; der Build läuft durch,
  und Master FX startet ohne Factory-IR. Eigene IR per
  `-DPOLY_IR_DIR=/pfad/zum/ordner` (dort liegt
  `7H Studio B Close 100% 96kHz.wav`) setzen.
- **Plattformneutrale Teile:** JUCE (inkl. VST3/Standalone, Dateidialoge,
  OpenGL-Context), Plaits/Braids/stmlib, sst-filters; Presets, Themes und
  UI-JSON liegen unter `~/Documents/KLANG` (via
  `juce::File::getSpecialLocation(userDocumentsDirectory)`), es gibt keine
  Registry- oder `%APPDATA%`-Pfade.
- **Windows-API** ist gekapselt: `QueryThreadCycleTime` in
  `src/RenderTest.cpp` hat für Nicht-Windows einen Stub (liefert 0, der
  CPU-Zyklen-Benchmark ist dort also nur eingeschränkt aussagekräftig),
  `__declspec(noinline)` in `src/PluginProcessor.h` hängt unter `_MSC_VER`.

## Bekannte Baustellen

### 1. x86_64 / SSE2 ist Pflicht (größter Posten)

CMake bricht auf Nicht-x86-Zielen (Apple Silicon, Linux aarch64) mit einer
klaren Meldung ab:

- `SIMDE_UNAVAILABLE=1` wird für x86_64 gesetzt. In
  `vendor/sst-basic-blocks/include/sst/basic-blocks/simd/setup.h` wird
  `SIMD_M128` damit auf `__m128` abgebildet.
- `src/PluginProcessor.cpp` bindet `<immintrin.h>` ein und nutzt rohe
  SSE-Intrinsics (`__m128`, `_mm_*`) im gepackten 4-Stimmen-Filterpfad (ca.
  Zeilen 228 und 5915–6060 sowie 6450–6790). Es gibt einen Skalar-Fallback
  („No SIMD pack exists for this chunk“), aber der Pack-Code selbst und
  `filterPassthrough(SIMD_M128 …)` sind nicht weggeschaltet.

Optionen für einen ARM64-Port:

1. **Schnell:** x86_64 bauen (auf Apple Silicon unter Rosetta 2) oder auf
   ARM64 den SIMD-Pack-Pfad per `#if defined(__SSE2__)` deaktivieren und den
   Skalar-Fallback nutzen — funktioniert, kostet aber Filter-CPU; mit
   `KLANGRender` nachmessen.
2. **Sauber:** SIMDe vendoren (`simde/x86/sse4.2.h`, nicht im Repo),
   `SIMDE_UNAVAILABLE` für ARM64 weglassen, `<immintrin.h>` in
   `src/PluginProcessor.cpp` durch die SIMDe-Kompatibilität ersetzen bzw. den
   Pack-Pfad auf NEON/SIMDe umstellen. Danach Audio-Parität gegen den
   Windows-Build prüfen.

### 2. UI / Schriften

- Das Layout ist auf feste Textmaße abgestimmt. Ohne Segoe UI (macOS: SF
  Pro/Helvetica, Linux: DejaVu u. Ä.) verschieben sich Textbreiten,
  Spalten und Popups. Vor/Nach dem Port mit
  `KLANGRender --theme-snapshot out.png [themeIndex]` Snapshots vergleichen
  und Layout-Defs (`presets/ui/*.json`, Defaults im Code) nachziehen.
- `KLANG_CUSTOM_FONT=ON` (Default OFF) lädt JetBrains Mono aus
  `KLANG_FONT_DIR`; der Default-Pfad in `shared/UiFont.h` ist ein
  Windows-Pfad (`C:/Users/bjoern/Downloads/…`) und muss auf dem Zielsystem
  gesetzt oder durch einen eingebetteten Font ersetzt werden.

### 3. OpenGL-CRT-Pfad (`KLANG_CRT_GPU`, Default ON)

- Der GPU-CRT-Effekt nutzt OpenGL über JUCE; der Hook
  (`postProcessComponentRender`) sitzt im plattformneutralen Teil des
  vendored JUCE (`vendor/JUCE/modules/juce_opengl/opengl/juce_OpenGLContext.*`)
  und ist nicht auf WGL zugeschnitten.
- macOS hat OpenGL deprecated, unterstützt aber bis 4.1; auf echter Hardware
  testen (inkl. HiDPI und Bildschirm-Snapshot). Bei Problemen als Rückfall
  mit `-DKLANG_CRT_GPU=OFF` bauen (CPU-Pfad ist vorhanden).

### 4. Video-Theme (optional, Default OFF)

`KLANG_VIDEO_THEME=ON` erwartet `resources/theme/forest_960.bin` aus
`tools/pack-theme-video.ps1` (PowerShell). Für Ports einfach aus lassen;
das Blob müsste sonst einmalig auf Windows erzeugt und mitgeliefert werden.

### 5. Formate, Bundles, Signierung

- `FORMATS VST3 Standalone` — für Logic/GarageBand zusätzlich `AU` in
  `juce_add_plugin` aufnehmen. Universal Binary über
  `-DCMAKE_OSX_ARCHITECTURES="arm64;x86_64"` (setzt einen funktionierenden
  arm64-Build voraus).
- Artefakt: `build/KLANG_artefacts/Release/VST3/KLANG.vst3` (macOS:
  `KLANG.vst3/Contents/MacOS/KLANG`, Linux: `KLANG.vst3/Contents/x86_64-linux/KLANG.so`).
- Für Verteilung außerhalb des eigenen Rechners braucht macOS eine
  Developer-ID-Signatur, Hardened Runtime und Notarization (`codesign`,
  `xcrun notarytool`, Stapling) — das geht nur mit macOS-Werkzeugen und einem
  Apple-Developer-Account. Ein Fork zum Selbstbauen braucht das nicht.

## Bauen und Prüfen nach dem Port

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target KLANG_VST3 KLANGRender --parallel
```

Prüfungen ohne DAW:

- **Audio-Parität:** `KLANGRender` (Offline-Render, WAV-Ausgabe) mit denselben
  Presets/Parametern wie auf Windows laufen lassen und WAVs vergleichen
  (Erwartung: nur Rundungsunterschiede, Filter-SIMD vs. Skalar kann minimal
  abweichen).
- **UI:** `KLANGRender --theme-snapshot out.png 0` (Themes 0..n) und mit den
  Referenzbildern unter `docs/editor*.png` vergleichen.
- **Host-Smoke-Test:** VST3 (AU) in Bitwig/Reaper auf dem Zielsystem laden,
  Note spielen, Editor öffnen, Preset wechseln.

## CI-Weg ohne eigenen Mac

Ein GitHub-Actions-Workflow mit `macos-latest` kann bauen, `KLANGRender`
laufen lassen und die Artefakte hochladen. Signierung/Notarisierung lässt
sich später über Secrets (Zertifikat, Apple-ID/App-Passwort, Team-ID)
ergänzen. Das ist erfahrungsgemäß der pragmatischste Weg für einen Release
ohne eigenen Mac.
