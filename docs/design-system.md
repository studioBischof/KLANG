# KLANG Design System — Document of Truth

**Status:** verbindlich ab 13.12.2026
**Stand:** Nachführung 16.12.2026 (Token-/Theme-Hygiene, s. §12)
**Geltungsbereich:** KLANG-Haupteditor, gemeinsame UI-Widgets, Overlays
**Code-Wahrheit:** `KLANG/shared/DesignTokens.h` (Zahlen) und
`KLANG/shared/UiTheme.h` (`polytheme::roles`, Farben)
**Arbeitsauftrag/Migration:** `DESIGN-SPACING-BRIEFING.md` (extern, liegt im Schwester-Repo `polyMutable`)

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
| Zahlen | `KLANG/shared/DesignTokens.h` | Abstände, Höhen, Typografie |
| Farben | `KLANG/shared/UiTheme.h` | Palette + `roles` |
| Inhalt | `ui/*.json` | Sektionen, Nodes, Reihenfolge (keine Rahmenhöhe) |
| Abnahme | `KLANG/tools/measure_spacing.py`, `KLANG/tools/spacing_model.py` (identische Kopien in `polyMutable/tools`, synchron halten), `KLANGRender --verify-layout` | Ist/Soll |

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
| 3 | filterEnv, ampEnv | keine (gleich) | gleiche Inhalte |
| 4 | lfo, modMatrix | modMatrix | Zeichenfläche wächst |
| 5 | voices, voiceHold, glide, amp | amp | untere Sektion |

### 5.3 Zielhöhen

| Spalte | Höhen | Summe + Gaps |
|---|---|---:|
| 1 | 436, 162 | 598 + 16 |
| 2 | 290, 308 | 598 + 16 |
| 3 | 299, 299 | 598 + 16 |
| 4 | 316, 282 | 598 + 16 |
| 5 | 290, 74, 86, 116 | 566 + 48 |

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
- Der horizontale Thumb ist die rotierte Form des vertikalen Fader-Thumbs:
  **11 × 18 px** (vertikal: 18 × 11 px).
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
| Popup-Zeile | `popupRow` | 13 | alle Dropdown-Menüs (Preset, Filter, OSC-Modell, Choice, IR, Mod) |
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

## 8. Farbe und Füllung

(Abbildung `polyMutable/docs/assets/design/06-colour-layers.png` — im KLANG-Repo nicht enthalten)

### 8.1 Drei Ebenen

1. **Palette:** 7 Basiswerte je Styling-Gruppe. Roh-Hex steht nur in `paletteFor()` und den Rollen (§8.4).
2. **Rollen:** abgeleitete Farben (Alpha, Theme-Ausnahmen).
3. **Widgets:** fragen Rollen an. Kein `activeTheme`-Branch, kein Roh-Hex.

`paletteFor()` liefert drei Styling-Gruppen: 0 Dark, 1 Terminal/Inverse/Video,
2 Atari. Die Slots sind Dark=0, Terminal=1, Atari=2, Inverse=3 (+ Video=4 nur
mit `KLANG_VIDEO_THEME`). `activeTheme` ist die Styling-Gruppe, **nicht** der
Slot-Index; der gespeicherte `theme`-Key in `gui-state.json` ist der Slot.

### 8.2 Basis-Palette (Dark)

| Palette-Feld | Rolle | Wert | Verwendung |
|---|---|---|---|
| `background` | `page` | `#1b1d22` | Seitenhintergrund |
| `panel` | `panelFill` | `#14161a` | Sektionen, Popups |
| `control` | `controlFill` | `#2a2e36` | Knobs, Combos, Buttons |
| `text` | `textPrimary` | `#e8ecf2` | Primärtext |
| `dimText` | `textMuted` | `#8a919e` | Sekundärtext |
| `accent` | `accentInk` | `#6fd6c0` | Captions, aktive Zustände |
| `outline` | `stroke` | `#3a3f4a` | Rahmen, Trennlinien |

`paletteFor()` enthält zusätzlich die Graustufen-Palette für Gruppe 1
(Terminal/Inverse/Video) und die Atari-Palette für Gruppe 2 (weißer Grund,
schwarze Tinte).

