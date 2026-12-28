# Film-Theme (KLANG)

Stand: 28.12.2026. Das **Film**-Theme (2D-Film-Look aus dem
NeuerLook-Prototyp, Branch `feel-prototype`) ist seit 1.7.0 die einzige
visuelle Identität von KLANG und der Default des normalen KLANG-Builds
(`KLANG.vst3` / `KLANG.clap`). Der frühere Test-VST `KLANG-Film` und die
alten Themes im KLANG-Build sind retired; SCHLAG nutzt die Legacy-Familie
weiterhin über `klang_ui_legacy`.

**Verbindliche Designregeln: `docs/film-design-system.md`** (Spalten-,
Abstands-, Typografie-, Knob-, Slider-, Dropdown- und Overlay-Regeln).
Status/Build/Verifikation stehen unten; bei Widersprüchen zu den
Designwerten gilt das Designsystem-Dokument.

Hinweis (Abgleich 28.12.2026): Dieses Dokument ist die Theme-/Runtime-
Uebersicht (Defaults, Renderer, Build, Verifikation). Verbindlich fuer alle
Pixel-, Layout- und Interaktionsregeln ist `docs/film-design-system.md`;
ueberholte Zwischenstaende sind unten als historisch markiert.

## Status

- **Film** ist das einzige Theme in KLANG. Es gibt keinen Theme-Umschalter,
  keinen Titel-Klick-Zyklus, keine Theme-XML/Paletten-Installation und keine
  Style/CRT-Spalten mehr; GUI OPTIONS enthält nur Value Labels, Animations,
  User Folder und Credits.
- `Documents/KLANG/ui/gui-state.json` (v10) speichert nur theme-neutrale
  Optionen. Alte `gui-state.json`- und `gui-state-film.json`-Dateien werden
  beim Laden migriert (Theme-/Style-/Monitor-Keys werden gestrippt).
- Der Prototyp-Editorbar (GRAIN/WHITE LEVEL/GLOW-Slider, TEXT-Toggle) wurde
  bewusst **nicht** übernommen. Die Default-Werte sind fest eingebaut.
- Es gibt nur den **Weißmodus** (off-white Ink auf matten Crimson-/Anthrazit-
  Flächen). Kein Black-Ink-Umschalter.
- Filmkorn ist ein statisches, deterministisches 256×256-Tile (Seed
  `0x4b4c414e`, 4.0 % Deckung); **keine Grain-Animation**.
- **GPU-Bloom:** Der Film-Glow läuft als Zwei-Pass-Bloom (halb aufgelöster
  Bright-Pass, separabler 9-Tap-Blur horizontal/vertikal, ein Bloom-Sample im
  Composite) statt 24 Vollbild-Taps pro Pixel; Schwellen/Gamma/Gewichtung
  bleiben gleich, Grain und Dropdown-Halo kommen weiterhin danach.
- **GPU/CPU-Renderer:** Standard ist der GPU-Postprocess (Bloom/Glow,
  Dropdown-Halo, Grain). Ohne GPU (OpenGL nicht verfügbar, Start fehlgeschlagen
  oder ohne GPU gebaut) greift der schlanke **CPU-Fallback**: gleiche Farben,
  Panels und Layout, statischer Hintergrund-Grain als gecachtes Tile-Overlay
  (kein Vollbild-CPU-Effekt), aber **kein Glow/Halo**.
  GUI OPTIONS zeigt dann `FILM RENDERER: CPU FALLBACK` (der Hinweis, dass das
  Design nicht 100 % abgebildet wird). CPU-Modus lässt sich per
  `"filmCpuFallback": true` in `Documents/KLANG/ui/gui-state.json` erzwingen
  (Rescan oder Plugin neu öffnen); `false` stellt die automatische GPU-Wahl
  wieder her. Headless-Snapshots zeigen weiterhin die volle Referenz mit Glow.
- Das Film-Theme nutzt die **1388 × 748-Leinwand** (Prototyp-Layout 1:1:
  Panel-Ende 724 + 24 px Unterrand wie die Seitenraender; feste Proportion
  1388:748 beim Skalieren; gedockte Fenster behalten die Hoehe und skalieren
  die Designgroesse). Da KLANG Film-only ist, gibt es keinen Rueckwechsel auf
  das 1220 × 696-V05-Raster. Alle Sektionen (OSC, Filter, Envelopes, LFO,
  Scope, Mod Matrix, Voices, Amp, Master FX, Settings, Browser, Tooltips,
  Tutorials) sind vorhanden.

