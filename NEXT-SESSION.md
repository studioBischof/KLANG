# KLANG - naechste Session (Stand 28.12.2026)

Kurzer Einstieg fuer eine neue Session: aktueller Stand, Verifikationspflichten,
Befehle und die offenen Punkte.

## Ausgangslage

- **Release 1.7.3 veroeffentlicht (28.12.2026):**
  https://github.com/studioBischof/KLANG/releases/tag/v1.7.3
  (Tag `v1.7.3`, Commit `0f66aba`; `KLANG-1.7.3-win64.zip`, 10.561.258 Bytes,
  SHA-256 `86EA75823B30E53767264E615CD81D52EDECD5DEA4015BF665E7EE4096ECFC91`;
  Silent-Refresh mit Atom-Update-Check-Fix, Update-Hinweis als reiner Text,
  Hover-Tastaturbedienung, aktualisiertem README/Manual/Landingpage; lokale
  VST3s und CLAPs auf 1.7.3/1.1.3 mit Hover-Feature umgestellt;
  lokaler MCP-Server `http://127.0.0.1:61170/mcp` inkl. `--check-mcp`,
  GitHub-Update-Hinweis, zweispaltiges GUI-OPTIONS-Layout, enge Fokusrahmen
  fuer IR-Dropdown/Footer-Link, IR-LowCut-Preset-Switch-Fix; 40 Gates gruen).
- **Release 1.7.2 veroeffentlicht (28.12.2026):**
  https://github.com/studioBischof/KLANG/releases/tag/v1.7.2
  (Tag `v1.7.2`, Commit `baa14aa`; `KLANG-1.7.2-win64.zip`, 10.438.788 Bytes,
  SHA-256 `89CF7E5C53C1A1CCB3568E9CA80CA957F505DA1C9EB5CE29A3BA6E03308A7893`;
  Designsystem-Tokens/Builder, Tab-/Fokus-/A11y-Schicht inkl. Master-FX-
  Sektionsreihenfolge, CPU/GPU-Bloom-/Grain-/Halo-Paritaet, archivierte
  Alt-Doku, Landingpage-Box 04 Accessibility & UX).
- **Frueherer Release 1.7.1 (Silent-Refresh 28.12.2026):**
  https://github.com/studioBischof/KLANG/releases/tag/v1.7.1
  (Tag `v1.7.1`; `KLANG-1.7.1-win64.zip`, 10.337.607 Bytes, SHA-256
  `3D29324E7D647B4B484FB77B1BE1AAB2CAAA0E637789CB362A4A245A86ABB176`).
- **Frueherer Release 1.7.0:** Tag `v1.7.0` (Silent-Release-Asset wurde
  ersetzt; `KLANG-1.7.0-win64.zip` bleibt verfuegbar).
- **KLANG ist Film-only:** `KLANG.vst3` / `KLANG.clap` sind der Film-Build,
  gui-state v10, einheitliche numerische Werteanzeige mit Einheiten und
  Feinmodus-Dezimalen, vollstaendige Tab-/Fokus-/A11y-Schicht, Designsystem-
  Tokens/Builder, CPU/GPU-Bloom-/Grain-/Halo-Paritaet, Performance-Runde,
  Landingpage/Manual/README auf Film/Screenshot aktualisiert. GPU-Bloom ist Zwei-Pass
  (Bright-Pass -> halb aufgeloester Blur -> Composite, weicherer Halo);
  CPU-Fallback nutzt gecachtes Grain-Tile-Overlay ohne Glow/Halo und zeigt
  den Hinweis in GUI OPTIONS (`filmCpuFallback` in `gui-state.json`).
- Deployt: `../VST3/KLANG.vst3` und `../Clap/KLANG.clap`; der alte Test-VST
  `KLANG-Film.vst3` wurde aus `../VST3` entfernt.
- Verifikation: `pwsh tools/run-checks.ps1` -> **39/39 OK**, Nulltest 11/11,
  Bench 14/14 (auch mit `-BuildDir build-clap`). Weitere Checks:
  `--unit-tests`, `--check-film-cpu`, `--verify-layout tools/spacing-expect.json`
  (Film 1388x748).