**Per-Theme-Defaults:** `themeStyleDefaults()` in `UiTheme.h` definiert pro Slot
zusätzlich Werte für Text-Styling (Brightness/Saturation/Tint),
Backdrop-Styling, Monitor (`monitorCurve`/`monitorScan`/`monitorGlow`) und
`highlightFollowTextStyle`. `themeDefaultHighlightColour()` ist daraus
abgeleitet (Palette-Accent + Text-Styling), `themeDefaultBackdropColour()`
ebenso aus Palette-Background + Backdrop-Styling; Highlight- und
Backdrop-Farbe werden zusätzlich pro Slot in `gui-state.json` gespeichert.
Belegter Highlight-Default: Dark `#84FFE5` (`shared/UiTheme.h`,
`themes/Dark_Standard.xml`, `docs/current-status.md`); die übrigen Slots
werden aus `themeStyleDefaults()` abgeleitet (keine Hex-Werte hier dupliziert).

### 8.3 Abgeleitete Rollen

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
ebenfalls in `roles`, damit kein Widget den Theme-Index kennen muss.

### 8.4 Regeln

1. Roh-Hex nur in `paletteFor()` und `roles`.
2. `withAlpha` nur in `roles` (innerhalb `UiTheme.h` zusätzlich in
   `applyPalette` sowie in den Theme-Rollen `sliderMarker`/`scrollTrack`/
   `scrollThumb`/`curveHandleFill`). Dokumentierte Ausnahmen außerhalb
   `UiTheme.h` (per grep, Stand 16.12.2026):
   - `src/VideoBackdrop.h` (nur `KLANG_VIDEO_THEME`): schwarzer/weißer Wash
     für die Helligkeit über/unter der Basis (`black/white.withAlpha`).
   - `src/BrowserPopup.h`: `accent.withAlpha(0.75f)` für die Beschreibung der
     aktuellen OSC-Zeile.
   - `src/PluginEditor.cpp`: `backdropColour.withAlpha(1.0f)` beim Setzen der
     Backdrop-Farbe (Alpha-Normalisierung).
   - `shared/ui/PolyWidgets.h`: `colour.withAlpha(1.0f)` in Highlight- und
     Backdrop-Picker (Alpha-Normalisierung).
   - `shared/ui/MonitorEffect.h`: `black.withAlpha(strength)` für die
     Scanline-Deckkraft des Monitor-Effekts.
3. Kein `activeTheme`-Branch im Painting-Code.
4. Paletten-Gruppen (0 Dark, 1 Terminal/Inverse/Video, 2 Atari) ändern die 7
   Basiswerte; Slots unterscheiden sich zusätzlich über Per-Theme-Defaults
   (Highlight, Backdrop, Text-/Backdrop-Styling, Monitor); Tint/Helligkeit
   wirken beim `applyPalette` auf die Rollen.
5. Ein neues Grau ist ein Bug, keine Lösung.

### 8.5 Factory-Theme-XMLs

In `themes/` liegen vier XML-Dateien: `Dark_Standard.xml`, `Inverse_Yellow.xml`
(Slot Dark) sowie `Inverse_Standard.xml`, `Dark&Cold.xml` (Slot Inverse). Sie
werden als `KlangThemes`-Zip eingebettet
und beim ersten Start in `Dokumente/KLANG/Themes` installiert, wenn der Ordner
leer ist. Sie sind **Lade-Presets**, **keine** Factory-Defaults — die
Factory-Defaults stehen in `themeStyleDefaults()` in `UiTheme.h`; nur die
beiden `*_Standard`-Dateien stimmen damit überein. Für Terminal und Atari gibt
es derzeit keine Factory-XMLs; Reset fällt dort auf die Code-Defaults zurück.

---

## 9. Maus und Hover

(Abbildung `polyMutable/docs/assets/design/05-interaction.png` — im KLANG-Repo nicht enthalten)

### 9.1 Cursor-Regel

**Das Handsymbol ist die Ausnahme.** Es erscheint nur bei klickbaren Feldern,
die man nicht schon an ihrer Form als klickbar erkennt.