## Eingebaute Defaults (vorerst fest)

| Wert | Default |
| --- | --- |
| Grain | `0.04` (4.0 %) |
| White Glow | `0.20x` (max `0.50x`) |
| Dropdown-/Black-Glow | `0.50x` (Black-Glow in Weißmodus nicht aktiv) |
| White Level | `1.00x` (0.20–1.50x) |
| Intro-Fade | 500 ms Ease-out-cubic aus `#141517` (CPU-`FilmEffect` + GL-Shader) |

## Design-Abgleich mit dem Prototyp (Runde 1, 26.12.2026) - historisch

> **Historische Abgleichsnotiz.** Die damaligen Zwischenstaende sind
> ueberholt; massgeblich sind `docs/film-design-system.md` und der Film-only-
> Stand seit 1.7.0. Einzelne Zahlen unten wurden nachgezogen, wo sie
> irrefuehrend waeren.

Erster Abgleich (Film-Theme; V05/Dark/Mid-Dark/Cream bleiben als Legacy in
`shared/legacy` fuer SCHLAG erhalten):

- **Titelleiste:** native Prototyp-Geometrie auf der 1388er-Leinwand: Höhe
  64 px, Panels bei y = 76, Hairline bei y = 64 über die Inhaltsbreite
  (Margin 24), Spalten 5 × 260 px mit 10 px Gap, Panel-Bottom 724. Marke
  22 px / Untertitel 14 px Medium, Logo/Untertitel glyphbündig mit der
  Sektion darunter. Preset 20 px SemiBold **großgeschrieben** mit
  1,6-px-Unterstrich direkt unter der Schrift, Preset-Pfeile erscheinen nur
  bei Hover links/rechts und schalten direkt (Klick auf den Text öffnet die
  Liste). `SAVE`/`SAVE AS` an den Prototyp-Positionen (x = 468/532),
  `FX:` 16 px SemiBold mit 1,6-px-Unterstrich nur unter `FX`, Stage-Buttons
  `ER`/`COMP`/`TAPE` in den Prototyp-Breiten (42/56/48 px, 28 px hoch) mit
  aktivem `#5C5F64`-Feld, Kettenbalken 6 × 24, ER-Mix-Knob als
  abgeschnittener NeuerLook-Regler (Ø 20 px, Rim 1,5 / Bogen 3,0 / Marker
  2,3), Master-Volume 212 px sichtbare Spur mit durchgehender 0-dB-Linie
  (1,5 px, ragt oben und unten gleich weit über den Thumb hinaus),
  randloses Level-Meter (14 × 28), Hamburger mit exakt gleichen
  Linienabständen (16 × 2 px Linien, Zentren 5 px – breiter als hoch),
  Trennlinie unter der Titelleiste.
- **Fonts:** Die eingebetteten Fonts werden jetzt über die tatsächlichen
  BinaryData-Ressourcennamen geladen (`IBMPlexSansSemiBold_ttf` usw.); vorher
  griff der Film-Look auf den System-Fallback zurück.
- **Sektionen:** `VOICES` ist wieder Hero-Rot (Prototyp-Aufteilung: OSC, FILTER,
  beide Envelopes, VOICES rot; SCOPE, FILTER MODS, LFO, MOD MATRIX, AMP grau),
  alle Sektionstitel 16 px SemiBold (IBM Plex, Tracking 0,08) ohne Kompression.
  Titel-Dropdown-Logik wie im Prototyp: OSC-Familie links / Modell rechts
  (gleicher 16-px-Titelstil, Unterstrich exakt in Textbreite, Hover-Dreiecke
  8 px neben dem Text, Klick auf den Text öffnet die Liste), FILTER-Typ als
  Titel-Dropdown (3 Einträge: Klick öffnet die Liste), FILTER/AUX ENVELOPE und
  AMP ENVELOPE/SEQUENCER als einzelnes Titel-Dropdown (2 Einträge: Klick
  toggelt, Pfeile bei Hover). VOICES als eine 4er-Knob-Reihe
  (VOICES/UNISON mit Center-Readout 16 px bzw. 12,5 px ab 3 Zeichen, DETUNE,
  PAN SPREAD zweizeilig).
