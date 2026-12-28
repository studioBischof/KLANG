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
- Das Film-Theme nutzt die **1388 × 748-Leinwand** (Prototyp-Breite/-Layout; Panel-Ende 724 + 24 px Unterrand wie die Seitenränder statt der 68-px-Test-Bar-Zone; feste Proportion 1388:748 beim Skalieren) (Fenster wird beim
  Theme-Wechsel auf diese Größe gesetzt); Dark/Mid-Dark/Cream bleiben beim
  1220 × 696-Raster. Alle Sektionen (OSC, Filter, Envelopes, LFO, Scope,
  Mod Matrix, Voices, Amp, Master FX, Settings, Browser, Tooltips, Tutorials)
  sind weiterhin vorhanden.

## Eingebaute Defaults (vorerst fest)

| Wert | Default |
| --- | --- |
| Grain | `0.04` (4.0 %) |
| White Glow | `0.20x` (max `0.50x`) |
| Dropdown-/Black-Glow | `0.50x` (Black-Glow in Weißmodus nicht aktiv) |
| White Level | `1.00x` (0.20–1.50x) |
| Intro-Fade | 500 ms Ease-out-cubic aus `#141517` (CPU-`FilmEffect` + GL-Shader) |

## Design-Abgleich mit dem Prototyp (Runde 1, 26.12.2026)

Bereits angeglichen (nur Film-Theme, Dark/Mid-Dark/Cream bleiben unverändert):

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
  Titel-Dropdown (3 Einträge: Klick zykliert), FILTER/AUX ENVELOPE und
  AMP ENVELOPE/SEQUENCER als einzelnes Titel-Dropdown (2 Einträge: Klick
  toggelt, Pfeile bei Hover). VOICES als eine 4er-Knob-Reihe
  (VOICES/UNISON mit Center-Readout 16 px bzw. 12,5 px ab 3 Zeichen, DETUNE,
  PAN SPREAD zweizeilig).
- **Controls/Listen:** gerahmte Segmente/Buttons 1,6-px-Rahmen (42 %, 0,8 px
  eingerückt), aktive Füllung 20 % Weiß, Hover 8 %; offene Dropdown-Listen
  `#242122` ohne Rahmen, 3-px-Marker, Hover 14 %; Modell-/Wert-Dropdowns als
  unterstrichene Textfelder; Film-Werte in Chakra Petch 15,5 px (soweit die
  vorhandenen V05-Zeilenhöhen es zulassen); Slide-Werte/Bezeichner folgen der
  14-px-Mindestgröße, wo der Rahmen Platz bietet.
- **Intro:** 500 ms Ease-out-cubic aus `#141517` in `FilmEffect` (CPU) und
  `MonitorEffectGL` (GPU), ausgelöst beim ersten Anzeigen und beim Wechsel ins
  Film-Theme; Snapshots bleiben unverändert (Fortschritt 1,0).

## Verbindliche Film-Designregeln (Prototyp-Vorlage + VST-Abgleich)

Quelle ist der Prototyp (`docs/feel-prototype-design-system.md` im
feel-prototype-Worktree, Canvas 1388×792) – das Film-Theme rendert auf
**derselben Leinwand 1388×792** (kein Skalieren der Werte; das Editorfenster
wird beim Wechsel ins Film-Theme auf 1388×748 gesetzt, beim Zurückschalten
auf 1220×696, jeweils nur aus der exakten Design-Größe). Diese Regeln gelten
ab sofort für jede weitere Sektion; Abweichungen nur bewusst und hier
dokumentiert.

### Raster

- Außenmargin 24, Spalten 5 × 260, Gap 10, Panel-Top y = 76, Panel-Bottom
  y = 724 (darunter die freie Test-Bar-Zone der Vorlage, im Plugin leer).
- **Panel-Padding 16 px auf allen Seiten**: Inhalt, Titel und Labels
  beginnen 16 px vom Panelrand; die unterste Control-Zeile endet 16 px
  über dem Panelboden. Sektionshöhe an den echten Frame-Bounds verankern
  (nicht an JSON-Nodehöhen – der OSC-Body ist z. B. 404 px hoch, die
  Sektion im Film 448 px).
- Headerzeile 20 px hoch bei y = PanelTop + 16; Trennlinien/Hairlines in
  der Panelmitte zwischen Blöcken (1 px, 20 % Weiß).
- Sektionshöhen wie Prototyp: OSC/VOICES 448, FILTER/Envelopes 350,
  FILTER MODS/LFO/MOD MATRIX 288, SCOPE/AMP 190 (Spalte füllt 76..724).

