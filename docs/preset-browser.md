# Preset-Browser-Popup

Das Preset-Dropdown im Header öffnet kein natives `juce::PopupMenu`, sondern
ein eigenes, themebares **zweispaltiges Flyout**. Es übernimmt die
Ordnerstruktur aus `Documents/KLANG/Presets` und bleibt mit der flachen
`presetFiles`-Liste des Editors synchron.

Dieselbe Komponente (`polyui::BrowserPopup`) wird für **alle** Dropdown-Menüs
verwendet: Preset, Filter-Typ, OSC-Modell, Choice-Dropdowns (inkl. Env Mode
u. ä.), IR-Auswahl sowie Mod-Matrix-Quelle/-Ziel. Native `juce::PopupMenu`-
Menüs gibt es nur noch als Kontextmenüs (z. B. Rename/Delete).

Die verbindlichen Geometrie- und Interaktionsregeln stehen zentral im
`docs/film-design-system.md` (§9, Dropdowns/Listen); die frueheren
V05-Regeln liegen archiviert in `docs/archive/design-system-legacy.md`.
Dieses Dokument beschreibt die Umsetzung im Preset-Browser.

## Aufbau

- **Linke Spalte (Hauptliste):** zuerst die komplette Ordnerstruktur (`Braids`,
  `Plaits`, bei Bedarf verschachtelt eingerückt), danach die Presets direkt im
  Bank-Root: zuerst `Init`, dann die restlichen Root-Presets alphabetisch.
  Keine Presets aus Unterordnern. Ihre Breite `W` ist die
  Referenzbreite für alle weiteren Spalten.
- **Rechte Spalte (Untermenü):** Inhalt des links ausgewählten Ordners — erst
  dessen Presets, danach ggf. Unterordner als Zeilen. Sie öffnet als eigene
  Spalte rechts mit exakt derselben Breite `W` (`2W − 1` inklusive 1-px-
  Trennlinie) und darf unabhängig von der Hauptliste bis zum maximal
  verfügbaren Platz nach unten wachsen; längere Inhalte scrollen.
- Die Hauptliste behält ihre eigene Breite und Höhe. Die Fläche unterhalb der
  Hauptliste neben einem höheren Untermenü bleibt transparent/ungemalt.
- Keine Listen-Überschriften/Captions in Dropdowns. Auswahl wird nur über
  Zeilen-Wash und Haken markiert (kein Accent-Balken, keine Trennlinie).

Beim Öffnen wird der Ordner des aktuell geladenen Presets links markiert, seine
Presetliste rechts aufgebaut und das aktuelle Preset sichtbar gescrollt. Liegt
das aktuelle Preset direkt im Root (`Init`) oder hat der aktuelle Filter keinen
Ordner (Vintage Ladder, Diode, Xpander), bleibt die rechte Spalte zunächst
geschlossen: Das Panel startet einspaltig in Breite `W`. Hover (oder Klick) auf
einen Ordner klappt die rechte Spalte auf (`2W − 1`), ohne Position, Höhe oder
Breite der linken Spalte zu verändern.

### Breite und Position

- `W` wird einmal beim Öffnen bestimmt aus: Breite der Dropdown-Zeile in der
  Sektion (bei Filter/Modell inklusive der beiden `<`/`>`-Step-Buttons),
  breitestem Label der linken Liste und breitestem Label, das in irgendeiner
  rechten Spalte auftreten kann. Obergrenze: **maximal doppelte Breite der
  Dropdown-Zeile**; bei Platzmangel werden beide Spalten gleichmäßig schmaler.
- Das Menü beginnt bündig an der linken Kante des Dropdowns. Reicht der Platz
  rechts für `2W − 1` nicht, wird es einmalig beim Öffnen nach links
  verschoben. `x`, `y` und die linke Spaltenbreite ändern sich beim Öffnen/
  Schließen eines Untermenüs nicht.
