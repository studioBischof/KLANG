> **Historisch / Legacy (Stand 25.12.2026):** Dieses Dokument beschreibt die
> alte V05-/Dark-/Mid-Dark-/Cream-Designsprache. Es ist in KLANG (Film-only
> seit 1.7.0) **nicht mehr aktiv** und wird nicht mehr gepflegt; aktuell ist
> [`docs/film-design-system.md`](../film-design-system.md). Aufbewahrt als
> Referenz fuer die Legacy-Theme-Library (`shared/legacy`) und SCHLAG.

# KLANG Design System — Document of Truth

**Status:** verbindlich ab 13.12.2026
**Stand:** Nachführung 25.12.2026 - **Kontrast-Feinkorrektur** über Dark, Mid-Dark und Cream (Hauptsektions-Kontrast, Knob-Flächen, Scope-Raster sowie Cream-Sekundärtext/Inaktiv-Buttons, s. §8.2/§16.3). Das **Mid-Dark-Theme** (mittlerer dunkler Slate zwischen Dark und Cream) ist der **Standard**, daneben stehen **Dark** "Matte Hardware / Sony Esprit" und **Cream** als V05-Farbschemata; der Header trägt statt des roten Vollpunkts das **Sinuswellen-Logo** (`design/logo/`, s. §16.2); Theme-Paletten sind zusätzlich live über `Documents/KLANG/ui/theme-palettes.json` pflegbar (s. §16). Die internen Design-Tokens tragen weiterhin den Namen V05. Terminal, Atari und Inverse existieren nicht mehr; nur der optionale interne Video-Hintergrund nutzt noch den Legacy-Look (§17). Vorherige Nachführung: 21.12.2026 (Mid-Dark-Standard, s. §16), 20.12.2026 (Cream-Umbenennung, Stereo-Compressor, Tape-Auto-Gain/Overlay, s. §16), 19.12.2026 (Design-System-Konsolidierung), 16.12.2026 (Token-/Theme-Hygiene, s. §12).
**Geltungsbereich:** KLANG-Haupteditor, gemeinsame UI-Widgets, Overlays
**Code-Wahrheit:** Zahlen und Tokens in `KLANG/shared/core/DesignTokens.h` und `shared/core/KlangTheme.h` (V05-Slots, Geometrie, Typografie); V05-Laufzeitpalette und LookAndFeel in `shared/legacy/KlangLookAndFeel.h` (V05-Familienpaletten in `shared/legacy/KlangThemeFamily.h`); Theme-Slots/Legacy-Rollen und `polytheme` in `shared/core/UiTheme.h`; Laufzeit-Weiche in `shared/core/PluginLookAndFeel.h`; Browser/Flyout in `shared/core/ui/BrowserPopup.h`. Die `shared/`-Header werden als CMake-Targets `klang_ui` (neutraler Kern), `klang_ui_legacy` (alte Themes, SCHLAG) und `klang_ui_film` (Film, KLANG) gebaut (API 2) und von KLANG, SCHLAG (`../KLANG/shared`) und kommenden VSTs konsumiert; Logos und pluginspezifische Seiten bleiben in den jeweiligen Plugins. Design-Vorlagen: `design/DESIGN_TOKENS_V05.md` (Richtwerte) und `design/DESIGN_COLOURS_CREAM.md` (Cream-Farben); `preview/KlangThemePreview.cpp` bleibt die Design-Vorschau, ist aber nicht die Laufzeit-Referenz.
**Layout-Briefing:** `DESIGN-SPACING-BRIEFING.md` (extern, liegt im Schwester-Repo `polyMutable`)

Dieses Dokument beschreibt die **Regeln**, nach denen KLANG aussieht und sich
anfühlt. Es ist die Referenz, um einen Bug zu benennen: Ein Bug ist ein
**Regelverstoß**, kein Geschmacksurteil. Wer einen Verstoß meldet, nennt
Element, Kante, Richtung, Zielwert und Regel.

---

## 0. Wozu dieses Dokument

Bisher wurden Abstände, Höhen, Schriftgrößen und Farben an vielen Stellen
einzeln diskutiert. Dadurch entstanden Schleifen: dieselbe Beobachtung wurde
mit unterschiedlichen Wörtern beschrieben, und jede Korrektur verschob eine
andere Kante.

Dieses Dokument beantwortet drei Fragen:

1. **Welche Regel gilt?** (Prinzipien, Container, Bänder, Rollen)
2. **Wo steht der Wert?** (Tokens, Rollen, Code)
3. **Wie prüfe ich es?** (Messung, Dump, Snapshots)

### Eine Quelle der Wahrheit

| Ebene | Datei | Inhalt |
|---|---|---|
| Regeln | `docs/design-system.md` (dieses Dokument) | Prinzipien, Vokabular, Platzierung |
| Zahlen | `KLANG/shared/core/DesignTokens.h`, `KLANG/shared/core/KlangTheme.h` | Abstände, Höhen, Typografie; V05-Geometrie/Slots |
| Farben (V05) | `KLANG/shared/core/KlangTheme.h` (`base`, `color`), `KLANG/shared/legacy/KlangThemeFamily.h` (`paper`, `midDark`), `KLANG/shared/legacy/KlangLookAndFeel.h` (`Palette`, `activePalette()`) | V05-Farbslots + Laufzeitpalette |
| Farben (Legacy) | `KLANG/shared/core/UiTheme.h` (`polytheme::roles`, `paletteFor`, `themeStyleDefaults`) | optional Video (intern) |
| Inhalt | `ui/*.json` | Sektionen, Nodes, Reihenfolge (keine Rahmenhöhe) |
| Abnahme | `KLANG/tools/measure_spacing.py`, `KLANG/tools/spacing_model.py` (identische Kopien in `polyMutable/tools`, synchron halten), `KLANGRender --verify-layout`, `--theme-snapshot`, `--preset-snapshot`, `--dump-layout` | Ist/Soll |

Wenn zwei Quellen widersprechen, gewinnt in dieser Reihenfolge:
**Code → Modell/Messung → Dokument → Screenshot.**
Ein Screenshot ist nie eine Quelle, sondern ein Beweis.

---

## 1. Die sieben Prinzipien

| # | Prinzip | Regel in einem Satz |
|---|---|---|
| P1 | **Container statt Koordinaten** | Jedes Element liegt in einem Container; Positionen entstehen aus Padding, Gap und Reihenfolge. |
| P2 | **Tokens statt Zahlen** | Abstände, Höhen und Schriftgrößen kommen aus benannten Tokens; Rohwerte nur in der Token-Datei. |
| P3 | **Natürliche Größe + Flex** | Jedes Kind hat eine natürliche Größe; Rest wird nach einem ausdrücklichen Gewicht verteilt. |
| P4 | **Gemeinsame Bänder** | Jede Sektion hat Titelband, Inhaltsband und Fußband mit denselben Maßen. |
| P5 | **Größe ist eine Summe** | Eine Höhe ist die Summe ihrer Bänder und Zeilen, nie ein frei gewählter Wert. |
| P6 | **Ausnahmen sind benannt** | Sonderfälle stehen als Eigenschaft an der Sektion und sind dokumentiert. |
| P7 | **Sichtbare Kanten** | Abstände werden zwischen sichtbaren Kanten gemessen (Tinte, Linie, Track, Rahmen), nie zwischen unsichtbaren Component-Bounds. |

**Merksatz:** Nicht „dieser Pixel hier“, sondern „diese Kante nach dieser Regel“.

Die Prinzipien P1–P7 sind **übergreifend** und gelten auch für das Dark-Theme und Cream:
Container, Tokens, Summen und sichtbare Kanten bleiben die Grundlage. Die
visuelle Ausprägung (Flächen, Material, Farben) beschreibt für den aktuellen
Standard §16; der optionale Video-Hintergrund folgt weiter dem Legacy-Look (§17).

---

## 2. Der Container-Baum

(Abbildung `polyMutable/docs/assets/design/01-container-tree.png` — im KLANG-Repo nicht enthalten)

```text
Editor    Grid    5 Spalten · Rand 18 · Header 64 · Unterkante 678
  Spalte  Stack   Sektionen untereinander · Gap 16 · ein Flex-Besitzer
    Sektion Box   Titelband 32 · Inhalts-Stack · Fußband 14
      Zeile Grid  gleiche Spalten · Gap aus Tokens · feste Höhe
        Control   Knob · Choice · Toggle · Slider · Button
```

Es gibt unterhalb des Editors **keine absolute Positionierung**. Ein `y`-Wert
außerhalb des Spaltenplans ist ein Bug.

Die Container-, Band- und Spaltengeometrie ist **für V05 und die Legacy-Themes
gemeinsam** (`klangtheme::layout = designtokens` in `KlangTheme.h`). V05
ändert die visuelle Ausprägung (Karten, Material, Farben), nicht das
Spaltenraster.

### Die Regeln R1–R6

**R1 — Container.** Ein Element gehört genau einem Container. Ein Stack läuft
von oben nach unten, ein Grid von links nach rechts. Keine Mischform.

**R2 — Tokens.** Padding, Gap, Zeilenhöhe und Schriftgröße kommen aus
`designtokens`. Ein lokaler Zahlenwert ist nur als benannte Ausnahme erlaubt.

**R3 — Natürliche Größe + Flex.** Der Rest eines Containers wird nach Gewicht
verteilt:

```text
free  = inner - sum(natural) - gap × (n − 1)
share = free × weight / sum(weights)
```

Ohne Gewicht wird gleichmäßig verteilt. Standard ist `start`: Restluft bleibt
am Ende, nicht zwischen den Kindern. Negativer Rest schrumpft; elastische
Kinder haben eine Untergrenze.

**R4 — Bänder.** Jede Sektion hat dieselben drei Bänder (siehe §4). Deshalb
liegen die ersten Controls aller oben beginnenden Sektionen auf **y = 96**.

**R5 — Summe.** `natural = contentTop + Σ(gap + rowHeight) + contentBottom`.
Eine Sektion ist nie „zufällig“ 314 px hoch.

**R6 — Ausnahmen.** Es gibt genau fünf: Scope-Canvas, Macro-Body,
Envelope-Fill, Overlay-Raster, Sequencer-Panel. Neue Ausnahmen brauchen einen
Beschluss und einen Eintrag in §5.4.

---

## 3. Das Raster

(Abbildung `polyMutable/docs/assets/design/03-grid-columns.png` — im KLANG-Repo nicht enthalten)

| Größe | Token | Wert |
|---|---|---:|
| Editor | `editorWidth` / `editorHeight` | 1220 × 696 |
| Außenrand | `edgeMargin` | 18 |
| Header | `headerHeight` | 64 |
| Spaltenbreite | `columnWidth` | 224 |
| Spaltenlücke | `columnGap` | 16 |
| Unterkante | `columnBottom` | 678 |
| Sektionslücke | `sectionGap` | 16 |
| Innenabstand | `sectionInsetX` | 12 |
| Inhaltsbreite | 224 − 2 × 12 | 200 |

Der Außenrand ist **abgeleitet**, nicht gewählt:
`(1220 − 5×224 − 4×16) / 2 = 18`.
Im Code ist die Spalten-x-Position entsprechend abgeleitet:
`columnX(n) = edgeMargin + n × (columnWidth + columnGap)` (`PluginEditor.cpp`).

**Konsequenz für Bugmeldungen:** „Die Spalte ist 2 px zu weit links“ ist kein
gültiger Auftrag, solange nicht klar ist, ob der Rand, die Spaltenbreite oder
der Gap gemeint ist.

**Sichtbare Kanten (P7).** Abstände werden zwischen **sichtbaren** Kanten
gemessen: Glyphen-Tinte, Track-Linie, Rahmenstrich, sichtbare Control-Kante.
Unsichtbare Component-Bounds und Padding sind keine Referenz. Das gilt für
**alle** Abstände, nicht nur für Titel. Beispiel: Die SCOPE-Titel-Linie endet
8 px vor der sichtbaren PRE-Tinte — nicht vor dem umgebenden Switch-Rechteck.

---

## 4. Die Sektion

(Abbildung `polyMutable/docs/assets/design/02-section-bands.png` — im KLANG-Repo nicht enthalten)

```text
┌──────────────────────────────┐  y
│ Titelband            32 px   │  Titeltext y 11…24 · Switch y 9…23
├──────────────────────────────┤  y+32  ← Content-Linie
│ Inhalts-Stack        *       │  Zeilen mit Token-Höhe und Gap
├──────────────────────────────┤  y+h−14
│ Fußband              14 px   │
└──────────────────────────────┘  y+h
```

