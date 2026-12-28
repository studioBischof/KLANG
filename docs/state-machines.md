# KLANG Zustandsmaschinen

Komakte Landkarte der wichtigsten impliziten Zustände in KLANG. Sie ergänzt den
Code und die Tests; bei Änderungen an den genannten Pfaden zuerst hier die
Übergänge/Invarianten prüfen und dann Tests ergänzen.

## 1. Voice-Lifecycle und Stealing

**Kanonische Felder:** `Voice::active`, `stealing`, `pendingNote`,
`pendingVelocity`, `stealFadeGain/stealFadeDelta`, `env.isActive()`,
`familySwitchPending/familyFadingOut`, `filterNeedsCoeffs`.
**Einstiegspunkte:** Notenzuteilung (`noteOn` in `PluginProcessor.cpp`),
`startVoiceNow`, `processVoicePost`, `processBlock` (Steal-Fade/Pending-Note).

| Zustand | Beschreibung | Ereignisse / Übergänge |
|---|---|---|
| **Idle** | `active == false` | `noteOn` → **Active** (oder **Stealing**, wenn kein freier Voice-Slot) |
| **Active** | klingt, `active == true`, `stealing == false` | `noteOff` → **Releasing** (Env geht in Release); erneutes `noteOn` derselben Note → Reuse des bestehenden Stacks; `noteOn` bei vollem Pool → **Stealing** (höchste Note zuerst, ganze Unison-Gruppe); Modellwechsel → kurzer Family-Fade |
| **Releasing** | `active == true`, Envelope im Release | Envelope endet (`!env.isActive()`) → **Idle**; `noteOn` kann den Slot wiederverwenden |
| **Stealing** | `stealing == true`, alte Note blendet aus, `pendingNote` wartet | Fade fertig (`stealFadeGain <= stealFadeDelta`) → neuer Start mit frischem Oszillator, ggf. 3-ms-Fade-in, `stealing = false`, → **Active** (bzw. weiterer Pending-Note) |
| **Retrigger-Fade** | Steal-Mode `Retrigger`: alte Stimme blendet ~10 ms aus | danach Start der neuen Note bei 0 |
| **Family-Fade** | Braids↔Plaits-Wechsel: `familyFadingOut` → Engine-Tausch → Fade-in | endet in **Active** mit neuer Familie |

**Invarianten**

- Pro Voice existiert höchstens eine klingende Note; eine Unison-Note belegt
  `unison` Stimmen, Pegel `1/sqrt(unison)`.
- Zuteilung: erst gleiche Note wiederverwenden, dann freie Stimmen
  (Round-Robin), erst dann Steal der höchsten Notengruppe.
- Während `stealing` wird `pendingNote` erst nach abgeschlossenem Fade
  gestartet; die alte Stimme darf nicht weiterklingen.
- Bei nicht-endlichem Filterzustand wird der Voice-Filter zurückgesetzt
  (`filterNeedsCoeffs = true`), die Stimme bleibt aber im aktuellen Zustand.
- `noteOn`/`noteOff` mit Sustain/Latch halten den Zustand über das Pedal
  hinaus; `latchKill`/`Kill` leeren den Latch-Speicher.

## 2. Preset-Read-only und Undo/Redo

**Kanonische Felder/Funktionen:** `isTutorialPresetFile`,
`isTutorialFolderKey`, `updatePresetSaveButtonState`,
`applyPresetLoad`, `requestHistoryStep`, `processor.apvts.undoManager`,
`loadPresetState` / `applyStatePreservingUndoHistory`.

| Zustand | Bedingung | Erlaubte Aktionen |
|---|---|---|
| **Normal** | aktuelles Preset ist kein Tutorial-Preset | Save, Save As (neues/überschreibendes Preset), Preset-Wechsel, Parameter-Undo/Redo |
| **TutorialReadOnly** | `tutorial`-Attribut am Preset oder Ordner `Presets/Tutorial` | **Save deaktiviert** (Button grau); Save As erlaubt, entfernt den Tutorial-Link; Preset-Wechsel erlaubt; Ordner `Tutorial` ist für Umbenennen/Löschen/Neuanlage gesperrt |
| **Preset-Undo-Schritt** | `UndoManager`-Beschreibung beginnt mit `Load Preset` | Undo/Redo stellt den vollständigen State-Snapshot inkl. Preset-Key, Description und Tutorial-Link wieder her; Preset-Wechsel nutzen kurzen Fade |

