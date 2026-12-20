# Compressor Tutorial

This tutorial walks through the **stereo compressor** in KLANG's Master FX
Chain. Load the preset **Tutorial/1 MasterFX Lab Mono**, open the **MASTER FX
CHAIN** overlay and switch **ER** on, **COMP** on and **TAPE** off.

The chain is:

**Mono oscillator -> Early Reflections (stereo) -> Compressor (stereo) ->
Tape -> Master**

The Early Reflections turn the dry mono oscillator into a stereo signal, so
the compressor has both a centre and a stereo image to work on. The compressor
itself is a normal **stereo-linked** compressor: one detector reads
`max(|L|, |R|)` and one shared gain moves both channels. The stereo width
stays constant while the overall level moves.

Two gestures make precise settings easier: hold **Shift** while dragging a
knob for fine adjustment, or hold/drag with the **right mouse button** to see
the value and fine-tune.

> **Auto Gain:** the **Auto Gain** button in the compressor section is a
> runtime helper. While it is active, changing Threshold, Ratio, Attack or
> Release measures the required Makeup value once and writes it into the
> Makeup knob; the value then stays fixed until you change the controls again.
> Input level changes alone do not alter it. The Makeup knob is greyed out
> while Auto Gain is active - switch Auto Gain off to edit Makeup manually.

## Step 1 - Listen first: threshold

Start with **Ratio** `4.0`, **Threshold** `0 dB`, **Attack** `10 ms`,
**Release** `250 ms` and **Makeup** `0 dB`. Click **COMP** off and on while
the phrase plays.

You hear no real difference: nothing crosses the threshold, so the ratio has
nothing to do yet.

> **Threshold** is the level at which compression starts. Below it the signal
> passes untouched; only peaks above it are turned down.

Slowly drag **Threshold** down towards `-24 dB` and listen for the sound
getting denser and the loud attacks being held back. Leave it at `-20 dB`.

## Step 2 - Ratio: how strongly peaks are compressed

With Threshold at `-20 dB`, turn **Ratio** from `1` towards `10`.

- `1` = no compression.
- `2-3` = gentle glue.
- `4-6` = clear punch/density control.
- `8-10` = heavy limiting/squash.

Set **Ratio** to `4.0`.

## Step 3 - Attack: letting the transient through

Set **Threshold** `-20 dB`, **Ratio** `4.0`, **Release** `250 ms`. Slowly
turn **Attack** from `1 ms` to `100 ms` while the phrase plays.

- Very fast (`1-5 ms`) makes the beginning soft and round.
- Medium (`10-30 ms`) lets the first edge through and shapes the body -
  this is the punch range.
- Slow (`50-100 ms`) lets almost the whole transient pass before clamping.

Set **Attack** to `10 ms`.

## Step 4 - Release: how fast it lets go

Slowly turn **Release** from `10 ms` to `1000 ms`.

- Short (`50-150 ms`) keeps the sound lively and open.
- Medium (`150-400 ms`) is a natural bus-compressor release.
- Long (`600-1000 ms`) holds the gain reduction down and can create pumping
  or breathing, especially with the Early Reflections tail.

Set **Release** to `250 ms`.

## Step 5 - Makeup and Auto Gain

Compression lowers the level. Turn **Makeup** up until the compressed sound
matches the uncompressed level again, or press **Auto Gain** while the phrase
plays: it measures the required Makeup once and writes it into the knob.

Compare **COMP** off and on at the same loudness. You should hear the same
overall level, but a denser, more controlled and punchier sound with COMP on.
Switch **Auto Gain** off again to adjust Makeup by hand if needed.

## Final settings

`Threshold -20 dB · Ratio 4.0 · Attack 10 ms · Release 250 ms ·
Makeup +4.5 dB` (or press **Auto Gain** to set Makeup automatically).

## Quick reference

| Control | What it does |
|---|---|
| **Threshold** | Level at which compression starts. |
| **Ratio** | How strongly signals above the threshold are compressed; `1` = off. |
| **Attack** | How fast the compressor clamps down. |
| **Release** | How fast it lets go again. |
| **Makeup** | Output gain after compression; restores loudness. |
| **Auto Gain** | Runtime helper: writes the required Makeup once for the current settings; holds until controls change. |

## Things to watch

- If **COMP** seems to do nothing, the signal is not crossing **Threshold** or
  **Ratio** is still `1`.
- If the sound pumps or the room tail is pulled down after each hit, shorten
  **Release**.
- **Auto Gain** is a dialling aid, not a stored preset parameter; the resulting
  Makeup value is stored in the preset.
