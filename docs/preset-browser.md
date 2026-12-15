# Preset-Browser-Popup

Das Preset-Dropdown im Header öffnet kein natives `juce::PopupMenu` mehr,
sondern ein eigenes, themebares **zweispaltiges Flyout**. Es übernimmt die
Ordnerstruktur aus `Documents/KLANG/Presets` und bleibt mit der flachen
`presetFiles`-Liste des Editors synchron.

Dieselbe Komponente (`polyui::BrowserPopup`) wird seit dem Filter-Menü-Update
auch für das Filter-Typ-Dropdown verwendet; dort sind die „Ordner“ nur noch die
Familien mit mehreren Filtervarianten (K35, OB-Xd, Cascade 24 dB). Einzelne
Filter (Vintage Ladder, Diode, Xpander) stehen als direkte Root-Einträge.
Root-Einträge, Ordner und Ordnerinhalte sind alphabetisch sortiert.

Mittlerweile nutzen auch das OSC-Modellmenü, die Filter-Subtypes und die
übrigen Choice-Dropdowns der Hauptseite denselben In-Editor-Browser. Das
Modellmenü zeigt nur die Modelle der aktiven Familie (BRAIDS oder PLAITS,
jeweils mit Beschreibung); die Familie wird bewusst über den
BRAIDS-/PLAITS-Schalter gewechselt. Einfache Choices laufen als einspaltige
Root-Liste. Untermenüs öffnen per Hover und schließen wieder, sobald kein
Eintrag mehr gehovert wird; die Mod-Matrix und das Settings-Overlay sind noch
native Menüs.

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
sichtbar gescrollt. Liegt das aktuelle Preset direkt im Root (`Init`) oder hat
der aktuelle Filter keinen Ordner (Vintage Ladder, Diode, Xpander), bleibt die
rechte Spalte zunächst geschlossen: Das Panel startet kompakt in
Dropdown-Breite. Erst Hover (oder Klick) auf einen Ordner klappt die rechte
Spalte auf und erweitert das Panel auf die Zweispaltenbreite (460 px).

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

- `polyui::BrowserEntry`: `folder` (relativer Ordner-Key), `name` (Anzeige),
  optionale `description` (Modellmenü) und `id` (flacher Preset-Index,
  Filtertyp-Index oder Modell-/Choice-Index).
- `polyui::BrowserFolderNode`: Baumknoten mit `folders` und `entries`.
- `polyui::buildPresetTree(files, root)`: baut den Preset-Baum in der
  Reihenfolge von `presetFiles` (Ordner zuerst, Dateien alphabetisch,
  `Init.xml` oben). Der Baum spiegelt exakt die Prev/Next-Reihenfolge wider.
- `polyui::buildFilterTree(names)`: legt nur für Familien mit mehreren
  Filtervarianten Ordner an (K35, OB-Xd, Cascade 24 dB); Vintage Ladder, Diode
  und Xpander sind Root-Einträge. Root, Ordner und Inhalte werden alphabetisch
  sortiert; die `id` ist der Index im `filterType`-Choice-Parameter.
- `polyui::findFolderKeyForId()` / `findFolderByKey()`: ordnen einen Eintrag
  bzw. einen Key seinem Ordnerknoten zu.
- `polyui::BrowserPopup`: Voll-Editor-Overlay mit zwei Viewports. `leftRows`
  enthält Root-Einträge und alle Ordner, `rightRows` den Inhalt von
  `selectedFolder`. Öffnen/Schließen, Ordnerwahl, Auswahl, Mausrad, Tastatur
  und Hover-Aufklappen liegen hier. `leftHeaderTitle`, `emptyEntryText`,
  `emptyFolderText`, `noFolderText` sowie `openFirstFolderIfUnselected`,
  `rowHeightOverride` und `setRowFontSizes()` konfigurieren die Menüs
  (Presets, Filter, Modell, Choices); `descriptionColour()` dunkelt die
  Beschreibungszeile in dunklen Themes ab.
- `polyui::PresetPopupScrollLookAndFeel`: eckiger Scrollbar-Daumen in `accent`.

## Bedienung

- **Hover auf einen Ordner** (links oder in der rechten Spalte) öffnet dessen
  Inhalt sofort; das Panel erweitert sich dabei von Dropdown-Breite auf die
  Zweispaltenbreite (460 px). Klick und Tastatur funktionieren weiterhin und
  halten den Ordner explizit offen.
- Verlässt die Maus das Untermenü **inklusive seiner Titelzeile**, schließt
  es nach 140 ms Karenzzeit wieder; Breite und Höhe gehen auf die kompakte
  linke Liste zurück. Die Karenz erlaubt das Wandern vom Ordner in die rechte
  Spalte. Ein Root-Eintrag oder ein Klick auf einen Eintrag schließt das Popup
  wie bisher.
- Beim Öffnen wird der Ordner des aktuellen Eintrags links markiert und der
  aktuelle Eintrag rechts mit Accent-Balken und Häkchen sichtbar gescrollt –
  für Presets und Filter gleich.
- Ordnernamen werden nur dann fett gezeichnet, wenn der aktuelle Eintrag in
  diesem Ordner (oder einem Unterordner) liegt. Der gerade gehoverte Ordner
  bleibt normal gewichtet, solange er nicht den aktiven Eintrag enthält.
