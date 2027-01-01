# KLANG — Modulation Matrix Destinations

This document explains every destination available in the KLANG modulation
matrix. Each entry follows the same structure:

- **What** — what the destination changes.
- **Effect** — how the sound reacts and which oscillator/filter section is affected.
- **Use** — musical applications and why the destination is useful.
- **Details** — optional notes about knob ranges, units, engine differences and
  per-voice behaviour.

## Modulation Matrix Destination Index

Jump directly to any destination explanation:

**Oscillator Destinations**

| Destination | Destination | Destination |
|---|---|---|
| [Osc/Coarse](#Osc/Coarse) | [Osc/Fine](#Osc/Fine) | [Osc/Timbre](#Osc/Timbre) |
| [Osc/Color](#Osc/Color) | [Osc/FM](#Osc/FM) | [Osc/Harmonics](#Osc/Harmonics) |
| [Osc/Morph](#Osc/Morph) | [Osc/Noise](#Osc/Noise) | [Osc/Noise Filter](#Osc/Noise%20Filter) |
| [Osc/Detune](#Osc/Detune) | [Osc/Trigger](#Osc/Trigger) | [Osc/Bend Range](#Osc/Bend%20Range) |
| [Osc/Plaits Decay](#Osc/Plaits%20Decay) | [Osc/LPG Colour](#Osc/LPG%20Colour) | [Osc/Level Accent](#Osc/Level%20Accent) |
| [Osc/FM Att](#Osc/FM%20Att) | [Osc/Timbre Att](#Osc/Timbre%20Att) | [Osc/Morph Att](#Osc/Morph%20Att) |
| [Osc/Pan Spread](#Osc/Pan%20Spread) | [Osc/Aux OSC](#Osc/Aux%20OSC) |  |

**Filter Destinations**

| Destination | Destination | Destination |
|---|---|---|
| [Filter/Cutoff](#Filter/Cutoff) | [Filter/Resonance](#Filter/Resonance) | [Filter/Drive](#Filter/Drive) |

**Envelope Source Destinations**

| Destination | Destination | Destination |
|---|---|---|
| [Env/Amp Strength](#Env/Amp%20Strength) | [Env/Filter Strength](#Env/Filter%20Strength) | [Env/Aux Strength](#Env/Aux%20Strength) |

**LFO Destinations**

| Destination | Destination | Destination |
|---|---|---|
| [LFO/LFO1Rate](#LFO/LFO1Rate) | [LFO/LFO2Rate](#LFO/LFO2Rate) | [LFO/LFO1Shape](#LFO/LFO1Shape) |
| [LFO/LFO2Shape](#LFO/LFO2Shape) | [LFO/LFO1Delay](#LFO/LFO1Delay) | [LFO/LFO1Fade](#LFO/LFO1Fade) |
| [LFO/LFO1FadeOut](#LFO/LFO1FadeOut) | [LFO/LFO2Delay](#LFO/LFO2Delay) | [LFO/LFO2Fade](#LFO/LFO2Fade) |
| [LFO/LFO2FadeOut](#LFO/LFO2FadeOut) | [LFO/LFO3Rate](#LFO/LFO3Rate) | [LFO/LFO3Shape](#LFO/LFO3Shape) |
| [LFO/LFO3Delay](#LFO/LFO3Delay) | [LFO/LFO3Fade](#LFO/LFO3Fade) | [LFO/LFO3FadeOut](#LFO/LFO3FadeOut) |

**Sequencer Destinations**

| Destination | Destination | Destination |
|---|---|---|
| [Seq/Notes](#Seq/Notes) | [Seq/Pitch](#Seq/Pitch) | [Seq/Range](#Seq/Range) |
| [Seq/Time](#Seq/Time) |  |  |

**Amp Destinations**

| Destination | Destination | Destination |
|---|---|---|
| [Amp/Volume](#Amp/Volume) | [Amp/Pan](#Amp/Pan) |  |

**Matrix Destinations**

| Destination | Destination | Destination |
|---|---|---|
| [Matrix/MOD1Am](#Matrix/MOD1Am) | [Matrix/MOD2Am](#Matrix/MOD2Am) | [Matrix/MOD3Am](#Matrix/MOD3Am) |
| [Matrix/MOD4Am](#Matrix/MOD4Am) | [Matrix/MOD5Am](#Matrix/MOD5Am) | [Matrix/MOD6Am](#Matrix/MOD6Am) |
| [Matrix/MOD7Am](#Matrix/MOD7Am) | [Matrix/MOD8Am](#Matrix/MOD8Am) | [Matrix/MOD9Am](#Matrix/MOD9Am) |
| [Matrix/MOD10Am](#Matrix/MOD10Am) |  |  |

**Tape / Master FX Destinations**

| Destination | Destination | Destination |
|---|---|---|
| [Tape/Drive](#Tape/Drive) | [Tape/Sat](#Tape/Sat) | [Tape/Bias](#Tape/Bias) |
| [Tape/In](#Tape/In) | [Tape/Out](#Tape/Out) | [Tape/Wow Depth](#Tape/Wow%20Depth) |
| [Tape/Wow Rate](#Tape/Wow%20Rate) | [Tape/Wow Var](#Tape/Wow%20Var) | [Tape/Wow Drift](#Tape/Wow%20Drift) |
| [Tape/Flut Depth](#Tape/Flut%20Depth) | [Tape/Flut Rate](#Tape/Flut%20Rate) |  |

**Envelope ADSR and Trigger Destinations**

| Destination | Destination | Destination |
|---|---|---|
| [Env/Amp Atk](#Env/Amp%20Atk) | [Env/Amp Dec](#Env/Amp%20Dec) | [Env/Amp Sus](#Env/Amp%20Sus) |
| [Env/Amp Rel](#Env/Amp%20Rel) | [Env/Amp Trig](#Env/Amp%20Trig) | [Env/Filter Atk](#Env/Filter%20Atk) |
| [Env/Filter Dec](#Env/Filter%20Dec) | [Env/Filter Sus](#Env/Filter%20Sus) | [Env/Filter Rel](#Env/Filter%20Rel) |
| [Env/Filter Trig](#Env/Filter%20Trig) | [Env/Aux Atk](#Env/Aux%20Atk) | [Env/Aux Dec](#Env/Aux%20Dec) |
| [Env/Aux Sus](#Env/Aux%20Sus) | [Env/Aux Rel](#Env/Aux%20Rel) | [Env/Aux Trig](#Env/Aux%20Trig) |

**None**

| Destination | Destination | Destination |
|---|---|---|
| [None](#None) |  |  |

## CLAP Polyphonic Host Parameters

All parameters below are exposed in the CLAP build with
`CLAP_PARAM_IS_MODULATABLE` plus `PER_NOTE_ID`, `PER_KEY`, `PER_CHANNEL` and
`PER_PORT` capability. In Bitwig they therefore appear as **per-voice /
polyphonically modulatable** parameters and can receive note-addressed
`CLAP_EVENT_PARAM_MOD` modulation. The same parameters are also available in
VST3 as regular host parameters, but VST3 host modulation is global
(monophonic); the per-voice/polyphonic path is CLAP-specific.

| Section | Parameter ID | Host / UI Name |
|---|---|---|
| Filter | `cutoff` | [Cutoff](#Filter/Cutoff) |
| Filter | `resonance` | [Resonance](#Filter/Resonance) |
| Filter | `drive` | [Drive](#Filter/Drive) |
| Filter | `filterAttack` | [Filter Attack](#Env/Filter%20Atk) |
| Filter | `filterDecay` | [Filter Decay](#Env/Filter%20Dec) |
| Filter | `filterSustain` | [Filter Sustain](#Env/Filter%20Sus) |
| Filter | `filterRelease` | [Filter Release](#Env/Filter%20Rel) |
| Amp / Pan | `voiceAmp` | [Voice Amp](#Amp/Volume) |
| Amp / Pan | `pan` | [Pan](#Amp/Pan) |
| Oscillator | `harmonics` | [Harmonics](#Osc/Harmonics) |
| Oscillator | `timbre` | [Timbre](#Osc/Timbre) |
| Oscillator | `color` | [Color](#Osc/Color) |
| Oscillator | `morph` | [Morph](#Osc/Morph) |
| Oscillator | `noiseLevel` | [Noise Level](#Osc/Noise) |
| Oscillator | `noiseTilt` | [Noise Filter](#Osc/Noise%20Filter) |
| Oscillator | `tuning` | [Tuning](#Osc/Coarse) |
| Oscillator | `fineTuning` | [Fine Tuning](#Osc/Fine) |
| Oscillator | `detune` | [Detune](#Osc/Detune) |
| Oscillator | `spread` | [Pan Spread](#Osc/Pan%20Spread) |
| Oscillator | `bendRange` | [Bend Range](#Osc/Bend%20Range) |
| Oscillator | `oscFm` | [Osc FM](#Osc/FM) |
| Oscillator | `oscTriggerGate` | [Osc Trigger](#Osc/Trigger) |
| Oscillator | `plaitsDecay` | [Plaits Decay](#Osc/Plaits%20Decay) |
| Oscillator | `plaitsLpgColour` | [Plaits LPG Colour](#Osc/LPG%20Colour) |
| Oscillator | `plaitsLevel` | [Plaits Level / Accent](#Osc/Level%20Accent) |
| Oscillator | `plaitsFmAmount` | [Plaits FM Att](#Osc/FM%20Att) |
| Oscillator | `plaitsTimbreAmount` | [Plaits Timbre Att](#Osc/Timbre%20Att) |
| Oscillator | `plaitsMorphAmount` | [Plaits Morph Att](#Osc/Morph%20Att) |
| Oscillator | `auxOscLevel` | [Aux OSC](#Osc/Aux%20OSC) |
| Envelope | `ampAttack` | [Amp Attack](#Env/Amp%20Atk) |
| Envelope | `ampDecay` | [Amp Decay](#Env/Amp%20Dec) |
| Envelope | `ampSustain` | [Amp Sustain](#Env/Amp%20Sus) |
| Envelope | `ampRelease` | [Amp Release](#Env/Amp%20Rel) |
| Envelope | `auxAttack` | [Aux Attack](#Env/Aux%20Atk) |
| Envelope | `auxDecay` | [Aux Decay](#Env/Aux%20Dec) |
| Envelope | `auxSustain` | [Aux Sustain](#Env/Aux%20Sus) |
| Envelope | `auxRelease` | [Aux Release](#Env/Aux%20Rel) |
| Envelope | `envAmpStrength` | [Amp Strength](#Env/Amp%20Strength) |
| Envelope | `envFilterStrength` | [Filter Strength](#Env/Filter%20Strength) |
| Envelope | `envAuxStrength` | [Aux Strength](#Env/Aux%20Strength) |
| Envelope | `envAmpTrig` | [Amp Env Trig](#Env/Amp%20Trig) |
| Envelope | `envFilterTrig` | [Filter Env Trig](#Env/Filter%20Trig) |
| Envelope | `envAuxTrig` | [Aux Env Trig](#Env/Aux%20Trig) |
| LFO 1 | `lfoRate` | [LFO Rate](#LFO/LFO1Rate) |
| LFO 1 | `lfoDelay` | [LFO Delay](#LFO/LFO1Delay) |
| LFO 1 | `lfoFade` | [LFO Fade In](#LFO/LFO1Fade) |
| LFO 1 | `lfoFadeOut` | [LFO Fade Out](#LFO/LFO1FadeOut) |
| LFO 1 | `lfoRound` | [LFO Shape Rounding](#LFO/LFO1Shape) |
| LFO 2 | `lfo2Rate` | [LFO2 Rate](#LFO/LFO2Rate) |
| LFO 2 | `lfo2Delay` | [LFO2 Delay](#LFO/LFO2Delay) |
| LFO 2 | `lfo2Fade` | [LFO2 Fade In](#LFO/LFO2Fade) |
| LFO 2 | `lfo2FadeOut` | [LFO2 Fade Out](#LFO/LFO2FadeOut) |
| LFO 2 | `lfo2Round` | [LFO2 Shape Rounding](#LFO/LFO2Shape) |
| LFO 3 | `lfo3Rate` | [LFO3 Rate](#LFO/LFO3Rate) |
| LFO 3 | `lfo3Delay` | [LFO3 Delay](#LFO/LFO3Delay) |
| LFO 3 | `lfo3Fade` | [LFO3 Fade In](#LFO/LFO3Fade) |
| LFO 3 | `lfo3FadeOut` | [LFO3 Fade Out](#LFO/LFO3FadeOut) |
| LFO 3 | `lfo3Round` | [LFO3 Shape Rounding](#LFO/LFO3Shape) |
| Sequencer | `seqRange` | [Sequencer Range](#Seq/Range) |
| Sequencer | `glideTime` | [Glide Time](#Seq/Time) |
| Sequencer | `seqNotes` | [Seq Notes](#Seq/Notes) |
| Sequencer | `seqPitch` | [Seq Pitch](#Seq/Pitch) |

**Not polyphonic / not a CLAP per-voice target:** every parameter that is not
listed in the table above stays a global host parameter. This includes all
master/FX parameters (Tape, IR including the `irModel` / IR Model preset
choice, compressor, Master Volume, Amp Volume), matrix slot configuration (`Mod N Enabled` / `Source` / `Dest` /
`Amount`), envelope mode and curve choices, filter type/subtype choices,
oscillator model (`shape`), LFO sync/division/mode choices, sequencer step
configuration, sync/free switches and preset/utility switches. The table above
is the authoritative list of CLAP polyphonic parameters.

## Conventions

- Matrix sources usually produce a bipolar signal in the range `-1 … +1`.
  The slot amount (`Mod 1 Amount` … `Mod 10 Amount`) scales that signal from
  `-100 %` to `+100 %`; the resulting value is added to the destination's base
  parameter value.
- Many destinations exist as host parameters as well. In VST3 they are global
  (monophonic) automation parameters. In CLAP they can additionally be
  modulated polyphonically per note/voice.
- Some destinations only affect one oscillator family:
  - **Braids-only:** `Osc/Coarse`, `Osc/Color`.
  - **Plaits-only:** `Osc/Harmonics`, `Osc/Morph`, `Osc/Plaits Decay`,
    `Osc/LPG Colour`, `Osc/Level Accent`, `Osc/FM Att`, `Osc/Timbre Att`,
    `Osc/Morph Att`.
  - Destinations shared by both families are marked as such.
- Unless noted otherwise, destination values are clamped to their valid range
  after modulation, just like the corresponding panel controls.

---

## Oscillator Destinations

---
<a id="osc/coarse"></a>
### Osc/Coarse

> **What:** Shifts the coarse pitch of the Braids oscillator in quantised semitone steps.
>
> **Effect:** Adds a discrete pitch offset to the active Braids model before the
> oscillator renders. It is not a continuous detune; it is intended for octave,
> fifth, chord and interval jumps.
>
> **Use:** Sequence-like pitch patterns, octave jumps from an envelope or LFO,
> random interval glitches, or speed-up/slow-down effects on Braids models.
>
> **Details:** Braids only. At a full `±100 %` matrix amount the range spans up
> to `±48` semitones, quantised with `round()` in the engine's pitch units. <a id="osc/fine"></a>

---

### Osc/Fine

> **What:** Adds continuous fine pitch modulation in semitones.
>
> **Effect:** Smoothly bends the oscillator pitch up or down. Unlike
> `Osc/Coarse`, the change is continuous and well suited to vibrato and pitch
> envelopes.
>
> **Use:** Vibrato from an LFO, pitch envelopes from an envelope source,
> aftertouch bend, detuned unison-like movement, or slow pitch drift.
>
> **Details:** Shared by Braids and Plaits. At `±100 %` the offset spans
> approximately `±2` semitones. <a id="osc/timbre"></a>

---

### Osc/Timbre

> **What:** Modulates the oscillator's timbre macro control.
>
> **Effect:** Moves the timbre parameter in normalized `0 … 1` space. On Braids
> this changes the harmonic/waveform character of the selected model; on Plaits
> it morphs the timbre axis of the selected engine.
>
> **Use:** Envelope-controlled brightness, LFO-driven timbral movement, velocity
> or keytracked timbre, and evolving textures that stay musical because the
> result is clamped to the valid range.
>
> **Details:** Shared by Braids and Plaits. The base `Timbre` parameter is
> bipolar (`-1 … +1`) on the host and is converted to normalized `0 … 1`
> internally before modulation is added. <a id="osc/color"></a>

---

### Osc/Color

> **What:** Modulates the Braids color macro control.
>
> **Effect:** Changes the second timbre axis of Braids models, often affecting
> waveform symmetry, harmonic balance or noise/edge character depending on the
> model. The destination has no audible effect on Plaits.
>
> **Use:** Dynamic wave shaping on Braids, expressive sweeps with an envelope or
> LFO, and contrasting timbres between soft and hard notes.
>
> **Details:** Braids only. Value range is normalized `0 … 1`. <a id="osc/fm"></a>

---

### Osc/FM

> **What:** Provides a frequency-modulation signal to the oscillator.
>
> **Effect:** On Braids it acts as a continuous pitch/FM offset (up to
> `±60` semitones at full amount), producing vibrato, pitch sweeps, FM-like
> sidebands and aggressive pitch modulation. On Plaits the signal is fed into
> the engine's frequency-modulation input and is scaled by `Plaits FM Att`; the
> result depends on the selected Plaits engine and can range from subtle vibrato
> to bell-like or metallic FM colour.
>
> **Use:** Audio-rate or LFO-driven FM textures, pitch envelopes, Doppler-like
> drops, metallic percussion and engine-specific FM character.
>
> **Details:** Shared by both families, but the response differs: Braids uses
> the direct pitch-offset path; Plaits uses its `frequency` modulation input and
> requires a non-zero `Plaits FM Att` attenuverter to scale the depth. The host
> parameter `Osc FM` is bipolar (`-100 … +100`) and can be modulated in VST3 or
> per voice in CLAP. <a id="osc/harmonics"></a>

---

### Osc/Harmonics

> **What:** Modulates the Plaits harmonics control.
>
> **Effect:** Moves the harmonics axis of the active Plaits engine. Depending on
> the model this changes spectral richness, harmonic distribution or the
> behaviour of the engine's internal parameters.
>
> **Use:** Envelope or LFO sweeps of a Plaits model's harmonic content, velocity
> dependent brightness, and slowly evolving drone textures.
>
> **Details:** Plaits only. The host `Harmonics` parameter is bipolar and is
> converted to normalized `0 … 1` before modulation. <a id="osc/morph"></a>

---

### Osc/Morph

> **What:** Modulates the Plaits morph control.
>
> **Effect:** Moves the morph axis of the active Plaits engine, changing the
> model's waveform, body, vowel or noise character depending on the selected
> engine.
>
> **Use:** Animated morphing pads, envelope-driven timbre transitions, LFO
> movement in place of a fixed morph value, and expressive per-note variation.
>
> **Details:** Plaits only. Value range is normalized `0 … 1`. <a id="osc/noise"></a>

---

### Osc/Noise

> **What:** Modulates the NOISE slider (noise mix level).
>
> **Effect:** Adds or removes noise from the oscillator mix. The noise source
> is chosen with the **White Noise / Pink Noise / Brown Noise** dropdown in
> the title row above the slider. The noise level control is normalized `0 … 1` (shown `0 … 100 %` on the linear NOISE
> slider); modulation can push it from silent to full noise mix.
>
> **Use:** Breath-like attacks, percussive noise bursts synced to an envelope,
> wind textures with an LFO, and dynamic noisy layers.
>
> **Details:** Shared by both families. The noise source is mixed after the
> oscillator path and before the filter; the destination modulates the level
> control, not the noise colour or filter shape. In the CLAP build this is also the
> polyphonic host parameter `noiseLevel` (`0 … 1`), including note-addressed
> per-voice modulation. <a id="osc/noise filter"></a>

---

### Osc/Noise Filter

> **What:** Modulates the FILTER knob next to NOISE (noise lowpass cutoff).
>
> **Effect:** Sets the cutoff of the added noise filter (12 dB/oct). The
> noise shape is selected separately by the **LP FILTER / BP FILTER / HP FILTER** dropdown in the
> title row above NOISE FILTER. In LP mode `100 %` is fully open; the knob's `0 … 100` display remaps the old open
> half so the new `0 %` is the old 50 % cutoff point (about 775 Hz). Turning
> it up sweeps the cutoff logarithmically from there to 20 kHz. There is no
> bright-boost side.
>
> **Use:** Darkening a noise layer from hiss to rumble, shaping breath or wind
> textures, matching noise colour to note dynamics, and creating evolving
> darkening sweeps with envelopes or LFOs.
>
> **Details:** Shared by both families. The host parameter stores `0.5 … 1.0`
> (old 50..100 % cutoff) and displays it as `0 … 100 %`; the matrix adds a
> bipolar modulation value to the cutoff position and clamps it to `0 … 1`, so
> modulation can still darken below the knob minimum down to 30 Hz. In the
> CLAP build this is also the polyphonic host parameter `noiseTilt`
> (`0.5 … 1.0`, the legacy host parameter ID; display name Noise Filter),
> including note-addressed per-voice modulation. <a id="osc/detune"></a>

---

### Osc/Detune

> **What:** Modulates the unison detune spread in cents.
>
> **Effect:** Changes how far apart the stacked unison voices are tuned. Higher
> values produce a wider, beating, chorus-like stack; lower values collapse the
> stack into a tighter sound.
>
> **Use:** Envelope- or LFO-controlled widening, subtle pitch drift on pads,
> and per-note changes in unison character.
>
> **Details:** Shared by both families. The host `Detune` range is `0 … 100`
> cents; a full matrix amount spans `±100` cents. Effective detune is still
> controlled by the `Unison` voice count. <a id="osc/pan spread"></a>

---

### Osc/Pan Spread

> **What:** Modulates the stereo pan spread of the unison stack and of
> internal multi-source models.
>
> **Effect:** In a unison stack, the synth voices fan out from `-100 %`
> (centre/mono) to `100 %` (full left-right spread). For models with internal
> sources (Braids `//x3`, `-_x3`, `/\x3`, `SIx3`, `uuuu`, `WTx4` and Plaits
> `Chords`, `Swarm`), the same value spreads those internal sources around the
> voice's pan position. `0` keeps everything centred; higher values widen the
> stereo image.
>
> **Use:** Envelope- or LFO-driven width swells on pads, keytracked stereo
> opening for chords and swarm clouds, rhythmic width movement, and dynamic
> stereo placement without touching the base Pan Spread knob.
>
> **Details:** Shared by both families. Value range is `0 . 1`; the host
> parameter `Pan Spread` can also be modulated per-voice in CLAP (`spread`).
> Modulation is applied per voice and clamped to `0 . 1`. <a id="osc/aux osc"></a>

---

### Osc/Aux OSC

> **What:** Blends between the Plaits model's main output and its independent
> AUX oscillator output.
>
> **Effect:** `0 %` (the default) outputs the main signal only so existing
> presets stay unchanged; `0..50 %` fades AUX in while the main output stays
> at full level, reaching a 50/50-style full mix at `50 %` (both at their
> native post-processed levels); `50..100 %` fades the main output out while
> AUX stays at full level, ending at AUX only at `100 %`. Available on
> Plaits models whose AUX carries an independent sound (Classic VA,
> Waveshaping, 2-Op FM, Formant, Harmonic, Wavetable, Chords, Speech, Swarm,
> Noise, Particle, String, Modal, Bass Drum, Snare, Hi-Hat, VA + VCF, Phase
> Distortion, Wave Terrain, Chiptune and the fixed MAIN/AUX Palette models).
> Native-stereo models use AUX as the right channel and ignore this
> destination. Chords and Swarm keep the AUX OSC blend active while Pan
> Spread > 0 too: the mono aux voice group / sine swarm layer is mixed into
> both stereo channels without removing the stereo spread.
>
> **Use:** Shape the balance between the main voice and the alternative
> oscillator/extractor output with an envelope or LFO, for example fading in
> the sub oscillator of 2-Op FM, the synced pair of Classic VA, the high-pass
> layer of VA + VCF or the NES triangle bass of Chiptune.
>
> **Details:** Plaits only. Value range `0 . 1`; the host parameter is
> `Aux Oscillator` (`auxOscLevel`), which is also the CLAP polyphonic target.
> Matrix and host modulation add to the panel value and are clamped to
> `0 . 1`. The same parameter is the slider shown when the NOISE title switch
> is set to AUX OSC. <a id="osc/trigger"></a>

---

### Osc/Trigger

> **What:** Triggers a modulation-driven oscillator retrigger when the
> destination crosses its threshold.
>
> **Effect:** Uses a gate/threshold check on the accumulated destination value.
> A rising edge fires the oscillator's modulation retrigger path: Braids strikes
> the exciter and Plaits retriggers its internal trigger/gate handling. This is
> edge-triggered, not a continuous pitch or timbre change.
>
> **Use:** Rhythmic retriggers from a sequencer or LFO, resets on note events
> through modulation routing, and creative "second strike" effects from
> envelopes or gates.
>
> **Details:** Shared by both families. The trigger threshold is `0.5`; a short
> lockout prevents repeated triggers on the same edge. The host parameter is
> `Osc Trigger` (`0 … 1`). <a id="osc/bend range"></a>

---

### Osc/Bend Range

> **What:** Modulates the per-voice pitch-bend range.
>
> **Effect:** Changes how many semitones the pitch wheel travels for each
> voice. The range is `0 … 12` semitones; a full matrix amount spans the full
> 12-semitone range. Routing a source here lets a modulation source control how
> far pitch bend can move that note.
>
> **Use:** Per-note expressive bend depth, automating bend sensitivity from an
> envelope, and performance-oriented modulation setups.
>
> **Details:** Shared by both families. The host parameter `Bend Range` defaults
> to `2` semitones and is also available as a CLAP polyphonic target. <a id="osc/plaits decay"></a>

---

### Osc/Plaits Decay

> **What:** Modulates Plaits' internal decay time (`patch.decay`).
>
> **Effect:** Changes the decay of Plaits' internal engine envelopes and
> exciter/resonator tails, such as string ringing, modal decay, drum tails and
> other model-specific decay behaviour. It is independent of KLANG's amp and
> filter ADSR envelopes.
>
> **Use:** Velocity- or key-dependent pluck length, short percussive clicks
> versus long ringing tails, and evolving physical-model textures.
>
> **Details:** Plaits only. Normalized range `0 … 1`; the base host parameter
> `Plaits Decay` defaults to `0.5`. Higher values produce longer internal decay. <a id="osc/lpg colour"></a>

---

### Osc/LPG Colour

> **What:** Modulates the colour/brightness of Plaits' built-in low-pass gate
> (`lpg_colour`).
>
> **Effect:** Controls how bright or dark the internal LPG response is. Lower
> values produce a softer, darker, more filtered response; higher values pass
> more high-frequency content and sound brighter. At `1.0` the LPG is
> transparent.
>
> **Use:** Modulating the vintage/vactrol-like attack and decay brightness of
> plucked, modal and percussion Plaits models; envelope-driven brightness
> without relying solely on the main filter.
>
> **Details:** Plaits only. Range `0 … 1`; host parameter `Plaits LPG Colour`
> defaults to `1.0` (transparent). <a id="osc/level accent"></a>

---

### Osc/Level Accent

> **What:** Modulates Plaits' internal level/accent input (`modulations.level`).
>
> **Effect:** Changes how strongly Plaits' exciter and internal LPG are driven.
> On models that use the patched level path, this acts as an accent control:
> softer hits are darker and quieter, harder hits are brighter and more intense.
> It is not just a final output volume control.
>
> **Use:** Velocity/accent dynamics on percussive and plucked models, expressive
> per-note articulation, and dynamic variation between gentle and aggressive
> strikes.
>
> **Details:** Plaits only. Range `0 … 1`; host parameter `Plaits Level / Accent`
> defaults to `1.0`. The level input is only patched on percussive/string/modal
> models where Plaits uses its internal gate path. On one-shot drum models
> (Snare, Bass Drum, Hi-Hat) the accent is latched on each trigger; matrix and
> CLAP modulation are applied before the trigger, so per-note offsets shape
> each hit. <a id="osc/fm att"></a>

---

### Osc/FM Att

> **What:** Bipolar attenuverter for Plaits' frequency-modulation amount
> (`patch.frequency_modulation_amount`).
>
> **Effect:** Scales the FM modulation input of Plaits. `0` disables FM
> modulation, positive values pass it at full/normal polarity, and negative
> values invert it. It also participates in Plaits' engine-specific internal
> modulation behaviour described by that patch parameter.
>
> **Use:** Dialling in subtle or extreme FM depth, inverting an envelope-driven
> FM sweep per voice, and keeping FM modulation musical instead of always
> running at full depth.
>
> **Details:** Plaits only. Range `-1 … +1`; host parameter `Plaits FM Att`
> defaults to `0`. Works together with the `Osc/FM` source signal. <a id="osc/timbre att"></a>

---

### Osc/Timbre Att

> **What:** Bipolar attenuverter for Plaits' timbre-modulation amount
> (`patch.timbre_modulation_amount`).
>
> **Effect:** Scales the timbre modulation input and engine-specific internal
> timbre modulation amount of Plaits. Positive values apply it normally,
> negative values invert it, and `0` leaves it neutral.
>
> **Use:** Controlling how strongly timbre modulation reacts, inverting
> timbre envelopes, and using engine-specific modulation scaling (for example
> envelope-shape related behaviour in certain Plaits engines).
>
> **Details:** Plaits only. Range `-1 … +1`; host parameter `Plaits Timbre Att`
> defaults to `0`. <a id="osc/morph att"></a>

---

### Osc/Morph Att

> **What:** Bipolar attenuverter for Plaits' morph-modulation amount
> (`patch.morph_modulation_amount`).
>
> **Effect:** Scales the morph modulation input of Plaits. Positive values apply
> it normally, negative values invert the movement, and `0` disables it.
>
> **Use:** Fine control of morph depth, opposite-direction morph sweeps on
> different voices, and expressive modulation that stays within a useful range.
>
> **Details:** Plaits only. Range `-1 … +1`; host parameter `Plaits Morph Att`
> defaults to `0`.

---

## Filter Destinations

---
<a id="filter/cutoff"></a>
### Filter/Cutoff

> **What:** Modulates the filter cutoff frequency.
>
> **Effect:** Moves the cutoff across the filter's logarithmic frequency range.
> Positive modulation opens the filter toward brighter settings, negative
> modulation closes it toward darker settings. All filter types share this
> destination.
>
> **Use:** Classic envelope filter sweeps, LFO wah effects, velocity/keytracked
> brightness, per-note filter movement and dynamic tone shaping.
>
> **Details:** Shared by all filter types. Matrix modulation is applied in the
> filter's semitone/octave pitch domain before coefficients are calculated; the
> host `Cutoff` parameter covers `20 Hz … 20 kHz` with a log-style response. <a id="filter/resonance"></a>

---

### Filter/Resonance

> **What:** Modulates the filter resonance.
>
> **Effect:** Changes the amount of feedback/emphasis around the cutoff. Higher
> values emphasize the cutoff region; lower values make the filter more
> neutral. The final value is clamped to `0 … 1`.
>
> **Use:** Envelope- or LFO-driven resonance peaks, acid-like filter movement,
> and percussive emphasis that changes per note.
>
> **Details:** Shared by all filter types. Normalized range `0 … 1`; some filter
> models map resonance differently internally, so the perceived character
> depends on the selected filter type. <a id="filter/drive"></a>

---

### Filter/Drive

> **What:** Modulates the filter drive amount (`Drive`, `0 … 100 %`).
>
> **Effect:** Adjusts the pre-gain into the filter path and the associated
> compensation/makeup. Higher drive pushes the filter input harder and changes
> its saturation/edge character; lower drive keeps the signal cleaner. In CLAP
> the drive gain is smoothed per voice, and the filter makeup is recalculated
> for the effective per-voice cutoff and drive.
>
> **Use:** Host/DAW automation of filter drive, per-note drive changes in CLAP,
> dynamic intensity from envelopes or velocity, and making the filter response
> more or less aggressive over time.
>
> **Details:** Matrix destination `Filter/Drive`; host parameter `Drive`
> (`0 … 100 %`); CLAP polyphonic target `drive`. Per-voice in poly mode; the
> paraphonic filter path uses the global host drive.


---

## Envelope Source Destinations

These destinations modulate the strength of the three envelope modulation
sources (Amp, Filter, Aux) when they are used as matrix sources. <a id="env/amp strength"></a>
---

### Env/Amp Strength

> **What:** Scales the amplitude of the Amp envelope modulation source.
>
> **Effect:** Changes how much the Amp envelope signal contributes when it is
> selected as a matrix source. The effective source level is multiplied by
> `1 + modulation` and clamped to `0 … 2`, so positive values increase the
> modulation depth and negative values reduce it.
>
> **Use:** Dynamic modulation depths that depend on another source (for example
> an LFO or aftertouch controlling how strongly the amp envelope modulates
> timbre), or making an envelope source drop out in certain notes.
>
> **Details:** Host parameter `Amp Strength` is bipolar `-1 … +1` (an offset
> around the neutral `0`); matrix and CLAP values are added to that offset. <a id="env/filter strength"></a>

---

### Env/Filter Strength

> **What:** Scales the amplitude of the Filter envelope modulation source.
>
> **Effect:** Controls how strongly the Filter envelope contributes when it is
> used as a matrix source. The source level is multiplied by `1 + modulation`
> and clamped to `0 … 2`.
>
> **Use:** Modulating filter-envelope depth itself, e.g. reducing how much the
> filter envelope modulates timbre on quiet notes or expanding it on sustained
> notes.
>
> **Details:** Host parameter `Filter Strength`, bipolar `-1 … +1`. <a id="env/aux strength"></a>

---

### Env/Aux Strength

> **What:** Scales the amplitude of the Aux envelope modulation source.
>
> **Effect:** Controls how strongly the Aux envelope contributes when it is
> used as a matrix source. The source level is multiplied by `1 + modulation`
> and clamped to `0 … 2`.
>
> **Use:** Independent dynamic control of the third envelope's modulation
> intensity; useful for layered modulation where Aux should become more or less
> important over time.
>
> **Details:** Host parameter `Aux Strength`, bipolar `-1 … +1`.

---

## LFO Destinations

---
<a id="lfo/lfo1rate"></a>
### LFO/LFO1Rate

> **What:** Modulates the LFO 1 rate.
>
> **Effect:** Moves the LFO 1 rate in its normalized parameter range. In free
> mode this changes the cycle frequency continuously; in synced mode the same
> mapping applies to the effective synced rate/division timing.
>
> **Use:** Accelerating or slowing modulation, envelope-controlled vibrato/filter
> movement, and rate modulation from a second LFO.
>
> **Details:** Host parameter `LFO Rate` spans `0.01 … 50 Hz` with a skewed
> response centred near `1 Hz`. The modulation maps the full range: `+100 %`
> reaches `50 Hz`, `−100 %` the `0.01 Hz` minimum and `0 %` leaves the current
> rate unchanged in free and synced mode. In mono mode the LFO rate is global;
> in poly mode it follows the voice, and a global/mono LFO falls back to its
> base rate when no voice is active. <a id="lfo/lfo2rate"></a>

---

### LFO/LFO2Rate

> **What:** Modulates the LFO 2 rate.
>
> **Effect:** Same as `LFO/LFO1Rate`, but for the second LFO.
>
> **Use:** Speeding up or slowing LFO 2 independently of LFO 1 for layered
> modulation.
>
> **Details:** Host parameter `LFO2 Rate`; range matches LFO 1. <a id="lfo/lfo1shape"></a>

---

### LFO/LFO1Shape

> **What:** Modulates LFO 1 shape rounding.
>
> **Effect:** Adjusts the rounding/edge softness of the selected LFO 1 waveform
> where applicable (for example making pulse/triangle edges rounder or sharper).
> It alters the shape characteristic rather than the rate or depth.
>
> **Use:** Evolving waveform character, soft versus hard-edged modulation, and
> adding movement to otherwise static shapes.
>
> **Details:** Host parameter `LFO Shape Rounding` (`0 … 1`). The exact audible
> effect depends on the selected LFO shape. <a id="lfo/lfo2shape"></a>

---

### LFO/LFO2Shape

> **What:** Modulates LFO 2 shape rounding.
>
> **Effect:** Same shape-rounding behavior as `LFO/LFO1Shape`, applied to LFO 2.
>
> **Use:** Independent waveform character changes for the second LFO.
>
> **Details:** Host parameter `LFO2 Shape Rounding` (`0 … 1`). <a id="lfo/lfo1delay"></a>

---

### LFO/LFO1Delay

> **What:** Sets the delay time before LFO 1 starts for a voice (`0 … 7.5 s`).
>
> **Effect:** After note-on, LFO 1 stays at its initial phase with zero fade
> gain for the delay time. In polyphonic mode the delay runs per voice; in
> mono-LFO mode it is shared globally.
>
> **Use:** Delaying vibrato or filter movement until after the attack, creating
> staggered modulation across notes, and keeping the beginning of a note static
> before modulation enters.
>
> **Details:** Matrix destination `LFO/LFO1Delay`; CLAP polyphonic target
> `lfoDelay`; host parameter `LFO Delay` (`0 … 7.5 s`). Per-voice delay is
> applied at note-on; matrix modulation shifts the remaining delay (in mono
> mode the shared global delay). Free mode ignores the delay and its modulation. <a id="lfo/lfo1fade"></a>

---

### LFO/LFO1Fade

> **What:** Sets the fade-in time of LFO 1 (`0 … 7.5 s`).
>
> **Effect:** After the optional delay, the LFO 1 output fades in linearly from
> zero to full depth over this time. In polyphonic mode the fade is calculated
> per voice; in mono mode it is global. Matrix/CLAP modulation follows the same
> mono/global rule; Free mode ignores the fade.
>
> **Use:** Soft modulation entries that grow over a note, gradual vibrato or
> filter opening, and per-note fade times controlled by velocity or CLAP
> modulation.
>
> **Details:** Matrix destination `LFO/LFO1Fade`; CLAP polyphonic target
> `lfoFade`; host parameter `LFO Fade In` (`0 … 7.5 s`). <a id="lfo/lfo1fadeout"></a>

---

### LFO/LFO1FadeOut

> **What:** Sets the fade-out time of LFO 1 (`0 … 7.5 s`).
>
> **Effect:** Controls how quickly the LFO 1 output fades back toward zero when
> the voice/release fade-out is triggered. In polyphonic mode it is evaluated
> per voice; in mono mode it is global.
>
> **Use:** Smoothing the end of modulation, thinning out LFO movement as a note
> decays, and avoiding abrupt modulation changes on release.
>
> **Details:** Matrix destination `LFO/LFO1FadeOut`; CLAP polyphonic target
> `lfoFadeOut`; host parameter `LFO Fade Out` (`0 … 7.5 s`). <a id="lfo/lfo2delay"></a>

---

### LFO/LFO2Delay

> **What:** Sets the delay time before LFO 2 starts for a voice (`0 … 7.5 s`).
>
> **Effect:** After note-on, LFO 2 waits for the delay time before its
> fade-in/output begins. Polyphonic per voice; global in mono-LFO mode.
>
> **Use:** Offsetting the second LFO against LFO 1, delayed secondary movement,
> and per-note stagger.
>
> **Details:** Matrix destination `LFO/LFO2Delay`; CLAP polyphonic target
> `lfo2Delay`; host parameter `LFO2 Delay` (`0 … 7.5 s`). Per-voice delay is
> applied at note-on; matrix modulation shifts the remaining delay (in mono
> mode the shared global delay). Free mode ignores the delay and its modulation. <a id="lfo/lfo2fade"></a>

---

### LFO/LFO2Fade

> **What:** Sets the fade-in time of LFO 2 (`0 … 7.5 s`).
>
> **Effect:** Controls how gradually LFO 2 reaches full output after its
> delay/departure. Polyphonic per voice; global in mono mode. Modulation
> follows the global LFO in mono mode; Free ignores the fade.
>
> **Use:** Slowly emerging second-layer modulation, e.g. delayed timbre or pan
> movement.
>
> **Details:** Matrix destination `LFO/LFO2Fade`; CLAP polyphonic target
> `lfo2Fade`; host parameter `LFO2 Fade In` (`0 … 7.5 s`). <a id="lfo/lfo2fadeout"></a>

---

### LFO/LFO2FadeOut

> **What:** Sets the fade-out time of LFO 2 (`0 … 7.5 s`).
>
> **Effect:** Controls how quickly LFO 2 fades toward zero when its fade-out
> path is triggered. Polyphonic per voice; global in mono mode. Modulation
> follows the global LFO in mono mode; Free ignores it.
>
> **Use:** Smoothly reducing secondary modulation over a note/release, avoiding
> abrupt LFO cutoffs.
>
> **Details:** Matrix destination `LFO/LFO2FadeOut`; CLAP polyphonic target
> `lfo2FadeOut`; host parameter `LFO2 Fade Out` (`0 … 7.5 s`). <a id="lfo/lfo3rate"></a>

---

### LFO/LFO3Rate

> **What:** Modulates the LFO 3 rate.
>
> **Effect:** Same as `LFO/LFO1Rate`, but for the third LFO.
>
> **Use:** Speeding up or slowing LFO 3 independently of LFO 1 and LFO 2 for
> layered modulation.
>
> **Details:** Host parameter `LFO3 Rate`; range matches LFO 1. <a id="lfo/lfo3shape"></a>

---

### LFO/LFO3Shape

> **What:** Modulates LFO 3 shape rounding.
>
> **Effect:** Same shape-rounding behavior as `LFO/LFO1Shape`, applied to LFO 3.
>
> **Use:** Independent waveform character changes for the third LFO.
>
> **Details:** Host parameter `LFO3 Shape Rounding` (`0 … 1`). <a id="lfo/lfo3delay"></a>

---

### LFO/LFO3Delay

> **What:** Sets the delay time before LFO 3 starts for a voice (`0 … 7.5 s`).
>
> **Effect:** After note-on, LFO 3 waits for the delay time before its
> fade-in/output begins. Polyphonic per voice; global in mono-LFO mode.
>
> **Use:** Offsetting the third LFO against the others, delayed tertiary
> movement, and per-note stagger.
>
> **Details:** Matrix destination `LFO/LFO3Delay`; CLAP polyphonic target
> `lfo3Delay`; host parameter `LFO3 Delay` (`0 … 7.5 s`). Per-voice delay is
> applied at note-on; matrix modulation shifts the remaining delay (in mono
> mode the shared global delay). Free mode ignores the delay and its modulation. <a id="lfo/lfo3fade"></a>

---

### LFO/LFO3Fade

> **What:** Sets the fade-in time of LFO 3 (`0 … 7.5 s`).
>
> **Effect:** Controls how gradually LFO 3 reaches full output after its
> delay/departure. Polyphonic per voice; global in mono mode. Modulation
> follows the global LFO in mono mode; Free ignores the fade.
>
> **Use:** Slowly emerging third-layer modulation, e.g. delayed timbre or pan
> movement.
>
> **Details:** Matrix destination `LFO/LFO3Fade`; CLAP polyphonic target
> `lfo3Fade`; host parameter `LFO3 Fade In` (`0 … 7.5 s`). <a id="lfo/lfo3fadeout"></a>

---

### LFO/LFO3FadeOut

> **What:** Sets the fade-out time of LFO 3 (`0 … 7.5 s`).
>
> **Effect:** Controls how quickly LFO 3 fades toward zero when its fade-out
> path is triggered. Polyphonic per voice; global in mono mode. Modulation
> follows the global LFO in mono mode; Free ignores it.
>
> **Use:** Smoothly reducing third-layer modulation over a note/release,
> avoiding abrupt LFO cutoffs.
>
> **Details:** Matrix destination `LFO/LFO3FadeOut`; CLAP polyphonic target
> `lfo3FadeOut`; host parameter `LFO3 Fade Out` (`0 … 7.5 s`).


---

## Sequencer Destinations

---
<a id="seq/notes"></a>
### Seq/Notes

> **What:** Modulates the sequencer's note output offset.
>
> **Effect:** Adds a quantised note offset to the sequencer's effective note
> values. The offset is quantised in semitone-like steps (up to 24 nominal
> semitones at full amount) and is intended to transpose or shift sequenced
> notes.
>
> **Use:** Sequence-like arpeggios, transposition over time, and running the
> sequencer through changes in register from another modulation source.
>
> **Details:** Host parameter `Seq Notes` is bipolar `-1 … +1`. The sequencer
> step values themselves remain unchanged; this destination offsets the note
> selection. <a id="seq/pitch"></a>

---

### Seq/Pitch

> **What:** Modulates the sequencer pitch offset.
>
> **Effect:** Adds a pitch offset in the sequencer's pitch path, producing
> continuous semitone-based pitch movement up to roughly `±24` semitones at full
> amount. Unlike `Seq/Notes`, this is the pitch-oriented offset path used by
> pitch-sensitive sequences.
>
> **Use:** Pitch slides, sequence transposition, vibrato-like movement on
> sequenced notes, and expressive bends.
>
> **Details:** Host parameter `Seq Pitch` is bipolar `-1 … +1`. <a id="seq/range"></a>

---

### Seq/Range

> **What:** Modulates the sequencer range (number of active steps).
>
> **Effect:** Changes the effective sequence length/range used by the step
> counter. The base range is `1 … 5` steps; the modulation value is applied as an
> offset that can shorten or extend the sequence within the valid limits.
>
> **Use:** Poly-rhythmic pattern changes, sequencer run-length modulation from an
> LFO or envelope, and evolving loop lengths.
>
> **Details:** Host parameter `Sequencer Range` spans `1 … 5`. Sequence timing
> and note selection are global to the processor. <a id="seq/time"></a>

---

### Seq/Time

> **What:** Modulates the glide/sequencer timing scale.
>
> **Effect:** Scales the portamento/sequencer time factor. Positive values
> lengthen the effective time, negative values shorten it, and the final scale is
> clamped to `0 … 2` times the base time.
>
> **Use:** Envelope- or LFO-controlled glide speed, faster portamento on short
> notes and slower transitions on long ones, and rhythmic timing variation.
>
> **Details:** Host parameter `Glide Time` spans `0 … 2` seconds. The modulation
> destination acts on the time scale rather than directly replacing the base
> seconds value.

---

## Amp Destinations

---
<a id="amp/volume"></a>
### Amp/Volume

> **What:** Modulates the per-voice amplitude level (always clean).
>
> **Effect:** Changes the gain of the voice's amp path before the master FX
> chain. It is applied as a per-voice gain multiplier before the final output,
> with no saturation, so it can create note-dependent loudness swells, accents
> or attenuation without changing the master volume. For the saturating
> pre-stage gain into the master FX chain use `Amp/Volume Sat`.
>
> **Use:** Velocity-shaped accents, envelope-controlled swells, per-voice
> ducking, and turning individual voices down in layered patches.
>
> **Details:** Host parameter `Voice Amp` has range `0 … 2` with `1.0` neutral.
> In VST3 it is a global automation parameter; in CLAP it is additionally a
> polyphonic per-voice target. The base value is mapped into the matrix
> accumulator so host modulation and matrix modulation combine cleanly. <a id="amp/pan"></a>

---

### Amp/Pan

> **What:** Modulates the per-voice stereo pan position.
>
> **Effect:** Moves the voice left or right in the stereo field. `0` is centre,
> negative values move left and positive values move right; combined with
> `Pan Spread` and unison positioning it offsets the voice's pan.
>
> **Use:** Auto-panning, note-dependent stereo placement, animated width, and
> per-voice panning from random or keytracked sources.
>
> **Details:** Host parameter `Pan` spans `-1 … +1` with `0` centre. In VST3 it
> is global; in CLAP it can be applied per voice for true polyphonic pan
> movement.

---

## Matrix Destinations

---
<a id="matrix/mod1am"></a>
### Matrix/MOD1Am

> **What:** Modulates the amount of modulation slot 1.
>
> **Effect:** Adds an offset to the effective amount of slot 1, allowing one
> modulation slot to control how strongly another slot modulates its destination.
>
> **Use:** Hierarchical modulation (for example an envelope controlling the depth
> of an LFO routing), complex evolving patches, and performance macros built
> from matrix slots.
>
> **Details:** Corresponds to the host parameter `Mod 1 Amount` (`-100 … +100 %`).
> Modulation is clamped to the valid amount range. <a id="matrix/mod2am"></a>

---

### Matrix/MOD2Am

> **What:** Modulates the amount of modulation slot 2.
>
> **Effect:** Changes the effective amount of slot 2.
>
> **Use:** Cross-modulating slot depth, dynamic scaling of a second routing.
>
> **Details:** Host parameter `Mod 2 Amount`. <a id="matrix/mod3am"></a>

---

### Matrix/MOD3Am

> **What:** Modulates the amount of modulation slot 3.
>
> **Effect:** Changes the effective amount of slot 3.
>
> **Use:** Dynamic depth control and complex cross-modulation.
>
> **Details:** Host parameter `Mod 3 Amount`. <a id="matrix/mod4am"></a>

---

### Matrix/MOD4Am

> **What:** Modulates the amount of modulation slot 4.
>
> **Effect:** Changes the effective amount of slot 4.
>
> **Use:** Dynamic depth control and complex cross-modulation.
>
> **Details:** Host parameter `Mod 4 Amount`. <a id="matrix/mod5am"></a>

---

### Matrix/MOD5Am

> **What:** Modulates the amount of modulation slot 5.
>
> **Effect:** Changes the effective amount of slot 5.
>
> **Use:** Dynamic depth control and complex cross-modulation.
>
> **Details:** Host parameter `Mod 5 Amount`. <a id="matrix/mod6am"></a>

---

### Matrix/MOD6Am

> **What:** Modulates the amount of modulation slot 6.
>
> **Effect:** Changes the effective amount of slot 6.
>
> **Use:** Dynamic depth control and complex cross-modulation.
>
> **Details:** Host parameter `Mod 6 Amount`. <a id="matrix/mod7am"></a>

---

### Matrix/MOD7Am

> **What:** Modulates the amount of modulation slot 7.
>
> **Effect:** Changes the effective amount of slot 7.
>
> **Use:** Dynamic depth control and complex cross-modulation.
>
> **Details:** Host parameter `Mod 7 Amount`. <a id="matrix/mod8am"></a>

---

### Matrix/MOD8Am

> **What:** Modulates the amount of modulation slot 8.
>
> **Effect:** Changes the effective amount of slot 8.
>
> **Use:** Dynamic depth control and complex cross-modulation.
>
> **Details:** Host parameter `Mod 8 Amount`. <a id="matrix/mod9am"></a>

---

### Matrix/MOD9Am

> **What:** Modulates the amount of modulation slot 9.
>
> **Effect:** Changes the effective amount of slot 9.
>
> **Use:** Dynamic depth control and complex cross-modulation.
>
> **Details:** Host parameter `Mod 9 Amount`. <a id="matrix/mod10am"></a>

---

### Matrix/MOD10Am

> **What:** Modulates the amount of modulation slot 10.
>
> **Effect:** Changes the effective amount of slot 10.
>
> **Use:** Dynamic depth control and complex cross-modulation.
>
> **Details:** Host parameter `Mod 10 Amount`.

---

## Tape / Master FX Destinations

These destinations affect the master tape stage. They are block-level/global
effects rather than per-voice DSP, so their modulation is aggregated from the
voice processing pass and applied to the master FX chain. <a id="tape/drive"></a>
---

### Tape/Drive

> **What:** Modulates tape drive.
>
> **Effect:** Changes the input drive into the tape saturation stage, increasing
> compression and harmonic coloration as it rises.
>
> **Use:** Envelope- or LFO-driven tape crunch, dynamic saturation that intensifies
> on sustained notes, and fading from clean to driven textures.
>
> **Details:** Host parameter `Tape Drive`. Tape stage must be enabled in Master FX. <a id="tape/sat"></a>

---

### Tape/Sat

> **What:** Modulates tape saturation amount.
>
> **Effect:** Changes the saturation/compression characteristic of the tape
> model.
>
> **Use:** Dynamic harmonic density and animated tape warmth.
>
> **Details:** Host parameter `Tape Saturation`. <a id="tape/bias"></a>

---

### Tape/Bias

> **What:** Modulates tape bias (hysteresis loop width).
>
> **Effect:** Changes the hysteresis loop width of the tape stage: lower values
> give a cleaner, more linear response; higher values widen the loop and add
> more hysteresis coloration/tape loss.
>
> **Use:** Evolving coloration and subtle lo-fi movement.
>
> **Details:** Host parameter `Tape Bias`. <a id="tape/in"></a>

---

### Tape/In

> **What:** Modulates tape input gain.
>
> **Effect:** Drives the tape stage harder or softer before processing.
>
> **Use:** Swells into saturation, dynamics-dependent tape character.
>
> **Details:** Host parameter `Tape Input Gain`. <a id="tape/out"></a>

---

### Tape/Out

> **What:** Modulates tape output gain.
>
> **Effect:** Changes the level after the tape stage.
>
> **Use:** Compensating or animating the output level of driven tape passages.
>
> **Details:** Host parameter `Tape Output Gain` (display `-30 … +30 dB`
> around the `+15 dB` null). <a id="tape/wow depth"></a>

---

### Tape/Wow Depth

> **What:** Modulates the depth of the tape wow pitch modulation.
>
> **Effect:** Changes how strongly the slow wow LFO bends pitch.
>
> **Use:** Increasing pitch instability over time, dynamic tape flutter, and
> expression-like wobble.
>
> **Details:** Host parameter `Wow Depth`. <a id="tape/wow rate"></a>

---

### Tape/Wow Rate

> **What:** Modulates the wow rate.
>
> **Effect:** Speeds up or slows down the tape wow LFO.
>
> **Use:** Evolving wow speed and performance-controlled tape drift.
>
> **Details:** Host parameter `Wow Rate`. <a id="tape/wow var"></a>

---

### Tape/Wow Var

> **What:** Modulates wow variance/randomness.
>
> **Effect:** Changes the amount of irregular variation in the wow movement.
>
> **Use:** Unstable tape-like pitch drift and organic movement.
>
> **Details:** Host parameter `Wow Variance`. <a id="tape/wow drift"></a>

---

### Tape/Wow Drift

> **What:** Modulates wow drift.
>
> **Effect:** Changes the slow drift component of the tape pitch movement.
>
> **Use:** Slow, evolving detuning and tape-start/stop-like character.
>
> **Details:** Host parameter `Wow Drift`. <a id="tape/flut depth"></a>

---

### Tape/Flut Depth

> **What:** Modulates tape flutter depth.
>
> **Effect:** Changes the intensity of the fast flutter pitch modulation.
>
> **Use:** Adding or removing fast shimmer/vibrato-like tape instability.
>
> **Details:** Host parameter `Flutter Depth`. <a id="tape/flut rate"></a>

---

### Tape/Flut Rate

> **What:** Modulates tape flutter rate.
>
> **Effect:** Changes the speed of the fast flutter LFO.
>
> **Use:** Evolving flutter character and rhythmic tape modulation.
>
> **Details:** Host parameter `Flutter Rate`.

---

## Envelope ADSR and Trigger Destinations

Each of the three envelopes (Amp, Filter, Aux) exposes its attack, decay,
sustain, release and trigger as separate matrix destinations. Attack, decay and
release are time-modulated destinations; sustain is a level offset; trigger is
a rising-edge gate. <a id="env/amp atk"></a>
---

### Env/Amp Atk

> **What:** Modulates the Amp envelope attack time.
>
> **Effect:** Changes how quickly the Amp envelope rises. Positive contributions
> typically lengthen the effective attack in the envelope's normalized time
> range; negative contributions shorten it.
>
> **Use:** Slower or faster note onsets depending on velocity, modulation
> sources or performance; percussive vs pad-like attacks per note.
>
> **Details:** Host parameter `Amp Attack` uses a logarithmic time range
> (`~3.9 ms … 32 s`). Width family: Amp envelope. <a id="env/amp dec"></a>

---

### Env/Amp Dec

> **What:** Modulates the Amp envelope decay time.
>
> **Effect:** Changes how quickly the Amp envelope falls from its peak to the
> sustain level.
>
> **Use:** Dynamic pluck length, evolving amplitude gestures and per-note decay
> variation.
>
> **Details:** Host parameter `Amp Decay`, same logarithmic time range. <a id="env/amp sus"></a>

---

### Env/Amp Sus

> **What:** Modulates the Amp envelope sustain level.
>
> **Effect:** Raises or lowers the held level of the Amp envelope.
>
> **Use:** Expression via sustain amount, letting modulators change the held
> loudness of a note.
>
> **Details:** Host parameter `Amp Sustain` (`0 … 100 %` normalized to `0 … 1`). <a id="env/amp rel"></a>

---

### Env/Amp Rel

> **What:** Modulates the Amp envelope release time.
>
> **Effect:** Changes how long the Amp envelope takes to fade after note-off.
>
> **Use:** Longer or shorter release tails depending on modulation; per-note
> ambience control.
>
> **Details:** Host parameter `Amp Release`, logarithmic time range. <a id="env/amp trig"></a>

---

### Env/Amp Trig

> **What:** Gate/trigger input for the Amp envelope.
>
> **Effect:** When the accumulated value crosses the `0.5` threshold on a rising
> edge, the Amp envelope retriggers (guarded by a short lockout and note-held
> logic so it does not restart on an already released note).
>
> **Use:** Rhythmic amplitude retriggers from LFOs/sequencers, gated envelope
> patterns and creative modulation-driven transients.
>
> **Details:** Host parameter `Amp Env Trig` (`0 … 1`). Edge-triggered. <a id="env/filter atk"></a>

---

### Env/Filter Atk

> **What:** Modulates the Filter envelope attack time.
>
> **Effect:** Changes how quickly the Filter envelope opens over time; pair with
> `Filter/Cutoff` or other destinations for classic filter movement.
>
> **Use:** Slower or faster filter swells, dynamic modulation shapes.
>
> **Details:** Host parameter `Filter Attack`, logarithmic time range. <a id="env/filter dec"></a>

---

### Env/Filter Dec

> **What:** Modulates the Filter envelope decay time.
>
> **Effect:** Changes how quickly the Filter envelope falls toward sustain.
>
> **Use:** Pluck filter decays and evolving filter gestures.
>
> **Details:** Host parameter `Filter Decay`, logarithmic time range. <a id="env/filter sus"></a>

---

### Env/Filter Sus

> **What:** Modulates the Filter envelope sustain level.
>
> **Effect:** Raises or lowers the held filter-envelope level.
>
> **Use:** Dynamic held brightness affecting whatever destinations use the
> Filter envelope source.
>
> **Details:** Host parameter `Filter Sustain` (`0 … 100 %` normalized). <a id="env/filter rel"></a>

---

### Env/Filter Rel

> **What:** Modulates the Filter envelope release time.
>
> **Effect:** Changes the filter-envelope fade time after note-off.
>
> **Use:** Long filter tails, dynamic release movement.
>
> **Details:** Host parameter `Filter Release`, logarithmic time range. <a id="env/filter trig"></a>

---

### Env/Filter Trig

> **What:** Gate/trigger input for the Filter envelope.
>
> **Effect:** Rising-edge retrigger of the Filter envelope when the accumulated
> value crosses `0.5`.
>
> **Use:** Rhythmic filter retriggers and modulation-driven filter movement.
>
> **Details:** Host parameter `Filter Env Trig` (`0 … 1`). Edge-triggered. <a id="env/aux atk"></a>

---

### Env/Aux Atk

> **What:** Modulates the Aux envelope attack time.
>
> **Effect:** Changes how quickly the Aux envelope rises.
>
> **Use:** Slower/faster movement for whatever the Aux envelope modulates.
>
> **Details:** Host parameter `Aux Attack`, logarithmic time range. <a id="env/aux dec"></a>

---

### Env/Aux Dec

> **What:** Modulates the Aux envelope decay time.
>
> **Effect:** Changes how quickly the Aux envelope falls toward sustain.
>
> **Use:** Dynamic decay shapes for auxiliary modulation.
>
> **Details:** Host parameter `Aux Decay`, logarithmic time range. <a id="env/aux sus"></a>

---

### Env/Aux Sus

> **What:** Modulates the Aux envelope sustain level.
>
> **Effect:** Raises or lowers the held Aux-envelope level.
>
> **Use:** Dynamic modulation amount while held notes sustain.
>
> **Details:** Host parameter `Aux Sustain` (`0 … 100 %` normalized). <a id="env/aux rel"></a>

---

### Env/Aux Rel

> **What:** Modulates the Aux envelope release time.
>
> **Effect:** Changes the Aux-envelope release after note-off.
>
> **Use:** Long release movement on auxiliary modulation targets.
>
> **Details:** Host parameter `Aux Release`, logarithmic time range. <a id="env/aux trig"></a>

---

### Env/Aux Trig

> **What:** Gate/trigger input for the Aux envelope.
>
> **Effect:** Rising-edge retrigger of the Aux envelope when the accumulated
> value crosses `0.5`.
>
> **Use:** Rhythmic retriggers of auxiliary modulation.
>
> **Details:** Host parameter `Aux Env Trig` (`0 … 1`). Edge-triggered. <a id="none"></a>

---

### None

> **What:** Disables the matrix slot destination.
>
> **Effect:** No destination is modulated. The slot's source and amount are
> ignored.
>
> **Use:** Leaving unused matrix slots inactive or clearing a slot without
> changing its source/amount settings.
>
> **Details:** Choice index `0`; always the first entry.

---

## Multi Edit Targets (IDs 85-129)

These destinations mirror the controls available in Multi Edit. Choice
indices are frozen in the section-grouped base order; presets also store a
`stableId` attribute so the loader can resolve them independently of future
index additions.

**Osc / Voices**

| Destination | ID | What it changes |
|---|---:|---|
| `Osc/Trim` | 85 | Oscillator level before the filter (dB) |
| `Voices/Count` | 86 | Polyphony limit (`voiceCount`) |
| `Voices/Unison` | 87 | Unison voices per note |
| `Voices/Glide Mode` | 88 | 3-state `Off / Portamento / Always` |
| `Voices/Latch` | 89 | Hold/latch switch (Bool gate) |
| `Voices/Kill` | 90 | Release all latched notes (rising-edge action) |
| `Voices/Voice Phase` | 119 | Oscillator phase `Free / Retrig` |
| `Voices/Steal Mode` | 120 | Stolen voice behaviour `Current / Retrig` |

**Filter Mods / Amp**

| Destination | ID | What it changes |
|---|---:|---|
| `Filter Mods/Mode` | 91 | `Poly / Paraphonic` filter mode |
| `Filter Mods/EG Amount` | 92 | Filter-envelope amount |
| `Filter Mods/LFO1 Amount` | 93 | LFO 1 to cutoff amount |
| `Filter Mods/Velocity Amount` | 94 | Velocity to cutoff amount |
| `Filter Mods/Keytrack` | 95 | Keyboard tracking amount |
| `Amp/Vel > Amp` | 96 | Velocity to amplitude amount |
| `Amp/LFO1 > Amp` | 97 | LFO 1 to amplitude amount |
| `Amp/Volume Sat` | 98 | Gain into the master FX chain (saturation follows Amp Sat) |
| `Amp/Sat` | 130 | Soft saturation on the Amp Volume knob (Bool gate, default on) |

**LFO / Seq**

| Destination | ID | What it changes |
|---|---:|---|
| `LFO/LFO1 Sync` | 99 | LFO 1 tempo sync |
| `LFO/LFO1 Free` | 100 | LFO 1 free-running switch |
| `LFO/LFO2 Sync` | 101 | LFO 2 tempo sync |
| `LFO/LFO2 Free` | 102 | LFO 2 free-running switch |
| `LFO/LFO3 Sync` | 103 | LFO 3 tempo sync |
| `LFO/LFO3 Free` | 104 | LFO 3 free-running switch |
| `LFO/LFO1 Mode` | 121 | LFO 1 `Poly / Mono` |
| `LFO/LFO2 Mode` | 122 | LFO 2 `Poly / Mono` |
| `LFO/LFO3 Mode` | 123 | LFO 3 `Poly / Mono` |
| `Seq/Sync` | 105 | Sequencer transport sync |
| `Seq/Note Mode` | 106 | Sequencer notes mode switch |

**ER / Comp / Tape / Master**

| Destination | ID | What it changes |
|---|---:|---|
| `ER/Pre Delay` | 107 | Early-reflections pre-delay |
| `ER/Low Cut` | 108 | Early-reflections low cut |
| `ER/Mix` | 109 | Early-reflections mix |
| `ER/Enable` | 124 | Early-reflections stage switch |
| `Comp/Threshold` | 110 | Compressor threshold |
| `Comp/Ratio` | 111 | Compressor ratio |
| `Comp/Attack` | 112 | Compressor attack |
| `Comp/Release` | 113 | Compressor release |
| `Comp/Makeup` | 114 | Compressor makeup gain |
| `Comp/Auto Gain` | 115 | Start compressor auto-gain measurement |
| `Comp/Enable` | 125 | Compressor stage switch |
| `Tape/Auto Gain` | 116 | Start tape auto-gain measurement |
| `Tape/Speed` | 117 | IPS speed `Off / 30 IPS / 15 IPS` |
| `Tape/Wow Sync` | 127 | Wow tempo sync |
| `Tape/Flutter Sync` | 128 | Flutter tempo sync |
| `Tape/Enable` | 126 | Tape stage switch |
| `Master/Output` | 118 | Final output level (dB) |
| `Master/Enable` | 129 | Whole master FX chain switch |

**Multi**

| Destination | ID | What it changes |
|---|---:|---|
| `Multi` | 84 | Fans the slot source out to up to 16 controls chosen in Multi Edit |

`Multi` stores its targets in the plugin state (`MODMULTI`). See
`docs/Multi-Edit.md` for the Edit/Show behaviour, gestures, thresholds and
MCP tools.