| Komponente | Cursor | Warum |
|---|---|---|
| Text-Button, Choice-Button, ComboBox | Hand | klickbares Ziel |
| MacroSixToggle, Custom-Button | Hand | klickbares Ziel |
| Custom-Klickziel (Seiten, Add, Steps, Scope-Modi, Text-Link) | Hand | klickbares Ziel |
| Slider, Knob, LFO-Curve, Fader | Pfeil | Drag-Control |

### 9.2 Hover-Regel

**Hover wird ausschließlich durch den Mauscursor gezeigt** (Pfeil → Zeigefinger).
Buttons, Toggles und Flächen legen dabei **keine graue Füllung** über und ändern
weder Geometrie noch Schriftgröße noch Bedeutung. Nur Pressed-Zustände dürfen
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
| Drag-Control (Slider, Knob, Fader) | Pfeil, kein Hover-Fill | Control bewegt sich |
| Deaktiviert | kein Hover | – |

### 9.3 Deklaration und Audit

Jede eigene interaktive Klasse deklariert ihre Politik einmal im Konstruktor:

```cpp
interaction::declare(*this, interaction::Cursor::Hand,
                     interaction::Hover::None);
```

Erlaubte Werte:

| Cursor | Bedeutung |
|---|---|
| `Arrow` | Drag-Control (Slider, Knob, Fader) |
| `Hand` | klickbares Ziel (Button, Choice, ComboBox, Toggle, Fläche) |

| Hover | Bedeutung |
|---|---|
| `None` | Hover nur über den Cursor (Zeigefinger) |
| `Drag` | Drag-Control, kein Hover-Fill |
| `Underline` | Text-Link |
| `List` | Zeilen-Highlight in offener Dropdown-Liste (Ausnahme) |

**Audit:**

```powershell
KLANGRender.exe --audit-interaction interaction.json
```

Der Audit läuft den Komponentenbaum ab und prüft:

- Standard-Controls (Button, Slider, ComboBox, TextEditor) sind Pfeil, außer
  sie sind ausdrücklich deklariert (klickbare Buttons/Combos: Hand).
- Hover-Fills außerhalb offener Dropdown-Listen sind verboten; Hover zeigt
  sonst nur den Zeigefinger-Cursor (`List` ist die Listen-Ausnahme).
- `Hand` + `Drag` ist ein Widerspruch.
- Jede Pflichtklasse (Toggle, Shape-Icon, Curve, Push-Button, Link, Mod-Slot,
  Add, Page-/Title-Switch, Step-Light, Scope) muss deklariert sein.

Stand 16.12.2026: **133 deklariert, 217 Standard, 164 Hand, Exit 0.**
Zahlen ändern sich mit neuen Controls — der Audit ist die Wahrheit.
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

# Bauen
& $cmake --build "$klang\build" --config Release --target KLANG_VST3
& $cmake --build "$klang\build" --config Release --target KLANGRender

# Reproduzierbare Snapshots (sichert gui-state.json)
pwsh C:\Users\bjoern\Documents\OpenCode\polyMutable\tools\render-snapshots.ps1

# Zielgeometrie messen
python C:\Users\bjoern\Documents\OpenCode\polyMutable\tools\measure_spacing.py `
  C:\Users\bjoern\Documents\OpenCode\polyMutable\docs\assets\klang-spacing-dark.png `
  --expect C:\Users\bjoern\Documents\OpenCode\polyMutable\tools\spacing-expect.json

# Modell und Struktur
python C:\Users\bjoern\Documents\OpenCode\polyMutable\tools\spacing_model.py
& "$klang\build\KLANGRender_artefacts\Release\KLANGRender.exe" `
  --verify-layout C:\Users\bjoern\Documents\OpenCode\polyMutable\tools\spacing-expect.json 0
```

Die Tools liegen im Repo-Stand unter `KLANG/tools` (`measure_spacing.py`,
`spacing_model.py`); die Aufrufe nutzen die synchron gehaltenen Kopien in
`polyMutable/tools`.

**Regeln der Abnahme:**