| Token | Wert | Bedeutung |
|---|---:|---|
| `contentTop` | 32 | Rahmen → erste Zeile |
| `contentBottom` | 14 | letzte Zeile → Rahmen |
| `titleInsetX` | 12 | Rahmen → Titeltext (gleich wie Inhalt) |
| `titleInsetY` | 11 | Rahmen → Titeltext oben |
| `titleTextHeight` | 13 | Titelzeile |
| `titleRuleY` | 17 | Trennlinie (`titleInsetY + titleRuleOffset` = 11 + 6) |

**Slack.** Restluft im Inhaltsband bleibt am unteren Rand. Sie wird nicht auf
die Gaps verteilt und nicht zentriert. Die sichtbare Luft bis zur Unterkante
ist `slack + contentBottom`.

**Titel.** Der Sektionstitel wird nie durch einen Wert ersetzt. Er ist
Kontext, nicht Zustand. Titel-Accessoires (SCOPE PRE/POST/LFO, Page-Switch)
sitzen im selben Textband (y 11…24). Die Titel-Linie beginnt 8 px nach der
sichtbaren Titel-Tinte und endet 8 px vor der sichtbaren Accessoire-Tinte.
Die Bandgeometrie gilt für alle Themes; die sichtbare Ausprägung ist in V05
eine weiße Panel-Karte mit Hairline-Rule (§16.3), in den Legacy-Themes der
bisherige eckige Rahmen (§17).

---

## 5. Die Spalte

### 5.1 Stack-Regel

```text
y = 64
für jede Sektion: Rahmen = { x, y, 224, height }; y += height + 16
letzte Unterkante = 678
```

### 5.2 Flex-Besitzer

| Spalte | Sektionen | Flex | Begründung |
|---|---|---|---|
| 1 | macroOsc, scope | scope | Zeichenfläche wächst |
| 2 | filter, filterMods | filterMods | untere Sektion, Luft unten |
| 3 | filterEnv, lfo | filterEnv | Envelope-Block trägt Rest |
| 4 | ampEnv, modMatrix | ampEnv | Envelope-Block trägt Rest |
| 5 | voices, amp | amp | untere Sektion |

### 5.3 Zielhöhen

| Spalte | Höhen | Summe + Gaps |
|---|---|---:|
| 1 | 436, 162 | 598 + 16 |
| 2 | 338, 260 | 598 + 16 |
| 3 | 338, 260 | 598 + 16 |
| 4 | 338, 260 | 598 + 16 |
| 5 | 436, 162 | 598 + 16 |

### 5.4 Die fünf Ausnahmen

| Ausnahme | Wirkung | Begründung |
|---|---|---|
| **Scope-Canvas** | `contentTop = 0` | zeichnet bis unter die Titelzeile |
| **Macro-Body** | eigenes Bottom-Anchoring, fixe Zielhöhe 436 lt. §5.3 | Body ist eine Komposition, kein Stack |
| **Envelope-Fill** | `vSliderRow` 234 → 199, Min 180 | zwei gleiche Sektionen müssen 299 passen |
| **Overlay-Raster** | eigenes Raster | andere Inhaltsdichte |
| **Sequencer-Panel** | eigenes Layout im alternativen AMP-ENV-Zustand in `resized()` (`PluginEditor.cpp`) | noch nicht tokenisiert, außerhalb des Spaltenplans der Primäransicht |

**Präzisierungen:** Der Scope-Canvas bleibt wie oben (`contentTop = 0`). Das
**ModMatrix-Canvas** hat ein effektives `contentTop` von 32: Das Custom-Layout
offsettet seine Header um +32 vom Slot-Rand; der `canvasSlot`-Default 0 ist
beabsichtigt (Kommentar im Code, `PluginEditor.cpp`).

**Bewusste Luft:** FILTER MODS hat 70 px Slack + 14 px Fußband = **84 px**.
Das ist eine Entscheidung, kein Fehler. Wer sie ändern will, braucht einen
Inhaltsbeschluss, keine Höhenänderung. Die 84 px sind im Modell als Invariante
in `spacing_model.py` abgesichert.

---

## 6. Die Zeile

| Zeile | Token | Höhe | Innenleben |
|---|---|---:|---|
| Toggle | `rowToggle` | 28 | Text im Switch, 20 px hoch |
| Choice | `rowChoice` | 28 | Box, Label optional 18 |
| Choice mit Titel | `rowChoiceTitled` | 46 | 18 Label + 28 Box |
| Slider | `rowSlider` | 42 | 18 Titel + 24 Track |
| Knobs | `rowKnobs` | 64 | Kreis + 14 Label |
| Titelzeile | `rowTitle` | 18 | Text, keine Control |

Die Row-Tokens stehen in `DesignTokens.h` und werden in den C++-Fallback-Specs
(`UiLayout.h`) verwendet. Ausnahmen: `component`-/`custom`-/`curveSwitch`-/
`componentRow`-Nodehöhen in `UiLayout.h` sowie Nodehöhen in `ui/*.json`
bleiben Datenliterale und müssen zu den Tokens passen.

**V05-Abweichungen:** Im V05-Look (Dark, Cream und Mid-Dark) gelten zusätzlich die
V05-Tokens aus §16.3 (u. a. `vSliderRowExtraV05`, `vSliderRowTopTrimV05`,
`vSliderChoiceGapV05`, `seqFaderHeightV05`, `knobLabelHeightV05`,
`knobVerticalInsetYV05`, `erMixKnobWidthV05`, `erMixKnobHeightV05`,
`buttonMaxLfoRow`). Die Legacy-Themes behalten die ursprünglichen Werte.
Die V05-Abweichungen sind an `editorUsesNewTheme()` gebunden und in §16
beschrieben.

**Grid-Regeln:**

- `knobRow`: gleiche Spalten; Gap 6, bei drei Knobs 1.
- `knobGrid`: 2 Spalten, Gap 6.
- `vSliderRow`: 4 Fader + 3 Curve-Switches; Curve 22 × 40.
- Alle Controls einer Zeile teilen Ober- und Unterkante.

**Horizontale Ausrichtung:**

- Horizontale Slider-Tracks laufen über die **volle Content-Breite** (200 px).
  Der Thumb-Radius-Inset von JUCE wird entfernt; der Thumb wird an den Enden
  innerhalb des Tracks geklemmt. Captions beginnen an derselben Content-Kante.
  Der Track-Inset für die horizontale Ausrichtung ist als Token
  `sliderTrackInset` (13) hinterlegt.
- Der horizontale Thumb ist die rotierte Form des vertikalen Fader-Thumbs.
  Legacy: **11 × 18 px** horizontal (vertikal: 18 × 11 px). V05: vertikale
  Caps **22 × 9 px**, horizontale Caps **10 × 18 px** (§16.4).
- Der Noise-Slider nutzt die volle Breite bis zum Tilt-Knopf.
- Mod-Matrix-Zeile: Switch 6 px bündig links, 4 px Gap, zwei **gleich breite**
  Dropdowns, 8 px Gap, Amount-Knob 24 px bündig rechts.

---

## 7. Text-Hierarchie und Platzierung

(Abbildung `polyMutable/docs/assets/design/04-text-placement.png` — im KLANG-Repo nicht enthalten)

### 7.1 Rollen

| Rolle | Token | Wert | Verwendung |
|---|---|---:|---|
| Display | `display` | 26 bold | KLANG |
| Subtitle | `subtitle` | 12 | Untertitel |
| Heading | `heading` | 11 bold | Sektionstitel, Captions, Switches |
| Description | `description` | 11 | erklärender Text |
| Body | `body` | 13 | Werte, Popup-Zeilen, langer Text |
| Value | `value` | 13 | Knob-Wert |
| Value compact | `valueCompact` | 12 | Centre-Value, Mod-Betrag |
| Small | `small` | 10 | Scope, dichte Metadaten |
| Micro | `micro` | 9 | Undo/Redo |
| Overlay-Titel | `overlayTitle` | 15 bold | Master-FX, Settings |
| Dialog-Titel | `dialogTitle` | 19 bold | modaler Dialog |
| Dialog-Text | `dialogBody` | 15 | Dialognachricht, Namensfeld |
| Popup-Zeile | `popupRow` | 16 | alle Dropdown-Menüs (Preset, Filter, OSC-Modell, Choice, IR, Mod) |
| Popup-Sektion | `popupSection` | 16 bold | Gruppenüberschriften in Dropdown-Menüs (z. B. OSC-Modellgruppen, Großbuchstaben) |
| Popup-Header | `popupHeader` | 10 bold | Preset-Browser-Spalten |

### 7.2 Platzierungsregeln

**T0 — Text folgt dem Layout.**
Jeder Textslot hat eine feste Höhe und Zeilenanzahl. Textlänge, Modellwechsel
und Drag-Werte dürfen keine Kante verschieben. Die Modellbeschreibung
reserviert einen **34-px-Slot** (zwei Zeilen); der Text beginnt **oben** darin,
bleibt einzeilig, wenn er passt, und darf sonst die zweite Zeile nutzen. Nie
stauchen oder abschneiden.

**T1 — Ein Slot pro Control.**
Ein Control zeigt nie Caption und Wert gleichzeitig in zwei Zeilen. Beide
teilen sich denselben Slot; der Wert übernimmt ihn, solange er gebraucht wird.

**T2 — Rotary und vertikaler Fader: Caption unten.**
Der Wert ersetzt die Caption beim Drag und im Rechtsklick-Zustand; danach
kommt die Caption zurück. Realisiert über `setValueInLabel(true)` und
`setLabelBelow(true)`.

**T3 — Horizontaler Slider: Caption oben.**
Der Wert ersetzt die Caption im selben Slot. Kein zweiter Textblock.

**T4 — Choice und Toggle: Wert im Feld.**
Die Caption steht separat (oben bzw. links); der Zustand steht im Control.
Hier wird nichts ersetzt.

**T5 — Centre Value: dauerhaft innen.**
Nur für primäre diskrete Werte (Voices, Unison; Tuning nur abweichend von 0).
Der Wert steht permanent in der Mitte, die Caption bleibt darunter.
Realisiert über `setCentreValueVisible`.

**T6 — Achsenlabels sind Captions.**
A/D/S/R unter den Envelope-Fadern und PRE/POST/LFO im Scope sind Captions;
beim Drag ersetzt der Wert das jeweilige Label.

**Dark-Zusatz — Wert unter dem Control.** Im Dark-Theme erscheinen Werte
standardmäßig unter dem Regler bei Drag (`setValueBelow`), zentriert unter der
Kreis-/Control-Mitte. Das ergänzt T2/T3 für Controls ohne Caption-Slot (u. a.
Master-Volume, ER/Mix, noiseTilt, Mod-Matrix-Amount); Details §16.4.

**T7 — Description ist kein Wert.**
Erklärender Text steht unter Titel oder Caption, in `description` und
`textMuted`. Er wird nie für einen Zustand verwendet.

**T8 — Aktive Zustände.**
Aktive Captions sind bold; aktive Switches/Buttons werden bold und mit einer
2-px-Unterlinie markiert. Keine Füllfläche nur zur Markierung.

**T9 — Modellbeschreibung: zwei Zeilen reserviert, oben beginnend.**
Der Text unter dem OSC-Modell-Dropdown hat einen festen 34-px-Slot (zwei
Zeilen), beginnt aber immer **oben** darin und wird nicht vertikal zentriert.
Er bleibt einzeilig, wenn er passt, und nutzt bei Bedarf die zweite Zeile;
kein horizontales Stauchen, kein Abschneiden.

### 7.3 Warum diese Logik

- Der Blick bleibt an einer Stelle: Control → Text darunter/darüber.
- Werte erscheinen dort, wo der Nutzer gerade hinsieht, ohne das Layout zu
  verschieben.
- Captions bleiben stabil, damit das Panel nicht „springt“.
- Die Ausnahme (Centre Value) ist an den Wert gebunden, nicht an den Typ.

---

## 8. Farbe, Rollen und Theme-System

(Abbildung `polyMutable/docs/assets/design/06-colour-layers.png` — im KLANG-Repo nicht enthalten)