- **Controls/Listen:** gerahmte Segmente/Buttons 1,0-px-Rahmen (42 %, 0,5 px
  eingerückt), aktive Füllung 20 % Weiß, Hover 8 %; offene Dropdown-Listen
  `#242122` ohne Rahmen, 3-px-Marker, Hover 14 %; Modell-/Wert-Dropdowns als
  unterstrichene Textfelder; Film-Werte in Chakra Petch 15,5 px (soweit die
  vorhandenen V05-Zeilenhöhen es zulassen); Slide-Werte/Bezeichner folgen der
  14-px-Mindestgröße, wo der Rahmen Platz bietet.
- **Intro:** 500 ms Ease-out-cubic aus `#141517` in `FilmEffect` (CPU) und
  `MonitorEffectGL` (GPU), ausgelöst beim ersten Anzeigen (einmal pro Plug-in-Instanz); Snapshots bleiben unverändert (Fortschritt 1,0).

## Aktueller Designstand (Kurzfassung)

Verbindlich sind die Regeln in `docs/film-design-system.md`; diese
Kurzfassung verweist nur auf die wichtigsten Tokens/Dateien:

- **Leinwand:** 1388 × 748, feste Proportion; Aussenmargin 24, 5 Spalten
  × 260 px, Gap 10, Panel-Top 76, Panel-Bottom 724.
- **Sektionen:** Panel-Padding 16, Header 20 px bei y = Panel-Top + 16,
  Content ab +44 (Graphen ab +50), Graph 140, BlockGap 10, RowGap 8; Tokens
  in `film::space` / `film::layout` (`shared/film/KlangThemeFamily.h`),
  Builder-Helfer in `shared/core/ui/FilmLayout.h`.
- **Typografie:** IBM Plex Sans + Chakra Petch; Titel 16 SemiBold, Labels
  14 Medium/Regular, Werte 15,5 Chakra, Center-Readouts 16/12,5 px.
- **Regler/Slider:** 42 px Standard, 48 px LFO/AMP-Volume, 36 px AMP klein;
  Slider-Spur 3 px, Thumb 4 × 16, um den Thumb-Radius eingerueckt.
- **Buttons/Segmente:** 1,0-px-Rahmen (42 %, 0,5 px Inset), Haehe 26 px
  (Titelleiste 28, SCOPE 22); aktiv 20 % Fuellung, Hover 8 %, Press 16 %;
  Titelleiste rahmenlos.
- **Dropdowns:** = 2 Eintraege klicken direkt, ab 3 Eintraegen oeffnet die
  Liste; Hover-Dreiecke 8 px links/rechts mit 16-px-Trefferzonen; offene
  Listen `#242122` ohne Rahmen mit Glow/Halo.
- **Overlays:** Sheets zentriert, Scrim ~70 %, Ecken 0; Tokens
  `overlayPadding` 24, `overlayPaddingWide` 32, `overlayContentInset` 28;
  MASTER FX 920 × 682 (Karten 864 px), GUI OPTIONS 660 virt. px.
- **Zustaende:** Disabled-Text 42-50 %, Icons 32 %, Fokusrahmen 82 %,
  Hit-Ziel 32 px (`filmHitBounds`), Tooltip-Policy in
  `docs/film-design-system.md` (Dropdowns).
- **Postprocess:** GPU `MonitorEffectGL` (Zwei-Pass-Bloom, Grain, Intro,
  Dropdown-Halo) mit CPU-Fallback; Details in
  `docs/ui/film-postprocess.md`.

Die frueheren Abschnitte "Raster/Typografie/Dropdowns/Panels" und die Liste
"Bewusst noch offen" waren Zwischenstaende des sektionsweisen Durchgangs und
sind abgeschlossen; offene Punkte fuehren `NEXT-SESSION.md` und
`docs/roadmap.md`.

## Build

```powershell
cmake -S . -B build -G "Visual Studio 18 2026" -A x64
cmake --build build --config Release --target KLANG_VST3
```

Ergebnis:

- `build/KLANG_artefacts/Release/VST3/KLANG.vst3`
- Deploy nach `../VST3/KLANG.vst3` (Post-Build-Schritt).

`KLANG_FILM_THEME=ON`, `KLANG_NEW_THEME=ON` und
`KLANG_THEME_CUSTOMIZATION=OFF` sind in `CMakeLists.txt` fest verdrahtet
(gemischte alte Build-Caches werden per `FORCE` aktualisiert). Der frühere
`KLANG_FILM_VST3`/`KLANG-Film`-Testtarget existiert nicht mehr; für
Entwicklung und Release wird `KLANG_VST3` bzw. `KLANG_CLAP` gebaut.

## Umschalten

- Kein Umschalten mehr: Film ist das einzige Theme. `setTheme()` und
  `setThemeForSnapshot()` erzwingen Film unabhängig von alten State- oder
  Snapshot-Theme-Werten.
- Film verwendet feste weiße Ink-Farben und den Film-Postprocess
  (CPU-Fallback / GPU) statt CRT.

## Implementierung

| Bereich | Datei |
| --- | --- |
| Film-Tokens (Farben, Grain/Glow/Typografie-Defaults) | `shared/film/KlangThemeFamily.h` (`klangtheme::film`) |
| Theme-Slot, Reihenfolge, Cycle | `shared/core/UiTheme.h` |
| Palette/LAF-Weiche, Font-Aktivierung | `shared/core/PluginLookAndFeel.h` |
| Eingebettete Fonts (IBM Plex Sans, Chakra Petch, OFL) | `resources/fonts/`, `shared/core/UiFont.h` |
| Flache Film-Optik (Slider, Knobs, Combos, Popups) | `shared/film/KlangLookAndFeel.h` (Legacy-V05: `shared/legacy/KlangLookAndFeel.h`) |
| Sektionen, Panels, Buttons, Meter | `shared/core/ui/PolyWidgets.h`, `shared/core/ui/UiSectionBuilder.h`, Film-Widgets `shared/film/PolyWidgetsFamily.h` |
| Film-Settings-Overlay (GUI OPTIONS) | `shared/film/GuiSettingsOverlay.h` |
| Graphen, Scope, Graph-Icons | `src/FilterResponseGraph.h`, `src/EnvelopeGraph.h`, `shared/film/ScopeComponent.h`, `src/GraphToggleButton.h` |
| Film-Postprocess (CPU/Snapshot) | `shared/film/FilmEffect.h` |
| Film-Postprocess (GPU, OpenGL-Hook) | `shared/film/MonitorEffectGL.h` (Details: `docs/ui/film-postprocess.md`) |
| Editor-Lebenszyklus, Film-only-Theme, gui-state v10 | `src/PluginEditor.cpp/.h` |
| Build-Optionen (Film-only gesetzt), Font-Binary-Data | `CMakeLists.txt`, `shared/CMakeLists.txt` |

## Verifikation

```powershell
# Headless-Snapshot des Film-Themes (immer 1388x748)
build\KLANGRender_artefacts\Release\KLANGRender.exe `
    --theme-snapshot out-film.png

# Film-only / gui-state / alte Theme-Indizes bleiben Film
build\KLANGRender_artefacts\Release\KLANGRender.exe --check-film-theme

# Volle Pipeline
pwsh tools/run-checks.ps1
```

Hinweis: `KLANGRender`-Snapshots schreiben in
`Documents/KLANG/ui/gui-state.json`; `run-checks.ps1` sichert/restoriert die
Datei. Manuelle Snapshots daher mit Backup laufen lassen.

## Offen

- Aktuelle offene Punkte: GPU-Look einmal im Bitwig-Host gegen die
  CPU-Referenz sichten (manueller Host-Check), optionale weitere
  Performance-Experimente. Tab-/Fokus-Schicht inkl. Overlay-Fokusfalle und
  A11y-Labels, GPU-Halo-Bounding-Box sowie CPU/GPU-Bloom-/Grain-Paritaet sind
  umgesetzt und durch `--audit-interaction`/die Pipeline geprueft. Siehe
  `NEXT-SESSION.md` / `docs/roadmap.md`.
- Phase B/C der Designsprache sind abgeschlossen; die Legacy-Designregeln
  liegen historisch in `docs/archive/design-system-legacy.md`.
