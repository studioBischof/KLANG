# Compressor Lab Tutorial

You have loaded the **Compressor Lab** preset and this window is your guide.
Everything is set up: the sound source is running, the **Early Reflections
(ER)** stage and the compressor are active, and the compressor knobs start in
a neutral position. Work through the steps in order and listen after each
move.

This preset starts as a **mono** sound: a single sawtooth oscillator sits in
the centre. The **Early Reflections** stage turns it into stereo: it adds
short reflections that arrive differently on the left and right. That gives
us a **Mid** (centre) and a clearly audible **Side** (stereo difference)
component to work with - the stereo width comes from the FX chain itself,
not from a detuned stereo oscillator.

The chain is **Mono oscillator -> Early Reflections (wide stereo) -> M/S
Compressor -> Tape -> Master**. That is the idea behind this FX chain: create
a stereo image from a mono source with the early reflections, then use the
compressor's mid/side section to keep the centre under control and push the
stereo width further.

The tutorial has two halves. First you set up the **MID** half of the
compressor - the centre of the sound. Then you use the **SIDE** half to shape
and widen the stereo image, which is the main point of this exercise.

Two gestures make the precise settings easier: hold **Shift** while dragging a
knob or slider for fine adjustment. The same works with the **right mouse
button**: press and hold it (or drag with it) to see the current value and
fine-tune the control as well.

## Before the first step

1. Start playback in your DAW (press **Play** on the transport). The
   preset's internal sequencer plays a repeated phrase of four equal short
   notes, each with a loud attack and a quieter sustain. You do not need to
   press a key.
2. Click **FX:** in the title bar to open the **MASTER FX CHAIN** overlay.
   **ER** (Studio A, Mix `50 %`) and **COMP** are active; **Tape** is off.
   ER is what creates the stereo side signal from the mono oscillator, so
   leave it on for the whole tutorial.
3. Keep the listening level comfortable and watch the level meter at the top
   right. Clicking the word **COMP** switches the compressor on and off at any
   time - that is your A/B reference.
4. The **SIDE** controls are still neutral: **Side Ratio** is `1`, which
   switches side compression off, and **Side Makeup** is `0 dB`. Leave them
   alone for now - they play no role in the MID steps.

## First half - the MID controls

### Step 1 - Listen first: what is threshold?

Leave every knob where it is and listen to the phrase. Click **COMP** off and
on while it plays.

You hear no real difference. There is already a **Mid Ratio** of `4.0` set,
but nothing happens - and that is the first principle:

> **Threshold** is the level at which the compressor starts working. Below
> the threshold the signal passes untouched; only what goes above it is
> compressed. The ratio only matters once the signal crosses the threshold.

The threshold currently sits at `0 dB`, above the peaks of the phrase. Nothing
crosses it, so the compressor has nothing to do.

### Step 2 - Make it work: turn the threshold down

Slowly drag **Mid Thresh** down while the phrase is playing:

`0 dB → -6 dB → -12 dB → -18 dB → -24 dB`

What you are hearing as you go:

- First the **attacks** - the loud beginning of each note - become softer.
- Then the difference between the loud attack and the quiet sustain shrinks.
- The whole centre gets quieter. That is expected: compression removes level,
  and you will bring it back in Step 6 with **Mid Makeup**.

Leave **Mid Thresh** at `-20 dB` for the next steps.

### Step 3 - How hard does it compress? Ratio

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

The diagram below shows what you just heard: below the threshold the signal
stays on the straight 1:1 line; above it the curve bends down according to
the ratio.

![Compressor transfer curve: 1:1 below the threshold, folded by the ratio above the threshold](compressor-transfer.svg)

### Step 4 - How fast does it react? Attack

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

### Step 5 - How fast does it let go? Release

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

### Step 6 - Bring the level back: Makeup

By now the centre is quieter than at the beginning. Slowly turn **Mid
Makeup** up:

`0 dB → +3 dB → +4.5 dB → +6 dB`

At about **`+4.5 dB`** the phrase is roughly as loud as the untouched version
again. But the character is different: the peaks no longer jump as high,
while the sustain is fuller - the dynamics are compressed, not just turned
down.

> **Makeup** is a plain output gain after compression. It restores the level
> that threshold and ratio took away, but it does not change how strongly
> the compressor is working.

Your MID starting point is now:

`Mid Thresh -20 dB · Mid Ratio 4.0 · Mid Attack 10 ms · Mid Release 250 ms · Mid Makeup +4.5 dB`

## Second half - the SIDE controls and stereo width

Now that the centre sits right, we can use the mid/side design of the
compressor to shape the stereo image through the FX chain.

> KLANG's compressor does not compress left and right separately. It splits
> the stereo signal into **Mid** (`L + R`, the centre that both speakers
> share) and **Side** (`L - R`, the difference between left and right), and
> processes each half with its own controls. At the output the two halves are
> merged back into left and right:
>
> - **More Side relative to Mid** = wider, more open stereo image.
> - **Less Side relative to Mid** = narrower, more centred image.
>
> The **MID** controls shape the centre; the **SIDE** controls shape the
> stereo difference only. The side half only works if there is already some
> stereo information to work on. In this preset that stereo information comes
> from the **Early Reflections** stage: the direct mono signal stays in the
> centre (Mid), while the reflections differ left/right and form the Side
> component. A dry mono signal alone has no side component at all
> (`L - R = 0`) - switch ER off in the FX overlay to hear the width collapse.

With **Side Ratio** at `1` the side compressor does nothing: threshold,
attack and release have no effect, and with **Side Makeup** at `0 dB` the
side signal passes through unchanged. That is the neutral state - and the
right starting point for the following steps.

### Step 7 - Hear the Side channel: Side Makeup

While the phrase plays, slowly turn **Side Makeup** up:

`0 dB → +3 dB → +6 dB → +12 dB`

Listen to the stereo width, not the loudness of the centre:

- **`0 dB`:** the natural, neutral width of the preset.
- **`+3 dB`:** slightly more air around the sound.
- **`+6 dB`:** clearly wider and more open - the early-reflection stereo
  spread opens up further to the left and right.
- **`+12 dB`:** extremely wide, almost hollow or phasey at the sides. Useful
  as an effect, too much for a natural sound.

> **Side Makeup** is a gain on the side channel only. Raising it increases
> the left/right difference (`L - R`), so the same sound fills more of the
> stereo field without touching the centre. Lowering it below `0 dB`
> (for example `-6 dB` or `-12 dB`) does the opposite: the sides shrink and
> the stereo image moves towards the centre.

Set **Side Makeup** back to `0 dB` for the next step.

### Step 8 - Shape the side: Side Threshold and Side Ratio

Turn **Side Ratio** from `1` to `4`. Nothing changes yet until the side
signal crosses **Side Thresh**. The side signal peaks around `-13 dB` in this
preset, so with **Side Thresh** at `0 dB` the side compressor still has
nothing to do.

Slowly drag **Side Thresh** down while listening to the width:

`0 dB → -8 dB → -14 dB → -20 dB → -24 dB`

What you are hearing:

- `0` to `-8 dB`: still untouched, the width stays huge and wide.
- `-14 dB`: the loudest side peaks start being turned down; the stereo image
  narrows slightly and the outer edges feel more controlled.
- `-20 dB`: the side is compressed clearly; the left/right difference shrinks
  and the sound becomes noticeably more centred.
- `-24 dB`: strongly controlled width - the sides are still present but sit
  clearly inside the centre.

> The **SIDE** half works just like the MID half - threshold, ratio, attack
> and release shape the dynamics of the **side** signal instead of the
> centre. Compressing the side lets go of the widest peaks, which makes the
> image narrower and more focused; it is not the same thing as turning the
> whole sound down.