- Shared UI API 2: `klang_ui` (neutral, `shared/core`), `schlag_ui`
  (`shared/legacy`, SCHLAG), `klang_ui_film` (`shared/film`, KLANG/Film).
  SCHLAG-Submodul steht auf KLANG `5cb52f1` (Phase C; SCHLAG 1.1.1
  Silent-Refresh `3659115`, Asset `SCHLAG-1.1.1-win64.zip`, 14.289.487 Bytes,
  SHA-256 `921C0EE511022DDB108A850EEFF661315580D33E26C196797441A76712338548`).

## To-Dos naechste Session

### 1. Phase C: Shared Libraries physisch trennen (Phase B erledigt)
- [x] KLANG-only Altlasten entfernt: Video-Theme-Reste, Theme-XML-/
  Paletten-Infrastruktur, alter CPU-CRT-Pfad, alte KLANG-eigene Theme-
  Paint-/Layout-Zweige in `src/`.
- [x] Legacy-Theme-Library (V05/Dark/Mid-Dark/Cream) fuer SCHLAG sauber von
  der Film-Theme-Library (Film-Tokens, Widgets, Postprocess) trennen;
  gemeinsame Basiskomponenten teilen. Aufteilung: `shared/core` (neutraler
  Kern + gemeinsame Widgets/Engine), `shared/film` (Film-Tokens, Film-
  LookAndFeel, Film-Widgets, GuiSettingsOverlay, FilmEffect/MonitorEffectGL/
  ScopeComponent), `shared/legacy` (V05-Paletten/LookAndFeel, Highlight-
  Color-Widgets, CRT-MonitorEffect). Beide Familien kompilieren ihre
  Theme-/Widget-Pfade getrennt; SCHLAG 1.1.1 liefert gegen den lokalen Stand
  pixelgleiche Render-Snapshots, KLANG baut VST3/CLAP/CPU/Render + Checks.
- [x] SCHLAG-Submodul auf den Phase-C-Commit `5cb52f1` gehoben (SCHLAG
  1.1.1 `2fdfe9a` -> Submodul-Commit `0dd4533`); Build-Matrix mit lokalem
  KLANG-Stand geprueft (SCHLAGRender 30/30 Snapshots pixelgleich, KLANG
  VST3/CLAP/CPU/Render/ThemePreview gebaut, run-checks 39/39).

### 2. Design-Tokens / Builder-Helfer
- [x] `film::space`, `film::layout`, `film::state` in `KlangTheme.h` buendeln
  (`space` 4/8/12/16/20/24/32; `layout` Header/Content/Graph/BlockGap/RowGap/
  Overlay-Padding/Content-Inset/MinHit/Knob-Durchmesser; `state` inkl.
  `focusVisible`, `disabledTextMin/Max`, `disabledIcon`; Legacy-Spiegel in
  `shared/legacy/KlangThemeFamily.h`).
- [x] Builder-Helfer fuer neue Module (`filmHeaderRow`, `filmRow`,
  `filmPlaceKnobs`, `filmPlaceLabelValueRow`, `filmPlaceSegmented`,
  `filmDivider`, `filmHitBounds`) in `shared/core/ui/FilmLayout.h`;
  Magic Numbers in LFO (Builder), Voices (Editor + Builder), Mod-Matrix
  (Header/Zeilenraster/Switch) und Sequencer (AMP-Env) ersetzt.
- [x] Overlay-Padding ueber Tokens (`overlayPadding` 24,
  `overlayPaddingWide` 32, `overlayContentInset` 28; GUI-Options und
  Master-FX-Titel/Karten/IR-Zeile), Disabled-Kontraste (Text 42-50 %,
  Icons 32 %) in LookAndFeel/Buttons angeglichen, Hit-Policy 32 px
  (`filmHitBounds`, dokumentierte Ausnahmen) sowie Empty States
  (Scope: ruhige `sideWell`-Flaeche mit Mittellinie; Mod-Matrix:
  inaktiver Slot + Add-Row) und Tooltip-Policy in
  `docs/film-design-system.md` dokumentiert.

