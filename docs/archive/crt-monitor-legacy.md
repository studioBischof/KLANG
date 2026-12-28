> **Historisch / Legacy:** Diese Notizen beschreiben den frueheren
> CRT-Monitor-Effekt mit eigenen Reglern (`MONITOR`-Sektion in GUI OPTIONS,
> Curvature/Scanlines/Glow). Dieser Effekt und seine Regler sind in KLANG
> entfernt (gui-state v10 strippt `monitor*`-Keys). Aktuell ist der
> Film-Postprocess: [`docs/ui/film-postprocess.md`](../ui/film-postprocess.md).

# CRT-Monitor-Effekt (`MONITOR (GPU)`)

**Status:** aktiv, standardmäßig an; pro Nutzer umschaltbar.
**Geltungsbereich:** gesamter KLANG-Editor inklusive Settings-, Master-FX- und
Preset-Overlays.
**Code:** `shared/film/MonitorEffectGL.h` (GPU), `shared/legacy/MonitorEffect.h`
(CPU-Fallback), `shared/core/ui/PolyWidgets.h` (Settings-Sektion),
`src/PluginEditor.*` (Lebenszyklus), `vendor/JUCE` (Postprocess-Hook).

---

## 1. Bedienung

`GUI OPTIONS` → Spalte **MONITOR (GPU)**:

| Element | Bedeutung |
|---|---|
| Schalter (`On`) | Schaltet den Effekt; Zustand über Toggle-Stil, Label fest `On`. Gilt **global für alle Themes**. |
| `CURVATURE` | Wölbung, **0–15 %**. 0 = keine Verzerrung, keine Vignette, keine runden Ecken. |
| `SCANLINES` | Tiefe der horizontalen Scanlines (0–100 %). |
| `GLOW` | Bloom um helle Pixel (0–50 %). |

**Startwerte pro Theme:** Dark `0 / 20 / 15`, Cream `0 / 20 / 15`
(jeweils `CURVATURE / SCANLINES / GLOW`). Die drei Regler gelten **pro Theme**; der MONITOR-Schalter ist global
(Standard an, Label fest `On`).
Gespeichert wird in `<Dokumente>/KLANG/ui/gui-state.json` (`monitorOn`,
`monitorCurve<N>`, `monitorScan<N>`, `monitorGlow<N>`), nicht im Preset.

Der Bezel außerhalb der Wölbung verwendet `background` mit 30 % Richtung
`outline` — dadurch entsteht in jedem Theme ein passender „Fernsehrahmen“.

---

## 2. Architektur

### GPU (Standard)

JUCE rendert die Komponenten inkrementell (nur Dirty-Regionen) in seinen
internen FBO. Direkt vor dem Blit ins Fenster ruft
`OpenGLContext::CachedImage::drawComponentBuffer()` den Postprocess-Hook auf.
Der CRT-Effekt ist ein einziger Fullscreen-Fragment-Shader-Pass über diese FBO:

- Barrel-Warp, Vignette, Scanlines, 12-Tap-Bloom
- Bezel-Farbe aus dem Theme
- keine Reduktion der Auflösung → Text bleibt scharf
- pro Frame nur der Shader-Pass, kein Neuzeichnen des Komponentenbaums
- dadurch 60 Hz (auch Scope/LFO) und keine Input-Stalls

Ohne gesetzten Hook (`nullptr`) verhält sich JUCE exakt wie vorher — der Patch
ist inert.

### CPU-Fallback

`polyui::MonitorEffect` ist ein `juce::ImageEffectFilter` auf dem Editor
(Warp, Vignette, Scanlines, Bloom). Er übernimmt automatisch, wenn nach 2 s
kein OpenGL-Kontext bereitsteht (`KLANG_CRT_GPU`-Pfad), sowie manuell nach
Aus- und Wiedereinschalten des MONITOR-Schalters (Neustart).

### Scope