Der aktuelle Standard ist **Mid-Dark** (Slot 2); daneben stehen **Dark**
(Slot 0) und **Cream** (Slot 1); alle drei nutzen dieselben Designregeln (intern
„V05“), dieselbe Geometrie und dieselbe Laufzeitpalette (§16). **Atari**,
**Terminal** und **Inverse** sind entfernt; nur der optionale interne
Video-Hintergrund (Slot 3) nutzt noch `polytheme`/`SquareLookAndFeel` (§17).

### 8.1 Theme-Slots, Reihenfolge und Laufzeit-Weiche

- Auswählbare Slots in GUI OPTIONS: **Dark (0)**, **Cream (1)** und
  **Mid-Dark (2, Standard)**; die sichtbare Toggle-Reihenfolge ist **Dark |
  Mid-Dark | Cream** (Titel-Klick zykliert in derselben Reihenfolge). Optional **Video
  (3)** nur mit `KLANG_VIDEO_THEME` (interner Build-Option). Terminal, Atari
  und Inverse existieren nicht mehr.
- V05 (LookAndFeel und Regeln) gilt für **Dark, Cream und Mid-Dark**; nur das
  optionale Video nutzt weiter das alte `SquareLookAndFeel`/Layout.
- Die Laufzeit-Weiche ist `editorUsesNewTheme()` / `editorNewLookActive()` in
  `shared/core/PluginLookAndFeel.h` — **nicht** `polytheme::activeTheme`, denn
  `activeTheme` hält den alten Styling-Index (Video = 1), nicht den Slot.
- `applyEditorPalette(themeIndex)` setzt die Weiche, ruft
  `klangtheme::resetColours(themeIndex)` (Factory-Basis Dark, Warm Cream oder
  Mid-Dark), legt optionale Live-Overrides aus
  `Documents/KLANG/ui/theme-palettes.json`
  (`klangtheme::applyPaletteOverrides`) darüber, wendet die Settings-Stylings
  (TEXT + LINES + FILLS, BACKGROUND, HIGHLIGHT) auf die `klangtheme`-Farb-Slots
  an, spiegelt die Slots in `polytheme`, ruft
  `klangtheme::syncActivePaletteFromSlots()` und aktualisiert das LookAndFeel
  (`refreshEditorLookAndFeel`).
- **Live-Paletten:** `theme-palettes.json` (Schema 1, Schlüssel `dark`, `cream`,
  `midDark`) wird beim ersten Start aus den Factory-Slots erzeugt. Hex-Werte
  (`RRGGBB`/`AARRGGBB`) überschreiben die Slots nach `resetColours()`; fehlende
  oder ungültige Einträge bleiben auf den Factory-Werten. **Rescan Folder**
  lädt die Datei neu; ein mit den BACKGROUND-Reglern gesetzter Hintergrund
  behält Vorrang vor `bg`, solange er vom Factory-Default abweicht.
- **V05-Laufzeitpalette:** `klangtheme::Palette` / `activePalette()` in
  `shared/legacy/KlangLookAndFeel.h`, synchronisiert aus den `klangtheme`-Farb-Slots
  (`syncActivePaletteFromSlots()`), inkl. `capEdge`, `wellInner`,
  `indicatorInk`, Scope-Farben und Segment-Tokens. Widgets fragen die Palette
  bzw. die Slots an.
- **Factory-Farben:** Dark in `shared/core/KlangTheme.h` (`klangtheme::base`);
  Cream in `design/DESIGN_COLOURS_CREAM.md` und `klangtheme::paper`;
  Mid-Dark in `klangtheme::midDark`. Alle drei nutzen dieselbe Geometrie und
  dieselben Regeln, nur mit ihren jeweiligen Farben.

### 8.2 V05-Farbrollen (Dark, Cream und Mid-Dark)

Werte in Klammern dienen der Orientierung; Code-Wahrheit sind die Slots in
`shared/core/KlangTheme.h` (`base`, `paper`) bzw.
`design/DESIGN_COLOURS_CREAM.md`.

| Rolle / Slot | Dark (`base`) | Cream (`paper`) |
|---|---|---|
| Hintergrund (`bg`) | `saturnBlack` `#0E0F11` | `#E5E2DC` |
| Topbar (`surface.topbar`) | `#15171A` | `#EAE7E1` |
| Panel (`surface.panel`) | `#17191C` | `#EFECE6` |
| Control-Well (`surface.controlWell`) | `#111215` | `#D8D4CC` |
| Control-Cap (`surface.controlCap`) | `#22252A` | `#F6F4EF` |
| Hairline (`border.hairline`) | `#2A2D32` | `#CFCAC0` |
| CapEdge (`border.capEdge`) | `#2A2D32` | `#C2BDB3` |
| BevelTop (`border.bevelTop`) | `#343840` @ 45 % | `#FFFFFF` @ 50 % |
| WellInner (`border.wellInner`) | `#090A0C` | `#B7B1A6` |
| Dashed (`border.dashed`) | `#3A3E45` | `#9D978C` |
| TextPrimary (`text.primaryWhite`) | `#EEF0F4` | `#6D6962` |
| TextLabel (`text.labelGray`) | `#989DA6` | `#635F59` |
| TextMuted (`text.mutedGray`) | `#626770` | `#807B73` |
| TickScale (`tick.scale`) | `#454952` | `#B8B2A7` |
| AccentRed (`accent.red`) | `#D93B3B` | `#C8372D` |
| AccentRedMuted (`accent.redMuted`) | `#D93B3B` @ 25 % | `#C8372D` @ 25 % |
| ScopeBg (`scope.bg`) | `#060708` | `#F6F4EF` |
| ScopeGrid (`scope.gridZero`) | `#1A1D22` | `#CFCAC0` |
| ScopeTrace (`scope.trace`) | `#EEF0F4` | `#6D6962` |
| Segmented bed | `#111215` | `#D8D4CC` |
| Segmented inactive Fill/Border/Text | `#111215` / `#2A2D32` / `#989DA6` | `#D8D4CC` / `#ABA59A` / `#9A958C` |
| Segmented active Fill/Border/Text | `#2A2E35` / `#3E434C` / `#EEF0F4` | `#F6F4EF` / `#C2BDB3` / `#6D6962` |
| ContactShadow (`fader.contactShadow`) | `#000000` @ 45 % | `#000000` @ 12 % |
| KnobPointer (`Palette::knobPointer`) | = TextPrimary `#EEF0F4` | = TextPrimary `#6D6962` |
| KnobPointerDim (`Palette::knobPointerDim`) | = TextMuted `#626770` | `#ADA8A0` |
| IndicatorInk (`indicator.ink`) | = TextPrimary `#EEF0F4` | = TextPrimary `#6D6962` |
| Listen-Zeile Hover/Auswahl (`list.rowHighlight`) | `#2A2E35` (heller als Panel) | `#D8D4CC` (dunkler als Panel) |
| KnobBodyBevel (`knob::bodyBevel`) | `#32363E` | `#32363E` (V05-Default) |

`indicatorInk` wird für Meter-Inhalt, Status-/Auswahlbalken und die äußeren
Volume-/Sat-Ringe genutzt. `list::rowHighlight` färbt Listenzeilen in offenen
Dropdowns und nativen Popup-Menüs: im Dark-Theme heller, in Cream dunkler als
das Panel, damit die aktive/gehoverte Zeile in allen Themes klar sichtbar ist.

**Mid-Dark-Farbwerte (Factory, `klangtheme::midDark`):** Hintergrund
`#23272E`, Panel `#2D323B`, Well `#20242B`, Scope-Hintergrund `#16191E`,
Rahmen `#434A56`, Knob-Körper `#343A44` (effektiv nach Highlight-Tint
`#454E5F`), aktiver Button `#4A5260`,
Text primär `#D8DDE6`, Text aktiv `#F0F3F8`, Text gedimmt `#9AA3B2`, Akzent
`#D93B3B`. Daraus abgeleitete Slots: Topbar `#272B33`, Overlay `#313640`,
WellInner `#16191E`, Sekundärtext `#748091`, Tick-Skala `#606A7B`,
Scope-Grid `#3C4452` (Rasterlinien @ 75 % Alpha, effektiv `#38404C` auf dem
SCOPE-Panel), Row-Highlight `#4A5260`, Segment-Border `#667082`,
Kontaktschatten `#000000` @ 35 %.

**Overlay-/Dropdown-Flächen:** Cream nutzt ein leichtes Sheet (`#F6F4EF`,
ca. 3 % heller als das Panel) mit weichem Schatten (Offset 4/10 px, Radius
14 px, 17 % Schwarz), 1 px Ink-Kontur (40 %) und roter Fokus-Haarlinie; Dark
nutzt `#1A1E21` mit feinem Rand und tiefem, engem Kontaktschatten (Offset
2/4 px, Radius 7 px, 72 % Schwarz). Mid-Dark interpoliert den Schatten
(Offset 3/6 px, Radius 10 px, 45 % Schwarz). Die komplexen Ordner-Menüs
(Preset- und Filter-Browser) legen in allen drei Themes einen 9 %-Dimmer über
den Editor; einfache Dropdowns bleiben ungedimmt. Tooltips nutzen dieselbe
Overlay-Fläche und Kontur; die frühere Nähe zur Hover-Zeilenfarbe ist damit
aufgelöst.

### 8.3 Abgeleitete Rollen des Legacy-Systems (`polytheme::roles`)

Diese Rollen stammen aus dem Legacy-`polytheme`-System (`shared/core/UiTheme.h`)
und gelten für das optionale Video-Theme sowie für gemeinsame
Widget-Pfade außerhalb des V05-Branches. Im V05-Look kommen Farben aus den
`klangtheme`-Slots bzw. `activePalette()`.

| Rolle | Definition | Verwendung |
|---|---|---|
| `trackFill` | accent 35 % | Slider-Track, Off-Bars |
| `selectionFill` | accent 25 % | Textauswahl, Highlight |
| `editorSelection` | accent 30 % | Button-On |
| `accentMuted` | accent 40 % | inaktive Scope-Modi |
| `selectionWash` | accent 12 % | gedrückter Curve-Switch |
| `accentWash` | accent 15 % | Hover-Zeile im Modell-Dropdown |
| `rowHover` | accent 16 % | markierte/aktuelle Listen-Zeile |
| `rowSelected` | text 13 % | aktive Listen-Zeile |
| `rowStripe` | text 7 % | Hover-Zeile in offenen Dropdown-Listen |
| `scrollTrack` | dark: weiß 16 %, light: schwarz 14 % | Scrollbar-Kanal |
| `scrollThumb` | Kontrast-Tinte (hell auf dunkel, dunkel auf hell) 90/100 % | Scrollbar-Daumen (ruhig/hover bzw. drag) |
| `menuFill` | Palette-Control ohne Fill-Brightness | native Kontextmenüs |
| `accentSubtle` | accent 18 % | Menü-Highlight |
| `accentStrong` | accent 75 % | Undo/Redo |
| `pressedWash` | accent 18 % | gedrückte Custom-Controls |
| `disabledStroke` | textMuted 50 % | deaktivierte Rahmen |
| `disabledInk` | textMuted 60 % | deaktivierte Icons |
| `faintStroke` | stroke 80 % | Curve-Handle |
| `zeroMarker` | accent 55 % Richtung `page` abgeschwächt | gedimmte 0-Markierung an Drehreglern; Farbton folgt der Highlight-Farbe (z. B. abgeschwächtes Grün im Terminal), Schwarz/Weiß wird zu Grau |
| `ringInk` | Kontrast-Tinte je Theme (hell auf dunkel, dunkel auf hell) | Sättigungsring am Amp-Volume-Knob |
| `ringTransparent` | ringInk mit Alpha 0 | Start des Sättigungsrings |
| `scrim` | schwarz 60 % | Modal-Dim |
| `shadow` | schwarz 35 % | Popup-Schatten |
| `backdropWash` | page 62 % | Master-FX-Dim |

**Theme-Ausnahmen** (`controlHighlight`, `sliderWell/Fill/Thumb/Marker`,
`meterFill`, `curveHandleFill`, `placeholderInk`, `stepOffFill`) stehen
ebenfalls in `roles`, damit kein Legacy-Widget den Theme-Index kennen muss.

### 8.4 Regeln

1. **V05-Painting** nutzt ausschließlich `klangtheme`-Slots bzw.
   `activePalette()`; Roh-Hex liegt nur in den Theme-Definitionen
   (`KlangTheme.h` `base`/`paper`/Material-Slots, `UiTheme.h` `paletteFor`/
   `roles`/`themeStyleDefaults`). In V05-Pfaden gibt es keinen
   `activeTheme`-Branch.