**Invarianten**

- Ein Preset-Wechsel ist **ein** undoable Schritt mit vollem Zustandssnapshot;
  Parameteränderungen davor bleiben in der History erhalten.
- Host-State-Laden/Startup/Init (`loadState`) ersetzt den State und **setzt die
  Undo-History zurück** (`stateLoadGeneration` zählt hoch).
- Globale UI-Eigenschaften (`theme` fest Film, `numbersMode`, `animationMode`,
  Graph-Animationstoggles, `settingsOpen`, `masterFxOpen`) sind keine
  Preset-Parameter und werden beim Preset-Wechsel erhalten; Preset-Dateien
  speichern sie nicht. Alte Style-/Theme-/`monitor*`-Keys werden beim Laden
  entfernt (gui-state v10).
- Tutorial-Presets sind Factory-Referenzcontent und werden nie überschrieben.

## 3. Migrations-Orders (Preset-/Host-State-Kompatibilität)

**Kanonische Felder:** `PARAMETERS`/`PARAM`-ValueTree-Eigenschaften wie
`modMatrixOrder`, `levelPercentOrder`, `ladderOrder`, `lfoShapeOrder`,
`lfoDivisionOrder`, `envModeOrder`, `oscTriggerOrder`, `filterTypeOrder`,
`harmonicsOrder`, `timbreOrder`, `irMixOrder`, `bipolarDefaultsFixed`,
`tapeDriveGainComp`. **Einstieg:** `prepareState` (von `loadState` und
`loadPresetState` aufgerufen; Host-State schreibt in `getStateInformation`
den aktuellen Stand).

**Aktuelle Stände (Beispiele):** `modMatrixOrder = 14`,
`levelPercentOrder = 2`, `envModeOrder = 3`, die übrigen Order-Marker = `2`
(soweit vorhanden), `tapeDriveGainComp = 1`.

**Migrationskette (geordnet, idempotent):**

1. **Fehlende Parameter ergänzen** – neue Parameter bekommen ihren Default
   (Sonderfall `oscTrim`: Default ist `modelcatalog::modelTrimDb(shapeIndex)`).
2. **Modell-ID auflösen** – `modelId` am `shape`-PARAM wird über
   `modelcatalog::indexOfStableId` auf den aktuellen Master-Index aufgelöst;
   ohne `modelId` bleibt der numerische Wert als Fallback.
3. **Bereichs-Clamps** – alte Werte außerhalb neuer Ranges werden geklemmt
   (`irMix` > 25 → 25; `tapeDrive` < 0.2 → 0.2).
4. **Choice-/Level-Migrationen** – Order-Marker treiben einmalige Umsortierungen
   (z. B. `levelPercentOrder` 2: Sequencer-Schritte/Sustain in Prozent;
   `modMatrixOrder` 14: neue Tape-Ziele, bestehende Choice-Indizes bleiben
   unverändert).
5. **Tape-Drive-Gain-Normalisierung** – ohne `tapeDriveGainComp=1` wird
   `tapeOutGain` einmalig um `20*log10(kOld/kRef)` verschoben und der Marker
   gesetzt.
6. **Marker schreiben** – der gemergte State trägt die aktuellen Order-Werte.

**Invarianten**

- Migrationen sind **einmalig und idempotent**: Ein bereits migrierter State
  wird beim erneuten Laden nicht wieder verändert.
- Neue Choice-Einträge werden **am Ende angehängt**; bestehende Indizes bleiben
  stabil, damit alte Presets ihr Routing behalten.
- `shape` bleibt ein append-only Master-Index; die thematische Menüreihenfolge
  ist reine Anzeige (`displayOrder`).
- Unbekannte `modelId`/Index-Werte werden nicht verworfen, sondern über den
  numerischen Fallback bzw. `clampIndex` behandelt.
