# KLANG — nächste Session (Stand 18.12.2026)

Diese Datei ist als Einstieg für eine neue Session gedacht: kurzer Ausgangsstand,
offene Punkte und der Arbeitsplan für Braidforge / Braids-Algorithmen.

## 1. Ausgangslage

- **KLANG 1.6 ist veröffentlicht:**
  - Commit `cff0de4` (`fix(ui): show AUX OSC title value as a percentage`)
  - Tag `v1.6`
  - GitHub-Release mit `KLANG-1.6-win64.zip`
  - `main` ist gepusht und sauber (`git status` clean)
- **Deployt:** `../VST3/KLANG.vst3` und `../Clap/KLANG.clap` (jeweils aktueller Build).
- **Letzte Fixes in 1.6:**
  - AUX-OSC-Prozentwert erscheint beim Ziehen im Titel (z. B. `50.00%`) –
    Ursache war `SliderAttachment`/`ParameterFormatting.h`; `auxOscLevel` fehlte dort.
  - Keine dauerhafte Prozentanzeige rechts neben dem Titel mehr.
  - Tooltips für NOISE/AUX-OSC entfernt.
  - `FILTER`-Caption wird im AUX-Modus ausgeblendet.
  - Regressionstest `--aux-drag-snapshot` in `src/RenderTest.cpp` prüft die Titelausgabe.

### Plaits: Status

Plaits ist für 1.6 inhaltlich abgeschlossen:

- 58 Modelle: 16 Original + 8 Plaits v1.2 + 34 Plaits Palette
- Modellmenü mit Trennern/Firmware-Überschriften (`PLAITS V1.2`, `PLAITS PALETTE`)
- Native Stereo für String Machine und stereo-fähige Palette-Engines
- AUX-OSC-Blend inkl. Chords/Swarm mit Pan Spread
- Beschreibungen, Level-Kalibrierung, Tests und Doku

**Ein optionaler Restpunkt (nicht begonnen, nur auf Zuruf):**
Plaits „String“ aus der Original-Bank (Modell 11, global 58) läuft mono mit
AUX = roher Exciter. Im Palette-/Alt-Firmware-Referenzcode
(`inharmonic-string`) existiert ein Stereo-Zweig (drei Saiten fest links/Mitte/
rechts gepannt, Exciter entfällt). Portierung wäre möglich, wurde aber nicht
angefragt/umgesetzt.

## 2. Fokus der nächsten Session: Braidforge 1.0.1 → Braids-Algorithmen

Ziel: Braidforge 1.0.1 **privat lokal** als Test-Prototyp bauen, die Algorithmen
anhören und eine Auswahl treffen. Danach **Clean-Room** in KLANG umsetzen.

### Regeln (wichtig)

- **Braidforge-Code bleibt privat:** nicht committen, nicht pushen, nicht
  veröffentlichen, nicht in das KLANG-Repo kopieren.
- Testprojekt **außerhalb des Hauptbaums** anlegen, z. B.
  `C:\Users\bjoern\Documents\OpenCode\braidforge-prototype` oder im Temp-Ordner.
- Keine Braidforge-Quellen in KLANG übernehmen; die spätere KLANG-Implementierung
  entsteht eigenständig anhand von Verhalten, Messungen und Anforderungen.
- Keine Pro-/Qwen-Modelle ohne ausdrückliche Freigabe des Nutzers starten.
- Keine Commits/Pushes ohne Freigabe (gilt weiterhin laut `AGENTS.md`).

### Schritt 1 — Quelle beschaffen (aktuell Blocker)

- Braidforge 1.0.1 wurde bisher **nicht gefunden**:
  - Suche in `Documents/OpenCode`, Downloads, Desktop, Dokumenten ohne Treffer.
- **Nutzer muss Pfad / Archiv / Download-URL nennen.**
- Danach: entpacken, Lizenz/README prüfen, Buildsystem und Plattform
  identifizieren (CMake/Makefile, Windows-kompatibel?).

### Schritt 2 — Privaten Test-Prototyp bauen

- Separates Verzeichnis und separater Build-Ordner, getrennt von KLANG.
- Standalone oder VST3 bauen und in Bitwig/Standalone öffnen.
- Sicherstellen, dass sich alle Braidforge-Algorithmen umschalten und mit
  gleichen Testnoten/Parametern anhören lassen.
- Ggf. kleine Test-Presets/Notizen anlegen (privat, nicht im KLANG-Repo).

### Schritt 3 — Inventar & Abgleich mit KLANG-Braids

- Aktueller KLANG-Braids-Bestand: **47 Modelle** (`braidsCount = 47` in
  `src/core/ModelCatalog.h`).