2. **Legacy-Painting** (optional Video) nutzt weiter
   `polytheme::roles`. Roh-Hex in Painting-Code nur als dokumentierte Ausnahme;
   `withAlpha` nur in `roles` bzw. den dokumentierten Ausnahmen (u. a.
   `src/VideoBackdrop.h`, `shared/core/ui/BrowserPopup.h`,
   `src/PluginEditor.cpp`, `shared/core/ui/PolyWidgets.h`,
   `shared/legacy/MonitorEffect.h`; Stand 16.12.2026, für V05 kommen
   Slot-basierte Alpha-Ableitungen wie `controlCap.withAlpha(...)` im
   Curve-Handle hinzu).
3. Die V05-Laufzeitpalette wird immer über
   `klangtheme::syncActivePaletteFromSlots()` aus den Slots aufgebaut; kein
   Widget hält eigene Farbkopien.
4. Settings-Styling: TEXT + LINES + FILLS (Brightness/Tint/Saturation sowie
   HIGHLIGHT) und BACKGROUND wirken auf Dark, Cream und Mid-Dark; Defaults
   sind neutral (Brightness 100 %, Tint aus). `applyEditorPalette()` setzt die
   Basis aus `resetColours()`, legt Live-Overrides aus `theme-palettes.json`
   darüber, stylt die Slots, spiegelt die `polytheme`-Slots und synchronisiert
   `activePalette()`.
5. Paletten-Gruppen des Legacy-Systems (0 V05/alt Dark, 1 Video);
   die Legacy-Palette bleibt unverändert. Terminal, Atari und Inverse entfallen.
6. Ein neues Grau ist ein Bug, keine Lösung.

### 8.5 Theme-Dateien, Settings und Migration

- **Factory-Defaults** stehen in `themeStyleDefaults()` (`UiTheme.h`) - für
  Dark/Cream/Mid-Dark neutral (Brightness 100 %, Tint aus); Theme-XMLs in `themes/`
  sind **Lade-Presets**, keine Factory-Defaults. Sie werden als
  `KlangThemes`-Zip eingebettet und beim ersten Start in
  `Dokumente/KLANG/Themes` installiert, wenn der Ordner leer ist. Theme-XMLs
  mit `version="2"` kennzeichnen V05-Slots (Dark/Cream/Mid-Dark); Reset nutzt
  den gespeicherten Slot-Default bzw. fällt auf die Code-Defaults zurück.
- **Live-Palette:** `Dokumente/KLANG/ui/theme-palettes.json` wird beim ersten
  Start mit allen Slots der Themes `dark`, `cream`, `midDark` erzeugt. Hex-Werte
  (RRGGBB/AARRGGBB) werden nach `resetColours()` angewandt; **Rescan Folder**
  lädt die Datei neu (kein Rebuild). Ungültige/fehlende Schlüssel fallen auf
  Factory-Werte zurück; ein per BACKGROUND-Regler gesetzter Hintergrund hat
  Vorrang vor dem `bg`-Override.
- **`gui-state.json` Schema v9:** Schema v4 → v5 führt den CRT-Monitor-Schalter pro Theme
  ein (`monitorOn*`); alte globale Werte werden verworfen, Dark/Cream starten
  mit ihren Defaults. Alt-Terminal/Atari/Inverse werden bei den Migrationen
  verworfen; das optionale Video rückt auf Slot 3. Schema v6 setzt den
  Cream-Highlight-Default von `#211F1C` auf `#6D6962` um, Schema v7 verwirft
  Atari, Schema v8 verwirft Terminal und verschiebt Video 3 → 2 samt
  `theme-defaults`-Dateien (`1.xml`/`2.xml`/`3.xml` entfallen, `4.xml` →
  `2.xml`). Schema v9 fügt **Mid-Dark** als Slot 2 ein und verschiebt das
  optionale Video 2 → 3; Cream bleibt Slot 1, Mid-Dark startet mit
  Factory-Werten.
- **`settings.json` Schema 24** (`guiSettingsSchemaVersion` in
  `shared/core/ui/PolyWidgets.h`): ältere Dateien werden beim Start migriert; neu
  ist die Beschriftung `midDark` („Mid-Dark“).
- **Atari entfernt:** weder Theme-Slot noch Palette/Default; alte
  Atari-Werte werden bei der Schema-v7-Migration verworfen. **Inverse
  entfernt:** weder Theme-Slot noch Palette/Default; alte Inverse-Werte werden
  nicht übernommen.

---

## 9. Maus und Hover

(Abbildung `polyMutable/docs/assets/design/05-interaction.png` — im KLANG-Repo nicht enthalten)

Die Cursor-, Hover- und Audit-Regeln gelten **übergreifend** für V05 und die
Legacy-Themes. V05-Pressed-Zustände nutzen die `segmented`-Tokens (§16.4).

### 9.1 Cursor-Regel

Zwei Cursor-Formen gelten konsistent im ganzen Synth (KLANG und SCHLAG):

| Komponente | Cursor | Warum |
|---|---|---|
| Text-Button, Choice-Button, ComboBox/Dropdown | Hand | klickbares Ziel |
| MacroSixToggle, Custom-Button | Hand | klickbares Ziel |
| Custom-Klickziel (Seiten, Add, Steps, Scope-Modi, Text-Link, versteckte Hit-Flächen) | Hand | klickbares Ziel |
| Drehregler (MacroSixKnob Rotary, MacroSixSlider Rotary, `juce::Slider` Rotary) | Standard-Pfeil (`NormalCursor`) | Drag-Control; kein eigenes Richtungssymbol |
| Vertikale Fader (MacroSixKnob Vertical, `LinearVertical`, Sequencer-Fader) | Standard-Pfeil (`NormalCursor`) | Drag-Control; kein eigenes Richtungssymbol |
| Horizontale Slider (MacroSixKnob Horizontal, MacroSixSlider/LfoCurveSlider `LinearHorizontal`, `LinearBar`) | Standard-Pfeil (`NormalCursor`) | Drag-Control; kein eigenes Richtungssymbol |
| Dekorative / nicht interaktive Fläche | Pfeil (`NormalCursor`) | kein Ziel |

### 9.2 Hover-Regel

**Hover wird ausschließlich durch den Mauscursor gezeigt** (Zeigefinger bei
Klickzielen; Drag-Controls behalten den Standard-Pfeil). Buttons, Toggles
und Flächen legen dabei **keine graue Füllung** über und ändern weder
Geometrie noch Schriftgröße noch Bedeutung. Nur Pressed-Zustände dürfen
weiterhin `pressedWash` verwenden.

**Ausnahme:** Offene Dropdown-Listen (Preset, Filter, Modell, Mod-Matrix, IR,
Choice) zeigen weiterhin eine Hover-Zeile (`rowStripe`/`accentWash`), solange
das Dropdown offen ist.

| Typ | Hover | Pressed |
|---|---|---|
| Standard-Button (TextButton), Choice-Button, ComboBox | Zeigefinger | `pressedWash` |
| Custom-Button (MacroSixPushButton) | Zeigefinger | `pressedWash` |
| Segmented Toggle | Zeigefinger | aktive Seite bleibt bold/unterstrichen |
| Custom-Klickziel (Seiten, Add, Steps, Scope-Modi, Text-Link) | Zeigefinger | aktiver Zustand |
| Offene Dropdown-Liste | Zeigefinger + Zeilen-Highlight | Auswahl |
| Drag-Control (Slider, Knob, Fader) | Standard-Pfeil, kein Hover-Fill | Control bewegt sich |

### 9.3 Deklaration und Audit

Standard-Controls (`juce::Button`, `juce::Slider`, `juce::ComboBox`) werden
zentral von den Editor-LookAndFeels (`SquareLookAndFeel`, `KlangLookAndFeel`)
über `getMouseCursorFor` → `interaction::resolveCursor` auf die richtige
Cursor-Form abgebildet: Buttons/Combos → Hand, alle Slider (horizontal,
vertikal, Rotary, LinearBar) → Standard-Pfeil. Sie brauchen keine
Einzel-Deklaration.

Jede eigene interaktive Klasse deklariert ihre Politik einmal im Konstruktor:

```cpp
interaction::declare(*this, interaction::Cursor::Hand,
                     interaction::Hover::None);
```

Erlaubte Werte:

| Cursor | Bedeutung |
|---|---|
| `Arrow` | dekorativ sowie alle Drag-Controls (Slider, Drehregler, vertikale Fader): Standard-Pfeil (`NormalCursor`) |
| `Hand` | klickbares Ziel (Button, Choice, ComboBox, Toggle, Link, Fläche) |

| Hover | Bedeutung |
|---|---|
| `None` | Hover nur über den Cursor (Zeigefinger) |
| `Drag` | Drag-Control, Standard-Pfeil, kein Hover-Fill |
| `Underline` | Text-Link |
| `List` | Zeilen-Highlight in offener Dropdown-Liste (Ausnahme) |

**Audit:**

```powershell
KLANGRender.exe --audit-interaction interaction.json
```

Der Audit läuft den Komponentenbaum ab und prüft:

- Standard-Buttons und -Combos zeigen Hand, alle Standard-Slider den
  Standard-Pfeil (`arrow`) – zentral über die LookAndFeels, unabhängig von
  einer Deklaration.
- Drag-Controls (`Hover::Drag`) tragen `Arrow`/Standard-Pfeil; `Hand` +
  `Drag` ist ein Widerspruch.
- Hover-Fills außerhalb offener Dropdown-Listen sind verboten; Hover zeigt
  sonst nur den passenden Mauscursor (`List` ist die Listen-Ausnahme).
- Jede Pflichtklasse (Knob, Toggle, Shape-Icon, Curve, Push-Button, Link,
  Mod-Slot, Add, Page-/Title-Switch, Step-Light, Sequencer-Strip, Scope) muss
  deklariert sein.

Stand 27.12.2026: **242 deklariert, 248 Standard, 187 Hand, Exit 0.**
Zahlen ändern sich mit neuen Controls - der Audit ist die Wahrheit.
Eine neue interaktive Klasse wird im Konstruktor deklariert **und** in die
Pflichtliste in `RenderTest.cpp` aufgenommen.

---

## 10. Einen Bug richtig benennen

(Abbildung `polyMutable/docs/assets/design/07-bug-naming.png` — im KLANG-Repo nicht enthalten)

### 10.1 Pflichtformat

```text
Element:   FILTER / filterType
Kante:     Oberkante Control
Richtung:  +4 px
Zielwert:  96 absolut / 32 relativ
Referenz:  sichtbare Content-Tinte, Spalte 2, Regel R4
```

Fehlt eine Angabe, wird **nicht** geändert. Nachfragen ist billiger als ein
Rückbau. Zielwerte und Referenzen beziehen sich immer auf **sichtbare**
Kanten (P7), nicht auf Component-Bounds.

Die vollständigen Element-IDs und annotierten Grafiken stehen in
`ELEMENT-REGISTER.md` (extern im Schwester-Repo `polyMutable`).

### 10.2 Beispiele

| Beobachtung | Element | Kante | Richtung | Ziel | Regel |
|---|---|---|---|---|---|
| „Dropdown klebt am Titel“ | `filter.type` | `top` | +4 | 96 | R4 / contentTop |
| „Spalte 3 endet zu tief“ | Spalte 3 | Unterkante | −18 | 678 | R3 / columnBottom |
| „Wert und Caption doppelt“ | `filter.cutoff` | Textslot | einer statt zwei | Caption-Slot | T1 |
| „Beschreibung springt beim Modellwechsel“ | `macroOsc.description` | Zeilenanzahl | fix 2 | 34 px / 2 Zeilen | T0 / T9 |
| „Titel-Linie zu weit von PRE“ | `scope.title` | rechtes Linienende | +8 | 8 px vor PRE-Tinte | P7 / §4 |
| „Pfeil auf Save“ | `header.save` | Cursor | Hand | PointingHandCursor | §9.1 |
| „Graue Hover-Fläche“ | PageSwitch | Hover | Fill | nur Zeigefinger | §9.2 |
| „Grau zu dunkel“ | `textMuted` | Rolle | heller | Palette/Rolle | §8.4 |

### 10.3 Entscheidungsbaum

