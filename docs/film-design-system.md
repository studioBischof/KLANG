# KLANG Film-Theme — Designsystem

Stand: 28.12.2026. Verbindliche Regeln für das Film-Theme (2D-Film-Look) in
KLANG (Film-only seit 1.7.0; früher Test-VST `KLANG-Film`). Quelle ist der Prototyp (`KLANGPrototype`,
`docs/feel-prototype-design-system.md` im feel-prototype-Worktree); die
Werte hier sind die am VST verifizierten Umsetzungen inkl. aller Korrekturen
aus der Sektion-für-Sektion-Abnahme. Bei Widersprüchen zu diesem Dokument
gilt dieses Dokument für die VST-Umsetzung; der Prototyp bleibt die
gestalterische Vorlage.

## 1. Grundhaltung

- **Strict 2D Film Look:** Eckenradius 0, keine Schatten/Bevels/Verläufe auf
  Panels oder Controls. Verläufe nur in Datendisplays (Kurvenflächen).
- **Flach und randlos, wo es geht:** Sektionen sind flache Farbflächen ohne
  Rahmen. Rahmen/Hairlines nur für:
  - gerahmte Buttons/Segmente (einheitlich 1,0 px, s. §8),
  - Displays (1 px, 30 % Ink) – **Ausnahme SCOPE: gar keine Linie**,
  - Sheets (1 px, 28 % Weiß, nur Master-FX-Sheet; Settings-Sheet randlos).
- Titelleiste, offene Dropdown-Listen, Tooltips: kein Rahmen. Hover nur über
  Füll-Highlights (8 % Weiß, gedrückt 16 %).
- **Schrift immer Großbuchstaben** für Labels, Titel, Buttons, Captions.
  Werte/Readouts und Beschreibungstexte behalten ihre Schreibweise.
- **Minimum Schriftgröße: 14 px.** Einzige Ausnahmen sind die nativen
  Prototyp-Werte der Titelleiste (s. §4) – die sind bereits ≥ 14 px.

## 2. Leinwand & Spaltenlogik

| Token | Wert |
|---|---|
| Canvas (Film) | **1388 × 748** (Prototyp-Leinwand 1:1; feste Proportion 1388:748 beim Skalieren, keine Dehnung) |
| Canvas (übrige Themes) | 1220 × 696 (V05, unverändert) |
| Außenmargin | 24 px |
| Titelleiste | 64 px (y = 0..64), Hairline bei y = 64 |
| Panel-Start | y = 76 (12 px unter der Hairline) |
| Panel-Ende | y = 724 (24 px Unterrand = Außenmargin wie links/rechts). Die Leinwand behält beim Fensterskalieren ihre Proportion 1388:748 (Bounds-Constrainer), keine Dehnung der Sektionen. |
| Spalten | 5 × **260 px**, Gap **10 px**, Margin 24 |
| Panel-Padding | **16 px auf allen Seiten** |

Spaltenbelegung (oben/unten) und Höhen:

| Spalte | Oben | Unten |
|---|---|---|
| 1 | BRAIDS/PLAITS (448) | SCOPE (190) |
| 2 | FILTER (350) | FILTER MODS (288) |
| 3 | FILTER ENVELOPE / AUX ENVELOPE (350) | LFO (288) |
| 4 | AMP ENVELOPE / SEQUENCER (350) | MOD MATRIX (288) |
| 5 | VOICES (448) | AMP (190) |

Regeln:

- Panels füllen ihre Spalte exakt; kein Außenabstand zwischen Panel und
  Spaltenkante. Alle Spalten enden bei y = 724.
- Die letzte Zeile jeder Sektion endet **16 px über dem Panelboden**;
  Sektionslayouts werden an den echten Frame-Bounds verankert (niemals an
  JSON-Nodehöhen, die noch aus dem V05-Raster stammen können).
- Innerhalb einer Sektion: Headerzeile 20 px hoch bei y = PanelTop + 16.
  Abstände zwischen Blöcken richten sich nach der Vorlage der jeweiligen
  Sektion (Dokumentation je Sektion in §11), nicht nach dem V05-Raster.
- Beim Wechsel ins Film-Theme wird das Editorfenster auf 1388 × 748 gesetzt
  (zurück auf 1220 × 696 beim Verlassen, nur aus der exakten Design-Größe).

## 3. Farben

| Token | Wert | Verwendung |
|---|---|---|
| `bg` | `#141517` | Canvas, Gutter, Scrim-Basis |
| `heroPanel` | `#AC2F25` | OSC, FILTER, Envelopes, VOICES, Master-FX-Kopfband |
| `heroWell` | `#95251D` | Displays auf Rot |
| `sidePanel` | `#74777C` | SCOPE, FILTER MODS, LFO, MOD MATRIX, AMP, Settings-Sheet |
| `sideWell` | `#5E6166` | Displays auf Grau |
| `textPrimary` | `#F5F2ED` | Primäre Ink (Titel, Werte) |
| `textLabel` | 90 % Weiß | Labels |
| `textMuted` | 60 % Weiß | Sekundäre Labels |
| `track` | 30 % Schwarz | Slider-Groove (inaktive Spur) |
| Hairlines | 20 % Weiß | Trenner in Sektionen |
| Display-Rahmen | 30 % Weiß | Nur Filter/Envelope-Displays |
| `openList` | `#242122` | Offene Dropdown-Listen, Tooltip-Sheets (ohne Rahmen) |
| `menuSurface` | `#1D2024` | Master-FX-Sheet (1 px Hairline 28 %) |
| `logoRed` | `#C34444` | Wellenlogo |
| `stageButtonActive` | `#5C5F64` | Aktive FX-Stage in der Titelleiste |

Alle Farben als `klangtheme::film`-Tokens (`shared/film/KlangThemeFamily.h`); keine
Farb-Literale in Controls.

## 4. Typografie

Eingebettet: **IBM Plex Sans** (Regular/Medium/SemiBold) für Texte,
**Chakra Petch SemiBold** für Zahlen/Werte.

| Größe | Font | Verwendung |
|---|---|---|
| 26 px SemiBold, Tracking 0,01 | IBM Plex | KLANG-Wortmarke |
| 20 px SemiBold | IBM Plex | Preset-Name (Titelleiste) |
| **16 px SemiBold, Tracking 0,08** | IBM Plex | **Alle Sektionstitel**, Titel-Dropdowns, hervorgehobene Titelwerte (OSC-Modell, LFO-Wave, Filtertyp), Overlay-Titel |
| 16 px SemiBold | Chakra Petch | Center-Readouts kurz (< 3 Zeichen) |
| 15,5 px SemiBold | Chakra Petch | Alle Regel-/Slider-Werte, Master-Volume, ER-Mix |
| 14 px Regular | IBM Plex | Beschreibungen, normale Dropdown-Werte, Tooltip-Body, offene Listen |
| 14 px Medium | IBM Plex | Labels/Captions (Knobs Tracking 0,02; Makro-/Noise-Zeilen 0,10), Buttons |
| 14 px SemiBold | IBM Plex | Aktive Segmente, ausgewählte Listeneinträge |
| 12,5 px SemiBold | Chakra Petch | Center-Readouts mit ≥ 3 Zeichen (z. B. `-12`) |

Regeln:

- **Sektionstitel sind immer 16 px SemiBold** – keine Kompression
  (kein Horizontal-Scale), keine andere Größe. Statische Titel haben
  **keinen** Unterstrich; nur Dropdowns sind unterstrichen.
- **Unterstrichene Dropdowns:** exakt Textbreite (nie Überstand links oder
  rechts), Titelzeilen 1,6 px bei `bottom - 3`; normale Wert-Dropdowns
  2 px bei `centreY + 8` (Alpha `film::alpha::underline` = 0,48). Text,
  Unterstrich und Hover-Pfeile basieren auf **demselben** gefitteten
  Glyphen-Layout (`film::dropdown::layoutValueText` in `KlangTheme.h`).
- **JUCE-Label-Inset:** `juce::Label` zeichnet Glyphen ~5 px rechts der
  Bounds und hat Default-Border `{1,5,1,5}`. Film-ComboBoxen malen Text,
  Unterstrich und Pfeile deshalb selbst; das interne JUCE-Label ist im
  Film-Theme immer ausgeblendet (`positionComboBoxText` → unsichtbar).
  Wert-Captions (z. B. `COMPENSATION`, `ENV MODE`) setzen Border 0 und
  stehen auf derselben Content-Kante wie ihr Wert. Andere Film-Zeilenlabels
  stehen bei `x - 5`, damit die Glyphen bündig (Content + ~1 px Bearing) mit
  den Titeln stehen; Ausnahme: Labels mit explizitem Border 0
  (OSC-Beschreibung) **nicht** verschieben.
