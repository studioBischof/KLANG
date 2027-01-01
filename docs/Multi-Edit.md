# Multi Edit

Multi Edit is a modulation fan-out target for the KLANG modulation matrix. A
slot whose **Dest** is `Multi` drives up to 16 targets directly from the
controls instead of a single parameter. It is stored in the plugin state (not
as host parameters) and is available through the MCP server.

## Edit mode

- Select `Multi` as a slot destination and press **EDIT** in that mod-matrix
  row. The whole window gets an amber frame (`#FFD23F`) flush with the VST
  window edge.
- The bottom edit bar shows `MULTI EDIT FOR <SOURCE>` and the assigned targets
  as chips, at most 8 per page (2 x 8). With more than 8 targets a `1/2`
  pager with arrows appears next to the title; the bar jumps to page 2 when
  the 9th target is added and back to page 1 when the count drops to 8.
- Chips delete on hover `X` or right-click. **DONE** leaves edit mode; its
  17 px high button sits vertically centred in the visible gutter between the
  panel bottom and the 2.5 px amber frame (2.25 design px above and below, top
  offset 3.25 in the 25 px bar).
- **SHOW** on a Multi row displays the live modulation on the controls
  outside edit mode; only one SHOW row can be active. The edited row's SHOW
  button is disabled and entering edit clears that row's SHOW state. SHOW and
  EDIT buttons pulse while active.
- **Live view** (always in edit mode, or via SHOW) runs a dedicated 60 Hz
  timer only while active. It draws the moving target pointer, a smooth
  gradient from the base value to the target, and live trigger levels. In
  SHOW mode all live marks and trigger animations use the standard UI white
  (`multiInkColour`), not the amber edit accent, so the movement reads without
  the stronger edit-mode colour contrast; edit chrome (range, threshold bars,
  frame, chips) stays amber.
- **Live source for chord attacks:** the live value follows the most recently
  triggered voice, so every new chord attack shows its own modulation even
  when older voices are still releasing. Only if that voice is no longer
  active does the display fall back to the last active voice.
- **Edit-mode values:** value chips are always drawn with a yellow fill and
  dark ink (`multiAmberColour` / `multiDarkColour`), both at rest and while
  dragging, with no border or size jump.
- **Live values outside edit mode** are shown in white; edit-mode markers and
  values remain amber/yellow. Live values older than 250 ms (audio
  stopped/idle) are treated as zero so no stale marker is shown.

## Assigning targets

- **Knobs / sliders:** drag directly on the control to set the depth
  (`-100 ... +100`). Horizontal sliders follow the pointer absolutely (the
  target thumb sits under the cursor). Double-click removes the assignment.
- **Gestures:** `Alt+drag` adjusts the base value. `Shift` switches to fine
  adjustment (0.25x) **dynamically while dragging**; `Shift+Alt+drag` fine-
  adjusts the base value. For sliders, pressing Shift mid-drag continues from
  the current depth without a jump.
- **Slider marker geometry:** horizontal slider markers follow the parameter
  range inside the track and, when the modulation reaches into negative or
  positive beyond the limits, continue beyond the track end into the section
  margin (up to the typical section gap to the panel edge, capped at one track
  length). This is also shown in live SHOW animation even when the modulation
  saturates and therefore has no audible effect. Dragging into that margin
  sets depths beyond the track end. The chip stays inside the slider or section
  bounds. Rotary knobs likewise extend the marker and fading band past the
  left/right sweep ends into the bottom opening, almost to the bottom centre.
- **Buttons / toggles:** drag bottom-to-top to set the trigger threshold
  (0..100 %). Bool targets gate on above the threshold and off below it.
  Multi-state Choice targets scale evenly: the threshold defines the level of
  the top state, lower states scale below it. `Kill`, `Comp Auto Gain` and
  `Tape Auto Gain` fire on a rising edge. `IPS Speed` (`Tape/Speed`) steps
  `Off -> 30 IPS -> 15 IPS`; the Glide group is one 3-state target
  `Off -> Portamento -> Always`.
- **Direct parameter targets:** besides mapped destinations, these parameters
  can be modulated continuously: `oscTrim`, `voiceCount`, `unison`,
  `filterEnvAmount`, `lfoAmount`, `velocityToCutoff`, `keytrack`,
  `velocityToAmp`, `lfoToAmp`, `ampVolume`, `irPreDelay`, `irLowCut`, `irMix`,
  `compThrMid`, `compRatioMid`, `compAttackMid`, `compReleaseMid`,
  `compMakeupMid`, `gain`. DSP applies the offset via `modulatedParamActual`
  / the Master FX `setParameterModulation` path.
- **LFO curve strips** and the **matrix Amount sliders** are targets as well.

## Normal mod matrix destinations

All Multi Edit targets are also available as normal mod matrix destinations
(ids 85..129). The destination popup groups and sorts them by section:

`Osc`, `Voices`, `Filter`, `Filter Mods`, `Amp`, `Env`, `LFO`, `Seq`, `Matrix`,
`ER`, `Comp`, `Tape`, `Master`, `Multi`, plus the `Amp/Sat` switch (id 130)
that gates the Amp Volume saturation; `Amp/Sat` is also a Multi Edit trigger
target.

- New continuous targets use the same direct-parameter path. Switch targets
  (Bool) gate at 50 % of the slot value; Choice targets distribute evenly over
  0..100 %; actions (`Kill`, `Comp/Auto Gain`, `Tape/Auto Gain`) fire on a
  rising edge at 50 %.
- Destination `None` is no longer offered (hidden in the menu); new instances
  show only one mod slot (slot 1, destination `Multi`, source `MODW`). Further
  slots appear on demand via `+` or the page switch and also open as `Multi`
  rows. Old states keep unused later slots inactive (`None` internal).
- Renamed labels (same stable ids): `Osc/Detune` -> `Voices/Detune`,
  `Osc/Pan Spread` -> `Voices/Pan Spread`, `Seq/Time` -> `Voices/Glide Time`,
  `Hold/Latch`/`Hold/Kill` -> `Voices/Latch`/`Voices/Kill`,
  `Filter/Mode` -> `Filter Mods/Mode`.
- Default tooltips for all new destinations are added automatically to
  `Documents/KLANG/Tooltips.json` (`modDest.<full name>` keys).

## Stable destination IDs and automation

- The destination choice list is frozen in its section-grouped base order. New
  destinations must be appended at the end to keep host automation stable.
- Presets and plugin states additionally store a `stableId` attribute (the
  stable destination id of `sortedModDests`) next to each `modNDest` PARAM;
  the loader resolves `stableId` to the current choice index first, so presets
  survive future menu changes. Legacy numeric-only states are migrated through
  the original pre-reorder index table.
- While no release has shipped, entries may still be inserted in their proper
  section; convert/refresh presets as needed. After release, append only.

## MCP tools

`get_multi_targets`, `set_multi_target`, `remove_multi_target`,
`clear_multi_targets` read and edit Multi slots. Destinations accept names
(`Filter/Cutoff`, `Cutoff`, `Tape/Drive`) or stable destination ids; targets
reject host automation (state-only storage).

## Settings and tooltips

- Settings -> MIDI macro defaults: channel **All**, CC **16 / 17 / 18** for
  Macros 1/2/3. Existing `gui-state.json` files older than version 11 are
  migrated once to these defaults.
- Multi Edit buttons (EDIT/SHOW) and target controls are covered by the
  tooltip system; the Debug helper `KLANGRender --multi-show-debug` renders
  edit/overlay snapshots for manual checks.
