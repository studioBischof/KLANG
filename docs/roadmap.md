# KLANG Fahrplan / Offene Punkte

Stand: 28.12.2026. Diese Liste fasst den aktuellen Umsetzungsstand und die
geplanten Arbeitspakete für KLANG (Film-Theme, Performance, Designsprache,
Werteanzeige) zusammen. Details zu den Designregeln stehen in
[`film-design-system.md`](film-design-system.md) und
[`klang-design-language.md`](klang-design-language.md); das Wertekonzept in
[`value-display-concept.md`](value-display-concept.md).

## 1. Erledigt (committed)

### Film-Theme / UI
- Titelleiste: Preset-Prev/Next, 21-Zeichen-Preset-Budget mit `...` und
  Tooltip, `SAVE`/`SAVE AS`-Ausrichtung, Master-Volume-/FX-Chain-Layout,
  Undo/Redo keyboard-only, Master-FX-Overlay (kompakte 920-px-Breite,
  Tape-/Flutter-Umsortierung, 28-px-Rand, `MASTER VOLUME` auf gleicher Höhe
  wie `AMP VOLUME`).
- Center-Readout-Zahlen zentriert, PAN/SPREAD-Caption-Repaint, Modell-Titel,
  Mod-Matrix-Slots ohne Stauchung mit `P_`/`B_`-Kürzeln und identischen
  Namen im Menü + Volltext-Tooltip, Filter-Mods-Toggle 50/50,
  ENV-Mode-Wertzeilen, Ladder-Texte, u. a.
- Designsprache + Glossar: [`klang-design-language.md`](klang-design-language.md)
  (inkl. verbindliche Bezeichner, Unschärfen, Fluent-2-Inspiration,
  Theme-Identität KLANG = Film / SCHLAG = Legacy, zwei Shared Libraries).

### Performance / Scope / Audio / GPU
- Scope: neuester Trigger, kleines Lesefenster, Dezimierung ~2 Punkte/Pixel,
  Path-Member, APVTS-Switch-Cache, VBlank-/Timer-Pause bei verdecktem Editor.
- Scope-Publishing einmal pro Block statt pro Sample; Filter-Spektrum nur bei
  aktivem Graphen.
- Filterpack über `coeffGroups` vorgefiltert; Stimmmaske statt Bool-Arrays.
- `MasterFxChain`-APVTS-Zeiger im Konstruktor gecacht.
- `FilmEffect`: Prefix-Puffer als Member, keine Neu-Allokation pro Frame.
- `MonitorEffectGL`: `designSize`-Uniform (echte Designgröße, auch gedockt),
  Resize-Crash durch Entfernen des Graphics-Context-Caches behoben.

### Bedienung / Werte
- **ADSR-Zeiten in ms/s** für Amp, Filter und Aux (Attack/Decay/Release;
  `<10 ms` 2 Dezimalen, `<100 ms` 1 Dezimal, sonst ms, ab 1 s s mit
  2 Dezimalen). Sustain bleibt numerisch.
- **Tab-/Fokus-Grundschicht:** Tab/Shift+Tab navigiert sichtbare Controls in
  visueller Reihenfolge, weißer 2-px-Fokusrahmen (`paintOverChildren`),
  Pfeiltasten/Enter/Space wirken auf das fokussierte Control, Mausklick/Esc
  löscht den Rahmen; Preset-Feld-Rahmen schneidet nicht mehr in die
  Prev/Next-Buttons.

### Verifikation
- `pwsh tools/run-checks.ps1`: 39/39 OK, Nulltest 11/11, Bench 14/14.
- Release 1.7.1 veroeffentlicht (Tag `v1.7.1`, `out/KLANG-1.7.1-win64.zip`); 1.7.0 zuvor als Silent-Release mit demselben Film-only/Werteanzeige-Stand.

## 2. Offen / geplant

### P0 - Shared-Library-/Theme-Grenze (vor KLANG-Umstellung) — umgesetzt 27.12.2026
- [x] `shared/CMakeLists.txt` auf neutrale Defaults umgestellt;
      `KLANG_UI_API_VERSION` 1 → 2; klare Produkt-Flags in KLANG (Film) und
      SCHLAG (Legacy).
- [x] Zwei Shared Libraries aufgebaut (Interface-Targets, gemeinsame Basis):
      - **Film-Theme-Library** (`klang_ui_film`) für KLANG und künftige
        Film-Projekte
      - **Legacy-Theme-Library** (`klang_ui_legacy`) für SCHLAG (alte Themes)
      - **Neutraler Kern** (`klang_ui`) mit Includes/JUCE-Deps, ohne
        Theme-Feature-Defaults
      Übergang bis Phase A: `KLANG_FILM_THEME=ON` (Film-Build) linkt
      `klang_ui_film`; der normale KLANG-Build mit `KLANG_FILM_THEME=OFF`
      linkt bis zur Film-only-Umstellung noch `klang_ui_legacy`; `KLANG_FILM`
      immer `klang_ui_film`.
- [x] SCHLAG setzt explizit Legacy-Flags, verlangt API 2 und linkt
      `klang_ui_legacy`; Build gegen lokalen KLANG-Stand (`SCHLAGRender`)
      geprüft. Submodul-Pin muss nach dem KLANG-Push auf den neuen Commit
      gehoben werden.

### P1 — KLANG Film-only & Altlasten abbauen
- [x] Film im KLANG-Build zum Default machen; `currentTheme`/Default und
      Titlebar-Klick-Zyklus entfernen.