- Werte stehen bei Knobs in der unteren Caption-Zeile (ersetzen das Label,
  gleiche Grundlinie), bei Makro-Slidern daneben oder als Ersatz, bei
  den Noise-Dropdowns (Farb-/Filterform-Titelzeile) dahinter, sonst
  zentriert als Ersatz über dem jeweiligen Slider (Dropdown wird während
  des Ziehens ausgeblendet, wie bei den Makro-Titeln). Kein `+` bei Center-Readouts;
  Vorzeichen nur wo fachlich nötig (TRIM, bipolare Prozentwerte).

## 5. Abstände & Ausrichtung

- **Sektionstitel-Regel:** 20-px-Header-Rechteck bei **y = 16** (Textmitte 26),
  Titel-Dropdown-Unterstrich bei `bottom - 3` (33..34,6). Erste Grafik
  (FILTER/ADSR) beginnt bei **y = 50** (14 px unter der Header-Unterkante),
  übrige Sektionen bei **y = 44**. Gilt für alle Segmente.
- Panel-Padding **16 px** rundum; alle Labels linksbündig am Content-Rand
  oder unter ihrem Control zentriert (Feldlabels links, Knob-Captions
  zentriert).
- **Labels stehen über/unter dem Control, nie daneben versetzt**
  (Slider-Labels direkt über der Spur, eingerückte Spur s. §7).
- Vertikale Zentrierung von Blöcken in der Restfläche ist gewollt
  (z. B. AMP, FILTER MODS); Abstände zwischen Blöcken gleichmäßig verteilen
  oder an der Vorlage der Sektion ausrichten (§11).
- Mehrspaltige Knob-Reihen nutzen gleiche Spaltenbreiten `contentWidth / n`
  mit zentrierten Knobs.
- **Gestapelte Knob-Reihen (Designregel):** Der freie Platz zwischen dem
  Block darüber (z. B. dem Modus-Toggle) und dem Panelboden wird gleichmäßig
  auf die Abstände **über der ersten Zeile, zwischen den Zeilen und unter der
  letzten Zeile** verteilt – gemessen an der sichtbaren Reglergeometrie
  (Kreisoberkante bis Caption-Unterkante, 42 + 6 + 14 = 62 px), bei
  mindestens **24 px** (space::xl) je Abstand (z. B. FILTER MODS: ~31/31/30
  px oben/mitte/unten).
- **Tokens & Builder-Helfer:** Die 4-px-Skala liegt als `film::space`
  (`xxs` 4, `xs` 8, `sm` 12, `md` 16, `lg` 20, `xl` 24, `xxl` 32) bereit;
  Sektionsmaße (Header 20, Graph-Top 50, Default-Top 44, Graph 140,
  BlockGap 10, RowGap 8, Panel-Padding 16, Button 26, Control 28,
  Overlay-Padding 24/32, Content-Inset 28, MinHit 32) stehen in
  `film::layout`. Neue Layouts nutzen `shared/core/ui/FilmLayout.h`:
  `filmHeaderRow`, `filmRow`, `filmPlaceKnobs`, `filmPlaceLabelValueRow`,
  `filmPlaceSegmented`, `filmDivider` und `filmHitBounds`.

## 6. Drehregler

Geometrie (NeuerLookKnob): 270°-Sweep (135°/405°), Rim und Wertbogen
als **Ringsektoren mit radialen Endflächen** im Winkel des Sweeps/Werts
(kein horizontaler Clip-Schnitt), dünner Rim **1,5 px** (62 % Ink),
Wertbogen **3,2 px**, Marker **2,4 px** rund. ER-Mix (Titelleiste, Ø 20):

| Durchmesser | Wo |
|---|---|
| 36 px | AMP klein (`VEL > AMP`, `LFO1 > AMP`) |
| **42 px** | Standard (Tuning, Filter, ADSR, Filter Mods, Voices, Master-FX-Overlay) |
| 48 px | LFO (Rate/Delay/In/Out), AMP `VOLUME` |

- Caption: 14 px Medium uppercase, zentriert unter dem Regler.
  **Caption-Abstand (Designregel):** Zwischen Außenkante des Reglerkreises
  und Oberkante der Caption-Fläche liegen einheitlich **6 px** – unabhängig
  von der Zellenhöhe und in Sektionen wie Overlays gleich. Zweizeilig nur wo
  nötig (PAN/SPREAD): die erste Zeile liegt auf derselben Höhe wie
  einzeilige Captions, die zweite Zeile darunter.
- Wert beim Regeln ersetzt die Caption (15,5 px Chakra). Die zweizeilige
  PAN/SPREAD-Caption ragt unter die Knob-Bounds; wechselt sie auf den
  einzeiligen Wert, wird die ganze Label-Fläche (inkl. Eltern-Repaint)
  geleert, damit die zweite Zeile (`SPREAD`) nicht stehen bleibt.
- Center-Readout (`COARSE`, `FINE`, `VOICES`, `UNISON`, `BEND`): Wert in
  der Kreismitte, 16 px (12,5 px ab 3 Zeichen), nur bei Werten außerhalb des
  Neutralzustands (VOICES/UNISON `1`, COARSE/FINE/BEND `0`); am Neutralwert
  bleibt der Marker gedimmt, der Wert wird ausgeblendet. Die Markierung
  dieser Center-Readout-Knobs ist kürzer (`0,72 R–0,92 R` statt
  `0,48 R–0,84 R`), damit die Mitte mehr Platz hat; übrige Film-Knobs
  behalten die lange Markierung. TRIM hat keinen Center-Readout.
  PAN/SPREAD zeigt seinen Wert nur beim Regeln in der Mitte.
  Modellbeschreibung im OSC-Panel: bricht der Text auf zwei Zeilen, bleibt
  nie ein einzelnes Wort (Waise) in Zeile 2 – `preventWidowLine` zieht das
  letzte Wort der ersten Zeile mit herunter (z. B. „... with / hard sync“).
- Interaktion: vertikal ziehen (180 px Travel), Shift/Rechte Taste 5×
  feiner, Mausrad 0,25 Schritte, Doppelklick = Default, Wert-Flash 850 ms.
  **Pfeiltasten im Hover:** Dropdowns schrittet links/rechts bzw. hoch/runter
  durch (wie im fokussierten Zustand); Toggles/Segmentzellen wechseln ihren
  Zustand (Segmentgruppen zur Nachbarzelle); Slider/Drehregler justieren
  fein (Rechts/Hoch +, Links/Runter −, ca. 0,1 % Proportion, mindestens ein
  Display-Snap-Schritt). Der Fokus wird nur geliehen, wenn das Editor-Peer
  bereits Fensterfokus hat; offene Listen/Dialoge und Textfelder bleiben
  unangetastet.

## 7. Slider

- Track **3 px**, Thumb **4 × 16 px**, Farbe Ink; bipolar ab Mitte gefüllt.
- **Die Spur ist um den Thumb-Radius eingerückt** (9 px vom
  Component-Rand; JUCE-Slider-Layout **ohne** FullWidthTrack). Dadurch ist
  der Thumb auch an den Enden voll sichtbar (4 px, nicht angeschnitten).
- Wert: 15,5 px Chakra (Makros/Center-Readouts s. §4/§6).
- **Wertanzeige horizontaler Slider beim Regeln (Regel für alle Slider):**
  1. Bevorzugt: Wert **rechts oben neben dem Label** in derselben Zeile
     anzeigen, solange Label + Wert in die Zeile passen (Label bleibt
     sichtbar, z. B. `AUX OSCILLATOR 0.66`).
  2. Sonst: Label ausblenden und den Wert **mittig über dem Slider**
     anzeigen (Centred-Transient).
  3. Sonst (kein Label vorhanden oder keine Zeile darüber): Wert **mittig
     unter dem Slider** (z. B. Mod-Matrix `AMOUNT`).

## 8. Buttons, Segmente, Chips

- **Gerahmte Segmente/Chips:** Höhe **26 px** (SCOPE-Segment 22 px als
  Ausnahme in der 20-px-Headerzeile). **Ein einheitlicher Rahmen** um die
  ganze Gruppe: `film::frame::thickness` = **1,0 px** (42 % Ink),
  `film::frame::inset` = **0,5 px**, Trennlinien zwischen den Zellen in
  derselben Stärke und Farbe – keine Doppel-Linien durch Einzelrahmen. Aktiv:
  20 % Weiß-Füllung (`film::alpha::activeFill`) + SemiBold-Text; inaktiv:
  Regular-Text bei 82 % Alpha; Hover +8 %, Pressed +16 %. Ecken 0.
  Einzelne gerahmte Buttons und Segmentgruppen nutzen denselben Helfer
  (`klangtheme::paintFilmFramedControlBackground` /
  `paintFilmSegmentedCell` in `KlangLookAndFeel.h`).
  **Toggle-/Segment-Buttons einheitlich 26 px** in allen Sektionen, im
  Master-FX-Overlay (Auto Gain / Sync / IPS Speed / Close) und im
  GUI-Options-Overlay (inkl. Theme-/Value-Labels-/Animations-Toggles;
  24 virt. px im 660-px-Overlay = ~26 px im Film-Canvas); ebenso
  Tutorial-Buttons und Preset-Dialog-Buttons im Film. **Einzige
  Ausnahmen:** Titelleisten-Zeile (inkl. Master-FX-Kopfband-Stages)
  28 px und SCOPE-Segment 22 px.
