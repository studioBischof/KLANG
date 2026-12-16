# KLANG – aktueller Projektstand (16.12.2026)

Dieses Dokument fasst den Gesamtstand der heutigen Arbeiten zusammen: Hauptbaum
`KLANG`, CLAP-Worktree `KLANG-clap`, Doku, UI-Themes, Preset-Handling und
Performance-Optimierungen. Basis-Commit vor diesem Stand: `0219057`.

## 1. Bäume und Commits

- **Hauptbaum:** `C:\Users\bjoern\Documents\OpenCode\KLANG` (Branch `main`,
  Stand `e95a9ea`)
  - Enthält die produktiven VST3-/Standalone-Quellen, das Manual, die
    Preset-/Theme-UI-Änderungen und die Planungsdokumente.
  - Enthält seit Merge-Commit `2190031` auch die beiden Commits aus
    `clap-prototype` (`fab07be` CLAP-Prototyp/Performance-Heuristiken,
    `bc9a70c` R4-Optimierungen). Der CLAP-Prototyp bleibt über die
    Build-Option `KLANG_CLAP_PROTOTYPE` (Default `OFF`) abgeschaltet; der
    normale VST3-/Standalone-Build ist davon unverändert.
- **Theme-UI-Commit:** `e95a9ea` – HSB-Picker für Highlight, Follow Text
  Styling, Background nur über HUE/BRIGHTNESS/SATURATION, Load/Save Theme
  (XML), kompakteres Settings-Overlay, Titel `KLANG` in Highlight-Farbe.
- **CLAP-Worktree:** `C:\Users\bjoern\Documents\OpenCode\KLANG-clap`
  - Branch `clap-prototype` (auf `bc9a70c`, in `main` gemergt).
  - Enthält den CLAP-Prototyp mit polyphoner Modulation sowie die neuen
    Performance-Optimierungen in `PluginProcessor`, `MasterFx` und
    `RenderTest`.
  - Teilt die Theme-/Preset-UI-Änderungen mit dem Hauptbaum.
- **Nicht versioniert (extern/lokal):**
  - `vendor/clap-juce-extensions/` (separater Git-Clone der
    free-audio/clap-juce-extensions, lokal im Worktree; dort ist
    `src/wrapper/clap-juce-wrapper.cpp` angepasst).
  - Build-Ordner `build-clap/`, `build-vst/` (und `build/` im Hauptbaum).
  - Patch-/Testnotizen unter `..\polyMutable\klang-clap-src\`, u. a.
    `clap-prototype.patch`.

## 2. Dokumentation

- `docs/KLANG-Manual.md` – vollständiges kombiniertes Manual:
  - Abschnitt **Theme and Appearance** (Theme-Slots, Highlight/HSB-Picker,
    Follow Text Styling, TEXT + LINES + FILLS, BACKGROUND, MONITOR, Load/Save/
    Reset Theme, Persistenz in `gui-state.json`, Presets ohne Theme-Daten).
  - OSC-Modes: Index aller 47 Braids- und 16 Plaits-Modes mit Sprunglinks und
    je einem Eintrag **What / Effect / Use / Details**.
  - CLAP-Parameterreferenz, Filterklassen mit Klangcharakter, Master-FX-Kette
    (IR, M/S-Compressor, Tape inkl. Einstellungen) und alle 77
    Modulationsmatrix-Ziele.
  - Interne Sprunglinks sind reine Markdown-Überschriften-Anker (Obsidian-
    kompatibel, prozentkodiert); keine HTML-`<a id>`-Anker mehr.
- `docs/Clap+Mod-Matrix-Desitinations.md` – englische Referenz aller 77
  Matrixziele (What / Effect / Use / Details) mit Sprungindex.
- `docs/r4-klangneutral-plan.md` – detaillierter Arbeitsplan für „R4
  klangneutral“ (Ausgangslage, Messwerte, Code-Stellen, Hebel P1–P5,
  Test- und Abnahmekriterien) für eine neue Session.
- Release-Staging in `CMakeLists.txt`: `KLANG-Manual.md` und
  `Clap+Mod-Matrix-Desitinations.md` werden neben das VST3-Artefakt und in
  den gemeinsamen `VST3`-Ordner kopiert; `VST3\KLANG-Manual.md` ist aktuell.

## 3. Theme- und Settings-UI

Dateien: `shared/UiTheme.h`, `shared/ui/PolyWidgets.h`, `src/PluginEditor.cpp`,
`src/PluginEditor.h`.

- **Per-Theme Highlight Color:**
  - Erste Zeile unter **TEXT + LINES + FILLS** (Label `HIGHLIGHT`, Swatch +
    Hex-Anzeige, Popup mit R/G/B-Reglern `0–255`, Hex-Feld `#RRGGBB` und
    HSB-Reglern **HUE / BRIGHTNESS / SATURATION**; letzter Hue bleibt bei
    Schwarz/Grau erhalten).
  - **FOLLOW TEXT STYLING** im Highlight-Color-Popup direkt unter dem
    Saturation-Regler (pro Theme, Default **an**): an = Highlight durchläuft
    dieselbe Hue/Brightness-Stilisierung wie Texte, Linien und Flächen; aus =
    Highlight bleibt exakt die gewählte Farbe.
  - Wachstums-/Reset-Defaults pro Theme: Dark `#84FFE5`, Terminal `#00FFD5`,
    Atari `#000000`, Inverse `#FDFDFD` (entsprechen den bisherigen effektiven
    Akzentfarben).