- Ohne gewählten Ordner bleibt die rechte Spalte geschlossen; die linke Liste
  nutzt dann die volle Panelbreite. `openFirstFolderIfUnselected` ist für
  Presets und Filter aus.
- Rechts gelistete Unterordner öffnen sich per Hover oder Klick in derselben
  Spalte; die linke Markierung wandert mit.
- Pfeil hoch/runter bewegen die Auswahl in der aktiven Spalte, links/rechts
  wechseln die Spalte bzw. öffnen den markierten Ordner, Enter aktiviert,
  Home/End springen an den Rand, Esc schließt.
- Klick außerhalb des Panels und ein erneuter Klick auf das Dropdown schließen
  ebenfalls; für Presets ruft `onClosed` weiterhin `presetBox.hidePopup()`.
- Rechtsklick auf ein Preset öffnet das Theme-Menü mit **Rename**, **Show in
  Explorer** und **Delete Preset**. Der Rechtsklick lädt das Preset nicht.
  **Show in Explorer** markiert die Preset-Datei per `File::revealToUser()` im
  Explorer. **Rename** benennt die Datei im selben Ordner um, fragt bei
  Namenskonflikten nach und aktualisiert die Auswahl, wenn das aktuelle Preset
  umbenannt wurde. **Delete Preset** fragt vor dem Löschen nach und verschiebt
  die Datei in den offiziellen System-Papierkorb (`File::moveToTrash()`;
  Windows-Mülleimer bzw. macOS-Trash). Schlägt das fehl, wird nichts gelöscht.
- Rechtsklick auf einen Ordner (linke oder rechte Spalte) bietet dieselben
  Aktionen für Ordner an (**Rename**, **Show in Explorer**, **Delete Folder**).
  Beim Umbenennen wird die Auswahl bzw. der Preset-Key des aktuellen Presets
  mitgezogen; Löschen fragt mit **Confirm** / **Cancel** nach und verschiebt
  den kompletten Ordner in den System-Papierkorb. Der Bank-Root ist geschützt.
- Während das Rechtsklick-Menü offen ist, bleibt der Preset-Browser samt
  rechter Spalte stehen; Hover-Einklappen ist so lange ausgesetzt. Die
  rechtsgeklickte Zeile bleibt dabei sichtbar ausgewählt und gehovert, auch
  wenn der Mauszeiger auf dem Kontextmenü liegt. Danach schließt sich das
  Preset-Menü erst, wenn die Maus den gesamten Menübereich verlässt.
- Die **Breite** ist im zugeklappten Zustand die Dropdown-Breite (mind. 200 px)
  und wächst beim Öffnen eines Ordners auf 460 px. Die **Höhe** folgt den
  sichtbaren Zeilen und schrumpft beim Schließen des Untermenüs wieder (max.
  470 px, danach scrollt die Liste).

## Modell- und Choice-Menüs

- Das OSC-Modellmenü nutzt denselben Browser, zeigt aber nur die Modelle der
  aktiven Familie (Braids oder Plaits) mit Name + Beschreibung (16 pt,
  Zeilenhöhe 44 px, Breite 420 px). Die Familie wird bewusst über den
  BRAIDS-/PLAITS-Schalter gewechselt.
- Filter-Subtypes und die übrigen Choice-Dropdowns der Hauptseite laufen als
  einspaltige Root-Liste (Breite 280 px) im selben Overlay.
- Mod-Matrix und Settings-Overlay sind noch native Menüs.

## Theme

Alle Farben werden beim Zeichnen aus den `polytheme`-Globals gelesen
(`background`, `control`, `text`, `dimText`, `accent`, `outline`). Ein
Theme-Wechsel benötigt daher nur `applyTheme()` → `repaint()`; Dark, Inverse,
Atari und Video folgen automatisch. Die Trennlinie zwischen zwei ausgewählten
Zeilen nutzt bewusst `outline`, damit sie auch im hellen Atari-Theme sichtbar
ist.

## Save As mit Ordnerwahl

- **Save As** öffnet denselben themefarbenen Dialog wie bisher, ergänzt um eine
  FOLDER-Zeile über der NAME-Zeile (`shared/ui/PresetDialog.h`).
- Die Ordnerauswahl zeigt die Bank-Struktur als Pfade (`Presets`,
  `Presets / Braids`, …) im Theme-Popup-Menü. Vorbelegt ist der Ordner des
  aktuell geladenen Presets, sonst `Presets`.
- **New...** blendet eine kleine Zeile zum Anlegen eines neuen Unterordners
  ein; der Ordner wird beim Speichern angelegt. Namenskonflikte werden mit
  relativem Pfad abgefragt.
- **Open Folder** im Settings-Overlay öffnet den Explorer direkt beim aktuellen
  Preset (Datei markiert) und fällt auf den Preset-Bank-Root zurück, wenn kein
  Preset ausgewählt ist.

## Erweiterungen

Neue Einträge oder Metadaten gehören in `buildPresetTree()` /
`buildFilterTree()` und `BrowserEntry`; die Zeichnung erfolgt zentral in
`BrowserPopup::paintColumn()`.
