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
