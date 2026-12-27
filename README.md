# KLANG

**MI inspired polyphonic Synthesizer** - Braids and Plaits DSP in one plugin,
with Surge filter models and a master FX chain with early reflections IR,
stereo compressor and tape saturation. Ships as **VST3** and as **CLAP** with
per-voice polyphonic modulation.


KLANG is the merged successor of `polyBraids` and `polyPlaits`. Both engines
live behind one oscillator interface; the MACRO OSC section switches between
them.

![KLANG editor](docs/screenshot-middark.png?v=886ea0d9)

## Download

Latest release: **KLANG 1.6.13** - [`KLANG-1.6.13-win64.zip`](https://github.com/studioBischof/KLANG/releases/download/v1.6.13/KLANG-1.6.13-win64.zip)
contains the VST3 bundle (`KLANG.vst3`), the CLAP bundle (`KLANG.clap`) and
the manual. Unzip the VST3 into your VST3 folder
(e.g. `C:\Program Files\Common Files\VST3`) and the CLAP into your CLAP
folder (e.g. `%LOCALAPPDATA%\Programs\Common\CLAP`). Factory presets and
themes are installed into `Documents/KLANG` on first start; existing user
data is never overwritten.

## Features

- 108 models: 49 Braids + 59 Plaits (16 original, 8 Plaits v1.2 orange bank,
  34 Plaits Palette firmware models, plus the appended String (stereo)
  variant of the original String engine), grouped by family in the model menu.
- Macro controls: `timbre`, `harmonics`, `morph` (−1…+1), `color` (0…1).
  Braids uses TIMBRE + COLOR, Plaits uses HARMONICS + TIMBRE + MORPH.
- Noise: `noiseLevel` (0…1, linear slider) plus `noiseTilt` (0…1, displayed
  as 0…100 % noise filter lowpass cutoff; new 0 % = old 50 % point ~775 Hz,
  100 % = fully open white noise, sweeping to 20 kHz at 12 dB/oct). Both are modulation-matrix destinations (`Osc/Noise`,
  `Osc/Noise Filter`) and CLAP polyphonic host parameters (`noiseLevel`,
  `noiseTilt`). On Plaits models with an independent AUX output the title
  switches between **AUX OSC** (default) and **NOISE**; the AUX slider blends
  0 % main only / 50 % main + AUX / 100 % AUX only (`auxOscLevel`,
  `Osc/Aux OSC`).
- **Master FX chain:** convolution IR with five selectable early-reflection /
  room presets (Small Tiled, Small Wooden, Studio A, Studio B, Studio C;
  pre-delay, low cut, mix `0-25 %`), a stereo-linked compressor (threshold,
  ratio, attack, release, makeup and a runtime Auto Gain helper that writes
  Makeup once for the current settings), and a tape stage (drive, saturation,
  bias, in/out gain, wow/flutter with sync, IPS 15/30, gain-normalised Drive
  and a runtime Tape Auto Gain helper). Dedicated overlay, per-stage toggles
  in the title bar and a master bypass.
- **Interactive tutorials:** tutorial presets open a floating, draggable and
  dockable Markdown window beside the synth (theme-aware SVG diagrams,
  click-to-enlarge images, clickable table of contents). The numbered
  **Tutorial** preset folder starts with `1 MasterFX Lab Mono` (Part 1 - Mono
  Master, Master FX Chain overview on a dry mono source) and
  `2 MasterFX Lab Stereo` (Part 2 - Stereo Master, an already-stereo Chords
  sound where Early Reflections and the stereo compressor add depth, glue and
  punch); Parts 3-5 cover Early Reflections, Compressor and Tape in detail.
  Tutorial presets are read-only (Save is disabled; Save As to a new preset
  detaches the tutorial link). Markdown tutorials and images live in
  `Documents/KLANG/Tutorials` and can be edited and reloaded with **Rescan
  Folder** without rebuilding. Full guide: `docs/KLANG-Manual.md`.
- **Editor layout and theme focus:** the VOICES card includes the GLIDE and
  HOLD rows; FILTER, FILTER ENVELOPE and AMP ENVELOPE share a taller top row
  with 128 px graphs, while FILTER MODS, LFO and MOD MATRIX form a compact
  bottom row. The primary sections are highlighted per theme (Cream dims the
  secondary sections and uses brighter graph wells); the Settings and Master
  FX overlays follow the highlight background. A contrast pass refines each
  theme: Dark lifts its five primary cards and frames slightly, Mid-Dark
  darkens knob caps and adds a subtle idle scope grid, and Cream gives
  inactive buttons clearer contours plus darker helper text and inactive
  tabs.
- **Polyphony & unison:** up to 24 voices with round-robin allocation and
  current/retrigger voice stealing; unison stacks up to the voice count with
  spread, detune and equal-power panning; glide/legato and voice hold/latch
  inside the VOICES card.
  MIDI pitch bend with a dedicated **BEND RANGE** knob (0–12 semitones,
  default 2).
- **CLAP with polyphonic modulation:** the CLAP build exposes all 84
  modulation-matrix destinations as host parameters - 62 of them per-voice
  (`PER_NOTE_ID`, `PER_KEY`, `PER_CHANNEL`, `PER_PORT`), so modulators from
  the host can modulate individual voices. The VST3 build keeps the same
  matrix global. See `docs/KLANG-Manual.md`, section "CLAP Polyphonic Host
  Parameters".
- **Undo/Redo across preset switches:** loading a preset is one undoable
  step with a full state snapshot (parameters, preset selection, description
  and tutorial link); parameter undo history is kept across preset changes.
- **Performance:** sound-neutral (bit-exact) R4 optimizations — shared LFO
  evaluation across lockstep voices, envelope-modulation fast path, tape
  and resampler fast paths; around 10–20 % less CPU in 24-voice unison
  benchmarks (48 kHz/512 samples). Details: `docs/r4-klangneutral-plan.md`.
- Envelopes, Surge filters, three identical LFOs, 10-slot mod matrix and step
  sequencer from the shared core. 16 filter types, including OB-Xd Xpander and
  the 24 dB Cytomic Cascade; K35 runs with 2× filter oversampling.
- **Unified, grouped mod-matrix:** 84 destinations with a per-family mask,
  including envelope ADSR/trigger targets (`Env/Amp Atk` …), `Filter/Drive`
  and the LFO timing targets; Braids-only targets are `Osc/Coarse`,
  `Osc/Color`, Plaits-only are `Osc/Harmonics`, `Osc/Morph`, `Osc/Plaits
  Decay`, `Osc/LPG Colour`, `Osc/Level Accent`, `Osc/FM Att`, `Osc/Timbre Att`
  and `Osc/Morph Att`. `Osc/FM` is shared: direct pitch offset on Braids and
  the frequency-modulation input on Plaits (scaled by `Plaits FM Att`).
  The source list also offers `Ctrl/+1` (constant +1, a manual offset via
  Amount for host-only parameters such as Plaits Level / Accent). Menus sort
  alphabetically and new entries are appended, so existing presets keep their
  routings.
- Custom two-column preset browser: folders + root presets on the left, the
  active folder's presets on the right, current preset marked and scrolled to.
- Keyboard operation for all dropdowns and browser lists: arrow keys and
  `Home`/`End` step through closed choices in the displayed order, the browser
  navigates with arrows, `Enter` and `Esc`, and closing a list restores focus
  to its dropdown.
- Preset and folder context menu (right-click): **Rename**, **Show File in
  OS** (presets) / **Show in Explorer** (folders) and **Delete** (with
  confirmation, into the system trash).
  **Save As** selects the target folder above the name and can create new
  folders; **Open Folder** in Settings opens the user folder `Documents/KLANG`.
- Themes: **Mid-Dark** (default, mid-dark slate between Dark and Cream),
  **Dark** ("Matte Hardware / Sony Esprit") and **Cream** (Cream colour variant
  with the same design rules). The optional experimental **Video** background
  and theme customization UI (style columns, highlight picker, Load/Save/Reset
  Theme) are internal build options (`-DKLANG_VIDEO_THEME=ON`,
  `-DKLANG_THEME_CUSTOMIZATION=ON`), both off by default. The bundled factory
  themes in `themes/*.xml` are embedded and installed into
  `Documents/KLANG/Themes` when that folder is empty. Theme palette colours
  can be edited live in `Documents/KLANG/ui/theme-palettes.json` and reloaded
  with **Rescan Folder** without rebuilding.
- **Header logo:** the KLANG wordmark is followed directly by three sine waves
  (smallest wave in the theme highlight red, the two outer waves attenuated
  with round caps; 24 px high, 2.2 px after the G). It replaces the former red
  full stop; vector sources live in `design/logo/` (`klang-waves.svg`,
  `klang-logo-dark.svg`, `klang-logo-cream.svg`).

## Options

| Option | Default | Description |
|---|---|---|
| `KLANG_VIDEO_THEME` | `OFF` | Experimental video background theme (optional third theme). See `docs/video-theme.md`. |
| `KLANG_THEME_CUSTOMIZATION` | `OFF` | Show the internal theme style columns, highlight picker and theme load/save/reset in GUI OPTIONS. |
| `KLANG_CUSTOM_FONT` | `OFF` | Use JetBrains Mono for all UI text. See `docs/font-option.md`. |
| `KLANG_CRT_GPU` | `ON` | GPU CRT monitor post-process; OFF falls back to the CPU effect. |
| `KLANG_AVX2` | `OFF` | Build Release with `/arch:AVX2` (requires an AVX2-capable CPU). |
| `KLANG_CLAP_PROTOTYPE` | `OFF` | Build the CLAP artefact with per-voice polyphonic modulation (the release CLAP is built with this ON). Requires a `vendor/clap-juce-extensions` clone, see Build. |
| `KLANG_RUN_CHECKS_AFTER_BUILD` | `OFF` | Windows only: when enabled, after every `KLANG_VST3` or `KLANG_CLAP` build, build `KLANGRender` as a dependency and run `tools/run-checks.ps1 -SkipBuild` (37 KLANGRender checks + doc sync + nulltest + benchmark, ~2-3 min). Off by default for fast local builds; run `pwsh tools/run-checks.ps1` in CI/release or pass `-DKLANG_RUN_CHECKS_AFTER_BUILD=ON`. Needs `pwsh` 7. |
| `KLANG_MSVC_ANALYZE` | `OFF` | Apply MSVC `/analyze` to the project's own source files (separate analysis build). See `docs/static-analysis.md`. |
| `KLANG_SANITIZE_ADDRESS` | `OFF` | Build with AddressSanitizer (`/fsanitize=address` / `-fsanitize=address`) in a separate build directory. |
| `KLANG_SANITIZE_UNDEFINED` | `OFF` | Build with UndefinedBehaviorSanitizer (Clang/GCC only; ignored for MSVC). |

All options are compile-time switches. With `OFF` the build is unchanged.
The shared UI kit itself defaults every theme option to `OFF`; products select
their family explicitly via `klang_ui_legacy` (SCHLAG) or `klang_ui_film`
(KLANG Film). `KLANG_FILM_THEME=ON` selects the Film target in this repository
(transitionally, the default KLANG build still links `klang_ui_legacy` until
Film-only lands).

## Layout

```text
KLANG/
  src/
    core/                 ModelCatalog (63 models, family, texts)
    engines/              OscillatorEngine, BraidsEngine, PlaitsEngine
    PluginProcessor.*     voices, envelopes, filter, LFO, mod matrix, state
    PluginEditor.*        one editor, parameterised per family
    MasterFx.*            IR, compressor, tape
  shared/                 UI kit (theme, widgets, layout builders, BrowserPopup)
                          API 2: neutral core `klang_ui`, legacy theme family
                          `klang_ui_legacy` (SCHLAG), Film theme family
                          `klang_ui_film` (KLANG and future Film VSTs)
  vendor/                 JUCE, Mutable eurorack DSP, sst-*
  presets/                factory bank (Init + Braids/ + Plaits/)
  themes/                 factory theme XML files
  tools/migrate-presets.ps1
  docs/
```

## Build

Requires Visual Studio 2022/2026 with the C++ workload.

```powershell
cmake -S . -B build -G "Visual Studio 18 2026" -A x64
cmake --build build --config Release --target KLANG_VST3
cmake --build build --config Release --target KLANGRender
```

The VST3 build deploys to `../VST3/KLANG.vst3` after every build.

For the CLAP artefact, clone
[clap-juce-extensions](https://github.com/free-audio/clap-juce-extensions)
into `vendor/` (git-ignored), then configure a separate build directory
with `-DKLANG_CLAP_PROTOTYPE=ON` and build the `KLANG_CLAP` target:

```powershell
cmake -S . -B build-clap -G "Visual Studio 18 2026" -A x64 -DKLANG_CLAP_PROTOTYPE=ON
cmake --build build-clap --config Release --target KLANG_CLAP
```
`KLANGRender` is the offline render harness and the snapshot tool
(`--theme-snapshot out.png <themeIndex>`).

Release package: `pwsh tools/release.ps1` builds
`out/KLANG-<version>-win64.zip` from the VST3/CLAP Release artifacts, the
manual, the CLAP modulation-target list and the three screenshots, and prints
size and SHA-256. It does not build the plugins itself.

### Development workflow (agents and humans)

- **Headless verification pipeline:** `pwsh tools/run-checks.ps1` builds
  `KLANGRender` and runs 36 gate checks + docs-safety sync, the deterministic
  nulltest (`tools/reference-hashes.json`) and an advisory benchmark
  (`tools/bench-baseline.json`). Audio safety stages and single-source limits
  (`tools/audio-safety-limits.json`): `docs/audio-safety.md`.
- **Close the plugin in the host before rebuilding**, then reopen it. Otherwise
  the host keeps the old DLL and the browser lists duplicate entries.
- **Screenshots must not steal focus:** never raise a window just to capture it.
  Prefer the headless `KLANGRender` snapshots; for visible windows use Windows
  Graphics Capture, with `PrintWindow` only after checking it is not black.
- Full agent rules: `AGENTS.md`. CRT implementation and test details:
  `docs/ui/crt-monitor.md`.

## Presets

- Factory bank: `presets/Init.xml` plus `presets/Braids/*.xml` and
  `presets/Plaits/*.xml`. The folder is embedded as a zip and installed once
  into `Documents/KLANG/Presets` when that folder is empty.
- Factory themes: the bundled `themes/*.xml` files are embedded as a zip and
  installed once into `Documents/KLANG/Themes` when that folder is empty.
- Migrated from the legacy products with `tools/migrate-presets.ps1`:
  Plaits shape `+47`, Braids timbre `2x−1`, `noise` → `noiseLevel`/`noiseTilt`,
  mod destination indices remapped to the unified table.
- Presets store the raw parameter values; the model order follows the
  grouped catalog order (originals, Plaits v1.2, then Plaits Palette models
  by source project, then the appended String (stereo) model).

## Documentation

- `NEXT-SESSION.md` — current handoff: state, verification duties, commands, next steps
- `docs/audio-safety.md` — audio safety stages, single-source limits, 225-case matrix, failure policy
- `docs/state-machines.md` — voice lifecycle/steal, preset read-only/undo, migration-order states and invariants
- `docs/static-analysis.md` — optional clang-tidy, MSVC /analyze and ASan/UBSan builds (`tools/run-static-analysis.ps1`)
- `docs/design-system.md` - current Dark/Mid-Dark/Cream design rules, layout, controls and legacy theme notes
- `docs/preset-browser.md` — preset browser internals and tag extension
- `docs/filter-oversampling-ab.md` — filter oversampling A/B measurements
- `docs/performance-optimization.md` — performance notes and measurements
- `docs/r4-klangneutral-plan.md` — historical plan/results for sound-neutral R4 optimization
- `docs/video-theme.md` — experimental video theme
- `docs/font-option.md` — optional custom UI font
- `docs/ports.md` — macOS/Linux port notes (x86_64/SSE2 requirement)
- `docs/ui/crt-monitor.md` — CRT monitor effect (GPU postprocess, CPU fallback)
- `docs/Clap+Mod-Matrix-Desitinations.md` — English reference for all modulation-matrix destinations
- `docs/KLANG-Manual.md` — combined manual: all Braids/Plaits oscillator modes, CLAP polyphonic parameters, filter classes, master FX chain and modulation-matrix destinations
- `docs/archive/` — historical, unmaintained snapshots (legacy development notes, old status/merge/spacing records)
- Release builds stage both `KLANG-Manual.md` and `Clap+Mod-Matrix-Desitinations.md` next to the VST3 artefact and in the shared `VST3` folder.

## Credits

JUCE, Mutable Instruments Braids & Plaits & stmlib, Surge Synth Team
sst-filters & sst-basic-blocks, Jatin Chowdhury ChowTape. See `NOTICE.md`.