- Bevorzugt öffnet das Menü **unterhalb** des Dropdowns (3 px Gap). Lange
  Listen werden auf den verfügbaren Platz gekappt und scrollen, statt nach
  oben umzuklappen; nur wenn unten kein nutzbarer Platz ist, öffnet es oben.
- Höhe der Hauptliste = eigene Zeilen (`Zeilen × rowH + 4`), gedeckelt auf
  470 px bzw. verfügbaren Platz; kein Weißabstand unter der letzten Zeile.

## Dateien

- `src/BrowserPopup.h` (header-only): gemeinsames Datenmodell, Baumaufbau und
  die Popup-Komponente.
- `src/PluginEditor.h`: Browser-Member (`presetBrowser`, `filterBrowser`,
  `modelBrowser`, `choiceBrowser`, `modBrowser`, `irBrowser`), Include.
- `src/PluginEditor.cpp`: `showPresetMenu()`, `showFilterMenu()`,
  `showModelMenu()`, `showChoiceMenu()`, `showModMenu()`, `showIrMenu()` bauen
  den jeweiligen Baum und öffnen das Overlay; `applyTheme()` aktualisiert alle.
  Sichtbarkeits-Guards verhindern doppeltes Öffnen.

## Klassen und Datenmodell

- `polyui::BrowserEntry`: `folder` (relativer Ordner-Key), `name` (Anzeige),
  optionale `description` (Modellmenü) und `id` (flacher Preset-Index,
  Filtertyp-Index oder Modell-/Choice-Index).
- `polyui::BrowserFolderNode`: Baumknoten mit `folders` und `entries`.
- `polyui::buildPresetTree(files, root)`: baut den Preset-Baum in der
  Reihenfolge von `presetFiles` (Ordner zuerst, Dateien alphabetisch,
  `Init.xml` oben). `polyui::entryIdsInDisplayOrder()` flacht den Baum in der
  sichtbaren Reihenfolge ab; Prev/Next und die Pfeiltasten der geschlossenen
  Dropdowns nutzen dieselbe Reihenfolge wie der Browser.
- `polyui::buildFilterTree(names)`: legt nur für Familien mit mehreren
  Filtervarianten Ordner an (K35, OB-Xd, Cascade 24 dB); Vintage Ladder, Diode
  und Xpander sind Root-Einträge. Root, Ordner und Inhalte werden alphabetisch
  sortiert; die `id` ist der Index im `filterType`-Choice-Parameter.
- `polyui::findFolderKeyForId()` / `findFolderByKey()`: ordnen einen Eintrag
  bzw. einen Key seinem Ordnerknoten zu.
- `polyui::BrowserPopup`: Voll-Editor-Overlay mit zwei Viewports. `leftRows`
  enthält Root-Einträge und alle Ordner, `rightRows` den Inhalt von
  `selectedFolder`. Öffnen/Schließen, Ordnerwahl, Auswahl, Mausrad, Tastatur
  und Hover-Aufklappen liegen hier. `emptyEntryText`, `emptyFolderText`,
  `noFolderText`, `openFirstFolderIfUnselected`, `rowHeightOverride`,
  `setMinimumPanelWidth` und `setRowFontSizes()` konfigurieren die Menüs;
  `descriptionColour()` dunkelt die Beschreibungszeile in dunklen Themes ab.
- `polyui::PresetPopupScrollLookAndFeel`: eckige Scrollbar mit sichtbarem
  Kanal (`scrollTrack`) und Kontrast-Daumen (`scrollThumb`).

## Bedienung

- **Hover auf einen Ordner** (links oder in der rechten Spalte) öffnet dessen
  Inhalt sofort rechts; die linke Liste bleibt in Breite und Position stehen.
  Klick und Tastatur funktionieren weiterhin.
- **Verlassen:** Beim Zurückwandern in die Hauptliste bleibt das Untermenü
  offen (z. B. um einen anderen Eintrag/Ordner zu wählen). Außerhalb gilt eine
  Karenzzeit von 320 ms plus 32-px-Toleranzzone um Panel und Untermenü; erst
  außerhalb davon klappt das Untermenü zu.