`shared/film/ScopeComponent.h` is driven by `VBlankAttachment`. Repaints are
capped at about 60 fps by skipping whole display refreshes (60/120/240 Hz
displays paint every 1st/2nd/4th vblank, keeping even frame spacing); 120 fps
was dropped because the small scope doubles paint/copy work without visible
benefit. The 60 Hz timer only runs until the first vblank and takes over again
if vblank events stop; while vblank is active a 2 Hz watchdog checks for
stalled events, so no permanent double clock runs. A dirty gate based on an
atomic sample revision plus mode/source/LFO-index changes skips waveform
repaints when no new samples arrived (the welcome animation still repaints
until the first note). LFO traces are decimated to about two points per
horizontal pixel so slow LFO windows (up to 32,000 samples) do not build or
stroke thousands of path segments per frame. The scope ring buffer uses atomic
float slots (relaxed loads/stores, release/acquire for the write position),
samples are sanitised on the audio side, and the message thread copies the
ring in at most two contiguous runs without per-sample modulo; the audio
thread stays lock-free and allocation-free. The LFO scope window uses the
effective rate including the scoped voice's rate modulation; a Free-running
Poly LFO keeps pushing samples even while no note is held.

---

## 3. Dateien

| Datei | Zweck |
|---|---|
| `shared/film/MonitorEffectGL.h` | GPU-Pfad, Shader, Hook-Anbindung, Atomics |
| `shared/legacy/MonitorEffect.h` | CPU-Fallback (`ImageEffectFilter`) |
| `shared/core/ui/PolyWidgets.h` + `shared/film/GuiSettingsOverlay.h` | `GuiSettingsTexts`, Layout (Film-Overlay ohne MONITOR-Sektion) |
| `shared/film/ScopeComponent.h` | VBlank-getriebener Scope (~60-fps-Cap mit ganzen VBlank-Sprüngen, 2-Hz-Watchdog + 60-Hz-Fallback nur ohne VBlank), Dirty-Repaint-Gate (Sample-Revision/Modus/Quelle/Welcome), LFO-Trace-Dezimierung, atomarer Ringpuffer mit segmentweisem Kopieren |
| `src/PluginEditor.h/.cpp` | `applyMonitorSettings()`, `ensureGpuMonitorEffect()`, 2-s-Fallback, Persistenz |
| `vendor/JUCE/.../juce_OpenGLContext.h/.cpp` | Postprocess-Hook |
| `CMakeLists.txt` | Option `KLANG_CRT_GPU`, `juce::juce_opengl` |

### JUCE-Patch (vendored, ca. 15 Zeilen)

`juce_OpenGLContext.h`:

```cpp
struct ComponentRenderPostProcessArgs
{
    GLuint sourceTextureID = 0;
    int    sourceWidth = 0, sourceHeight = 0;
    int    targetWidth = 0, targetHeight = 0;
    bool   sourceOriginTopLeft = true;
};

using ComponentRenderPostProcess =
    std::function<bool (const ComponentRenderPostProcessArgs&)>;

ComponentRenderPostProcess postProcessComponentRender; // vor attachTo() setzen
```

`juce_OpenGLContext.cpp`, in `CachedImage::drawComponentBuffer()` nach
`glBindTexture`/`cacheBounds`: Ist der Hook gesetzt und liefert `true`, wird
der normale `copyTexture`-Blit übersprungen.

Erster Frame (Windows, gegen weißes Flackern beim Öffnen):

- `juce_OpenGLContext.cpp`, `CachedImage::paint()`: Solange das GL-Kindfenster
  noch keinen Frame präsentiert hat, malt `paint()` die Komponente in den
  Software-Elternkontext (`paintEntireComponent`). Ohne das setzt JUCE beim
  Attach das `CachedImage` und lässt die Elternfläche leer/weiß, bis der
  erste GL-Frame erscheint.
- `juce_OpenGL_windows.h`, `NativeContext`: Das eingebettete GL-Kindfenster
  wird als `WS_EX_LAYERED` mit Alpha 0 erzeugt, bleibt zunächst versteckt und
  wird nach dem ersten `SwapBuffers()` transparent gemappt. Erst wenn ein
  weiterer Frame auf dem sichtbaren Fenster geswappt wurde, schaltet
  `handleAsyncUpdate()` per `SetLayeredWindowAttributes(..., 255, LWA_ALPHA)`
  auf deckend. `hasPresentedFirstFrame()` steuert den Software-Fallback in
  `CachedImage::paint()`.

