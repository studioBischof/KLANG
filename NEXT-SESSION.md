# KLANG - naechste Session (Stand 28.12.2026)

Kurzer Einstieg fuer eine neue Session: aktueller Stand, Verifikationspflichten,
Befehle und die offenen Punkte.

## Ausgangslage

- **Release 1.7.1 veroeffentlicht (Silent-Refresh 28.12.2026):**
  https://github.com/studioBischof/KLANG/releases/tag/v1.7.1
  (Tag `v1.7.1`; aktuelles Silent-Release-Asset aus Commit/Stand `0fa8c57`,
  `KLANG-1.7.1-win64.zip`, 10.337.607 Bytes, SHA-256
  `3D29324E7D647B4B484FB77B1BE1AAB2CAAA0E637789CB362A4A245A86ABB176`;
  erste Veroeffentlichung war Commit `eaf368e`).
- **Frueherer Release 1.7.0:** Tag `v1.7.0` (Silent-Release-Asset wurde
  ersetzt; `KLANG-1.7.0-win64.zip` bleibt verfuegbar).
- **KLANG ist Film-only:** `KLANG.vst3` / `KLANG.clap` sind der Film-Build,
  gui-state v10, einheitliche numerische Werteanzeige mit Einheiten und
  Feinmodus-Dezimalen, Tab-Fokusrahmen, Performance-Runde, Landingpage/Manual/
  README auf Film/Screenshot aktualisiert. GPU-Bloom ist Zwei-Pass
  (Bright-Pass -> halb aufgeloester Blur -> Composite, weicherer Halo);
  CPU-Fallback nutzt gecachtes Grain-Tile-Overlay ohne Glow/Halo und zeigt
  den Hinweis in GUI OPTIONS (`filmCpuFallback` in `gui-state.json`).
- Deployt: `../VST3/KLANG.vst3` und `../Clap/KLANG.clap`; der alte Test-VST
  `KLANG-Film.vst3` wurde aus `../VST3` entfernt.
- Verifikation: `pwsh tools/run-checks.ps1` -> **39/39 OK**, Nulltest 11/11,
  Bench 14/14 (auch mit `-BuildDir build-clap`). Weitere Checks:
  `--unit-tests`, `--check-film-cpu`, `--verify-layout tools/spacing-expect.json`
  (Film 1388x748).
- Shared UI API 2: `klang_ui` (neutral, `shared/core`), `klang_ui_legacy`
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
- [ ] `film::space`, `film::layout`, `film::state` in `KlangTheme.h` buendeln.
- [ ] Builder-Helfer fuer neue Module (`filmHeaderRow`, `filmRow`,
  `filmPlaceKnobs`, `filmPlaceLabelValueRow`, `filmPlaceSegmented`,
  `filmDivider`); Magic Numbers in LFO/Voices/Mod-Matrix/Sequencer ersetzen.
- [ ] Overlay-Padding vereinheitlichen, Hit-Bounds >= 32 px, Disabled-
  Kontraste (Text 42-50 %, Icons 32 %), Empty States (Scope/Mod-Matrix),
  Tooltip-Policy dokumentieren.

### 3. Veraltete Design-Doku historisch markieren (nach Phase B/C)
- [ ] `docs/design-system.md`, `docs/video-theme.md` und alte CRT-/Theme-
  Notizen erst nach der Library-Trennung nach `docs/archive/` verschieben
  bzw. als Legacy/historisch markieren; bis dahin nur Scope-Hinweis
  (Legacy V05 fuer SCHLAG, KLANG nutzt Film).

### 4. Weitere optionale Punkte (nicht release-blockierend)
- [ ] Dropdown-Halo per Scissor/Bounding-Box optimieren; GPU-Look einmal in
  Bitwig gegen CPU-Referenz pruefen.
- [ ] CPU/GPU-Bloom-/Grain-Paritaet pruefen und Doku angleichen.
- [ ] Tab-/Fokus-Schicht vervollstaendigen: alle Custom-Controls, Overlay-
  Fokusfalle, Fokus nur per Tastatur sichtbar, Screenreader/A11y, Tests.
- [ ] Optional: `MonitorEffectGL`-Retry nach Context-Verlust,
  Scope-Publishing/Triple-Buffer.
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
