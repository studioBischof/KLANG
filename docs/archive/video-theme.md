> **Historisch / Legacy:** Das experimentelle Video-Theme ist in KLANG
> entfernt (Phase B; `KLANG_VIDEO_THEME`/`VideoBackdrop` nicht mehr Teil des
> Produkts). Diese Notizen bleiben nur als Historie erhalten.

# Video-Theme (experimentell, standardmäßig aus)

Das optionale GUI-Theme **"Video"** (Theme-Index 2) legt einen stummen,
vor- und rückwärts laufenden Filmclip hinter die Oberfläche. Es ist derzeit
**deaktiviert**: Der Button fehlt, der Frame-Blob wird nicht in den Build
eingebettet, und der Theme-Zyklus umfasst die beiden Standard-Themes
(Dark, Cream).

Der Code bleibt vollständig im Repository, damit das Feature später wieder
aktiviert oder weiterentwickelt werden kann.

## Bestandteile

| Datei | Zweck |
| --- | --- |
| `src/VideoBackdrop.h` | Ping-Pong-Wiedergabe, JPEG-Decode, Cover-Skalierung, Tint/Helligkeit |
| `tools/pack-theme-video.ps1` | Erzeugt aus einem Video den eingebetteten Frame-Blob |
| `shared/UiTheme.h` | Theme-Index 4, `videoBackground`, `KLANG_VIDEO_THEME` |
| `shared/ui/PolyWidgets.h` | Video-Button in den GUI-Options (nur mit `KLANG_VIDEO_THEME`) |
| `src/PluginEditor.cpp/.h` | Backdrop-Lebenszyklus (nur mit `KLANG_VIDEO_THEME`) |
| `CMakeLists.txt` | Option `KLANG_VIDEO_THEME`, Binary-Data-Target `PlaitsThemeFrames` (Blob `resources/theme/forest_960.bin`) |

## Wieder aktivieren

1. Frame-Blob erzeugen (ffmpeg muss im PATH liegen):
   ```powershell
   cd KLANG
   pwsh tools/pack-theme-video.ps1 `
       -Video "C:\clips\clip.mp4" `
       -Output "resources/theme/forest_960.bin" `
       -CropTop 16 -CropBottom 18
   ```
   `CropTop`/`CropBottom` entfernen schwarze Letterbox-Zeilen des Quellvideos.
   Ohne Crop-Parameter werden sie nicht entfernt.

2. CMake mit aktivierter Option konfigurieren, z. B.:
   ```powershell
   cmake -S . -B build -DKLANG_VIDEO_THEME=ON
   cmake --build build --config Release --target KLANG_VST3
   ```
   Alternativ den Default in `CMakeLists.txt` auf `ON` setzen.

3. Nach dem Build erscheint in den GUI-Options der fünfte Theme-Button
   **Video**, und der Titel-Klick zyklisiert fünf Themes.

Ohne `-DKLANG_VIDEO_THEME=ON` wird weder der Blob eingebunden noch
`VideoBackdrop.h` kompiliert; die Dateien bleiben aber im Baum.

## Technik

- **Kein MP4-Decoder:** JUCE kann keine Videodateien dekodieren. Der Packer
  extrahiert JPEG-Frames (Standard: 15 fps, 960×540) und schreibt sie in ein
  kompaktes Blob-Format:
  `PPVF`-Header, Version, fps, Frame-Anzahl, Maße, Größen-Tabelle, JPEG-Daten.
- **Wiedergabe:** 15-fps-Frames werden mit halber Geschwindigkeit (7,5 fps)
  abgespielt. Die Sequenz läuft 0 → N−1 → 0 (Ping-Pong), damit der Clip ohne
  harten Sprung loopt.
- **Decoding:** Das aktuelle Frame wird beim Timer-Tick als JPEG dekodiert und
  als `juce::Image` gehalten. Kein Vorpuffern, kein GPU-Zugriff.
- **Darstellung:** `RectanglePlacement::fillDestination` skaliert auf die
  Fenstergröße und beschneidet den Überstand.
- **Hintergrund-Stil:** Die BACKGROUND-Regler (Hue, Sättigung, Helligkeit)
  wirken auf Video **und** flache Theme-Hintergründe. Die Helligkeit ist ein
  absoluter Wert: 100 % = weiß , −100 % = schwarz; pro Theme wird der
  Slider auf die Helligkeit der jeweiligen Hintergrundfarbe gesetzt und separat
  gespeichert. Defaults: Sättigung 35 %, Tint Off; Doppelklick setzt zurück.
- **Text + Lines + Fills:** Der linke Block steuert Schrift, Linien und die
  Füllflächen (Reglerkörper, Combos, Slider-Grautöne) über Hue, Sättigung und
  Helligkeit. Auch diese Werte werden pro Theme gespeichert; beim Theme-Wechsel
  werden die Slider auf die Werte des Ziel-Themes gesetzt, nichts wird übernommen.
  Defaults: 100 % Helligkeit, 45 % Sättigung, Tint Off. Doppelklick setzt auf
  diese Werte zurück.
- **Nicht in Presets:** Theme, Text-/Hintergrund-Stil werden beim Preset-Speichern
  entfernt und gehören zum Plugin-/DAW-State.

## Rechtehinweis

Die Frames stammen aus dem Quellvideo. Bei einem Filmclip liegen die Rechte
beim Rechteinhaber; ein Build mit eingebetteten Frames darf ohne Erlaubnis
nicht weitergegeben werden. Für Tests/Experimente lokal erzeugen.