```text
Beobachtung
├─ Abstand, Kante, Höhe, Gap?        → §3/§5 Tokens + Spaltenplan
├─ Schriftgröße?                     → typography / §7.1
├─ Wo steht Text?                    → §7 Platzierungsregel (T0–T9)
├─ Farbe oder Füllung?               → roles / §8
├─ Cursor oder Hover?                → §9
└─ Verhalten, DSP, Preset?           → eigener Auftrag, nicht dieses System
```

### 10.4 Was ein Bug **nicht** ist

- „Sieht unruhig aus“ ohne benannte Kante.
- „Ein Pixel“ ohne Zielwert.
- „Wie im Screenshot“ ohne Referenz auf eine Regel.
- „Bei mir im DAW anders“ ohne Skalierungsangabe (1220 × 696, Skalierung 1,0).

---

## 11. Prüfen und abnehmen

```powershell
$klang = 'C:\Users\bjoern\Documents\OpenCode\KLANG'
$cmake = 'C:\Program Files\Microsoft Visual Studio\18\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe'

# Bauen (nur bei Code-/DSP-/UI-Layout-/Parameter-Änderungen)
& $cmake --build "$klang\build" --config Release --target KLANG_VST3
& $cmake --build "$klang\build" --config Release --target KLANGRender

# Reproduzierbare Snapshots (sichert gui-state.json)
pwsh C:\Users\bjoern\Documents\OpenCode\polyMutable\tools\render-snapshots.ps1
# oder direkt: Theme-Snapshot mit explizitem Slot (0 Dark, 1 Cream, 2 Mid-Dark; optional 3 Video)
& "$klang\build\KLANGRender_artefacts\Release\KLANGRender.exe" `
  --theme-snapshot out.png 0
& "$klang\build\KLANGRender_artefacts\Release\KLANGRender.exe" `
  --preset-snapshot preset.png "Presets\...\Preset.xml"
& "$klang\build\KLANGRender_artefacts\Release\KLANGRender.exe" `
  --dump-layout layout.json 0

# Zielgeometrie messen
python C:\Users\bjoern\Documents\OpenCode\polyMutable\tools\measure_spacing.py `
  C:\Users\bjoern\Documents\OpenCode\polyMutable\docs\assets\klang-spacing-dark.png `
  --expect C:\Users\bjoern\Documents\OpenCode\polyMutable\tools\spacing-expect.json

# Modell und Struktur
python C:\Users\bjoern\Documents\OpenCode\polyMutable\tools\spacing_model.py
& "$klang\build\KLANGRender_artefacts\Release\KLANGRender.exe" `
  --verify-layout C:\Users\bjoern\Documents\OpenCode\polyMutable\tools\spacing-expect.json 0

# Deploy: gebaute VST3 nur nach ..\VST3, CLAP nur nach ..\Clap (reine Plugin-Ordner)
```

Die Tools liegen im Repo-Stand unter `KLANG/tools` (`measure_spacing.py`,
`spacing_model.py`); die Aufrufe nutzen die synchron gehaltenen Kopien in
`polyMutable/tools`.

**Regeln der Abnahme:**

- Immer `--theme-snapshot` mit explizitem Theme 0/1/2/3; `--preset-snapshot`,
  `--dump-layout` und `--verify-layout` als ergänzende Prüfungen nutzen.
- `gui-state.json` vor Snapshot-Tests sichern und danach wiederherstellen
  (das Skript erledigt das; manuelle Läufe entsprechend).
- Echte Builds über die CMake-Targets `KLANG_VST3` / `KLANGRender`; VST im
  Host vorher schließen, Deploy nach `../VST3` (CLAP nach `../Clap`).
- Nie gegen ein altes PNG messen.
- Ein „sieht gut aus“ ist keine Abnahme; ein Diff ohne benannte Regel auch nicht.

---

## 12. Status und offene Punkte

| Paket | Status | Inhalt |
|---|---|---|
| T1 | **erledigt** | Tokens, Typografie-Rollen, Farb-/Füllrollen; pixelidentisch |
| T1b | **Policy umgesetzt** | Cursor-Regel + zentraler Hover; vollständiger Audit in T8 |
| T2 | **erledigt** | `--dump-layout`, `--verify-layout`; Bild unverändert |
| T3 | **erledigt** | Section-API: `contentTop`, Titel-Inset 12, Switch-Freiraum |
| T4 | **erledigt** | Spaltenplan, Zielhöhen, gemeinsame Unterkante 678 |
| T5 | **erledigt** | Schema 54, JSON ohne Rahmenhöhe, Altlasten |
| T8 | **erledigt** | Overlay-Raster/-Typografie, Popup-Rollen, Settings-Skala 696 |
| T9 | **erledigt** | `docs/archive/spacing-acceptance-2026-12-13.md`; Hover-Policy in VST/CLAP umgesetzt und abgestimmt, Audit Exit 0 (§9.3) |
| T10 | **erledigt** | Token-Hygiene 16.12.: row*-Tokens real, editorWidth/editorHeight verwendet, columnX abgeleitet, sliderTrackInset/titleRuleY/zeroMarker, 84px-Invariante in spacing_model.py, verify-layout 0–3 + Audit Exit 0 |
| V05 | **Standard** | Mid-Dark als Standard, Dark und Cream als Farbschema-Varianten umgesetzt; V05-Laufzeitpalette und `editorUsesNewTheme()`-Weiche aktiv; Atari/Terminal/Inverse entfernt; gui-state Schema v9, settings Schema 24, Live-Palette `theme-palettes.json`, Theme-Defaults migriert; Sinuswellen-Logo im Header (§8.5, §16) |

**Aktueller Ist-Stand:** Die Zielgeometrie aus §5.3 ist erreicht;
`measure_spacing.py --expect` und `--verify-layout` liefern **Exit 0**.
Der alte Baseline-Stand (14 Abweichungen) ist abgelöst. Der aktuelle
UI-Standard ist Mid-Dark (§16) mit Dark und Cream als Farbschema-Varianten;
es gibt keinen ausstehenden V05-Prototyp oder Migrationsschritt mehr.

**Einzige offene Designentscheidung:** FILTER MODS behält 84 px Luft. Wenn
das stört, braucht es einen Inhaltsbeschluss (z. B. eine dritte Reglerzeile),
keine Höhenänderung. Die 84 px sind seit 16.12.2026 per Invariante in
`spacing_model.py` abgesichert (Slack 70 / Höhe 308).

**Hover-Abnahme:** Die zentrale Policy (§9) ist in VST3 und CLAP umgesetzt
und wurde vom Nutzer in den letzten Sessions im laufenden Editor abgestimmt.
Sie lässt sich nicht über statische Snapshots abnehmen; der Nachweis läuft
über den Interaktions-Audit (§9.3, Exit 0). Das Abnahmeprotokoll liegt unter
`docs/archive/spacing-acceptance-2026-12-13.md`.

---

## 13. Glossar

| Begriff | Bedeutung |
|---|---|
| **Band** | fester vertikaler Abschnitt einer Sektion (Titel, Inhalt, Fuß) |
| **Caption** | Name eines Controls (z. B. CUTOFF) |
| **Content-Top** | Oberkante Rahmen → erste Zeile |
| **Content-Bottom** | letzte Zeile → Unterkante Rahmen |
| **Flex** | Gewicht, mit dem ein Kind Resthöhe aufnimmt |
| **Fill** | Gewicht innerhalb einer Sektion (z. B. Envelope-Slider) |
| **Slack** | Rest im Inhaltsband; bleibt unten |
| **Canvas** | Sektion mit eigener Zeichenfläche |
| **Slot** | Textposition eines Controls (Caption oder Wert) |
| **Rolle** | benannte Farbe oder Schriftgröße, unabhängig vom Widget |
| **Wash** | halbtransparente Farbfläche für Hover/Pressed |
| **Obvious** | an der Form als klickbar erkennbar |
| **Sichtbare Kante** | Kante, die der Nutzer sieht (Tinte, Linie, Track, Rahmen) — Referenz für jeden Abstand (P7) |

---

## 14. Dropdown- und Menü-Popups (verbindlich)

Geltung: alle `polyui::BrowserPopup`-Menüs — Preset, Filter, OSC-Modell,
Choice (inkl. Env Mode u. ä.), IR sowie Mod-Matrix-Quelle/-Ziel. Native
`juce::PopupMenu`-Menüs gibt es nur noch als Kontextmenüs (z. B. Rename/Delete);
sie nutzen `roles::menuFill()` und werden nicht von der Fill-Brightness
abgedunkelt.

### 14.1 Aufbau und Inhalt

- **Keine Listen-Überschrift** in Dropdowns: Die Combo darüber benennt den
  Kontext. `showHeader` ist standardmäßig aus.
- **Zeilen:** Alle Dropdowns nutzen `popupRow` (16 pt). Einzeilige Menüs
  sind `26 px` hoch. Einträge mit Beschreibung (OSC-Modell) zeigen darunter
  eine **einzeilige** Beschreibung in 16 pt (nicht fett, etwas abgedunkelt);
  die OSC-Gruppenüberschriften darüber nutzen `popupSection` (16 pt bold,
  Großbuchstaben, Tracking `trackingSectionTitle`) und sind damit genauso groß
  wie die Modelltitel, aber fett gesetzt. Die zweizeilige Modellzeile ist
  dafür `44 px` (`presetPopup::twoLineRowH`) hoch: 2 px Rand oben/unten plus
  zwei 20-px-Zeilenboxen (Name + Beschreibung) mit kompaktem Abstand. Zu lange
  Beschreibungen werden mit Ellipse abgeschnitten (kein Umbruch, keine zweite
  Zeile).
- **Auswahl:** Im Legacy-Look (optional Video) nur Zeilen-Wash (`rowHover`)
  plus Haken als Markierung; kein linker Accent-Balken, keine untere
  Trennlinie. Im **Dark-Theme** und **Cream** ersetzt ein
  **Markierungsbalken** links (`indicatorInk`) den Haken. Die Zeilenfläche für
  die aktuell ausgewählte, die Tastatur-markierte und die gehoverte Zeile
  nutzt `list::rowHighlight` (Dark heller, Cream dunkler als das Panel); die
  ausgewählte Zeile trägt zusätzlich den Balken. Er sitzt **bündig an
  der linken Menükante** und markiert den aktuell ausgewählten Eintrag in
  **allen** Dropdown-Menüs (Preset, Filter, OSC-Modell, Choice, IR,
  Mod-Matrix). Geometrie zeilenabgeleitet: 4 px breit, 2 px Radius, 2 px
  Einzug oben/unten (22 px bei einzeiligen, 40 px bei den 44-px-Modellzeilen).
  Der Balken verändert das Textlayout der Zeile nicht: Der Text
  behält die normale Einrückung wie alle anderen Einträge, es gibt keinen
  zusätzlichen Tick-/Indent-Platz. Beim Preset-Browser erscheint der Balken
  nur an der aktuell ausgewählten Preset-Zeile (`isCurrentEntry`), nicht bei
  Hover und nicht an ausgewählten Ordnerzeilen; Einträge/Ordner haben einen
  weißen Text, inaktive `labelGray`, Abschnittsüberschriften mit
  Hairline-Unterstreichung (§16.4).
- **Textfarbe der aktiven Zeile (Pflichtregel, alle Dropdowns):** Die aktuelle/
  ausgewählte Zeile trägt **nur den roten Markierungsbalken links**, niemals
  roten Text. Die Schrift bleibt in der normalen Textfarbe (`primaryWhite`,
  in Popup-Menüs bei `isTicked` fett); Rot erscheint ausschließlich am Balken.
  Gilt für alle nativen Popup-Menüs (`KlangLookAndFeel::drawPopupMenuItem`
  setzt die Textfarbe nach dem Balken wieder zurück) und alle Browser-/Modell-
  Dropdowns.
- **OSC-Haken (Legacy):** Sitzt in der ersten (Namens-)Zeile, nicht über
  die Beschreibungszeile gestreckt; im V05 übernimmt der Markierungsbalken.
- **Listenränder:** Kein zusätzlicher Abstand oberhalb der ersten oder unterhalb
  der letzten Zeile; die Liste beginnt und endet direkt an der Rahmenkante.

### 14.2 Breite

- **Referenzbreite `W`** wird einmal beim Öffnen bestimmt als Maximum aus:
  Breite der Dropdown-Zeile, breitestem Label der linken Liste (inkl.
  Einrückung/Chevron/Tick-Reserve) und breitestem Label, das in irgendeiner
  rechten Untermenü-Spalte auftreten kann. `W` bleibt während der Session
  konstant.