Damit bleibt beim Start die normale UI sichtbar, bis die GPU-CRT-Oberfläche
fertig präsentiert ist; ein weißer Zwischenframe entfällt.

**Bei JUCE-Updates:** Patch an `drawComponentBuffer()` sowie an
`CachedImage::paint()` / `NativeContext` nachziehen; ohne den
Postprocess-Patch kompiliert KLANG weiter (Hook fehlt dann → kein GPU-Effekt,
CPU-Fallback).

---

## 4. Build

```powershell
cmake -S . -B build -DKLANG_CRT_GPU=ON
cmake --build build --config Release --target KLANG_VST3
```

`KLANG_CRT_GPU=OFF` baut den reinen CPU-Pfad (kein GL-Effekt, Hook bleibt inert).

---

## 5. Verifikation

Gemessen im Host (Bitwig 6.1, Windows, 1543×917 physisch):

| Verfahren | Zeit/Frame | effektive Rate |
|---|---|---|
| Voll-Snapshot (Software) | ~50–57 ms | ~20 Hz |
| Voll-Render in eigenes FBO | ~78 ms | ~13 Hz |
| **Hook-Postprocess (aktuell)** | nur Shader-Pass | **60 Hz** |

Weitere Checks:

- `CURVATURE=0, SCANLINES=0, GLOW=0` → Bild 1:1 scharf, keine Y-Flip-Fehler.
- Bezel-Farbe pro Theme: Dark `(36,39,45)` bei
  Hintergrund `(24,25,30)` bzw. `(221,223,223)`.
- MONITOR-Schalter aus (Toggle `On` deaktiviert) → Hook inaktiv,
  Software-Pfad unverändert.
- Fallback: kein GL-Kontext → nach 2 s CPU-Effekt, UI bleibt bedienbar.

### Test-Workflow

Vor jedem Build das VST im Host **schließen**, dann bauen/deployen, dann neu
öffnen. Sonst hält der Plugin-Host die alte DLL; im Browser erscheinen
Mehrfacheinträge, und man testet gegen eine alte Instanz.

### Screenshots ohne Fokusklau

Automatisierte Sichtprüfungen dürfen das Fenster nicht nach vorn holen:

- **Kein `SetWindowPos(TOPMOST)`** zum Fotografieren. Das Fenster bleibt hinter
  den Fenstern des Nutzers.
- **Windows Graphics Capture (WGC)** als erste Wahl: nimmt ein Fenster über
  seinen Handle auch verdeckt auf.
- **Fallback `PrintWindow(PW_RENDERFULLCONTENT)`**: bei OpenGL/D3D-Fenstern
  oft schwarz — nur nach Prüfung verwenden. Für das KLANG-GL-Fenster wurde er
  verifiziert: liefert das komplette UI inklusive CRT-Effekt ohne Hochholen.
- **KLANGRender** (`--theme-snapshot`) rendert die CPU-Pfade komplett ohne
  Fenster und ist für Layout-/Farbprüfungen immer der bevorzugte Weg.
- Das Öffnen des Plugin-Fensters in Bitwig steuert der Host; ein kurzes
  Sichtbarwerden beim Öffnen lässt sich nicht vermeiden. Danach bleibt es im
  Hintergrund, und die Aufnahme erfolgt ohne Hochholen.

---

## 6. Grenzen

- Der GPU-Pfad benötigt OpenGL im Host; fällt sonst auf CPU zurück.
- Maus-Hitboxen bleiben unverzerrt (der Effekt ist ein Postprocess). Bei
  `CURVATURE ≤ 15 %` liegt der Versatz an den Rändern im Pixelbereich.
- Der Effekt wird nicht in Presets gespeichert (reine GUI-Einstellung).
