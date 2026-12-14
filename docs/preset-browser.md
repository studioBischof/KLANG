# Preset-Browser-Popup

Das Preset-Dropdown im Header öffnet kein natives `juce::PopupMenu` mehr,
sondern ein eigenes, themebares **zweispaltiges Flyout**. Es übernimmt die
Ordnerstruktur aus `Documents/KLANG/Presets` und bleibt mit der flachen
`presetFiles`-Liste des Editors synchron.

Dieselbe Komponente (`polyui::BrowserPopup`) wird seit dem Filter-Menü-Update
auch für das Filter-Typ-Dropdown verwendet; dort sind die „Ordner“ die
Filterfamilien (K35, Vintage Ladder, OB-Xd, Diode, Xpander, Cascade 24 dB).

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

- `src/BrowserPopup.h` (header-only): gemeinsames Datenmodell, Baumaufbau und
  die Popup-Komponente für **Preset- und Filter-Menü**.
- `src/PluginEditor.h`: Member `presetBrowser` und `filterBrowser`, Include.
- `src/PluginEditor.cpp`: `MacroSixEditor::showPresetMenu()` und
  `showFilterMenu()` bauen den jeweiligen Baum und öffnen das Overlay;
  `applyTheme()` aktualisiert es. Ein Sichtbarkeits-Guard verhindert doppeltes
  Öffnen, weil die ComboBox das Popup sowohl asynchron aus `mouseDown` als auch
  direkt aus `mouseUp` anstößt.

## Klassen und Datenmodell

- `polyui::BrowserEntry`: `folder` (relativer Ordner-Key), `name` (Anzeige) und
  `id` (flacher Preset-Index bzw. Filtertyp-Index).
- `polyui::BrowserFolderNode`: Baumknoten mit `folders` und `entries`.
- `polyui::buildPresetTree(files, root)`: baut den Preset-Baum in der
  Reihenfolge von `presetFiles` (Ordner zuerst, Dateien alphabetisch,
  `Init.xml` oben). Der Baum spiegelt exakt die Prev/Next-Reihenfolge wider.
- `polyui::buildFilterTree(names)`: gruppiert die 16 Filtertypen in die Ordner
  K35, Vintage Ladder, OB-Xd, Diode, Xpander und Cascade 24 dB; die `id` ist
  der Index im `filterType`-Choice-Parameter.
- `polyui::findFolderKeyForId()` / `findFolderByKey()`: ordnen einen Eintrag
  bzw. einen Key seinem Ordnerknoten zu.
- `polyui::BrowserPopup`: Voll-Editor-Overlay mit zwei Viewports. `leftRows`
  enthält Root-Einträge und alle Ordner, `rightRows` den Inhalt von
  `selectedFolder`. Öffnen/Schließen, Ordnerwahl, Auswahl, Mausrad und Tastatur
  liegen hier. `leftHeaderTitle`, `emptyEntryText` und `emptyFolderText`
  unterscheiden Preset- und Filter-Menü.
- `polyui::PresetPopupScrollLookAndFeel`: eckiger Scrollbar-Daumen in `accent`.

## Bedienung

- Klick auf einen Ordner links: rechte Spalte wird neu aufgebaut, der Ordner
  bleibt markiert. Klick auf einen Eintrag: `onEntryChosen(id)` lädt das Preset
  bzw. setzt den Filtertyp und schließt das Popup.
- Beim Öffnen wird der Ordner des aktuellen Eintrags links markiert und der
  aktuelle Eintrag rechts mit Accent-Balken und Häkchen sichtbar gescrollt –
  für Presets und Filter gleich.
- Rechts gelistete Unterordner öffnen sich per Klick in derselben Spalte; die
  linke Markierung wandert mit.
- Pfeil hoch/runter bewegen die Auswahl in der aktiven Spalte, links/rechts
  wechseln die Spalte bzw. öffnen den markierten Ordner, Enter aktiviert,
  Home/End springen an den Rand, Esc schließt.
- Klick außerhalb des Panels und ein erneuter Klick auf das Dropdown schließen
  ebenfalls; für Presets ruft `onClosed` weiterhin `presetBox.hidePopup()`.
- Das Panel bleibt beim Ordnerwechsel in Größe und Position stabil; nur die
  rechte Liste scrollt.

## Theme

Alle Farben werden beim Zeichnen aus den `polytheme`-Globals gelesen
(`background`, `control`, `text`, `dimText`, `accent`, `outline`). Ein
Theme-Wechsel benötigt daher nur `applyTheme()` → `repaint()`; Dark, Inverse,
Atari und Video folgen automatisch. Die Trennlinie zwischen zwei ausgewählten
Zeilen nutzt bewusst `outline`, damit sie auch im hellen Atari-Theme sichtbar
ist.

## Erweiterungen

Neue Einträge oder Metadaten gehören in `buildPresetTree()` /
`buildFilterTree()` und `BrowserEntry`; die Zeichnung erfolgt zentral in
`BrowserPopup::paintColumn()`.
