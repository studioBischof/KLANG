# Compressor Lab Tutorial

You have loaded the **Compressor Lab** preset and this window is your guide.
Everything is set up: the sound source is running, only the compressor is
active, and the knobs start in a neutral position. All you have to do now is
work through the steps below, one at a time, and listen.

The floating window can be dragged by its title bar, resized from any edge or
corner, minimized with a double-click on the title bar, and closed with **X**.
Click an image in this tutorial to enlarge it; click again or press Esc to
close the enlarged view. Reopening the preset brings the window back to the
right edge, expanded and scrolled to the top.

## Before the first step

1. Start playback in your DAW (press **Play** on the transport). The
   preset's internal sequencer plays a repeated phrase of four equal short
   notes, each with a loud attack and a quieter sustain. You do not need to
   press a key. (In the standalone version the phrase starts as soon as the
   preset is loaded.)
2. Click **FX:** in the title bar to open the **MASTER FX CHAIN** overlay.
   Only **COMP** is active; ER and Tape are off.
3. This preset is mono/centred. The compressor therefore processes only its
   **MID** half for now; the **SIDE** controls stay inactive. We come back to
   why at the end.
4. Keep the listening level comfortable and watch the level meter at the top
   right. Clicking the word **COMP** switches the compressor on and off at any
   time - that is your A/B reference.

## Step 1 - Listen first: what is threshold?

Leave every knob where it is and listen to the phrase. Click **COMP** off and
on while it plays.

You hear no real difference. There is already a **Mid Ratio** of `4.0` set,
but nothing happens - and that is the first principle:

> **Threshold** is the level at which the compressor starts working. Below
> the threshold the signal passes untouched; only what goes above it is
> compressed. The ratio only matters once the signal crosses the threshold.

The threshold currently sits at `0 dB`, above the peaks of the phrase. Nothing
crosses it, so the compressor has nothing to do.

## Step 2 - Make it work: turn the threshold down

Slowly drag **Mid Thresh** down while the phrase is playing:

`0 dB → -6 dB → -12 dB → -18 dB → -24 dB`

What you are hearing as you go:

- First the **attacks** - the loud beginning of each note - become softer.
- Then the difference between the loud attack and the quiet sustain shrinks.
- The whole phrase gets quieter. That is expected: compression removes level,
  and you will bring it back in Step 6 with makeup.

Leave **Mid Thresh** at `-20 dB` for the next steps.

## Step 3 - How hard does it compress? Ratio

For a more obvious comparison, set **Mid Thresh** to `-24 dB` for this step.
Now turn **Mid Ratio** through:

`1 → 2 → 4 → 8 → 10`

What you are hearing and what it means:

- `1` turns the compression off completely (ratio 1:1: input change equals
  output change).
- `2` compresses gently; the phrase still feels lively.
- `4` compresses clearly; the attacks flatten noticeably.
- `8-10` compresses very hard, almost like a limiter; the dynamics sound flat.

> **Ratio** describes how strongly signals above the threshold are turned
> down. The higher the ratio, the less a loud peak can rise above the
> compressed level.

The jump from `4` to `10` sounds smaller than the jump from `1` to `2`. That
is normal for this feedback compressor, not a problem with your ears.

When done, set **Mid Thresh** back to `-20 dB` and **Mid Ratio** to `4`.

![Compressor transfer curve: 1:1 below the threshold, folded by the ratio above the threshold](compressor-transfer.png)

The diagram shows what you just heard: below the threshold the signal stays
on the straight 1:1 line; above it the curve bends down according to the
ratio.

## Step 4 - How fast does it react? Attack

Slowly turn **Mid Attack** through:

`1 ms → 10 ms → 30 ms → 100 ms`

Listen to the very first moment of each note:

- **1 ms (very fast):** the compressor clamps down immediately. The attack
  click and the initial peak disappear; the note starts softer and rounder.
- **10-30 ms:** the first edge of the note still gets through, then the body
  is compressed. This gives the note punch.
- **100 ms (slow):** the first attack passes almost untouched and the
  compressor arrives later; the note sounds louder at the front and blooms
  afterwards.