- **Background:**
  - Die Background-Farbe wird ausschließlich über **HUE / BRIGHTNESS /
    SATURATION** gewählt; der COLOR-Picker ist entfernt.
  - `HUE` (früher `TINT`), `BRIGHTNESS` und `SATURATION` bearbeiten direkt die
    HSB-Komponenten der Background-Farbe; die resultierende Farbe wird pro
    Theme als `backdropColor0…3` gespeichert.
  - Bisherige Theme-Standardhintergründe bleiben erhalten (Dark `#1B1D22`);
    alte `backdropBrightness`/`backdropSaturation`/`backdropTint`-Werte werden
    beim Laden automatisch in eine Farbe migriert.
- **Load Theme / Save Theme:** Links neben **Reset Theme** im Settings-Overlay.
  OS-Dateidialoge mit Standardordner `Dokumente/KLANG/Themes`. Save Theme
  speichert den ausgewählten Slot als `<SlotName>.xml` (`KLANGTheme`-XML mit
  Highlight-Farbe, Follow-Schalter, Text-Style, Background-Farbe und
  Monitor-Curve/Scan/Glow); Load Theme lädt eine solche XML-Datei in den
  ausgewählten Slot, schreibt sie in `gui-state.json` und speichert sie
  normalisiert als Slot-Default unter `Dokumente/KLANG/ui/theme-defaults/<slot>.xml`.
- **Reset Theme** stellt den gespeicherten Slot-Default wieder her (geladenes
  Theme-XML, falls vorhanden; sonst eingebaute Factory-Defaults).
- **Factory-Settings:** `themes/Dark_Orange.xml` und `themes/Dark_Standard.xml`
  werden als Zip (`KlangThemes`) eingebettet und beim ersten Start in
  `Dokumente/KLANG/Themes` installiert, wenn der Ordner leer ist (vorhandene
  Themes werden nicht überschrieben). Die Factory-Presets unter `presets/`
  entsprechen dem aktuellen Preset-Bank-Stand (`Folderidoo`, `Saturatisfying`,
  aktualisiertes `Harmonium`; `Fold Flute` entfernt) und werden ebenfalls nur
  in einen leeren Preset-Ordner installiert.
- **Reset Theme** ohne geladenen Slot-Default entfernt `highlightColor*`,
  `highlightFollowTextStyle*` und `backdropColor*` (Fallback auf die
  eingebauten Factory-Defaults).