- Beim Öffnen wird der Ordner des aktuellen Eintrags links markiert und der
  aktuelle Eintrag rechts (Zeilen-Wash + Haken) sichtbar gescrollt.
- Ordnernamen werden nur dann fett gezeichnet, wenn der aktuelle Eintrag in
  diesem Ordner (oder einem Unterordner) liegt.
- Ohne gewählten Ordner bleibt die rechte Spalte geschlossen.
  `openFirstFolderIfUnselected` ist für Presets und Filter aus.
- Rechts gelistete Unterordner öffnen sich per Hover oder Klick in derselben
  Spalte; die linke Markierung wandert mit.
- Pfeil hoch/runter bewegen die Auswahl in der aktiven Spalte in der
  angezeigten Reihenfolge, links/rechts wechseln die Spalte bzw. öffnen den
  markierten Ordner, Enter aktiviert, Home/End springen an den Rand, Esc
  schließt und gibt den Tastaturfokus an das öffnende Dropdown zurück (die
  markierte Zeile trägt den roten Auswahlbalken).
- Geschlossene Dropdowns schrittet man mit Pfeil hoch/runter bzw.
  links/rechts durch die Einträge; die Reihenfolge entspricht immer der
  Anzeige im Popup (inklusive Sortierung und Ordnergruppierung). Home/End
  springen an den Anfang/das Ende, Leertaste öffnet die Liste.
- Klick außerhalb des Panels und ein erneuter Klick auf das Dropdown schließen
  ebenfalls; für Presets ruft `onClosed` weiterhin `presetBox.hidePopup()`.
- Rechtsklick auf ein Preset öffnet das Theme-Menü mit **Rename**, **Show File
  in OS** und **Delete Preset**. Der Rechtsklick lädt das Preset nicht.
  **Show File in OS** markiert die Preset-Datei per `File::revealToUser()` im
  Explorer. **Rename** benennt die Datei im selben Ordner um, fragt bei
  Namenskonflikten nach und aktualisiert die Auswahl, wenn das aktuelle Preset
  umbenannt wurde. **Delete Preset** fragt vor dem Löschen nach und verschiebt
  die Datei in den offiziellen System-Papierkorb (`File::moveToTrash()`).
- Rechtsklick auf einen Ordner (linke oder rechte Spalte) bietet dieselben
  Aktionen für Ordner an (**Rename**, **Show in Explorer**, **Delete Folder**).
  Beim Umbenennen wird die Auswahl bzw. der Preset-Key des aktuellen Presets
  mitgezogen; Löschen fragt mit **Confirm** / **Cancel** nach und verschiebt
  den kompletten Ordner in den System-Papierkorb. Der Bank-Root ist geschützt.
- Während das Rechtsklick-Menü offen ist, bleibt der Browser samt rechter
  Spalte stehen; Hover-Einklappen ist ausgesetzt. Danach schließt sich das
  Preset-Menü erst, wenn die Maus den gesamten Menübereich verlässt.

## Modell- und Choice-Menüs

- Das OSC-Modellmenü nutzt denselben Browser, zeigt aber nur die Modelle der
  aktiven Familie (Braids oder Plaits) mit Name + einzeiligem, bei Bedarf
  abgeschnittenem Beschreibungstext. Alle Dropdown-Texte sind 16 pt
  (`popupRow`); die Modellnamen als OSC-Titel darüber sind 18 pt bold, die
  Beschreibung 16 pt regular und etwas abgedunkelt. Weil die Modellzeilen
  zwei Zeilen tragen, sind sie 48 px hoch (`presetPopup::twoLineRowH`)
  statt der 26 px der einzeiligen Menüs, max. doppelte Breite der
  Dropdown-Zeile inkl. Step-Buttons. Der Haken sitzt in der Namenszeile.
- Filter-Subtypes und die übrigen Choice-Dropdowns der Hauptseite laufen als
  einspaltige Root-Liste im selben Overlay; Breite = max. aus Dropdownbreite
  und benötigter Labelbreite (keine festen Mindestbreiten).
