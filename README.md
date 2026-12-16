# KLANG

**Dual macro oscillator instrument** — Braids and Plaits DSP in one plugin,
with Surge filter models and a master FX chain with early reflections IR, M/S compressor and tape saturation...


KLANG is the merged successor of `polyBraids` and `polyPlaits`. Both engines
live behind one oscillator interface; the MACRO OSC section switches between
them.

- **Status:** 1.4.0
- **VST3 code:** `Klng` — CID `ABCDEF019182FAEB426A726E4B6C6E67`
- **Bundle ID:** `com.studiobischof.klang`
- **Data folder:** `Documents/KLANG` (presets, UI layouts, GUI state)

![KLANG editor](docs/screenshot-dark.png)

## Features

- 63 models: 47 Braids + 16 Plaits, grouped by family in the model menu.
- Macro controls: `timbre`, `harmonics`, `morph` (−1…+1), `color` (0…1).
  Braids uses TIMBRE + COLOR, Plaits uses HARMONICS + TIMBRE + MORPH.
- Noise: `noiseLevel` (0…1) plus `noiseTilt` (−1…+1, ±12 dB around 1 kHz,
  level-compensated).
- **Master FX chain:** convolution IR (pre-delay, low cut, mix), mid/side
  compressor (separate mid/side threshold, ratio, attack, release and makeup),
  and a tape stage (drive, saturation, bias, in/out gain, wow/flutter with
  sync, IPS 15/30). Dedicated overlay, per-stage toggles in the title bar and
  a master bypass.
- **Polyphony & unison:** up to 24 voices with round-robin allocation and
  current/retrigger voice stealing; unison stacks up to the voice count with
  spread, detune and equal-power panning; glide/legato and voice hold/latch.
- Envelopes, Surge filters, LFOs, 10-slot mod matrix and step sequencer from
  the shared core. 16 filter types, including OB-Xd Xpander and the 24 dB
  Cytomic Cascade; K35 runs with 2× filter oversampling.
- **Unified, grouped mod-matrix** destinations with a per-family mask; Braids-only
  targets are `Osc/Coarse`, `Osc/Color`, `Osc/FM`, Plaits-only are
  `Osc/Harmonics`, `Osc/Morph`.
- Custom two-column preset browser: folders + root presets on the left, the
  active folder's presets on the right, current preset marked and scrolled to.
- Preset and folder context menu (right-click): **Rename**, **Show in
  Explorer** and **Delete** (with confirmation, into the system trash).
  **Save As** selects the target folder above the name and can create new
  folders; **Open Folder** in Settings reveals the current preset.
- Themes: **Dark** (default), **Terminal**, **Atari**, **Inverse**;
  experimental **Video** when built with `-DKLANG_VIDEO_THEME=ON`.
  Factory theme files (`themes/Dark_Orange.xml`, `themes/Dark_Standard.xml`)
  are embedded and installed into `Documents/KLANG/Themes` when that folder is
  empty; **Load Theme / Save Theme** exchange `KLANGTheme` XML files.

## Options

| Option | Default | Description |
|---|---|---|
| `KLANG_VIDEO_THEME` | `OFF` | Experimental video background theme (optional fifth theme). See `docs/video-theme.md`. |
| `KLANG_CUSTOM_FONT` | `OFF` | Use JetBrains Mono for all UI text. See `docs/font-option.md`. |

Both options are compile-time switches. With `OFF` the build is unchanged.

## Layout

```text
KLANG/
  src/
    core/                 ModelCatalog (63 models, family, texts)
    engines/              OscillatorEngine, BraidsEngine, PlaitsEngine
    PluginProcessor.*     voices, envelopes, filter, LFO, mod matrix, state
    PluginEditor.*        one editor, parameterised per family
    BrowserPopup.h         shared two-column browser (presets, filters)
    MasterFx.*            IR, compressor, tape
  shared/                 UI kit (theme, widgets, layout builders)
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
`KLANGRender` is the offline render harness and the snapshot tool
(`--theme-snapshot out.png <themeIndex>`).

### Development workflow (agents and humans)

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
- Factory themes: `themes/Dark_Orange.xml` and `themes/Dark_Standard.xml` are
  embedded as a zip and installed once into `Documents/KLANG/Themes` when that
  folder is empty.
- Migrated from the legacy products with `tools/migrate-presets.ps1`:
  Plaits shape `+47`, Braids timbre `2x−1`, `noise` → `noiseLevel`/`noiseTilt`,
  mod destination indices remapped to the unified table.
- Presets store the raw parameter values; the model order is append-only.

## Documentation

- `docs/merge-status.md` — architecture and merge decisions
- `docs/preset-browser.md` — preset browser internals and tag extension
- `docs/filter-oversampling-ab.md` — filter oversampling A/B measurements
- `docs/development-de.md` — development notes
- `docs/video-theme.md` — experimental video theme
- `docs/font-option.md` — optional custom UI font
- `docs/design-system.md` — layout and spacing rules
- `docs/ui/crt-monitor.md` - CRT monitor effect (GPU postprocess, CPU fallback)
- `docs/Clap+Mod-Matrix-Desitinations.md` - English reference for all modulation-matrix destinations
- `docs/KLANG-Manual.md` - combined manual: all Braids/Plaits oscillator modes, CLAP polyphonic parameters, filter classes, master FX chain and modulation-matrix destinations
- `docs/current-status.md` - current project state (CLAP worktree, UI themes, preset XML, performance, builds)
- `docs/r4-klangneutral-plan.md` - implementation plan for sound-neutral R4 optimization
- Release builds stage both `KLANG-Manual.md` and `Clap+Mod-Matrix-Desitinations.md` next to the VST3 artefact and in the shared `VST3` folder.

## Credits

JUCE, Mutable Instruments Braids & Plaits & stmlib, Surge Synth Team
sst-filters & sst-basic-blocks, Jatin Chowdhury ChowTape. See `NOTICE.md`.