- Der Titel `KLANG` nutzt die Highlight-Farbe des Themes.
- Der Settings-Overlay-Footer ist kompakter; der Close-Button sitzt rechts auf
  Unterkante der Credits-Zeilen.
- Presets speichern keine Theme-/GUI-Style-Properties (`removePerThemeStyleProperties`).
- GUI-Settings-Schema in `PolyWidgets.h` auf Version 17 erhöht (Texte
  `HIGHLIGHT`, `HIGHLIGHT COLOR`, `R/G/B`, `HEX`, `COLOR`, `HUE`,
  `FOLLOW TEXT STYLING`, `Load Theme`, `Save Theme`).

## 4. Preset-Browser und XML-Dateinamen

- `presets/Braids/High&Saw.xml`: `preset`-Attribut korrekt als
  `High&amp;Saw.xml` escaped; alle 32 Preset-XMLs sind valide.
- `parsePresetXmlFile()` in `src/PluginEditor.cpp`: lädt auch alte, fehlerhafte
  Preset-Dateien mit nacktem `&` im XML (bare Ampersands werden beim Parsen
  reparaturweise escaped); JUCE schreibt neue Presets regulär XML-escaped.
- `loadPreset()` liefert `bool`; Prev/Next überspringt nicht lesbare Presets
  statt hängen zu bleiben.
- Save-As-/Rename-Dialoge:
  - Erlaubt: Buchstaben (inkl. Umlaute), Zahlen, Leerzeichen, `_`, `-`, `+`,
    `&`.
  - Andere Sonderzeichen werden mit Inline-Fehler im Dialog abgelehnt
    (`PresetNameDialog::validateName` in `shared/ui/PresetDialog.h`);
    `sanitizePresetFileName` nutzt dieselbe Whitelist.

## 5. CLAP-Prototyp und Modulationsmatrix (in `main` integriert, Build-Option OFF)

- Alle 77 internen Matrixziele mit stabilen IDs `0–76`; neue IDs `64–69` für
  Plaits-Parameter, `70` = `Filter/Drive`, `71–76` = LFO1/2 Delay/Fade/
  FadeOut.
- Alle Matrixziele als Host-Parameter; in CLAP zusätzlich **55 polyphone
  Targets** (`PER_NOTE_ID`, `PER_KEY`, `PER_CHANNEL`, `PER_PORT`), VST3 bleibt
  global.
- Interne/Zusätzliche Ziele: Voice Amp/Pan, Bend Range, Osc FM/Trigger,
  Env-Strength/Trig, Seq Notes/Pitch, Plaits-Makros, `Filter/Drive`,
  LFO-Delay/Fade/FadeOut; Voice-Amp/Pan jetzt auch in VST3.
- Dokumentation: `docs/Clap+Mod-Matrix-Desitinations.md` und Manual-Abschnitt
  „CLAP Polyphonic Host Parameters“.
- Build-Option `KLANG_CLAP_PROTOTYPE` (Default `OFF`); CLAP-ID
  `com.studiobischof.klang`.

## 6. Performance-Stand

Low-Risk-Punkte 1–5 (bereits umgesetzt, bit-exakt):

- Envelope-Modulations-Fastpath (ADSR-Parameter-/Trigger-Aufrufe werden
  blockweise übersprungen, wenn kein internes Env-Ziel aktiv ist).
- Scratch-Arrays pro `processBlock` wiederverwendet, Zero-Initialisierungen
  reduziert.
- CLAP-Mod-Injektion nur bei gesetzten `clapModMask`-Bits; Envelope-Schleife
  via `clapEnvModActive`; Pending-Lookup per Hash-Direktcache.
- `baseCutoffNoteNum` pro Block gecacht, `log2` nur bei Per-Voice-Cutoff;
  Makeup-Cache pro Voice/Chunk; Filterpack-/Coeff-Sharing optimiert.

Größere Hebel (getestet):