### 3. Veraltete Design-Doku historisch markieren (nach Phase B/C)
- [x] `docs/design-system.md` nach `docs/archive/design-system-legacy.md`
  verschoben (Legacy V05/Dark/Mid-Dark/Cream fuer SCHLAG, Banner + Links
  aktualisiert), `docs/video-theme.md` bereits archiviert und markiert,
  alter CRT-Monitor-Aufsatz nach `docs/archive/crt-monitor-legacy.md`
  verschoben; aktuelle Postprocess-Doku neu in
  `docs/ui/film-postprocess.md` (GPU `MonitorEffectGL`, CPU `FilmEffect`,
  CPU-Fallback). `docs/film-theme.md` an den Film-only-Stand angeglichen,
  README/Archiv-Index/Querverweise (AGENTS, preset-browser, state-machines)
  nachgezogen.

### 4. Weitere optionale Punkte (nicht release-blockierend)
- [x] Dropdown-Halo per Bounding-Box/Clip optimieren (GPU + CPU); Optik
  headless gegen CPU-Referenz geprueft.
- [x] GPU-Look einmal im Bitwig-Host gegen CPU-Referenz sichten (manueller
  Host-Check).
- [x] CPU/GPU-Bloom-/Grain-Paritaet umgesetzt (halb aufgeloester 2x2-Bright,
  9-Tap-Gaussian, bilineares Upsampling, Design-Grain inkl. Y-Orientierung,
  begrenzter bilinearer Halo) und Doku in
  `docs/performance-optimization.md` / `docs/ui/film-postprocess.md`
  angeglichen.
- [x] Tab-/Fokus-Schicht vervollstaendigen: Custom-Controls inkl. Graphen,
  Add-Row, Envelope-Curve, Link und Chain-Pfeile; Overlay-/Popup-Fokusfalle;
  Fokus nur per Tastatur sichtbar; Screenreader-/A11y-Beschriftungen;
  `--audit-interaction` prueft Tab-Reihenfolge, Overlay-Fallen,
  Enter/Aktivierung, Esc und A11y-Labels.
- [x] Optional: `MonitorEffectGL`-Retry nach Context-Verlust (Timer +
  `visibilityChanged`/`reconnect()`), Scope-Publishing/Triple-Buffer
  (lock-free dokumentiert) und `filterSpectrum`-Details geprueft.
- [x] Audio-Mikro-Paket: `prepareTapeLossCoefficients` strikt in `prepare()`,
  Tape-Tone-Shelf/IR-Low-Cut ohne Audio-Thread-Allokation, Tape-Loss-Fastpaths
  (klangneutral, Nulltest 11/11).

## Verifikation (Pflicht vor Abschluss)

```powershell
pwsh tools/run-checks.ps1
# Erwartet: pass=39 fail=0 known-fail=0 nulltest=11/11 bench=14/14
```

- Audio-Safety ist Gate (`KLANGRender --check-audio-safety`, 225 Faelle;
  Schwellen nicht anheben, um Fehler zu verstecken).
- Referenz-Hashes (`tools/reference-hashes.json`) und Bench-Baseline
  (`tools/bench-baseline.json`) nur bei beabsichtigten Aenderungen und mit
  Freigabe aktualisieren (`-UpdateReferenceHashes`, `-UpdateBenchBaseline`).
- Headless-Snapshots zuerst (`KLANGRender --theme-snapshot` etc.); keine
  Fenster nach vorn holen. Bei sichtbaren Fenstern WGC nutzen, `PrintWindow`
  nur als Fallback nach Schwarz-Check.
- Content im User-Ordner `Documents/KLANG` nicht automatisch in die Factory
  spiegeln; nur auf ausdrueckliche Freigabe.
- Keine Commits/Pushes ohne Freigabe; keine Pro-/Qwen-Modelle ohne Freigabe.