- **Dropdown-Zeile in einer Sektion:** Gehören `<`/`>`-Step-Buttons zum
  Dropdown (Filter, OSC-Modell, LFO-Shape LFO1/LFO2/LFO3), zählen sie zur
  Referenzbreite dazu.
- **Maximale Breite:** Ein Menü wird höchstens **doppelt so breit wie seine
  Dropdown-Zeile in der Sektion**; bei Platzmangel im Editor werden beide
  Spalten gleichmäßig schmaler.
- **Flache Listen** (Choice, IR): Breite = max. aus Dropdownbreite und
  benötigter Labelbreite; keine festen Mindestbreiten (nicht 280/220 px). Das
  OSC-Modellmenü hat als benannte Ausnahme eine Mindestbreite (Beschreibungen),
  wird aber ebenfalls von der 2×-Obergrenze gekappt.
- **Zweispaltig (Ordner):** Linke Spalte = `W`. Ein geöffnetes Untermenü ist
  eine eigene rechte Spalte mit **exakt derselben Breite**; zusammen `2W − 1`
  inklusive 1-px-Trennlinie. Keine Spalte wird breiter als die andere.
- **Linke Spalte unveränderlich:** Beim Öffnen/Schließen eines Untermenüs
  ändert die linke Spalte weder ihre Breite noch ihre innere Spaltenbreite.
  Geschlossen ist das Panel einspaltig (`W`), offen zweispaltig (`2W − 1`).

### 14.3 Position, Höhe und Tiefe

- **Session-Vertrag:** `x`, `y`, Breite der Hauptliste und Höhe der Hauptliste
  werden einmal bei `open()` festgelegt und ändern sich bis `close()` nicht.
  `layout()` schaltet nur die Panelbreite zwischen `W` und `2W − 1` sowie die
  Sichtbarkeit der rechten Spalte.
- **Ausrichtung:** Linke Kante = Dropdown-Kante (bündig). Reicht der Platz
  rechts für `2W − 1` nicht, wird das Panel einmalig beim Öffnen nach links
  verschoben — nie beim Öffnen eines Untermenüs.
- **Öffnen:** Bevorzugt unterhalb des Dropdowns (`gap 3 px`), mit maximal
  verfügbarer Höhe und Scrollbar statt Umklappen. Nur wenn unten kein nutzbarer
  Platz ist (`< 96 px`) und oben mehr Platz ist, öffnet es einmalig oben.
- **Höhe der Hauptliste:** Folgt ihren eigenen Zeilen
  (`Zeilen × rowH + 4 + headerH`), gedeckelt auf `panelMaxH (470 px)` bzw. den
  verfügbaren Platz. Keine künstliche 80-px-Mindesthöhe (beispielsweise bleibt
  die IR-Liste mit vier Einträgen kompakt).
- **Höhe des Untermenüs:** Die rechte Spalte darf unabhängig von der linken
  Liste bis zum maximal verfügbaren Platz nach unten wachsen und scrollt bei
  Überlauf. Öffnen/Schließen eines Untermenüs verändert die Höhe der
  Hauptliste nicht.
- **Transparenz:** Ist das Untermenü höher als die Hauptliste, bleibt die
  Fläche unterhalb der Hauptliste neben dem Untermenü transparent/ungemalt.
  Die Hauptliste wächst/schrumpft nicht mit der Tiefe des Untermenüs.

### 14.4 Rahmen, Schatten und Scrollbar

- **Rahmen:** Legacy (optional Video): einheitlich 1-px-`outline` rundum. V05
  (Dark/Cream/Mid-Dark): abgerundete Overlay-Fläche mit
  `radiusControl`-Kontur und weichem Schatten. Cream nutzt ein helles Sheet
  (`#F6F4EF`, 40 % Ink-Kontur, breiter Schatten 4/10 px, 17 %); Dark nutzt
  `#1A1E21` mit feinem Rand und engem Kontaktschatten (2/4 px, 72 %);
  Mid-Dark interpoliert (3/6 px, 10 px Radius, 45 %). Aktive/gehoverte Zeilen
  tragen eine rote Fokus-Haarlinie (`accent::red`), lange Dark-Popups einen
  dezenten 9 %-Dimmer über dem Editor. Tooltips nutzen dieselbe Overlay-Fläche
  und Kontur.
- **Schatten:** Legacy nur unterhalb des Kastens (kein dunkler Saum an
  rechter/oberer Kante des ersten Listenelements); V05 nutzt den engen
  Kontaktschatten rund um die Karte.
- **Scrollbar:** Legacy eckig, Dicke `max(8, 10·s)`, Kanal `scrollTrack`,
  Kontrast-Daumen `scrollThumb` (hell auf dunklen Themes;
  Ruhe 90 %, Hover/Drag 100 %). V05: 4-px-Kapsel, Kanal `controlWell`, Daumen
  `labelGray`.

### 14.5 Interaktion

- Hover/Klick auf einen Ordner öffnet das Untermenü rechts; die linke Liste
  bleibt dabei stehen.
- **Großzügiges Verlassen:** Beim Zurückwandern in die Hauptliste (z. B. um
  einen anderen Eintrag/Ordner zu wählen) wird das Untermenü nicht sofort
  geschlossen. Karenzzeit `320 ms` plus `32-px`-Toleranzzone um Panel und
  Untermenü; erst außerhalb davon klappt das Untermenü per Hover zu.
- Klick außerhalb des Panels oder Esc schließt das Menü; ein geöffnetes
  Kontextmenü friert das Hover-Einklappen ein.
- Mod-Matrix-Quelle/-Ziel und IR nutzen denselben Browser (keine nativen Menüs).
  Das Zielmenü öffnet unterhalb des Dropdowns, gekappt auf den verfügbaren
  Platz mit Scrollbar.

### 14.6 Erklär-Tooltips (immer aktiv)

- **Inhalt:** Die V05-Karte zeigt eine **Titelzeile** (Name des Elements,
  weiß, `primaryWhite`) **plus** Beschreibung (`labelGray`). **Kein Dreieck**
  (Sprechblasen-Spitze) an Liste oder Dropdown. Im Legacy-Look bleibt die
  bisherige Popup-Optik mit Beschreibungstext erhalten.
- **Modus A — Hover auf geschlossenem Dropdown:** Nach
  `explanationHoverDelayMs` (500 ms) erscheint die Box **unterhalb** des
  Dropdowns (`explanationHoverGap`); am unteren Fensterrand **oberhalb**
  (Flip). Textquelle ist der Combo-Tooltip des Ankers; die Registrierung
  (`MacroSixEditor::registerExplanationAnchor`) übernimmt den Text und löscht
  den nativen JUCE-Tooltip, damit er nicht doppelt erscheint.
- **Modus B — geöffnete Liste:** Zur markierten (Tastatur) oder gehoverten
  Zeile erscheint die Karte **direkt daneben** (`explanationGap` = 2 px
  Naht, damit die beiden 1-px-Konturen getrennt bleiben). Die Karte beginnt
  **auf gleicher Höhe (Oberkante) wie die ausgewählte/markierte
  Listenelement-Zeile**; vertikal im Fenster geclampt. Am rechten Rand
  klappt sie nach **links** neben das Panel. Klick/Enter übernimmt und
  schließt alles.
- **Box-Optik V05:** **Well-/Hairline-Stil** — `surface::controlWell`-Füllung,
  Hairline-Rahmen, `radiusControl`, kein Schatten; Titelzeile in Weiß,
  Beschreibung in `labelGray`. Overlays verschieben kein Layout. Die alte
  Popup-Optik (§14.4: `background`, 1-px-`outline`, Schatten unten,
  `popupRow`) gilt nur noch im Legacy-Look.
- **Breite folgt dem Text, nur absolut gedeckelt:** Die Box schrumpft auf die
  gemessene Textlänge (einzeilige Messung inkl. Padding) — minimaler Text,
  minimale Box. Sie darf **über die Sektionsgrenze hinausragen**; gedeckelt
  wird sie nur absolut von `explanationCardW` und den Fenstergrenzen. Längere
  Texte umbrechen an der Kappe, statt als Einzeiler über das Fenster zu ragen.
  Die Höhe folgt der Zeilenzahl. Im Legacy-Look bleibt die zusätzliche
  Sektionsspalten-Kappe erhalten.
- **Textquelle Modus B:** `BrowserEntry::description`; ein gesetzter
  `BrowserPopup::onEntryExplanation`-Provider überschreibt sie. Leerer Text
  = keine Karte.
- **Schließen:** Die Hover-Erklärung verschwindet sofort, sobald der Zeiger
  den Ankerbereich verlässt (auch bei skalierten Parents, z. B. dem Master-FX-
  Overlay) oder irgendwo im Parent geklickt wird. Zusätzlich blendet sie sich
  nach `explanationHoverVisibleMs` (4 s) selbst aus, damit lange Texte keine
  Regler dauerhaft verdecken; ein erneutes Zeigen braucht neues Einfahren in
  den Anker. Wird das Overlay/Fenster versteckt, wird ein offener Tip
  zurückgesetzt.
- **Immer aktiv:** Erklär-Tooltips sind fest eingeschaltet und haben keinen
  Schalter mehr in GUI OPTIONS; alte `explanationsOn`-Werte werden ignoriert.
- **Komponente:** `shared/core/ui/ExplanationTooltip.h` (`ExplanationTip`,
  `HoverExplanationTipController`, Platzierungshelfer); Anbindung in
  `shared/core/ui/BrowserPopup.h` und `MacroSixEditor::registerExplanationAnchor`;
  Zahlen/Tokens in `shared/core/DesignTokens.h` (`presetPopup::explanation*`).
  Der V05-Kartenstil und die absolute Breitenkappe sind im Code umgesetzt.

---

## 15. Änderungsregeln für dieses Dokument und das Design System

1. Eine neue Regel braucht ein Beispiel und eine Abnahme.
2. Eine neue Ausnahme braucht einen Eintrag in §5.4 und einen Beschluss.
3. Zahlen werden nie hier gepflegt, sondern in der Code-Wahrheit
   (`DesignTokens.h`, `KlangTheme.h`, `UiTheme.h`); dieses Dokument nennt sie
   nur zur Orientierung und verweist auf die Tokens.
4. Abstände werden immer auf sichtbare Kanten bezogen (P7), nie auf
   Component-Bounds.
5. Wenn Code und Dokument abweichen, ist der Code falsch oder das Dokument
   veraltet — beides wird sofort korrigiert, nicht ignoriert.
6. **Das Design System ist Regelwerk:** Jede Abweichung oder neue Ausnahme
   braucht eine Begründung und einen Eintrag in diesem Dokument; keine
   stillen Sonderfälle im Painting-Code. Neue V05-Regeln/Tokens gehören in
   `DesignTokens.h` / `KlangTheme.h` und werden in §16 beschrieben.
7. Theme-/Content-Änderungen (Presets, Tutorials, Themes, Tooltips) sind
   keine Code-Änderungen und brauchen keinen Rebuild; Code-/DSP-/UI-Layout-
   Änderungen schon (§11).

**Merksatz:** Das Dokument erklärt, *warum* eine Kante dort ist. Der Code
sagt, *wo* sie ist. Die Messung sagt, *ob* sie stimmt.

---

## 16. Dark-Theme - "Matte Hardware / Sony Esprit" (Dark, Cream und Mid-Dark)

**Status:** Verbindlicher UI-Standard (**Mid-Dark = Slot 2**) mit den
Farbschema-Varianten Dark (Slot 0) und Cream (Slot 1), Stand 21.12.2026.
Das V05-Theme-System ist implementiert und abgenommen; es gibt keinen ausstehenden
Prototyp/Migrationsschritt mehr. Es gilt für Dark, Cream und Mid-Dark; nur das
optionale Video nutzt den Legacy-Look (§17).
Wo das Dark-Theme vom Legacy-Look abweicht, ist das unten bzw. in §8/§14 dokumentiert.

**Referenzdateien (Code-Wahrheit):**

