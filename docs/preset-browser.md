# Preset-Browser-Popup

Das Preset-Dropdown im Header öffnet kein natives `juce::PopupMenu` mehr,
sondern ein eigenes, themebares **zweispaltiges Flyout**. Es übernimmt die
Ordnerstruktur aus `Documents/KLANG/Presets` und bleibt mit der flachen
`presetFiles`-Liste des Editors synchron.

## Aufbau

- **Linke Spalte** (ca. 42 % der Breite): die komplette Ordnerstruktur
  (`Braids`, `Plaits`, bei Bedarf verschachtelt eingerückt) sowie die Presets,
  die direkt im Bank-Root liegen (`Init`). Keine Presets aus Unterordnern.
- **Rechte Spalte**: der Inhalt des links ausgewählten Ordners – zuerst seine
  Presets, danach ggf. seine Unterordner als Zeilen. Eine Ebene reicht aktuell;
  die Baumdaten erlauben aber beliebige Tiefe.
- Beide Spalten haben eine Caption-Zeile (`PRESETS` links, Ordnername rechts),
  eine Trennlinie in `outline` und einen eigenen, themefarbenen Scrollbalken.

Beim Öffnen wird der Ordner des aktuell geladenen Presets links markiert, seine
Presetliste rechts aufgebaut und das aktuelle Preset (Accent-Balken + Häkchen)
sichtbar gescrollt. Liegt das aktuelle Preset direkt im Root (`Init`), wird
zusätzlich der erste Ordner geöffnet, damit die rechte Spalte nicht leer ist;
markiert bleibt `Init` links.

## Dateien

- `src/PresetBrowserPopup.h` (neu, header-only): Datenmodell, Baumaufbau und
  Popup-Komponente.
- `src/PluginEditor.h`: Member `presetBrowser`, Include, entfernte
  `addPresetFolderToMenu`-Deklaration.
- `src/PluginEditor.cpp`: `MacroSixEditor::showPresetMenu()` baut den Baum und
  öffnet das Overlay; `applyTheme()`/`resized()` aktualisieren bzw. schließen
  es. Ein Sichtbarkeits-Guard verhindert doppeltes Öffnen, weil `PresetComboBox`
  das Popup sowohl asynchron aus `mouseDown` als auch direkt aus `mouseUp`
  anstößt.

## Klassen und Datenmodell

- `polyui::PresetEntry`: `file`, `folder` (relativer Ordner-Key), `name`,
  `flatIndex` (Index in `MacroSixEditor::presetFiles`) sowie reservierte
  Felder `tags` und `description`.
- `polyui::PresetFolderNode`: Baumknoten mit `folders` und `presets`.
- `polyui::buildPresetTree(files, root)`: baut den Baum in der Reihenfolge von
  `presetFiles` (Ordner zuerst, Dateien alphabetisch, `Init.xml` oben). Der
  Baum spiegelt also exakt die Prev/Next-Reihenfolge wider.
- `polyui::findFolderKeyForFlatIndex()` / `findFolderByKey()`: ordnen ein
  Preset bzw. einen Key seinem Ordnerknoten zu.
- `polyui::PresetBrowserPopup`: Voll-Editor-Overlay mit zwei Viewports.
  `leftRows` enthält Root-Presets und alle Ordner, `rightRows` den Inhalt von
  `selectedFolder`. Öffnen/Schließen, Ordnerwahl, Auswahl, Mausrad und Tastatur
  liegen hier.
- `polyui::PresetPopupScrollLookAndFeel`: eckiger Scrollbar-Daumen in `accent`.

## Bedienung

- Klick auf einen Ordner links: rechte Spalte wird neu aufgebaut, der Ordner
  bleibt markiert. Klick auf ein Preset (links bei Root-Presets, rechts in der
  Ordnerspalte): `onPresetChosen` lädt es und schließt das Popup.
- Rechts gelistete Unterordner öffnen sich per Klick in derselben Spalte; die
  linke Markierung wandert mit.
- Pfeil hoch/runter bewegen die Auswahl in der aktiven Spalte, links/rechts
  wechseln die Spalte bzw. öffnen den markierten Ordner, Enter aktiviert,
  Home/End springen an den Rand, Esc schließt.
- Klick außerhalb des Panels und ein erneuter Klick auf das Dropdown schließen
  ebenfalls; `onClosed` ruft weiterhin `presetBox.hidePopup()`.
- Das Panel bleibt beim Ordnerwechsel in Größe und Position stabil; nur die
  rechte Liste scrollt.

## Theme

Alle Farben werden beim Zeichnen aus den `polytheme`-Globals gelesen
(`background`, `control`, `text`, `dimText`, `accent`, `outline`). Ein
Theme-Wechsel benötigt daher nur `applyTheme()` → `repaint()`; Dark, Inverse,
Atari und Video folgen automatisch.

## Tags / Kurzbeschreibung später ergänzen

1. `PresetEntry::tags` / `description` füllen, am besten in
   `buildPresetTree()` (z. B. aus einer Sidecar-Datei neben dem Preset oder
   aus Properties im Preset-XML).
2. In `PresetBrowserPopup::paintColumn()` die Zusatzinfo rendern, z. B. als
   gedimmten Text hinter dem Namen oder als zweite Zeile.
3. Für eine zweite Zeile `rowHeight` in `open()` erhöhen; Scroll-, Hit-Test-
   und Spaltenlogik rechnen bereits mit `rowHeight`.
