# Master FX Chain - Mono Master

You have loaded the **1 MasterFX Lab Mono** preset. This first tutorial (**Part 1
- Mono Master**) is an overview of KLANG's **Master FX Chain**. The preset
starts with all three effects switched off, so you begin with a dry **mono**
sound and bring the chain in one stage at a time:

**Mono oscillator -> Early Reflections (stereo) -> M/S Compressor (punch) ->
Tape (saturation) -> Master Volume**

The goal is to hear what each stage contributes - not to learn every knob
yet. The controls of the individual stages are covered in the following
tutorials.

The source is a short, plucky mono sawtooth note. The amp sustain is removed
on purpose: a crisp impulse makes the early reflections and the compressor's
effect on the attack much easier to hear.

## Before you start

1. Start playback in your DAW (**Play** on the transport). The preset's
   internal sequencer plays the short notes; you do not need to press a key.
2. Click **FX:** in the title bar to open the **MASTER FX CHAIN** overlay.
   In the overlay, **ER**, **COMP** and **TAPE** can each be clicked on or
   off, and **FX:** itself switches the whole chain. Leave the master switch
   on.
3. When the preset loads, **ER**, **COMP** and **TAPE** are all off. If any of
   them is on, click it once to switch it off before starting.
4. Keep the listening level comfortable. A/B comparisons are easiest by
   clicking just the one stage you are listening to on and off while the
   phrase plays.

## Step 1 - Dry mono

With ER, COMP and TAPE all off, listen to the phrase.

You hear the raw oscillator in the centre: dry, short and mono. Left and
right are identical, so there is no stereo information yet. In Mid/Side
terms, the whole signal is **Mid**; the **Side** component (`L - R`) is zero.

Keep ER, COMP and TAPE off and move to Step 2.

## Step 2 - Add Early Reflections: stereo from mono

Click **ER** on (leave COMP and TAPE off) and let the phrase run.

The sound opens up immediately: short reflections now arrive differently on
the left and right, and the dry mono note gains a clear stereo width and a
little room. The direct note stays in the centre (Mid), while the
left/right differences of the reflections create the **Side** signal.

In this preset ER uses **Studio B** with **Mix 15.5 %**. Even this modest mix
is easy to hear because the source is so short and dry. Switch ER off and on
a few times to compare the narrow mono note with the wide reflected one.

Leave ER on for the next step.

## Step 3 - Add Compressor: punch in the centre, controlled sides

Click **COMP** on (ER stays on, TAPE stays off).

Two things happen at once in the compressor:

- The **Mid** half makes the centre denser and more punchy. With threshold
  `-20.6 dB`, ratio `2.3`, attack `36.9 ms` and release `250 ms` it lets the
  first edge of the note through and shapes the body; **Mid Makeup**
  `+4.2 dB` brings the level back up.
- The **Side** half processes the reflections. Threshold `-25.1 dB`, ratio
  `4.1` and Side Makeup `+3.8 dB` tame the widest side peaks so the stereo
  image stays tidy, then restore the width. Compared with the punchier
  centre, the sides sound a little more controlled - but they are still
  clearly there.

Click COMP off and on several times: the centre jumps forward, the note feels
fuller, and the stereo reflections remain wide but no longer jump as much.
Leave COMP on.

## Step 4 - Add Tape: saturation and edge

Click **TAPE** on (ER and COMP stay on).

The tape stage adds saturation and a little edgy drive to the signal. The
picked transients get denser and slightly more aggressive, and the whole chain
sounds louder and more "finished". In this preset the tape runs at speed
**Off** (no wow/flutter), with drive `0.5`, saturation `0.56` and output
`+4 dB`.

Switch TAPE off and on to hear what it adds on top of the ER + compressor
sound.

## Step 5 - Compare the whole chain

Now listen through the complete chain and then remove one stage at a time:

- **ER off:** the signal collapses back to mono; the compressor and tape
  still shape the centre, but the stereo width from the reflections is gone.
- **COMP off:** ER still gives width and TAPE still colours the sound, but the
  centre loses its punch and density and the side peaks are no longer
  controlled.
- **TAPE off:** the chain sounds cleaner and less saturated.
- **All on:** wide stereo from ER, a punchy controlled centre from COMP and
  saturation from TAPE - the full KLANG Master FX Chain.

The stage order is fixed: **ER -> COMP -> TAPE**. Reload the preset to reset
all stages to off and start the tutorial again.

## What comes next

The tutorial series has five steps. This overview and Part 2 show what the
chain does as a whole; the next parts go deeper into one stage each:

- **Part 1 - Mono Master (this tutorial):** the chain on a dry mono source.
- **Part 2 - Stereo Master:** the chain on an already-stereo synth source
  (`2 MasterFX Lab Stereo`).
- **Part 3 - Early Reflections:** IR models, Mix, Pre-Delay, Low Cut.
- **Part 4 - Compressor:** Mid/Side threshold, ratio, attack, release,
  makeup and Mid/Side Solo monitoring.
- **Part 5 - Tape:** drive, saturation, bias, speed, wow and flutter.
