# Master FX Chain - Stereo Master

You have loaded the **2 MasterFX Lab Stereo** preset. This is **Part 2 -
Stereo Master** of the tutorial series. Part 1 (`1 MasterFX Lab Mono`) started
from a dry **mono** source; this preset starts from a synth that is **already
stereo** and loads with **ER, COMP and TAPE all switched off**, so you build
the chain up one stage at a time. Only at the end of the tutorial is the
effect chain complete.

The oscillator runs **Plaits 06 Chords** with **Unison 3**, **Detune 0** and
**Pan Spread 0.36** (21 voices). The sequencer plays a five-step phrase and
each note lands in a different voice slot, so **Pan Spread** places the notes
at different positions across the stereo field from step to step. Even with
all effects off, the phrase already moves slightly left and right.

> **Detune vs. Pan Spread:** Detune detunes the unison copies against each
> other - it creates chorus and beating in the pitch, but it does **not** put
> the sound in a room. **Pan Spread** is what distributes the voices across
> the stereo field. This preset leaves Detune at `0` on purpose so the stereo
> impression comes from panning rather than from detuned beating.

The chain is the same fixed order as in Part 1:

**Stereo synth (Chords + Pan Spread) -> Early Reflections (room) ->
Compressor (stereo, glue and density) -> Tape (distortion + saturation) ->
Master Volume**

The point of this example is how the stages work **together** on an
already-stereo, full sound: Early Reflections alone are subtle, and the
compressor alone is subtle, but together they add depth and glue while the
notes stay direct and punchy.

## Before you start

1. Start playback in your DAW (**Play** on the transport). The internal
   sequencer plays the phrase; you do not need to press a key.
2. Click **FX:** in the title bar to open the **MASTER FX CHAIN** overlay.
   In the overlay, **ER**, **COMP** and **TAPE** can each be clicked on or
   off. Leave the master switch on.
3. When the preset loads, **ER**, **COMP** and **TAPE** are all off. If any
   of them is on, click it once to switch it off before starting.
4. The compressor is a **stereo-linked** compressor: one shared gain for both
   channels, so the stereo image stays stable. **Auto Gain** (in the
   compressor section) is a runtime helper that writes the Makeup value once
   for the current settings - useful when you compare COMP on/off.

## Step 1 - Dry stereo synth

With ER, COMP and TAPE all off, listen to the phrase.

The sound is already spread in the room: the sequencer moves through
different voices and **Pan Spread** places them at different left/right
positions, so some notes sit more left and others more right. Because every
note is still centred enough to stay solid, the sound is direct and present
rather than washed out.

## Step 2 - Early Reflections alone: subtle on a full stereo source

Click **ER** on (leave COMP and TAPE off).

In this preset ER uses **Studio C** with **Mix 8.5 %**, **Pre-Delay
15 ms** and **Low Cut 53 Hz**. On the mono source in Part 1, ER created the
stereo width from scratch and the difference was dramatic. Here the synth is
already stereo and already fairly full, so adding ER alone is **subtle**: you
hear a little more depth and room around the notes, but not a big jump in
width. The direct synth still dominates.

## Step 3 - Compressor alone: subtle

Click **ER** off and **COMP** on (TAPE stays off).

In this preset the stereo compressor uses threshold `-26.2 dB`, ratio `5.5`,
attack `23.3 ms`, release `164 ms` and **Makeup** `+5.0 dB`. It makes the
existing synth denser and more controlled and adds punch, while the stereo
image stays stable. Without Early Reflections there is no new room to bring
forward, so compared with the dry sound the change stays modest.

Try **Auto Gain** while adjusting Threshold or Ratio: it sets Makeup once for
the current setting, so COMP on/off changes punch and density without a
loudness jump.

## Step 4 - Early Reflections + Compressor: depth and glue

Now click **ER** back on as well (ER **and** COMP on, TAPE off).

The combination is clearly fuller than either stage alone:

- The **Early Reflections** add short reflections that arrive differently on
  the left and right - a subtle new room and depth.
- The **Compressor** works on the sum of the dry synth and those reflections
  with one shared gain. It glues the reflections to the direct sound, adds
  density and keeps the peaks controlled before Tape.

The stereo width stays stable, but the sound feels deeper, more glued and
more finished while the notes remain direct and punchy. Compare ER alone,
COMP alone and ER + COMP to hear how the two stages support each other.

## Step 5 - Add Tape: distortion and saturation, the chain is now complete

Click **TAPE** on (ER and COMP stay on). With **ER + COMP + TAPE** all on,
the effect chain is complete for the first time.

The tape stage adds a little **distortion** and **saturation** from the
plugin's tape processing to the already glued sound. In this preset it runs
with drive `0.69`, saturation `0.89`, bias `0.87` and speed **30 IPS**, with
its output trimmed for a balanced level. The sound becomes denser and more
finished, with a subtle movement in the tail. Switch TAPE off and on a few
times to hear what it adds on top of ER + COMP.

The individual Tape controls (drive, saturation, bias, speed, wow/flutter)
and how they shape this distortion are covered in **Part 5 - Tape** of the
tutorial series.

## Step 6 - Compare the whole chain

Listen through the phrase and toggle the stages one at a time:

- **All off:** already slightly spread and direct - a natural stereo synth.
- **ER only:** a small amount of room depth; easy to miss on its own.
- **COMP only:** denser and more controlled, but no new room.
- **ER + COMP:** the combination adds depth and glue while the sound stays
  direct.
- **ER + COMP + TAPE:** the complete Stereo Master sound - deeper room, dense
  and controlled body, distortion and saturation.

Reload the preset to return to all stages off.

## What comes next

The tutorial series has five steps. Part 1 and Part 2 were the two Master FX
Chain overviews (mono source and stereo source); the next parts explain each
stage in detail:

- **Part 3 - Early Reflections:** IR models, Mix, Pre-Delay, Low Cut.
- **Part 4 - Compressor:** threshold, ratio, attack, release, makeup and the
  Auto Gain helper.
- **Part 5 - Tape:** drive, saturation, bias, speed, wow and flutter.