- Relevante Stellen:
  - `src/engines/braids/BraidsEngine.h`
  - `src/engines/braids/ModelInfo.h`
  - `src/core/ModelCatalog.*`
  - `vendor/eurorack/braids/` (DSP)
- Für jeden Braidforge-Algorithmus notieren:
  - Name und Quellkategorie
  - Parameter/Makros (3 Regler, Morph, Timbre, Color …)
  - Klangcharakter und Einsatzbereich
  - Besonderheiten: Stereo, Noise/AUX, Trigger-Verhalten, Antialiasing, Pegel
  - Mapping auf bestehende KLANG-Parameter / vorhandene Braids-Modelle
- Ergebnisliste: bereits vorhanden / Variante / neu.

### Schritt 4 — Audition & Auswahl

- Vergleichshören mit einheitlichen Testfällen:
  - kurze und lange Noten, tiefe und hohe Lagen, Morph-/Parameter-Sweeps
  - ggf. mit/ohne Filter und mit gleicher Lautheit
- Pro Algorithmus kurze Notiz mit Empfehlung.
- **Nutzer entscheidet**, welche Algorithmen in KLANG übernommen werden.
- Auswahl und Notizen in dieser Datei oder einem neuen Planungsdokument
  festhalten.

### Schritt 5 — Clean-Room-Implementierung in KLANG

- Neue Braids-Engine(s) in `src/engines/braids/` bzw. `vendor/eurorack/braids/`
  ergänzen; **bestehende 47 Modell-Indizes nicht verschieben** (Preset-Kompatibilität).
- `src/core/ModelCatalog.*` und `src/engines/braids/ModelInfo.h` erweitern
  (Name, Beschreibung, Makros, ggf. AUX-Beschreibung).
- Parameter-/CLAP-/Mod-Matrix-Anbindung nur ergänzen, wenn nötig.
- Level-Kalibrierung mit `tools/osc_level_check.cpp` / vorhandenen Trims prüfen.
- `src/RenderTest.cpp` um Klang-/Pegel-Checks erweitern.
- Doku aktualisieren: `docs/KLANG-Manual.md`, `CHANGELOG.md`, ggf.
  `docs/Clap+Mod-Matrix-Desitinations.md`.
- Release-Vorbereitung: Content aus `Documents/KLANG` in Repo-Factory übernehmen
  (Presets/Themes/Tutorials), Version in `CMakeLists.txt` setzen, VST3/CLAP bauen
  und deployen, Release `v1.7` (bzw. nächste Version) vorbereiten.

## 3. Wichtige Befehle

Im Repo `C:\Users\bjoern\Documents\OpenCode\KLANG`:

```powershell
# KLANGRender bauen
& 'C:\Program Files\Microsoft Visual Studio\18\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe' --build build --config Release --target KLANGRender

# VST3 bauen + deployen (nach ../VST3)
& 'C:\Program Files\Microsoft Visual Studio\18\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe' --build build --config Release --target KLANG_VST3

# CLAP bauen + deployen (nach ../Clap)
& 'C:\Program Files\Microsoft Visual Studio\18\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe' --build build-clap --config Release --target KLANG_CLAP
```

Wichtige Checks mit `build\KLANGRender_artefacts\Release\KLANGRender.exe`:

- `--check-aux-osc`
- `--check-internal-spread`
- `--check-modmatrix`
- `--osc-switch-test`
- `--check-default`
- `--aux-drag-snapshot out.png preset.xml 0.5` (AUX-Titelprozentwert)

Host-Test-Workflow:

1. VST3 in Bitwig schließen (Gerät entfernen/Fenster zu).
2. Bauen und deployen.
3. Neuesten (untersten) KLANG-Eintrag neu einfügen/öffnen.
4. Fenster nicht in den Vordergrund holen; Snapshots headless über `KLANGRender`.

Deploy-Ordner (`../VST3`, `../Clap`) enthalten ausschließlich Plugin-Bundles.

## 4. Bekannte Stolpersteine

- `--check-title-values` und `--check-numbers-mode` liefern im aktuellen Stand
  Exit-Code 1 (`title or knob not found` bzw. `shown=yes` trotz Exit 1). Das war
  nicht Teil der 1.6-Abnahme; vor Nutzung kurz prüfen, ob die Helfer veraltet sind.
- Der Tag `v1.6` und das Release-Asset wurden mehrfach per Force-Update
  aktualisiert. Nach neuen Fixes jeweils `--force` und Asset neu hochladen.
- GPU-/CRT-Rendering und Screenshots: siehe Regeln in `AGENTS.md` (kein Fokusklau,
  WGC/`PrintWindow`-Fallback, headless zuerst).