- Mod-Matrix-Quelle/-Ziel und IR nutzen denselben Browser. Das IR-Menü ist
  ohne künstliche Mindesthöhe kompakt und endet direkt an der Rahmenkante.

## Theme

Alle Farben werden beim Zeichnen aus den `polytheme`-Globals gelesen
(`background`, `control`, `text`, `dimText`, `accent`, `outline`). Ein
Theme-Wechsel benötigt daher nur `applyTheme()` → `repaint()`; Dark, Cream
und das optionale Video folgen automatisch.

## Save As mit Ordnerwahl

- **Save As** öffnet denselben themefarbenen Dialog wie bisher, ergänzt um eine
  FOLDER-Zeile über der NAME-Zeile (`shared/core/ui/PresetDialog.h`).
- Die Ordnerauswahl zeigt die Bank-Struktur als Pfade (`Presets`,
  `Presets / Braids`, …) im Theme-Popup-Menü. Vorbelegt ist der Ordner des
  aktuell geladenen Presets, sonst `Presets`.
- **New...** blendet eine kleine Zeile zum Anlegen eines neuen Unterordners
  ein; der Ordner wird beim Speichern angelegt. Namenskonflikte werden mit
  relativem Pfad abgefragt.
- **Open Folder** im Settings-Overlay (Abschnitt **USER FOLDER**) öffnet den
  User-Ordner `Documents/KLANG` mit Presets, Tutorials, Themes und ui.
- **Tutorial-Presets sind schreibgeschützt:** Presets mit `tutorial="..."` im
  XML-Root sind Referenzinhalt. Bei ausgewähltem Tutorial-Preset ist **Save**
  deaktiviert; **Save As** lehnt ein Ziel ab, das bereits ein Tutorial-Preset
  ist. Speichern unter anderem Namen/Ordner erzeugt ein normales Preset ohne
  Tutorial-Verweis und schließt das Tutorial-Fenster.

## Tags

- Presets können mehrere Tags tragen (`tags="Bass, Lead"` als Attribut am
  XML-Root, maximal 24 Zeichen pro Tag, `ALL` ist reserviert). Die Tags eines
  Presets liest der Editor beim Einlesen der Preset-Liste mit.
- **Preset-Browser:** Links neben den Ordner-/Preset-Spalten steht die
  Tag-Filter-Spalte, durch eine senkrechte Trennlinie von den Preset-Spalten
  getrennt. Oben steht **All Tags** (Standard: alle Presets), darunter die in
  der Bank verwendeten Tags alphabetisch. Klick filtert die Ordner- und
  Preset-Listen (mehrere aktive Tags wirken als UND-Filter; erneuter Klick
  entfernt einen Tag, All Tags setzt den Filter zurück). Reicht die Höhe für
  die Tags nicht, legt die Spalte weitere Tag-Spalten links daneben an und
  wächst entsprechend in der Breite. Der Filter gilt jeweils für das geöffnete
  Browser-Fenster; beim erneuten Öffnen ist wieder All Tags aktiv.
- **Save / Save As:** Unter der Beschriftung **TAGS** sitzen die Tag-Chips mit
  X (Abwählen) und ein Eingabefeld. Tags werden nur über das X am Chip
  entfernt (Backspace löscht nur Text im Eingabefeld). Enter (oder
  Komma/Semikolon) übernimmt den Text als Chip; bekannte Bank-Tags werden
  während der Eingabe passend vorgeschlagen und lassen sich per Klick, Tab
  oder Pfeiltaste + Enter übernehmen. Die Tags werden mit dem Preset
  gespeichert und über `saveDialogTags` im Dialogzustand erhalten.

## Erweiterungen

Neue Einträge oder Metadaten gehören in `buildPresetTree()` /
`buildFilterTree()` und `BrowserEntry`; die Zeichnung erfolgt zentral in
`BrowserPopup::paintColumn()`. Neue Dropdown-Menüs verwenden `BrowserPopup`
mit denselben Regeln aus `docs/film-design-system.md` (§9).
