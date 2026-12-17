# KLANG — Agenten-Regeln

Gilt für alle Agenten, die in diesem Repository arbeiten.

## Screenshots und Tests

- **Kein Fokusklau.** Fenster nie mit `SetWindowPos(TOPMOST)` /
  `SetForegroundWindow` nach vorn holen, nur um sie zu fotografieren.
- **Headless zuerst:** `KLANGRender --theme-snapshot` (CPU-Pfade, Layout,
  Farben) ohne Fenster nutzen.
- **Verdeckte Fenster:** Windows Graphics Capture (WGC) über das Handle;
  Fallback `PrintWindow(PW_RENDERFULLCONTENT)` nur nach Schwarz-Check.
- Bildschirmkopie nur, wenn das Fenster ohnehin sichtbar ist.
- Das Öffnen des Plugin-Fensters in Bitwig ist hostgesteuert und kurz sichtbar;
  danach im Hintergrund lassen.

## Build-/Test-Workflow (CRT/UI)

1. VST im Host **schließen** (Gerät entfernen bzw. Fenster zu).
2. Bauen und deployen (`cmake --build build --config Release --target KLANG_VST3`).
3. Neu einfügen/öffnen — immer den **aktuellen** Eintrag verwenden.

Sonst hält der Plugin-Host die alte DLL, und im Bitwig-Browser entstehen
Mehrfacheinträge.

- **Deploy-Ordner sind reine Plugin-Ordner:** Gebaute VST3 nur nach
  `../VST3`, gebaute CLAP nur nach `../Clap` ablegen. In beiden Ordnern
  liegen ausschließlich die Plugin-Bundles — keine Manuals, Skripte oder
  sonstigen Dateien.

- Erscheint ein VST in Bitwig mehrfach mit gleichem Namen (z. B. `KLANG`),
  ist der **neueste Build immer der unterste Eintrag** in der Liste. Immer
  diesen untersten Eintrag wählen/öffnen.

## Live-Daten: Presets, Tutorials, Themes (kein Rebuild nötig)

- **Nur Einstellungen/Text/Bilder geändert? Kein CMake-Build, kein Deploy.**
  Presets, Tutorials (Markdown + Bilder), Themes und UI-Styling sind
  Laufzeitdaten im User-Ordner `Documents/KLANG/`:
  - Presets: `Documents/KLANG/Presets` (z. B.
    `Documents/KLANG/Presets/Tutorial/Compressor Lab.xml`)
  - Tutorials: `Documents/KLANG/Tutorials` (z. B.
    `Compressor-Tutorial.md`, `compressor-transfer.png`)
  - Themes: `Documents/KLANG/Themes`; UI-State: `Documents/KLANG/ui`
- **Anwenden im Plugin:** Settings → **PRESET FOLDER** → **Rescan Folder**.
  Rescan aktualisiert die Preset-Liste, lädt das aktuell gewählte Preset neu,
  wenn sich seine XML-Datei auf der Platte geändert hat, und lädt ein
  sichtbares Tutorial-Fenster aus `Documents/KLANG/Tutorials` neu (inkl.
  Bilder). Alternativ das Preset im Browser erneut anklicken oder das
  Plugin-Fenster/die Plugin-Instanz schließen und neu öffnen.
- Tutorials aus `Documents/KLANG/Tutorials` haben Vorrang vor den
  eingebetteten Fallback-Kopien; neue Tutorials/Bilder dort werden ohne Build
  erkannt. `Rescan` überschreibt keine User-Dateien.
- **Repo-Dateien sind für Release/Factory:** `presets/`, `themes/`,
  `docs/Compressor-Tutorial.md` und `docs/tutorials/*` werden für den
  nächsten Build/Release eingebettet. Lokale Tests/Preset-/Theme-Experimente
  dafür nicht jedes Mal in den Repo-Factory-Ordnern oder in CMake einbetten;
  erst beim nächsten Release-Build übernehmen.
- **Build bleibt Pflicht** für Code-, DSP-, UI-Layout- und neue
  Parameter-/Schema-Änderungen.

## Host-Tests

- Bitwig-Tools (`tools.bitwig.*`) für Gerät einfügen/entfernen und Fenster
  öffnen; keine Änderungen an fremden Tracks/Devices.
- Nach dem Test temporäre GUI-Zustände (`ui/gui-state.json`) wiederherstellen.

## Projekt

- Hauptbaum `KLANG` nicht mit unfertigen Experimenten vermischen.
- Testvarianten in separaten Worktrees bauen; Quellen/Patches unter
  `polyMutable/klang-crt-src/` dokumentieren.
- Keine Commits/Pushes ohne Freigabe.
- Details zum CRT-Effekt: `docs/ui/crt-monitor.md`.