### Typografie

- Eingebettet: IBM Plex Sans (Regular/Medium/SemiBold) + Chakra Petch
  SemiBold. **Alle** Labels, Titel, Captions und Buttons in Großbuchstaben.
- Sektionstitel und Titel-Dropdowns: **16 px SemiBold, Tracking 0,08**,
  immer gleich (kein horizontales Stauchen). Statische Titel ohne
  Unterstrich; Dropdowns mit 1,6-px-Unterstrich exakt in Textbreite bei
  `bottom - 3`.
- Labels/Captions: **14 px Medium** (Knob-Captions Tracking 0,02, Makro-/
  Noise-Zeilen Tracking 0,10). Werte beim Regeln: **15,5 px Chakra Petch**,
  ersetzt die Caption auf derselben Grundlinie (Noise-Zeilen: mittig über
  dem Slider). Center-Readouts: 16 px Chakra, ab 3 Zeichen 12,5 px.
- Beschreibungstexte/Dropdown-Werte: 14 px Regular. Kleinste Schrift
  14 px – in der Titelleiste gelten die nativen Prototyp-Werte (Wortmarke
  22 px, Preset 20 px, Untertitel/Controls 14 px, FX: 16 px).
- JUCE-`Label` zeichnet Glyphen ~5 px rechts der Bounds: Film-Zeilenlabels
  (Makros, Noise, TUNING, AUX) werden mit `x - 5` gesetzt, damit die Glyphen
  bündig mit der Content-Kante (Content + 1 px Bearing) stehen wie die
  Titel-Dropdowns. Ausnahme: Labels mit explizitem Border 0 (OSC-Beschreibung)
  nicht verschieben.

### Drehregler

- NeuerLook-Geometrie: 270°-Sweep, unten abgeschnitten: der Rim endet
  exakt bei `cy + 0,707·R` (Sweep-Enden 135°/405°) – bei Min/Max ist nichts
  vom Kreis unterhalb dieser Linie sichtbar. Dünner Rim 1,5 px (62 % Ink),
  Wertbogen 3,2 px, Marker 2,4 px (rund).
  Größen: 42 px Standard, 48 px LFO/AMP-Volume, 36 px AMP klein;
  ER-Mix in der Titelleiste Ø 18 px mit skalierten Strichen (1,3/2,6/2,0).
- Caption immer unter dem Regler, zentriert. Center-Readout nur wo der
  Prototyp ihn vorsieht (COARSE, FINE, VOICES, UNISON) – BEND zeigt den
  Wert im Film-Theme ebenfalls mittig (bewusste Abweichung), TRIM nicht.

### Slider

- **Spur um den Thumb-Radius eingerückt** (9 px wie Prototyp/JUCE-Layout) –
  im Film-Theme **kein** FullWidthTrack. Dadurch ist der Thumb (4 × 16 px)
  auch an den Enden voll sichtbar. Track 3 px (30 % Schwarz), Füllung = Ink.

### Dropdowns & Titelzeilen-Logik

- Titel-Dropdown (links) und hervorgehobener Titelwert (rechts, z. B.
  OSC-Modell) in gleicher 16-px-SemiBold-Geometrie, Unterstrich 1,6 px in
  exakter Textbreite.
- **≤ 3 Einträge: Klick auf den Text zykliert/toggelt** (keine Liste);
  **ab 4 Einträgen öffnet sich die Liste**. Hover-Dreiecke (16-px-Zellen,
  Glyphe ~6 × 8 px) erscheinen 8 px links/rechts vom Text und schalten
  direkt, ohne den Text zu verschieben.
- Normale Wert-Dropdowns in Sektionen: 14 px Regular, 1-px-Unterstrich bei
  `centreY + 8,5`, exakte Textbreite, kein Chevron/Kasten.

### Panels, Displays, Buttons

- Hero = OSC/FILTER/Envelopes/VOICES in `#AC2F25`, Side = Rest in `#74777C`;
  Wells `#95251D`/`#5E6166`. Keine Rahmen um Sektionen, keine Rundung,
  keine Schatten.
- Displays (Filter/Envelope) mit 1-px-Rahmen 28 % Ink; **SCOPE ohne Linie**
  (nur Well-Kante + horizontale Mittellinie).
