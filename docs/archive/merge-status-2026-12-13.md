# Merge status and architecture

**Historischer Stand 13.12.2026 (KLANG 0.1.0)** — Theme-/Spacing-Aussagen durch `docs/archive/design-system-legacy.md` und `docs/current-status.md` überholt.

Stand: 2026-12-13, KLANG 0.1.0.

## Engines

Both engines implement `OscillatorEngine` (`src/engines/OscillatorEngine.h`):

```cpp
class OscillatorEngine {
    virtual OscFamily family() const;
    virtual double sampleRate() const;      // Braids 96k, Plaits 47872.34
    virtual int blockSize() const;          // 24 frames
    virtual void reset();
    virtual void setModel(int familyModel);
    virtual void setParameters(const OscParameters&);
    virtual void trigger(OscTrigger);
    virtual void renderBlock(float* out);
};
```

- `BraidsEngine` owns `braids::MacroOscillator` and renders 24-sample blocks.
- `PlaitsEngine` owns `plaits::Voice`, its 16 KiB RAM and 24 frames.
- `Voice` keeps both engines alive and renders only the active family. A
  family switch fades the voice out (~5 ms), swaps the engine at silence and
  fades back in. No allocation on the audio thread.
- The shared resampling ring (`kRingSize = 32768` floats per voice) stays in
  `Voice`; only the engine's native rate and block size differ.

## Models

`src/core/ModelCatalog.*` is the single model table:

- index `0…46` Braids, `47…62` Plaits;
- each entry carries family, name, description and up to three macro
  descriptors (`parameterId`, title, description);
- the family is derived from the index;
- order is append-only so stored `shape` values stay valid.

The editor's model popup is filtered to the active family; the host sees all
63 choice names.

## Parameters

| ID | Range | Family |
|---|---|---|
| `shape` | 0…62 | both |
| `harmonics` | −1…+1 | Plaits |
| `timbre` | −1…+1 | both (Braids maps `(t+1)/2`) |
| `morph` | −1…+1 | Plaits |
| `color` | 0…1 | Braids |
| `noiseLevel` | 0…1 | both |
| `noiseTilt` | −1…+1 | both |

Default/Init: Braids CSAW, `timbre = −1`, `harmonics = 0`, `morph = 0`,
`color = 0`, `noiseLevel = 0`. Switching to Plaits starts with Classic VA
(`shape = 47`) and the same knob positions.

## Mod matrix

One fixed, grouped destination table in `PluginProcessor.cpp` (not sorted):

```text
None, Osc, Filter, Env, LFO, Seq, Level, Matrix, Tape
```

- The choice index maps to a stable destination id via `modDestChoiceIds()`.
- Braids targets use the ids `7` (Coarse), `14` (Color), `20` (FM);
  `Osc/Noise Filter` is id `47`.
- Braids-only targets are ignored in the Plaits family and vice versa.
- The UI hides unsupported destinations and names the oscillator folder
  `BRAIDS OSC` / `PLAITS OSC`.

## Noise

- `noiseLevel` 0…1, `noiseTilt` 0…1 (legacy host ID; display name Noise Filter).
- Two cascaded one-poles (12 dB/oct) lowpass the white noise; 1 = open white,
  0 = 30 Hz dark; log cutoff sweep 20 kHz…30 Hz. Both are CLAP poly targets.
- `Osc/Noise` modulates the level, `Osc/Noise Filter` the cutoff.
- The DSP scales the level by 0.5; the old bipolar noise is gone.

## State and presets

- No runtime legacy migrations in `loadState`; it reads the current schema
  only.
- Presets are stored as raw parameter values in XML.
- `tools/migrate-presets.ps1` rewrites the legacy bank once:
  Plaits shape `+47`, Braids timbre `2x−1`, Braids harmonics/morph `0`,
  `noise` → `noiseLevel`/`noiseTilt`, Braids mod destination indices mapped
  through the old sorted list to the new fixed table.
- Factory bank: `presets/Init.xml` + 26 Braids + 4 Plaits.

## UI

- Fixed content grid 1220 × 696; the whole content scales uniformly.
- Five columns of 224 px with 16 px gaps.
- MACRO OSC title line: `BRAIDS OSC ─── PLAITS OSC`, active family underlined.
- Macro section height 436 px; Braids shows two macro groups, Plaits three.
- Themes: `0 Dark`, `1 Inverse`, `2 Atari`, `3 Video` (experimental);
  default Dark, settings order Dark / Inverse / Atari.
- Preset browser: two columns (folders + root presets left, active folder's
  presets right), active preset marked and scrolled into view.

## Verification

- Braids null test vs. polyBraids: bit-identical (`ED5327…`).
- Plaits null test vs. polyPlaits: bit-identical (`F3F6BB…`).
- All 63 models render without crash and non-silent.
- Family switch under a held note: finite, no NaN, no crash.
- Migrated presets render non-silent (Floating + Wind, Inverse Klopper,
  Random Hold 2, Dirty Pulse, High Modem Sounds, Feenstaub).

## Known follow-ups

- Spacing/design tokens: `polyMutable/DESIGN-SPACING-BRIEFING.md`.
- Remaining spacing differences in the FILTER and right-hand columns.
- Optional git history/remote for the standalone repo.