- **Rahmenlose Titelleisten-Controls:** Zeilenhöhe 28 px, Hover 8 %,
  Press 16 % Weiß-Fill, kein Rahmen auch bei Hover. Aktive FX-Stages
  `ER`/`COMP`/`TAPE`: **20 % Weiß-Füllung** (pressed 26 %) + SemiBold.
  `SAVE`/`SAVE AS`: gleiche Füllung (#5C5F64) **nur bei Hover/Press**,
  SemiBold-Text wie die FX-Stages. Auch **inaktive** Pfeil-Buttons (z. B.
  `REDO` ohne Redo-Historie in Titelleiste und Master-FX-Overlay) zeigen im
  Hover die 8-%-Wash-Fläche; der Pfeil selbst bleibt gedimmt (32 %).
- **Overlay-Textbuttons** (`CLOSE`, `RESCAN FOLDER`, `OPEN FOLDER`):
  26 px hoch, 1,0-px-Rahmen (42 %), Text 14 px Medium.
- **Disabled-Kontrast (Film):** deaktivierte Texte/Captions zeichnen mit
  42–50 % Weiß (`film::state::disabledTextMin` / `disabledTextMax`),
  deaktivierte Icons/Pfeile mit 32 % (`film::state::disabledIcon`). Aktive
  gesteuerte Controls fallen nie unter den Textwert; der Fokusrahmen
  (Tab-Fokus, `film::state::focusVisible` = 82 %) bleibt den Textwerten
  vorbehalten.
- **Hit-Bounds:** Interaktive Ziele zielen auf mindestens 32 × 32 px
  (`film::layout::minHitSize`, `filmHitBounds`). Die optische Höhe bleibt
  tokenisiert (Buttons 26, Zeilen 28, Header 20); wo sichtbare Körper
  kleiner sind (4 × 16 Mod-Matrix-Balken, 16-px-Dropdown-Pfeilzonen),
  erweitert der umgebende Zeilen-/Trefferbereich die Fläche, statt das
  Control optisch zu vergrößern. Neue Module planen ihre Trefferflächen
  von vornherein mit ≥ 32 px und dokumentieren Ausnahmen.
- **Tastatur-Fokus (pruefbar):** Tab/Shift+Tab wandert durch alle sichtbaren
  Controls in visueller Reihenfolge (inkl. Custom-Controls, Graphen, Add-Row
  und Overlay-Controls); der 2-px-Fokusrahmen (`film::state::focusVisible`)
  erscheint nur nach Tastatur-Navigation und verschwindet bei Mausklick/Esc.
  Pfeiltasten justieren/schalten, Enter/Space aktiviert (Drehen, Oeffnen,
  Umschalten, Graphen-Segment). Solange ein Overlay/Dialog/eine offene Liste
  sichtbar ist, bleibt der Fokus darin gefangen (`--audit-interaction` prueft
  Tab-Reihenfolge, Overlay-Fallen, Aktivierung und A11y-Labels headless).
- **Accessibility-Beschriftungen:** Jedes Custom-Control traegt einen
  dynamischen Titel und eine kurze Beschreibung sowie Wert/Checked-Zustand
  (`shared/core/ui/UiAccessibility.h`, `createAccessibilityHandler`);
  Standard-Controls/JUCE-Buttons liefern ihre Texte. Slider/Knobs/Chooser
  melden ihren aktuellen formatierten Wert, Schalter ihren Toggle-Zustand.
- Alle Zustaende nur ueber Fuellung; keine dauerhafte Fokus-Outline (Ausnahme: der Tastatur-Fokusrahmen oben); Ecken immer 0.
- **Mauszeiger:** Alle Drag-Controls (horizontale Slider, Drehregler,
  vertikale Fader) zeigen den Standard-Mauspfeil (`NormalCursor`), keine
  eigenen Richtungssymbole. Klickbare Flächen und Hover-Ziele wechseln
  weiterhin auf den Zeigefinger (`PointingHandCursor`).

## 9. Dropdowns

| Typ | Schrift | Unterstrich |
|---|---|---|
| Titel-Dropdown (Sektionstitel) | 16 SemiBold uppercase | 1,6 px, `bottom - 3`, Textbreite |
| Hervorgehobener Titelwert (OSC-Modell, LFO-Wave) | 16 SemiBold uppercase | 1,6 px, `bottom - 3`, Textbreite |
| Normaler Wert in Sektion | 14 Regular | 2 px, `centreY + 8`, exakt Text-Inkbreite |
| Preset (Titelleiste) | 20 SemiBold uppercase | 1,6 px direkt unter der Schrift |

**Klick-Logik (gilt für alle Dropdowns):**

- **≤ 2 Einträge:** Klick auf den Text **zykliert/toggelt direkt** (keine
  Liste wird geöffnet; Prototyp `NeuerLookDropdown`).
- **≥ 3 Einträge:** Klick auf den Text öffnet die Liste.
- **Hover-Pfeile allgemein:** gefüllte, rahmenlose Dreiecke (7 × 9,2 px,
  Spitze in Pfeilrichtung) erscheinen nur, solange der Zeiger über dem
  Dropdown/der Titelzeile steht. **Alle** Dropdowns und Dropdown-Titel
  (Filtertyp, Filter-Envelope-/Amp-Envelope-Titel, OSC-Familie,
  OSC-Modellwert und die rahmenlosen Wert-Dropdowns inkl. LFO Shape,
  Mod-Matrix Quelle/Ziel) zeigen dasselbe Bild: ein Dreieck **links** und
  eines **rechts** neben dem aktuellen Text, jeweils 8 px von der
  Textkante (`film::arrow::textGap`; Zeichnen über
  `film::arrow::drawFlanking`). Die Pfeile wandern mit der Breite des
  aktuellen Textes (kein fixes Zellenraster mehr).
- **Klickzonen der Pfeile:** je Seite 16 px neben der Textkante
  (`film::arrow::hitReach = 2 × textGap`, `film::arrow::hitDirection`):
  links = vorheriger Eintrag, rechts = nächster Eintrag. Ein Klick auf den
  Text selbst behält seine eigene Aktion (Liste öffnen bzw. bei ≤ 3
  Einträgen direkt zyklen). Es gibt keine externen Pfeil-Buttons und keine
  median-/breitestenbasierten Anker mehr.
- **Filter-/Env-Wertzeilen (einzeilig):** `COMP` links, rechts auf gleicher
  Höhe (28-px-Zeile, Abstand 34 px unter den Knobs) das Wert-Dropdown; alle Filter-Subtyp- und Env-Mode-Zeilen
  nutzen diese Inline-Form mit gemessener Labelbreite. LP-Vintage-Ladder-
  Werte gekürzt auf `TYPE 1 COMP. (CPU)`, `TYPE 2 COMP.`, `TYPE 3 COMP.`,
  `TYPE 1 (CPU)`, `TYPE 2`, `TYPE 3` (nur Type 1 markiert CPU-lastig);
  Cascade-LP `DRIVEN COMPENSATED` → `DRIVEN COMP.`. Env Mode (`ENV MODE`,
  Filter/Aux/Amp) passt mit `ANALOG/DIGITAL FAST/SLOW` (~17 px Reserve).
- **Rahmenlose Wert-Dropdowns** (Env Mode, LFO Shape, Mod-Matrix-Quelle/-ziel):
  Text linksbündig an der Content-Kante, 14 px Regular. Die Wertzeile erhält
  links `film::listLayout::valueArrowRoom` (12 px) Platz für das linke Dreieck;
  der Section-Builder erweitert die Komponente dafür nach links in das
  Panel-Padding (`filmLeftBleed`), ohne die Text-/Caption-Position zu
  verschieben. Der Unterstrich läuft exakt über die Ink-Breite des gemalten
  Textes (2 px, `centreY + 8`), die Pfeile flankieren diesen Text. Der
  ComboBox-Text wird im Film-Theme direkt im LookAndFeel gemalt (gleiches
  Glyphen-Layout wie Trefferzonen). Offene Listen folgen der allgemeinen
  Dropdown-Breitenregel (mindestens halbe Sektion, sonst längster Eintrag).
- **Allgemeine Dropdown-Breitenregel (Film):** Jede Listenebene ist
  **mindestens halb so breit wie eine Sektion** (`film::dropdown::minColumnWidth`
  = 130 px bei 260-px-Sektion, skaliert), darüber entscheidet die Länge des
  längsten Eintrags der jeweiligen Liste (bis ~24 Zeichen). **Ordnerhierarchie
  (alle Dropdowns):** Jeder geöffnete Unterordner öffnet eine weitere Spalte
  rechts daneben (kaskadierend, nicht ersetzend); Root-Spalte und jede
  Unterordner-Spalte werden **getrennt** gemessen und nutzen ihre eigene
  gemessene Breite (nicht die der Root-Liste oder des breitesten Ordners im
  Baum; z. B. bleibt ein kurzes Untermenü wie HP K35 / LP K35 bei der
  Mindestbreite 130 px). Die neue Spalte beginnt vertikal genau an der
  **Oberkante der Ordnerzeile**, aus der sie geöffnet wurde (in der
  vorherigen Spalte, im Menübereich geklemmt), nicht am Menü-Anfang; das gilt
  für Preset-, Filter-, Modell-, IR-, Mod-Matrix- und Wert-Dropdowns
  (`BrowserPopup::hierarchicalColumnsAtPointer`). Film-Listen nutzen immer die
  Editor-Skalierung (nicht die Ankerhöhe), damit z. B. die LFO-Shape-Liste
  dieselbe Schriftgröße hat wie alle anderen Dropdowns. Die Position der
  Unterordner-Spalte wird nach dem eventuellen Scrollen der Elternspalte
  gesetzt und beim Hover auf eine bereits offene Ordnerzeile erneut
  angewandt, sodass sie beim Zeilenwechsel mitwandert; reicht der Platz
  unter der Zeile nicht für die volle Spaltenhöhe, wird sie an die
  Unterkante des Menübereichs geklemmt (nie über den Menü-Anfang hinaus).
- **Pfeil-Raum (Standardregel für alle Film-Wert-Dropdowns):** Jedes
  Wert-Dropdown reserviert links `film::listLayout::valueArrowRoom` (12 px)
  über `filmTextLeftInset`, damit Text, Unterstrich und beide Hover-Pfeile
  (je 8 px neben der Textkante) vollständig innerhalb der Control-Bounds
  liegen; ohne diesen Inset wird der linke Zurück-Pfeil am linken Rand
  abgeschnitten. Der Inset ist der **Default** im Film-Layout von
  `MacroSixChoice` (`filmLeftBleed` fällt auf `valueArrowRoom` zurück, wenn
  nichts gesetzt ist) – er gilt damit auch für manuell platzierte
  Dropdowns, nicht nur für die vom Section-Builder nach links erweiterten.
  Wer ein Dropdown manuell setzt, muss die Reserve in seine Bounds
  einrechnen (Feld um 12 px nach links ziehen bzw. verbreitern); Text und
  Caption bleiben dabei bündig auf der Content-Kante. Die Pfeilzonen
  schreiten links zurück / rechts vor (`PresetComboBox`-Logik mit
  `arrow::hitDirectionWithLeftArrow`, `ModelComboBox` analog). Die Breite
  wird so bemessen, dass Text + 12 px links + Pfeilzone rechts hineinpassen;
  kurze Wert-Dropdowns bleiben kompakt und werden nicht über die
  Sektionsbreite gezogen.
- **Allgemeine Dropdown-Höhenregel (Film):** Jede offene Liste ist in der
  Höhe auf `presetPopup::panelMaxH` **470 px** begrenzt und wird bei mehr
  Einträgen scrollbar; sie nimmt **nie die volle Fenster-/Bildschirmhöhe**
  ein. Das gilt auch für native Popup-Menüs, etwa die ComboBox-Listen in den
  GUI-Optionen (MIDI-Kanal, MIDI-CC 0..127); lange Listen scrollen innerhalb
  der 470-px-Grenze.
- **Preset-Titel (Titelleiste):** behalten ihre Dreiecke um den Text
  (±11 px) wie in §10.
- **Öffnungsposition horizontal (Designregel für alle Dropdowns):** Das
  Dropdown-Fenster beginnt mit seiner linken Kante bündig dort, wo der
  erste Buchstabe des Feldes beginnt, aus dem es geöffnet wird (linke
  Glyph-Kante). Keine Verschiebung nach links vor den Text (die frühere
  −8-px-Verschiebung entfällt). Konkret: Titel-Dropdown ab Panel-x + 16
  (Textrand), Preset-Titel ab Feld-x + 18, OSC-Modellwert rechtsbündig ab
  der berechneten Textkante, rahmenlose Wert-Dropdowns ab ihrer Textkante
  (Content-Kante, `filmTextLeftInset`). **Breite der Listen:** Es gilt die
  allgemeine Dropdown-Breitenregel (mindestens halbe Sektion = 130 px,
  darüber der längste Eintrag der jeweiligen Liste; siehe oben), nicht mehr
  die feste Panelbreite 228 px. Das interne Zeilen-Padding der Liste bleibt
  bestehen; nur die Canvas-Klemmung darf das Fenster bei Platzmangel nach
  links schieben.
- Offene Listen: `#242122` ohne Rahmen, direkt (3 px) unter dem Feld; im
  Canvas geklemmt. **Breite nach
  gemessenem längstem Eintrag, gedeckelt auf ~24 Zeichen** Row-Text
  (Preset-/Modell-Spalten, s. u.) – kurze Listen bleiben schmal statt
  bis zur Ankerbreite zu wachsen. **Aktueller Pfad (Designregel für alle
  Dropdown-Listen):** Der Pfad bis zum aktuell ausgewählten Listeneintrag
  – alle offenen Ordnerzeilen der Hierarchie links davon und der
  ausgewählte Eintrag selbst (auch in flachen Listen) – ist dauerhaft mit
  der **Highlight Color** hinterlegt (`roles::rowHover()`, 16 % Alpha; wie
  im Alt-Theme). Die Auswahl trägt zusätzlich weißen Markerbalken +
  SemiBold-Text. **Hover** legt auf jeder Zeile unter dem Mauszeiger
  zusätzlich den 14-%-Weiß-Wash an – auch auf Pfadzeilen einschließlich des
  ausgewählten Eintrags. Ordnerzeilen ohne Pfad sind nie dauerhaft grau;
  der Ordner, der das aktuelle Preset enthält (oder offen ist), gehört
  zum Pfad und trägt links ebenfalls den weißen Balken. Ordner öffnen beim
  Hovern ihre Unterordner-Spalte rechts daneben, beginnend an der Oberkante
  der gehoverten Ordnerzeile; ein anderer Ordner in derselben Spalte ersetzt
  den weiteren Pfad ab dieser Spalte.
  Ausnahme Modell-/Preset-Listen (zweizeilig Name + Beschreibung):
  größerer Satz (Name 18 px SemiBold, Beschreibung 17 px eine Stufe
  dunkler, Zeile 48 px (Modell) / 54 px (Preset-Browser), Gruppen-
  überschriften 18 px in 40-px-Zeilen mit Luft darüber), Markerbalken
  **weiß über die volle Zeilenhähe**. Tooltip mit der Vollbeschreibung
  erscheint nur, wenn die Beschreibung in der Zeile abgeschnitten ist.
  **Aller Listentext ist Weiß** (Beschreibungen eine Stufe dunkler);
  Titel über Beschreibungstexten sind **grundsätzlich SemiBold** – die
  aktuelle Auswahl erkennt man allein am Markerbalken.
- **Rahmenlose Panel-Dropdowns** (Env Mode, LFO Shape,
  Mod-Matrix-Quelle/-Ziel): Text linksbündig an der Sektions-Content-Kante,
  14 px Regular, 2-px-Unterstrich exakt in Text-Ink-Breite bei
  `centreY + 8` (aus demselben Glyphen-Layout wie der Text). Hover-Pfeile
  flankieren den Text (links zurück, rechts vor, `film::arrow`), nur bei
  Hover über die Dropdown-Zeile. Trefferzonen und Klicklogik liegen im
  Dropdown selbst (keine externen Pfeil-Buttons mit negativen Bounds).
- **Preset-Titel in der Titelleiste:** festes Budget für **24 Zeichen**;
  darüber wird mit `...` gekürzt, der Hover-Tooltip zeigt den vollen
  Namen (fett, weiß, Großbuchstaben) über der Beschreibung. Liste öffnet
  2 px unter dem Feld und linksbündig ab dem ersten Buchstaben des
  Preset-Titels; im Canvas geklemmt.
  Ausnahme Modell-/Preset-Listen (zweizeilig Name + Beschreibung):
  größerer Satz (Name 16 px, Beschreibung 15 px, Zeile 42 px), Markerbalken
  **weiß über die volle Zeilenhöhe** (Name + Beschreibung). Tooltip mit der
  Vollbeschreibung erscheint nur, wenn die Beschreibung in der Zeile
  abgeschnitten ist. **Aller Listentext ist Weiß** (Beschreibungen eine
  Stufe dunkler); Titel über Beschreibungstexten sind **grundsätzlich
  SemiBold** – die aktuelle Auswahl erkennt man allein am Markerbalken.
- **Glow/Halo:** Um die offene Liste liegt ein weicher warmer Halo
  (26 px Radius, `#FFF4E4`, Smoothstep-Abfall; Prototyp: lokaler Blur +
  Warm-Glow im Postprocess, Stärke 0,90 × DROPDOWN-GLOW-Faktor, Fade
  140 ms). Im VST wird der Halo als 2D-Federung um die In-Canvas-Listen
  gezeichnet (Modell-Liste + BrowserPopup); der Blur-Anteil des
  Prototyp-Postprocess ist für native Popup-Fenster nicht replizierbar.
  Kein globales Abdunkeln (Scrim) hinter Film-Listen. Zusätzlich zeichnet
  `BrowserPopup::paint` ohne weißen Rahmen einen dezenten warm-weißen Glow
  direkt um jede offene Liste (12 mehrschichtige weiche Außenringe, Stärke
  aus `film::dropdown::glow` = 0,50), der auch im CPU-Pfad und in Snapshots
  sichtbar ist.
- Komplexe Listen (Preset-/Modell-Browser mit Ordnerhierarchie) behalten
  ihre Funktion, nutzen aber dieselbe Film-Optik: dunkles Sheet ohne
  Rahmen/Schatten, weiße Auswahlmarke, Pfad-Highlight in der Highlight
  Color, Hover 14 % (auch auf der aktuell ausgewählten Zeile); die
  Film-Modellliste (`FilmModelListOverlay`) tint den ausgewählten Eintrag
  ebenfalls dauerhaft mit der Highlight Color.

Umgesetzte Listen bisher: OSC-Modell (Film-Liste unter dem Modellfeld,
familiengefiltert, scrollbar). Übrige-native Popups folgen je Sektion.

Die OSC-Modell-Liste folgt der klassischen KLANG-Modellmenü-Logik:
Einträge sind nach Modellart gruppiert mit Überschrift pro Gruppe
(z. B. `ANALOG & SYNC`); jede Zeile zeigt unter dem Modellnamen die
Beschreibung einzeilig (gekappt), die **volle Beschreibung** (inkl.
Herkunft) erscheint im Tooltip neben der Zeile. Breite nach längstem
Eintrag, **maximal zwei Spalten (530 px)**; Höhe **maximal 470 px**
 (scrollbar), nie die volle Fensterhöhe.

### Tooltip-Policy (Film)

- **Zweck:** Tooltips/Tooltip-Karten erklären nur, was nicht dauerhaft in
  der Fläche lesbar ist – gekürzte Texte, Abkürzungen oder
  Parameterbeschreibungen. Keine generischen Handlungs-Hinweise (z. B.
  nicht “Load preset”), keine doppelten Titel, keine Tooltips auf
  vollständig sichtbarem Text.
- **Control-Beschreibungen:** Parameter-/Control-Tooltips kommen aus
  `Documents/KLANG/Tooltips.json` (Schlüssel = Control-/Parameter-ID); der
  Text wird beim Laden/Rescan gebunden. Sie erscheinen als Hover-Hinweis
  nach kurzer Verzögerung, nie dauerhaft in der Fläche.
- **Listen & Karten:** Abgeschnittene Einträge (z. B. Mod-Matrix-Kürzel
  `P_Decay`, lange Preset-/Modellnamen) tragen den vollen Namen in
  `BrowserEntry::fullName` bzw. im Header-Titel; die Tooltip-Karte
  (`ExplanationTip`) zeigt Vollname (SemiBold, weiß, uppercase) und ggf.
  die volle Beschreibung. Kurze, vollständig sichtbare Einträge zeigen
  keine Karte.
- **Geöffnete Listen:** Die Karte erscheint nur bei abgeschnittener Zeile
  oder Zeile mit Beschreibung, neben dem Eintrag; sie ist kein Ersatz für
  die Zeile und übernimmt keine Klickaktion.
- **Titelleiste/Overlays:** Gekürzte Preset-Titel zeigen den vollen Namen
  im Hover; Overlay-History-Buttons (Undo/Redo) zeigen ihre Caption nur bei
  Hover, wenn die Buttons sichtbar sind. Tooltip-Karten liegen über
  Panels, aber unter offenen Menüs/Dialogen und blockieren keine Klicks.

## 10. Titelleiste

- Höhe 64 px, immer helle Ink (auch bei dunkler Panel-Ink). Primäre
  Control-Zeile y = 18..46 (28 px, Mitte 32). **Preset Vor/Zurück + Preset-Titel:**
  In Film sitzen an den beiden Plätzen links in Spalte 2 (`columnX(1)` = 294)
  zwei gerahmte Preset-Prev/Next-Buttons (28 × 28, 2 px Abstand, Dreiecke).
  Rechts daneben (10 px) beginnt der Preset-Titel; das Feld zeichnet keine
  eigenen Hover-Pfeile (`filmPresetNoArrows`). **Undo/Redo** sind keine Buttons
  mehr und laufen nur noch über **Ctrl+Z / Ctrl+Shift+Z**; UNDO/REDO-Captions
  entfallen in Film (V05 behält seine Undo/Redo-Buttons).
- Marke: `KLANG` 22 SemiBold + Wellenlogo (20 px), Untertitel
  `MI INSPIRED POLYPHONIC SYNTHESIZER` 14 Medium Tracking 0,12.
  Logo/Untertitel glyphbündig mit der Sektion darunter (Content-Kante).
- Preset 20 SemiBold uppercase, Unterstrich 1,6 px direkt unter dem Text;
  Hover-Pfeile ±11 px um den Text (s. §9). **Budget: 24 Zeichen** (wie die
  Dropdown-Textlängen; Referenzbreite gemessen aus 24 Großbuchstaben im
  Preset-Font), darüber Kürzung mit `...` und Vollname im Hover-Tooltip.
  Kein generischer Tooltip wie „Load preset“; der Hover-Tooltip erscheint
  nur mit Inhalt (Beschreibung bzw. Vollname bei Kürzung).
- `FX:` 16 SemiBold, Unterstrich 1,6 px nur unter `FX` (y = 42).
  Stage-Buttons 28 px hoch (ER 42 / COMP 56 / TAPE 48), Kettenbalken
  6 × 24, gefüllte Ketten-Dreiecke, ER-Mix-Knob Ø 20. Der ER-Mix-Wert
  erscheint beim Regeln mittig direkt **unter** dem Knob (eigene
  Overlay-Zeile auf y = 47..63, 72 px breit, Chakra 15,5 px, ungekürzt;
  auch bei „Value Labels: Hidden“, weil Header-Werte im Film immer beim
  Regeln zeigen).
- Master-Volume-Spur ab Anfang der fünften Spalte (VOICES-Kante) bündig
  links bis vor das Level-Meter (~190 px sichtbare Spur), einzelne
  durchgehende 0-dB-Linie (1,5 px,
  ragt oben und unten gleich weit über den 4 × 16-Thumb hinaus).
  Level-Meter 14 × 28 randloses Well (14 % Weiß).
- Settings-Zelle 28 × 28: drei Hamburger-Linien **16 × 2 px, Zentrenabstand
  5 px** (breiter als hoch), 86 % Weiß (100 % bei Hover), ohne Rahmen.
- Hairline (20 % Weiß) bei y = 64 über die Inhaltsbreite (Margin 24).

## 11. Sektionen (Stand je Sektion)

- **OSC (fertig):** Familien-Titel-Dropdown links, Modell-Titelwert rechts
  (beide 16 SemiBold unterstrichen). **Modell-Titel:** Bei Braids (kurze,
  kryptische 4-Zeichen-Codes) lautet der geschlossene Titel
  `MODEL <CODE>` (z. B. `MODEL CSAW`), die offene Modellliste zeigt
  weiterhin nur den nackten Namen; lange beschreibende Plaits-Namen bleiben
  ohne Präfix, damit der Titel einzeilig in sein Feld passt
  (`film::modelField::title` / Property `filmModelPrefix`). Beschreibung
  14 px Regular direkt darunter (max. 2 Zeilen); das Herkunftssuffix
  („- MI“ etc.) steht nur in der Modellliste/Hover. Makrozeilen: nur
  Beschreibungslabel uppercase über dem Slider (keine TIMBRE/COLOR-Titel).
  Noise als Paar halbbreiter Slider; in der Titelzeile darüber sitzen die
  Farb- (`White Noise` …) und Filterform-Dropdowns (`LP FILTER`/`BP FILTER`/`HP FILTER`) an Stelle
  der früheren `NOISE LEVEL`-/`NOISE FILTER`-Titel, mit drei Einträgen je
  per Klick durchschaltend statt Liste. Hairline,
  TUNING-Label, vier 42-px-Knobs COARSE/FINE/BEND/TRIM (Center-Werte s. §6).
- **SCOPE (fertig):** Titel links (statisch, ohne Unterstrich),
  Segment `PRE|POST|LFO` rechts (132 × 22). Display: `sideWell`-Fläche in
  voller Inhaltsbreite bis 16 px zum Panelboden, nur horizontale
  Mittellinie, **keine Rahmenlinie**. **Leerzustand:** ohne Signal bleibt
  die ruhige `sideWell`-Fläche mit Mittellinie (kein statischer Text, kein
  Dauer-Welcome; die optionale Versions-Einblendung bleibt hinter
  `scopeVersionIntroEnabled = false` deaktiviert); sobald ein Signal
  anliegt, wächst die Spur aus dem rechten Rand. Die LFO-Spur wird spaltenweise
  (feste Screen-Spalten) aus dem Ring gelesen und mit fraktionaler
  Scroll-Position (Zeit × Scope-Sample-Rate) bewegt; steile Flanken und
  Retrigger-Sprünge werden nur in der Display-Kopie beruhigt
  (Brücken-Rampe, leichter Box-Blur, Slope-Klemme pro Spalte) – Ringpuffer und
  Audio-Pfad bleiben unverändert.
- **FILTER / FILTER-ENV / AUX-ENV / AMP-ENV (Dropdown-Pfeile umgesetzt):**
  Filtertyp als Titel-Dropdown und die beiden Envelope-Titelschalter
  (FILTER ENVELOPE ↔ AUX ENVELOPE, AMP ENVELOPE ↔ SEQUENCER) zeigen im
  Hover die flankierenden Dreiecke links/rechts am **aktuellen** Titeltext
  (links zurück, rechts vor, Klick auf den Text zyklen). Kompensation,
  Env Mode (Filter/Amp/Aux) und LFO Shape sind rahmenlose Wert-Dropdowns:
  Text und Caption auf der Content-Kante, Wert-Unterstrich exakt in
  Textbreite, Hover-Dreiecke links/rechts neben dem Text (linke Seite über
  `valueArrowRoom` = 12 px im Panel-Padding, Komponente per
  `filmLeftBleed` nach links erweitert). **ADSR-Grafik bei Hover:** Über
  einem editierbaren A-/D-/R-Abschnitt wird dessen Kurvenlinie im Film als
  **durchgehende, massive Linie** hervorgehoben, die beim Hover-Eintritt mit
  **maximaler Breite** startet und dann pulsiert (Dicke 2,8–4,4 px, Helligkeit
  und Glow synchron, 1,1 s Periode). Übrige Themes behalten die gestrichelte
  rote Linie (1,8 px). Damit ist erkennbar, dass sich der Abschnitt durch
  Klick umschalten lässt.
- **LFO (Prototyp-Layout umgesetzt):** Titel als Film-Titel-Dropdown
  `LFO 1` / `LFO 2` / `LFO 3` (nur aktiver Titel sichtbar, flankierende
  Hover-Dreiecke, Klick zykliert); Shape als Titelwert rechts (16 SemiBold
  uppercase, unterstrichen, Label `SHAPE` entfällt, Klick öffnet Liste;
  achte Wahl `MSEG`). Kurvenvorschau `sideWell` im Titelabstand darunter
  (y = Frame + 44, 64 px hoch, 60-Hz-Neulauf, Verlaufskurve mit
  Gradient-Fill und Playhead; beim MSEG-Shape stattdessen die statische
  Kurvenvorschau mit Gradient-Fill und Punktmarkern ohne Playhead/Animation
  (Nulllinie nur bei bipolaren Kurven; unipolare 0…+1 laufen ohne Grundlinie)
  plus zentrierter Hover-`EDIT`-Plakette (Mitte der Grafik) zum Öffnen des
  MSEG-Editors — Playhead und
  Animation bleiben dem MSEG-Editor vorbehalten). Modus-Boxen `MONO` / `SYNC` /
  `FREE` / `1SHOT` 26 px, vier 42-px-Knobs (`RATE` / `DELAY` / `IN` / `OUT`)
  in der Standard-72-px-Zeile. Bei aktivem `1SHOT` ist `FREE` ausgegraut
  (1SHOT überschreibt Free und hält am Zyklusende an, Retrigger je Note).
  Andere Themes unverändert.
- **MOD MATRIX (Prototyp-Layout umgesetzt):** Zwölf Slots in zwei Seiten à
  sechs Zeilen. Spaltenraster SOURCE / DEST /
  AMOUNT; links pro Zeile der Balkenschalter (4 × 16: aktiv weiß gefüllt,
  inaktiv hohle Hairline-Kontur; Zeileninhalt bleibt auch inaktiv voll
  deckend). Source-/Dest-Dropdowns sind flache Film-Wert-Dropdowns mit
  Unterstrich und flankierenden Zurück/Vor-Pfeilen links neben dem Text
  (am Balken) bzw. rechts; Pfeile schalten in der sortierten
  Mod-Tree-Reihenfolge, Textklick öffnet den Mod-Browser am linken Textrand.
  Source-/Dest-Namen (geschlossen und in der offenen Liste samt Ordnernamen)
  werden im Film nur in Großbuchstaben dargestellt. Im geschlossenen Slot
  werden zu lange Namen abgekürzt statt horizontal gestaucht: bei 14 px
  Regular/0,02 Tracking passen ohne Verschmälerung je 48 px in die Quellen-
  und die Ziel-Spalte (rund 7 Zeichen); längere Namen enden mit kleinem,
  horizontal auf 62 % gestauchtem Drei-Punkte-Suffix; Menü und
  geschlossener Slot zeigen dasselbe Kürzel, die Tooltip-Karte der offenen
  Liste nennt den vollen Namen (`BrowserEntry::fullName`). Kürzel zentral in
  `modSlotDisplayName`
  (`PluginProcessor.cpp`), z. B. `Plaits Decay` → `P_Decay`, `Filter
  Strength` → `Flt Str`, `Env Filter` → `Env Flt`. Modellspezifische Ziele
  tragen `P_` (Plaits) bzw. `B_` (Braids), z. B. `P_LPG`, `P_Level`, `P_FM`,
  `P_Timbre`, `P_Morph`, `P_MorphA`, `P_Harm`, `P_Aux` sowie `B_Coarse`,
  `B_Color`; die LFO-Fade-Paare heißen `LFO1/2/3 FIn` und `LFO1/2/3 FOut`.
  Lange, abgeschnittene Listentitel (auch der Mod-Matrix-Liste) zeigen die
  Vollform als Tooltip-Karte. AMOUNT ist ein horizontaler Slider (dünne Linie, weißer vertikaler Thumb) und nutzt dieselbe 82 px breite
  Aktionsspalte wie EDIT (36 px) + SHOW (42 px) in Multi-Zeilen (4 px Abstand zum DEST-Feld);
  der Wert erscheint nur beim Regeln mittig unter dem Slider (16 px Zeile).
  Die Zeile zum Hinzufügen ist eine dünne Hairline mit mittigem `+`; beim
  Hovern hellt die ganze Zeilenfläche auf (8 % Weiß-Wash) und Linien/Plus
  werden voll weiß. **Slot-Schalter-Aktionen:** Rechtsklick auf den linken
  4 × 16-Balkenschalter öffnet ein Film-Kontextmenü mit `Copy`, `Paste`
  (ausgegraut, solange nichts kopiert wurde) und `Remove`; Copy sichert den
  ganzen Slot (Source, Dest, Amount, Enabled, Multi-Targets), Paste
  überschreibt die angeklickte Zeile. Langer linker Druck (350 ms) auf den
  Schalter startet das Live-Verschieben der Zeile nach oben/unten innerhalb
  der sichtbaren Seite; Edit-/Show-Zustände wandern mit der Zeile. `Remove`
  schiebt die folgenden Zeilen nach oben und setzt die freigewordene
  letzte Zeile auf den frischen Multi-Standard (MODW/Multi) zurück; mindestens
  eine Zeile bleibt sichtbar. **Amount-Live-Vorschau:** Beim Hovern oder Ziehen
  des AMOUNT-Sliders einer normalen Zeile erscheint auf dem Ziel-Control die
  Live-Modulation in Weiß (wie `SHOW` bei Multi-Zeilen), ohne Zahlenchip; beim
  Verlassen/Loslassen verschwindet sie wieder.
  Bei mehr als einer Seite wird der Titel `MOD MATRIX` zum Titel-Dropdown
  (`MOD MATRIX 1` / `MOD MATRIX 2`, Pfeile/Cycle wie andere Titel), sonst
  bleibt der statische Titel stehen. **Leerzustand:** standardmäßig wird
  ein inaktiver Slot (`NONE`/`NONE`, gedimmter Balken) plus die
  Hinzufügen-Zeile (Hairline mit mittigem `+`, 32 px hoch) gezeigt; die
  Add-Zeile ist das einzige dauerhafte Leerzustands-Element und wächst
  zeilenweise um weitere Slots. V05 behält das bisherige Layout.
- **VOICES (Prototyp-Layout umgesetzt):** Vier 42-px-Knobs (VOICES,
  UNISON, DETUNE, PAN SPREAD) in einer Reihe ab Frame-y + 50 (Höhe 86);
  PAN/SPREAD zweizeilig, Blockmitte auf der Caption-Reihe. Darunter:
  - `VOICE PHASE` links, rechts 2-Zellen-Segment `FREE | RETRIG`
    (x + 127, 117 × 26, y + 172); beide `RETRIG`-Zellen (Voice Phase und
    Steal Mode) haben dieselbe feste Zellbreite, die linke Zelle nimmt die
    Restbreite ein; `Retrigger` heißt im Film `RETRIG`;
  - `VOICE STEAL` links, rechts `CARRY MOD | RESTART`
    (x + 115, 129 × 26, y + 227), proportional geteilt; Host-Parameter
    `Voice Steal` mit Choices `Carry Mod` / `Restart`;
  - Hairline (20 % Weiß) bei y + 268;
  - `GLIDE` links, rechts 3-Zellen-Segment `OFF | PORTAMENTO | ALWAYS`
    (ab x + 67 bis Content-Rand, y + 282; `OFF` und `ALWAYS` mit je 4 px
    Innenluft, `PORTAMENTO` nutzt die Restzelle und darf enger setzen): OFF =
    glide/always aus, PORTAMENTO = glide an / always aus, ALWAYS = beide an
    (synchronisiert mit den Parametern);
  - `GLIDE TIME`-Label (14 Medium) bei y + 335, darunter horizontaler
    Slider über die Content-Breite (y + 353, 23 px hoch);
  - Hairline bei y + 389;
  - `HOLD` links, rechts separate gerahmte Buttons `LATCH` (82 px) und
    `KILL` (56 px) ab x + 101 bzw. x + 188, y + 404. Aktiver `LATCH` zeigt
    vor dem Text einen weißen gefüllten Record-Punkt (rot wäre auf dem
    roten Panel unsichtbar); andere Themes behalten den roten Punkt.
  Andere Themes behalten die Builder-Zeilen unverändert; das Film-Layout
  wird nur im Film-Theme angewandt.
- **AMP (Prototyp-Verteilung umgesetzt):** 36-px-Kleinregler `VEL > AMP`
  und `LFO1 > AMP` links gestapelt (x + 28 relativ zum Frame bzw. r.x + 12,
  y r.y − 13 / r.y + 57, 80 × 70), 48-px-`VOLUME` rechts (x + 152, y + 61,
  66 × 84). Weitere Themes behalten die bisherige Anordnung. Der
  Sättigungs-Außenring des Volume-Knobs endet am maximalen Zeigerwinkel
  (t = 1,0, nicht 0,97); im Film ist er 3,2 px stark und sitzt mit 8,5 px
  Abstand außerhalb des Wertebogens (Volume-Zelle dafür 80 × 84 px).
  **SAT-Button:** 44 × 18 px direkt über der Volume-Zelle, mittig auf die
  Regler-Mitte ausgerichtet; die Oberkante liegt nicht höher als der obere
  linke Kleinregler (Toggle-Stil); Default an. Im MASTER-FX-Overlay sitzt zusätzlich ein
  baugleicher `SAT`-Button links neben dem Amp-Volume-Regler, mit 8 px
  Abstand zum Reglerkreis und vertikal auf dessen Regler-Mitte zentriert. Er schaltet den
  Sättigungs-Außenring und die Amp-Vorverzerrung (`ampSat`); bei aus
  verschwindet der Ring auch am Amp-Volume-Knob im MASTER-FX-Overlay und
  Volume wird ein linearer Gain.

## 12. Overlays

- Sheets zentriert, Scrim `#141517` ~70 % Alpha, Ecken 0, Schließen per
  Button, Klick außerhalb, `Esc`. Gemeinsame Padding-Tokens:
  `film::layout::overlayPadding` = 24 (Sheet-Innenabstand, Titel-Oberkante,
  GUI-Options), `overlayPaddingWide` = 32 (breite Modale/Tutorial),
  `overlayContentInset` = 28 (Master-FX-Karten seitlich und Titel-x).
- **MASTER FX CHAIN** (Film: 920 × 682, Karteninhalte 864 px mit je 28 px
  Seitenrand; V05 620 × 588, `menuSurface`, 1-px-Hairline 28 %):
  Titel 16 SemiBold bei (28, 24), linksbündig mit den Karten; rotes Kopfband
  y = 48..136, x = 28..892 bündig mit den Sektionen darunter; Sektionen `sidePanel` ohne Rahmen
  (ER/COMP 422 × 210, TAPE 864 × 256); alle Knobs 42 px; Chips/Segmente
  26 px (`AUTO GAIN` 96 × 26, schmale `SYNC`-Buttons für WOW/FLUTTER
  60 × 26, `IPS SPEED` 150 × 26); `CLOSE`
  110 × 26 rechts unten; Undo/Redo 26 × 26 mit Hover-Caption `UNDO`/`REDO`
  (14 Medium, zentriert unter dem Button, nur bei Hover sichtbar, wie
  Titelleiste); die Stage-Toggles im roten Kopfband (ER/COMP/TAPE) bleiben
  in der 28-px-Kopfzeile und werden im Film aktiv weiß geschaltet (20 %
  Weiß-Füllung, pressed 26 %, SemiBold-Text). **IR-Zeile (Early Reflections
  IR):** Label `IR:` und Dropdown-Wert in Knob-Label-Größe (14 px) aber
  SemiBold und Großbuchstaben, vertikal auf die Mitte der Knob-Reihe
  ausgerichtet; Dropdown mit Unterstrich und flankierenden Hover-Pfeilen.
  **TAPE-Karte (Film):** wieder Normallänge x=28..892 (864 × 256, bündig mit
  ER/COMP); Input und Output darin integriert (Input-Gruppe links x=44..396,
  WOW mitte x=428..620, Flutter rechts). Flutter: Depth oben links, Output
  rechts daneben; Flutter Rate mit Sync-Button darunter unter der Depth;
  rechter Rand 16 px Innenabstand. Zwei Hairlines bei x=412 und x=644.
- **MSEG EDITOR** (Film: 920 × 496 Sheet über 70 % Scrim, `sidePanel`;
  Canvas 864 × 312 bei y = 92): Titel `MSEG EDITOR`
  (16 SemiBold) oben links, darunter vier 42-px-LFO-Knobs (`RATE` / `DELAY` /
  `IN` / `OUT`) mittig in der Standardzelle; rechts `PRESET`-Label,
  flankierende Pfeilzellen und Wert (`PRESET  [<]  <Name>  [>]  SAVE`),
  Highlight nur hinter dem Wert, Hover zeigt beide Pfeile; Kopfzeile auf
  Höhe der Regler-Oberkante. Canvas-Well `sideWell` mit 1-px-Rahmen (30 %
  Weiß); Plot nutzt die volle Well-Höhe vertikal (6 px horizontale Ränder
  für die Endpunkt-Marker), 1/8-Horizontale über den gesamten Wertebereich,
  Guides und Nulllinie, Gradient-Fill (`curveFillTop` × 0,7 →
  `curveFillBottom`), 60-Hz-Playhead als dünner vertikaler Balken von links
  nach rechts (ohne Punkt auf der Kurve). Titelzeile: links neben der
  4-Knob-Reihe zwei gerahmte Buttons `UNDO` / `REDO` (ausgegraut/0.32 Alpha,
  wenn der jeweilige Stack leer ist; `Ctrl+Z` / `Ctrl+Shift+Z` bleiben),
  deren Mitte auf der Höhe der Drehregler-Mitte liegt. Toolbar bei y = 424:
  `TOOL`-Zellen
  (7 Werkzeuge, 28 px), Y-Toggle `-1..+1 | 0..+1` (2 × 78 px) mittig,
  `SNAP`-Wert rechtsbündig vor `RESET` (84 × 26) und `CLOSE` (110 × 26);
  darunter die zentrierte Hinweiszeile. Kurven-Gradient wie Filter/ADSR,
  rote Segment-Griffe nur bei Hover/Auswahl, Punktlimit 64, Presets als XML
  unter `Documents/KLANG/MSEG/`. Interaktion: Klick auf Linie/Punkt,
  Doppelklick, Alt-Ziehen biegt/neigt, Shift umgeht Snap, 1–7 Tools (im
  bipolaren Modus spiegeln die Form-Tools beim Zeigen in den negativen
  Y-Bereich das gesamte gezeichnete Muster vertikal);
  Hover-Pfeiltasten und Enter/Space bedienen das gehoverte Control, Tab /
  Shift+Tab führen einen 2-px-Fokusrahmen (`film::state::focusVisible`) durch
  alle Overlay-Controls (Knobs, Preset-Feld/Pfeile, SAVE, Tools, Y, SNAP,
  RESET, CLOSE) und halten den Fokus im Overlay; Esc löscht zuerst den
  Fokusrahmen; der Save-/Rename-Dialog (420 × 170) nutzt ein dunkles
  Eingabefeld (`openList`, weiße Schrift) mit eigener Fehlerzeile darunter,
  die das Feld nie überlappt.
- **Settings** (760 × 600 im Prototyp-Raster; Code: 660 virt. × 582/598
  + Credits, skaliert mit der Editorfläche): komplett `sidePanel`, ohne
  Rahmen. Titel 16 SemiBold bei (28, 24); Captions 14 Medium +
  Hairline-Regel; **alle Buttons/Toggles 26 px** (aus dem zentralen Token
  `film::layout::buttonHeight`; im virtuellen Overlay-Raster 24 virt. px
  ≈ 25,8 px bei 1388 × 748; Theme, Value Labels, Animations,
  Load/Save/Reset, Rescan/Open Folder, Credits-Close, Highlight-Picker);
  Textbuttons 26 px; Credits zweispaltig 14 px.
  Der **Close-Button** sitzt in der rechten unteren Ecke des Panel-Inhalts
  (24-virt.-Rand wie die übrigen Panelränder), nicht mehr auf Höhe der
  letzten Credits-Zeile.
  **Zweispaltiges Raster (Designregel):** Die Bereiche links und rechts
  unter `Settings` beginnen zeilenweise **immer auf gleicher Höhe**;
  Caption und Hairline-Regel sind bündig zueinander. Zeile 1:
  `VALUE LABELS` | `ANIMATIONS`; Zeile 2: `TOOLTIPS` | `USER FOLDER`;
  Zeile 3: `MIDI` | `MCP SERVER`; danach die vollbreite Zeile `MULTICORE`
  (`Off | On`). Die MIDI-Makrozeilen (Kanal + CC) stehen untereinander in der
  linken Spalte. Darunter folgt die Versionsangabe
  vollbreit mit **28 virt. px** Abstand zur letzten Zeile, dann Credits.
  **Gruppenabstände:** Caption zum zugehörigen Control 8 virt. px; zwischen
  den Zeilen (Zeile 1→2, Zeile 2→3) 20 virt. px; zwischen letzter Zeile und
  Version 28 virt. px. Gruppenabstände nicht auf die engen
  Control-Abstände (6/10 px) zusammenziehen; das Overlay wächst entsprechend
  (Basis 458 virt. px, Credits-Basis 474).
- **TUTORIAL-OVERLAY:** Close/Dock-Buttons im Film 26 px hoch (22 px nur in
  den übrigen Themes). **Preset-Dialog:** Accept/Cancel im Film 26 px.
- Umschalt-Logik und `@`-Regeln der Overlays wie §8/§9 (gerahmte Buttons
  folgen demselben 1,0-px-Rahmen/0,5-px-Inset-Helfer aus §8).

## 13. Effekt-Pipeline (Film-Postprocess)

Reihenfolge (GPU `MonitorEffectGL`, CPU `FilmEffect` identisch):

1. **Bloom (weiße Ink):** Bright-Pass über Luma 0,55, 3 Ringe
   (1,6/3,5/7,0 px), Gamma-Boost `pow(luma, 0,55)`, Stärke = GLOW WHITE × 0,38
   (Default 0,20×, fest eingebaut).
2. **Grain:** statisches 256×256-Tile, Seed `0x4B4C414E`, Opacity 0,04.
   **Keine Grain-Animation** im Plugin.
3. **Intro:** 500 ms Ease-out-cubic aus `#141517` einmalig pro
   Plug-in-Instanz beim ersten Start des VSTs (nicht beim Schließen und
   Wiederöffnen des Editorfensters (einmal pro Plug-in-Instanz);
   Claim-Flag `filmIntroClaimed` im Processor). Auslöser ist
   `visibilityChanged` **plus** ein Timer-Fallback im Editor-Timer (der
   Host kann `visibilityChanged` melden, bevor `isShowing()` true ist) –
   Snapshots pinnen den Fortschritt auf 1,0. Vor dem ersten präsentierten
   GL-Frame läuft der Fade auf dem CPU-Pfad bis max. 85 % vor; danach wird
   zeitbasiert mit gedeckelten Deltas (≤ 50 ms) weitergezählt statt per
   präsentiertem Frame – der 500-ms-Fade bleibt so unabhängig von der
   Bildwiederholrate und kann bei einem Message-Loop-Stall nicht
   übersprungen werden. Präsentiert der GL-Kontext nach 2 s keinen ersten
   Frame, übernimmt der CPU-Pfad nahtlos vom erreichten Fortschritt
   (kein Rücksprung auf 0).
4. **Dropdown-Halo:** Wie im Prototyp als Postprocess-Schritt über der
   offenen Liste (Blur 45 % + Warm-Glow 12 %, 26 px Radius, Smoothstep,
   Stärke 0,54 = 0,90 × 0,60, Fade 140 ms) – in `FilmEffect` (CPU) und im
   GL-Film-Shader identisch. Gespeist von den In-Canvas-Listen
   (OSC-Modell-Liste, BrowserPopup-Listen); native Popup-Fenster bekommen
   nur das dunkle Sheet ohne Rahmen (kein Halo möglich).

## 14. Implementierungsregeln (Theme-Familien & Legacy-Paritaet)

- KLANG ist **Film-only**; im KLANG-Editor gibt es kein Zurueckschalten mehr.
  Gemeinsame Widgets im neutralen Kern (`shared/core`) unterscheiden die
  Familien ueber `klangtheme::filmBase`/die Family-Fassaden; SCHLAG kompiliert
  die Legacy-Familie (`shared/legacy`, `schlag_ui`) mit denselben
  Basiskomponenten.
- Aenderungen an gemeinsamen Widgets/Layouts muessen die Legacy-Darstellung
  von SCHLAG pixelgleich halten (SCHLAG-Snapshot-/Render-Paritaet).
  KLANG-Gate: `--check-film-theme` prueft Film-only, gui-state-Migration und
  alte Theme-Indizes.
- Font-Wechsel laufen ueber `applyFilmFonts` (Backup-Mechanismus pro
  Editor-Instanz). Neue Labels mit Bounds-Hoehe 0 werden wie 14-px-Labels
  behandelt. Direkte `setFont`-Aufrufe im Film-Layout sind nur sicher, wenn
  das Backup vorher den Originalfont gesichert hat.
- Keine Rekursion ueber `resized()`: `applyNoiseOscControls()` endet in
  `resized()` - aus Layout-Code heraus nie aufrufen, Sichtbarkeiten inline
  restaurieren.
- Film-Controls werden im Editor explizit erstellt und in Nicht-Film-Pfaden
  versteckt bzw. im Film-Layout gezeigt (Muster: `filmTrimKnob`,
  `noiseTiltSlider`, `filmNoise*Label`, `filmDivider`, Scope-Segment-Buttons).

## 15. Checkliste für neue Controls / Sektions-Umbauten

1. Passt das Control in Padding 16 und die Spaltenbreite 260 (Content 228)?
2. Titel 16 SemiBold uppercase; Labels 14 Medium; Werte 14 Regular
   (Dropdown) bzw. 15,5 Chakra (Readout); kleinste Schrift 14 px.
3. Knobs 42 px Standard (36/48 nur nach §6); Slider Spur eingerückt,
   Thumb 4 × 16; Segmente 26 px mit einheitlichem 1,0-px-Rahmen.
4. Dropdowns: ≤ 2 Elemente togglen, ≥ 3 öffnen Liste; **alle**
   Hover-Dreiecke flankieren den aktuellen Text links/rechts
   (`film::arrow::drawFlanking` / `hitDirection`, 8 px Abstand, 16-px-
   Trefferzone je Seite): links zurück, rechts vor. Keine Pfeilzellen
   hinter dem breitesten Eintrag, kein Median-Anker.
5. Unterstriche exakt in Textbreite; Wert-Dropdowns über
   `film::dropdown::layoutValueText` (2 px bei `centreY + 8`); Labels
   bündig (`x - 5`-Regel §4, Wert-Captions Border 0 auf der Content-Kante).
6. Sektionshöhe an Frame-Bounds verankern; letzte Zeile 16 px über Boden.
7. Nach dem Umbau: `--check-film-theme` + Snapshot gegen den Prototyp
   bei 1388 × 748 vergleichen, erst dann deployen.
