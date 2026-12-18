# Third-party components

KLANG contains or links against the following third-party software.
All components are vendored in `vendor/` for reproducible builds.

## JUCE

- Version: 8.0.15 (commit `91ad83ae34a81e0833b1a2b0866f54846370ae53`)
- Source: https://github.com/juce-framework/JUCE
- License: AGPL-3.0 or commercial JUCE licence
- Used for: plugin framework, audio/MIDI handling, GUI

## Mutable Instruments eurorack (Braids & Plaits)

- Source: https://github.com/pichenettes/eurorack
- Upstream commit: `f4cfa7697095a28d292bff758beb51deb49b5a86`
- License: MIT for the Braids/Plaits sources (© Émilie Gillet)
- Used for: the macro oscillator DSP (`braids/`, `plaits/`, `stmlib/`)
- Note: the vendored copies contain small local adaptations needed to run the
  oscillators at plugin sample rates and inside a polyphonic voice structure.
  The Braids tree additionally carries division-by-zero fixes for very low
  pitches and freshly initialised voices.

## Plaits Palette engine sources (Rubato Audio / Lyle Mills and contributors)

- Source: https://github.com/lylepmills/eurorack
- Commit: `f347d4c905e627255da92c3772e9c1761932fe33`
- License: MIT (per-file SPDX headers stay in the vendored sources)
- Used for: the additional Plaits engines and helpers under
  `vendor/eurorack/plaits/dsp/engine2/`, `vendor/eurorack/plaits/dsp/engine/`,
  `vendor/eurorack/plaits/dsp/chords/chord_bank.*` and
  `vendor/eurorack/plaits/build_config.h`.
- Authors: Lyle Mills / Rubato Audio (Rubato Labs engines and helpers), with
  community models by Tim Churches, Tom Burns, Dylan Bolink, Combust and Dirk
  Hoppmann; STK-derived Shakers/Brass models after Perry R. Cook and Gary P.
  Scavone; the Acid resonance taper follows Open303 (Robin Schmidt, MIT).
- Note: `integrated_wavetable.h` is adapted to use KLANG's single
  `wav_integrated_waves` table; the Plaits Voice keeps its existing KLANG
  stereo extension alongside the Palette engine registration.

## Surge sst-filters

- Source: https://github.com/surge-synthesizer/sst-filters
- Upstream commit: `67fcbae3888aabbd0dd52d4a6794d0d7faaa4038`
- License: GPL-3.0
- Used for: the filter models (K35 ladder, OB-Xd variants)

## Surge sst-basic-blocks

- Source: https://github.com/surge-synthesizer/sst-basic-blocks
- Upstream commit: `1d8ea2294d9b7dfe13d986b2e2b439ea80fde160`
- License: GPL-3.0
- Used for: DSP helper classes required by sst-filters

## ChowTape / AnalogTapeModel

- Source: https://github.com/jatinchowdhury18/AnalogTapeModel
- Author: Jatin Chowdhury
- License: GPL-3.0
- Used for: the tape hysteresis and loss-filter model in the master FX tape
  stage. The plugin uses its own RK2 implementation, but the model and
  coefficients follow the original code.

## Trademarks

“Braids”, “Plaits” and “Mutable Instruments” are names of the original
open-source Eurorack modules by Émilie Gillet. This project is an independent
adaptation and is not affiliated with or endorsed by Mutable Instruments.
