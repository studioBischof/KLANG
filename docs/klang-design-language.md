# KLANG Design Language & Begriffsübersicht

Stand: 27.12.2026. Dieses Dokument ist die gemeinsame Sprache für UI-Reviews,
Design-Anmerkungen und neue Module. Die verbindlichen Pixel-/Farb-/Typo-Regeln
des Film-Designs stehen weiterhin in [`film-design-system.md`](film-design-system.md);
hier stehen Prinzip, Vokabular, Benennung und die Regeln, mit denen neue
Sektionen und Controls konsistent eingeordnet werden.

## 1. Leitprinzipien

KLANG Film ist ein flaches, Film-technisches 2D-Interface: dunkle Leinwand,
rote Hero-Panels (Oszillator, Filter, Envelopes, Voices, Master-FX-Kopf),
graue Utility-Panels (Scope, Filter Mods, LFO, Mod Matrix, Amp), weiße Ink,
harte 0-px-Ecken, keine dekorativen Schatten/Verläufe.

Als Inspiration für **Layout und Informationshierarchie** dient Microsoft
Fluent 2 ([Layout](https://fluent2.microsoft.design/layout), insbesondere
*Spacing, Proximity und Grid*), wo es zum Film-Look passt:

- **Proximity vor Dekoration:** Zusammengehörige Elemente stehen enger
  beieinander als Elemente verschiedener Gruppen. Abstand erzeugt Gruppen,
  nicht zusätzliche Rahmen.
- **Spacing-Rampe:** Abstände kommen aus einer kleinen Skala statt aus
  frei erfundenen Werten: **4 / 8 / 12 / 16 / 20 / 24 / 32 px** (im Film-Raster
  sind 16 px Panel-Padding, 12 px Karten-/Blockabstand, 8 px enger
  Kontrollabstand und 4 px Mikroabstand die Standards; 10 px Column-Gap ist
  die feste Raster-Ausnahme).
- **Klare Hierarchie:** Eine Sektion hat genau einen Titel (16 px SemiBold),
  darunter maximal eine primäre Kontrollfläche; sekundäre Werte/Captions sind
  14 px Medium/Regular. Werte erscheinen nur über/direkt bei ihrem Control,
  nie als freischwebende Zahlen.
- **Ein Grid, feste Kanten:** Alles richtet sich an denselben Content-Kanten
  aus (Panel-Padding 16 px). Neue Elemente werden an Grid-Spalten und
  Content-Kanten gesetzt, nicht optisch „irgendwie mittig“.
- **Elevation nur über Ebenen:** Keine Schatten. Tiefe entsteht ausschließlich
  durch Flächenfarben (Canvas → Panel → Well) und Scrim bei Overlays.
- **Konsistenz schlägt Einzelfall:** Ein neues Modul übernimmt die bestehenden
  Control-Größen, Label-Stile, Hover-Regeln und Dropdown-Mechanik. Abweichungen
  brauchen einen dokumentierten Grund.

Bewusste Abweichungen von Fluent 2: Film behält **0-px-Radien** (statt 4–12 px),
**keine Elevation-Shadows** und eine **eigene Farbwelt** (Crimson/Grau statt
Fluent-Akzentblau). Fluent liefert die Layout-Disziplin, nicht den Skin.

## 2. Anatomie einer Sektion (Modul)

Jede Sektion lebt in einer der 5 Spalten der 1388 × 748-Leinwand (260 px
breit, 10 px Gap, 24 px Außenmargin). Aufbau von oben nach unten:

1. **Sektionsrahmen** (`MacroSixSectionFrame`): flache Fläche `heroPanel`
   (rot) oder `sidePanel` (grau), kein Rahmen.
2. **Header** (20 px hoch, y = Panel-Top + 16): statischer Titel **oder**
   Titel-Dropdown/Titelwert, rechts optional ein Titel-Accessoire (z. B.
   Page-Umschalter). Statische Titel sind nicht unterstrichen.
3. **Content** (ab y = Panel-Top + 44; Graphen ab +50): Kontrollblöcke,
   getrennt durch die in der Sektion üblichen Abstände (Standard 12 px,
   enge Reihen 6–8 px, Mikro 4 px). Die letzte Zeile endet 16 px über dem
   Panelboden.
4. **Interaktionsebene:** Hover-Wash (8 % Weiß), gedrückt 16 %, fokussierte
   Dropdown-Zeile 14 %; keine dauerhaften Tooltip-Texte in der Fläche.

Für **neue Module** gilt: zuerst Sektion und Spaltenplatz klären, dann
Content-Raster (Knob-Reihe, Slider-Zeile, Graph, Dropdown-Zeile) wählen, dann
Labels/Captions und schließlich Hover-/Tastaturverhalten ergänzen. Keine
Sondermaße ohne Token in `shared/core/KlangTheme.h`.

## 3. Vokabular der Oberfläche (Deutsch / UI / Code)

| Bereich | Bezeichnung in Anmerkungen | UI-Label / sichtbarer Text | Code-/Ort |
|---|---|---|---|
| Gesamtes Plugin-Fenster | Editor / Leinwand / Canvas | – | `MacroSixEditor`, `content` |
| Obere Leiste | **Titelbar / Titelleiste** | `KLANG`, Untertitel, Presetname, `SAVE`, `SAVE AS`, `FX:`, `ER`, `COMP`, `TAPE`, `MASTER VOLUME` | `resized()` in `PluginEditor.cpp` |
| Logo-Bereich | Wortmarke / Brand | `KLANG` + Wellen + Untertitel | `titleLabel`, `subtitleLabel` |
| Preset-Steuerung | Preset-Navigation / Preset-Titel / Preset-Aktionen | Prev/Next-Pfeile, Presetname, `SAVE`, `SAVE AS` | `presetBox`, `prevPresetButton`, `nextPresetButton`, `presetSaveButton`, `presetSaveAsButton` |
| Master-FX-Kette in der Titelbar | **FX-Chain / Master-FX-Chain** | `FX:` + `ER` (mit Mix-Knob) `COMP` `TAPE` | `masterFxSwitch`, `erMixKnob`, `erButton`, `compButton`, `tapeButton` |
| Master-Lautstärke | Master-Volume | `MASTER VOLUME` | `masterVolume` |
| Pegelanzeige | Meter / Pegelanzeige | – | `levelMeter` |
| Einstellungen | GUI-Options-Overlay (Settings) | `GUI OPTIONS` | `settingsOverlay` |
| Overlay der FX-Kette | **Master-FX-Overlay** | `MASTER FX CHAIN` | `MasterFxOverlay` |
| Sektion 1 oben | **OSC / Macro OSC** (je nach Familie `BRAIDS OSC` / `PLAITS OSC`) | Sektionstitel, Modellname, Makro-Regler | `macroOscSection`, `modelChoice`, `macroKnob` |
| Sektion 1 unten | **Scope** | `SCOPE` / `PRE` `POST` `LFO` | `scopeSection`, `ScopeComponent` |
| Sektion 2 oben | **Filter** | Filtertyp-Titel, `CUTOFF`, `RESONANCE`, `DRIVE`, Filter-Response | `filterSection`, `filterResponseGraph` |
| Sektion 2 unten | **Filter Mods** | `FILTER MODS`, `POLY` (`PARAPHONIC`), `EG AMOUNT`, `LFO1 AMOUNT`, `VELOCITY AMOUNT`, `KEYTRACK` | `filterModsSection` |
| Sektion 3 oben | **Filter Envelope** (Umschalter auf **Aux Envelope**) | `FILTER ENVELOPE` / `AUX ENVELOPE`, `A`/`D`/`S`/`R` | `filterEnvSection`, `auxEnvSection` |
| Sektion 3 unten | **LFO** (LFO 1/2/3) | `LFO 1`, `LFO 2`, `LFO 3`, Shape-Titelwert (Label `Shape` ausgeblendet), `MONO`/`SYNC`/`FREE`, `RATE`, `DELAY`, `IN`, `OUT` | `lfoSection`, `lfo2Section`, `lfo3Section` |
| Sektion 4 oben | **Amp Envelope** (mit **Sequencer**-Umschalter) | `AMP ENVELOPE` / `SEQUENCER` | `ampEnvSection`, `seq`-Controls |
| Sektion 4 unten | **Mod Matrix** / **Input Curves** | Titel-Dropdown `MOD MATRIX` (`MOD MATRIX 1` / `MOD MATRIX 2` bei >1 Seite) → `INPUT CURVES`; Spalten `SOURCE` / `DEST` / `AMOUNT` bzw. Quellen-Dropdown, Kurvengrafik mit 2D-Griff, `LINEAR`/`CURVE`/`S-CURVE`, `CURVE`-/`STRETCH`-Wert | `modMatrixSection` |
| Sektion 5 oben | **Voices** | `VOICES`, `UNISON`, `DETUNE`, `PAN SPREAD`, `VOICE PHASE`, `STEAL MODE`, `GLIDE`, `GLIDE TIME`, `HOLD` (`LATCH`/`KILL`) | `voicesSection` |
| Sektion 5 unten | **Amp** | `VEL > AMP`, `LFO1 > AMP`, `AMP VOLUME` | `ampSection` |
| Master-Effekt-Kette | **Master-FX** | `ER`, `COMP`, `TAPE`, `WOW`, `FLUTTER` | `MasterFxOverlay` |
| Preset-Auswahl | Preset-Browser / Preset-Liste | `PRESETS`, Ordner, Namen | `presetBrowser` |
| Wert-Auswahl | **Dropdown-Liste** (offene Liste) vs. **Dropdown-Feld** (geschlossen) | – | `PresetComboBox`, `MacroSixChoice`, `ScopeChoice`, `FilterSubtypeChoice` |
| Overlay-Hinweis | **Tooltip-Karte / Beschreibungs-Karte** | – | `ExplanationTip`, `BrowserPopup` |
| Tutorial-Fenster | Tutorial-Overlay / Dock | – | `TutorialOverlay` |
| Dialog zum Speichern | Preset-Save-Dialog | – | `presetDialog` |
| Dialog für Ordner | Preset-Kontextmenü / Move-to-Folder | – | `showPresetContextMenu` |
| Theme | **Film-Theme** (Standardziel) | – | `klangtheme::film`, `KLANG_FILM_THEME` |

### Control-Begriffe

| Begriff | Bedeutung | Code-Basis |
|---|---|---|
| **Control** | Oberbegriff für jedes bedienbare Element | `juce::Component` / Builder-Node |
| **Rotary / Knob** | Drehregler (36/42/48 px, 270°-Sweep) | `MacroSixKnob` (Rotary) |
| **Slider** | Horizontaler oder vertikaler Schieberegler | `MacroSixKnob` (Horizontal/Vertical), `MacroSixSlider` |
| **Toggle / Segment** | Umschalter aus 2–4 Zellen | `MacroSixToggle` |
| **Button / Chip** | Gerahmter Einzelbutton | gerahmte Film-Buttons (`buttonHeight = 26`) |
| **Dropdown / Combo** | Wertfeld mit Menü (Titel-Dropdown, Wert-Dropdown) | `PresetComboBox`, `MacroSixChoice` |
| **Label / Caption** | Beschriftung, immer 14 px Medium/Regular | `MacroSixKnob`-Caption, `resized()`-Labels |
| **Readout** | Wertanzeige in der Kreismitte (Chakra Petch) | `centreValueLabel` |
| **Wert-Flash** | Temporäre Wertanzeige beim Regeln | `updateLabelText()` / `onDragText` |
| **Hairline** | 1-px-Trennlinie (20 % Weiß) | `filmPanelDecoration`, `FilmHairline` |
| **Well** | Dunklere Display-/Spur-Fläche innerhalb Panels | `heroWell`, `sideWell` |
| **Feld / Frame** | Panel- bzw. Overlay-Rahmen (nur wenn nötig) | `PolyOverlayPanel`, `MacroSixSectionFrame` |

## 4. Regeln für Design-Anmerkungen (gemeinsame Sprache)

Beispiele für eindeutige Formulierungen:

- „Titelbar: Preset-Titel 6 px zu nah an den Prev/Next-Buttons; `SAVE`-Glyphe
  links bündig mit Spalte 3.“
- „Filter-Mods-Toggle: Zellen nicht 50/50 geteilt; Mittellinie nach rechts.“
- „Mod-Matrix-Slot (DEST): Label wird gestaucht; Kürzel `P_Decay` soll auch im
  Menü erscheinen, Vollname als Tooltip-Karte.“
- „Master-FX-Overlay: Kartenabstände 12 px, Titel `MASTER FX CHAIN` auf
  Panel-Padding 28 px, Close rechts bündig zur Kartenkante.“
- „Scope: Änderung am OSC-Regler erscheint ~170 ms später; Trigger-Fenster
  auf den neuesten Trigger umstellen.“

Vermeiden: „das Feld da oben“, „der Button links“, „der Regler“ ohne Bereich,
ohne Control-Typ und ohne Zustand (z. B. geschlossen/offen, aktiv/inaktiv).

**Kurzformel für neue Anmerkungen:** `Bereich → Control/Zustand → beobachtetes
Problem → gewünschte Wirkung/Referenz` (z. B. „Filter Mods → POLY|PARAPHONIC,
inaktiv → Zellen linkslastig → 50/50 zentrieren“).

## 5. Theme-Identität & Konsolidierung (Zielbild)

**Verbindliche Designentscheidung (27.12.2026):**

- **KLANG** bekommt ausschließlich das **Film-Theme** als visuelle Identität.
  Film ist das Haupttheme der KLANG-Entwicklung; die alten Themes
  (Dark/V05, Mid-Dark, Paper, Video) werden in KLANG nicht mehr angeboten.
- **SCHLAG** entwickelt sich komplett mit den **alten Themes** weiter; sie
  sind SCHLAGs visuelle Identität und bleiben dort als aktive Theme-Familie
  erhalten.
- **Getrennte Shared Libraries:** Das Ziel sind **zwei wiederverwendbare
  Theme-/UI-Bibliotheken**:
  1. **Legacy-Theme-Library** (bisheriges Shared-UI-Kit mit Dark/V05,
     Mid-Dark, Paper …) für **SCHLAG** und weitere Produkte mit alter
     Designsprache.
  2. **Film-Theme-Library** (neue Designsprache, Film-Tokens, Widgets,
     Postprocess, Theme-Defaults) für **KLANG** und künftige Film-Projekte.
  Beide Libraries dürfen gemeinsame Basiskomponenten teilen, aber die
  Theme-Pfade werden nicht mehr über einen gemeinsamen Default vermischt:
  KLANG kompiliert Film-only, SCHLAG Legacy-only. Die Produkt-Flags werden
  explizit in den jeweiligen Root-CMakeLists gesetzt; neutrale Defaults im
  Shared-Kit verhindern, dass ein Produkt versehentlich das Theme des anderen
  erbt.

Migrationsreihenfolge (jede Phase separat bauen, snapshotten und testen;
Preset-/Sound-Verhalten und Host-Kompatibilität bleiben unangetastet):

1. **Phase 0 — Flag-/API-Grenze zuerst (umgesetzt):**
   `shared/CMakeLists.txt` hat neutrale Defaults (alle Theme-Optionen `OFF`),
   `KLANG_UI_API_VERSION` ist **2**. Das Shared-Kit bietet drei Targets:
   `klang_ui` (neutraler Kern: Includes/JUCE-Deps, keine Theme-Defaults),
   `schlag_ui` (V05/Dark/Mid-Dark/Cream, `KLANG_FILM_THEME=0`) und
   `klang_ui_film` (Film, `KLANG_FILM_THEME=1`). SCHLAG setzt explizit
   Legacy-Flags, verlangt API 2 und linkt `schlag_ui`; KLANG linkt im
   Film-Build `klang_ui_film`, der normale KLANG-Build bis Phase A
   übergangsweise `schlag_ui`; `KLANG_FILM` immer `klang_ui_film`.
   SCHLAG-Pin/Submodul absichern. Ohne diesen Schritt bricht SCHLAG still,
   sobald KLANG den Default umstellt.
2. **Phase A — Film als Standard & einzige UI in KLANG:** Film im
   KLANG-Build zum Default machen; Theme-Auswahl und Titel-Klick-Zyklus aus
   `GUI OPTIONS`/Titelbar entfernen; `gui-state`-Migration **v10** (alte
   Theme-/Style-/Monitor-Keys → Film, Style-Keys beim Laden/Speichern
   strippen, `gui-state-film.json` als Quelle akzeptieren); Settings auf die
   theme-neutralen Optionen (Value Labels, Animations, User Folder, Credits)
   reduzieren; `KLANG-Film`-Test-Target in die normale KLANG-Identität
   überführen.
3. **Phase B — KLANG-only Altlasten entfernen:** Video-Theme,
   Theme-XML-/Paletten-Infrastruktur in KLANG, `KLANG_THEME_CUSTOMIZATION`
   und alte KLANG-eigene Theme-Paint-Zweige entfernen. Legacy-Paint-Pfade in
   gemeinsamen Widgets bleiben zunächst unangetastet, weil SCHLAG sie nutzt.
4. **Phase C - Zwei Shared Libraries (umgesetzt):** Legacy-Themes in die
   Legacy-Bibliothek (`shared/legacy`) überführen, Film-Themes/Tokens/
   Postprocess in die neue Film-Bibliothek (`shared/film`); gemeinsame
   Basiskomponenten sauber im neutralen Kern (`shared/core`) teilen; CMake-
   Optionen, Doku und Screenshots für beide Produkte getrennt führen.

## 6. Verbindliche Bezeichner — Referenz Film-Theme

Diese Liste ist die gemeinsame Sprache für Anmerkungen zum Film-Theme
(einbezogen: Architektur-Review 27.12.2026).

### 6.1 Bereiche & Bausteine

| Referenzbegriff | Bedeutung / UI-Label | Code / Ort |
|---|---|---|
| **Editor / Leinwand** | gesamtes Plugin-Fenster, Film-Canvas 1388 × 748 | `MacroSixEditor`, `content` |
| **Titelbar / Titelleiste** | obere rote Leiste: Brand, Preset-Navigation/-Titel, `SAVE`, `SAVE AS`, FX-Chain, `MASTER VOLUME`, Meter, GUI-Options-Button | `resized()` in `src/PluginEditor.cpp` |
| **Wortmarke** | `KLANG` + Wellen + Untertitel | `titleLabel`, `subtitleLabel` |
| **Preset-Feld / Preset-Titel** | geschlossenes Preset-Dropdown | `presetBox` |
| **Preset-Aktionen** | `SAVE`, `SAVE AS` | `presetSaveButton`, `presetSaveAsButton` |
| **Preset-Browser / Preset-Liste** | offene Preset-Auswahl | `presetBrowser` (`BrowserPopup`) |
| **FX-Chain / Master-FX-Chain** | `FX:` + `ER` (mit Mix-Knob) · `COMP` · `TAPE` in der Titelbar | `masterFxSwitch`, `erMixKnob`, `erButton`, `compButton`, `tapeButton` |
| **Master-FX-Overlay** | großes Overlay `MASTER FX CHAIN` mit ER/COMP/TAPE | `MasterFxOverlay` |
| **FX-Stufen** | `ER` (Early Reflections inkl. `IR:`), `COMP` (Compressor), `TAPE` (mit `WOW`/`FLUTTER`) | `MasterFxChain`, `MasterFxOverlay` |
| **Master-Volume** | `MASTER VOLUME` in Titelbar | `masterVolume` |
| **Pegelanzeige (Meter)** | Pegelbalken rechts in der Titelbar | `levelMeter` |
| **GUI-Options-Overlay** | Einstellungen; UI-Titel `GUI OPTIONS` (nicht „Settings“) | `settingsOverlay` (`GuiSettingsOverlay`) |
| **OSC-Sektion** | Macro OSC; Titel familienabhängig `BRAIDS OSC` / `PLAITS OSC`; enthält Modell, Makros, Noise/Aux/Trim, Tuning | `macroOscSection` |
| **Scope** | Sektion `SCOPE` mit `PRE` / `POST` / `LFO` | `scopeSection`, `ScopeComponent` |
| **Filter** | Sektion `FILTER` mit Typ-Titel, Cutoff, Resonance, Drive, Response-Graph, Subtyp-Zeile | `filterSection` |
| **Filter Mods** | Sektion `FILTER MODS`: `POLY`/`PARAPHONIC`, `EG AMOUNT`, `LFO1 AMOUNT`, `VELOCITY AMOUNT`, `KEYTRACK` | `filterModsSection` |
| **Filter Envelope / Aux Envelope** | Spalte-3-oben-Sektion, Umschalter `FILTER ENVELOPE` ↔ `AUX ENVELOPE` | `filterEnvSection`, `auxEnvSection` |
| **LFO-Sektion (LFO 1/2/3)** | Spalte-3-unten; Titel-Dropdown `LFO 1/2/3`, Shape-Titelwert, `MONO`/`SYNC`/`FREE`, `RATE`, `DELAY`, `IN`, `OUT` | `lfoSection`, `lfo2Section`, `lfo3Section` |
| **Amp Envelope / Sequencer** | Spalte-4-oben-Sektion, Umschalter `AMP ENVELOPE` ↔ `SEQUENCER` | `ampEnvSection` |
| **Mod Matrix / Input Curves** | Spalte-4-unten-Sektion mit Titel-Dropdown `MOD MATRIX` (`MOD MATRIX 1` / `MOD MATRIX 2` bei >1 Seite) → `INPUT CURVES`; Spalten `SOURCE` / `DEST` / `AMOUNT` bzw. Input-Curve-Seite (Quellen-Dropdown, Grafik mit Live-MIDI-Marker und 2D-Griff, `LINEAR`/`CURVE`/`S-CURVE`, `CURVE`-/`STRETCH`-Wert) | `modMatrixSection` |
| **Voices** | Spalte-5-oben-Sektion `VOICES`: `VOICES`, `UNISON`, `DETUNE`, `PAN SPREAD`, `VOICE PHASE`, `STEAL MODE`, `GLIDE`, `GLIDE TIME`, `HOLD` (`LATCH`/`KILL`) | `voicesSection` |
| **Amp** | Spalte-5-unten-Sektion `AMP`: `VEL > AMP`, `LFO1 > AMP`, `AMP VOLUME` | `ampSection` |
| **Tutorial-Overlay / Dock** | Tutorial-Fenster bzw. angedockter rechter Bereich | `TutorialOverlay` |
| **Preset-Dialog** | Speichern/Überschreiben-Dialog | `PresetDialog` |
| **Kontextmenü** | Rechtsklick-Menü (z. B. Preset verschieben) | `showPresetContextMenu` |
| **Dropdown-Liste** | offenes `BrowserPopup` (Preset, Filter, Modell, IR, Mod-Matrix, Choice) | `BrowserPopup` |
| **Tooltip-Karte** | Beschreibungs-/Volltext-Karte an einem Eintrag | `ExplanationTip` |
| **Hairline** | 1-px-Trennlinie (20 % Weiß) | `FilmHairline`, Panel-Paint |
| **Well** | vertiefte Display-Fläche (`heroWell`, `sideWell`) | `klangtheme::film::colour::heroWell/sideWell` |
| **Panel / Hero-Panel / Side-Panel** | flache Sektionsfläche (rot = Hero, grau = Side) | `MacroSixSectionFrame` |

### 6.2 Control-Begriffe

| Begriff | Bedeutung |
|---|---|
| **Control / Widget / Node** | bedienbares Element / wiederverwendbare UI-Klasse / Layout-Knoten (`UiNodeSpec`) |
| **Rotary / Knob** | Drehregler (36 / 42 / 48 px) |
| **Slider** | horizontaler/vertikaler Schieberegler |
| **Toggle / Segment** | Umschalter aus 2–4 Zellen (`MacroSixToggle`) |
| **Button / Chip** | gerahmter Einzelbutton (26 px, Titelleiste 28 px, Scope-Segment 22 px) |
| **Titel-Dropdown / Titelwert** | unterstrichenes Dropdown in einer Sektionskopfzeile |
| **Wert-Dropdown** | flaches unterstrichenes Dropdown eines Werts (z. B. Env Mode) |
| **Dropdown-Feld** | geschlossener Zustand eines Dropdowns |
| **Label / Caption** | 14-px-Medium/Regular-Beschriftung |
| **Readout** | Wert in der Kreismitte (`centreValueLabel`) |
| **Wert-Flash** | temporäre Wertanzeige beim Regeln/Shift/Rechtsklick-Drag |
| **Hover-Wash** | 8-%-Weiß-Füllung (Film), Pressed 16 %, Selected 20 % |
| **Focus-Visible** | Tastatur-Fokusring (2 px, 82 % Weiss; nur bei Tab-Fokus, nicht bei Maus-Hover, Esc/Klick loescht ihn) |

### 6.3 Unschärfen / kollidierende Begriffe (verbindlich auflösen)

| Nicht verwenden | Stattdessen sagen | Grund |
|---|---|---|
| „Settings“ für UI-Titel | **GUI-Options-Overlay** (`GUI OPTIONS`) | UI-Label heißt `GUI OPTIONS` |
| „Amp“ für die Hüllkurve | **Amp Envelope** | `AMP` ist die Velocity-/Volume-Sektion |
| „Volume“ allein | **Amp-Volume** vs. **Master-Volume** | zwei verschiedene Parameter |
| „COMP“ für Compensated | **Compressor (`COMP`)** vs. **Compensated (`COMP.`)** | `COMP` = FX-Stage, `COMP.` = Filter-Compensation |
| „AUX“ ohne Zusatz | **Aux Envelope** vs. **Aux-Oszillator (`AUX OSC`)** | zwei verschiedene Einheiten |
| „Drive“/„Saturation“ ohne Bereich | **Filter Drive**, **Tape Drive**, **Tape Saturation** | mehrfach belegt |
| „Poly“/„Mono“ ohne Bereich | **Filter `POLY`/`PARAPHONIC`** vs. **LFO `MONO` (global)** | verschiedene Bedeutungen |
| „Filter Mod“ für Hüllkurve | **Filter Envelope** (Hüllkurve) vs. **Filter Mods** (Sektion) | verschiedene Bereiche |
| „WAVE“ für LFO | **LFO Shape** | Code/Default heißt `Shape`; Label im Film ausgeblendet |
| „Popup“ pauschal | **Overlay**, **Dropdown-Liste**, **Tooltip-Karte**, **Dialog** oder **Kontextmenü** | vier verschiedene Ebenen |
| `MacroSix*` als Modulname | historischer Shared-Widget-Präfix, kein Bezug auf Macro OSC | Legacy-Name |

Weitere verbindliche Begriffe aus dem Architektur-Review: **Stimme (Voice)**
= einzelne Stimme im Processor; **Unison-Stimme** = gestapelte Stimme einer
Note; **maximale Stimmenzahl (`VOICES`)** = Parameter `voiceCount`;
**Engine** = `BraidsEngine`/`PlaitsEngine`; **Film** = das neue Theme;
**Film-only** = KLANG-Build ohne alte Theme-Auswahl; **Legacy-Theme-Library**
= alte Themes für SCHLAG; **Film-Theme-Library** = neue gemeinsame
Film-Bibliothek.

**Formel für Anmerkungen:** `Bereich → Control/Zustand → beobachtetes Problem
→ gewünschte Wirkung/Referenz` (z. B. „Filter Mods → POLY|PARAPHONIC, inaktiv
→ Zellen linkslastig → 50/50 teilen“).