- Gerahmte Segmente/Chips: im Film-Theme **ein einheitlicher 1-px-Rahmen**
  (42 % Ink) um die ganze Gruppe, Trennlinien zwischen den Zellen ebenfalls
  1 px in derselben Farbe (keine Doppel-Linien durch Einzelrahmen),
  aktiv 20 % Weiß-Füllung, Hover 8 %, Press 16 %. Titelleisten-Controls
  rahmenlos (nur Füll-Highlights), Stage-Buttons aktiv `#5C5F64`.
- Scope-Segment `PRE|POST|LFO` 116 × 20 wie alle Segmente (Ausnahmehöhe
  wie Prototyp 22 px skaliert).

### Implementierungsregeln (Theme-Umschaltung!)

- Jede Film-Anpassung an einem geteilten Widget muss sich beim
  Zurückschalten exakt restaurieren (Sichtbarkeit, Text, Font, Bounds):
  `--check-film-theme` muss pixelgleich bleiben (Mid-Dark und Film).
- Film-Fonts kommen aus den Backup-Mechanismen von `applyFilmFonts`
  (Labels mit Höhe 0 werden wie 14-px-Labels behandelt); direkte
  `setFont`-Aufrufe im Film-Layout sind nur sicher, wenn das Backup
  vorher den Originalfont gesichert hat.
- Snapshots pinnen den Intro-Fortschritt auf 1,0 (`setThemeForSnapshot`),
  damit sie zeitunabhängig sind.

Bewusst noch offen für den sektionsweisen Durchgang:

- **Raster/Gesamtlayout:** Film nutzt die 1388 × 792-Leinwand mit den
  Prototyp-Maßen (Margin 24, Spalten 260, Gap 10, Panel-Top 76, Bottom 724).
  Offen bleiben die inneren Layouts der Spalten 2–5 (FILTER, Envelopes,
  FILTER MODS, LFO, MOD MATRIX, VOICES-Innenlayout, AMP) – sie laufen noch
  mit ihren V05-JSON-Höhen in den breiteren Spalten.
- **Innere Sektionslayouts (Spalte 1 fertig):** OSC wie Prototyp – Panel-Padding
  16 px auf allen Seiten, Beschreibung ohne Herkunftssuffix
  („- MI“ nur noch in der Modellliste), Makrozeilen nur mit Beschreibungslabel
  in Großbuchstaben (NOTCH WIDTH statt TIMBRE/Notch width), NOISE LEVEL und
  NOISE FILTER als zwei halbbreite Slider, Hairline-Trenner, TUNING mit vier
  Knobs (COARSE/FINE/BEND mit Center-Wert, TRIM als vierter Rotary-Knob statt
  Trim-Slider im Noise-Bereich). Slider-Spuren sind um den Thumb-Radius
  eingerückt, Labels bündig mit der Content-Kante (`x - 5` gegen den
  JUCE-Label-Inset). Sektionenhöhe OSC 448 / SCOPE 190. SCOPE: Titel links,
  `PRE|POST|LFO`-Segment rechts (132 × 22), Display-Well randbündig in voller
  Inhaltsbreite darunter, ohne Rahmenlinie.
- **Reglergrößen:** Standard 42 px, LFO/AMP-Volume 48 px, AMP klein 36 px (aktuell
  erbt der Film-Look die V05-Größen aus den Sektions-JSONs).
- **Typografie in Sektionen:** Labels/Captions 14 px Medium, Werte 15,5 px Chakra,
  Center-Readouts 16 / 12,5 px; dafür müssen die Zeilenhöhen mitwachsen.
- **Overlays:** Master FX (1084 × 682, rotes Kopfband, graue Sektionen) und
  GUI OPTIONS (760 × 600, komplett `sidePanel`) sind noch das V05-Overlay mit
  Film-Farben; Layout/Inhalte folgen im Overlay-Durchgang.
- **Dropdown-Halo:** Der Postprocess-Halo um offene Listen bleibt zusätzlich
  aktiv; die offenen Listen sind randlos und zeichnen seit 27.12.2026
  zusätzlich einen dezenten warm-weißen Glow direkt um jede Box
  (`film::dropdown::glow`).

## Build

```powershell
cmake -S . -B build -DKLANG_FILM_THEME=ON -DKLANG_FILM_TEST=ON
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
| Film-Postprocess (GPU, im CRT-GL-Hook) | `shared/film/MonitorEffectGL.h` |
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

- Optional: Fine-Tuning der Referenz-Anordnung (das aktuelle Raster bleibt
  funktional erhalten) und der späteren Werte-Editierbarkeit.
- Phase B/C der Designsprache: physische Trennung der Shared-Libraries und
  weitere Token-/Builder-Konsolidierung (siehe `docs/roadmap.md`).
