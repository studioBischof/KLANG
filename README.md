# KLANG

**MI inspired polyphonic Synthesizer** - Braids and Plaits DSP in one plugin,
with Surge filter models and a master FX chain with early reflections IR,
stereo compressor and tape saturation. Ships as **VST3** and as **CLAP** with
per-voice polyphonic modulation.


KLANG is the merged successor of `polyBraids` and `polyPlaits`. Both engines
live behind one oscillator interface; the MACRO OSC section switches between
them.

![KLANG editor](docs/screenshot-film.png)

## Download

Latest release: **KLANG 1.7.3** - [`KLANG-1.7.3-win64.zip`](https://github.com/studioBischof/KLANG/releases/download/v1.7.3/KLANG-1.7.3-win64.zip)
contains the VST3 bundle (`KLANG.vst3`), the CLAP bundle (`KLANG.clap`), the
manual and the Film-theme screenshot. Unzip the VST3 into your VST3 folder
(e.g. `C:\Program Files\Common Files\VST3`) and the CLAP into your CLAP
folder (e.g. `%LOCALAPPDATA%\Programs\Common\CLAP`). Factory presets are
installed into `Documents/KLANG` on first start; existing user data is never
overwritten.

## Features

- 108 models: 49 Braids + 59 Plaits (16 original, 8 Plaits v1.2 orange bank,
  34 Plaits Palette firmware models, plus the appended String (stereo)
  variant of the original String engine), grouped by family in the model menu.
- Macro controls: `timbre`, `harmonics`, `morph` (`-1.000…+1.000`), `color`
  (`0.000…1.000`). Braids uses TIMBRE + COLOR, Plaits uses HARMONICS + TIMBRE
  + MORPH.
- Noise: `noiseLevel` (normalised `0.000…1.000`, linear slider) plus
  `noiseTilt` (normalised `0.000…1.000` noise filter lowpass cutoff; `0.000`
  is the old 50 % point ~775 Hz, `1.000` = fully open white noise, sweeping
  to 20 kHz at 12 dB/oct). Both are modulation-matrix destinations
  (`Osc/Noise`, `Osc/Noise Filter`) and CLAP polyphonic host parameters
  (`noiseLevel`, `noiseTilt`). On Plaits models with an independent AUX
  output the title switches between **AUX OSC** (default) and **NOISE**; the
  AUX slider blends `0.000` main only / `0.500` main + AUX / `1.000` AUX only
  (`auxOscLevel`, `Osc/Aux OSC`).
- **Master FX chain:** convolution IR with five selectable early-reflection /
  room presets (Small Tiled, Small Wooden, Studio A, Studio B, Studio C;
  pre-delay, low cut, normalised mix `0.000…1.000`), a stereo-linked compressor (threshold,
  ratio, attack, release, makeup and a runtime Auto Gain helper that writes
  Makeup once for the current settings), and a tape stage (drive, saturation,
  bias, in/out gain, wow/flutter with sync, IPS 15/30, gain-normalised Drive
  and a runtime Tape Auto Gain helper). Dedicated overlay, per-stage toggles
  in the title bar and a master bypass.
- **Film theme (Film-only):** KLANG's sole visual identity: matte crimson hero
  sections, neutral grey side panels, white ink, hairlines and a subtle film
  grain/glow post-process over a 1388 x 748 canvas. The VOICES card includes
  GLIDE and HOLD; FILTER, FILTER ENVELOPE and AMP ENVELOPE share a taller top
  row with 128 px graphs, while FILTER MODS, LFO and MOD MATRIX form the lower
  row. GUI OPTIONS keeps only theme-neutral options (Value Labels, Animations,
  User Folder, Credits). If the GPU post-process is unavailable, the CPU
  fallback keeps the same layout/colours and static background grain (as a
  cached tiled overlay, without a full-canvas CPU effect) but omits
  glow/halo; GUI OPTIONS shows a **FILM RENDERER: CPU FALLBACK** notice. Set
  `"filmCpuFallback": true` in `Documents/KLANG/ui/gui-state.json` to force
  CPU mode deliberately (`false` restores automatic GPU selection).
- **Unified numeric value display:** one formatter for editor and host/DAW.
  No percentages or percent scaling: unitless controls show normalised
  numbers (`0.000 … 1.000` / `-1.000 … +1.000`); physical values carry units
  (`dB`, `Hz`/`kHz`, `ms`/`s`, `st`/`ct`, `:1`) and positive dB/st/ct/bipolar
  values carry `+`. Decimals follow the finest fine-mode resolution. ADSR
  Attack/Decay/Release show real `ms`/`s` time. See
  `docs/value-display-concept.md`.
- **Keyboard & accessibility:** Tab / Shift+Tab traverses every visible
  control in visual order (including graphs, overlays and open lists keep
  focus trapped); the white focus ring appears only for keyboard navigation,
  arrows edit the focused control, Enter/Space activates it, Esc or a mouse
  click clears the ring. Custom controls expose names, descriptions, values
  and actions to screen readers.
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
- **Theme:** Film is the only theme in KLANG. Legacy Dark/Mid-Dark/Cream/Video
  themes and theme XML/palette customization are retired for KLANG (the
  shared UI kit keeps them for SCHLAG in `schlag_ui`). GUI state is
  stored in `Documents/KLANG/ui/gui-state.json` schema v10 (Value Labels,
  Animations, graph toggles); older state files and `gui-state-film.json` are
  migrated automatically, and preset files never carry theme/style keys.
- **MCP server:** Settings → **MCP SERVER** toggles a local Streamable-HTTP
  MCP server (`http://127.0.0.1:61170/mcp`, **Copy URL** + status line;
  persisted as `mcpEnabled` in `gui-state.json`). It runs while the plugin
  instance runs, also with the editor closed, and exposes parameter, model,
  preset and note tools (`get_info`, `list_parameters`, `get_parameter`,
  `set_parameter`, `set_parameters`, `list_models`, `set_model`,
  `list_presets`, `load_preset`, `save_preset`, `note_on`, `note_off`,
  `all_notes_off`). Remote-MCP clients (e.g. OpenCode) use type `remote` and
  url `http://127.0.0.1:61170/mcp`. When a newer GitHub release exists, the
  Settings version line shows the plain text hint
  `KLANG v1.7.3 - an update is available on GitHub: v1.7.4` (not a link; the
  project URL line below remains clickable).
- **Header logo:** the KLANG wordmark is followed directly by three sine waves
  (smallest wave in the theme highlight red, the two outer waves attenuated
  with round caps; 24 px high, 2.2 px after the G). It replaces the former red
  full stop; vector sources live in `design/logo/` (`klang-waves.svg`,
  `klang-logo-dark.svg`, `klang-logo-cream.svg`).

## Options

| Option | Default | Description |
|---|---|---|
| `KLANG_CRT_GPU` | `ON` | GPU Film post-process (`MonitorEffectGL`, historical option name); OFF builds the CPU `FilmEffect` path only. |
| `KLANG_CPU_VARIANT` | `OFF` | Build a separate `KLANG_CPU` VST3 variant with the GPU Film path off (CPU fallback test). |
| `KLANG_RUN_CHECKS_AFTER_BUILD` | `OFF` | Windows only: when enabled, after every `KLANG_VST3` or `KLANG_CLAP` build, build `KLANGRender` as a dependency and run `tools/run-checks.ps1 -SkipBuild` (40 KLANGRender checks incl. `--check-mcp` + doc sync + nulltest + benchmark, ~2-3 min). Off by default for fast local builds; run `pwsh tools/run-checks.ps1` in CI/release or pass `-DKLANG_RUN_CHECKS_AFTER_BUILD=ON`. Needs `pwsh` 7. |
| `KLANG_MSVC_ANALYZE` | `OFF` | Apply MSVC `/analyze` to the project's own source files (separate analysis build). See `docs/static-analysis.md`. |
| `KLANG_SANITIZE_ADDRESS` | `OFF` | Build with AddressSanitizer (`/fsanitize=address` / `-fsanitize=address`) in a separate build directory. |
| `KLANG_SANITIZE_UNDEFINED` | `OFF` | Build with UndefinedBehaviorSanitizer (Clang/GCC only; ignored for MSVC). |

All options are compile-time switches. KLANG is Film-only:
`KLANG_FILM_THEME=ON`, `KLANG_NEW_THEME=ON` and
`KLANG_THEME_CUSTOMIZATION=OFF` are forced in `CMakeLists.txt`; the shared UI
kit defaults every theme option to `OFF` and products select their family
explicitly via `schlag_ui` (SCHLAG) or `klang_ui_film` (KLANG and
future Film products).

## Layout

```text
KLANG/
  src/
    core/                 ModelCatalog (63 models, family, texts)
    engines/              OscillatorEngine, BraidsEngine, PlaitsEngine
    PluginProcessor.*     voices, envelopes, filter, LFO, mod matrix, state
    PluginEditor.*        one editor, parameterised per family
    MasterFx.*            IR, compressor, tape
  shared/                 UI kit (API 2), physically split into theme families:
    core/                 neutral core (`klang_ui`): tokens, shared widgets,
                          layout builders, BrowserPopup, UiTheme, UiFont
    film/                 Film family (`klang_ui_film`, KLANG): Film tokens,
                          Film LookAndFeel/widgets, Settings overlay,
                          FilmEffect, MonitorEffectGL, ScopeComponent
    legacy/               Legacy family (`schlag_ui`, SCHLAG): V05
                          palettes/LookAndFeel, CRT MonitorEffect, legacy
                          widgets
  vendor/                 JUCE, Mutable eurorack DSP, sst-*
  presets/                factory bank (Init + Braids/ + Plaits/)
  themes/                 legacy theme XML files (SCHLAG / archive only)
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

The CLAP artefact embeds per-voice polyphonic modulation and is built in a
separate build directory with `-DKLANG_CLAP_PROTOTYPE=ON` (the
[clap-juce-extensions](https://github.com/free-audio/clap-juce-extensions)
sources are vendored in `vendor/`):

```powershell
cmake -S . -B build-clap -G "Visual Studio 18 2026" -A x64 -DKLANG_CLAP_PROTOTYPE=ON
cmake --build build-clap --config Release --target KLANG_CLAP
```
`KLANGRender` is the offline render harness and the snapshot tool
(`--theme-snapshot out.png`; the Film theme is always rendered).

Release package: `pwsh tools/release.ps1` builds
`out/KLANG-<version>-win64.zip` from the VST3/CLAP Release artifacts, the
manual, the CLAP modulation-target list and the Film screenshot, and prints
size and SHA-256. It does not build the plugins itself.

### Development workflow (agents and humans)

- **Headless verification pipeline:** `pwsh tools/run-checks.ps1` builds
  `KLANGRender` and runs 40 gate checks (incl. `--check-mcp`) + docs-safety sync, the deterministic
  nulltest (`tools/reference-hashes.json`) and an advisory benchmark
  (`tools/bench-baseline.json`). Audio safety stages and single-source limits
  (`tools/audio-safety-limits.json`): `docs/audio-safety.md`.
- **Close the plugin in the host before rebuilding**, then reopen it. Otherwise
  the host keeps the old DLL and the browser lists duplicate entries.
- **Screenshots must not steal focus:** never raise a window just to capture it.
  Prefer the headless `KLANGRender` snapshots; for visible windows use Windows
  Graphics Capture, with `PrintWindow` only after checking it is not black.
- Full agent rules: `AGENTS.md`. Film post-process (GPU/CPU) details:
  `docs/ui/film-postprocess.md`.

## Presets

- Factory bank: `presets/Init.xml` plus `presets/Braids/*.xml` and
  `presets/Plaits/*.xml`. The folder is embedded as a zip and installed once
  into `Documents/KLANG/Presets` when that folder is empty.
- KLANG no longer installs legacy theme XML files; the `themes/` repository
  folder is kept for SCHLAG/archive compatibility.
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
- `docs/film-design-system.md` - binding Film design rules (layout, spacing, typography, controls, overlays)
- `docs/film-theme.md` - Film theme overview: defaults, renderer status, build and verification
- `docs/klang-design-language.md` - shared design language, terminology and architecture decisions
- `docs/archive/design-system-legacy.md` - archived legacy V05/Dark/Mid-Dark/Cream design rules (SCHLAG reference)
- `docs/preset-browser.md` — preset browser internals and tag extension
- `docs/filter-oversampling-ab.md` — filter oversampling A/B measurements
- `docs/performance-optimization.md` — performance notes and measurements
- `docs/r4-klangneutral-plan.md` — historical plan/results for sound-neutral R4 optimization
- `docs/ports.md` — macOS/Linux port notes (x86_64/SSE2 requirement)
- `docs/ui/film-postprocess.md` — Film post-process (GPU `MonitorEffectGL`, CPU `FilmEffect`, CPU fallback)
- `docs/Clap+Mod-Matrix-Desitinations.md` — English reference for all modulation-matrix destinations
- `docs/KLANG-Manual.md` — combined manual: all Braids/Plaits oscillator modes, CLAP polyphonic parameters, filter classes, master FX chain and modulation-matrix destinations
- `docs/archive/` — historical, unmaintained snapshots (legacy design system, video theme, CRT notes, old status/merge/spacing records)
- Release builds stage both `KLANG-Manual.md` and `Clap+Mod-Matrix-Desitinations.md` next to the VST3 artefact and in the shared `VST3` folder.

## Credits

JUCE, Mutable Instruments Braids & Plaits & stmlib, Surge Synth Team
sst-filters & sst-basic-blocks, Jatin Chowdhury ChowTape. See `NOTICE.md`.
