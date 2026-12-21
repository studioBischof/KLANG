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
M/S Compressor (centre + side shaping) -> Tape (distortion + saturation) ->
Master Volume**

The point of this example is how the stages work **together** on an
already-stereo, full sound: Early Reflections alone are subtle, and the
compressor alone is subtle, but Early Reflections **plus** the compressor
unlock a large, clearly audible stereo room.

## Before you start

1. Start playback in your DAW (**Play** on the transport). The internal
   sequencer plays the phrase; you do not need to press a key.
2. Click **FX:** in the title bar to open the **MASTER FX CHAIN** overlay.
   In the overlay, **ER**, **COMP** and **TAPE** can each be clicked on or
   off. Leave the master switch on.
3. When the preset loads, **ER**, **COMP** and **TAPE** are all off. If any
   of them is on, click it once to switch it off before starting.
4. In the compressor section, **Mid Solo** and **Side Solo** (under the two
   Makeup knobs) let you listen to only the Mid (centre) or Side (stereo
   difference) path. Click the active Solo button again to return to
   Mid + Side.

## Step 1 - Dry stereo synth

With ER, COMP and TAPE all off, listen to the phrase.

The sound is already spread in the room: the sequencer moves through
different voices and **Pan Spread** places them at different left/right
positions, so some notes sit more left and others more right. Because every
note is still centred enough to stay solid, the sound is direct and present
rather than washed out. In Mid/Side terms, the synth already produces both a
**Mid** component and a **Side** component (`L - R`) on its own - unlike the
mono source in Part 1, where the Side signal was zero.

## Step 2 - Early Reflections alone: subtle on a full stereo source

Click **ER** on (leave COMP and TAPE off).

In this preset ER uses **Studio C** with **Mix 8.5 %**, **Pre-Delay
15 ms** and **Low Cut 53 Hz**. On the mono source in Part 1, ER created the
stereo width from scratch and the difference was dramatic. Here the synth is
already stereo and already fairly full, so adding ER alone is **subtle**: you
hear a little more depth and room around the notes, but not a big jump in
width. The direct synth still dominates.

## Step 3 - Compressor alone: also subtle

Click **ER** off and **COMP** on (TAPE stays off).

The compressor is split into two halves:

- **Mid** shapes the centre: threshold `-23.2 dB`, ratio `5.5`, attack
  `23.3 ms`, release `164 ms`, **Mid Makeup** `+5.0 dB`.
- **Side** shapes the stereo difference: threshold `-18.4 dB`, ratio `2.8`,
  attack `1.0 ms`, release `258 ms`, **Side Makeup** `+10.8 dB`.

Even with Side Makeup at `+10.8 dB`, the compressor **without** Early
Reflections does not create a big room effect here. It makes the existing
synth denser and shapes its side content, but there are no new early
reflections for it to bring forward, so compared with the dry sound the
change stays modest.

## Step 4 - Early Reflections + Compressor: the combination opens the room

Now click **ER** back on as well (ER **and** COMP on, TAPE off). This is the
key moment of the tutorial.

The difference is **large**: the sound suddenly opens into a wide, deep room
while the notes still feel direct and punchy. Why?

- The **Early Reflections** add a new Side component: short reflections that
  arrive differently on the left and right. On their own, at `8.5 %` Mix,
  that side signal is too quiet to make a strong impression on top of the
  already-stereo synth.
- The compressor's **Side** half then works on that combined side signal and
  lifts it with **Side Makeup** `+10.8 dB`, while the fast `1.0 ms` side
  attack and the mid settings keep the centre tight. ER alone is too subtle;
  COMP alone has no new reflections to lift; **ER + COMP together** pull a
  lot of stereo room out of the Early Reflections.

Check this with the Solo buttons: switch **Side Solo** on. With ER on and
COMP off, the Side signal is modest. Turn COMP on as well and the Side
signal grows clearly into a full room - then switch **Side Solo** off to
return to Mid + Side.

## Step 5 - Add Tape: distortion and saturation, the chain is now complete

Click **TAPE** on (ER and COMP stay on). With **ER + COMP + TAPE** all on,
the effect chain is complete for the first time.

The tape stage adds a little **distortion** and **saturation** from the
plugin's tape processing to the already wide, compressed sound. The sound
becomes denser and more finished, with a subtle movement in the tail. Switch
TAPE off and on a few times to hear what it adds on top of ER + COMP.

The individual Tape controls (drive, saturation, bias, speed, wow/flutter)
and how they shape this distortion are covered in **Part 5 - Tape** of the
tutorial series.

## Step 6 - Compare the whole chain

Listen through the phrase and toggle the stages one at a time:

- **All off:** already slightly spread and direct - a natural stereo synth.
- **ER only:** a small amount of room depth; easy to miss on its own.
- **COMP only:** denser and shaped, but no big room jump.
- **ER + COMP:** the big difference - the compressor lifts the Early
  Reflections' side signal into an audible, wide room while the sound stays
  direct.
- **ER + COMP + TAPE:** the complete Stereo Master sound - wide room, dense
  centre, distortion and saturation.

So Early Reflections and the M/S compressor are not just a mono-to-stereo
trick: on a full stereo sound, their combination can shape the room and
still keep the result direct. Reload the preset to return to all stages off.

## What comes next

The tutorial series has five steps. Part 1 and Part 2 were the two Master FX
Chain overviews (mono source and stereo source); the next parts explain each
stage in detail:

- **Part 3 - Early Reflections:** IR models, Mix, Pre-Delay, Low Cut.
- **Part 4 - Compressor:** Mid/Side threshold, ratio, attack, release,
  makeup and Mid/Side Solo monitoring.
- **Part 5 - Tape:** drive, saturation, bias, speed, wow and flutter.