- [x] `gui-state`-Migration **v10**: alte `theme`-/Style-/Monitor-Keys → Film,
      Style-Keys beim Laden/Speichern strippen, `gui-state-film.json` als
      Quelle akzeptieren, Doppeldatei-Gabel entfernen.
- [x] `GUI OPTIONS` auf theme-neutrale Optionen reduzieren (Value Labels,
      Animations, User Folder, Credits); Theme-/Style-/CRT-/Highlight-Spalten
      und Theme-XML-/Paletten-Aktionen entfernen.
- [x] `KLANG-Film`-Test-Target in normale KLANG-Identität überführen;
      `KLANG_THEME_CUSTOMIZATION` streichen.
- [x] KLANG-only Altlasten entfernen (Phase B erledigt): Video-Theme,
      Theme-XML-/Paletten-Infrastruktur, alter CPU-CRT-Pfad und alte
      KLANG-eigene Paint-/Layout-Zweige in `src/` entfernt.
      Legacy-Pfade für SCHLAG in `shared/` bleiben bis Phase C erhalten.
- [x] Tests/Doku/Screenshots auf Film-only umstellen (`--check-theme`,
      `--check-preset-theme`, `--check-film-theme`, `--theme-snapshot`,
      `measure_spacing.py`, README, Manual, Website).

### P1 — Werteanzeige-Konzept vollständig umsetzen
- [x] Zentrale Formatierung: `polyparam::formatValue`/`parseValue` als
      einzige Quelle für UI + Host.
- [x] Kein Prozent im UI: dimensionslose Werte als reine Zahlen
      (`0.000…1.000` / `-1.000…+1.000`); Einheiten nur fachlich sinnvoll
      (`dB`, `Hz/kHz`, `ms/s`, `st/ct`, `:1`).
- [x] Nachkommastellen aus der feinsten erreichbaren Feinmodus-Änderung
      (keine Null-Nachkommastellen ohne Regelbarkeit); ADSR ist bereits
      umgestellt.
- [x] Editor-Overrides in `PolyWidgets.h` entfernen; Legacy-Formatter-IDs
      aufräumen.
- [x] Tabellentests "Host-Text == Editor-Text" + Parse-Roundtrip.

### P1 — GPU/Performance nächste Runde
- [x] Zwei-Pass-Film-Bloom (Bright-Pass -> halb aufgeloester FBO-Blur -> Composite) statt 24 Taps pro Pixel (implementiert 28.12.2026).
- [ ] Halo per Scissor/Bounding-Box; Optik gegen CPU-Referenz und Bitwig pruefen.
- [ ] CPU/GPU-Bloom-/Grain-Parität prüfen und Doku ehrlich angleichen
      (aktuell unterschiedliche Bloom-Verfahren).
- [ ] Optional: `MonitorEffectGL`-Retry bei neuem `visibilityChanged` nach
      Context-Verlust; Scope-Publishing/Triple-Buffer als weitere Audio-
      Optimierung; `filterSpectrum`-Details prüfen.
- [x] Optional: weitere Audio-Mikrohebel aus dem Review (umgesetzt):
      `prepareTapeLossCoefficients` strikt in `prepare()`, Tape-Tone-Shelf
      ebenfalls in `prepare()`, IR-Low-Cut-Koeffizienten in-place ohne
      Allokation, Tape-Loss-Bypass-/Crossfade-Fastpaths (klangneutral,
      Nulltest 11/11).

### P2 — Designsystem / Baukasten / UX-Feinschliff
- [ ] Tokens in `KlangTheme.h` bündeln: `film::space` (4/8/12/16/20/24/32),
      `film::layout` (Header/Content/Graph/BlockGap/RowGap/
      OverlayPadding), `film::state` (inkl. `focusVisible`).
- [ ] Builder-Helfer für neue Module (`filmHeaderRow`, `filmRow`,
      `filmPlaceKnobs`, `filmPlaceLabelValueRow`, `filmPlaceSegmented`,
      `filmDivider`); Magic Numbers in LFO/Voices/Mod-Matrix/Sequencer
      ersetzen.
- [ ] Overlay-Padding vereinheitlichen (24/32 bzw. tokenisiert), Hit-Bounds
      ≥ 32 px, Disabled-Kontrast (Text 42–50 %, Icons 32 %), Empty States
      (Scope/Mod-Matrix), Tooltip-Policy dokumentieren.
- [ ] Tab-/Fokus-Schicht vervollständigen: alle Custom-Controls und Overlay-
      Fokus-Falle, Fokus nur per Tastatur sichtbar, Screenreader-/A11y-
      Beschriftungen, Tests.
- [ ] `docs/film-theme.md` / veraltete Design-Doku auf aktuellen Stand
      bringen oder als historisch markieren.

## 3. Empfohlene Reihenfolge

1. **Shared-Library-/Flag-Grenze** (P0) — ohne sie bricht SCHLAG beim
   KLANG-Default-Umbau.
2. **KLANG Film-only + gui-state v10** (P1) — danach sind Theme-Altdiskussionen
   aus dem KLANG-Code verschwunden.
3. **Werteanzeige-Formatter** (P1) — zentral, testbar, betrifft alle Controls.
4. **GPU-Zwei-Pass-Bloom** (P1) — klangneutral, visuell abgleichen.
5. **Design-Tokens/Builder** (P2) und **Tab-Fokus-Vervollständigung** (P2)
   als laufende Struktur-/UX-Arbeit.