- Immer `--theme-snapshot` mit explizitem Theme 0/1/2/3.
- `gui-state.json` vorher sichern (macht das Skript).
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
| T9 | **erledigt** | `docs/spacing-acceptance.md`; Hover-Policy in VST/CLAP umgesetzt und abgestimmt, Audit Exit 0 (§9.3) |
| T10 | **erledigt** | Token-Hygiene 16.12.: row*-Tokens real, editorWidth/editorHeight verwendet, columnX abgeleitet, sliderTrackInset/titleRuleY/zeroMarker, 84px-Invariante in spacing_model.py, verify-layout 0–3 + Audit Exit 0 |

**Aktueller Ist-Stand:** Die Zielgeometrie aus §5.3 ist erreicht;
`measure_spacing.py --expect` und `--verify-layout` liefern **Exit 0**.
Der alte Baseline-Stand (14 Abweichungen) ist abgelöst.

**Einzige offene Designentscheidung:** FILTER MODS behält 84 px Luft. Wenn
das stört, braucht es einen Inhaltsbeschluss (z. B. eine dritte Reglerzeile),
keine Höhenänderung. Die 84 px sind seit 16.12.2026 per Invariante in
`spacing_model.py` abgesichert (Slack 70 / Höhe 308).

**Hover-Abnahme:** Die zentrale Policy (§9) ist in VST3 und CLAP umgesetzt
und wurde vom Nutzer in den letzten Sessions im laufenden Editor abgestimmt.
Sie lässt sich nicht über statische Snapshots abnehmen; der Nachweis läuft
über den Interaktions-Audit (§9.3, Exit 0). Das Abnahmeprotokoll liegt unter
`docs/spacing-acceptance.md`.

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
- **Zeilen:** Alle Menüs nutzen dieselbe Schriftgröße wie die übrigen
  Dropdowns (`popupRow`, 13 pt); es gibt keine größere OSC-Modell-Ausnahme
  mehr. Einzeilige Menüs sind `26 px` hoch. Einträge mit Beschreibung (OSC-
  Modell) zeigen darunter eine **einzeilige** Beschreibung in derselben
  Schriftgröße wie der Titel, nur nicht fett und etwas abgedunkelt; die
  zweizeilige Modellzeile ist dafür `36 px` (`presetPopup::twoLineRowH`)
  hoch. Zu lange Beschreibungen werden mit Ellipse abgeschnitten (kein
  Umbruch, keine zweite Zeile).
- **Auswahl:** Nur Zeilen-Wash (`rowHover`) plus Haken als Markierung. Kein
  linker Accent-Balken, keine untere Trennlinie an der ausgewählten Zeile.
- **OSC-Haken:** Sitzt in der ersten (Namens-)Zeile, nicht über die
  Beschreibungszeile gestreckt.
- **Listenränder:** Kein zusätzlicher Abstand oberhalb der ersten oder unterhalb
  der letzten Zeile; die Liste beginnt und endet direkt an der Rahmenkante.

### 14.2 Breite

- **Referenzbreite `W`** wird einmal beim Öffnen bestimmt als Maximum aus:
  Breite der Dropdown-Zeile, breitestem Label der linken Liste (inkl.
  Einrückung/Chevron/Tick-Reserve) und breitestem Label, das in irgendeiner
  rechten Untermenü-Spalte auftreten kann. `W` bleibt während der Session
  konstant.
- **Dropdown-Zeile in einer Sektion:** Gehören `<`/`>`-Step-Buttons zum
  Dropdown (Filter, OSC-Modell), zählen sie zur Referenzbreite dazu.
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

- **Rahmen:** Einheitlich 1-px-`outline` rundum. Kein dickerer schwarzer
  Accent-Strich oben, kein dickerer linker Rand, keine zusätzliche untere
  Trennlinie an der Auswahl.
- **Schatten:** Nur unterhalb des Kastens (kein dunkler Saum an rechter/oberer
  Kante des ersten Listenelements).
- **Scrollbar:** Eckig, Dicke `max(8, 10·s)`, in jedem Theme deutlich sichtbar
  mit sichtbarem Kanal (`scrollTrack`) und Kontrast-Daumen (`scrollThumb`:
  hell auf dunklen Themes, dunkel auf Atari; Ruhe 90 %, Hover/Drag 100 %).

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