| Hebel | Status | Bemerkung |
|---|---|---|
| R1 Tape-Hysterese + 2× OS bei Saturation 0 überspringen | behalten | bit-exakt; 24v-FX sat0 ca. 2,1 ms → 1,68 ms min (~−21 %) |
| R2 32K-Ringpuffer aus `Voice` auf Heap | behalten | bit-exakt; ca. 1–2 % |
| R6 Resampler-Fastpath 1:1 / 2:1 | behalten | bit-exakt; ca. 1–2 % |
| R3 Compressor linear statt dB-Roundtrip | verworfen | nur ~0,4 %, 1 LSB Abweichung |
| R4 `filterChunk` 16 → 32 | verworfen | 10–13 % schneller, aber deutlich klangverändernd → zurück auf 16 |
| R5 Braids 96 kHz → 48 kHz | nicht umgesetzt | zu invasiv (Pitch/Aliasing) |

Benchmark-Fall `24v unison8x3 Braids K35-OS FX tapeSat0` ist in
`src/RenderTest.cpp` ergänzt. Aktueller Stand: 24v noFX ca. 1,42 ms min, 24v FX
ca. 2,08 ms min (Budget bei 48 kHz/512 Samples: 10,67 ms). Referenz-WAVs sind
bit-exakt zu den Ausgangs-Hashes; Details, Messwerte und der nächste Ansatz
stehen in `docs/r4-klangneutral-plan.md`.

## 7. Builds, Tests und Deploy-Stände

- Hauptbaum `KLANG_VST3` und `KLANGRender`: nach dem Merge von
  `clap-prototype` und dem Theme-UI-Commit gebaut (Release, 16.12.2026
  13:44). Shared VST3 `..\VST3\KLANG.vst3` ist SHA-gleich mit dem
  Build-Artefakt (enthält `Load Theme` / `Save Theme`); Manual-Kopie
  `..\VST3\KLANG-Manual.md`.
- Worktree `KLANG_CLAP`: früherer Release-Build und Kopien nach
  `..\CLAP\KLANG.clap` sowie `%LOCALAPPDATA%\Programs\Common\CLAP\KLANG.clap`.
  Achtung: Der R4-Build aus dem Worktree hatte den Shared-VST3-Deploy
  zwischenzeitlich mit einem älteren UI-Stand überschrieben; der aktuelle
  Deploy kommt wieder aus `main`.
- Theme-Snapshots mit `KLANGRender --theme-snapshot` geprüft (Highlight-Picker
  mit HSB + Follow-Schalter, Background ohne Color-Picker, Dark-Default,
  Settings-Overlay mit Load/Save Theme, Titel in Highlight-Farbe).
- Alle 32 Preset-XMLs in beiden Bäumen valide; Factory-Zip enthält
  `presets/Braids/High&Saw.xml` mit escaped `&amp;`.
- `KLANGRender --bench 3 512` für Performance-Vergleiche genutzt (Maschine
  bei `mean` unruhig; min/median und CPU-Cycles vergleichen).

## 8. Offen / Nächste Schritte

1. **R4 klangneutral:** Mit `bc9a70c` in `main` integriert (bit-exakte
   Optimierungen; Hintergrund und Messwerte in `docs/r4-klangneutral-plan.md`).
   Weitere R4-Ausbaustufen nur nach separater Messung/Freigabe.
2. **CLAP-Prototyp:** In `main` gemergt (`2190031`), Build weiterhin nur mit
   `-DKLANG_CLAP_PROTOTYPE=ON`; Bitwig-/CLAP-Deploy bei Bedarf aus `main`
   erneuern.
3. **Vendor-Anpassung dokumentieren:** Der lokale Patch in
   `vendor/clap-juce-extensions` (`src/wrapper/clap-juce-wrapper.cpp`) ist
   nicht Teil des KLANG-Repos und muss beim Setup erhalten bleiben.
4. Keine Commits/Pushes ohne Freigabe (die Commits `2190031` und `e95a9ea`
   wurden mit ausdrücklicher Freigabe des Nutzers erstellt).