| Ebene | Datei | Inhalt |
|---|---|---|
| Design-Richtwerte | `design/DESIGN_TOKENS_V05.md`, `design/DESIGN_COLOURS_CREAM.md` | Slots, Material, Gradienten, Cream-Farben |
| Theme-Slots | `shared/core/KlangTheme.h` + `shared/legacy/KlangThemeFamily.h` | `klangtheme::base`/`color`, `geometry`, `typography`, `fader`, `knob`, `segmented`, `scope`, `gradient`, Legacy-Paletten (`paper`/`midDark`) und Live-Overrides |
| LookAndFeel/Palette | `shared/legacy/KlangLookAndFeel.h` (V05) / `shared/film/KlangLookAndFeel.h` (Film) | `Palette`/`activePalette()`, Buttons, ComboBox, Rotary, LinearSlider |
| Laufzeit-Weiche | `shared/core/PluginLookAndFeel.h` | `editorUsesNewTheme()` / `editorNewLookActive()`, `applyEditorPalette()` |
| Layout | `shared/core/DesignTokens.h` | Sektionsgeometrie (`klangtheme::layout = designtokens`) plus V05-Tokens |
| Design-Vorschau | `preview/KlangThemePreview.cpp` | Komponenten-Übersicht (nicht Laufzeit-Referenz) |

Die Zahlen liegen in den Slots/Headern — hier werden nur die Regeln und
Merkmale festgehalten (Doku-Regel §15).

### 16.1 Theme-System und Laufzeit

- **Slots/Reihenfolge:** Dark (Slot 0), Cream (Slot 1) und Mid-Dark (Standard,
  Slot 2); sichtbare Toggle-Reihenfolge Dark | Mid-Dark | Cream. Optional
  Video (Slot 3) nur mit `KLANG_VIDEO_THEME`. Terminal, Atari und Inverse sind
  entfernt (§8.1).
- **Weiche:** V05 gilt für Dark, Cream und Mid-Dark über `editorUsesNewTheme()` /
  `editorNewLookActive()` (nicht `polytheme::activeTheme`; nur das optionale Video nutzt
  Styling-Index 1). Video nutzt `SquareLookAndFeel`.
- **Laufzeitpalette:** `klangtheme::Palette`/`activePalette()` wird aus den
  `klangtheme`-Slots synchronisiert (`syncActivePaletteFromSlots()`), inkl.
  `capEdge`, `wellInner`, `indicatorInk`, Scope-Farben und Segment-Tokens.
- **Settings:** Standardmäßig zeigt GUI OPTIONS den **Dark/Mid-Dark/Cream-Toggle**,
  VALUE LABELS und USER FOLDER. Die Theme-Anpassung (TEXT + LINES + FILLS,
  BACKGROUND, CRT MONITOR, HIGHLIGHT-Picker sowie Load/Save/Reset Theme) ist
  eine interne Build-Option `KLANG_THEME_CUSTOMIZATION` (Default OFF, wie
  `KLANG_VIDEO_THEME`); bei ON erscheinen die drei Spalten und Aktionen wie
  zuvor. `applyEditorPalette()`/`resetColours()` bleiben unverändert aktiv.
- **Persistenz:** `gui-state.json` Schema v9 und `settings.json` Schema 24 mit
  den Migrationen aus §8.5. Das CRT-Monitor-Schalter (`monitorOn0.2`) ist pro
  Theme gespeichert.

### 16.2 Header

- **Logo:** „KLANG" gefolgt von **drei Sinuswellen** direkt nach dem G (ersetzt
  den früheren Vollpunkt; `headerTitleDotScale` bleibt als ungenutzter Token
  erhalten). Welle: eine volle Periode, gemeinsamer Start-/Endpunkt,
  Amplituden 100/74/50, Abschwächung 38 %/62 %/100 %, Strichstärke 12 Einheiten
  (alle drei), runde Enden, `headerTitleWaveHeightScale = 0.923` (24 px bei
  26-px-Font), `headerTitleWaveGapScale = 0.0846` (2,2 px zum G),
  `headerTitleWaveAspect = 204/222`; Farbe `accent::red` in Dark/Cream/Mid-Dark,
  `accent` im Legacy-Theme. Untertitel bleibt 10,5 px Verdana und beginnt bei
  y ≈ 44 (Wellen-Unterkante y ≈ 38,7 → 5,4 px Luft). Vektorquellen und
  Header-Previews: `design/logo/` (`klang-waves.svg`, `klang-logo-dark.svg`,
  `klang-logo-cream.svg`, `header-preview.html`). Die Landing Page
  (`docs/index.html`) nutzt dasselbe Wellen-Mark in Kopfzeile/H1/Favicon.
  Weitere rote Akzente nur an Status-Punkten (FX-Status-Badge, LATCH-Punkt),
  sonst keine roten Flächen.
- **Untertitel:** „MI inspired polyphonic Synthesizer" in 10.5-px-Font;
  keine Überlappung mit Undo/Redo (History-Block bei `x = 244`).
- **FX-Chain-Leiste, Master-Volume, Meter, Settings-Zahnrad:** wie V05
  (`layout` in `PluginEditor.cpp`).
- **ER/Mix-Knob:** kompakte 28×44-Zelle (`erMixKnobWidthV05`,
  `erMixKnobHeightV05`), `setCompactRotary(true)`, `setValueBelow(true)`;
  `headerMixBarGap = 4` — der Außenrecess hat denselben 4-px-Abstand nach
  oben/unten wie der weiße Führungsbalken (Chain-Switch) in der 28-px-Leiste.
- Master-Volume-Wert erscheint unter dem Regler (`setValueBelow`).

### 16.3 Sektionen und Layout

- **Overlay-Untergrund (V05):** Die Settings- und Master-FX-Overlay-Panels
  nutzen die helle Highlight-Fläche der Hauptsektionen (`#282E37` Dark,
  `#3F4757` Mid-Dark, `#F4F1EC` Cream); die Sektionskarten bleiben
  `surface::panel`-Karten. Dropdown-/Popup-/Tooltip-Flächen behalten ihre
  Overlay-Sheets (`#1A1E21` / `#F6F4EF` / `#313640`). Ein dunklerer
  Overlay-Boden (`overlayFloorColour`) gilt nur noch im Legacy-Look.
- **Sektions-Highlighting (V05):** OSC, FILTER, FILTER ENVELOPE/AUX,
  AMP ENVELOPE/SEQUENCER und VOICES sind die Hauptsektionen. Dark/Mid-Dark
  hellen sie per Tint-Overlay an (`#282E37` / `#3F4757`), Cream hält die
  Hauptflächen auf `#F4F1EC` und dimmt die Nebensektionen um 10 % (`#D7D4CF`);
  Cream-Grafik-Wells nutzen `#E4E1DB`. Der Status wird über
  `klangtheme::sectionHighlight` zentral gehalten.
  **Kontrast-Feinkorrektur 1.6.13:** Dark hebt die Hauptsektionen per
  `darkAlpha = 0.118` an (primärer Rahmen effektiv `#39404A` gegenüber
  `#2A2D32` unten); Mid-Dark nutzt dunklere Knob-Flächen (`#343A44`) und ein
  dezentes 3×3-Scope-Raster im Ruhezustand (nur Mid-Dark, Scope-Token
  `#3C4452`); Cream schärft die 1-px-Kontur inaktiver Buttons (`#ABA59A`,
  gedimmt `#9A948B`) und dunkelt Beschreibungstexte (`#635F59`) sowie inaktive
  Tabs (`#807B73`) leicht ab.
- **Overlay obere Zeile:** Linksbündig gepackt nach R3 (`start`, Restluft
  bleibt rechts). Reihenfolge: **UNDO/REDO** (`<`/`>`-Buttons mit
  `UNDO`/`REDO`-Micro-Caption wie in der Titelbar), **Amp Volume**, die
  Chain-Box mit Schalter + `ER`/`COMP`/`TAPE` + Chevrons, **Master Volume**,
  **Levelmeter**. Die Chain-Box schrumpft auf ihren natürlichen Inhalt
  (`chainPadX = 12`, `chainGap = 8`); sichtbare Kanten (Caption-Tinte,
  Rahmenstrich, Meter) halten `topRowGap = 16` zueinander, Master-Caption →
  Meter `meterGap = 8`. Alle Token in `masterFx::*` (`DesignTokens.h`).
- **Overlay-Größe und Karten (Stereo-only):** Das Master-FX-Overlay ist
  `620 × 588` (`masterFx::panelW/panelH`); ER und COMP stehen als zwei
  3-Spalten-Karten nebeneinander (je 276 px, `groupGap = 20`), Tape darunter
  (572 px). Die frühere M/S/Side-Spalte und der 84-px-`midSideGap` sind
  entfallen (Token bleibt ungenutzt). Der **Close**-Button sitzt in einer
  Footer-Zeile unterhalb des Tape-Frames, rechtsbündig.
- **COMP (Stereo):** Drei Spalten mit Thresh/Ratio/Makeup und
  Attack/Release; kein Stereo/M/S-Toggle, kein Link, kein Solo, kein Mono.
  Der **Auto Gain**-Button (`CompSoloButton`, 76 × 28) sitzt in der früheren
  Mid-Solo-Zelle unter Makeup und graut das Makeup-Knob aus, solange er aktiv
  ist.
- **TAPE:** Reihenfolge `Input → Saturation → Drive → Bias → IPS Speed →
  Output`; **Auto Gain** sitzt unter Saturation (76 × 24). Input, Drive und
  Bias sind ausgegraut, solange `Saturation = 0` ist. Die kleinen
  **Sync**-Buttons (28 × 18) sitzen rechtsmittig neben den Wow-Rate- und
  Flutter-Rate-Knobs (7 px Abstand zum Knob-Recess), nicht mehr in der
  Mittelzeile.
- **Karten:** Sektionen sind abgerundete Panel-Karten (`surface::panel`,
  `radiusPanel`, `border::hairline`); weißer Titel mit
  `trackingSectionTitle` plus Hairline-Rule nach dem Titel
  (`MacroSixSectionFrame`). Zwei-Seiten-Titel (z. B. BRAIDS/PLAITS,
  LFO1/LFO2/LFO3, ADSR/SEQUENCER) sind gegenüberliegende Tabs mit
  `strokeTabIndicator`-Unterstrich und Hairline-Verbindung
  (`SectionTitleSwitch`); aktiv weiß, inaktiv `mutedGray`.
- **Textkante:** Sektionstitel und Beschreibungen beginnen auf derselben
  linken Textkante (`labelTextInsetLeft = 5`); custom gezeichnete
  `SectionTitleSwitch` (insbesondere AUX OSC/NOISE/TRIM) werden entsprechend
  eingerückt; die rechte Kante bleibt am Inhaltsrand.
- **V05-Tokens:** `vSliderRowTopTrimV05 = 6`, `vSliderRowExtraV05 = 12`,
  `vSliderChoiceGapV05 = 2`, `seqFaderHeightV05 = 165`,
  `knobVerticalInsetYV05 = 0`, `knobLabelHeightV05 = 11`,
  `erMixKnobWidthV05 = 28`, `erMixKnobHeightV05 = 44`,
  `buttonMaxLfoRow = 13`, `headerTitleDotScale = 0.24`,
  `labelTextInsetLeft = 5`, `capVerticalAcrossV05 = 22`,
  `capVerticalAlongV05 = 9`, `headerMixBarGap = 4`. Alle übrigen
  Header-/Subtitle-/Layout-Standards kommen aus `DesignTokens.h`.
- **OSC-Sektion:** Modell-Dropdown + `<`/`>`-Buttons; Modellbeschreibung in
  festem 2-Zeilen-Slot (34 px, `topLeft`, kein Stauchen/Abschneiden).
  Im V05 beginnt die erste Makro-Gruppe direkt an der Slot-Unterkante (kein
  Extra-Leading-Gap); alle übrigen freien Pixel werden gleichmäßig auf die
  Gaps zwischen den Gruppen und vor TUNING verteilt (Rest-Pixel bevorzugt an
  den Trailing-Gap, dann oben nach unten). Plaits: 3 Makro-Gruppen +
  AUX/NOISE/TRIM-Gruppe + TUNING; Braids: 2 Makro-Gruppen + Noise-Gruppe +
  TUNING. Blockhöhen: Plaits 55 (Titel 13 + Beschreibung 16 + Slider 26),
  Braids 71 (Titel 13 + Beschreibung 18 + Slider 40); TUNING 80, unterer Rand
  12. Ergebnis: gleichmäßige Abstände, kein überhöhter Abstand nach der
  Modellbeschreibung.