### 14.6 Erklär-Tooltips (optional, abschaltbar)

- **Nur Beschreibung, kein Titel:** Die Erklärbox zeigt ausschließlich den
  Beschreibungssatz zum Element. Der Name steht bereits in der Liste bzw. im
  geschlossenen Dropdown — er wird nicht wiederholt. **Kein Dreieck**
  (Sprechblasen-Spitze) an Liste oder Dropdown.
- **Modus A — Hover auf geschlossenem Dropdown:** Nach
  `explanationHoverDelayMs` (500 ms) erscheint die Box **unterhalb** des
  Dropdowns (`explanationHoverGap`); am unteren Fensterrand **oberhalb**
  (Flip). Textquelle ist der Combo-Tooltip des Ankers; die Registrierung
  (`MacroSixEditor::registerExplanationAnchor`) übernimmt den Text und löscht
  den nativen JUCE-Tooltip, damit er nicht doppelt erscheint.
- **Modus B — geöffnete Liste:** Zur markierten (Tastatur) oder gehoverten
  Zeile erscheint die Karte **direkt daneben** (`explanationGap` = 2 px
  Naht, damit die beiden 1-px-Konturen getrennt bleiben), auf **Zeilenhöhe**
  ausgerichtet, vertikal im Fenster geclampt. Am rechten Rand klappt sie
  nach **links** neben das Panel. Klick/Enter übernimmt und schließt alles.
- **Box wie Popup (§14.4):** Füllung `background`, 1-px-`outline` rundum,
  Schatten nur unterhalb (2·s), Schrift `popupRow`. Overlays verschieben
  kein Layout.
- **Breite folgt dem Text, Maß ist die Sektionsspalte (§14.2-Prinzip):**
  Die Box schrumpft auf die gemessene Textlänge (einzeilige Messung inkl.
  Padding) — minimaler Text, minimale Box. Gedeckelt wird sie von der
  Breite der **Sektionsspalte**, in der das Dropdown steht (nicht von der
  Dropdown-Breite selbst: Mod-Matrix-Dropdowns sind schmaler als ihre
  Sektion), und absolut von `explanationCardW`. Längere Texte umbrechen an
  der Kappe, statt als Einzeiler über das Fenster zu ragen (und beim
  Modus-B-Seitenwechsel die Seite flippen zu lassen). Die Höhe folgt der
  Zeilenzahl.
- **Textquelle Modus B:** `BrowserEntry::description`; ein gesetzter
  `BrowserPopup::onEntryExplanation`-Provider überschreibt sie. Leerer Text
  = keine Karte. Die konkreten Wortlaute pflegt eine eigene Text-Session —
  die Mechanik (Anzeige, Flip, Clamp) ist davon unabhängig fertig.
- **Schalter:** GUI OPTIONS → `TOOLTIP EXPLANATIONS` (On/Off), persistiert als
  `explanationsOn` in der `gui-state.json` (Default an), wirkt auf beide Modi.
- **Komponente (Design-Library):** `shared/ui/ExplanationTooltip.h`
  (`ExplanationTip`, `HoverExplanationTipController`, Platzierungshelfer);
  Zahlen in `DesignTokens.h` (`presetPopup::explanation*`).

---

## 15. Änderungsregeln für dieses Dokument

1. Eine neue Regel braucht ein Beispiel und eine Abnahme.
2. Eine neue Ausnahme braucht einen Eintrag in §5.4 und einen Beschluss.
3. Zahlen werden nie hier gepflegt, sondern in `DesignTokens.h`; dieses
   Dokument nennt sie nur zur Orientierung.
4. Abstände werden immer auf sichtbare Kanten bezogen (P7), nie auf
   Component-Bounds.
5. Wenn Code und Dokument abweichen, ist der Code falsch oder das Dokument
   veraltet — beides wird sofort korrigiert, nicht ignoriert.

**Merksatz:** Das Dokument erklärt, *warum* eine Kante dort ist. Der Code
sagt, *wo* sie ist. Die Messung sagt, *ob* sie stimmt.