Set **Side Ratio** to `4`, **Side Thresh** to `-24 dB`, **Side Attack** to
`10 ms` and **Side Release** to `250 ms`.

### Step 9 - Compress and boost: widening the stereo image

Right now the side is controlled, but also a bit quieter. Now bring **Side
Makeup** up slowly:

`0 dB → +3 dB → +6 dB`

At about **`+6 dB`** two things are happening at once:

- The side compressor tames the loudest side peaks, so the width stays tidy
  and does not jump around.
- **Side Makeup** raises the side signal above its original level, so the
  stereo image ends up **wider than the untouched preset** - more air at the
  sides, while the centre keeps the level you set with **Mid Makeup**.

Click **COMP** off and on while listening:

- **COMP off:** neutral stereo width, uncompressed dynamics.
- **COMP on:** controlled centre and a wider, more open stereo image.

This is the widening trick for the FX chain: set the **MID** half for the
centre's tone and dynamics, compress the **SIDE** half just enough to keep
its peaks under control, then use **Side Makeup** to decide how wide the final
signal is. Because side and mid are processed independently, you can make
the centre sit solidly while the sides open up - or do the reverse and pull
the sides in for a tighter, more focused sound.

Your balanced state for this tutorial:

`Mid Thresh -20 dB · Mid Ratio 4.0 · Mid Attack 10 ms · Mid Release 250 ms · Mid Makeup +4.5 dB`
`Side Thresh -24 dB · Side Ratio 4.0 · Side Attack 10 ms · Side Release 250 ms · Side Makeup +6 dB`

### Step 10 - Optional: hear the extremes

Exaggerate the side settings so you can hear both ends of the width range:

- **Very wide:** **Side Ratio** `1`, **Side Makeup** `+12 dB`. The side is
  boosted hard without compression - huge, phasey width.
- **Narrow / focused:** **Side Ratio** `10`, **Side Thresh** `-30 dB`,
  **Side Makeup** `-12 dB`. The side is compressed and pulled far down; the
  centre dominates and the image collapses towards mono.

Reload the preset `Tutorial/Compressor Lab` to reset everything and start
again.

## If something is not working

- **No sound:** the internal sequencer follows the host transport. Press
  **Play** on the transport.
- **Side controls do not change the width:** check that **ER** is on (it
  supplies the side signal from the mono source) and that **Side Makeup** is
  not at `0 dB`; for **Side Thresh**, **Side Attack** and **Side Release**
  to have an effect **Side Ratio** must be above `1`.
- **Values are mixed up:** reload `Tutorial/Compressor Lab` from the
  **Tutorial** folder.
- **Tutorial window hidden:** reopen the preset, or switch to another preset
  and back to `Tutorial/Compressor Lab`.
- **Too quiet or too loud:** the threshold exercises remove level on purpose;
  use **Mid Makeup** (for the centre) or **Side Makeup** (for the width) to
  compensate, not the master volume.

## Quick reference

| Control | What it does |
|---|---|
| **Mid Thresh** (`Threshold`) | Level at which centre compression starts. |
| **Mid Ratio** (`Ratio`) | How strongly centre signals above the threshold are compressed. |
| **Mid Attack** (`Attack`) | How fast the centre compressor clamps down. |
| **Mid Release** (`Release`) | How fast the centre compressor lets go again. |
| **Mid Makeup** (`Makeup`) | Output gain after centre compression; restores centre loudness. |
| **Side Ratio** (`Ratio`) | How strongly the stereo-difference signal is compressed; `1` = side neutral. |
| **Side Thresh** (`Threshold`) | Level at which side compression starts. |
| **Side Attack** (`Attack`) | How fast the side compressor clamps down. |
| **Side Release** (`Release`) | How fast the side compressor lets go again. |
| **Side Makeup** (`Makeup`) | Gain on the side channel only; higher = wider stereo image, lower = narrower. |