> **Attack** is how quickly the compressor reacts when the level rises above
> the threshold. Fast attack removes transients; slow attack lets them
> through.

For the next step, set **Mid Attack** to `10 ms` (try `30 ms` later if you
want more punch).

## Step 5 - How fast does it let go? Release

Slowly turn **Mid Release** through:

`30 ms → 100 ms → 250 ms → 600 ms → 1000 ms`

Listen to the quiet tail between the attacks:

- **30-100 ms (short):** the compressor releases quickly. The tail stays open
  and lively.
- **250 ms:** a balanced middle setting.
- **600-1000 ms (long):** the compressor stays closed for a long time. The
  quiet part after each attack is pulled down further, so the phrase pumps,
  breathes and feels denser and smaller. At 1000 ms the "sucking" between
  notes is obvious.

> **Release** is how quickly the compressor lets go and lets the level rise
> again after the signal drops below the threshold. Short release keeps the
> sound open; long release creates pumping and pulls tails down.

Set **Mid Release** to `250 ms` for the next step.

## Step 6 - Bring the level back: Makeup

By now the phrase is quieter than at the beginning. Slowly turn **Mid
Makeup** up:

`0 dB → +3 dB → +4.5 dB → +6 dB`

At about **`+4.5 dB`** the phrase is roughly as loud as the untouched version
again. But the character is different: the peaks no longer jump as high,
while the sustain is fuller - the dynamics are compressed, not just turned
down.

> **Makeup** is a plain output gain after compression. It restores the level
> that threshold and ratio took away, but it does not change how strongly
> the compressor is working.

Now click **COMP** off and on again:

- **COMP off:** sharp, loud attacks and a quiet tail.
- **COMP on:** softer attacks and a denser, more even phrase at the same
  perceived loudness.

Your balanced starting point is:

`Mid Thresh -20 dB · Mid Ratio 4.0 · Mid Attack 10 ms · Mid Release 250 ms · Mid Makeup +4.5 dB`

## Step 7 - Optional: hear the extreme

Exaggerate the settings so you can hear the limits:

- **Mid Thresh** `-30 dB`
- **Mid Ratio** `10`
- **Mid Attack** `1 ms`
- **Mid Release** `1000 ms`
- **Mid Makeup** `+12 dB`

The phrase is flattened and pumps heavily. Reload the preset
`Tutorial/Compressor Lab` to reset everything and start again.

## Why did the SIDE controls do nothing?

While doing the steps you may have noticed that all controls on the right half
of the COMP section - **Side Threshold**, **Side Ratio**, **Side Attack**,
**Side Release**, **Side Makeup** - had no audible effect here.

> KLANG's compressor works in **mid/side**: the **MID** side is the centre of
> the stereo signal (`L + R`), and the **SIDE** side is the difference between
> left and right (`L - R`). This preset is mono, so `L - R = 0`: the side
> signal is silent. In a stereo preset with width, unison spread or a stereo
> room, the SIDE controls shape the stereo width and ambience in exactly the
> same way the MID controls shape the centre.

## If something is not working

- **No sound:** the internal sequencer follows the host transport. Press
  **Play** on the transport; in the standalone version it runs directly.
- **Values are mixed up:** reload `Tutorial/Compressor Lab` from the
  **Tutorial** folder.
- **Tutorial window hidden:** reopen the preset, or switch to another preset
  and back to `Tutorial/Compressor Lab`.
- **Too quiet or too loud:** the threshold exercise removes level on purpose;
  use **Mid Makeup** to compensate, not the master volume.

## Quick reference

| Control | What it does |
|---|---|
| **Mid Thresh** (`Threshold`) | Level at which compression starts. |
| **Mid Ratio** (`Ratio`) | How strongly signals above the threshold are compressed. |
| **Mid Attack** (`Attack`) | How fast the compressor clamps down. |
| **Mid Release** (`Release`) | How fast it lets go again. |
| **Mid Makeup** (`Makeup`) | Output gain after compression; restores loudness. |
| **Side ...** | Same controls for stereo width/ambience; silent on mono signals. |
