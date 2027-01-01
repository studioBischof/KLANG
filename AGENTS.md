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

- **Standalone nur auf Hinweis:** `KLANG_Standalone`
  (`build/KLANG_artefacts/Release/Standalone/KLANG.exe`) wird nur auf
  ausdrücklichen Hinweis gebaut — nicht automatisch bei normalen Builds oder
  Checks. App-Icon ist `icons/KLANG_icon.svg` (K mit drei angedeuteten
  Sinuswellen wie das Landing-Page-Favicon, via `ICON_BIG`), ASIO im
  Standalone über `JUCE_ASIO=1`.

## Live-Daten: Presets, Tutorials, Themes (kein Rebuild nötig)

- **Content-Änderung = kein Build.** Solange es nur um Preset-Einstellungen,
  Tutorial-Text/Bilder, Themes oder UI-Styling geht, **keinen CMake-Build und
  kein Deploy** anstoßen (auch nicht „zur Kontrolle"): weder `KLANG_VST3`,
  `KLANG_CLAP` noch `KLANGRender` neu bauen. Die Änderungen werden direkt im
  User-Ordner `Documents/KLANG/` gepflegt:
  - Presets: `Documents/KLANG/Presets` (z. B.
    `Documents/KLANG/Presets/Tutorial/1 MasterFX Lab Mono.xml`)
  - Tutorials: `Documents/KLANG/Tutorials` (z. B.
    `Master-FX-Chain-Tutorial.md`, `Master-FX-Chain-Tutorial-Stereo.md`,
    `Compressor-Tutorial.md`, `compressor-transfer.svg`)
  - Themes: `Documents/KLANG/Themes`; UI-State: `Documents/KLANG/ui`
  - Tooltip-Texte: `Documents/KLANG/Tooltips.json` (Schlüssel = Control-/
    Parameter-ID, z. B. `cutoff`, `shape`, `save`; `_`-Schlüssel ignoriert;
    Vorlage wird beim ersten Start erzeugt; Preset-Beschreibungen stehen als
    `description="..."` im Preset-XML)
  - Settings-Credits/Danksagungen: `Documents/KLANG/Credits.json`
    (`heading`, `left`/`right` als String-Listen, je max. 6 Zeilen
    zweispaltig; Vorlage wird beim ersten Start erzeugt, eingebettete
    Fallback-Texte im Code)
- **Anwenden im Plugin:** Settings → **USER FOLDER** → **Rescan Folder**.
  Rescan aktualisiert die Preset-Liste, lädt Tooltip-Texte, GUI-/Theme-State
  und das aktuell gewählte Preset neu, wenn sich seine XML-Datei auf der
  Platte geändert hat, und lädt ein sichtbares Tutorial-Fenster aus
  `Documents/KLANG/Tutorials` neu (inkl. Bilder). **Open Folder** öffnet den
  User-Ordner `Documents/KLANG/` (Presets, Tutorials, Themes, ui). Alternativ
  das Preset im Browser erneut anklicken oder das Plugin-Fenster/die
  Plugin-Instanz schließen und neu öffnen.
- Tutorials aus `Documents/KLANG/Tutorials` haben Vorrang vor den
  eingebetteten Fallback-Kopien; neue Tutorials/Bilder dort werden ohne Build
  erkannt. `Rescan` überschreibt keine User-Dateien.
- **Tutorial-Bilder:** Erklärungsgrafiken als **SVG** anlegen (Vektor, kein
  Bitmap) mit einer gültigen, neutralgrauen Default-Palette, damit die Datei
  auch in Vorschau/ externen Viewern korrekt aussieht (keine `{{...}}`-Tokens
  im Roh-SVG!). Der Viewer mappt die Sentinel-Farben `#1C1C1C` (panel),
  `#2A2A2A` (control), `#F2F2F2` (text), `#A6A6A6` (muted), `#C8C8C8`
  (accent), `#505050` (stroke) beim Laden und beim Theme-Wechsel auf die
  aktiven Theme-Rollen. Bitmap-Bilder (PNG/JPG) nur als Ausnahme und dann
  farbneutral in Grautönen (keine Theme-/Akzentfarben wie Cyan).
- **User-Ordner NICHT automatisch mit Factory-Content syncen.** Der User-Ordner
  `Documents/KLANG/` wird nur auf ausdrückliche Anweisung des Nutzers in die
  Repo-Factory übernommen. Ohne diese Freigabe bleibt der Factory-Stand in
  `presets/`, `themes/` und den eingebetteten Tutorials unverändert; lokale
  Experimente im User-Ordner werden weder beim Build noch bei Checks
  gespiegelt. Fordert der Nutzer einen Sync ausdrücklich an:
  - `Documents/KLANG/Presets` → `presets/`
  - `Documents/KLANG/Themes` → `themes/`
  - `Documents/KLANG/Tutorials` → `docs/Compressor-Tutorial.md` /
    `docs/tutorials/*` (die eingebetteten Tutorial-Dateien in CMake)
  Danach erst bauen/release; die bisherigen Repo-Factory-Dateien sind nur der
  letzte eingebettete Stand. Bei Bedarf vorher Committen bzw. prüfen.
- **Backup = Git-History + Releases:** Kein zusätzlicher Backup-Ordner nötig.
  Vor dem Übernehmen aus dem User-Ordner den bisherigen Factory-Stand
  committen bzw. die Änderungen prüfen; bei Bedarf alten Stand per
  `git restore --source=<commit> -- presets/ themes/ docs/Compressor-Tutorial.md docs/tutorials`
  zurückholen. Alte Release-Builds (GitHub Releases) enthalten den Stand
  zusätzlich eingebettet. Nie committeten User-Content gibt es nur im
  User-Ordner.
- **Build bleibt Pflicht** für Code-, DSP-, UI-Layout- und neue
  Parameter-/Schema-Änderungen.

### Tooltip- und Textänderungen (kein Build)

- **Tooltip-Stil:** Titelbegriffe nicht in der Erklärung wiederholen. Wörter,
  die bereits im Control-/Eintrags-Titel stehen (z. B. `LFO 1 Half`,
  `Amp Atk`, `Filter/Cutoff`), im Tooltip-Satz nicht erneut nennen; nur den
  Effekt/Charakter in einem Satz beschreiben (Beispiel: Titel `LFO 1 Half` →
  „Runs at the slower rate with the same waveform and fades.“). Das gilt für
  alle neu generierten Tooltips und Textvorschläge.
- Reine Wortlaut- und Tooltip-Änderungen ausschließlich in den Textdateien
  unter `Documents/KLANG/` vornehmen (z. B. `Tooltips.json`,
  `ui/settings.json`, `ui/*.json`, `Credits.json`).
- Dafür **keinen CMake-Build, kein Deploy und keinen `run-checks`-Lauf**
  anstoßen – auch nicht „zur Kontrolle“.
- Keine Texte in C++-Fallbacks/Defaults nachziehen, solange ohnehin kein
  Code-Build ansteht. Eingebettete Defaults und ggf. neue Keys werden erst
  beim nächsten Release oder bei einem aus anderen Gründen notwendigen Build
  übernommen.
- Ein Build/Check ist nur nötig, wenn sich das Code-Verhalten ändert (neue
  Tooltip-Logik, neue UI-Controls, Layout/Schema/Parameter); danach die
  Textdateien wie gewohnt mitpflegen.

## Verifikations-Pipeline (headless)

- **Feature-Entwicklung: nicht zu viel testen.** Während der Planung und
  Umsetzung neuer Features/Fixes keine vollständige Testpipeline nach jedem
  Zwischenschritt fahren (kein `run-checks.ps1`, keine Audio-Safety-, Nulltest-,
  Layout-/Content- oder MCP-Gates als Zwischenkontrolle). Ein normaler
  CMake-Build des benötigten Targets (z. B. `KLANG_VST3`) plus kurzer Host-Test
  reicht für die Iteration. Erst beim **Release** (oder auf ausdrückliche
  Anweisung des Nutzers) die echten Tests/Prüfungen für die Plugin-Dateien
  fahren.
- **Builds/Unit-Tests nur für den Release-Zyklus (Nutzer-Vorgabe):** Bei
  lokalen Feature-Änderungen und -Entwicklungen **keine** Unit-Tests laufen
  lassen und kein `KLANGRender` nur zur Zwischenkontrolle bauen — auch keine
  `--unit-tests`- oder Probe-Läufe „zur Sicherheit". Lokal reicht der Build
  des benötigten Targets (z. B. `KLANG_VST3`) plus kurzer Host-Test durch den
  Nutzer. Die vollständigen Tests (Unit-Tests, `KLANGRender`-Probes,
  `run-checks.ps1`) sind dem Release-Zyklus bzw. einer ausdrücklichen
  Anweisung des Nutzers vorbehalten.
- Beim Release / auf Anweisung: `pwsh tools/run-checks.ps1` laufen lassen (baut
  `KLANGRender`, 40 Gate-Checks inkl. Unit-Tests, Layout- und
  Content-Validierung, `--check-mcp` + Doku-Sync, Nulltest-Hashes, advisory
  Benchmark). Erwartet:
  `run-checks: pass=40 fail=0 known-fail=0 nulltest=11/11 bench=14/14 ...`.
- **Audio-Safety ist Gate:** `KLANGRender --check-audio-safety` (225 Fälle).
  Details zu Schutzstufen, Schwellen und Matrix: `docs/audio-safety.md`.
  Schwellen nicht anheben, um einen Fehler zu verstecken.
- **Pre-push-Hook:** `.githooks/pre-push` (aktiv über lokales
  `core.hooksPath=.githooks`) startet vor jedem Push `tools/run-checks.ps1`.
  Bypass nur bewusst mit `git push --no-verify`.
- **Lokale Builds:** Für den laufenden Gegencheck in Bitwig reicht
  `KLANG_VST3`; `KLANG_CLAP` nur einmalig vor einem Release oder auf
  ausdrückliche Anforderung bauen. Die volle Testpipeline läuft in
  GitHub Actions bzw. vor einem Release, nicht nach jedem lokalen Build.
- **Post-Build-Kopplung:** `KLANG_RUN_CHECKS_AFTER_BUILD` (Default `OFF`) hält
  lokale Builds schnell: ohne Freigabe werden weder `KLANGRender` noch
  `run-checks.ps1` mitgebaut/-gestartet. Für einen vollständigen Lauf vor
  Release/CI explizit `-DKLANG_RUN_CHECKS_AFTER_BUILD=ON` konfigurieren oder
  `pwsh tools/run-checks.ps1` separat ausführen (GitHub-Actions
  `checks.yml` erledigt das).
- **Referenz-Hashes:** `tools/reference-hashes.json` nur bei beabsichtigten
  Klangänderungen und mit Freigabe per `run-checks.ps1 -UpdateReferenceHashes`
  aktualisieren.
- **Benchmark:** advisory gegen `tools/bench-baseline.json` (Warnung >1,35×,
  Fehler >2,0× Min-Zeit); `-SkipBench`, `-UpdateBenchBaseline`.
- **Layout/Content:** `tools/spacing-expect.json` + `--verify-layout`,
  `--validate-content` (Presets/Themes/Tutorial-SVGs) sind Gate-Checks.
- Pipeline-Teilchecks separat: `-SkipBuild`, `-Quick`, `-SafetyOnly`,
  `-SkipNulltest`, `-SkipBench`, `-BuildDir`.

## Host-Tests

- Bitwig-Tools (`tools.bitwig.*`) für Gerät einfügen/entfernen und Fenster
  öffnen; keine Änderungen an fremden Tracks/Devices.
- Nach dem Test temporäre GUI-Zustände (`ui/gui-state.json`) wiederherstellen.

## Projekt

- Hauptbaum `KLANG` nicht mit unfertigen Experimenten vermischen.
- Testvarianten in separaten Worktrees bauen; Quellen/Patches unter
  `polyMutable/klang-crt-src/` dokumentieren.
- Keine Commits/Pushes ohne Freigabe.
- Details zum Film-Postprocess (GPU/CPU): `docs/ui/film-postprocess.md`.