- **ADSR-Fader:** V05-Zeile 12 px höher als die Node-Höhe
  (`vSliderRowExtraV05`), 6 px höher unter dem Titel positioniert
  (`vSliderRowTopTrimV05`), Env-Mode-Choice-Gap 2 (`vSliderChoiceGapV05`),
  vertikale Innenabstände 0 (`knobVerticalInsetYV05`), Labelhöhe 11
  (`knobLabelHeightV05`). Fader-Track reicht bis nahe an die Cap-Grenzen;
  Freiflächen oben/unten sind halbiert.
- **Sequencer:** V05-Step-Fader 165 px hoch (`seqFaderHeightV05`); Step-Licht,
  Sync und Range/Rate/Division rücken entsprechend nach unten; Sync ist
  vertikal mittig zu den beiden Knobs. Unter den Fadern erscheint während des
  Regelns eine Wertanzeige statt des Running Lights (alle fünf Step-Werte,
  zentriert in den fünf Zellen, 10-px-Bold-Font); bei Drag-Ende wieder
  Step-Licht.

### 16.4 Controls und Material

- **Envelope-Curve-Icons (`EnvelopeShapeButton`):** alle drei Icons
  (Attack/Decay/Release) zeichnen mit derselben Farbe. Im Dark-/Legacy-Look
  ist das der leicht abgedunkelte Accent (`accent.darker(0.30f)`), damit die
  steigende Attack-Kurve nicht heller als die fallenden Kurven wirkt; im
  Cream-Look das hellere Grau `#9F9A91` (`paper::envelopeShape`).
- **Noise-Slider / -Filter:** der NOISE-Slider ist linear über `0 … 1`
  (`0 … 100 %` Mix; erstes Viertel = `0 … 0.25`); der kleine FILTER-Knob
  (`noiseTilt`) zeigt `0 … 100 %`, wobei die neue `0` der alten 50-%-Position
  entspricht. Der volle Drehweg deckt die alte offene Hälfte `0.5 … 1.0`
  (ca. 775 Hz … 20 kHz) ab; Matrix-/CLAP-Modulation bleibt `0 … 1` und kann
  weiter bis 30 Hz abdunkeln.
- **Rotary-Knobs:** matter Zylinder, Recess, Kontaktschatten, Pointer
  (`drawRotarySlider` in `KlangLookAndFeel.h`). Bei Reglern mit
  Wertanzeige in der Mitte endet der Pointer `knob::centreReadoutPointerInset`
  (`1 px`) weiter außen, damit das Minuszeichen nicht an die Markierung stößt.
  `polyZeroValue` dimmt den
  Pointer am Neutralwert (z. B. Amp Volume 0 dB; noiseTilt voll offen = 1.0 →
  Pointer ganz rechts grau; Filter zugedreht → hell). Farben aus
  `knobPointer`/`knobPointerDim`/`indicatorInk` der Palette. Äußerer Volume-/
  Saturations-Ring mit Abstand `knob::outerRingGap = 3 px` zum Recess
  (`Ringradius = Kreisradius + outerRingMax + outerRingGap`). Standard-Regler
  bleiben bei 44 px Durchmesser (`klangStandardRotaryDiameter`); die
  AMP-Knob-Zeile erhält dafür 8 px Zusatzhöhe (`knobRingRowExtraV05`), damit
  der Volume-Ring Platz hat. Header-Mix-Knob kompakt (siehe §16.2).
- **Zentrierte (bipolare) Slider:** durchgehende Mittellinie in der Farbe der
  kleinen Tick-Striche (`tickScale`, in Cream `#D4D0C7`); nur der Tick genau
  unter der Linie entfällt. Liegt die Markierung nicht in der Mitte (z. B.
  Master Volume: 0 dB rechts der Mitte), bleiben die mittleren Ticks sichtbar.
- **Sequencer-Lauflicht:** die fünf Schritt-Kästchen sind leicht abgerundet
  (Radius `min(2 px, 30 % der Größe)`), analog zum Punkt hinter dem
  KLANG-Logo.
- **Fader:** horizontale/vertikale Nuten, aktiver Fill, matte Kappe;
  V05-vertikale Caps 22×9 px (`capVerticalAcrossV05`, `capVerticalAlongV05`),
  horizontale Caps 10×18; Kontaktschatten Cream 12 %, Dark 45 %.
- **Value-Readouts:** standardmäßig Wert unter dem Regler bei Drag
  (`setValueBelow`), zentriert unter der Kreis-/Control-Mitte. Mod-Matrix-
  Amount-Value ist auf die Knopfmitte zentriert (`amountX + amountW/2 - 20`),
  nicht an die Zellkante. noiseTilt-Value erscheint direkt unter dem Knopf,
  nicht im NOISE-Titel; der NOISE-Titel bleibt beim Regeln unverändert.
  Sequencer nutzt die Step-Wertzeile unter den Fadern.
- **Toggles/Buttons:** Segment-Bett, aktive Kappe, Bevel, Rahmen und Text aus
  den `segmented`-Tokens; gedrückt = `controlWell` +2 % Luminanz ohne Bevel.
- **Toggle-Gruppen (allgemeine Regel, alle Seiten):** Mehrfach-Toggles
  (Theme Dark/Mid-Dark/Cream, Animations Off/On/Icon, Output Stereo/ChX,
  Input Layout, Input Start Note C1–C4 usw.) werden **immer als ein
  zusammenhängender Segmented-Control** gebaut: die Zellen stoßen ohne Lücke
  aneinander (nur die Außenkanten sind abgerundet, Trennlinien/Bevel zwischen
  den Zellen), die Gruppe ist **linksbündig direkt an ihrem Label** ausgerichtet
  und wird **nicht** über die volle Sektions-/Zeilenbreite gezogen, sondern
  kompakt in Inhaltsbreite gesetzt.
  LFO-Zeile („Mono LFO" / „Synced" / „Free") nutzt die einheitliche maximale
  Schrifthöhe `buttonMaxLfoRow = 13`, 28-px-Boxen in gleichmäßigem 200-px-Raster;
  „Mono LFO" behält das Leerzeichen.
- **GUI OPTIONS:** Der Dark/Mid-Dark/Cream-Toggle ist ein zusammenhängender
  Segmented-Control (keine Lücke zwischen den Zellen, außen abgerundet,
  Trennlinie/Bevel wie bei VALUE LABELS). Toggle und Buttons werden **nicht**
  über die volle Panelbreite gezogen, sondern inhaltsbreit berechnet und
  linksbündig gesetzt: Theme-Toggle `max(Labelbreite + 40, 104)` pro Zelle,
  VALUE LABELS `Labelbreite + 28`, USER FOLDER `max(Labelbreite + 40, 120)`.
  Das Overlay ist im Standard kompakt (`348 px`, mit Credits `356 px +
  Credits-Höhe`) und wird nach jedem Theme-Wechsel neu layoutet.
- **Dropdowns:** Well (`controlWell`), Hairline, Chevron rechts. Die
  LFO-Shape-Dropdowns (LFO1/LFO2/LFO3) haben zusätzlich rechts `<`/`>`-Step-Buttons
  (wie OSC-Modell/Filter/IR) zum zyklischen Durchschalten; alle Step-Paare
  nutzen den Titelbar-Abstand: Dropdown → `<` wie neben dem Preset-Dropdown, 2 px `<` → `>`.
- **LFO-Shape-Slider (`LfoCurveSlider`):** breite Nut, drei Shape-Icons (links
  curved down, Mitte linear, rechts curved up) bzw. Pulse-Variante; aktive
  Icons weiß (`primaryWhite`/`textPrimary`), inaktiv `mutedGray`; Handle nur
  bei aktivem Shape (Sine/Random Smooth blenden das Handle komplett aus).
  Inaktive/disabled Shape-Slider liegen auf `surface::panel` (Cream `#EFECE6`);
  aktive Slider nutzen die Dropdown-/Well-Fläche `surface::controlWell`
  (Cream beige) mit `segmented::activeBorder`. Der Handle ist eine opake
  `segmented::activeFill`-Fläche (Cream weiß), die wie ein Sichtglas über dem
  Beige liegt; die Kurven-Icons werden darüber gezeichnet und bleiben in
  beiden Zuständen sichtbar.
- **LFO-Scope:** Trace-Dezimierung auf ca. zwei Punkte pro Pixel, atomarer
  Ringpuffer für den Audio-/Message-Thread-Zugriff; Free-Poly zeichnet auch
  ohne gehaltene Note weiter, und das Zeitfenster folgt der effektiven
  (modulierten) LFO-Rate.
- **Preset-/Modell-Browser:** weiße Markierungs-Kapsel links (Farbe
  `indicatorInk`), bündig an der linken Menükante, nur am aktuell ausgewählten
  Preset (`isCurrentEntry`), nicht bei Hover und nicht am ausgewählten Ordner;
  im V05 kein Haken. Kapsel zeilenabgeleitet: 4 px breit, 2 px Radius, 2 px
  Einzug oben/unten (22 px bei 26-px-Zeilen, 40 px bei 44-px-Modellzeilen). Der
  markierte Eintrag behält dieselbe Texteinrückung wie alle anderen Zeilen
  (kein zusätzlicher Indent). OSC-Modellzeilen sind 44 px hoch mit zwei
  20-px-Zeilenboxen (Name + Beschreibung, 2 px Rand oben/unten) und kompaktem
  Abstand. Panel als abgerundete Karte, Sektionsüberschriften weiß mit
  Tracking und Hairline-Unterstreichung; Beschreibungen `labelGray`.
- **Erklär-Tooltips:** V05-Karte im Well/Hairline-Stil, Titel + Beschreibung,
  2-px-Naht, keine Sprechblase, Breite folgt dem Text, absolute Kappe; immer
  aktiv (§14.6). Code umgesetzt (`ExplanationTooltip.h`, `BrowserPopup.h`).

### 16.5 Farbe und Rollen

Die vollständigen Dark-/Cream-Paletten stehen in §8.2. `indicatorInk` wird
für Meter-Inhalt, Status-/Auswahlbalken und die äußeren Volume-/Sat-Ringe
genutzt (Dark `primaryWhite`, Cream `primaryWhite`/`#6D6962`). Legacy-Video-Palette bleibt unverändert; Terminal, Atari und Inverse entfallen.

### 16.6 Prüfung und Abnahme

- `KLANGRender --theme-snapshot <out.png> <slot>` (0 Dark, 1 Cream, 2 Mid-Dark, optional 3 Video), `--preset-snapshot`, `--dump-layout`, `--verify-layout`.
- `gui-state.json` bei Snapshot-Tests sichern und zurückstellen (§11).
- Echte Builds über CMake-Targets `KLANG_VST3` / `KLANGRender`; Deploy nach
  `../VST3` (VST im Host vorher schließen).
- Das Design System bleibt Regelwerk: Abweichungen/neue Ausnahmen brauchen
  Begründung + Doku; Zahlen/Tokens liegen in der Code-Wahrheit, die Doku
  beschreibt Regeln und verweist auf Tokens (§15).

---

## 17. Legacy-Theme (optional Video)

- **Geltung:** Das optionale Video-Theme (Slot 3, nur mit
  `KLANG_VIDEO_THEME`) behält den bisherigen
  `polytheme`/`UiTheme`-Look mit `SquareLookAndFeel`, eckigen Rahmen und den
  alten Popup-/Hover-Regeln. V05-Regeln (§16) gelten für sie nicht.
- **Paletten:** `paletteFor()` liefert die Graustufen-Palette für das
  optionale Video (dunkler Grund, helle Tinte); `stylingThemeIndex()`/`activeTheme`
  halten die Styling-Gruppen 0/1. Terminal ist entfernt.
- **Defaults:** `themeStyleDefaults()` definiert pro Slot Text-/Backdrop-
  Styling, Theme-Monitor on/off (`monitorOn`), CRT curve/scan/glow und
`highlightFollowTextStyle`; `themeDefaultHighlightColour()`
  und `themeDefaultBackdropColour()` leiten die Defaults daraus ab.
- **Popup-/Tooltip-Optik:** Rechteckiger Popup-Rahmen (§14.4), Haken als
  Auswahlmarkierung (§14.1), Tooltip-Karte im Popup-Stil mit
  Sektionsspalten-Kappe (§14.6).
- **Rollen:** `polytheme::roles` (§8.3) inkl. Theme-Ausnahmen
  (`controlHighlight`, `sliderWell/Fill/Thumb/Marker`, `meterFill`,
  `curveHandleFill`, `placeholderInk`, `stepOffFill`).
- **Inverse:** entfernt; alte Inverse-Slots/-Werte werden bei der
  `gui-state.json`-Migration verworfen (§8.5).
