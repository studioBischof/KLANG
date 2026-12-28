# Historisch: Custom UI Font (entfernt)

> Dieser Schalter (KLANG_CUSTOM_FONT) und der JetBrains-Mono-Loader wurden
> entfernt. KLANG nutzt fest die eingebetteten Film-Schriften (IBM Plex Sans /
> Chakra Petch); der fruehere Fallback ist nicht mehr Teil des Builds.

# Custom UI Font (optional, standardmäßig aus)

KLANG kann optional **JetBrains Mono** für alle UI-Texte verwenden. Die Option
ist **deaktiviert**: Ohne `-DKLANG_CUSTOM_FONT=ON` wird exakt der bisherige
Default-Font verwendet, das Bild bleibt pixelidentisch.

Das Feature ist als Build-Option (`KLANG_CUSTOM_FONT`) angelegt.

## Bestandteile

| Datei | Zweck |
| --- | --- |
| `shared/UiFont.h` | Option, Typeface-Loader, `klangfont::options()` |
| `shared/ui/PolyWidgets.h` | Labels, Captions, Werte, Choices, Toggles |
| `shared/ui/ScopeComponent.h` | Scope-Texte |
| `shared/UiTheme.h` | Button-/Combo-/Popup-Fonts (nur mit Option) |
| `CMakeLists.txt` | Option `KLANG_CUSTOM_FONT` |

## Aktivieren

1. Fontdateien bereitstellen. Benötigt werden:
   - `JetBrainsMono-Regular.ttf`
   - `JetBrainsMono-Bold.ttf`

   Standardpfad:
   ```text
   C:\Users\bjoern\Downloads\JetBrainsMono-2.304\fonts\ttf
   ```
   Alternativ den Ordner über die Umgebungsvariable `KLANG_FONT_DIR` setzen.

2. CMake mit aktivierter Option konfigurieren:
   ```powershell
   cmake -S . -B build -DKLANG_CUSTOM_FONT=ON
   cmake --build build --config Release --target KLANG_VST3
   cmake --build build --config Release --target KLANGRender
   ```

3. Snapshot prüfen:
   ```powershell
   KLANGRender.exe --theme-snapshot font.png 0
   ```

Ohne `-DKLANG_CUSTOM_FONT=ON` wird kein Font geladen; `klangfont::options()`
liefert dann direkt `juce::FontOptions(height, style)`.

## Verhalten

- Es werden **Regular** und **Bold** geladen; Bold wird für Captions,
  Sektionstitel und aktive Zustände verwendet.
- Fehlen die Dateien, fällt die UI automatisch auf den bisherigen Font zurück.
- Die Geometrie bleibt unverändert: Textslots haben feste Höhen, das Layout
  springt nicht.
- JetBrains Mono ist breiter als der Default-Font. Lange Labels können früher
  ellipsiert werden; im Zweifel Typografie (Größe/Tracking) anpassen.
- Nur der UI-Text ist betroffen, keine DSP-, Parameter- oder Preset-Daten.

## Für eine Auslieferung

Der aktuelle Loader liest die TTFs zur Laufzeit aus einem lokalen Ordner. Für
ein verteilbares Plugin die Dateien einbetten:

```cmake
juce_add_binary_data(KLANGFontData SOURCES
    resources/fonts/JetBrainsMono-Regular.ttf
    resources/fonts/JetBrainsMono-Bold.ttf)
target_link_libraries(KLANG PRIVATE KLANGFontData)
target_link_libraries(KLANGRender PRIVATE KLANGFontData)
```

Danach in `shared/UiFont.h` `BinaryData::…` statt `File::loadFileAsData`
verwenden. Die `MemoryBlock`-Lebensdauer bleibt wie im aktuellen Loader.

## Abnahme

- `-DKLANG_CUSTOM_FONT=OFF`: Snapshot byte-identisch zum vorherigen Stand.
- `-DKLANG_CUSTOM_FONT=ON`: Font sichtbar; `--verify-layout` und
  `--audit-interaction` bleiben Exit 0.
- Drei Themes prüfen (Dark, Mid-Dark und Cream; Video optional).

