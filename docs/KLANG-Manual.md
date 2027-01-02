# KLANG - Manual

<p align="left">
  <img src="klang-logo.svg" alt="KLANG — MI inspired polyphonic Synthesizer" width="360">
</p>

This manual collects the reference documentation for KLANG, following the
signal flow: the oscillator modes and tuning/noise, filter classes, the
operating reference for the envelope, sequencer, LFO, voice and amp panels,
the master FX chain and scope, preset browsing and management, CLAP
polyphonic host parameters, and every modulation-matrix source and
destination.

## Manual Contents

- [Theme and Appearance](#Theme%20and%20Appearance)
- [Keyboard and Accessibility](#Keyboard%20and%20Accessibility)
- [Presets and the Preset Browser](#Presets%20and%20the%20Preset%20Browser)
- [Oscillator Modes](#Oscillator%20Modes)
- [Oscillator Tuning Bend Range and Noise](#Oscillator%20Tuning%20Bend%20Range%20and%20Noise)
- [Filter](#Filter)
- [Filter Mods](#Filter%20Mods)
- [Envelopes](#Envelopes)
- [Sequencer](#Sequencer)
- [LFOs](#LFOs)
- [Voices Glide and Voice Hold](#Voices%20Glide%20and%20Voice%20Hold)
- [Amp Section](#Amp%20Section)
- [Master FX Chain](#Master%20FX%20Chain)
- [Scope](#Scope)
- [Modulation Sources](#Modulation%20Sources)
- [Modulation Matrix Destination Index](#Modulation%20Matrix%20Destination%20Index)
- [CLAP Polyphonic Host Parameters](#CLAP%20Polyphonic%20Host%20Parameters)

Each reference entry follows the same structure:

- **What** - what the parameter or destination changes.
- **Effect** - how the sound reacts and which section is affected.
- **Use** - musical applications and why it is useful.
- **Details** - optional notes about ranges, units, engine differences,
  per-voice behaviour and settings worth trying. <a id="theme and appearance"></a>

## Theme and Appearance

KLANG uses the **Film** theme as its only visual identity: matte crimson hero
sections, neutral grey side panels, white ink, thin hairlines and a subtle
film-grain/glow post-process over the whole editor. The primary sections
(OSC, FILTER, FILTER ENVELOPE/AUX ENVELOPE, AMP ENVELOPE/SEQUENCER and
VOICES) carry the red hero fill; secondary sections and the graph wells stay
neutral grey. The **Settings** overlay matches the same flat, high-contrast
Film language. There is no theme switch: the wordmark is not clickable and the
legacy Dark/Mid-Dark/Cream themes are not compiled into KLANG.

The Film theme grew from the idea of bringing the emotional side of making
music together with the clear, technical side in an appealing way - much like
the designs of Mutable Instruments have always done.

### Film Renderer: GPU and CPU Fallback

The full Film look uses a GPU post-process for the subtle white glow, the
static film grain and the warm halo around open dropdown lists. When OpenGL
is unavailable, the GPU path fails to start, or KLANG was built without it,
the plugin uses a deliberately simpler CPU fallback: the colours, panels,
typography and layout are identical, the background keeps the static film
grain (composited as a cached tiled overlay instead of a full-canvas CPU
post-process, so it stays light on the CPU), but the glow and dropdown halo
are omitted. Settings shows the
notice **FILM RENDERER: CPU FALLBACK** whenever this fallback is active,
because the design is then not reproduced 100 %.

To force CPU mode deliberately (for example during a GPU/OpenGL problem),
open `Documents/KLANG/ui/gui-state.json` in a text editor and set

```json
"filmCpuFallback": true
```

then run **Settings -> USER FOLDER -> Rescan Folder** or reopen the plugin.
Set it back to `false` (or remove the key) to let KLANG use the GPU path
again. The forced mode uses the same grain-only fallback and shows the same
notice as an automatic fallback. Snapshots taken with the headless renderer
always document the full Film reference (with glow) even though they render
on the CPU.

### Keyboard and Accessibility

KLANG is fully operable from the keyboard. **Tab** and **Shift+Tab** move
through every visible control in visual order, including knobs, switches,
dropdowns, graphs, the modulation add-row and controls inside overlays and
open lists. The white focus ring appears only while navigating from the
keyboard; **Esc** or a mouse click clears it.

- **Arrow keys** adjust knobs/sliders and step choices, switches and envelope
  graph stages; **Enter/Space** activates the focused control (toggles,
  opening lists, cycling envelope curves, adding a mod row).
- **Hover arrow keys:** without clicking, point at a dropdown, toggle/button,
  knob or slider and use the arrow keys to step/select it directly (knobs and
  sliders use the fine step). Hovering another control takes the keys from a
  previously clicked one; open lists, dialogs and text fields keep their own
  keys.
- **Overlays and lists** keep focus trapped: **Settings**, **MASTER FX
  CHAIN** and the tutorial follow their visible-control order, and the Master
  FX overlay walks its top row left-to-right (Amp Sat, Amp Volume, FX switch,
  ER, COMP, TAPE, Master Volume), then the section cards ER -> COMP -> TAPE.
  Open preset/model/mod lists handle arrows, Enter and Esc internally.
- **Screen reader / accessibility:** custom controls expose a title,
  description, current value and available action to JUCE accessibility
  clients; standard buttons, combos and sliders report their text and values.
  The headless `--audit-interaction` check verifies labels, focus order,
  overlay traps and keyboard activation.

### Values and Units

Values use one shared formatter for the editor and the host/DAW automation
lane. The display is purely numeric: no percent signs or percent scaling.

- **Unitless parameters** show raw normalised numbers: `0.000 ... 1.000` for
  unipolar controls and `-1.000 ... +1.000` for bipolar controls. For example
  `timbre`, `harmonics` and `morph` are bipolar; `color`, `resonance` and
  `spread` are unipolar.
- **Physical units** are shown where meaningful: `dB` for gains and levels
  (positive values carry `+`), `Hz`/`kHz` for frequencies and rates,
  `ms`/`s` for times, `st`/`ct` for tuning and detune, and `:1` for
  compressor ratio. Examples: `-6.0 dB`, `+9.00 dB`, `12.00 kHz`, `428 ms`,
  `2.36 s`, `+12 st`, `28.0 ct`, `5.1:1`.
- **Decimals follow the finest reachable change** in fine mode (Shift or
  right-button drag), never extra zero digits. Examples: `0.001` resolution
  gives three decimals, a 0.1 dB parameter gives one decimal, Filter Drive
  (0.18 dB steps) gives two decimals, and `ampVolume` gives two decimals.
- **Envelope times** (Attack, Decay, Release) show real time for Amp, Filter
  and Aux envelopes: `4.00 ms`, `42.8 ms`, `428 ms`, `2.36 s`. Sustain is a
  level and stays normalised (`0.307`).
- **Centre readouts** for Coarse, Fine and Bend omit the unit where the compact
  readout has no room; the host parameter list keeps `st`/`ct`. Drag labels
  and host automation use the same number and decimals.
- **LFO timing and rates:** LFO Delay/Fade/Fade Out and Glide Time use `ms`
  below one second and `s` above; rate controls use `Hz`.

### Storage and Preset Independence

Theme and appearance are **user-global GUI settings**, not part of the sound
preset:

- `Documents/KLANG/ui/gui-state.json` (schema version 11) stores only the
  theme-neutral options: Value Labels mode, graph animation mode, the
  per-graph animation toggles, the `mcpEnabled` MCP-server switch, the
  `multicoreMode` (`off`/`on`, legacy `auto` accepted) and `multicoreThreads`
  (2/4) voice-rendering settings and the optional `filmCpuFallback` switch for
  the simplified CPU renderer.
- Older `gui-state.json` files and the former Film test file
  `gui-state-film.json` are accepted as migration sources. Legacy `theme`,
  per-theme colour/style and CRT/monitor keys are ignored and stripped; the
  next save writes the compact v10 file.
- Presets store the sound only. Theme/style keys and the active `theme` key
  are stripped when saving; loading an older preset ignores them. A preset
  never changes the theme or appearance.
- When the DAW restores a project state, the global GUI options from
  `gui-state.json` win as well, so the look does not jump between projects.

### Settings Sections at a Glance

The overlay uses a two-column grid: **VALUE LABELS | ANIMATIONS** on the first
row, **TOOLTIPS | USER FOLDER** on the second and **MIDI | MCP SERVER** on the
third; the full-width **MULTICORE** row follows below, then the **VERSION**
footer and **THANKS** credits span both columns.

- **VALUE LABELS** - Switch value popups between **Hidden** and **While
  Dragging**. Values still appear while holding Shift or using the right mouse
  button.
- **ANIMATIONS** - Choose **Off | On | Icon** for live graph animations:
  **Off** hides all animations and hover icons, **On** runs them permanently
  without icons, and **Icon** (default) shows a hover icon on each graph to
  toggle that graph individually.
- **USER FOLDER** - **Rescan Folder** refreshes presets, tooltip texts,
  tutorials and GUI state from `Documents/KLANG`; **Open Folder** opens
  `Documents/KLANG` (Presets, Tutorials, ui).
- **MULTICORE** - **Off | On** toggle for parallel voice rendering. **Off**
  keeps the single-thread reference path; **On** spreads active note stacks
  across CPU worker threads (up to 4, chosen from the physical core count; the
  status line shows e.g. `4 worker threads`). The setting is global,
  persisted as `multicoreMode` / `multicoreThreads` in `gui-state.json` and
  never changed by presets. With a single active stack, during voice stealing,
  in paraphonic mode, for non-mono random LFO shapes and below 96 samples it
  falls back to the single-thread path automatically. A hidden `manual`
  override (`multicoreThreads: 2|4`) remains available in `gui-state.json`
  for benchmarks.
- **MCP SERVER** - Local Streamable-HTTP MCP server switch (**Off | On**),
  **Copy URL** (`http://127.0.0.1:61170/mcp`) and status line. The switch is
  saved as `mcpEnabled` in `Documents/KLANG/ui/gui-state.json`; the server
  runs as long as the plugin instance runs, also with the editor closed.
  Endpoint `http://127.0.0.1:61170/mcp` (127.0.0.1 only); tools:
  `get_info`, `list_parameters`, `get_parameter`, `set_parameter`,
  `set_parameters`, `list_models`, `set_model`, `list_presets`,
  `load_preset`, `save_preset`, `get_multi_targets`, `set_multi_target`,
  `remove_multi_target`, `clear_multi_targets`, `note_on`, `note_off`,
  `all_notes_off`.
  Remote-MCP client configuration (e.g. OpenCode): type `remote`, url
  `http://127.0.0.1:61170/mcp`.
- **Footer** - Version, project link, open-source credits and **Close**.
  If a newer release exists on GitHub (`studioBischof/KLANG`), a plain-text
  update hint appears next to the version, e.g.
  `KLANG v1.7.5 - an update is available on GitHub: v1.7.6` (status text
  only, not clickable; the project URL line below stays clickable).

The Film theme is fixed; legacy theme XML/palette customization controls are
not available in KLANG.

## Presets and the Preset Browser

Presets are XML files in `Documents/KLANG/Presets`; subfolders show up as
folders in the browser. The factory bank is only copied into a completely
empty preset folder, so an existing bank is never overwritten. Loading a
preset changes the sound only — it never changes the theme.

### Browsing presets

Click the preset name to open the two-column browser: the left column shows
the folder tree, the right column shows the contents of the selected folder
(presets first, then subfolders). Hovering a folder opens it, and clicking a
preset loads it. The loaded preset is marked and its folder is opened and
scrolled into view. Click outside, press `Esc`, or click the preset name again
to close the browser. The list is refreshed on every open, so newly saved
presets appear without a rescan.

Keyboard in the browser: `Up`/`Down` move the highlight within the active
column in the displayed order, `Home`/`End` jump to the first or last entry,
`Left`/`Right` switch columns or open the highlighted folder, `Enter` loads a
preset or opens a folder, and `Esc` closes the browser and returns focus to
the dropdown. The selected row uses the accent-red selection bar.

Keyboard on closed dropdowns: `Up`/`Down` (or `Left`/`Right`) step through the
entries without opening the list, `Home`/`End` jump to the first or last
entry, and `Space` opens the list. Stepping always follows the order shown in
the popup, including alphabetical sorting and folder grouping, for presets,
filter types, oscillator models, LFO shapes, generic choices and mod-matrix
source/destination.

The **<** / **>** buttons step through the presets in browser order (folders
first, then root presets with `Init.xml` at the top of the root entries). They
wrap around at both ends and are disabled when there are fewer than two
presets. The
**Undo** / **Redo** buttons next to the preset controls undo and redo
parameter edits and preset switches. Loading a preset is one undoable step:
**Undo** returns to the previous preset including its tweaked parameters and
description, and **Redo** switches forward again. Loading a
DAW project state still starts a fresh history.

Double-clicking the empty title-bar space to the right of the text toggles
the fullscreen/maximized editor size. The **KLANG** wordmark is not a theme
switch; KLANG is Film-only.

### Preset descriptions and tooltip texts

A preset can carry a description in its XML root (`description="..."`).
Hovering a preset in the browser (or the closed preset dropdown) shows it as
a tooltip card. Tooltip explanations can be switched on or off under
Settings (**Settings** → **TOOLTIPS**). To edit it, open **Save**
(for the current preset) or **Save As**; both dialogs include a
**DESCRIPTION** field prefilled with the current text so it can be kept or
changed before saving.

Per-control tooltips come from `Documents/KLANG/Tooltips.json`. It is created
as a template on first start and maps control/parameter IDs (for example
`cutoff`, `shape`, `timbre`, `masterFxSwitch`, `save`) to text; keys starting
with `_` are ignored. Missing filter-tooltip text falls back to the built-in
default, while a non-empty entry overrides it. Filter dropdown texts use
`filterType.<0-15>` for the character sentence, `filterType.<type>.art.<index>`
for the tooltip of each entry in the art dropdown below Drive,
`ladderSubtype.<0-5>` for the LP Vintage Ladder types, and
`envMode.<0-3>`, `auxEnvMode.<0-3>` / `ampEnvMode.<0-3>` for the envelope
mode dropdowns. Edit the file and press **Rescan Folder** (Settings → **USER
FOLDER**) or reopen the plugin to reload it without rebuilding.

### Saving presets

- **Save** opens the save dialog for the currently selected preset with a
  **DESCRIPTION** field prefilled with its current description; leave it as is
  or edit it before confirming. If no preset is selected, it opens **Save As**
  instead.
- **Save As** asks for a **FOLDER**, a **NAME** and a **DESCRIPTION**
  (prefilled with the current preset's description, if any). **New...** adds a
  subfolder below the selected folder; the folder is created when the preset
  is saved. The name starts as `<current name> Copy` (or `Preset`). `Enter`
  accepts, `Esc` cancels.
- Names may be up to 96 characters long and use letters, numbers, spaces and
  `_`, `-`, `+` or `&`. Invalid names show an inline error and the dialog
  stays open.
- **Closing the plugin window while Save or Save As is open preserves the
  dialog:** reopening the window restores the open dialog with its current
  folder, name, description, new-folder entry and validation message, so typed
  input is not lost.

### Renaming, revealing and deleting

Right-click a preset or folder in the browser for **Rename**, **Show File in
OS** (presets) / **Show in Explorer** (folders) and **Delete Preset** /
**Delete Folder**.

- **Rename** renames the file or folder in place and asks before overwriting
  an existing preset; renaming a folder to an existing name is refused.
- **Show File in OS** selects the preset in the file manager; **Show in
  Explorer** opens the folder itself.
- **Delete** asks for confirmation and moves the preset or folder to the
  operating system's trash, not a permanent erase. If the deleted preset was
  the loaded one, the selection is cleared. <a id="oscillator modes"></a>

## Oscillator Modes

KLANG hosts two oscillator engines: **Braids** (Mutable Instruments Braids)
with 49 modes and **Plaits** (Mutable Instruments Plaits) with 59 modes: the
16 original models, the 8 models of the official Plaits v1.2 firmware, 34
additional models from the Plaits Palette firmware (Rubato Audio / Lyle Mills
and community contributors), the appended `String (stereo)` variant of the
original String model, and - on the Braids side - the two SAM speech models
`SAM1`/`SAM2` from Tom Burns' Braids Renaissance firmware. Each mode is a
complete synthesis algorithm, not just a waveform; switching modes can
therefore change the character, the active macro controls and the best
envelope/filter settings completely.

The mode menu is ordered thematically: Braids is grouped into ANALOG & SYNC,
MULTI-OSC & SUPER, FILTER & COMB, FORMANT & SPEECH, ADDITIVE & FM, PHYSICAL &
WIND, DRUMS, WAVETABLE and NOISE & GLITCH; Plaits into ANALOG & CLASSIC, FM &
PHASE, ADDITIVE & BANKS, WAVETABLE, CHORDS & STACKS, SPEECH & FORMANT,
PHYSICAL & WIND, DRUMS & PERCUSSION, NOISE & GRAINS and EXPERIMENTAL & BITWISE.
The section number of each reference entry below (`Braids 00 ...`,
`Plaits 00 ...`) is its **display position** in this menu. Independently of
that, every model keeps a fixed **engine index** (master index) that never
changes when the menu order changes: Braids engine indices 0-48 (0-46
original plus 47/48 for SAM1/SAM2) and Plaits engine indices 0-58 in the
append-only factory order. The shape parameter uses the **global OSC index**:
Braids global 0-48 (same as the Braids engine index) and Plaits global 49-107
(global = 49 + Plaits engine index). The Details notes give the engine index
and global index, so those numbers can differ from the section number.

Braids modes expose two macro controls, **TIMBRE** and **COLOR**. Plaits modes
expose three, **HARMONICS**, **TIMBRE** and **MORPH**. The index below links
every mode to a short reference entry with **What / Effect / Use / Details**,
including settings to try. In the plugin, each model description ends with
` - <project>, <author>` to credit its source (for example
`- Mutable Instruments`, `- Renaissance, Tom Burns` or
`- Plaits Palette, Dylan Bolink`); the **What** lines below omit that suffix.

**Braids Modes**

**Braids Modes - ANALOG & SYNC**

- [CSAW](#Braids%2000%20CSAW) · [`/\-_`](#Braids%2001%20Variable%20Waveform) · [`//-_`](#Braids%2002%20Dephased%20Saw-Square)
- [FOLD](#Braids%2003%20FOLD) · [SYN-](#Braids%2004%20SYN-) · [SYN/](#Braids%2005%20SYN/)
- [SUB-](#Braids%2006%20SUB-) · [SUB/](#Braids%2007%20SUB/)

**Braids Modes - MULTI-OSC & SUPER**

- [uuuu](#Braids%2008%20uuuu) · [//x3](#Braids%2009%20//x3) · [`-_x3`](#Braids%2010%20-_x3)
- [`/\x3`](#Braids%2011%20Three%20Triangle) · [SIx3](#Braids%2012%20SIx3) · [////](#Braids%2013%20////)
- [RING](#Braids%2014%20RING)

**Braids Modes - FILTER & COMB**

- [//uu](#Braids%2015%20//uu) · [ZLPF](#Braids%2016%20ZLPF) · [ZPKF](#Braids%2017%20ZPKF)
- [ZBPF](#Braids%2018%20ZBPF) · [ZHPF](#Braids%2019%20ZHPF)

**Braids Modes - FORMANT & SPEECH**

- [VOSM](#Braids%2020%20VOSM) · [VOWL](#Braids%2021%20VOWL) · [VFOF](#Braids%2022%20VFOF)
- [SAM1](#Braids%2023%20SAM1) · [SAM2](#Braids%2024%20SAM2)

**Braids Modes - ADDITIVE & FM**

- [HARM](#Braids%2025%20HARM) · [FM](#Braids%2026%20FM) · [FBFM](#Braids%2027%20FBFM)
- [WTFM](#Braids%2028%20WTFM)

**Braids Modes - PHYSICAL & WIND**

- [PLUK](#Braids%2029%20PLUK) · [BOWD](#Braids%2030%20BOWD) · [BLOW](#Braids%2031%20BLOW)
- [FLUT](#Braids%2032%20FLUT) · [BELL](#Braids%2033%20BELL)

**Braids Modes - DRUMS**

- [DRUM](#Braids%2034%20DRUM) · [KICK](#Braids%2035%20KICK) · [CYMB](#Braids%2036%20CYMB)
- [SNAR](#Braids%2037%20SNAR)

**Braids Modes - WAVETABLE**

- [WTBL](#Braids%2038%20WTBL) · [WMAP](#Braids%2039%20WMAP) · [WLIN](#Braids%2040%20WLIN)
- [WTx4](#Braids%2041%20WTx4)

**Braids Modes - NOISE & GLITCH**

- [`TOY*`](#Braids%2042%20TOY) · [NOIS](#Braids%2043%20NOIS) · [TWNQ](#Braids%2044%20TWNQ)
- [CLKN](#Braids%2045%20CLKN) · [CLOU](#Braids%2046%20CLOU) · [PRTC](#Braids%2047%20PRTC)
- [QPSK](#Braids%2048%20QPSK)

**Plaits Modes**

**Plaits Modes - ANALOG & CLASSIC**

- [Classic VA](#Plaits%2000%20Classic%20VA) · [VA + VCF](#Plaits%2001%20VA%20%2B%20VCF) · [Waveshaping](#Plaits%2002%20Waveshaping)
- [Swarm](#Plaits%2003%20Swarm) · [Acid](#Plaits%2004%20Acid)

**Plaits Modes - FM & PHASE**

- [2-Op FM](#Plaits%2005%202-Op%20FM) · [Phase Distortion](#Plaits%2006%20Phase%20Distortion) · [6-Op FM Bank A](#Plaits%2007%206-Op%20FM%20Bank%20A)
- [6-Op FM Bank B](#Plaits%2008%206-Op%20FM%20Bank%20B) · [6-Op FM Bank C](#Plaits%2009%206-Op%20FM%20Bank%20C) · [Spectral Spiral](#Plaits%2010%20Spectral%20Spiral)

**Plaits Modes - ADDITIVE & BANKS**

- [Harmonic](#Plaits%2011%20Harmonic) · [Phase Weave](#Plaits%2012%20Phase%20Weave) · [Sideband Bank](#Plaits%2013%20Sideband%20Bank)
- [Undertow](#Plaits%2014%20Undertow) · [Phase Flock](#Plaits%2015%20Phase%20Flock)

**Plaits Modes - WAVETABLE**

- [Wavetable](#Plaits%2016%20Wavetable) · [Wave Terrain](#Plaits%2017%20Wave%20Terrain) · [Wavetable Diatonic Chord](#Plaits%2018%20Wavetable%20Diatonic%20Chord)
- [Wavetable Scale Stack](#Plaits%2019%20Wavetable%20Scale%20Stack)

**Plaits Modes - CHORDS & STACKS**

- [Chords](#Plaits%2020%20Chords) · [String Machine](#Plaits%2021%20String%20Machine) · [Chiptune](#Plaits%2022%20Chiptune)
- [Helix](#Plaits%2023%20Helix) · [Diatonic Chord](#Plaits%2024%20Diatonic%20Chord) · [Scale Stack](#Plaits%2025%20Scale%20Stack)
- [Supersaw Chords](#Plaits%2026%20Supersaw%20Chords) · [BubbleTime](#Plaits%2027%20BubbleTime)

**Plaits Modes - SPEECH & FORMANT**

- [Formant](#Plaits%2028%20Formant) · [Speech](#Plaits%2029%20Speech) · [Natural Speech](#Plaits%2030%20Natural%20Speech)
- [Freshets Formant](#Plaits%2031%20Freshets%20Formant)

**Plaits Modes - PHYSICAL & WIND**

- [String](#Plaits%2032%20String) · [Modal](#Plaits%2033%20Modal) · [Scanned](#Plaits%2034%20Scanned)
- [Reed Pipe](#Plaits%2035%20Reed%20Pipe) · [Brass](#Plaits%2036%20Brass) · [String (stereo)](#Plaits%2037%20String%20%28stereo%29)

**Plaits Modes - DRUMS & PERCUSSION**

- [Bass Drum](#Plaits%2038%20Bass%20Drum) · [Snare](#Plaits%2039%20Snare) · [Hi-Hat](#Plaits%2040%20Hi-Hat)
- [Shakers](#Plaits%2041%20Shakers) · [Skins](#Plaits%2042%20Skins) · [Circuit Zaps](#Plaits%2043%20Circuit%20Zaps)
- [Metalwork](#Plaits%2044%20Metalwork) · [Analog Clap](#Plaits%2045%20Analog%20Clap) · [Analog Percussion](#Plaits%2046%20Analog%20Percussion)

**Plaits Modes - NOISE & GRAINS**

- [Noise](#Plaits%2047%20Noise) · [Particle](#Plaits%2048%20Particle) · [Glisson](#Plaits%2049%20Glisson)
- [Pulsar](#Plaits%2050%20Pulsar)

**Plaits Modes - EXPERIMENTAL & BITWISE**

- [GENDY](#Plaits%2051%20GENDY) · [Loopback](#Plaits%2052%20Loopback) · [Lockstep](#Plaits%2053%20Lockstep)
- [Tapfield](#Plaits%2054%20Tapfield) · [Rulefield](#Plaits%2055%20Rulefield) · [Bytebeat](#Plaits%2056%20Bytebeat)
- [ZxPhase48k](#Plaits%2057%20ZxPhase48k) · [ZxPulse48k](#Plaits%2058%20ZxPulse48k)

**Braids Renaissance speech models:** The appended `SAM1` and `SAM2`
models (Tom Burns' Braids Renaissance firmware) sit at the end of the
`FORMANT & SPEECH` group in the menu; their engine indices remain 47 and 48.

**Plaits v1.2 firmware models (orange bank):** VA + VCF, Phase Distortion,
6-Op FM Bank A/B/C, Wave Terrain, String Machine, Chiptune.

**Plaits Palette firmware models:** Natural Speech, Glisson, GENDY, Scanned,
Pulsar, Loopback, Lockstep, Tapfield, Phase Weave, Sideband Bank, Undertow,
Reed Pipe, Phase Flock, Rulefield, Spectral Spiral, Shakers, Brass, Helix,
Skins, Circuit Zaps, Metalwork, Bytebeat, Diatonic Chord, Scale Stack,
Wavetable Diatonic Chord, Wavetable Scale Stack, Analog Clap,
Analog Percussion, Freshets Formant, Acid, BubbleTime, ZxPhase48k,
ZxPulse48k, Supersaw Chords.
The appended `String (stereo)` model reuses the original String engine with a
fixed left/center/right stereo image; it sits at the end of the
`PHYSICAL & WIND` group in the menu (master/engine index 58).
The model menu separates both engines into the thematic groups listed
above rather than by source project. The source project/author of every
model is credited at the end of its plugin description (` - <project>,
<author>`), which is the suffix the **What** lines below omit.

<a id="braids 00 csaw"></a>

### Braids 00 CSAW

> **What:** CS80-style sawtooth with a variable notch filter.
>
> **Effect:** A warm, chesty analog saw whose notch gives it a vocal, slightly
> hollow colour. The notch depth and polarity can make the tone thin, nasal or
> full again.
>
> **Use:** 80s synth brass, pads, warm basses and lead lines; also good when a
> plain saw needs a built-in vowel colour without a second filter.
>
> **Details:** TIMBRE = notch width, COLOR = notch depth and polarity. Try a
> slow cutoff-like sweep with TIMBRE, or negative polarity for a wider, hollow
> tone. With low COLOR and high TIMBRE it becomes nasal and thin. Engine index
> 0. <a id="braids 01 variable waveform"></a>

### Braids 01 Variable Waveform

> **What:** Variable analog-style waveform: triangle, saw, square and pulse.
> Mode code `/\-_`.
>
> **Effect:** A classic multi-shape oscillator: TIMBRE morphs continuously
> from triangle through saw and square to pulse, while COLOR moves from a soft
> 1-pole filter into a waveshaper.
>
> **Use:** Mono-style leads, basses and PWM strings/brass; ideal when you want
> shape and brightness to move together under one envelope or LFO.
>
> **Details:** TIMBRE = triangle -> saw -> square -> pulse, COLOR = tone
> (1-pole filter to waveshaper). Try a slow TIMBRE envelope for classic analog
> sweeps; hold TIMBRE near the square/pulse region and modulate it slightly
> for PWM-like movement. Mode code `/\-_`, engine index 1. <a id="braids 02 dephased saw-square"></a>

### Braids 02 Dephased Saw-Square

> **What:** Dephased saw morphing into a square with pulse width. Mode code
> `//-_`.
>
> **Effect:** A wide, rich oscillator that moves from two slightly dephased
> saws into a square wave. The dephasing gives thickness; the square end gives
> a hollow, boxy tone.
>
> **Use:** Trance/House saws, PWM strings, fat basses and lead stabs where a
> single oscillator should sound like two.
>
> **Details:** TIMBRE = saw dephasing / pulse width, COLOR = saw -> square.
> Try low TIMBRE with high COLOR for a hollow square lead; raise TIMBRE for
> width, or sweep COLOR from saw to square with an envelope. Mode code `//-_`,
> engine index 2. <a id="braids 03 fold"></a>

### Braids 03 FOLD

> **What:** Sine/triangle pair through a wavefolder.
>
> **Effect:** Starts clean and folds progressively into bright, buzzy
> harmonics. Folded waves keep the fundamental solid while adding metallic,
> brass-like or aggressive upper partials.
>
> **Use:** Folded basses, brass/reed leads, FM-like plucks and risers; also
> useful as a harmonic exciter before a lowpass filter.
>
> **Details:** TIMBRE = folder strength, COLOR = sine -> triangle. Try a
> TIMBRE envelope from 0 for plucks and swells; moderate fold strengths keep
> the tone musical, while high TIMBRE becomes angular and dirty. Use COLOR
> toward triangle for a richer starting point. Engine index 3. <a id="braids 04 syn-"></a>

### Braids 04 SYN-

> **What:** Two square oscillators, one hard-synced.
>
> **Effect:** Square-on-square hard sync creates tearing, vocal and aggressive
> timbres. Sweeping the sync interval produces the classic sync formant sweep.
>
> **Use:** Sync leads, acid lines, aggressive basses and screaming FX; very
> effective with a short resonant filter envelope.
>
> **Details:** TIMBRE = sync interval, COLOR = oscillator mix. Sweep TIMBRE
> with an envelope or LFO for sync sweeps; move COLOR toward the cleaner
> oscillator for a thinner, more defined lead. Engine index 7. <a id="braids 05 syn/"></a>

### Braids 05 SYN/

> **What:** Two sawtooth oscillators, one hard-synced.
>
> **Effect:** Saw-on-saw hard sync: the classic bright, biting sync sweep with
> a rich harmonic edge and a strong fundamental.
>
> **Use:** Lead solos, sync basses, arps and high-energy pads; the archetypal
> analog sync voice.
>
> **Details:** TIMBRE = sync interval, COLOR = oscillator mix. Use a fast
> TIMBRE envelope for a sync pluck; slow LFO sweeps work well on sustained
> leads. Back off COLOR for a purer sync tone. Engine index 8. <a id="braids 06 sub-"></a>

### Braids 06 SUB-

> **What:** Square wave with a square sub-oscillator.
>
> **Effect:** A straightforward square/pulse oscillator with a dedicated
> square sub. It gives weight and stability at the bottom and a hollow mid
> when the pulse width moves.
>
> **Use:** Sub-heavy basses, synthwave/chip-style leads, pulse-width pads and
> simple monosynth patches.
>
> **Details:** TIMBRE = pulse width, COLOR = sub level and octave. Try a
> narrow pulse with moderate sub for a hollow bass; sweep COLOR to bring the
> sub in on bass notes or to change its octave. Engine index 5. <a id="braids 07 sub/"></a>

### Braids 07 SUB/

> **What:** Sawtooth with a square sub-oscillator.
>
> **Effect:** A bright saw anchored by a square sub. The result is a classic
> two-oscillator bass/lead stack in one model, with the saw shape and sub
> amount under separate control.
>
> **Use:** Analog basses, synthwave basslines, plucks and leads that need both
> bite and weight.
>
> **Details:** TIMBRE = saw shape, COLOR = sub level and octave. Try a
> moderately shaped saw with the sub just under the main level for a tight
> bass; opening TIMBRE gives a brighter, more scooped mid. Engine index 6. <a id="braids 08 uuuu"></a>

### Braids 08 uuuu

> **What:** Two detuned sine-to-comb waveforms. KLANG treats both oscillators
> as a unison stack.
>
> **Effect:** A pair of oscillators that morph from pure sines into a dense
> Dirac comb. Detune creates slow beating and shimmering, metallic or
> organ-like spectra.
>
> **Use:** Metallic plucks, additive pads, bell/organ tones and shimmering
> drones; good for quiet, glassy textures that still have movement.
>
> **Details:** TIMBRE = sine -> Dirac comb, COLOR = detune. Keep COLOR modest
> for slow beating; raise TIMBRE for inharmonic metallic colour. Try a short
> amp envelope with high TIMBRE for bell-like plucks. Engine index 4. <a id="braids 09 //x3"></a>

### Braids 09 //x3

> **What:** Three detuned sawtooth oscillators. KLANG treats the three voices
> as a unison stack.
>
> **Effect:** Three saws with independently variable 2nd and 3rd oscillator
> ratios. Slight detuning gives a thick supersaw-like wash; harmonic ratios
> give organ/brass mixtures and inharmonic ratios give metallic tones.
>
> **Use:** Supersaw pads, unison leads, brass and chord stacks; also a rich
> source for hard sync/filter modulation.
>
> **Details:** TIMBRE = 2nd oscillator ratio, COLOR = 3rd oscillator ratio.
> Try ratios just above/below 1 for chorused thickness, or 1.5/2 for fifths
> and octaves. Small ratio movements produce big timbre changes on long notes.
> Mode code `//x3`, engine index 9. <a id="braids 10 -_x3"></a>

### Braids 10 -_x3

> **What:** Three detuned square oscillators. KLANG treats the three voices
> as a unison stack.
>
> **Effect:** Three square/pulse oscillators with separate ratios for the 2nd
> and 3rd. Rich in odd harmonics and very responsive to filtering and
> pulse-width-like movement from the detuning.
>
> **Use:** PWM-style pads, brass, chiptune chords and thick lead/bass stacks.
>
> **Details:** TIMBRE = 2nd oscillator ratio, COLOR = 3rd oscillator ratio.
> Start near 1/1 for a thick unison, then try 1:2 or 1:3 intervals; slow ratio
> drift gives a vintage unstable-oscillator feel. Mode code `-_x3`, engine
> index 10. <a id="braids 11 three triangle"></a>

### Braids 11 Three Triangle

> **What:** Three detuned triangle oscillators. Mode code `/\x3`. KLANG treats
> the three voices as a unison stack.
>
> **Effect:** Three triangles with variable 2nd and 3rd ratios. Much softer
> than the saw/square variants, with gentle upper harmonics and a clear,
> flute-like or mallet-like purity.
>
> **Use:** Soft pads, flutes, bells, marimba-like plucks and slow ambient
> layers; also good as a clean bass core.
>
> **Details:** TIMBRE = 2nd oscillator ratio, COLOR = 3rd oscillator ratio.
> Try near-unison detune for gentle chorus; use 2:1/3:1 ratios for organ-like
> stacks, and filter/envelopes for definition since triangles have little
> built-in bite. Mode code `/\x3`, engine index 11. <a id="braids 12 six3"></a>

### Braids 12 SIx3

> **What:** Three detuned sine oscillators. KLANG treats the three voices as a
> unison stack.
>
> **Effect:** Pure sine partials with independently variable 2nd and 3rd
> ratios. Harmonic ratios build organ/additive tones; non-integer ratios
> produce clean inharmonic bell/metallic spectra.
>
> **Use:** Sine leads, organ chords, glassy bells, sub layers and additive
> pads where the oscillator should be free of buzz.
>
> **Details:** TIMBRE = 2nd oscillator ratio, COLOR = 3rd oscillator ratio.
> Try exact octaves/fifths for organ tones, then slightly detune for beating.
> Keep an amp envelope handy because sine partials can get loud when stacked.
> Engine index 12. <a id="braids 13 ////"></a>

### Braids 13 ////

> **What:** Seven-saw supersaw.
>
> **Effect:** Seven detuned sawtooth waves combined into the classic wide
> supersaw. Detune spreads them into a lush unison stack, while the highpass
> control thins or tightens the result.
>
> **Use:** Trance pads, wide leads, stacked chords and big unison basses;
> ideal for KLANG's unison and spread controls.
>
> **Details:** TIMBRE = detune, COLOR = highpass. Try moderate TIMBRE with a
> chord and slow attack for a pad; lower COLOR for a fuller bottom, raise it
> for a thinner trance lead. Pair with the filter envelope to avoid a static
> wall of saws. Mode code `////`, engine index 14. <a id="braids 14 ring"></a>

### Braids 14 RING

> **What:** Three sines ring-modulated into a waveshaper.
>
> **Effect:** Three sine oscillators feed a ring modulation/waveshaping chain,
> producing complex metallic, bell-like and clangorous spectra from simple
> sine sources.
>
> **Use:** Metallic percussion, bells, inharmonic drones, robotic FX and
> aggressive digital leads.
>
> **Details:** TIMBRE = 2nd oscillator ratio, COLOR = 3rd oscillator ratio.
> Try small non-integer ratio changes for slow metallic beating; drive
> TIMBRE/COLOR to extremes for noisy, clangorous tones, then shape with a
> lowpass filter. Engine index 13. <a id="braids 15 //uu"></a>

### Braids 15 //uu

> **What:** Sawtooth through a tuned comb filter.
>
> **Effect:** A saw oscillator fed through a short tuned comb filter. Moving
> the comb tuning creates flanger-like resonances, vowel colour and
> metallic/filtered tones from a single saw.
>
> **Use:** Comb-filtered pads, robotic plucks, tuned percussion, flanger-like
> sweeps and sound design textures.
>
> **Details:** TIMBRE = comb tuning, COLOR = feedback polarity. Modulate
> TIMBRE slowly with an LFO for flanger-like motion; short envelopes turn it
> into resonant plucks. Try both COLOR polarities to change which partials are
> reinforced. Mode code `//uu`, engine index 15. <a id="braids 16 zlpf"></a>

### Braids 16 ZLPF

> **What:** Lowpass filter response excited by a waveform.
>
> **Effect:** A resonant lowpass filter is driven by an internal
> saw/square/triangle oscillator rather than by an external input, turning the
> filter itself into the sound source. It produces deep resonant sweeps,
> thumpy excitation and sine-like bodies.
>
> **Use:** Kick-like thumps, tuned bass bodies, resonant sweeps,
> self-oscillating sine leads and percussive filter FX.
>
> **Details:** TIMBRE = filter frequency, COLOR = saw -> square -> triangle.
> Use a short amp or filter envelope to turn it into a kick/pluck; sweep
> TIMBRE slowly for resonant rises. Try triangle excitation for a rounded body
> and saw for more bite. Engine index 17. <a id="braids 17 zpkf"></a>

### Braids 17 ZPKF

> **What:** Peaking filter response excited by a waveform.
>
> **Effect:** The peaking-filter companion to ZLPF: instead of rolling off
> everything above the cutoff, it emphasizes a band of resonant frequencies
> excited by the internal waveform, giving ringing, tonal body and focused
> formant-like peaks.
>
> **Use:** Tuned drum bodies, resonant toms, formant-ish sweeps, metallic
> plucks and narrow pitched FX.
>
> **Details:** TIMBRE = filter frequency, COLOR = saw -> square -> triangle.
> Put TIMBRE on the pitch you want to emphasize; modulate COLOR for different
> excitation brightness. Use short envelopes for tonal percussion. Engine
> index 18. <a id="braids 18 zbpf"></a>

### Braids 18 ZBPF

> **What:** Bandpass filter response excited by a waveform.
>
> **Effect:** A self-excited bandpass response with a narrower, more vocal
> tone than the lowpass variant. It is ideal for turning a resonant filter
> into a pitched, ringing sound source.
>
> **Use:** Vocal/formant leads, tuned percussion, whistling drones and
> filter-based sound effects.
>
> **Details:** TIMBRE = filter frequency, COLOR = saw -> square -> triangle.
> Sweep TIMBRE with an envelope for vowel-like cries; try moderate
> resonance-like peaks with long release for bowed/whistling textures. Engine
> index 19. <a id="braids 19 zhpf"></a>

### Braids 19 ZHPF

> **What:** Highpass filter response excited by a waveform.
>
> **Effect:** The bright, thin member of the excited-filter family: the
> highpass response emphasizes the upper edge of the excitation and is useful
> for cutting low-end and creating glassy, airy or snappy tones.
>
> **Use:** Hi-hat-like percussion, thin resonant plucks, sparkling textures,
> risers and bright formant accents.
>
> **Details:** TIMBRE = filter frequency, COLOR = saw -> square -> triangle.
> Keep envelopes short for metallic clicks/hats; sweep TIMBRE down for a
> reverse-cymbal-like effect. Pair with lowpass filtering to tame the top.
> Engine index 20. <a id="braids 20 vosm"></a>

### Braids 20 VOSM

> **What:** VOSIM formant synthesis.
>
> **Effect:** VOSIM (VOcal SIMulation) builds vowel-like formants from shaped
> pulse packets. Two interacting formant ratios produce organic,
> speech-adjacent timbres that sit between a synth and a voice.
>
> **Use:** Vocal pads, formant plucks, organic leads, talking basses and
> choral textures.
>
> **Details:** TIMBRE = formant ratio, COLOR = second formant ratio. Modulate
> TIMBRE/COLOR slowly for vowel motion; short envelopes with high ratios give
> rubbery plucks. Try small ratio offsets for a chorus-y, vowel-blended sound.
> Engine index 21. <a id="braids 21 vowl"></a>

### Braids 21 VOWL

> **What:** Vowel speech synthesis.
>
> **Effect:** A direct vowel synthesizer: TIMBRE steps through vowel shapes
> (A/E/I/O/U), and COLOR shifts the formants up or down, producing clear
> aah/eeh/ooh timbres.
>
> **Use:** Vocal pads, choir-like chords, talking leads, robotic voice sweeps
> and formant percussion.
>
> **Details:** TIMBRE = vowel A/E/I/O/U, COLOR = formant shift. Try a slow LFO
> or envelope on TIMBRE to make notes sing vowels; add the filter envelope for
> brighter consonant-like attacks. Use with Poly filter mode so each voice
> keeps its own vowel character. Engine index 22. <a id="braids 22 vfof"></a>

### Braids 22 VFOF

> **What:** FOF vowel speech synthesis.
>
> **Effect:** FOF (Formant Wave Function) synthesis creates soft, overlapping
> formant grains for a breathy, choral vowel quality. It is smoother and more
> pad-like than the direct VOWL model.
>
> **Use:** Choir pads, airy vocal textures, ambient leads and gentle formant
> movement; good underneath a brighter layer.
>
> **Details:** TIMBRE = vowel A/E/I/O/U, COLOR = formant shift. Play chords
> with slow attack and long release; modulate TIMBRE slowly for vowel drift.
> Use COLOR to brighten/darken the formant region without changing the vowel
> sequence. Engine index 23. <a id="braids 23 sam1"></a>

### Braids 23 SAM1

> **What:** SAM speech synthesis, word bank 1 (16 words). Trigger plays the
> word from the word position. Mode code `SAM1`.
>
> **Effect:** A C64-style SAM speech synthesizer playing pre-rendered words
> from a 16-word bank. TIMBRE selects the starting point inside the word and
> COLOR selects the word; the word is reproduced at the played pitch with the
> characteristic robotic formant voice.
>
> **Use:** Robot and computer voices, spoken hooks, vocal percussion, retro
> chip and sci-fi textures; works well with short envelopes, filter sweeps,
> delay and reverb.
>
> **Details:** TIMBRE = word position, COLOR = word. The model needs a
> trigger: each trigger starts scanning the selected word from the chosen
> word position. Pitch follows the played note. Mode code `SAM1`, engine
> index 47 (global OSC index 47). <a id="braids 24 sam2"></a>

### Braids 24 SAM2

> **What:** SAM speech synthesis, word bank 2 (16 words). Trigger plays the
> word from the word position. Mode code `SAM2`.
>
> **Effect:** The second 16-word bank of the SAM speech synthesizer. TIMBRE
> selects the starting point inside the word and COLOR selects the word; the
> word is reproduced at the played pitch with the characteristic robotic
> formant voice.
>
> **Use:** A second set of robot voices and spoken phrases for hooks,
> vocal percussion, retro chip and sci-fi textures; pairs well with SAM1 for
> call-and-response patterns.
>
> **Details:** TIMBRE = word position, COLOR = word. The model needs a
> trigger: each trigger starts scanning the selected word from the chosen
> word position. Pitch follows the played note. Mode code `SAM2`, engine
> index 48 (global OSC index 48). <a id="braids 25 harm"></a>

### Braids 25 HARM

> **What:** Additive synthesis with 12 sine harmonics.
>
> **Effect:** Twelve sine partials with a variable amplitude distribution.
> Sweeping the distribution moves energy between low and high partials, giving
> drawbar-organ, bell and evolving additive tones.
>
> **Use:** Organ chords, additive pads, bell-like plucks and glassy evolving
> timbres.
>
> **Details:** TIMBRE = amplitude distribution, COLOR = center frequency. Try
> slow TIMBRE sweeps for organ/pad movement; use COLOR shifts for formant-like
> emphasis. Short TIMBRE envelopes create additive plucks without needing a
> filter. Engine index 24. <a id="braids 26 fm"></a>

### Braids 26 FM

> **What:** Two-operator phase modulation.
>
> **Effect:** A clean two-operator FM pair: one sine modulates the other. Low
> amounts add harmonic sparkle; higher amounts produce classic metallic, bell
> and aggressive digital timbres depending on the ratio.
>
> **Use:** Electric pianos, FM bells, digital basses, metallic plucks,
> sub-bass pulses and bright leads.
>
> **Details:** TIMBRE = modulation amount, COLOR = frequency ratio. Try
> integer ratios (1, 2, 3) for harmonic tones and non-integer ratios for
> bells/metallic sounds. Envelope TIMBRE for classic FM plucks; keep COLOR
> stable for clean, then modulate it for evolving digital timbres. Engine
> index 25. <a id="braids 27 fbfm"></a>

### Braids 27 FBFM

> **What:** Two-operator phase modulation with carrier feedback.
>
> **Effect:** An FM pair where the carrier has feedback. The feedback adds
> extra harmonics and eventually noise-like abrasion, making the sound dirtier
> and more unstable than plain FM.
>
> **Use:** Gritty FM basses, aggressive leads, industrial plucks and
> percussion; good where clean FM is too polite.
>
> **Details:** TIMBRE = modulation amount, COLOR = frequency ratio. Start with
> low TIMBRE and subtle feedback by increasing TIMBRE gradually; combine low
> ratios with high modulation for growling basses, high ratios for clangorous
> percussion. Engine index 26. <a id="braids 28 wtfm"></a>

### Braids 28 WTFM

> **What:** Two-operator phase modulation with two feedback paths.
>
> **Effect:** A wilder FM variant with feedback around both operators. It can
> go from bright digital tones to chaotic, noisy textures and unstable
> oscillations.
>
> **Use:** Experimental leads, digital noise, glitch percussion, SFX and
> extreme bass/lead textures.
>
> **Details:** TIMBRE = modulation amount, COLOR = frequency ratio. Try
> moderate settings first, then push TIMBRE/COLOR for chaos. Short envelopes
> and a lowpass filter make the chaotic side usable as percussion or plucks.
> Engine index 27. <a id="braids 29 pluk"></a>

### Braids 29 PLUK

> **What:** Plucked-string model (needs trigger).
>
> **Effect:** A Karplus-Strong-style plucked string with variable damping and
> pluck position. It produces natural guitar/harp/kalimba-like decays that
> respond strongly to pitch and excitation.
>
> **Use:** Plucks, harps, guitars, kalimbas, mallets and rhythmic arps;
> excellent with short amp envelopes and delay/reverb.
>
> **Details:** TIMBRE = damping, COLOR = pluck position. Every note strikes
> the string; Retrigger additionally resets the oscillator phase. Try lower
> damping for long ringing tails and higher damping for muted plucks; move
> pluck position for bright/nasal vs round tones. Engine index 28. <a id="braids 30 bowd"></a>

### Braids 30 BOWD

> **What:** Bowed-string model (needs trigger).
>
> **Effect:** A bowed-string physical model: friction excitation and bow
> position control a sustained, expressive string tone with natural resonance
> and bow noise.
>
> **Use:** Solo bowed strings, drones, string pads, experimental chamber
> textures and lead lines with slow attack.
>
> **Details:** TIMBRE = friction, COLOR = bow position. Every note strikes the
> bow exciter; use a slower amp attack for bowed swells. Try low friction for
> airy bow noise, higher friction for a brighter, pressed string; move COLOR
> toward/away from the bridge for soft vs edgy tone. Engine index 29. <a id="braids 31 blow"></a>

### Braids 31 BLOW

> **What:** Reed instrument model.
>
> **Effect:** A physical model of a blown reed/pipe instrument. Air pressure
> and instrument geometry shape the onset, pitch stability and harmonic
> content, producing clarinet/oboe/sax-like tones and drones.
>
> **Use:** Woodwind/reed leads, folk-like melodies, thick drones and breathy
> pads; also effective with slow filter/amp modulations.
>
> **Details:** TIMBRE = air pressure, COLOR = instrument geometry. Try a slow
> attack with rising TIMBRE for breathy swells; higher pressure brightens and
> can push into overblown reed tones. Lower pressure gives airy, flute-like
> whispers. Engine index 30. <a id="braids 32 flut"></a>

### Braids 32 FLUT

> **What:** Flute model.
>
> **Effect:** A soft flute/pipe physical model driven by air pressure. It has
> a pure core with controllable breathiness and pipe geometry, making it
> gentler than BLOW.
>
> **Use:** Flute leads, pan-pipe melodies, breathy pads, choral layers and
> ambient textures.
>
> **Details:** TIMBRE = air pressure, COLOR = instrument geometry. Use gentle
> attacks and modest pressure for pure flute tones; raise TIMBRE slightly for
> breath noise, and experiment with COLOR for wider/narrower pipe resonances.
> Engine index 31. <a id="braids 33 bell"></a>

### Braids 33 BELL

> **What:** Additive bell synthesis.
>
> **Effect:** An additive bell model where damping and inharmonicity shape the
> metallic partials. It ranges from soft chimes to clangorous gongs and glassy
> struck tones.
>
> **Use:** Bells, chimes, gamelan, glockenspiel, metallic plucks and resonant
> pads; works well with long reverb.
>
> **Details:** TIMBRE = damping, COLOR = inharmonicity. Low damping gives long
> ringing bells; higher damping shortens and softens the strike. Use COLOR to
> move from harmonic/hollow to inharmonic/metallic; short amp envelopes make
> percussive mallet tones. Engine index 32. <a id="braids 34 drum"></a>

### Braids 34 DRUM

> **What:** Metal drum synthesis.
>
> **Effect:** A metallic drum resonator model with controllable damping and> brightness. It is more metallic and unusual than the dedicated> kick/snare/cymbal models and responds strongly to excitation/trigger.
>
> **Use:** Industrial percussion, metallic toms, steelpans, drones and
> experimental rhythm beds.
>
> **Details:** TIMBRE = damping, COLOR = brightness. Feed with short triggers
> for rhythmic hits; lengthen release/decay for ringing metallic textures. Try
> moderate COLOR with high damping for tight metal hits and high brightness
> for clangorous accents. Engine index 33. <a id="braids 35 kick"></a>

### Braids 35 KICK

> **What:** TR-808 kick simulation.
>
> **Effect:** A synthetic 808-style kick with a pitch-swept sine body. TIMBRE
> controls decay length and COLOR shapes tone/brightness, making it useful as
> both a kick and a pitched sub boom.
>
> **Use:** Kicks, sub booms, 808 bass notes, festival/techno drums and layered
> percussion.
>
> **Details:** TIMBRE = decay, COLOR = tone/brightness. Trigger with short
> notes and shape the amp envelope for punch; longer decay gives an 808
> bass/boom. Tune the note for pitch, and use drive/filter to add grit if
> needed. Engine index 34. <a id="braids 36 cymb"></a>

### Braids 36 CYMB

> **What:** TR-808 cymbal simulation.
>
> **Effect:** A metallic cymbal/hat model built from bandpassed oscillators
> and noise, with TIMBRE shifting the bandpass and COLOR blending
> oscillator/noise character.
>
> **Use:** Hats, cymbals, metallic ticks, claps-adjacent percussion and short
> noisy accents.
>
> **Details:** TIMBRE = bandpass frequency, COLOR = oscillator/noise. Use very
> short amp envelopes for closed hats and longer ones for open hats/cymbals.
> Sweep TIMBRE slightly for metallic movement; COLOR toward noise gives a
> softer wash, toward oscillator a more metallic ring. Engine index 35. <a id="braids 37 snar"></a>

### Braids 37 SNAR

> **What:** TR-808 snare simulation.
>
> **Effect:** An 808-style snare with a tonal body and noise/snap layer.
> TIMBRE sets the tone and COLOR balances noise versus snap, giving everything
> from soft rim-like hits to bright claps/snares.
>
> **Use:** Snares, rimshots, claps, industrial percussion and layered drum
> transients.
>
> **Details:** TIMBRE = tone, COLOR = noise/snap. Use short envelopes for
> tight hits; increase COLOR for a noisier snare/clap and lower it for a more
> tonal rim/tom-like hit. Layer with the filtered oscillator for full drum
> designs. Engine index 36. <a id="braids 38 wtbl"></a>

### Braids 38 WTBL

> **What:** Wavetable synthesis.
>
> **Effect:** A digital wavetable oscillator with multiple tables. TIMBRE
> sweeps through the selected table and COLOR chooses the table, giving> everything from glassy digital pads to harsh modern leads.
>
> **Use:** Digital pads, evolving leads, plucks, growls and cinematic
> textures; good with slow envelopes/LFOs on TIMBRE.
>
> **Details:** TIMBRE = wavetable sweep, COLOR = wavetable selection. Try long
> TIMBRE sweeps for evolving pads or short TIMBRE attacks for punchy digital
> plucks. Audition COLOR for different base spectra and use filtering to tame
> harsh tables. Engine index 37. <a id="braids 39 wmap"></a>

### Braids 39 WMAP

> **What:** 2D wavetable synthesis on a 16x16 grid.
>
> **Effect:** A two-dimensional wavetable: TIMBRE moves along the X axis and
> COLOR along Y of a 16x16 grid, allowing complex timbre journeys that combine
> two independent motions.
>
> **Use:** Vector-style pads, evolving drones, complex digital leads and sound
> design where two modulation sources should go in different directions.
>
> **Details:** TIMBRE = X position, COLOR = Y position. Modulate TIMBRE and
> COLOR with different sources (e.g. envelope on one, LFO on the other) to
> explore the grid; extreme regions can become noisy or thin, so use
> filtering/short envelopes as needed. Engine index 38. <a id="braids 40 wlin"></a>

### Braids 40 WLIN

> **What:** 1D scan through all wavetables.
>
> **Effect:** A continuous linear scan across the entire wavetable bank. One
> sweep can pass through many different spectra, making it a ready-made
> evolving oscillator.
>
> **Use:** Risers, glitch/sci-fi sweeps, evolving pads and wide-range digital
> leads with a single modulation source.
>
> **Details:** TIMBRE = wavetable sweep, COLOR = interpolation/resolution. A
> slow envelope/LFO on TIMBRE across the whole range creates dramatic spectral
> movement; adjust COLOR for smooth/high-resolution or grittier/low-resolution
> scans. Engine index 39. <a id="braids 41 wtx4"></a>

### Braids 41 WTx4

> **What:** Four-voice paraphonic wavetable chords. KLANG treats the four
> voices as a unison stack.
>
> **Effect:** A four-voice wavetable engine that plays built-in chord
> structures from a single note. TIMBRE selects the wave and COLOR changes the
> chord structure, so a single key produces rich stacked harmonies.
>
> **Use:** Chord stabs, lush pads, arpeggiated chord beds and fat lead layers;
> great with the Poly filter mode and per-voice filtering.
>
> **Details:** TIMBRE = wave selection, COLOR = chord structure. Play single
> notes to audition chord voicings; use slow attack for pads or short
> envelopes for stabs. Filter with moderate resonance and automate COLOR to
> shift harmony. Engine index 40. <a id="braids 42 toy"></a>

### Braids 42 TOY

> **What:** Circuit-bent toy emulation. Mode code `TOY*`.
>
> **Effect:** A deliberately unstable toy-synth model: the clock rate can be
> pushed into squeals and aliasing, while the data-line control introduces
> glitches, stutters and digital artifacts.
>
> **Use:** Lo-fi leads, glitch percussion, 8-bit/noise beds and broken-toy
> textures; excellent with bitcrush-like filter settings and short envelopes.
>
> **Details:** TIMBRE = toy clock rate, COLOR = data-line glitching. Sweep
> TIMBRE for a pitch/aliasing effect and automate or modulate COLOR for
> stuttering glitches. Try low clock rates for slow crushed tones and high
> rates for brighter chirps. Mode code `TOY*`, engine index 16. <a id="braids 43 nois"></a>

### Braids 43 NOIS

> **What:** White noise through a state-variable filter.
>
> **Effect:** White noise fed through a resonant state-variable filter. TIMBRE
> sets resonance and COLOR morphs the response between lowpass and highpass,
> producing wind, sweeps, pitched noise and percussion.
>
> **Use:** Noise sweeps, wind/rain textures, risers, snare/clap layers,
> hi-hats and resonant drone beds.
>
> **Details:** TIMBRE = resonance, COLOR = lowpass/highpass. Sweep COLOR under
> an envelope for filter-noise risers; raise TIMBRE for pitched/whistling
> resonance. Very short amp envelopes turn it into noise percussion. Engine
> index 41. <a id="braids 44 twnq"></a>

### Braids 44 TWNQ

> **What:** White noise through two bandpass filters.
>
> **Effect:** White noise passed through two resonant bandpass filters whose
> spacing is controlled by COLOR. It gives dual-formant, whistling or airy
> resonant noise with a distinct two-peak character.
>
> **Use:** Dual-formant pads, whistling/wind textures, alien voices, resonant
> percussion and sci-fi atmospheres.
>
> **Details:** TIMBRE = resonance, COLOR = filter spacing. Modulate COLOR for
> two moving resonant peaks; try high resonance with wide spacing for
> whistling/organ-like noise or narrow spacing for nasal formants. Use
> envelopes on COLOR for motion. Engine index 42. <a id="braids 45 clkn"></a>

### Braids 45 CLKN

> **What:** Random samples clocked at the main pitch.
>
> **Effect:** A sample-and-hold noise source clocked by the oscillator pitch,
> with TIMBRE controlling periodicity and COLOR quantizing into 2-32 steps. It
> sounds like retro digital noise, sample-hold modulation or a lo-fi DAC.
>
> **Use:** Lo-fi chip textures, sample-and-hold drones, retro game noise,
> metallic/quantized percussion and glitch beds.
>
> **Details:** TIMBRE = periodicity, COLOR = quantization (2-32 steps). Pitch
> the note to set the clock rate; low COLOR values give coarse stepped
> randomness, high values approach smooth noise. Try short amp envelopes for
> glitchy hits and slow pitch changes for timbre sweeps. Engine index 43. <a id="braids 46 clou"></a>

### Braids 46 CLOU

> **What:** Granular cloud of short windowed sine grains.
>
> **Effect:** A cloud of short windowed sine grains: TIMBRE controls
> density/overlap and COLOR controls frequency randomization. Dense settings
> blur into shimmering textures, sparse settings become individual bubbly
> grains.
>
> **Use:** Ambient clouds, glassy textures, shimmering pads, bubbling arps and
> granular sound design.
>
> **Details:** TIMBRE = density/overlap, COLOR = frequency randomization. Use
> long attack/release and modulate TIMBRE slowly for evolving clouds; low
> COLOR gives pitched, tonal grains, high COLOR gives noisy sparkle. Try
> sparse settings with delay/reverb. Engine index 44. <a id="braids 47 prtc"></a>

### Braids 47 PRTC

> **What:** Particle noise from short decaying pings.
>
> **Effect:** Particles of short decaying resonant pings form crackling, dusty
> noise textures. TIMBRE sets density/overlap and COLOR varies frequency
> randomization, ranging from sparse ticks to dense hiss.
>
> **Use:** Dusty percussion, crackle/vinyl-like beds, sparks, granular
> ambience and organic noise textures.
>
> **Details:** TIMBRE = density/overlap, COLOR = frequency randomization.
> Envelope TIMBRE for bursts/swells; low density makes isolated pings, high
> density becomes continuous crackle. Combine with a resonant filter to tune
> the particle body. Engine index 45. <a id="braids 48 qpsk"></a>

### Braids 48 QPSK

> **What:** Audio-rate QPSK data stream.
>
> **Effect:** A QPSK digital modulation stream rendered directly as audio.
> TIMBRE changes the bit rate and COLOR sets an 8-bit value, producing digital
> modulation noise, telemetry-like tones and harsh data distortion.
>
> **Use:** Digital/glitch noise, data-transmission textures, aggressive
> percussion, bitcrushed FX and experimental sound design.
>
> **Details:** TIMBRE = bit rate, COLOR = 8-bit value. Sweep TIMBRE for
> data-rate sweeps/glitch bursts; step COLOR with an envelope or random
> modulation for broken-data variations. Short envelopes and filtering make it
> usable as percussion or a rhythmic noise layer. Engine index 46. <a id="plaits 00 classic va"></a>

### Plaits 00 Classic VA

> **What:** Virtual-analog square and saw pair with hard sync.
>
> **Effect:** A classic two-oscillator virtual-analog voice with a variable
> square and a variable saw, including hard-sync-style interaction. It
> delivers the familiar warm analog core with strong harmonic shaping.
>
> **Use:** Basses, leads, pads, brass and classic synth plucks; a safe
> starting point for analog-style patches.
>
> **Details:** HARMONICS = detuning, TIMBRE = variable square, MORPH =
> variable saw. Keep HARMONICS at 0 for a tight unison; add slight detune for
> thickness. Sweep TIMBRE for hollow square sweeps and MORPH for saw/sync
> bite; the filter does the rest. Plaits engine index 0 (global OSC index 49). <a id="plaits 01 va + vcf"></a>

### Plaits 01 VA + VCF

> **What:** Classic waveshapes through a resonant VA filter.
>
> **Effect:** A virtual-analog variable-shape oscillator with sub oscillator
> feeding a resonant state-variable filter built into the engine. It gives
> subtractive classic tones without reaching for the KLANG filter.
>
> **Use:** Classic subtractive basses, leads, pads and brass; a self-contained
> analog-style synth voice.
>
> **Details:** HARMONICS = resonance & response, TIMBRE = filter cutoff, MORPH =
> waveform & sub. Sweep TIMBRE with an envelope or LFO for built-in filter
> sweeps; raise HARMONICS for resonance and use MORPH for waveform and sub mix.
> AUX adds the soft-clipped high-pass output. Plaits engine index 16 (global OSC index 65). <a id="plaits 02 waveshaping"></a>

### Plaits 02 Waveshaping

> **What:** Asymmetric triangle through a waveshaper and wavefolder.
>
> **Effect:** An asymmetric triangle wave shaped by a waveshaper and
> wavefolder. Low settings stay warm and vocal; higher settings fold into
> bright, biting, brass-like or distorted tones.
>
> **Use:** Folded basses, brass/reed leads, aggressive plucks and bright
> analog-style leads.
>
> **Details:** HARMONICS = waveshaper waveform, TIMBRE = wavefolder amount,
> MORPH = waveform asymmetry. Start with low TIMBRE for warm tones, push it
> under an envelope for growl; adjust MORPH for even/odd harmonic balance and
> HARMONICS for the shaper flavour. Plaits engine index 1 (global OSC index 50). <a id="plaits 03 swarm"></a>

### Plaits 03 Swarm

> **What:** A swarm of eight enveloped sawtooth waves. KLANG treats the eight
> voices as a unison stack.
>
> **Effect:** Eight independently enveloped sawtooth waves forming a rich,
> shifting swarm. Pitch randomization, density and overlap move it from an
> ensemble to a dense microtonal cloud.
>
> **Use:** Supersaw pads, string ensembles, shimmering clusters, cinematic
> drones and thick leads.
>
> **Details:** HARMONICS = pitch randomization, TIMBRE = density, MORPH =
> duration/overlap. Keep HARMONICS low for a warm ensemble, raise it for
> detuned clusters; increase MORPH for sustained overlapping waves. Slow
> modulation of HARMONICS gives lush movement. Plaits engine index 8 (global OSC index 57). <a id="plaits 04 acid"></a>

### Plaits 04 Acid

> **What:** Saw-to-pulse ladder acid bassline voice.
>
> **Effect:** A TB-303-shaped bassline voice: one saw/pulse oscillator into a
> four-pole ladder and a diode-style clipper. It carries no envelope of its
> own; the cutoff sweep arrives summed into MORPH.
>
> **Use:** Acid basslines, rubbery leads and squelchy stabs.
>
> **Details:** HARMONICS = resonance, TIMBRE = drive, MORPH = cutoff. Envelope
> or modulate MORPH for the classic acid sweep; raise HARMONICS for throaty
> resonance and TIMBRE for drive. Renders a native stereo pair automatically.
> Plaits engine index 53 (global OSC index 102). <a id="plaits 05 2-op fm"></a>

### Plaits 05 2-Op FM

> **What:** Two sine oscillators phase-modulating each other.
>
> **Effect:** A two-operator FM engine with ratio, modulation index and
> feedback. It covers mellow electric-piano/bell tones as well as metallic,
> noisy digital timbres.
>
> **Use:** FM bells, electric pianos, digital basses, metallic plucks and
> bright leads.
>
> **Details:** HARMONICS = ratio, TIMBRE = modulation index, MORPH = feedback.
> Try integer ratios for harmonic tones and non-integer ratios for
> bells/metallic sounds; envelope TIMBRE for classic FM plucks. Keep MORPH low
> for clean FM, raise it for grit and noise. Plaits engine index 2 (global OSC index 51). <a id="plaits 06 phase distortion"></a>

### Plaits 06 Phase Distortion

> **What:** Casio-style phase distortion and modulation.
>
> **Effect:** A phase-distortion and phase-modulation engine using an
> asymmetric triangle as the modulator. It produces CZ-style bright, vocal and
> glassy tones, from mellow synth keys to squeaky resonances.
>
> **Use:** CZ-style synth plucks, digital keys, bright leads and pads, vocal
> resonances.
>
> **Details:** HARMONICS = modulator ratio, TIMBRE = distortion amount, MORPH =
> asymmetry. Envelope TIMBRE for bright attacks; sweep HARMONICS for ratio-based
> timbre shifts and adjust MORPH for bright vs. hollow spectra. AUX adds the
> free-running phase-modulation voice. Plaits engine index 17 (global OSC index 66). <a id="plaits 07 6-op fm bank a"></a>

### Plaits 07 6-Op FM Bank A

> **What:** DX7-compatible 6-op FM, basses and synths.
>
> **Effect:** A six-operator FM synth playing DX7-compatible patches from bank
> A. A selected patch is shaped by brightness and envelope time, covering
> classic FM basses and synth tones.
>
> **Use:** FM basses, synth leads, digital keys and DX-style plucks.
>
> **Details:** HARMONICS = preset, TIMBRE = brightness, MORPH = envelope time.
> Step through patches with HARMONICS; envelope TIMBRE for classic FM
> brightness decays and adjust MORPH for shorter or longer envelopes. Plaits
> engine index 18 (global OSC index 67). <a id="plaits 08 6-op fm bank b"></a>

### Plaits 08 6-Op FM Bank B

> **What:** DX7-compatible 6-op FM, keys, strings, percussion.
>
> **Effect:** A six-operator FM synth playing DX7-compatible patches from bank
> B. Brightness and envelope time shape electric pianos, bells, strings and
> metallic percussion.
>
> **Use:** Electric pianos, FM bells, strings, metallic percussion and bright
> digital keys.
>
> **Details:** HARMONICS = preset, TIMBRE = brightness, MORPH = envelope time.
> Step through patches with HARMONICS; use short MORPH values for plucked keys
> and percussion and longer ones for pads and strings. Plaits engine index 19
> (global OSC index 68). <a id="plaits 09 6-op fm bank c"></a>

### Plaits 09 6-Op FM Bank C

> **What:** DX7-compatible 6-op FM, organs, pads, brass.
>
> **Effect:** A six-operator FM synth playing DX7-compatible patches from bank
> C. Brightness and envelope time shape organs, pads, brass and mellow FM
> tones.
>
> **Use:** FM organs, pads, brass and soft electric-piano layers.
>
> **Details:** HARMONICS = preset, TIMBRE = brightness, MORPH = envelope time.
> Step through patches with HARMONICS; use a slow attack for organ/pad patches
> and raise TIMBRE for bright FM brass. Plaits engine index 20 (global OSC index 69). <a id="plaits 10 spectral spiral"></a>

### Plaits 10 Spectral Spiral

> **What:** Complex delay loop frequency-shifts harmonics.
>
> **Effect:** A complex frequency-shift feedback loop recirculates a source
> through a delay. Source richness, shift/loop and feedback create spiralling,
> inharmonic and shimmering spectra.
>
> **Use:** Inharmonic shimmer, metallic drones and evolving spectral textures.
>
> **Details:** HARMONICS = source richness, TIMBRE = shift & loop, MORPH =
> feedback. Modulate TIMBRE for shifting sideband motion; keep MORPH low for
> clean tones and raise it for dense feedback cascades. AUX adds the quadrature
> counter-shift projection. Plaits engine index 38 (global OSC index 87). <a id="plaits 11 harmonic"></a>

### Plaits 11 Harmonic

> **What:** Additive mix of harmonically related sine waves.
>
> **Effect:** An additive engine mixing harmonically related sines into a
> series of bumps. It gives organ-like, bell-like and evolving spectra with
> smooth harmonic movement.
>
> **Use:** Organ chords, additive pads, bell plucks and evolving harmonic
> textures.
>
> **Details:** HARMONICS = number of bumps, TIMBRE = index, MORPH = bump
> shape. Sweep TIMBRE slowly for shifting additive spectra; use MORPH to shape
> the bumps from soft/rounded to sharper/metallic. Try short TIMBRE envelopes
> for additive plucks. Plaits engine index 4 (global OSC index 53). <a id="plaits 12 phase weave"></a>

### Plaits 12 Phase Weave

> **What:** Four harmonic voices weave moving cancellations.
>
> **Effect:** Four harmonic voices with drifting phase offsets create moving
> comb cancellations. Constellation geometry, phase spread and cancellation
> sweep shape the spectrum.
>
> **Use:** Evolving phasey pads, hollow leads, vocoder-like tones and
> motion-rich textures.
>
> **Details:** HARMONICS = constellation, TIMBRE = phase spread, MORPH =
> cancellation. Renders a native stereo pair automatically (the four voices
> are panned across the field). Plaits engine index 32 (global OSC index 81). <a id="plaits 13 sideband bank"></a>

### Plaits 13 Sideband Bank

> **What:** Finite summation sideband ladders.
>
> **Effect:** A finite discrete-summation-formula sideband generator: partial
> spacing, rolloff and partial count stack upper and lower sideband ladders
> around the played pitch.
>
> **Use:** Metallic and bell-like spectra, FM-like digital tones and sharp
> partial stacks.
>
> **Details:** HARMONICS = partial spacing, TIMBRE = rolloff, MORPH = partial
> count. Renders a native stereo pair automatically (left favours the upper
> bank, right the lower bank). Plaits engine index 33 (global OSC index 82). <a id="plaits 14 undertow"></a>

### Plaits 14 Undertow

> **What:** Six integer undertones on a warped divider lattice.
>
> **Effect:** Six integer undertones and a pitch anchor drawn from a
> registration on a warped divider lattice, producing subharmonic, growling
> and organ-like mixtures.
>
> **Use:** Subharmonic basses, growling drones, organ-like mixtures and
> metallic low tones.
>
> **Details:** HARMONICS = registration, TIMBRE = wave colour, MORPH = anchor
> balance. Renders a native stereo pair automatically (the anchor and the
> deepest undertone stay centred, the midrange undertones spread widest).
> Plaits engine index 34 (global OSC index 83). <a id="plaits 15 phase flock"></a>

### Plaits 15 Phase Flock

> **What:** Four coupled voices, a supersaw that locks.
>
> **Effect:** Four band-limited voices detuned like a supersaw pull on each
> other through a mean-field coupling. Unlocked they form a detuned chorus;
> locked they collapse into one focused wave.
>
> **Use:** Supersaw pads and leads with sync-like locking and
> ensemble-to-solo sweeps.
>
> **Details:** HARMONICS = spread, TIMBRE = coupling, MORPH = cluster order.
> Renders a native stereo pair automatically; as the voices lock, the stereo
> image collapses toward mono. Plaits engine index 36 (global OSC index 85). <a id="plaits 16 wavetable"></a>

### Plaits 16 Wavetable

> **What:** Four banks of 8x8 waveforms, with or without interpolation.
>
> **Effect:** A wavetable engine with four banks of 8x8 waveforms. It can be
> clean and glassy or raw and gritty depending on bank, interpolation and
> where you move through the grid.
>
> **Use:** Evolving pads, digital plucks, modern leads, growls and textural
> wavetable sweeps.
>
> **Details:** HARMONICS = bank selection, TIMBRE = row, MORPH = column. Try a
> slow envelope/LFO on TIMBRE or MORPH for evolving tones; switch banks for
> different spectral families. Interpolation mode changes smooth vs crunchy
> character. Plaits engine index 5 (global OSC index 54). <a id="plaits 17 wave terrain"></a>

### Plaits 17 Wave Terrain

> **What:** 2D wave-terrain scan across eight terrains.
>
> **Effect:** A two-dimensional terrain function evaluated along a closed
> elliptical path. Terrain choice, path radius and path offset determine the
> wave, yielding organic, slowly evolving tones between harmonic and
> inharmonic.
>
> **Use:** Evolving pads, curious leads, textural sweeps and experimental sound
> design.
>
> **Details:** HARMONICS = terrain, TIMBRE = path radius, MORPH = path offset.
> Modulate TIMBRE and MORPH slowly for drifting motion; keep the path small for
> clearer pitches and widen it for dense, noisy terrain. AUX adds the alternate
> Sine(y+z) projection. Plaits engine index 21 (global OSC index 70). <a id="plaits 18 wavetable diatonic chord"></a>

### Plaits 18 Wavetable Diatonic Chord

> **What:** Diatonic chords over the WTCH scan.
>
> **Effect:** Diatonic chords stacked in scale degrees, rendered with
> wavetable oscillators so MORPH scans the wavetable.
>
> **Use:** Evolving diatonic chord pads, digital plucks and wavetable chord
> sweeps.
>
> **Details:** HARMONICS = chord, TIMBRE = spread, MORPH = wavetable. AUX adds
> the root voice. Plaits engine index 48 (global OSC index 97). <a id="plaits 19 wavetable scale stack"></a>

### Plaits 19 Wavetable Scale Stack

> **What:** Scale stack over the WTx6 scan.
>
> **Effect:** The five-voice scale stack rendered with wavetable oscillators,
> with MORPH scanning the wavetable.
>
> **Use:** Evolving diatonic stacks, wavetable pads and digital plucks.
>
> **Details:** HARMONICS = span, TIMBRE = spread, MORPH = wavetable. AUX adds
> the root voice. Plaits engine index 49 (global OSC index 98). <a id="plaits 20 chords"></a>

### Plaits 20 Chords

> **What:** Four-note chords from VA or wavetable oscillators. KLANG treats
> the four chord voices as a unison stack.
>
> **Effect:** A chord engine that generates four-note chords from a single
> played note, using either virtual-analog or wavetable oscillators. Inversion
> and waveform selection change voicing and brightness.
>
> **Use:** Chord stabs, lush pads, arpeggiated chord beds and wide polyphonic
> layers without playing full chords.
>
> **Details:** HARMONICS = chord shape, TIMBRE = inversion, MORPH = waveform.
> Play single notes to audition voicings; use slow attack for pads and short
> envelopes for stabs. Combine with HARMONICS/TIMBRE modulation for evolving
> harmony, and filter to control the added density. Plaits engine index 6
> (global OSC index 55). <a id="plaits 21 string machine"></a>

### Plaits 21 String Machine

> **What:** Divide-down string machine with stereo ensemble.
>
> **Effect:** A divide-down string synth with chord registration, chorus/filter
> section and waveform choice. It produces the lush, warm ensemble pads of
> classic string machines.
>
> **Use:** String pads, 70s/80s ensemble chords, warm analog pads and synth
> strings.
>
> **Details:** HARMONICS = chord, TIMBRE = chorus & filter, MORPH = waveform.
> Play single notes to trigger the chord registration; raise TIMBRE for a
> wider, slower chorus and filter movement. Renders a native stereo pair
> automatically (voices 1 & 3 vs 2 & 4). Plaits engine index 22 (global OSC index 71). <a id="plaits 22 chiptune"></a>

### Plaits 22 Chiptune

> **What:** Square voices for chords or clocked arpeggios.
>
> **Effect:** NES-style square voices play a chord or a clocked arpeggio, with
> pulse width shaping the tone. It delivers classic 8-bit chiptune harmony and
> arpeggios.
>
> **Use:** Chip leads, clocked arpeggios, chord stabs and retro game sounds.
>
> **Details:** HARMONICS = chord, TIMBRE = arpeggio / inversion, MORPH = pulse
> width. AUX adds the NES triangle bass. Plaits engine index 23 (global OSC index 72). <a id="plaits 23 helix"></a>

### Plaits 23 Helix

> **What:** Chord gliding endlessly round a Shepard helix.
>
> **Effect:** A chord voiced across four octaves glides endlessly around a
> Shepard helix, rising or falling forever while wrapping seamlessly. Wave
> selection sets the timbre.
>
> **Use:** Endless risers and falling pads, infinite glissandi and dreamy chord
> beds.
>
> **Details:** HARMONICS = chord, TIMBRE = glide, MORPH = wave. TIMBRE is a
> bipolar glide around centre (still); around 1.4 octaves/sec at the extremes.
> Renders a native stereo pair automatically. Plaits engine index 41 (global OSC index 90). <a id="plaits 24 diatonic chord"></a>

### Plaits 24 Diatonic Chord

> **What:** Chords stacked in scale degrees.
>
> **Effect:** A chord built by stacking scale degrees above the played note,
> so its quality follows the scale (a tonic gives a major seventh, the sixth a
> minor seventh) with a choice of classical waveforms.
>
> **Use:** Diatonic chord stabs, pads and arps that stay in key across the
> keyboard.
>
> **Details:** HARMONICS = chord, TIMBRE = spread, MORPH = waveform. TIMBRE
> opens the voicing from close position to spread over two or three octaves.
> AUX adds the chord root voice. Plaits engine index 46 (global OSC index 95). <a id="plaits 25 scale stack"></a>

### Plaits 25 Scale Stack

> **What:** Five voices spaced by scale degrees.
>
> **Effect:** Five oscillators starting at the played note and spaced an equal
> number of scale degrees apart, sweeping from a unison cluster out through
> stacked seconds, thirds, fourths and beyond, always within the scale.
>
> **Use:** In-scale clusters, stacked chords, shimmering diatonic pads and
> plucks.
>
> **Details:** HARMONICS = span, TIMBRE = spread, MORPH = waveform. Wide spans
> are diatonic chords rather than clusters; voices that run out of range are
> muted, so the stack thins at the top. AUX adds the root voice. Plaits engine
> index 47 (global OSC index 96). <a id="plaits 26 supersaw chords"></a>

### Plaits 26 Supersaw Chords

> **What:** Chords on unevenly detuned saw stacks.
>
> **Effect:** The chord bank drives up to three detuned band-limited saws per
> chord tone in root position, from a tight single-timbre stack to a wide
> supersaw.
>
> **Use:** Supersaw chord pads, trance stabs and wide chord beds.
>
> **Details:** HARMONICS = chord, TIMBRE = drive, MORPH = detune spread. Drive
> (TIMBRE) pushes the mix into a soft limiter; MORPH spreads the detune, so the
> first part of its travel covers small detunes. Renders a native stereo pair
> automatically (ranks below the centre go left, above go right). Plaits engine
> index 57 (global OSC index 106). <a id="plaits 27 bubbletime"></a>

### Plaits 27 BubbleTime

> **What:** Bubbly point-process chord plucks and arps.
>
> **Effect:** A point-process synthesizer: events spaced by spacing statistics
> ping resonators tuned to chord tones, making bubbly plucks, rolling arps and
> rhythmic chords.
>
> **Use:** Bubbling/popcorn arps, generative plucks, pointillistic percussion
> and rhythmic textures.
>
> **Details:** HARMONICS = rigidity, TIMBRE = tempo / char, MORPH = wrap.
> HARMONICS moves from rigid ostinati to Poisson free melody; MORPH's lower
> half steps the wrap modulus (polymeter pattern and harmony) and its upper
> half sets the base-tone interval. Renders a native stereo pair automatically.
> Plaits engine index 54 (global OSC index 103). <a id="plaits 28 formant"></a>

### Plaits 28 Formant

> **What:** Granular formant oscillator from windowed sine segments.
>
> **Effect:** A granular formant oscillator made from windowed sine segments.
> It produces vocal, breathy and vowel-like tones with a glassy granular edge
> when pushed.
>
> **Use:** Vocal/choir pads, talking leads, formant arps and glassy resonant
> textures.
>
> **Details:** HARMONICS = ratio, TIMBRE = formant frequency, MORPH =
> width/shape. Modulate TIMBRE with an LFO or envelope for vowel movement;
> adjust MORPH to move between narrow vocal peaks and wider, noisier grains.
> Chords work well with slow attacks. Plaits engine index 3 (global OSC index 52). <a id="plaits 29 speech"></a>

### Plaits 29 Speech

> **What:** Formant, SAM and LPC speech synthesis.
>
> **Effect:** Three speech-synthesis approaches in one mode: formant speech,
> SAM-style speech and LPC speech. It can produce robotic vowels, synthetic
> talk and lo-fi speech-like phrases.
>
> **Use:** Robot voices, talking pads/leads, vocal FX, retro speech and
> experimental formant textures.
>
> **Details:** HARMONICS = Formants/SAM/LPC, TIMBRE = species, MORPH =
> phoneme/word. Scan MORPH to find vowels/phonemes or words; modulate it
> slowly with an LFO/envelope for speech-like movement. Use HARMONICS to
> choose the engine's character and TIMBRE to change the speaker. Plaits
> engine index 7 (global OSC index 56). <a id="plaits 30 natural speech"></a>

### Plaits 30 Natural Speech

> **What:** Spoken words through a reshapable vocal tract.
>
> **Effect:** WORLD-analyzed speech resynthesis: recorded words are decoded
> through a lattice vocal-tract model with mixed excitation, keeping spoken
> phrases natural while the tract can be reshaped.
>
> **Use:** Spoken vocal stabs, robotic or alien voices, speech textures and
> vocal FX.
>
> **Details:** HARMONICS = word bank, TIMBRE = vocal tract, MORPH = word. Step
> MORPH through the words of a bank and use TIMBRE to resize the vocal tract;
> slow attacks blur word onsets. Renders a native stereo pair automatically.
> Plaits engine index 24 (global OSC index 73). <a id="plaits 31 freshets formant"></a>

### Plaits 31 Freshets Formant

> **What:** Formant voice.
>
> **Effect:** A Serge-style formant oscillator ported from the Freshets fork
> of the Tides 2 firmware: a driver oscillator excites a formant transfer
> curve, giving vocal, hollow and resonant tones.
>
> **Use:** Vocal/formant pads, talky leads, hollow basses and resonant sweeps.
>
> **Details:** HARMONICS = ratio, TIMBRE = smoothness, MORPH = slope.
> HARMONICS sets the formant ratio around a detented unison; below noon TIMBRE
> closes a lowpass on the main output, above noon it opens a wavefolder; MORPH
> sets the envelope's attack/decay balance. Renders a native stereo pair
> automatically. Plaits engine index 52 (global OSC index 101). <a id="plaits 32 string"></a>

### Plaits 32 String

> **What:** Inharmonic string model with a filtered noise exciter.
>
> **Effect:** A physical-model string driven by filtered noise: inharmonicity,
> brightness and decay controls give plucked/bowed strings, metallic
> resonances and long feedback-like tails.
>
> **Use:** Plucked and bowed strings, metallic drones, resonant pads, harps
> and physical-model textures.
>
> **Details:** HARMONICS = inharmonicity, TIMBRE = brightness, MORPH = decay.
> Use short notes for plucks and longer MORPH values for ringing strings;
> raise HARMONICS for bell-like/metallic color. Modulate TIMBRE for pluck/bow
> dynamics. Plaits engine index 11 (global OSC index 60). <a id="plaits 33 modal"></a>

### Plaits 33 Modal

> **What:** Modal resonator bank with material selection.
>
> **Effect:** A modal resonator bank with selectable material families. It
> produces struck/plucked resonant tones like bells, mallets, woodblocks,
> glass and metal depending on the material and decay.
>
> **Use:** Mallets, marimba, bells, gongs, woodblocks, metallic percussion and
> tonal pads.
>
> **Details:** HARMONICS = material, TIMBRE = density, MORPH = decay. Pick a
> material with HARMONICS, then shape brightness/density with TIMBRE. Long
> MORPH decays turn short notes into ringing pads; short decays and envelope
> triggers give crisp percussion. Plaits engine index 12 (global OSC index 61). <a id="plaits 34 scanned"></a>

### Plaits 34 Scanned

> **What:** Scan a slowly evolving mass-network string.
>
> **Effect:** Scanned synthesis: a 64-mass circular spring string is read out at
> the note's pitch. Structure, scan path and wavefold shape it from soft struck
> tones to moving, folded timbres.
>
> **Use:** Evolving physical-style tones, plucked and bowed textures, moving
> pads and resonant sweeps.
>
> **Details:** HARMONICS = structure, TIMBRE = scan path, MORPH = wavefold. The
> left half of MORPH sets how long the string rings; the right half adds
> stiffening nonlinearity and sine wavefolding. Renders a native stereo pair
> automatically (two pickups a quarter of the scan span apart). Plaits engine
> index 27 (global OSC index 76). <a id="plaits 35 reed pipe"></a>

### Plaits 35 Reed Pipe

> **What:** Nonlinear reed and fractional-delay bore.
>
> **Effect:** A lightweight nonlinear reed drives a fractional-delay bore
> waveguide, giving woody, reedy and brass-like sustained tones with a
> breath-driven attack.
>
> **Use:** Reed and wind textures, drones, folk-like leads and pipe sounds.
>
> **Details:** HARMONICS = bore pickup, TIMBRE = breath pressure, MORPH = reed
> stiffness. The model is silent below the oscillation threshold, so breath
> pressure (TIMBRE) has to be high enough to start the note. Renders a native
> stereo pair automatically (a second pickup mirrored down the bore). Plaits
> engine index 35 (global OSC index 84). <a id="plaits 36 brass"></a>

### Plaits 36 Brass

> **What:** Lip-reed brass model with bell and buzz.
>
> **Effect:** A lip-reed brass model: an outward-striking valve drives a
> waveguide bore with bell radiation. It sustains like real brass, with the
> bugle partial series and lipping between them.
>
> **Use:** Brass leads, brass stabs, warm horn-like pads and low brass basses.
>
> **Details:** HARMONICS = lip, TIMBRE = breath, MORPH = bell. HARMONICS steps
> through partials (unison, fifth, octave, tenth, twelfth); raise TIMBRE for
> more pressure and use MORPH to open the bell. AUX adds the valve flow. Plaits
> engine index 40 (global OSC index 89). <a id="plaits 37 string (stereo)"></a>

### Plaits 37 String (stereo)

> **What:** Inharmonic string model with three strings panned left, center and
> right.
>
> **Effect:** Stereo variant of the original String engine: the three strings
> are panned to fixed left, center and right positions with equal-power gains,
> and the raw exciter is not sent to AUX. With several triggers the three
> strings light up across the stereo field.
>
> **Use:** Wide plucked and bowed strings, metallic resonances, resonant pads
> and physical-model textures where the original String model should stay
> anchored in the centre.
>
> **Details:** HARMONICS = inharmonicity, TIMBRE = brightness, MORPH = decay.
> Renders a native stereo pair automatically; AUX OSC is not available on this
> model (use the original String model, master index 11, for the mono sum plus raw
> exciter on AUX). Plaits engine index 58 reuses the stock String engine
> (internal engine 19); global OSC index 107. <a id="plaits 38 bass drum"></a>

### Plaits 38 Bass Drum

> **What:** Analog bass drum model from classic drum machines.
>
> **Effect:** An analog-style bass drum model with attack/drive, brightness
> and decay controls. It delivers punchy kicks, deep 808/909-style booms and
> saturated dance-drum bodies.
>
> **Use:** Kicks, sub booms, techno/house drums and layered kick/bass patches.
>
> **Details:** HARMONICS = attack/drive, TIMBRE = brightness, MORPH = decay.
> This is a percussive model: play short notes/envelopes so the trigger fires
> the drum. Increase HARMONICS for more aggressive drive, shorten MORPH for
> tight kicks and lengthen it for sub booms. Plaits engine index 13 (global OSC index 62). <a id="plaits 39 snare"></a>

### Plaits 39 Snare

> **What:** Analog snare drum with shell modes and filtered noise.
>
> **Effect:** An analog snare model combining shell resonances with filtered
> noise. Tone/noise balance, shell modes and decay shape it from tight snares
> to claps and metallic percussion.
>
> **Use:** Snares, claps, rim-like hits, industrial percussion and layered
> transients.
>
> **Details:** HARMONICS = tone/noise, TIMBRE = modes, MORPH = decay. Trigger
> with short envelopes; lower HARMONICS for a tonal snare/tom and raise it for
> noisy claps/snares. Sweep TIMBRE for different shell modes and use MORPH for
> tight vs roomy tails. Plaits engine index 14 (global OSC index 63). <a id="plaits 40 hi-hat"></a>

### Plaits 40 Hi-Hat

> **What:** Metallic square cluster and clocked noise through an HPF.
>
> **Effect:** A metallic cluster of square waves plus clocked noise through a
> high-pass filter. It produces hats, cymbals, metallic ticks and noisy
> shakers with short envelopes.
>
> **Use:** Closed/open hi-hats, cymbals, metallic percussion, shakers and
> glitchy ticks.
>
> **Details:** HARMONICS = metal/noise, TIMBRE = high pass, MORPH = decay. Use
> very short envelopes for closed hats and longer MORPH for open hats/cymbals.
> Move HARMONICS toward noise for shaker-like texture and toward metal for
> ringing hats; sweep TIMBRE to brighten/thin. Plaits engine index 15 (global OSC index 64). <a id="plaits 41 shakers"></a>

### Plaits 41 Shakers

> **What:** Sixteen PhISEM shaken and scraped instruments.
>
> **Effect:** Physically informed stochastic event modeling: sixteen
> recognisable shaken, scraped and ratcheted instruments (maraca, guiro and
> more) built from shake energy and collision statistics.
>
> **Use:** Shakers, maracas, guiro/ratchet textures, rattles and acoustic
> percussion beds; the played note transposes or resizes the instrument.
>
> **Details:** HARMONICS = instrument, TIMBRE = shake, MORPH = decay. AUX adds
> the bare collision train before any resonance. Plaits engine index 39
> (global OSC index 88). <a id="plaits 42 skins"></a>

### Plaits 42 Skins

> **What:** Struck membrane modes with pitch dive.
>
> **Effect:** Modal membrane percussion with a position-dependent strike: a
> struck skin whose modes ring and pitch-dive, the acoustic counterpart to the
> analog drums.
>
> **Use:** Tuned hand drums, toms, membrane hits, mallets and percussive
> accents.
>
> **Details:** HARMONICS = membrane, TIMBRE = strike, MORPH = damping. Play
> short notes so the strike fires; raise MORPH for longer ringing membranes.
> Renders a native stereo pair automatically. Plaits engine index 42 (global OSC index 91). <a id="plaits 43 circuit zaps"></a>

### Plaits 43 Circuit Zaps

> **What:** Falling-pitch ring-modulated electric zaps.
>
> **Effect:** Falling-pitch electronic percussion with crossed and
> ring-modulated topologies, from clean swept sines to crunchy electric zaps.
>
> **Use:** Laser/zap percussion, synthetic toms, sci-fi hits and FX.
>
> **Details:** HARMONICS = topology, TIMBRE = dive, MORPH = tail. Play short
> notes so the zap fires; widen MORPH for longer tails. Renders a native stereo
> pair automatically. Plaits engine index 43 (global OSC index 92). <a id="plaits 44 metalwork"></a>

### Plaits 44 Metalwork

> **What:** Struck metal families with controllable beating.
>
> **Effect:** Struck metal families with controllable beating: metallic bars,
> plates and objects ringing with subtle detune between partial pairs.
>
> **Use:** Mallets, metallic percussion, bells, clangorous pads and industrial
> hits.
>
> **Details:** HARMONICS = object, TIMBRE = hardness, MORPH = damping. Play
> short notes so the strike fires. Renders a native stereo pair automatically.
> Plaits engine index 44 (global OSC index 93). <a id="plaits 45 analog clap"></a>

### Plaits 45 Analog Clap

> **What:** 808-style multi-hand clap and room tail.
>
> **Effect:** A burst of gated noise through a wide band in the shape of the
> TR-808 handclap: several fast slaps and a longer tail standing in for the
> room.
>
> **Use:** Claps, snaps, handclap layers and snare/clap hybrids.
>
> **Details:** HARMONICS = hands, TIMBRE = tone, MORPH = room. HARMONICS is the
> number of hands; TIMBRE widens or narrows the noise band around a fixed
> centre and MORPH sets the room tail. Play short notes so the clap fires.
> Renders a native stereo pair automatically. Plaits engine index 50 (global OSC index 99). <a id="plaits 46 analog percussion"></a>

### Plaits 46 Analog Percussion

> **What:** 808 toms, congas, rimshot, claves, cowbell.
>
> **Effect:** TR-808-style tuned percussion from two decaying sine modes and a
> noise click: toms, congas, rimshot, claves and cowbell form one pitch/decay
> plane.
>
> **Use:** Analog toms, congas, rimshots, claves, cowbells and percussion
> accents.
>
> **Details:** HARMONICS = click, TIMBRE = material, MORPH = decay. Play short
> notes to fire the drum; MORPH sets the length of the decay. Renders a native
> stereo pair automatically. Plaits engine index 51 (global OSC index 100). <a id="plaits 47 noise"></a>

### Plaits 47 Noise

> **What:** Variable-clock white noise through a resonant filter.
>
> **Effect:** White noise running through a resonant filter with a variable
> clock rate. It gives pitched noise, wind, risers and resonant sweeps, from
> soft air to screaming resonance.
>
> **Use:** Wind/rain textures, risers, noise percussion, resonant beds and
> sci-fi atmospheres.
>
> **Details:** HARMONICS = LP/BP/HP, TIMBRE = clock frequency, MORPH =
> resonance. Sweep TIMBRE with an envelope for noise risers/sweeps; raise
> MORPH for pitched resonance. Choose LP for weight, BP for vocal/windy focus,
> HP for airy/thin textures. Plaits engine index 9 (global OSC index 58). <a id="plaits 48 particle"></a>

### Plaits 48 Particle

> **What:** Dust noise through all-pass or band-pass filter networks.
>
> **Effect:** A granular particle-noise engine where dust-like impulses excite
> all-pass or band-pass filter networks. It creates crackles, sparkles, dusty
> textures and sparse resonant ticks.
>
> **Use:** Ambient crackle beds, sparse percussion, granular dust, shimmering
> FX and organic noise.
>
> **Details:** HARMONICS = frequency randomization, TIMBRE = particle density,
> MORPH = filter type. Envelope TIMBRE for bursts and swells; low density
> gives isolated ticks, high density turns into dense crackle. Raise HARMONICS
> for bright/random sparks or lower it for tonal pings. Plaits engine index 10
> (global OSC index 59). <a id="plaits 49 glisson"></a>

### Plaits 49 Glisson

> **What:** Grains trace random up/down pitch glides.
>
> **Effect:** Glisson/granular chirp synthesis: grains glide along individual
> pitch trajectories and are scattered in pitch and direction, giving
> glissando-like sweeps and chirping grain clouds.
>
> **Use:** Expressive glissando textures, chirping pads, vocal-like sweeps and
> granular clouds.
>
> **Details:** HARMONICS = scatter, TIMBRE = grains, MORPH = direction. Renders
> a native stereo pair automatically; the grains also sweep the stereo field
> as they sweep pitch. Plaits engine index 25 (global OSC index 74). <a id="plaits 50 pulsar"></a>

### Plaits 50 Pulsar

> **What:** Windowed tone bursts, from clicks to forms.
>
> **Effect:** Pulsar synthesis: a pulsaret train forms cluster windows around a
> formant carrier, from individual clicks through buzzy tones to formant-like
> forms.
>
> **Use:** Formant percussion, glitchy pulses, pulse-train leads and resonant
> hits.
>
> **Details:** HARMONICS = formant, TIMBRE = pulse width, MORPH = clusters.
> Short envelopes turn it into percussion; longer notes reveal its formant
> carrier. AUX adds the complementary phase-offset pulse train. Plaits engine
> index 28 (global OSC index 77). <a id="plaits 51 gendy"></a>

### Plaits 51 GENDY

> **What:** Waveform rewritten by random walks.
>
> **Effect:** Dynamic stochastic synthesis: a closed string of breakpoints
> random-walks in amplitude and duration once per cycle. It ranges from
> sliding, breathy tones to gritty, unstable waveforms.
>
> **Use:** Unstable drone textures, evolving experimental tones, gritty leads
> and sound design.
>
> **Details:** HARMONICS = breakpoints, TIMBRE = amplitude walk, MORPH =
> duration walk. Each trigger rerolls the whole wave; low walk depths keep it
> tonal, high settings turn it into noise. Renders a native stereo pair
> automatically (the right channel reads the breakpoint set half a cycle
> later). Plaits engine index 26 (global OSC index 75). <a id="plaits 52 loopback"></a>

### Plaits 52 Loopback

> **What:** Feedback-AM loop with recursive sidebands.
>
> **Effect:** A normalized feedback amplitude-modulation loop whose recursion
> builds sidebands. Feedback ratio, recursion depth and delay topology create
> metallic, ringing and shifting spectra.
>
> **Use:** Metallic tones, feedback-like drones, digital sideband textures and
> experimental leads.
>
> **Details:** HARMONICS = feedback ratio, TIMBRE = recursion depth, MORPH =
> delay topology. Renders a native stereo pair automatically (the main body and
> the sidebands are panned apart). Plaits engine index 29 (global OSC index 78). <a id="plaits 53 lockstep"></a>

### Plaits 53 Lockstep

> **What:** Audible PLL hunting and locking ratios.
>
> **Effect:** An internal phase-locked loop: a follower oscillator hunts for and
> locks onto the played ratio, making the pull, beating and lock transient
> audible.
>
> **Use:** Unstable/gliding textures, locking and unlocking drones and
> feedback-style sound design.
>
> **Details:** HARMONICS = lock ratio, TIMBRE = pull, MORPH = detector. Renders
> a native stereo pair automatically (the two channels are the two locked
> oscillators, spreading on non-integer ratios and converging at lock). Plaits
> engine index 30 (global OSC index 79). <a id="plaits 54 tapfield"></a>

### Plaits 54 Tapfield

> **What:** Galois feedback registers as binary wavefields.
>
> **Effect:** Pitch-clocked binary feedback (LFSR) synthesis: register topology,
> tap decoding and corruption turn a shift register into raw digital
> waveforms.
>
> **Use:** Digital noise textures, lo-fi sounds, harsh digital leads and
> experimental percussion.
>
> **Details:** HARMONICS = register, TIMBRE = bit decoding, MORPH = corruption.
> Renders a native stereo pair automatically (the right channel reads the taps
> in reversed order). Plaits engine index 31 (global OSC index 80). <a id="plaits 55 rulefield"></a>

### Plaits 55 Rulefield

> **What:** Cellular-automaton generations as wavecycles.
>
> **Effect:** A one-dimensional cellular-automaton row is read around a ring as
> a wavecycle. Rule, cells-to-edges blend and evolution rate produce digital,
> evolving timbres.
>
> **Use:** Digital textures, glitchy drones and evolving sound design.
>
> **Details:** HARMONICS = CA rule, TIMBRE = cells to edges, MORPH = evolution
> rate. Renders a native stereo pair automatically (the right channel reads the
> row at the antipodal phase). Plaits engine index 37 (global OSC index 86). <a id="plaits 56 bytebeat"></a>

### Plaits 56 Bytebeat

> **What:** Sixteen integer bytebeat expressions.
>
> **Effect:** A bytebeat synthesizer: sixteen integer one-line expressions
> rendered directly as audio, from Tim Churches' four to twelve classics;
> harsh digital streams and bleepy melodies.
>
> **Use:** Glitchy digital textures, lo-fi melodies, experimental noise and
> data-like sound design.
>
> **Details:** HARMONICS = term A, TIMBRE = term B, MORPH = expression. MORPH
> sweeps the sixteen expressions with a bit-wise crossfade; Term A and Term B
> adjust each expression's constants (a noon detent restores the original).
> AUX runs the same expression at half tick rate. Plaits engine index 45
> (global OSC index 94). <a id="plaits 57 zxphase48k"></a>

### Plaits 57 ZxPhase48k

> **What:** ZX Spectrum beeper interference synthesis.
>
> **Effect:** A 1-bit phaser in ZX Spectrum beeper style (Shiru Phaser1 / utz
> PhaserX family): two square oscillators on an internal 1-bit bus are combined
> bitwise (XOR, OR, AND) and box-averaged, giving harsh interference tones.
>
> **Use:** Retro beeper textures, chiptune leads, harsh digital percussion and
> sci-fi FX.
>
> **Details:** HARMONICS = mix method, TIMBRE = PWM, MORPH = interval.
> HARMONICS selects the bitwise mixing zone; TIMBRE sweeps pulse-width motion
> on the second oscillator; MORPH steps through intervals and into LFSR noise.
> Renders a native stereo pair automatically. Plaits engine index 55 (global OSC index 104). <a id="plaits 58 zxpulse48k"></a>

### Plaits 58 ZxPulse48k

> **What:** 1-bit Follin pulse-frequency chord/arp voice.
>
> **Effect:** Tim Follin-style pulse-frequency-modulation click synthesis: pin
> trains carry chords or arpeggios, with pin width as the level control.
>
> **Use:** Retro chip chords, fast Follin-style arps and beeper leads.
>
> **Details:** HARMONICS = chord, TIMBRE = pin width, MORPH = stack / arp.
> MORPH's lower half builds the stack and its upper half runs the arp with
> rising rate; the model is voiced an octave below the played pitch. Renders a
> native stereo pair automatically. Plaits engine index 56 (global OSC index 105). <a id="oscillator tuning bend range and noise"></a>

---
## Oscillator Tuning Bend Range and Noise

Below the macro controls, the MACRO OSC panel carries the shared tuning row
(**Coarse**, **Fine**, **Bend Range**) and the **NOISE** slider with its small
**FILTER** cutoff knob. These controls work the same for the Braids and Plaitsengines. On Plaits models whose AUX output carries an independent sound, theslider title becomes a clickable **AUX OSC | NOISE** switch (AUX OSC is the
default view) and the same slider also controls the AUX oscillator mix (see
below).

- **Coarse** transposes the oscillator in whole semitones (`-24 … +24`) — use
  it for octave or interval layers. For continuous detuning use **Fine**
  (`-100 … +100` cents), e.g. to add gentle beating between layers or to tune
  KLANG to a sample or another instrument.
- **Bend Range** sets how far the pitch wheel bends the pitch (default `±2`
  semitones; `0` turns pitch bend off).
- **TRIM** is the third option in the clickable title above the noise slider,
  next to **NOISE** and (on Plaits models with an independent AUX output)
  **AUX OSC**: click the title to switch the view to the horizontal TRIM
  slider, which shows and sets the oscillator input level in dB (`-24 … +24 dB`,
  `0.1 dB` steps) and marks the common `0 dB` unity reference with a
  centre tick. It is no longer one of the TUNING knobs; the slider is bipolar,
  spans the full width and hides the FILTER knob like AUX OSC does. Each model
  starts with its calibrated level trim (for example `-10.4 dB` for CSAW,
  `-14.8 dB` for SUB-, `-2.6 dB` for String (stereo)); switching models loads
  the calibrated trim of the new model (or the value last set for that model in
  this session), and manual changes stay within `±24 dB`. It sits in the signal
  path after the oscillator, **NOISE** and **AUX OSC** are mixed and before the
  filter, so it changes how hard the filter and its **Drive** stage are driven
  without affecting pitch or cutoff. Double-click resets it to `0 dB`.
- **Noise** mixes noise into the signal before the filter, so the
  filter shapes the noise together with the oscillator. The slider is linear
  across `0.000 ... 1.000` (normalised mix) with `0.001` steps: the first quarter of
  the travel covers `0 … 0.25`, while the upper ranges step directly toward
  `1`. While dragging, the value appears behind the underlined dropdown in
  the title row above the slider, or centred in its place if it does not fit.
  That dropdown selects
  the noise source: **White Noise** (default), **Pink Noise** (balanced 1/f
  tilt) or **Brown Noise** (deep, low-heavy rumble). All three are
  level-matched so switching colour does not jump in loudness. With only
  three entries, clicking the dropdown cycles to the next colour instead of
  opening a list (hover triangles step back and forth).
- The underlined dropdown in the title row above the **Noise FILTER** slider
  selects the filter shape: **LP FILTER** (default, the legacy 12 dB/oct
  lowpass), **BP FILTER** (12 dB/oct bandpass) or **HP FILTER** (12 dB/oct
  highpass). It likewise
  cycles on click. LP is bit-identical to the previous behavior when White
  Noise is selected, so existing presets keep their sound. BP and HP use the
  same cutoff scale as LP; lower the Filter control to bring the band or
  highpass edge into the audible range. While dragging the filter slider,
  the value is shown behind the dropdown as a frequency (`775 Hz` at the
  left stop, up to `20.00 kHz` fully open).
- **AUX OSC (Plaits):** models whose AUX output is an independent sound
  expose a clickable **AUX OSC | NOISE** title on the noise slider, with
  AUX OSC selected by default. Click the title to switch between
  **AUX OSC** and **NOISE**; in AUX OSC mode the FILTER knob is hidden, the
  description under the title names what this model's AUX output adds, and
  the slider blends between main and AUX output (`0 . 100 %`). The default
  is `0.000` (main output only, so existing presets keep their sound); `0.500`
  mixes main and AUX both at the engine's native post-processed level (the
  slider marks this centre position with a tick), and `1.000` outputs AUX
  only. The AUX oscillator is available on the
  original 16 Plaits models, VA + VCF, Phase Distortion, Wave Terrain,
  Chiptune and the fixed MAIN/AUX Palette models (Pulsar, Spectral Spiral,
  Bytebeat, Diatonic Chord, Scale Stack, Wavetable Diatonic Chord, Wavetable
  Scale Stack, Shakers, Brass). Native-stereo models (String Machine and the
  stereo Palette engines) keep AUX as their right channel and show only
  NOISE; 6-Op FM banks A/B/C render the same signal on AUX as on OUT and do
  not offer AUX OSC. For Chords and Swarm, raising Pan Spread uses the
  engine's L/R pair for the stereo spread, but the mono aux layer remains
  available to AUX OSC: Chords blends the root/alternate voice group and
  Swarm blends the sine swarm layer into both stereo channels while the
  spread stays intact.
- The **FILTER** knob is the cutoff for that noise. In LP mode `1.000`
  is fully open (no filtering). The knob's normalised `0.000 ... 1.000` scale remaps the old open
  half: its `0.000` is the old 50 % cutoff point (about 775 Hz), and the full
  travel sweeps logarithmically from there up to 20 kHz. Matrix modulation
  can still darken below the new `0` down to 30 Hz. There is no
  bright-boost side.
- The controls are modulation-matrix destinations (`Osc/Noise` for the
  NOISE slider, `Osc/Noise Filter` for the FILTER cutoff, and `Osc/Aux OSC`
  for the AUX OSC mix) and, in the CLAP build, per-voice polyphonic host
  parameters (`noiseLevel`, `noiseTilt` - the legacy host ID for Noise
  Filter - and `auxOscLevel`). Matrix and host modulation add to the panel
  values and are clamped to their valid ranges. The FILTER knob stays
  adjustable even when Noise is at zero, because a matrix/CLAP modulation of
  Noise Level can still bring noise in.

**Settings worth trying:** for a breathy attack, White Noise at Noise
`0.05-0.15` with LP FILTER open (`0.80-1.00`) and a short amp envelope.
For wind and drone textures, Pink Noise `0.30-0.60` with BP FILTER around
mid travel, the main filter open and the noise Filter kept in slow motion
through the matrix (`Osc/Noise Filter`). For a dark rumble under
the note, Brown Noise low with LP FILTER down toward `0.000-0.250` on its
new scale (matrix modulation can darken further below `0`) so the pitch stays
dominant. <a id="filter"></a>

## Filter

KLANG's filter section offers sixteen types drawn from classic analog filter
families; the type is selected with the dropdown at the top of the **FILTER**
panel. The type is more than a slope selector: each family has its own
topology, resonance behaviour, level scaling and distortion character.
Changing the filter type can therefore change loudness, cutoff scaling and
how the resonance responds even when the knob positions look identical.

All filter types share the main controls:

- **Cutoff** (`20 Hz … 20 kHz`, default `70.1 Hz`) and **Resonance**
  (`0 … 1`, default `0.425`) — the resonance range and its character are
  scaled per model.
- **Drive** (`0 … 100 %`) — pre-gain into the filter up to about `+18 dB`.
  Higher drive pushes the filter core into its own nonlinearity. Drive is also
  available as the internal `Filter/Drive` mod-matrix destination.

### Filter Graph and Animation

The graph at the top of the FILTER panel shows the current measured filter
response curve. In **Settings** (Settings) the **ANIMATIONS** mode selects
how the live graph animations behave:

- **Off** - live animations are completely hidden; no hover icons are shown.
- **On** - live animations are always active; no hover icons are shown.
- **Icon** (default) - hovering a graph reveals its icon button in the
  upper-right corner (a small bar-spectrum icon without a baseline); click it
  to toggle that graph's animation. When the animation is off the hovered icon
  appears dimmed.

In the filter graph the live animation is the frequency spectrum of the
filtered signal shown as a restrained, theme-neutral area behind the white
response curve. The response curve is measured through the same filter model
coefficients used by the audio path. The live animations are intended as a
learning aid **for beginners**, to make the principles of filtering and
envelope shaping easier to follow. The mode and the per-graph icon states are
saved globally in the GUI state.

### The Dropdown Below Drive

The selector below Drive is context-sensitive; its label and choices
change with the filter type. Only the K35 lowpass and highpass models use the
`filterSubtype` (`Saturation`) parameter; every other family selects its own
subtype parameter and ignores `filterSubtype`.

| Filter type | Selector | Options | Default |
|---|---|---|---|
| LP/HP K35 | Saturation | No, Mild, Moderate, Heavy, Extreme | Moderate |
| LP Vintage Ladder | Compensation | Type 1/2/3 Comp., Type 1/2/3 | Type 1 Comp. |
| LP/HP/BP/N OB-Xd 12 dB | Type | Standard, Pushed | Standard |
| LP OB-Xd 24 dB | Slope | 6, 12, 18, 24 dB, 24 dB Legacy | 24 dB |
| LP Diode Ladder | Slope | 6, 12, 18, 24 dB | 24 dB |
| Multi Xpander | Mode | 15 modes (see below) | LP4 |
| LP Cascade 24 dB | Variant | Standard, Driven, Compensated, Driven Compensated | Standard |
| HP/BP/N/Peak/AP Cascade 24 dB | Variant | Standard, Driven | Standard |

**Oversampling:** Only `LP K35` and `HP K35` run external 2× oversampling
(about 4 samples of latency) because they benefit most from alias reduction.
All other models run at host rate; their nonlinear behaviour is part of the
intended character.

### Surge XT 1.4 Filters

Two of the filters introduced with Surge XT 1.4 are part of the filter set:
the **Multi Xpander** (15-mode Oberheim-Xpander-style filter) and the
**LP Vintage Ladder Type 3** (the more CPU-efficient third ladder model,
selectable in the Compensation dropdown). The third Surge XT 1.4 filter,
**Fast SVF** (a fast six-mode Cytomic state-variable filter), is intentionally
not exposed: it is a cheap, well-behaved utility filter for fast modulation
sweeps rather than a distinct sound character, and that role is already
covered by the **OB-Xd 12 dB** models and the **Cascade 24 dB** family. The
Fast SVF DSP exists in the vendored filter library but is not wired into the
filter-type parameter or menu. Details: `docs/surge-xt-1.4-filters.md`.

### Filter Classes

#### LP K35

> **What:** Two-pole (12 dB/oct) Korg-35-style nonlinear lowpass with its own
> `Saturation` selector.
>
> **Effect:** Buzzy, vocal and slightly "broken" in the best sense. The
> resonance sings rather than whistling, and with higher Saturation settings
> the filter becomes an overdriven resonant circuit rather than a clean EQ
> sweep. The nonlinear core is 2× oversampled.
>
> **Use:** Acid lines, 70s mono leads, resonant plucks and percussive ping
> sounds. With high Saturation it works as the distortion stage of a patch.
>
> **Details:** Saturation choices: `No`, `Mild`, `Moderate` (default),
> `Heavy`, `Extreme`. At moderate drive and saturation it is warm and round;
> for aggressive acid, try resonance around `0.7–0.9`, drive `60–100`,
> Saturation `Heavy/Extreme`, short filter decay and filter EG amount `0.3–0.5`.

#### LP Vintage Ladder

> **What:** Four-pole (24 dB) transistor-ladder lowpass with six variants in
> the `Compensation` selector.
>
> **Effect:** Creamy, thick and classic analog. `Type 1` uses the cleanest,
> most stable high-cost nonlinear solve; `Type 3` is the lightest and has the
> most vintage grit and looser high-resonance tuning. The `Comp.` variants
> compensate the resonance-related low-end loss, so the bass stays solid at
> high resonance.
>
> **Use:** Basses, pads and warm leads; the default "analogue" filter.
> Compensated modes are ideal for bass-heavy patches where resonance must not
> hollow out the fundamental; Type 3 suits lo-fi and vintage patches.
>
> **Details:** Default `Type 1 Comp.`. For a warm pad try low resonance,
> cutoff `500–1500 Hz` and slow filter envelope; for a classic resonant bass
> try resonance `0.4–0.7` with a Comp variant and a short filter decay.

#### LP OB-Xd 12 dB

> **What:** Two-pole Oberheim-SEM-flavoured state-variable lowpass with
> `Standard` and `Pushed` types.
>
> **Effect:** Bright, open and "American": less low-end weight than the
> ladder, clear midrange, and a resonance that whistles without smearing the
> fundamental. `Pushed` drives the resonance into self-oscillation earlier
> and adds bite.
>
> **Use:** Plucks, brass, bright pads and layered patches that need air;
> `Pushed` for aggressive 12 dB sweeps and classic resonant brass.
>
> **Details:** Default `Standard`. Try cutoff `800–3000 Hz`, resonance
> `0.3–0.6`, moderate filter envelope; switch to `Pushed` for a more forward
> resonant character.

#### LP OB-Xd 24 dB

> **What:** Four-pole OB-Xd lowpass with `6`, `12`, `18`, `24 dB` and
> `24 dB Legacy` slopes.
>
> **Effect:** Darker and more compact than the 12 dB version, with a vocal
> resonance. Lower slopes let you keep the 4-pole resonance character with a
> gentler rolloff. `24 dB Legacy` is the older, slightly softer and less
> defined 24 dB tap.
>
> **Use:** Warm leads and basses with more bite than the ladder, or pads that
> need a classic polyphonic darkness. `6/12 dB` is good for an open sound with
> strong resonance; `Legacy` for a softer vintage top end.
>
> **Details:** Default `24 dB`. For bass use `24 dB` with filter keytrack
> near `0.5–1.0`; for pads try `12 dB` and a slow envelope.

#### LP Diode Ladder

> **What:** Diode-ladder lowpass with `6`, `12`, `18` or `24 dB` slope.
>
> **Effect:** Dark, asymmetric and screaming. Odd-harmonic distortion grows
> with input level; resonance is wilder and less stable than the transistor
> ladder and reacts strongly to Drive. It is not oversampled; the aliasing
> contributes to its character.
>
> **Use:** Acid bass, techno leads and anything where the filter itself should
> provide the distortion. Use `6 dB` for subtle grit and `24 dB` for the full
> resonant scream.
>
> **Details:** Default `24 dB`. Try resonance `0.6–0.9`, Drive `30–80`, and a
> short filter envelope; lower Slope options sound more open and less
> aggressive.

#### HP K35

> **What:** Two-pole Korg-35-style nonlinear highpass with the same
> `Saturation` choices as LP K35.
>
> **Effect:** Throaty, thin and aggressive, with a pronounced resonant peak
> and nonlinear saturation. Like LP K35 it uses 2× oversampling.
>
> **Use:** Thinning pads and strings, nasal formant layers, highpassed but
> saturated leads, or parallel band-emphasis in combination with another
> filter/modulation routing. At extreme saturation it becomes a fuzz-like
> highpass distortion.
>
> **Details:** Default `Moderate`. Sweep the cutoff with an envelope for
> plucky top-end movement; higher resonance + high drive gives an aggressive
> resonant edge. It is 2× oversampled like LP K35.

#### HP OB-Xd 12 dB

> **What:** Two-pole OB-Xd-style highpass with `Standard` and `Pushed` types.
>
> **Effect:** Open, rounder and more polite than HP K35; less low-end weight
> while retaining the OB-Xd midrange clarity. `Pushed` adds resonance and
> drive.
>
> **Use:** Gentle thinning of pads and leads, removing rumble from layered
> sounds, and bright rhythmic highpass sweeps. Its cutoff mapping is compressed
> to the `20 Hz … 2 kHz` range, so knob positions are not directly comparable
> with the lowpass models.
>
> **Details:** Default `Standard`. Try low resonance and cutoff `150–600 Hz`
> for subtle cleanup, or higher resonance with an envelope for vocal "oh"
> shapes.

#### BP OB-Xd 12 dB

> **What:** Two-pole OB-Xd bandpass.
>
> **Effect:** Narrow, focused and vocal; the response is level-compensated so
> the bandpass does not simply vanish compared with the other modes.
>
> **Use:** Formant and vowel textures, percussion/resonant blips, mid-focused
> layers and parallel processing where only a moving band should remain.
>
> **Details:** Default `Standard`. Modulate cutoff with an LFO or envelope for
> talking/phaser-like sweeps; `Pushed` gives more resonant bite.

#### N OB-Xd 12 dB

> **What:** Two-pole OB-Xd notch filter.
>
> **Effect:** Hollow and phasey; removes a narrow band around the cutoff while
> leaving the rest of the spectrum intact. High resonance makes the notch more
> pronounced.
>
> **Use:** Phaser-like sweeps, vowel/comb colours, subtle motion on pads and
> parallel layering where a moving hole in the spectrum is wanted.
>
> **Details:** Default `Standard`. Slow LFO sweeps around `0.2–0.5 Hz` give a
> phaser-like effect; faster envelopes create short hollow "wow" gestures.

#### Multi Xpander

> **What:** Oberheim Xpander-style multimode filter with 15 modes:
> `LP1, LP2, LP3, LP4, HP1, HP2, HP3, BP2, BP4, N2, PH3, HP2+LP1,
> HP3+LP1, N2+LP1, PH3+LP1`.
>
> **Effect:** A filter instrument rather than a single slope: the modes give
> progressive pole counts, phaser-like allpass sums and parallel hybrid
> shapes that sound vocal, hollow or asymmetric. `LP1–LP4` have level
> trims built in; `PH3` and the `+LP1` combinations are especially good at
> moving vowel/comb colours.
>
> **Use:** Formant pads, vowel-like sweeps, phaser tones and comb textures on
> plucks. With an LFO or envelope on cutoff, the mode itself creates most of
> the character.
>
> **Details:** Default `LP4`. Two Xpander patches with identical cutoff and
> resonance can sound completely different because of the selected mode. Try
> `PH3`, `N2+LP1` and `HP3+LP1` with slow modulation; use `LP1–LP4` for more
> conventional swept-filter tones.

#### LP Cascade 24 dB

> **What:** Cytomic Cascade-style 24 dB lowpass (two coupled state-variable
> filters) with `Standard`, `Driven`, `Compensated` and
> `Driven Compensated` variants.
>
> **Effect:** Modern, hi-fi and extremely stable at any resonance. `Standard`
> is linear and clean; `Driven` adds `tanh` saturation in the resonance loop
> and can push into self-oscillation; `Compensated` holds the passband level
> as resonance increases so the sound does not thin out.
>
> **Use:** Surgical clean sweeps, modern basses and pads, or aggressive
> self-oscillating leads and percussion with `Driven`.
>
> **Details:** Default `Standard`. Try `Standard` for clean filter-EG chords,
> `Driven` with high resonance for resonant percussion/screams, and
> `Compensated`/`Driven Compensated` for bass-heavy patches.

#### HP Cascade 24 dB

> **What:** 24 dB highpass version of the Cascade core with `Standard` and
> `Driven` variants.
>
> **Effect:** Steep, clean and precise in `Standard`; `Driven` adds resonance-
> loop saturation and a sharper, more aggressive edge.
>
> **Use:** Carving space in dense mixes, highpassed plucks/percussion and
> sharp filter-envelope sweeps. `Driven` works well for snappy resonant
> accents.
>
> **Details:** Default `Standard`. Use filter keytrack or envelope amount to
> make the highpass move with pitch/notes; combine with Drive for more grit.

#### BP Cascade 24 dB

> **What:** 24 dB bandpass Cascade with `Standard` and `Driven` variants.
>
> **Effect:** Focused and steep, with the Cascade's stable resonance. `Driven`
> adds harmonic saturation inside the resonant loop.
>
> **Use:** Mid-focused leads, formant-like sweeps, percussion resonance and
> band-limited sound design.
>
> **Details:** Default `Standard`. Modulate cutoff with an LFO/envelope for
> vowel-like movement; higher resonance narrows the band.

#### N Cascade 24 dB

> **What:** 24 dB notch Cascade with `Standard` and `Driven` variants.
>
> **Effect:** Deep, steep notch with stable phase/level behaviour; `Driven`
> adds nonlinear colour around the notch.
>
> **Use:** Hollow phaser-like textures, comb/vowel movement and subtle
> spectral motion on pads and arpeggios.
>
> **Details:** Default `Standard`. Use slow cutoff modulation for a
> phaser-like sweep; combine with HP/BP variants or parallel dry signal for
> stronger comb/phase effects.

#### Peak Cascade 24 dB

> **What:** Peak/band-emphasis 24 dB Cascade with `Standard` and `Driven`
> variants.
>
> **Effect:** Boosts the region around the cutoff without removing the rest of
> the signal; frequency-selective emphasis that can be almost vocal or
> "telephone"-like.
>
> **Use:** Solo/lead emphasis, resonant percussion, "radio" filter effects
> and moving tone spots when cutoff is modulated.
>
> **Details:** Default `Standard`. Try moderate resonance with keytrack for
> note-dependent emphasis, or an LFO on cutoff for a wah-like peak.

#### AP Cascade 24 dB

> **What:** Allpass 24 dB Cascade with `Standard` and `Driven` variants.
>
> **Effect:** Magnitude response is essentially flat; the filter changes phase
> rather than tone. `Driven` adds nonlinearity. Phase rotation becomes
> strongly audible when mixed with dry signal or used with feedback/
> modulation.
>
> **Use:** Phase-based widening, allpass phaser/comb experiments, subtle phase
> movement under pads, and sound-design tricks in parallel chains.
>
> **Details:** Default `Standard`. Modulate cutoff with an LFO to create
> moving phase notches when summed with the dry signal; pair with delay or
> modulation for richer movement.

#### Filter quick map

| Want | Try |
|---|---|
| Acid, screaming resonance, filter as distortion | LP K35 (`Heavy/Extreme`), LP Diode Ladder |
| Warm bass / classic pad | LP Vintage Ladder (Comp variants) |
| Open, bright and airy | LP OB-Xd 12 dB (Pushed for bite) |
| Darker and compact | LP OB-Xd 24 dB (`24 dB Legacy` for softness) |
| Vocal / formant / phaser sweeps | Multi Xpander (`PH3`, `N2+LP1`, `HP3+LP1`) |
| Phasey hollow movement | N OB-Xd 12 dB, N/AP Cascade 24 dB |
| Clean, precise sweep | Cascade 24 dB Standard / Compensated |
| Focused band emphasis | Peak Cascade 24 dB, BP Cascade 24 dB |
| Thin / nasal highpass colour | HP K35, HP OB-Xd 12 dB, HP Cascade 24 dB <a id="filter mods"></a> |

---

## Filter Mods

The **FILTER MODS** panel controls how the cutoff moves from note to note:
the **Poly/Paraphonic** switch at the top, then **EG AMOUNT**, **LFO1
AMOUNT**, **VELOCITY AMOUNT** and **KEYTRACK**. All amount knobs are bipolar,
so negative values invert their source.

- **Keytrack** lets the cutoff follow the played note. Positive values keep
  the filter colour consistent across the keyboard, `0` holds the cutoff
  fixed, negative values invert the tracking.
- **Filter EG Amount** sets how strongly the filter envelope opens or closes
  the cutoff — the main control for plucks, basses and filter sweeps. The
  envelope itself is edited in the [Envelopes](#Envelopes) panel.
- **Velocity Amount** makes harder notes open the filter more, for expressive
  dynamics; negative values do the opposite.
- **LFO1 Amount** adds direct LFO1 movement to the cutoff. LFO2 and LFO3 reach the
  cutoff through the modulation matrix (`LFO/LFO2` or `LFO/LFO3` → `Filter/Cutoff`).
- **Filter Mode:** **Poly** gives every voice its own filter, so each note
  has its own cutoff response. **Paraphonic** routes all voices through one
  shared filter (while envelopes and amp stay per voice) — good for mono or
  legato basses, "one filter, many notes" string-machine sounds and wide
  paraphonic sweeps. Switching filter type or mode fades briefly to avoid
  clicks.

**Settings worth trying:** for a pluck, Filter EG Amount `0.3–0.5` with a
short filter decay and `0 %` sustain. For acid, push resonance to `0.7–0.9`
and use a short filter envelope. For filter wobble, LFO1 Amount `10–30` with
a slow triangle LFO. For a smooth legato bass, try Paraphonic mode. <a id="envelopes"></a>

## Envelopes

KLANG has three ADSR envelopes. Each shapes a note over time with **Attack**
(time to reach peak), **Decay** (time to fall to the sustain level),
**Sustain** (level held while the note is held) and **Release** (fade after
the note is released).

| Envelope | Panel | What it controls |
|---|---|---|
| **Amp** | **AMP ENVELOPE** (title switch to Sequencer) | Voice volume — always shapes every note |
| **Filter** | **FILTER ENVELOPE** (title switch to Aux) | Cutoff, via **Filter EG Amount** in FILTER MODS |
| **Aux** | **AUX ENVELOPE** (behind the FILTER ENVELOPE title) | Nothing directly — a free envelope for the modulation matrix (`Env/ENV AUX`) |

The panel title switches between the Amp/Sequencer and Filter/Aux panels, so
all three envelopes are one click away.

### Envelope Graph and Animation

Each envelope panel shows the current A/D/S/R shape above four rotary knobs
for **Attack**, **Decay**, **Sustain** and **Release**. Under each knob the
normal caption (`ATTACK`, `DECAY`, `SUSTAIN`, `RELEASE`) is shown; while the
knob is being dragged, the caption is replaced by the current value (also in
the global `Hidden` numbers mode) and returns when released. The stage letters
**A**, **D**, **S** and **R** sit below the curve inside the graph. Attack,
Decay and Release segments can be clicked to cycle their curve, and hovering
a segment highlights its curve line in red. The active envelope mode is
selected with the **ENV MODE** dropdown below the knobs; the graph itself
contains no mode text.

In **Settings** (Settings) the **ANIMATIONS** mode controls all graph
animations: **Off** hides them completely, **On** always shows them, and
**Icon** (default) shows a small playhead-icon button in the upper-right corner
while hovering a graph (three equal circles without a line: a large main circle
with two fading motion-blur circles diagonally behind it). Clicking the icon
toggles that graph's live animation. When the animation is off the hovered icon
appears dimmed.

When active, live white playhead dots - one per distinct active voice - move
along the envelope curve and show where each played note currently is. The
live animations are intended as a learning aid **for beginners**, to make the
principles of envelope shaping easier to follow. The animation mode and the
per-graph icon states are saved globally in the GUI state.

### Curves and envelope modes

Attack, Decay and Release each carry a curve (**Linear**, **Curve Up**,
**Curve Down**) that bends how the stage reaches its target. Click the
corresponding segment in the envelope graph to cycle its curve. The default
`Linear` is fine for most sounds; use curves when a stage feels too mechanical.
Sustain is a level, not a timed stage, and has no curve control.

Each envelope also has an **Env Mode:**

- **Analog** (default) follows each stage with a rounded, exponential-like
  curve and feels more played; **Digital** moves more evenly and predictably.
- **Fast** covers the normal range of a few milliseconds up to about half a
  minute. **Slow** stretches the same knobs much further (up to roughly two
  minutes), which is useful for long pads and ambient gestures.

### Retriggering and modulation

- The sustain pedal (CC 64) holds notes and keeps the envelopes in their held
  stage until the pedal is released.
- The `Env/Amp Trig`, `Env/Filter Trig` and `Env/Aux Trig` matrix destinations
  retrigger an envelope on a rising edge — e.g. an LFO can retrigger the amp
  envelope rhythmically without new notes.
- Envelopes do not respond to velocity or key by themselves. Velocity reaches
  the filter through **Velocity Amount** and loudness through **Vel > Amp**;
  the played note reaches the cutoff through **Keytrack**. Stage times can be
  modulated via the matrix (`Env/... Atk/Dec/Sus/Rel`), and `Env/... Strength`
  scales an envelope when it is used as a matrix source.

**Settings worth trying:**

- **Pluck:** Filter Attack at minimum, Decay `0.2–0.5 s`, Sustain `0 %`;
  Amp Decay a little shorter than the filter decay so the note dies before
  the brightness does.
- **Pad:** Amp Attack `0.5–2 s`, Sustain `70–100 %`, Release `1–4 s`; try
  **Analog Slow** for very long, blooming fades.
- **Percussion:** Amp Attack at minimum, Decay `0.05–0.3 s`, Sustain `0 %`,
  short Release.
- **Slow auxiliary sweep:** Aux Attack/Decay in the seconds range, Sustain
  mid-level, routed with `Env/ENV AUX` to `Osc/Timbre` or `Filter/Cutoff` — a
  second, independent slow movement layer on top of the main envelopes. <a id="sequencer"></a>

## Sequencer

The **SEQUENCER** panel is behind the **AMP ENVELOPE** title — click the title
to switch panels and back. It is a simple forward-running 5-step sequencer
that can modulate any parameter or play short melodic patterns.

- Drag the five step faders (`0.000 ... 1.000`, `0.001` steps) to set the values. The running
  light shows the current step; click a step light to switch that step on or
  off.
- **Range** sets the last step of the loop (`1 … 5`). Disabled steps inside
  the loop are skipped, and switching off the last step shortens the loop.
- With **Sync** off, **Rate** sets the speed in Hz and the sequencer runs
  independently of the host transport. With **Sync** on, the Rate knob
  becomes **Division**; the sequencer follows the host tempo, starts and stops
  with the transport and resets to step 1 on playback start.
- **Notes** (to the right of Rate/Division) switches the sequencer directly
  into note mode: it plays the steps as transposed notes without a mod-matrix
  routing, at full pitch depth (100 % = ±24 semitones). The MIDI notes you
  play set the root pitch. In note mode the step value readouts show note
  names (for example `C4`, `E4`, `G4`) instead of the normalised `0.000 ...
  1.000` values. The button is the host parameter `Sequencer Note Mode`
  (`seqNotesMode`). Loading a preset that actively plays sequencer notes
  (Notes on, or `Seq/SEQ T` routed to `Seq/Notes`/`Seq/Pitch`) opens the
  **SEQUENCER** panel automatically instead of **AMP ENVELOPE**.
- The **arp pattern dropdown** in the sequencer title bar (right) offers the
  step presets **3 Up**, **3 Down**, **3 Up Min**, **3 Down Min**, **4 Up**,
  **4 Down**, **4 Up Min**, **4 Down Min**, **4 Up-Down**, **5 Up**,
  **5 Down** and **5 Up-Down**. Choosing one writes all five step faders, switches the steps
  on and sets **Range** to the pattern length. After manual step/range/light
  edits the dropdown shows **Custom** until the values match a preset again.

The current step value is available as the modulation source `Seq/SEQ` and
can be routed to any destination — cutoff, timbre, pan, tape drive and so on.

Special case: press **Notes** or route `Seq/SEQ T` to **Seq/Notes** or
**Seq/Pitch** and the sequencer plays actual transposed notes instead of a
continuous modulation value. The root is the last MIDI note you played; a
step value of `0.500` is the root, lower steps play below it and higher steps
above it (about ±2 octaves at `1.000` amount). Each step advance starts the
next note, so keep the amp release short for clear steps. Stopping the
transport while synced, switching **Notes** off or removing the routing
releases the playing note.

While the sequencer is running in this note mode (synced while the transport
plays, or always when unsynced), incoming MIDI/piano notes **do not trigger
oscillator voices directly**: they only update the sequence root note, so
playing the keyboard transposes the running sequence. In sync mode, stopped
transport leaves the keyboard playing normally again. The pitch-bend wheel,
mod wheel, aftertouch, sustain and all other controllers keep working as
usual.

`Seq/Range` adds to the Range knob, and `Seq/Time` scales the glide time (see
the destination entries).

**Settings worth trying:**

- **Filter pattern:** steps `0.20 / 0.80 / 0.40 / 1.00 / 0.60`, `Seq/SEQ` →
  `Filter/Cutoff` at `30–60 %` amount, synced `1/8` or free `4–8 Hz`.
- **Melodic loop:** `Seq/SEQ T` → `Seq/Pitch` at `+1.000` with steps around
  `0.500` (e.g. `0.50 / 0.58 / 0.67 / 0.75 / 0.62`), Range 4, synced `1/4`; shorten the
  amp release so each step speaks as its own note.
- **Arp:** switch **Notes** on, choose an arp pattern in the sequencer title
  bar (e.g. **5 Up-Down**), Sync on and Division `1/8`; hold a MIDI key and
  shorten the amp release so every step speaks clearly.
- **Evolving length:** modulate `Seq/Range` with a slow LFO so the loop
  breathes between two and five steps. <a id="lfos"></a>

## LFOs

KLANG has three identical LFOs, **LFO1**, **LFO2** and **LFO3**, switched
with the **LFO1 / LFO2 / LFO3** title. Their output is bipolar and can drive
any modulation matrix destination, or go directly to the filter (**LFO1
Amount** in FILTER MODS) and the amp (**LFO1 > Amp** in the AMP panel).
Typical roles: one LFO for vibrato, another for slow filter movement and a
third for tremolo or rhythmic movement.

### Shape, rate and timing

The **Rate**, **Delay**, **Fade In** and **Fade Out** knobs share one compact
row at the bottom of the LFO panel.

- **Shape:** **Sine** (smooth), **Saw up** / **Saw down** (rising/falling
  ramps), **Triangle**, **Pulse** (high first half, low second half), **S&H**
  (a new random value each cycle, held), **Random Smooth** (random targets
  reached smoothly) and **MSEG** (multi-segment curve, edited in the MSEG
  editor - see below).
- The small slider under Shape depends on the shape: for Saw and Triangle it
  bends the ramp (**Curve**, positive earlier, negative later); for Pulse and
  S&H it rounds the edges (**Rounding**, from sharp to smooth). Sine, Random
  Smooth and **MSEG** leave it inactive.
- **Rate** is free in Hz, or **Synced** to host tempo via the division knob.
- **Free** lets the LFO run continuously, independent of notes and the
  transport; it ignores Delay and fades (including Delay/Fade/FadeOut
  modulation). Switching Free on while notes are held releases any running
  delay/fade immediately. Without Free the LFO restarts with each note.
- **1SHOT** (fourth button after `MONO | SYNC | FREE`) makes the LFO play its
  shape once per note and then hold the end value instead of looping; it
  overrides **Free** (FREE is greyed while 1SHOT is on) and retriggers on every
  note, including voices reused by voice stealing.
- **Mono LFO** (off by default = Poly): off means every voice has its own
  LFO restarted at each note-on; on means one shared LFO drives all voices
  and fades out when the last key is released (also via sustain-pedal lift,
  latch release/kill or all-notes-off). In Mono mode S&H and Random Smooth
  draw a fresh random value on every note start.
- **Delay** waits after note-on before the LFO starts, **Fade In** ramps it
  up from zero and **Fade Out** fades it out when a voice or the last key is
  released. In Mono mode the controls (and matrix/CLAP modulation of them)
  drive the shared global LFO. This is how you get vibrato that grows into
  held notes.

### Routing

- Directly to the cutoff: **LFO1 Amount** in FILTER MODS; LFO2 and LFO3 use
  the matrix (`LFO/LFO2` / `LFO/LFO3` → `Filter/Cutoff`).
- Directly to the volume: **LFO1 > Amp** in the AMP panel (tremolo/gating);
  LFO2 via the `LFO2 to Amp` host parameter and LFO3 via `LFO3 to Amp`.
- Through the matrix: `LFO/LFO1`, `LFO/LFO2` and `LFO/LFO3` are the full-rate
  sources; their `/2` and `/4` copies run slower with the same shape and fades.
- The LFOs can also be modulated: `LFO/LFO1Rate` / `LFO/LFO2Rate` /
  `LFO/LFO3Rate` change the rate, `LFO/LFO1Shape` / `LFO/LFO2Shape` /
  `LFO/LFO3Shape` bend the curve or rounding, and the Delay/Fade/FadeOut
  destinations shape their timing (ignored while Free is on).

### MSEG editor

Choosing **MSEG** as the LFO shape turns the LFO panel's curve display into a
static preview (no animated playhead in the panel; the moving playhead lives
only in the MSEG editor) with a small **EDIT** button centred over the graph
(appears on hover). Clicking it opens the **MSEG EDITOR** overlay (one curve
per LFO; the four header knobs RATE, DELAY, IN and OUT stay editable there).
**UNDO** and **REDO** buttons sit in the title row to the left of the LFO
knobs (also `Ctrl+Z` / `Ctrl+Shift+Z`), greyed out when there is nothing to
undo/redo.

- **Curve canvas:** shows the complete LFO cycle from left (phase 0) to right
  (phase 1). The live playhead is a thin vertical bar scrolling from left to
  right across the canvas (no dot on the curve). Click a line to insert a
  point, drag points to move them,
  double-click empty space to insert / double-click a point to delete,
  Shift-drag or marquee-drag for multi-selection, drag selected points as a
  group. **Alt+drag** a segment bends its curvature (multi-selection bends the
  selected segments); **Alt+drag** an end point tilts the curve; dragging one
  point past another swaps their order (and removes the crossed neighbour).
  Right-click opens copy/paste/duplicate/repeat/delete for the selection.
- **Toolbar tools (keys `1`-`7`):** pointer, pencil, step, half-step, saw up,
  saw down and triangle; the shape tools draw a fresh multi-point shape across
  the canvas with a grid of up to 64 points. In bipolar mode the pointer height
  sets the amplitude and the pointer half sets the direction: moving the
  pointer into the negative Y area mirrors (flips) the whole drawn pattern
  vertically.
- **Snap:** `SNAP` cycles **OFF / 4 / 8 / 16 / 32** divisions across the cycle;
  X snaps to the visible grid, Y to 1/8 steps. Hold **Shift** to bypass snap
  while dragging. **Y** switches the vertical range between bipolar `-1..+1`
  and unipolar `0..+1` (the choice is stored per LFO with the curve).
- **Presets:** the top-right `PRESET` field loads preset curves with the
  flanking left/right arrows or the dropdown list; `SAVE` overwrites the
  current preset, right-click or Shift-click `SAVE` opens `SAVE AS`.
  Right-clicking a preset name offers rename, show file and delete. Presets
  are stored as XML files in `Documents/KLANG/MSEG/`; **INIT** is the built-in
  ratchet shape. **RESET** restores the saved preset, **CLOSE** (or `Esc` /
  click outside) commits the edits and closes the editor.
- **Invalid names:** saving or renaming with unsupported characters shows a
  readable error line below the dark input field; the dialog waits for a
  corrected name without closing.
- **Keyboard and focus:** hovering a control and using the arrow keys operates
  it (knobs step, preset arrows step the preset, tool cells switch tools,
  Y/SNAP cells switch range or grid, buttons activate with Enter/Space).
  **Tab / Shift+Tab** moves a visible focus ring through all overlay controls
  (header knobs, preset field/arrows, SAVE, tools, Y, SNAP, RESET, CLOSE),
  trapping focus inside the overlay; **Esc** clears the focus ring first, then
  closes the overlay. Undo/redo is `Ctrl+Z` / `Ctrl+Shift+Z`; copy, paste,
  duplicate, select-all and delete use `Ctrl+C`, `Ctrl+V`, `Ctrl+D`,
  `Ctrl+A` and `Del`.

**Settings worth trying:**

- **Delayed vibrato:** Sine → `Osc/Fine` at a small amount, Delay
  `0.3–0.8 s`, Fade In `0.5–1.5 s`, Poly mode — vibrato grows into held
  notes only.
- **Filter wobble:** Triangle or Sine at `0.1–1 Hz`, FILTER MODS **LFO1
  Amount** `10–30`; **Mono LFO** for a shared classic sweep, or Poly/Free for
  drifting per-voice movement.
- **Tempo-locked gating:** Pulse shape, Synced `1/4`, Rounding mid-way,
  routed `LFO/LFO1` → `Amp/Volume` or `Env/Amp Trig`.
- **Random timbre per note:** S&H or Random Smooth in Poly mode →
  `Osc/Timbre` or `Osc/Color` at modest amounts; the `/4` copy evolves more
  slowly across a chord. <a id="voices glide and voice hold"></a>

## Voices Glide and Voice Hold

The **VOICES** panel contains the **VOICE PHASE**, **VOICE STEAL**, **GLIDE**
and **HOLD** titled rows and controls polyphony, unison stacking, pitch
transitions and latched notes.

- **Voices** (`1 … 32`) sets how many voices can sound at once.
- **Unison** stacks several voices per note (up to 8, limited by Voices) for
  a thicker sound; **Detune** spreads the stack in cents, and **Pan Spread**
  distributes the voices across the stereo field. Each stack member is
  levelled down so louder stacks do not simply get louder.
- **Internal model voices:** some models are built from independent internal
  sources that are only mixed at the end. For these, **Detune** also spreads
  the model's own sources in pitch and **Pan Spread** places them around the
  synth voice's pan position: Braids `//x3`, `-_x3`, `/\x3`, `SIx3` (3
  sources each), `uuuu` (2), `WTx4` (4); Plaits **Chords** (4 chord notes) and
  **Swarm** (8 swarm voices). With Pan Spread at `0` the sources stay summed
  exactly as before. Models whose sound depends on combining the sources
  (`////`, `RING`, `SYN-`, `SYN/`) are not split. **Unison** counts synth
  voices per note, not these internal sources: the two multiply (e.g. `SIx3`
  with Unison `2` plays 6 sources through 2 synth voices; the Unison value
  readout shows the effective source count, e.g. `6` for `2x3`). Each synth
  voice uses one filter in mono; internal
  Pan Spread adds the second stereo filter lane for that voice.
- **Voice Phase:** **Free** lets the oscillators keep running between notes,
  so successive notes can start at different phases (organic, warm). **Retrigger**
  fires a fresh start on every note-on for phase-critical tonal models. Braids'
  physical/percussive models (`PLUK`, `BOWD`, `BLOW`, `FLUT`, `BELL`, `DRUM`,
  `KICK`, `CYMB`, `SNAR`) always receive their note-on strike in both modes.
- **Voice Steal** (`Carry Mod | Restart`; host parameter `Voice Steal`) decides
  what happens when a new note needs a voice that is still sounding:
  **Carry Mod** continues from the current envelope level and LFO phases for
  smooth, legato-like transitions; **Restart** fades the old note out briefly
  and starts the new note with fresh envelopes and LFO phases, so every
  attack is fully audible.
- **Glide** slides the pitch from the previous note to the new one over the
  **Glide Time**. It happens on overlapping notes by default; switch
  **Always** on to glide on every note. With Glide off (or time `0`), notes
  start at pitch.
- **Latch** (Voice Hold) holds notes after you release the keys, so you can
  build chords and drones hands-free. While keys are still held, new notes add
  to the chord; after all keys are released, the next note starts a new chord.
  Turning Latch off releases the held notes; **Kill** releases all latched
  notes immediately while leaving the Latch switch on.

**Settings worth trying:**

- **Supersaw pad:** Voices `12–24`, Unison `5–7`, Detune `15–30` cents, Pan
  Spread `0.4–0.8`, Voice Phase Free.
- **Mono bass:** Glide on with Always on, Glide Time `0.05–0.15 s`, Steal
  Mode Current, Paraphonic filter — sliding, click-free note changes.
- **Drone / cluster:** Latch on, play a chord and let go, add more notes on
  top, then use Kill to release everything at once. <a id="amp section"></a>

## Amp Section

The **AMP** panel arranges **Vel > Amp** and **LFO1 > Amp** as two smaller
knobs stacked on the left and **Volume** as the full-size knob on the right.
A small **SAT** switch sits directly above the Volume knob (centred over it):
it turns the **saturation ring** and the soft pre-stage saturation on or off
(default **on**). With SAT off, Volume is a clean linear gain and the outer
ring disappears, both here and on the Amp Volume knob in the **MASTER FX
CHAIN** overlay, which also carries its own **SAT** switch to the left of the
Amp Volume knob. SAT is also available as the `Amp/Sat` mod-matrix destination
and as a Multi Edit trigger target (gate above halfway). Note that **Volume** here is the input gain into the master
FX chain (above `1.0` it adds soft saturation — see
[Amp Volume (pre-stage)](#Amp%20Volume%20%28pre-stage%29)), while the final
output level is the **Master** volume in the header. The per-voice level is
**Voice Amp** (`Amp/Volume` in the matrix or the host parameter).

- **Vel > Amp** sets how much playing velocity affects loudness. `1.0` (default)
  plays soft notes quieter, `0` keeps every note equally loud, and a negative
  value reverses the response.
- **LFO1 > Amp** adds the LFO1 level to the voice volume for tremolo:
  a slow sine at `20–40 %` gives gentle tremolo, higher amounts or a pulse
  shape gate the voice. LFO2 and LFO3 do the same through the `LFO2 to Amp`
  and `LFO3 to Amp` host parameters.
- There is no pan knob here: stereo placement comes from **Pan Spread** in
  the VOICES panel, the `Amp/Pan` matrix destination, or the host **Pan**
  parameter.

**Settings worth trying:** Vel > Amp `0` for pads and sequences that should
stay at an even level regardless of playing velocity; Vel > Amp `1` with a
short LFO1 > Amp pulse for gated, velocity-accented plucks. For extra density,
raise **Volume** to `1.2–1.5` so the master FX chain is driven a little
harder, and correct the final level with Master. <a id="master fx chain"></a>

## Master FX Chain

The master FX chain processes the complete voice mix in this order:

**Amp Volume → Early Reflections IR → Compressor (Stereo) → Tape → Master Volume**

The **Master FX** switch bypasses the chain; each stage also has its own
switch (`ER`, `COMP`, `TAPE`). The output meter reads the final post-master
level. Factory presets include the chain with the master switch on (only
`Chip Cymbals` ships with it off); use the **Master FX** switch to bypass or
re-enable the whole chain.

### Operating the Chain

In the title bar, the switch left of **ER / COMP / TAPE** toggles the whole
chain (**Master FX**), and each word toggles its own stage (early reflections,
compressor, tape). Clicking **FX:** opens the **MASTER FX CHAIN** overlay with
the same switches and every knob of the chain; the overlay switches mirror
the title-bar ones. The overlay's top row starts with the same **<** / **>**
**UNDO** / **REDO** buttons as the title bar, followed by Amp Volume, the
ER/COMP/TAPE chain, Master Volume and the level meter, so changes made in the
overlay can be undone and redone directly there. Amp Volume and Master Volume
use the same rotary body diameter so both header knobs read as a pair.

While the Master FX switch is off, the whole chain is dimmed and nothing is
processed. A stage that is switched off is skipped entirely (the IR stage is
also skipped while its Mix is `0`), no matter what its knobs say. All
parameters remain stored with the preset and automatable while bypassed.

The IR selector in the overlay offers five embedded room/early-reflection IRs
(alphabetically): **Small Tiled**, **Small Wooden**, **Studio A**,
**Studio B** (default) and **Studio C** - use the **<** / **>** buttons next
to the dropdown to step through them
quickly; see [Early Reflections IR](#Early%20Reflections%20IR) for their
character and use. The selection is stored with the preset and host state and
exposed as the global host parameter `IR Model`. For the tape Wow/Flutter,
each section has its own **Sync** switch to lock its rate to the host tempo;
**IPS SPEED** chooses the tape-speed colouration (Off, 30 IPS or 15 IPS). <a id="amp volume (pre-stage)"></a>

### Amp Volume (pre-stage)

> **What:** Saturating input gain into the master chain (`0 … 2`, default
> `1.0`; up to about `+6 dB` above unity).
>
> **Effect:** Above unity the input enters a `tanh`-style saturator with a
> small DC bias and 25 Hz DC blocker, adding density and even/odd harmonics.
> Below unity it attenuates gain without adding character.
>
> **Use:** Drive the IR/compressor/tape stages harder for thickening and
> loudness, or keep it at `1.0` for a clean feed. Because it sits before the
> IR, raising it also excites the room more.
>
> **Details:** `1.0` is neutral; `1.2-1.5` gives noticeable harmonic
> thickening; use Master Volume after the chain for final loudness. The
> **SAT** switch above the Volume knob (host parameter `Amp Sat`, default on)
> enables or bypasses this saturation stage; when off, Volume stays a linear
> gain up to `2.0` and the knob's outer saturation ring is hidden. <a id="early reflections ir"></a>

### Early Reflections IR

> **What:** Stereo convolution with one of five embedded early-reflection +
> room impulse responses (Bricasti M7 room presets). Each capture is trimmed
> to the first `565 ms`, faded to zero at the end and normalised to unit energy
> per channel, so switching IRs keeps the dry/wet balance consistent. Changing
> the IR crossfades smoothly; the selection is saved with the preset and host
> state and available as the global host parameter `IR Model`.
>
> **Characters and uses:**
>
> | IR | Character | Use |
> |---|---|---|
> | **Small Tiled** | Short, tight and bright; reflective small tiled room | Snare, claps, plucks, rhythmic stabs and short arps |
> | **Small Wooden** | Woody, warm and compact | Vintage/lo-fi synth sounds, plucks and percussive clicks |
> | **Studio A** | Open, balanced medium room with a natural room tail | Pads and leads that need more room and a wider image |
> | **Studio B** (default) | Dry, neutral and tight; close-room with a little space | Standard/all-round: subtle glue and space for any sound, tight basses and drums |
> | **Studio C** | Shorter, darker and softer; intimate room | Tight drums, vocals and focused sounds that should not get bright |
>
> **Effect:** Adds depth, room reflection and stereo width without the long
> tail of a reverb. `IR Mix` is an equal-power dry/wet crossfade capped at
> `25 %`; `IR Pre-Delay` (`0 … 50 ms`, default `15 ms`) separates the direct
> sound from the reflections and changes the perceived room size; `IR Low
> Cut` (`20 … 1000 Hz`, default `53 Hz`) keeps the room out of the bass so the
> low end stays tight.
>
> **Use:** `5–12 %` mix for subtle glue and space behind pads/basses;
> `15–25 %` for an audible small-room character on plucks and leads, or for a
> washed, doubled texture at the top of the range.
>
> **Details / settings to try:**
> - **Studio B (all-round):** Mix `8–12 %`, Pre-Delay `15–20 ms`, Low
>   Cut `80–120 Hz`.
> - **Studio A (pads/leads):** Mix `15–20 %`, Pre-Delay `20–35 ms`, Low Cut
>   `100–200 Hz`.
> - **Small Wooden (vintage/lo-fi, plucks):** Mix `15-20 %`, Pre-Delay
>   `10-25 ms`, Low Cut `120-300 Hz`.
> - **Small Tiled (snare, noise, stabs):** Mix `12-20 %`, Pre-Delay
>   `15-30 ms`, Low Cut `120-250 Hz`.
> - **Studio C (tight, dark):** Mix `12-20 %`, Pre-Delay `10-25 ms`, Low Cut
>   `80-200 Hz`.
> - **Bass-friendly room:** keep Low Cut `30–60 Hz` and Mix below `15 %` so
>   sub-bass stays dry and solid.
> - **Lo-fi/thin wash:** Low Cut `250–600 Hz` and Mix `20–25 %`.
> - Increase Pre-Delay to `35–50 ms` for a more distant/expanded image; lower
>   it for an intimate close-room feeling. The stage is fully skipped when
>   `IR Mix = 0` or the IR is off.

### Compressor (Stereo)

> **What:** Stereo-linked feed-back compressor: one detector on
> `max(|L|, |R|)` and one shared gain for both channels, i.e. a normal stereo
> compressor. The stereo image stays stable while the overall level moves.
>
> **Controls:** Threshold, Ratio, Attack, Release, Makeup. `Ratio = 1`
> switches compression off in practice. The detector uses the
> already-compressed signal, so the response is program-dependent: transients
> are hugged rather than hard-clipped, and sustained material drifts into more
> gain reduction. A fixed 20 Hz highpass keeps sub energy out of the detector.
>
> **Auto Gain:** the **Auto Gain** button is a runtime-only one-shot assistant
> for dialling in the compressor. While it is active, changing Threshold,
> Ratio, Attack or Release measures the required Makeup gain once over a short
> window and writes it into the Makeup parameter; the value then stays fixed
> until the controls change again. Input level changes alone do not alter it.
> While Auto Gain is active the Makeup knob is greyed out; switch Auto Gain
> off to edit the value manually. Auto Gain is not stored in presets (the
> resulting Makeup value is).
>
> **Effect:** a normal linked stereo bus compressor for gentle glue, density,
> punch and peak control before the tape stage. It acts on the sum of the dry
> signal and the early reflections with one shared gain, so the stereo width
> stays constant and the mono fold-down stays predictable.
>
> **Not a separation tool:** The compressor shapes dynamics, density and punch;
> it does not create separation or clarity between parts or partials. Clarity
> comes from arrangement, model/filter/EQ choices and avoiding frequency
> masking. More compression can even make the balance less stable or collapse
> in mono, so do not use the compressor as a substitute for frequency carving
> or as a "separation" trick.
>
> **Defaults:** threshold `-15.9 dB`, ratio `5.1`, attack `20.8 ms`, release
> `601 ms`, makeup `+1.1 dB`; Auto Gain off.
>
> **Threshold reference / gain staging:** the detector reads
> `max(|L|, |R|)` (0 dBFS = full-scale single channel), so centred material
> (`L = R`) sits at the same level as either channel.
>
> **Use:** gentle glue, density and peak control before tape with a stable
> stereo image; use Auto Gain while dialling in threshold/ratio/attack/release
> to hear only the punch/dynamics change.
>
> **Details / settings to try:**
> - **Gentle glue:** ratio `2-3`, threshold just touching peaks, attack
>   `20-40 ms`, release `150-400 ms`, makeup `+1-2 dB`.
> - **Punchy:** attack `5-15 ms`, release `80-150 ms`, ratio `4-6`, modest
>   makeup.
> - **Lo-fi squash:** high ratio (`6-10`) and low threshold, faster attack,
>   slow release; use makeup to restore level and tape afterward for colour.

### Tape

> **What:** ChowTape-derived tape model: 2× oversampled hysteresis
> saturation, speed-dependent loss filter and 6 dB/7 kHz brilliance shelf
> (when a speed is selected), plus a modulated-delay wow/flutter section.
>
> **Effect:** `Tape Drive` (`0.2 … 1`, default `0.5`) and `Tape Saturation`
> are not the same control: Drive pushes the signal harder into the hysteresis
> curve, while Saturation sets the saturation magnetisation and how soft/lossy
> the magnetic medium compresses. Drive is gain-normalised, so changing it
> changes the saturation character/amount rather than the level. At
> `Saturation = 0` the hysteresis and DC blocker are bypassed and Drive/Bias
> are greyed out, but loss/wow/flutter/output gain still apply. `Bias` sets
> the hysteresis
> loop width: `0` (default) is clean/minimal hysteresis, `0.5` is a moderate
> tape character, and `1` is the widest loop with the most hysteresis
> coloration (quality loss). `Tape Input Gain` (`-20 … +20 dB`, default
> `0 dB`) feeds the stage; `Tape Output Gain` compensates the hysteresis
> model's level loss and is part of the sound design. Its knob and host
> display show `-30 … +30 dB` around the `+15 dB` null (default `0 dB` on the
> display, `+15 dB` internally). `Tape Speed` (`Off`, `30 IPS`, `15 IPS`) switches the loss
> filter/head-bump and brightness shelf: `Off` bypasses speed colouration,
> `15 IPS` is darker/more vintage, `30 IPS` brighter and more extended.
>
> **Auto Gain:** the **Auto Gain** button under Saturation is a runtime-only
> one-shot assistant for dialling in the tape stage. While it is active,
> changing Drive, Saturation, Bias, Input or Speed measures the required
> output gain once over a short window and writes it into `Tape Output Gain`;
> the value then stays fixed until the controls change again. Input level
> changes alone do not alter it. While Auto Gain is active the Output knob is
> greyed out; switch Auto Gain off to edit the value manually. Auto Gain is
> not stored in presets (the resulting Output value is).
>
> **Wow / Flutter:** `Wow Depth` and `Wow Rate` (`0.05–5 Hz`) produce slow
> pitch drift; `Flutter Depth` and `Flutter Rate` add faster shimmer.
> `Wow Variance` adds Ornstein-Uhlenbeck randomness, `Wow Drift` adds slow
> speed wander, and the sync switches let Wow/Flutter follow host tempo
> divisions. These are real delay-modulated pitch effects, not a vibrato
> overlay.
>
> **Use:** Subtle warmth and glue, or obvious old-tape character; wow/flutter
> for lo-fi movement and unstable pitch; speed modes for vintage head bump
> and frequency loss.
>
> **Details / settings to try:**
> - **Light tape colour (defaults):** Drive `0.5`, Saturation `0.25`, Bias
>   `0` (clean default), In `0 dB`, Out at `0 dB` on the knob/host display
>   (the `+15 dB` internal null), speed `Off` for no loss colour.
> - **Hot/compressed:** Drive `0.7–0.9`, Saturation `0.1–0.2`, Input `+3 dB`,
>   trim Output to match, or enable Auto Gain.
> - **Dark old tape:** Saturation `0.6–0.8`, Bias `0.62`, Speed `15 IPS` (or
>   `30 IPS` for a brighter variant with more top-end extension).
> - **Lo-fi motion:** Wow `0.15–0.3`, Flutter `0.15–0.2`, Variance `0.2–0.4`,
>   Drift `0.2–0.3`; enable wow sync for tempo-related wow, or leave free for
>   unpredictable drift.
> - **Wobble without saturation:** Saturation `0`, moderate Wow depth/flutter
>   and speed/loss colour; good for testing pitch instability alone.
> - All tape parameters are mod-matrix destinations (`Tape/Drive`,
>   `Tape/Sat`, `Tape/Bias`, `Tape/In`, `Tape/Out`, `Wow Depth/Rate`,
>   `Wow Var/Drift`, `Flutter Depth/Rate`), so wow depth or drive can be
>   enveloped/LFO-modulated over time.

### Quick master FX starting points

| Goal | Try |
|---|---|
| Dry and honest | Master FX off, or all stages on with IR Mix `0`, Tape Saturation `0`, Comp ratio `1` |
| Glue + depth without obvious effect | Amp `1.0`, Studio B, IR `8 %`, pre-delay `18 ms`, low cut `80 Hz`, comp defaults, tape defaults |
| Wide and open | Studio A, IR `20 %`, pre-delay `20-35 ms`, comp ratio `2-3`, threshold just touching peaks, makeup `+1-2 dB` |
| Snare/clap or rhythmic stabs | Small Tiled, IR `15-20 %`, pre-delay `15-25 ms`, low cut `150 Hz` |
| Vintage/lo-fi plucks | Small Wooden, IR `15–25 %`, pre-delay `10–20 ms`, low cut `200 Hz` |
| Old tape / lo-fi | Speed `15 IPS`, Saturation `0.65`, Bias `0.62`, Wow `0.2`, Flutter `0.2`, Variance `0.3` |
| Drifting ambient | Studio A, Wow `0.25`, Variance `0.4`, Drift `0.3`, Wow sync on, IR `20–25 %`, slow comp attack <a id="scope"></a> |

---

## Scope

The **SCOPE** panel shows the waveform of one voice. A switch in its title
line (or clicking the waveform itself) cycles through **PRE / POST / LFO**:

- **PRE** is the oscillator output (including the noise mix) before the
  filter; **POST** is the same voice after the filter. Comparing the two is
  the easiest way to see what cutoff, resonance, drive and the filter envelope
  are doing.
- **LFO** shows the currently selected LFO tab (LFO1, LFO2 or LFO3), including its
  delay and fade shaping. A Free-running Poly LFO keeps drawing without a
  held note, and the displayed time window follows rate modulation. The LFO
  trace is drawn at fixed screen columns and scrolls fractionally between
  audio blocks; steep MSEG edges and LFO retriggers are bridged in the
  display copy only, so the trace stays a calm continuous line while the ring
  buffer and the audio path keep the exact values.

In Poly mode the scope follows the most recently triggered voice. Before the
first note arrives it shows a short greeting once, then stays empty until a
note plays. <a id="modulation sources"></a>

## Modulation Sources

The modulation matrix has twelve slots (shown in two pages of six; the `+`
button reveals the next slot). Each slot has an enable switch, a **Source**
dropdown, a **Destination** dropdown and an **Amount** knob (`-1.000 ... +1.000`;
negative values invert the modulation, double-click resets to `0`). The amounts
of slots 1–10 can themselves be modulated with a `Matrix/MODnAm` destination.

- **Slot switch actions:** right-click the left enable bar for `Copy`, `Paste`
  and `Remove`. `Copy` captures the whole slot (source, destination, amount,
  enabled state and any Multi targets); `Paste` overwrites the clicked row and
  is greyed out while nothing has been copied. `Remove` deletes the row:
  following rows shift up, the freed tail row resets to the fresh default
  (`MODW` → `Multi`, amount `0`, enabled) and at least one row always remains.
- **Amount live preview:** hovering or dragging an ordinary row's **AMOUNT**
  slider shows the slot's live modulation on its destination control in white
  (the same live marks as Multi **SHOW**); it disappears when the pointer
  leaves and the slider is released.
- **Reorder rows:** press and hold the left enable bar for about a third of a
  second, then drag up or down within the visible page. Rows reorder live and
  an active edit/show state moves with its row.

Sources are grouped by section in the dropdown. In short:

| Source | What it gives you |
|---|---|
| `Ctrl/AT` | Channel aftertouch |
| `Ctrl/BendW` | Pitch-wheel position (independent of the Bend Range knob) |
| `Ctrl/MODW` | Mod wheel (CC 1) |
| `Ctrl/VEL` | Note velocity, per voice |
| `Ctrl/Const` | Constant unipolar `+1`: with the Amount knob it becomes a manual offset from `-1 … +1` for any destination (e.g. set or lower `Osc/Level Accent`, `Osc/Plaits Decay` or other host-only parameters without a panel knob) |
| `Env/ENV Amp`, `Env/ENV Filter`, `Env/ENV AUX` | The three envelope levels, each scaled by its **Strength** control |
| `LFO/LFO1`, `LFO/LFO2`, `LFO/LFO3` | The three LFOs; their `/2` and `/4` copies run at half and quarter rate |
| `Rand/RAND+-`, `Rand/RAND+` | A random value drawn once per note (bipolar or unipolar) |
| `Seq/SEQ` | Current sequencer step value |
| `Seq/SEQ T` | Plays transposed notes when routed to `Seq/Notes` or `Seq/Pitch` (see [Sequencer](#Sequencer)) |
| `None` | Slot inactive <a id="modulation matrix destination index"></a> |

### Multi Edit (Dest `Multi`)

Choosing `Multi` as a destination turns a matrix slot into a fan-out to up to
16 targets. The first slot defaults to `Multi`; destination `None` is hidden
from the menu. Only slot 1 is visible initially - further slots appear on
demand via `+` or the page switch and open as `Multi` rows.

- Press **EDIT** in the row to enter edit mode. The window gets an amber frame
  (`#FFD23F`) flush with the VST border and the bottom bar shows
  `MULTI EDIT FOR <SOURCE>` with target chips (8 per page, `1/2` pager with
  arrows; page jumps to 2 on the 9th target and back to 1 at 8). Hover `X` or
  right-click removes a chip; **DONE** leaves edit mode.
- Drag on a knob/slider to set depth (`-100...+100`); horizontal sliders
  follow the pointer (marker stays under the cursor). Modulation that reaches
  beyond the control limits is shown past the track end in the section margin
  (up to the typical section gap to the panel edge, capped at one track
  length), also in live SHOW animation when it saturates; dragging into that
  margin sets depths beyond the track end. On rotary knobs the marker and
  fading band continue past the sweep ends into the bottom opening, almost to
  the bottom centre. Double-click removes an assignment.
  `Alt+drag` changes the base value, `Shift` switches the drag to fine
  (0.25x) dynamically, `Shift+Alt+drag` fine-adjusts the base value.
- Drag bottom-to-top on a button/toggle to set its trigger threshold
  (`0...100 %`). Bool targets gate on/off; Choice targets scale their states
  from the threshold to the top state (e.g. `Tape/Speed` = `Off / 30 / 15`,
  Glide = `Off / Portamento / Always`); `Kill`, `Comp/Auto Gain` and
  `Tape/Auto Gain` fire on a rising edge.
- **SHOW** displays live modulation on the controls outside edit mode (only
  one active show; pulsing buttons). Live values update at 60 Hz while
  active and stale values are cleared after 250 ms without audio.
- All Multi Edit targets are also normal modulation destinations (ids
  85..129, grouped by section in the popup, see
  [Multi Edit Targets](Clap+Mod-Matrix-Desitinations.md#multi-edit-targets-ids-85-129)).
- Targets are stored in the plugin state, not as host parameters; MCP tools
  `get_multi_targets`, `set_multi_target`, `remove_multi_target`,
  `clear_multi_targets` are available (see Settings -> MCP SERVER).

### Stable destination IDs

Destination choice indices use a frozen section-grouped base order. Presets
and plugin states additionally store a `stableId` attribute for every
`modNDest`/`modNSource` PARAM; the loader resolves it to the current choice
index, so presets survive future menu extensions. New destinations are
appended at the end after release to keep host automation stable. Old
numeric-only states are migrated once through the original index order.

### MIDI macro defaults

The three macro sources default to channel **All** and CC **16 / 17 / 18**
(Macro 1/2/3). Older `gui-state.json` files are migrated once to these
defaults; change them in Settings -> MIDI.

## Modulation Matrix Destination Index

Jump directly to any destination explanation:

**Oscillator Destinations**

- [Osc/Coarse](#Osc/Coarse) · [Osc/Fine](#Osc/Fine) · [Osc/Timbre](#Osc/Timbre)
- [Osc/Color](#Osc/Color) · [Osc/FM](#Osc/FM) · [Osc/Harmonics](#Osc/Harmonics)
- [Osc/Morph](#Osc/Morph) · [Osc/Noise](#Osc/Noise) · [Osc/Noise Filter](#Osc/Noise%20Filter)
- [Osc/Detune](#Osc/Detune) · [Osc/Trigger](#Osc/Trigger) · [Osc/Bend Range](#Osc/Bend%20Range)
- [Osc/Plaits Decay](#Osc/Plaits%20Decay) · [Osc/LPG Colour](#Osc/LPG%20Colour) · [Osc/Level Accent](#Osc/Level%20Accent)
- [Osc/FM Att](#Osc/FM%20Att) · [Osc/Timbre Att](#Osc/Timbre%20Att) · [Osc/Morph Att](#Osc/Morph%20Att)
- [Osc/Pan Spread](#Osc/Pan%20Spread) · [Osc/Aux OSC](#Osc/Aux%20OSC)

**Filter Destinations**

- [Filter/Cutoff](#Filter/Cutoff) · [Filter/Resonance](#Filter/Resonance) · [Filter/Drive](#Filter/Drive)

**Envelope Source Destinations**

- [Env/Amp Strength](#Env/Amp%20Strength) · [Env/Filter Strength](#Env/Filter%20Strength) · [Env/Aux Strength](#Env/Aux%20Strength)

**LFO Destinations**

- [LFO/LFO1Rate](#LFO/LFO1Rate) · [LFO/LFO2Rate](#LFO/LFO2Rate) · [LFO/LFO1Shape](#LFO/LFO1Shape)
- [LFO/LFO2Shape](#LFO/LFO2Shape) · [LFO/LFO1Delay](#LFO/LFO1Delay) · [LFO/LFO1Fade](#LFO/LFO1Fade)
- [LFO/LFO1FadeOut](#LFO/LFO1FadeOut) · [LFO/LFO2Delay](#LFO/LFO2Delay) · [LFO/LFO2Fade](#LFO/LFO2Fade)
- [LFO/LFO2FadeOut](#LFO/LFO2FadeOut) · [LFO/LFO3Rate](#LFO/LFO3Rate) · [LFO/LFO3Shape](#LFO/LFO3Shape)
- [LFO/LFO3Delay](#LFO/LFO3Delay) · [LFO/LFO3Fade](#LFO/LFO3Fade) · [LFO/LFO3FadeOut](#LFO/LFO3FadeOut)

**Sequencer Destinations**

- [Seq/Notes](#Seq/Notes) · [Seq/Pitch](#Seq/Pitch) · [Seq/Range](#Seq/Range)
- [Seq/Time](#Seq/Time)

**Amp Destinations**

- [Amp/Volume](#Amp/Volume) · [Amp/Pan](#Amp/Pan) · [Amp/Volume Sat](#Amp/Volume%20Sat)

**Matrix Destinations**

- [Matrix/MOD1Am](#Matrix/MOD1Am) · [Matrix/MOD2Am](#Matrix/MOD2Am) · [Matrix/MOD3Am](#Matrix/MOD3Am)
- [Matrix/MOD4Am](#Matrix/MOD4Am) · [Matrix/MOD5Am](#Matrix/MOD5Am) · [Matrix/MOD6Am](#Matrix/MOD6Am)
- [Matrix/MOD7Am](#Matrix/MOD7Am) · [Matrix/MOD8Am](#Matrix/MOD8Am) · [Matrix/MOD9Am](#Matrix/MOD9Am)
- [Matrix/MOD10Am](#Matrix/MOD10Am)

**Tape / Master FX Destinations**

- [Tape/Drive](#Tape/Drive) · [Tape/Sat](#Tape/Sat) · [Tape/Bias](#Tape/Bias)
- [Tape/In](#Tape/In) · [Tape/Out](#Tape/Out) · [Tape/Wow Depth](#Tape/Wow%20Depth)
- [Tape/Wow Rate](#Tape/Wow%20Rate) · [Tape/Wow Var](#Tape/Wow%20Var) · [Tape/Wow Drift](#Tape/Wow%20Drift)
- [Tape/Flut Depth](#Tape/Flut%20Depth) · [Tape/Flut Rate](#Tape/Flut%20Rate)

**Envelope ADSR and Trigger Destinations**

- [Env/Amp Atk](#Env/Amp%20Atk) · [Env/Amp Dec](#Env/Amp%20Dec) · [Env/Amp Sus](#Env/Amp%20Sus)
- [Env/Amp Rel](#Env/Amp%20Rel) · [Env/Amp Trig](#Env/Amp%20Trig) · [Env/Filter Atk](#Env/Filter%20Atk)
- [Env/Filter Dec](#Env/Filter%20Dec) · [Env/Filter Sus](#Env/Filter%20Sus) · [Env/Filter Rel](#Env/Filter%20Rel)
- [Env/Filter Trig](#Env/Filter%20Trig) · [Env/Aux Atk](#Env/Aux%20Atk) · [Env/Aux Dec](#Env/Aux%20Dec)
- [Env/Aux Sus](#Env/Aux%20Sus) · [Env/Aux Rel](#Env/Aux%20Rel) · [Env/Aux Trig](#Env/Aux%20Trig) <a id="clap polyphonic host parameters"></a>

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
| Oscillator | `spread` | [Pan Spread](#Osc/Pan%20Spread) || Oscillator | `bendRange` | [Bend Range](#Osc/Bend%20Range) |
| Oscillator | `oscFm` | [Osc FM](#Osc/FM) |
| Oscillator | `oscTriggerGate` | [Osc Trigger](#Osc/Trigger) |
| Oscillator | `plaitsDecay` | [Plaits Decay](#Osc/Plaits%20Decay) |
| Oscillator | `plaitsLpgColour` | [Plaits LPG Colour](#Osc/LPG%20Colour) |
| Oscillator | `plaitsLevel` | [Plaits Level / Accent](#Osc/Level%20Accent) |
| Oscillator | `plaitsFmAmount` | [Plaits FM Att](#Osc/FM%20Att) |
| Oscillator | `plaitsTimbreAmount` | [Plaits Timbre Att](#Osc/Timbre%20Att) |
| Oscillator | `plaitsMorphAmount` | [Plaits Morph Att](#Osc/Morph%20Att) |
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
master/FX parameters (Tape, IR including the `IR Model` preset choice,
compressor, Master Volume, Amp Volume), matrix slot configuration
(`Mod N Enabled` / `Source` / `Dest` /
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
> **Effect:** Adds or removes noise from the oscillator mix. The noise level
> control is normalized `0 … 1`; modulation can push it from silent to full
> noise mix.
>
> **Use:** Breath-like attacks, percussive noise bursts synced to an envelope,
> wind textures with an LFO, and dynamic noisy layers.
>
> **Details:** Shared by both families. The noise source is mixed after the
> oscillator path and before the filter; the destination modulates the level
> control, not the noise colour. In the CLAP build this is also the
> polyphonic host parameter `noiseLevel` (`0 … 1`), including note-addressed
> per-voice modulation. <a id="osc/noise filter"></a>

---

### Osc/Noise Filter

> **What:** Modulates the FILTER knob next to NOISE (noise filter cutoff; LP FILTER, BP FILTER or HP FILTER).
>
> **Effect:** Sets the cutoff of the added noise filter (12 dB/oct); the
> noise shape is chosen with the **LP FILTER / BP FILTER / HP FILTER** dropdown in the title row
> above NOISE FILTER. In LP mode `100 %`
> is fully open white noise; the knob's `0 … 100` display remaps the old open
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
> models where Plaits uses its internal gate path. Because the base defaults to
> the maximum, positive modulation alone cannot raise it further; lower the
> host parameter or route `Ctrl/Const` with a negative Amount to create headroom
> for velocity/envelope modulation. `Ctrl/Const` with a positive Amount can also
> provide a fixed base when the host parameter is zero. On one-shot Plaits drum
> models (Snare, Bass Drum, Hi-Hat) the accent value is latched on each trigger;
> matrix and CLAP modulation are applied before the trigger, so velocity,
> envelope and constant offsets shape each hit. <a id="osc/fm att"></a>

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
> response centred near `1 Hz`. The modulation maps through that full range:
> `+100 %` reaches `50 Hz`, `−100 %` the `0.01 Hz` minimum and `0 %` leaves
> the current rate unchanged (the knob value in free mode, the synced rate
> with tempo sync on). In mono mode the LFO rate is global; in poly mode it
> follows the voice, and a global/mono LFO falls back to its base rate when no
> voice is active. See [LFOs](#LFOs). <a id="lfo/lfo2rate"></a>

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
> **Details:** Host parameter `LFO Shape Rounding` (`0 … 1`). The modulation
> offsets both the Rounding and the Curve parameter (each clamped to its own
> range), so with Saw/Triangle shapes it bends the curve and with Pulse/S&H
> it changes the rounding; with Sine/Random Smooth neither applies. See
> [LFOs](#LFOs). <a id="lfo/lfo2shape"></a>

---

### LFO/LFO2Shape

> **What:** Modulates LFO 2 shape rounding.
>
> **Effect:** Same shape-rounding behavior as `LFO/LFO1Shape`, applied to LFO 2.
>
> **Use:** Independent waveform character changes for the second LFO.
>
> **Details:** Host parameter `LFO2 Shape Rounding` (`0 … 1`). Like
> `LFO/LFO1Shape`, the modulation offsets both Rounding and Curve, each
> clamped to its range. See [LFOs](#LFOs). <a id="lfo/lfo1delay"></a>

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
> per voice; in mono mode it is global. In mono mode modulation affects the
> global fade-out, which also triggers on sustain-pedal lift, latch
> release/kill, all-notes-off and CLAP note release; Free ignores it.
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
> **Details:** Host parameter `LFO3 Shape Rounding` (`0 … 1`). Like
> `LFO/LFO1Shape`, the modulation offsets both Rounding and Curve, each
> clamped to its range. <a id="lfo/lfo3delay"></a>

---

### LFO/LFO3Delay

> **What:** Sets the delay time before LFO 3 starts for a voice (`0 … 7.5 s`).
>
> **Effect:** After note-on, LFO 3 waits for the delay time before its
> fade-in/output begins. Polyphonic per voice; global in mono-LFO mode.
>
> **Use:** Offsetting the third LFO against the other two, delayed tertiary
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
> **Details:** Host parameter `Seq Notes` is bipolar `-1 . +1`. The sequencer
> step values themselves remain unchanged; this destination offsets the note
> selection. Exception: with source `Seq/SEQ T`, this destination plays
> transposed notes instead of offsetting continuously; while that sequence
> runs, incoming MIDI notes only change its root note and do not start
> voices directly - see [Sequencer](#Sequencer). Other modulation sources
> (LFO, envelopes, random, mod wheel, aftertouch, velocity, pitch bend,
> `Ctrl/Const`) can still drive `Seq/Notes` as a quantised pitch offset and
> `Seq/Pitch` as a continuous pitch offset. <a id="seq/pitch"></a>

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
> **Details:** Host parameter `Seq Pitch` is bipolar `-1 … +1`. With source
> `Seq/SEQ T` this destination plays transposed notes (step advance starts a
> new note from the last played root note) instead of a continuous pitch
> offset — see [Sequencer](#Sequencer). <a id="seq/range"></a>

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
> movement. <a id="amp/volume sat"></a>

---

### Amp/Volume Sat

> **What:** Modulates the Amp Volume pre-stage gain into the master FX chain.
>
> **Effect:** Changes the input gain before the ER/Comp/Tape chain. When the
> AMP **SAT** switch is on, the boosted signal enters the soft saturation stage
> above unity; with SAT off the same destination is a clean linear gain. The
> modulation therefore follows the SAT button.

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
> **Details:** Host parameter `Aux Env Trig` (`0 … 1`). Edge-triggered.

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

