# Film-Postprocess (GPU/CPU)

Stand: 28.12.2026. KLANG ist Film-only; der fruehere CRT-Monitor-Effekt mit
eigenen `CURVATURE`/`SCANLINES`/`GLOW`-Reglern ist entfernt (historische
Notizen: [`docs/archive/crt-monitor-legacy.md`](../archive/crt-monitor-legacy.md)).
Dieses Dokument beschreibt den aktuellen Postprocess des Film-Themes.

Verbindliche Designregeln (Bloom, Grain, Intro, Dropdown-Halo):
[`docs/film-design-system.md`](../film-design-system.md) §13.

## Pfade

- **GPU (`shared/film/MonitorEffectGL.h`, Standard):** haengt sich ueber einen
  kleinen Hook in `vendor/JUCE/modules/juce_opengl/opengl/juce_OpenGLContext.*`
  vor den Blit ins Fenster. Ein Shader-Pass pro benoetigtem Frame:
  - Zwei-Pass-Bloom (Bright-Pass -> halb aufgeloester Blur -> Composite),
  - statisches Filmkorn (256x256-Tile, Seed `0x4B4C414E`, 4 %),
  - 500-ms-Intro-Fade aus `#141517`,
  - Dropdown-Halo um offene In-Canvas-Listen (26 Design-px Radius).
  Die Design-Groesse kommt als `designSize`-Uniform aus der Editorflaeche
  (auch im gedockten Fenster korrekt); die Bloom-Schwellen/Gewichte liegen in
  `shared/film/KlangThemeFamily.h` (`klangtheme::film::glow`, `grain`).
- **CPU (`shared/film/FilmEffect.h`):** `juce::ImageEffectFilter` mit
  derselben Pipeline wie der GPU-Shader: halb aufgeloester 2x2-Bright-Pass
  (Schwelle pro Sample), separabler 9-Tap-Gaussian (H/V), bilineares
  Bloom-Upsampling, Design-Koordinaten-Grain (gleiche Y-Orientierung wie GL),
  Intro-Fade und begrenzter Dropdown-Halo (26-Design-px-Bounding-Box,
  bilineare Taps, premultiplied Blending). Laeuft:
  - waehrend des GPU-Warmups (bis der GL-Kontext einen ersten Frame
    praesentiert hat, damit der Intro-Fade ab dem ersten sichtbaren Frame
    stimmt),
  - im reinen CPU-Build (`KLANG_CRT_GPU=OFF` bzw. CPU-Variante),
  - in `KLANGRender`-Snapshots (volle CPU-Referenz, deterministisch).
- **CPU-Fallback (schlank):** Ohne GPU/OpenGL oder wenn der GL-Kontext nicht
  innerhalb von 2 s bereitsteht, zeigt der Editor den Film-Look ohne Bloom
  und ohne Dropdown-Halo: gleiche Farben/Panels/Layout und ein gecachtes
  statisches Grain-Tile-Overlay. GUI OPTIONS zeigt dann
  `FILM RENDERER: CPU FALLBACK`. Nach einem Kontextverlust wird der GPU-Pfad
  ueber `reconnect()` erneut verbunden (Timer-Retry nach 2 s und bei erneutem
  `visibilityChanged`), statt dauerhaft auf CPU zu bleiben.
  - Erzwingen: `"filmCpuFallback": true` in
    `Documents/KLANG/ui/gui-state.json` (Rescan oder Plugin neu oeffnen);
    `false` stellt die automatische GPU-Wahl wieder her.
  - Snapshots ignorieren den Fallback und rendern immer die volle Referenz.

## Zustand und Persistenz

- Der Postprocess ist eine reine GUI-Eigenschaft und wird **nicht** in Presets
  gespeichert.
- `Documents/KLANG/ui/gui-state.json` (Schema v10) speichert nur
  `filmCpuFallback` neben den theme-neutralen Optionen; alte Theme-/Style-/
  Monitor-Keys (`monitorOn*`, `monitorCurve*`, `monitorScan*`, `monitorGlow*`)
  werden beim Laden/Host-State entfernt.
- Das Intro laeuft einmal pro Plug-in-Instanz (`filmIntroClaimed` im
  Processor), nicht beim erneuten Oeffnen des Editorfensters. Snapshots pinnen
  den Fortschritt auf 1,0.

## Build-Optionen

- `KLANG_CRT_GPU` (Default `ON`, Name historisch): kompiliert den GPU-Pfad
  (`MonitorEffectGL`) samt OpenGL-Hook. `OFF` baut nur den CPU-Film-Effekt;
  der Hook bleibt inert.
- `KLANG_CPU_VARIANT=ON`: erstellt zusaetzlich die getrennte Test-Variante
  `KLANG_CPU` mit abgeschaltetem GPU-Pfad (eigener Produktname/Bundle-ID).
- `KLANGRender` (Headless-Snapshots und Checks) nutzt immer die CPU-Referenz.

## Dateien

| Datei | Zweck |
|---|---|
| `shared/film/MonitorEffectGL.h` | GPU-Pfad, Zwei-Pass-Bloom/Grain/Halo/Intro-Shader, Hook-Anbindung, Kontext-Status |
| `shared/film/FilmEffect.h` | CPU-Postprocess (Bloom, Grain, Intro, Halo), CPU-Referenz fuer Snapshots |
| `shared/film/KlangThemeFamily.h` | Film-Tokens: Background, Grain/Glow/Halo/Intro-Defaults |
| `src/PluginEditor.cpp/.h` | `applyMonitorSettings()`, `ensureGpuMonitorEffect()`, 2-s-Fallback, Grain-Overlay, gui-state |
| `shared/film/GuiSettingsOverlay.h` | Anzeige des Renderer-Status in GUI OPTIONS |
| `vendor/JUCE/modules/juce_opengl/opengl/juce_OpenGLContext.*` | Postprocess-Hook (`postProcessComponentRender`) und erster Frame ohne weisses Flackern |
| `CMakeLists.txt` | Optionen `KLANG_CRT_GPU`, `KLANG_CPU_VARIANT` |

### JUCE-Patch (vendored)

- `postProcessComponentRender`: erlaubt dem Editor, die FBO vor dem Blit durch
  den Film-Shader zu ziehen; ohne gesetzten Hook verhaelt sich JUCE unveraendert.
- Erster Frame: solange das GL-Kindfenster noch nichts praesentiert hat, malt
  `CachedImage::paint()` in den Software-Elternkontext; das GL-Fenster bleibt
  bis zum ersten `SwapBuffers()` transparent/versteckt, danach wird es
  deckend geschaltet. Damit ist die UI sofort sichtbar und es gibt kein
  weisses Zwischenbild.
- Bei JUCE-Updates den Patch in `drawComponentBuffer()` sowie
  `CachedImage::paint()`/`NativeContext` nachziehen; ohne Patch kompiliert
  KLANG weiter, faellt aber auf den CPU-Pfad zurueck.

## Verifikation

- Headless: `KLANGRender --theme-snapshot out.png` (CPU-Referenz, 1388x748).
- CPU-Variante: `KLANGRender --check-film-cpu` bzw. die volle Pipeline
  `pwsh tools/run-checks.ps1` (39 Checks, Nulltest 11/11, Bench 14/14).
- Im Host: kein GL-Kontext -> nach 2 s CPU-Fallback, UI bleibt bedienbar;
  GUI OPTIONS zeigt `FILM RENDERER: CPU FALLBACK` und der Rescan/Neustart
  stellt die automatische GPU-Wahl wieder her.
