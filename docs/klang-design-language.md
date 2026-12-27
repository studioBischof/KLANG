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
Sondermaße ohne Token in `shared/KlangTheme.h`.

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
| Sektion 4 unten | **Mod Matrix** | `MOD MATRIX 1/2`, Spalten `SOURCE` / `DEST` / `AMOUNT` | `modMatrixSection` |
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
- Die Alt-Themes sind damit **nicht global toter Code**, sondern werden für
  SCHLAG gebraucht. Die Trennung erfolgt so, dass KLANG buildseitig
  Film-only ist und das Shared-UI-Kit die Legacy-Theme-Pfade für SCHLAG
  weiterhin bereitstellt (oder in ein eigenes Legacy-Modul ausgelagert wird);
  gemeinsame Widgets bleiben teilbar, ohne dass KLANG wieder Theme-Auswahl
  oder Alt-Skins mitbringt.

Migrationsreihenfolge für KLANG (jede Phase separat bauen, snapshotten und
testen; Preset-/Sound-Verhalten und Host-Kompatibilität bleiben unangetastet):

1. **Phase A — Film als Standard & einzige UI in KLANG:** Film im
   KLANG-Build zum Default machen; Theme-Auswahl und Titel-Klick-Zyklus aus
   `GUI OPTIONS`/Titelbar entfernen; `gui-state`-Migration (alte
   Theme-/Style-Keys → Film, Style-Keys beim Laden/Speichern strippen);
   Settings auf die theme-neutralen Optionen (Value Labels, Animations, User
   Folder, Credits) reduzieren; `KLANG-Film`-Test-Target in die normale
   KLANG-Identität überführen.
2. **Phase B — KLANG-only Altlasten entfernen:** Video-Theme,
   Theme-XML-/Paletten-Infrastruktur in KLANG, `KLANG_THEME_CUSTOMIZATION`
   und alte KLANG-Theme-Paint-Zweige entfernen; währenddessen prüfen, welche
   Legacy-Pfade im Shared-Kit für SCHLAG erhalten bleiben müssen.
3. **Phase C — Shared-UI-Kit & SCHLAG koordiniert:** Legacy-Themes für
   SCHLAG als eigene, gepflegte Theme-Familie sichern (API-Version/Modul-
   Grenze), KLANG-Film-Pfad davon entkoppeln; CMake-Optionen, Doku und
   Screenshots für beide Produkte getrennt führen.
