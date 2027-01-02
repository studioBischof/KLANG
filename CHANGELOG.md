# Changelog

## 1.7.6 - 2027-01-02

### Changes

- **Multicore voices (Settings -> MULTICORE):** new `Off | On` toggle for
  distributing active note stacks across worker threads (max. 4 workers,
  selected from physical core count; status line shows the chosen worker
  count). Stored globally as `multicoreMode` (`off`/`on`, legacy `auto` read)
  and `multicoreThreads` in `Documents/KLANG/ui/gui-state.json`; presets never
  change it. Off keeps the single-thread reference path; On falls back to
  single-thread for <2 active stacks, stealing/pending notes, paraphonic mode,
  non-mono random LFO shapes, small blocks (<96 samples) or an unavailable
  pool. Hidden manual override (`manual`, 2/4) remains for benchmarking.
- **Settings overlay:** the heading now reads **SETTINGS** (formerly
  `GUI OPTIONS`) and the layout is a three-column grid (**VALUE LABELS |
  ANIMATIONS | TOOLTIPS**, **USER FOLDER | MIDI | MCP SERVER**, **MULTICORE**)
  whose height grows with the wrapped hint texts; MIDI channel/CC dropdowns
  share the column width. `settings.json` schema 36 uses `multicoreOn` instead
  of `multicoreAuto`.
- **Preset tags:** the preset browser gains a tag filter column (**All Tags**,
  symmetric width growth, divider) and Save / Save As dialogs get tag chips
  with completion; tags are stored in the preset XML.
- **Voices:** maximum polyphony raised to 32 (default 16, preset
  `voiceCount` default 12).
- **Per-voice Amp and Voice Sum:** `ampVolume` and `ampSat` now run per voice;
  `voiceAmp` and the `Amp/Volume Sat` / `Amp/Sat` mod-matrix destinations are
  removed, and a neutral **Voice Sum** master input (`sumVolume`) joins the
  mix. Factory and user presets were migrated to the new schema.
- **Master FX overlay:** live Voice Sum meter, compressor transfer graph with
  live input marker and gain reduction, smoothed ballistics, redesigned
  ER/Comp layout, toned-down Envelope hover thickness and a gradient fill
  under the Master FX curve; the IR label/dropdown is vertically centred on
  the MIX knob; factory/user presets were migrated accordingly.
- **Multi-Edit:** modulation is shown beyond slider/rotary limits, thumb
  clamping spans the full width, and Voice Steal gains the **Carry Mod**
  option (keeps envelope levels and LFO phases on voice steal).
- **Master FX (bit-exact):** cached IR equal-power crossfade trig while the
  mix is settled, skipped flutter LFO cosines at zero depth, raw-pointer loops
  in IR/pre-delay/wow-flutter/crossfade, no redundant wet-buffer clear,
  branch/index wrapping in the wow delay, shared `coth` in tape hysteresis,
  stereo hysteresis pair in SSE2 doubles and the compressor input meter folded
  into the processing loop. All nulltest outputs remain byte-identical to the
  previous tree.
- **UI polish:** noise drag value display aligned to the dropdown text
  baseline (2 px overlay offset).
- **Landing page:** feature copy updated (Braids/Plaits polyphony, Multicore,
  ADSR/compressor envelope dots, Film theme wording); the hero screenshot is
  now clickable to toggle between Film Theme and the Master FX Chain view.
- **Tests/docs:** updated stale mod-matrix/LFO3 check indices and the Master-FX
  overlay focus expectation for the current layout; refreshed reference hashes
  to the already-intended per-voice amp / voice sum sound state; documented
  multicore architecture, stability caps and remaining optimization options in
  `docs/performance-optimization.md`.

## 1.7.5 - 2027-01-01

### Changes

- **Noise colour & filter shape:** two new choice parameters sit as
  underlined dropdowns in the title row above the noise sliders -
  `noiseColor` (**White Noise** / **Pink Noise** / **Brown Noise**) on the
  left and `noiseFilterMode` (**LP FILTER** / **BP FILTER** / **HP FILTER**)
  on the right. Pink uses a Kellet tilt filter, brown a leaky integrator
  with DC blocker; BP/HP use a 12 dB/oct TPT state-variable filter sharing
  the existing cutoff table (the filter slider shows the frequency in Hz
  while dragging). Defaults are White Noise + LP FILTER and keep the legacy
  sound. With only three entries each, clicking cycles to the next entry
  instead of opening a list. Hovering a dropdown describes the selected
  entry in one sentence without repeating its title words
  (`noiseColor.<index>` / `noiseFilterMode.<index>` in `Tooltips.json`).
- **Noise level +3 dB:** the noise layer is mixed 3 dB hotter overall
  (all colours, level-matched). The 14 factory presets that use noise had
  their stored `noiseLevel` scaled by 0.7071 so they sound exactly as
  before; older presets and DAW projects load with the new colour/shape
  defaults and otherwise keep their settings.
- **Film dropdown stepping rule:** dropdowns with up to three entries now
  cycle directly on click (hover triangles and arrow keys step back and
  forth); only four or more entries open the list. Every Film value
  dropdown now reserves the standard left arrow room (`valueArrowRoom` /
  `filmLeftBleed`, default in `MacroSixChoice`) so both hover triangles
  stay inside the field - documented as the standard rule in
  `docs/film-design-system.md`.
- **Noise drag value display:** while dragging a noise slider, the value
  appears behind the dropdown text when it fits in its half, otherwise
  centred in place of the dropdown (which hides during the drag, like the
  macro titles), on the same baseline as the dropdown title.
- **Mod-matrix slot labels:** source and destination slots share equal
  48 px value budgets; overflowing destination names are ellipsised with
  a small ellipsis in the slot (full name in the tooltip card), with the
  known overflows listed in the unit tests so a new one still fails.
- **Landing page:** the Modulation card now reads "12-Slot Mod Matrix"
  (twelve slots, 131 destinations).
- **Settings project link:** the clickable URL at the bottom of Settings
  now points to the landing page (`studiobischof.github.io/KLANG/`, and
  correspondingly `studiobischof.github.io/SCHLAG/` in SCHLAG) instead of
  the GitHub repository.

## 1.7.4 - 2027-01-01

### Changes

- **LFO scope display:** the LFO scope samples at fixed screen columns,
  advances its scroll position fractionally with elapsed time and calms steep
  transitions in the display copy only (short bridge ramp, mild blur and a
  per-column slope clamp), so sharp MSEG edges and LFO retriggers scroll left
  as a stable continuous trace without flicker, breaks or near-vertical
  strokes. The ring buffer and audio path are untouched.
- **Mod-matrix Amp destinations:** the pre-stage destination is now named
  `Amp/Volume Sat` (formerly `Amp/Amp Volume`; saturation follows the Amp Sat
  switch, closed slot abbreviation `Vol Sat`). `Amp/Volume` stays the always
  clean per-voice gain path.
- **AMP SAT switch:** a new `SAT` button sits directly above the Amp Volume
  knob (centred on the knob), toggling the amp saturation stage and its outer
  ring (`ampSat` host parameter, default on). With SAT off the Amp Volume knob
  is a clean linear gain and the saturation ring disappears in the AMP panel
  and in the MASTER FX CHAIN overlay, which also has a `SAT` button left of
  the Amp Volume knob (centred on knob height). The switch is also reachable
  as the `Amp/Sat` mod-matrix destination and as a Multi Edit trigger target.
  Its tooltip reads "Soft saturation on volume from center to max."
- **MSEG editor Undo/Redo buttons:** `UNDO` and `REDO` buttons sit in the
  title row left of the LFO knobs, greyed out when their stack is empty, and
  mirror `Ctrl+Z` / `Ctrl+Shift+Z`.
- **Mod-matrix Amount live preview:** hovering or dragging the Amount slider
  of a normal matrix row now shows the live modulation on its destination
  control in white, matching the Multi SHOW live marks (without numeric chip).
  The live source value is published for every matrix slot now.
- **Mod-matrix slot actions:** right-click the left slot switch for `Copy`,
  `Paste` (greyed out while nothing has been copied) and `Remove`. Copy takes
  the whole slot including Multi targets; Paste overwrites the clicked row;
  Remove shifts the following rows up and resets the freed tail row (at least
  one row stays visible). Press and hold the slot switch (350 ms) and drag to
  reorder rows live within the visible page; edit/show states follow the row.
- **Mod-matrix layout:** the Amount slider now spans the full 92 px
  right-hand column shared with the EDIT/SHOW buttons (4 px gap to DEST);
  the Multi Edit DONE button is 17 px high and vertically centred in the
  visible gutter between the panel bottom and the amber frame (2.25 px
  above and below).
- **MSEG preview:** the LFO panel MSEG preview is static (no playhead or
  60 Hz animation), shows its hover `EDIT` chip centred over the graph and
  omits the baseline for unipolar curves (zero line only when bipolar values
  can be negative); the MSEG editor keeps the scrolling vertical playhead bar
  without the dot on the curve.
- **Sequencer Notes button:** new `NOTES` button right of the Rate/Division
  knob switches the 5-step sequencer directly into note mode (host parameter
  `seqNotesMode`, "Sequencer Note Mode"). It plays the step values as notes
  at full depth without a mod-matrix routing; incoming MIDI notes set the
  sequence root pitch, exactly like `Seq/SEQ T` routed to `Seq/Notes`.
- **Sequencer arp patterns:** the SEQUENCER title bar now has a pattern
  dropdown on the right with classic arpeggio step presets (`3 Up/Down`
  major/minor, `4 Up/Down` major/minor plus `4 Up-Down`,
  `5 Up/Down/Up-Down`). Selecting a
  preset writes all five step faders, enables the steps and sets the Range;
  manual edits show `CUSTOM` until the values match a preset again.
- **Sequencer note readouts:** in sequencer note mode (NOTES button or
  `Seq/SEQ T` routed to `Seq/Notes`/`Seq/Pitch`) the step value readouts show
  the resulting note names (`C4`, `E4`, `G4`, ...) against the last MIDI root
  note instead of the normalised numeric values.
- **Sequencer panel reveal:** loading a preset (or restoring a project state)
  with active sequencer note mode automatically shows the SEQUENCER panel
  instead of AMP ENVELOPE, making the source of the sound visible.

## 1.7.3 - 2026-12-28

### Changes

- **Hover keyboard operation (KLANG and SCHLAG):** hovering a dropdown, knob,
  slider, toggle or toggle button routes the arrow keys straight to it without
  clicking first (fine step on knobs/sliders, item stepping on dropdowns,
  toggling on switches/buttons). Hovering now also takes the keys from a
  previously clicked/focused control until the pointer leaves; open popups,
  dialogs and text fields keep their keys. Shared helpers cover plain JUCE
  combo boxes and on/off buttons, and SCHLAG uses the same hover layer with
  its custom widgets (power/LFO sync toggles, scope mode, send matrix,
  sequencer grid, RANDOM voice switches).
- **Update check no longer fails on GitHub API rate limit:** the Settings update
  notice now reads the public Atom feed (`releases.atom`) first, which is not
  subject to the 60 requests/hour unauthenticated REST-API IP limit (shared NAT
  addresses exhaust it regularly, the API then answers 403 and the plugin
  silently showed no notice). The REST API remains as fallback. Regression
  check added to `--check-mcp`.
- **MCP server (AI control):** Settings → **MCP SERVER** toggles a local
  Streamable-HTTP MCP server on `http://127.0.0.1:61170/mcp` (bound to
  127.0.0.1 only), with **Off | On**, **Copy URL** to the clipboard, a status
  line and a short hint. The preference is stored as `mcpEnabled` in
  `Documents/KLANG/ui/gui-state.json`; the server also runs while the editor
  is closed and stops with the plugin instance. Tools: `get_info`,
  `list_parameters`, `get_parameter`, `set_parameter`, `set_parameters`,
  `list_models`, `set_model`, `list_presets`, `load_preset`, `save_preset`,
  `note_on`, `note_off`, `all_notes_off`. Remote MCP clients (e.g. OpenCode)
  connect with type `remote` and URL `http://127.0.0.1:61170/mcp`.
- **GitHub update notice:** When a newer release exists on GitHub
  (`studioBischof/KLANG`), the Settings footer shows
  `KLANG v1.7.3 – an update is available on GitHub: v…` as plain status text
  next to the version (not a link; the project URL line below stays
  clickable). The version line is normal bold white text.
- **GUI OPTIONS layout:** two-column grid (`VALUE LABELS | ANIMATIONS`,
  `USER FOLDER | MCP SERVER`), followed by the full-width version footer and
  `THANKS TO THE OPEN SOURCES FROM` credits. The Value Labels hint wraps
  inside its column; the MCP section has a short explanation text. Keyboard
  focus rings on the IR dropdown and footer link tightly wrap their text
  instead of the full clickable field; the hidden update label in SCHLAG is
  no longer focusable.
- **Audio fix (preset switch):** rebuilding the IR low-cut coefficients in
  place used the raw six-element `ArrayCoefficients` layout (including `a0`)
  for JUCE's five-element normalized coefficient stores, making the filter
  unstable when a preset changed `irLowCut` (full-scale noise burst on the
  Init → tutorial preset switch). The five normalized values are now copied
  correctly; `--check-preset-fade` covers both tutorial presets.
- **Shared UI kit:** renamed the legacy theme target from `klang_ui_legacy` to
  `schlag_ui` (legacy V05 family used by SCHLAG); SCHLAG links `schlag_ui`.
  Added shared `GithubUpdateCheck.h`, `McpServer.h` and
  `McpParameterTools.h`; `--check-mcp` adds a gate check (40 gates total).
- **SCHLAG companion release:** SCHLAG 1.1.3 ships the same update notice and
  MCP server (port 61171) with its own kit/preset/pattern tools.

## 1.7.2 - 2026-12-28

### Changes

- **Design system / UI kit:** shared Film tokens (`film::space`,
  `film::layout`, `film::state`) and layout helpers (`shared/core/ui/FilmLayout.h`)
  replace magic numbers in LFO, Voices, Mod Matrix and Sequencer layouts;
  overlay paddings are tokenized; disabled contrast is aligned to 42-50 %
  text / 32 % icons; tooltip policy and empty states are documented.
- **Keyboard focus & accessibility:** every custom control (including
  envelope/filter graphs, add-row, curve buttons, link labels and chain
  arrows) is reachable by Tab/Shift+Tab, operates with arrows and Enter/Space,
  and exposes a title, description, value and action through JUCE
  accessibility (`shared/core/ui/UiAccessibility.h`). Overlays, dialogs and
  open lists trap focus; the Master FX overlay tab order follows its top row
  left-to-right (Amp Volume, FX switch, ER, COMP, TAPE, Master Volume) and
  then the sections ER -> COMP -> TAPE. The focus ring appears only during
  keyboard use and clears on Esc or mouse click. `--audit-interaction` now
  checks tab order, focus traps, activation and accessibility labels.
- **CPU/GPU parity:** the CPU Film post-process (`FilmEffect`, snapshots and
  CPU-only builds) now uses the same half-resolution 2x2 bright pass,
  separable 9-tap Gaussian blur, bilinear composite, design-space grain with
  the GPU Y orientation, and bounded bilinear dropdown halo as the GPU path;
  the `MonitorEffectGL` context-loss retry is covered by timer and
  `visibilityChanged` reconnect.
- **Docs & landing page:** obsolete legacy design/CRT/video docs are archived
  and linked; `docs/ui/film-postprocess.md` documents the current Film
  post-process; landing page feature 04 now highlights accessibility and UX
  with shortened feature copy; screenshot refreshed.

## 1.7.1 - 2026-12-28

### Changes

- **Phase B cleanup:** removed KLANG-only legacy code paths (Video theme,
  theme XML/palette infrastructure, CPU CRT monitor path, old KLANG-local
  legacy theme paint/layout branches); legacy paths in `shared/` stay for
  SCHLAG until Phase C.
- **Film UI polish:** the preset title sits left-aligned with a 16 px gap to
  the Prev/Next buttons; the `FX:` title has no underline; the Amp Volume
  saturation ring moved a quarter closer (also in the Master FX overlay); the
  old PRE/POST/LFO labels inside the SCOPE display are gone.
- **GPU:** dropdown halo now renders in its own bounded pass around the open
  list rects; GL context loss retries via CPU fallback and reconnect; the
  fullscreen context state stays fresh per frame (fixes partial repaint);
  CPU/GPU bloom/grain parity is documented honestly.
- **CPU/DSP:** Phase Weave's four harmonic voices run jointly via SSE2 and
  internal-stereo voices share SIMD filter packs (bit-identical audio, about
  20 % less CPU in the 12-voice Phase Weave case); Braids / Plaits model
  descriptions for multi-source models show their source factor `(x2/x3/x4/x8)`.
- **Effective unison display:** models with internal sources show the
  effective source count (`unison x internal`, limited by Voices) in the
  Unison readout; single-source models are unchanged.
- **GUI OPTIONS:** the CPU-fallback notice appears first, before VALUE LABELS,
  with a white bold `FILM RENDERER: CPU FALLBACK!` title (forced mode adds
  `(FORCED)!`).
- **Landing page:** partner link neutral text with only a red underline,
  Title Case feature headings, "Film Theme" chip and download table Theme row
  removed, screenshot refreshed; optional `KLANG_CPU` VST3 build variant
  (`-DKLANG_CPU_VARIANT=ON`, CPU film fallback only).

## 1.7.0 - 2026-12-28

### Changes

- **KLANG is Film-only:** the Film theme is the only visual identity and the
  default of the normal KLANG build. The title-bar theme click and the theme
  selection/style/CRT controls in **GUI OPTIONS** are gone; the overlay keeps
  Value Labels, Animations, User Folder and Credits. The separate `KLANG-Film`
  test VST is retired -- `KLANG.vst3` / `KLANG.clap` are the Film build.
- **GUI state v10:** `Documents/KLANG/ui/gui-state.json` stores only
  theme-neutral options (Value Labels, Animations and graph toggles). Legacy
  `theme`, per-theme style and CRT/monitor keys are ignored and stripped;
  `gui-state-film.json` is accepted once as a migration source when
  `gui-state.json` does not exist. Presets remain sound-only.
- **Unified numeric value display:** editor and host/DAW use one formatter
  (`shared/ParameterFormatting.h`). No percent signs or percent scaling:
  unitless values are normalised (`0.000 … 1.000` / `-1.000 … +1.000`),
  physical values carry meaningful units (`dB`, `Hz`/`kHz`, `ms`/`s`,
  `st`/`ct`, `:1`), decimals derive from the finest fine-mode resolution, and
  positive dB/st/ct/bipolar values carry `+`. ADSR times show real `ms`/`s`
  for Amp, Filter and Aux envelopes. Values are parsed back from the same
  display notation.
- **Keyboard focus layer:** Tab / Shift+Tab walks the visible controls in
  visual order and highlights the focused control with a white focus outline
  only for keyboard navigation; arrow keys edit the focused control,
  Enter/Space activates buttons, Esc or a mouse click clears the highlight.
- **Film CPU fallback:** when the GPU post-process is unavailable (or forced
  via `"filmCpuFallback": true` in `Documents/KLANG/ui/gui-state.json`), the
  layout, colours and static background film grain (a cached tiled overlay,
  no full-canvas CPU effect) stay intact while glow and dropdown halo are
  omitted. GUI OPTIONS shows a CPU-fallback notice that the Film design is not
  reproduced 100 %.
- **GPU-Film-Bloom als Zwei-Pass:** Der Film-Glow nutzt jetzt Bright-Pass in
  ein halb aufgelöstes Offscreen-Ziel plus separablen 9-Tap-Blur (H/V) und
  einen einzelnen Bloom-Sample im Composite statt 24 Vollbild-Taps pro Pixel;
  Optik (Schwelle, Gamma-Boost, additive Gewichtung, Grain/Halo danach) bleibt
  erhalten, große Fenster/schwache GPUs werden deutlich entlastet.
- **Performance and robustness:** faster scope trigger/window and paint path,
  batched scope publishing, filter-pack prefiltering and bitmask voice
  tracking, cached Master FX parameter pointers, cached FilmEffect prefix
  buffer, GPU `designSize` uniform for docked windows, plus the OpenGL
  graphics-context resize crash fix. Film look quality is unchanged.
- **UI polish:** popup-menu text colour, menu height and rec-dot spacing
  refined; consistent cursor policy (hand for buttons/links/dropdowns,
  standard arrow for sliders/rotary/vertical controls) across the shared UI.
- **Shared UI kit API 2:** neutral `klang_ui` core, explicit
  `klang_ui_legacy` (SCHLAG, old themes) and `klang_ui_film` (KLANG/Film)
  targets; SCHLAG selects the legacy family explicitly.
- **Docs, screenshots and landing page:** the landing page and manual are
  redesigned for the Film identity and new numeric display; the release
  package includes `screenshot-film.png` instead of the legacy theme
  screenshots.

## 1.6.13 - 2026-12-25

### Changes

- **Theme contrast pass (no layout or sound changes):**
  - **Dark:** the five primary sections are lifted slightly more (`darkAlpha`
    `0.106 -> 0.118`, effective panel `#262C34 -> #282E37`) with a slightly
    clearer primary frame (`#373E48 -> #39404A` against the lower-panel
    hairline `#2A2D32`). Dropdown surfaces stay unchanged.
  - **Mid-Dark:** knob caps are minimally darker (`controlCap`
    `#383E48 -> #343A44`, effective under the section tint
    `#485163 -> #454E5F`) while the primary/secondary panel balance stays
    unchanged. The idle SCOPE display gains a subtle 3x3 background grid using
    the existing scope grid token (`scopeGrid` `#2E343F -> #3C4452`,
    drawn at 75 % alpha in Mid-Dark only).
  - **Cream:** inactive buttons get a clearer 1 px contour
    (`segInactiveBorder` `#CFCAC0 -> #ABA59A`; dimmed in secondary sections
    `#BAB6AD -> #9A948B`), small description text darkens slightly
    (`labelGray` `#6D6962 -> #635F59`) and inactive tab labels darken
    (`mutedGray` `#9A958C -> #807B73`). Inactive button fills, the warm
    cream/stone balance and the dimmed curve-display wells remain unchanged.
- **Shared design library:** `shared/KlangTheme.h` and
  `shared/ui/ScopeComponent.h` are the canonical tokens/paint path for KLANG
  and SCHLAG; the SCHLAG submodule is bumped to this release and its docs and
  Mid-Dark landing-page `--cap` mirror `#343A44`.
- **Docs, screenshots and landing page:** README, landing page, manual,
  design-system notes and `design/DESIGN_COLOURS_CREAM.md` document the refined
  values; all three theme screenshots are regenerated with new cache keys and
  the landing-page Mid-Dark palette follows the new control cap. No layout,
  spacing, typography, panel geometry, preset or audio changes.

## 1.6.12 - 2026-12-25

### Changes

- **Editor layout rework:** The right column now keeps **GLIDE** and **HOLD**
  as titled rows inside the **VOICES** card (no separate GLIDE/VOICE HOLD
  panels). **VOICES** is 436 px tall like the OSC section, with matching
  visible group spacing, and **AMP** is 162 px tall like SCOPE.
- **Balanced column grid:** FILTER, FILTER ENVELOPE and AMP ENVELOPE form a
  338 px top row (all three graphs 128 px high); FILTER MODS, LFO and
  MOD MATRIX form a 260 px bottom row. LFO moved below FILTER ENVELOPE and
  AMP ENVELOPE moved above MOD MATRIX; MOD MATRIX fits a full five-row page.
- **LFO compact row:** Rate, Delay, Fade In and Fade Out share one 4-knob row
  (ADSR-sized knobs) with short labels `RATE`, `DELAY`, `FADE IN`, `FADE OUT`
  and larger vertical gaps; the knob row sits at the bottom of the card.
- **AMP layout:** `VEL > AMP` and `LFO1 > AMP` are stacked as smaller 28 px
  knobs on the left; the full-size **Volume** knob (44 px body + saturation
  ring) sits on the right.
- **Section emphasis per theme:** OSC, FILTER, FILTER ENVELOPE/AUX ENVELOPE,
  AMP ENVELOPE/SEQUENCER and VOICES are highlighted against the remaining
  sections. Dark and Mid-Dark lift the primary sections (including controls)
  via a soft tint; Cream keeps the primary cards at `#F4F1EC`, dims the
  secondary sections by 10 %, and uses a lighter graph well `#E4E1DB` for
  the Filter and Envelope displays.
- **Overlay backgrounds:** the Settings overlay and the MASTER FX CHAIN
  overlay use the theme's primary highlight background (`#262C34` Dark,
  `#3F4757` Mid-Dark, `#F4F1EC` Cream). Dropdown sheets, popups, tooltips
  and browser menus keep their existing overlay colours.
- **UI configuration migration:** older `voices.json`, `filter.json`,
  `filterEnv.json`, `auxEnv.json`, `ampEnv.json`, `amp.json`, `lfo.json`,
  `lfo2.json` and `lfo3.json` files are detected as stale and rewritten with
  the new section layouts.
- **Docs and screenshots:** README, landing page, manual, design-system notes
  and the three theme screenshots are refreshed for 1.6.12. No sound or
  preset-format changes.

## 1.6.11 - 2026-12-24

### Changes

- **Filter response and live spectrum graph:** the FILTER panel now shows a
  measured response curve for the current filter type, subtype, cutoff,
  resonance, drive and makeup. A restrained, theme-neutral area behind the
  curve displays the live frequency spectrum of the filtered signal (voice mix
  after the filter, before master FX).
- **ADSR graph and knob redesign:** Filter, Aux and Amp envelopes show an
  interactive A/D/S/R graph above four rotary knobs (Attack, Decay, Sustain,
  Release). Knobs show their caption normally and the current value while
  dragged (also in the global Hidden numbers mode). Clicking Attack, Decay or
  Release graph segments cycles `Linear -> Curve Up -> Curve Down`; hovering
  highlights the segment line in red. The active mode lives only in the ENV
  MODE dropdown; no mode text is drawn inside the graph.
- **Live playheads for learning:** when enabled, white playhead dots - one per
  distinct active voice - move along each envelope curve and show where played
  notes currently are. Sustains and unison stacks are deduplicated.
- **Settings > ANIMATIONS: Off | On | Icon:** `Off` hides all live graph
  animations and hover icons, `On` keeps them permanently active without
  icons, and `Icon` (default) shows a hover button on each graph to toggle that
  graph individually (bar-spectrum icon for the filter; three equal circles
  with two fading motion-blur circles for the ADSR graph). Per-graph states and
  the mode are stored globally in `gui-state.json` and stripped from presets;
  animations are intended as a learning aid for beginners.
- **Graph performance:** hidden graphs pause their timers; filter response and
  envelope curve paths are cached; filter response measurement reuses scratch
  buffers and uses a 4096-point sweep/FFT; the live spectrum uses a 2048-point
  FFT, skips ring/FFT work during silence and the audio-thread ring publishes
  its write cursor once per block instead of once per sample.
- **Master FX overlay:** Amp Volume and Master Volume knobs now share the same
  body diameter and vertical alignment, with extra cell height keeping the Amp
  Volume saturation ring clear.
- **Manual and docs:** manual documents the graph interactions, animation
  modes, beginner learning-aid note, global storage and the master FX knob
  change; screenshots and landing page are refreshed for 1.6.11; unit tests
  cover envelope playhead publishing and the filtered-spectrum tap (1404
  checks).

## 1.6.10 - 2026-12-23

### Changes

- **Preset browser and shared browser:** the shared `BrowserPopup` gains
  optional hierarchical folder columns (up to four columns, pointer-anchored
  when the subfolder sits low in the list) and taller subfolder columns; the
  preset browser adds a root divider before root presets and hover guards that
  keep the open folder steady while moving the mouse.
- **Keyboard operation:** closed dropdowns and open browser lists can be
  navigated with arrow keys, `Home`/`End` and `Return`/`Space`; closing a
  browser restores focus to the opener and the selected popup row uses the
  accent-red bar. Keyboard stepping always follows the displayed order for
  presets, filters, models, mod source/destination and generic choices.
- **UI text:** the TRIM description now reads "Model level before filter".
- **Factory content and manual:** factory presets are limited to Init and the
  factory subfolders; tutorial presets/docs were removed from the shipped
  manual; the preset context menu label is now "Show File in OS".
- **Docs and landing page:** 1:1 screenshots at native size, refreshed
  safety/performance and UX cards, SCHLAG partner link, logo in manual intro.
- **Tooling:** vendored JUCE/clap build helpers are tracked in git, CI checks
  run on published releases and manual dispatch, and
  `PolyLevelMeter::refreshFromPeak()` is available for offline snapshots.

## 1.6.9 - 2026-12-21

### Fixes

- **Plugin window opens immediately again (VST3 and CLAP):**
  `parsePresetXmlFile()` no longer converts every preset to a string and
  rebuilds it character by character. A raw byte scan skips the repair pass
  for presets without `&`; files with `&` get a single linear entity check and
  chunked repair only when a bare ampersand is found. `refreshPresetList()` in
  the editor constructor dropped from ~6–8 s to ~0.3 s (legacy `High&Saw.xml`
  and all unit tests behave as before, 1393 checks).
- **Sine-wave logo spacing:** the gap between the G and the wave is doubled to
  2.2 px (`headerTitleWaveGapScale = 0.0846`) in the plugin header, vector
  sources (`design/logo/`), docs and previews.
- **Landing page:** the sine-wave mark is positioned relative to the text like
  the synth header (1.54 × cap height, centred on the cap height, 2.2 px gap at
  26 px) in the brand line and hero title; the three theme screenshots were
  refreshed with the wider gap.

## 1.6.8 - 2026-12-21

### Changes

- **Sine-wave header logo:** the red full stop after the KLANG wordmark is
  replaced by three vector sine waves right after the G. One full period with
  a shared start/end point, amplitudes 100/74/50, attenuation 38 %/62 %/100 %
  (the smallest wave in the highlight red), 12-unit stroke on all three waves,
  round caps, no glow. Height 24 px (1.54 × cap height), gap to the G 1.1 px;
  the 10.5 px subtitle keeps 5.4 px clearance. Shared geometry tokens in
  `shared/KlangTheme.h`, painting in `LogoLabel::setShowTitleWaves`
  (`shared/ui/PolyWidgets.h`), vector sources and header previews under
  `design/logo/`.
- **Mid-Dark is the default theme:** a fresh install (no `gui-state.json`)
  starts in the Mid-Dark theme (slot 2). Existing saved themes, per-theme
  styles and preset/theme independence stay unchanged. Docs, manual, README,
  landing page palette and the landing-page default screenshot are updated to
  Mid-Dark; Dark and Cream remain as variants in the toggle.
- **Screenshots:** `docs/screenshot-dark.png`, `screenshot-light.png` and
  `screenshot-middark.png` refreshed with the new logo; the landing page and
  README now default to the Mid-Dark screenshot, and the landing page uses the
  sine-wave mark in header, hero title and favicon.
- **Shared UI kit (`klang_ui`):** `BrowserPopup` moved from `src/` to
  `shared/ui/`; the shared headers build as the CMake target `klang_ui` and are
  consumed by KLANG (and sibling VSTs); vendor include directories are marked
  `SYSTEM`, and shared build options (`KLANG_CUSTOM_FONT`, `KLANG_VIDEO_THEME`,
  `KLANG_THEME_CUSTOMIZATION`) come from the shared target.
- **Preset and undo robustness:** Undo/Redo only steps a pending
  "Load Preset" entry and clears its pending flag when superseded; a host state
  restore invalidates stale preset-load timers; target-only global UI keys
  (monitor settings, save-dialog state) no longer leak into restored states;
  saving a preset strips per-theme `monitorOn*`/`monitorCurve*`/`monitorScan*`/
  `monitorGlow*` keys.
- **Audio/DSP fixes:** oscillator family switches keep the current fade gain
  and do not restart the fade when the shape changes mid-fade (returning to the
  current family cancels the switch); tape-loss FIR/IIR coefficients are
  cached in `prepare()` so switching `tapeSpeed` never allocates on the audio
  thread; the gated preset fade-out age saturates; dead code removed (unused
  single-point LFO wrapper, duplicate SSE branch, unused tape-mod constants).
- **Tests and tooling:** unit tests expanded to 1385 checks (preset names/XML
  repair including bare `&`, preset migrations/idempotency, preset undo/host
  snapshot, tape hysteresis `|M| ≤ 20` invariant); `shared/EnvVar.h`
  (`_dupenv_s`), `src/PresetFileUtils.h`; clang-tidy 0 warnings/0 errors,
  MSVC `/analyze` 0 warnings, UBSan ignore list (`tools/ubsan-ignorelist.txt`);
  `KLANG_RUN_CHECKS_AFTER_BUILD` defaults to `OFF`; reproducible release
  package `tools/release.ps1` and GitHub Actions workflow
  `.github/workflows/checks.yml`.

## 1.6.7 - 2026-12-21

### Changes

- **Mid-Dark theme:** a third V05 theme between Dark and Cream (BG `#23272E`,
  panel `#2D323B`, well `#20242B`, scope `#16191E`, border `#434A56`,
  knob body `#383E48`, active button `#4A5260`, primary text `#D8DDE6`,
  active text `#F0F3F8`, muted text `#9AA3B2`, accent `#D93B3B`). GUI OPTIONS
  shows the toggle row **Dark | Mid-Dark | Cream**; clicking the KLANG title
  cycles Dark → Mid-Dark → Cream.
- **Dropdown and overlay polish:** Cream menus use a light sheet (`#F6F4EF`)
  with a soft broad drop shadow, 1 px ink contour, red focus hairline and roomier
  two-line rows (48 px); Dark menus use `#1A1E21` with a fine border and a deep,
  tight contact shadow, plus a subtle 9 % dimmer behind long menus. Explanation
  tooltips use the same overlay surface and a stronger contour so they no longer
  match the hovered/active row tone.
- **Live theme palettes without rebuilding:** `Documents/KLANG/ui/theme-palettes.json`
  is generated on first start with every V05 colour slot for `dark`, `cream`
  and `midDark`. Edit hex values (`RRGGBB` or `AARRGGBB`) and choose
  **Settings → USER FOLDER → Rescan Folder** (or reopen the plugin) to apply
  them without a rebuild. Missing/invalid values fall back to the factory
  colours; a background customised with the BACKGROUND controls keeps priority.
- **Persistence:** `gui-state.json` schema v9 adds Mid-Dark as slot 2 and moves
  the optional internal Video theme from slot 2 to slot 3; Cream keeps slot 1.
  `settings.json` schema 24 adds the `Mid-Dark` label. Existing theme state and
  Cream customisations are migrated automatically.
- **Docs and landing page:** manual, design documentation, README, changelog and
  the landing page describe the three themes and live palette file; the landing
  page includes the Mid-Dark screenshot and theme switch.
- **Audio safety output stage (0 latency):** replaced the hard clamp at
  `+/-4.0` (+12 dBFS) with a stereo-linked soft ceiling near `-0.1 dBFS` (tanh
  knee from `0.95`), a gated 12 kHz post-ceiling low-pass while limiting, and a
  gated 4x cascaded 20 Hz DC/subsonic high-pass after the master FX chain that
  only engages on real DC/subsonic content (bit-identical below the thresholds).
  All limits live in `tools/audio-safety-limits.json`, generate
  `AudioSafetyLimits.h` in CMake, and are mirrored into the docs automatically.
- **Tape hysteresis stability fix:** `TapeHysteresis::process` now bounds the
  magnetization `M` symmetrically (`|M| > 20` or non-finite -> `M = 0`). A
  negative RK2 runaway at extreme tape settings could previously collapse the
  tape output into a large negative DC and silence (reproduced with the
  "Too Loud" preset); the regression is covered by the audio-safety matrix.
- **Verification pipeline:** new headless `tools/run-checks.ps1` (36
  `KLANGRender` gate checks incl. `--check-audio-safety` with 225 cases,
  `--unit-tests`, `--verify-layout`, `--validate-content`, `--audit-interaction`,
  deterministic nulltest hashes, advisory benchmark baseline, docs sync, user
  `gui-state.json` guard). Post-build coupling runs it after every VST3/CLAP
  build (`KLANG_RUN_CHECKS_AFTER_BUILD`) and a pre-push hook runs it before every
  push.
- **Static analysis / sanitizers:** `.clang-tidy` + `tools/run-static-analysis.ps1`
  (`tidy`, MSVC `/analyze`, MSVC ASan, ClangCL UBSan with project-source
  filtering); documented in `docs/static-analysis.md`.
- **Docs:** consolidated state-machine reference (`docs/state-machines.md`),
  audio-safety reference (`docs/audio-safety.md`), archived obsolete status
  notes under `docs/archive/`, refreshed `NEXT-SESSION.md`; factory content
  synced from the user folder (presets, themes, tutorials).

## 1.6.6 - 2026-12-20

### Fixes

- **Cream dropdown hover/selection:** list rows in dropdowns (preset, model
  and filter browsers) and native popup menus now use a dedicated
  `list::rowHighlight` colour: lighter on hover/selection in Dark, darker in
  Cream (`#D8D4CC` on the `#EFECE6` panel) so the active row is clearly
  visible. The selected row keeps its indicator bar.
- **Subtitle:** KLANG's header subtitle is now **"MI inspired polyphonic
  Synthesizer"** (editor, README, design documentation and landing page).
- **Screenshots:** `docs/screenshot-dark.png` and `docs/screenshot-light.png`
  (README, landing page and release archive) were refreshed with the new
  subtitle.

## 1.6.5 - 2026-12-20

### Changes

- **Paper theme renamed to Cream:** the second theme is now labelled
  **Cream** in GUI OPTIONS, theme slot names, the manual, README, design
  documentation and the landing page. Internal theme identifiers and the
  `paper` settings key stay unchanged for compatibility; the GUI settings
  schema is bumped to 23 so existing `settings.json` files pick up the new
  label automatically.

## 1.6.4 - 2026-12-20

### Changes

- **Compressor is stereo-only:** the M/S mode, Side controls, Stereo/M/S
  toggle, Link, Mid/Side Solo and the Mono check were removed. The compressor
  is now a normal stereo-linked bus compressor (one detector on
  `max(|L|, |R|)`, one shared gain). Parameter IDs for the shared controls
  (`compThrMid`, `compRatioMid`, `compAttackMid`, `compReleaseMid`,
  `compMakeupMid`) are kept so existing presets still load; obsolete
  `compMode` and Side parameters are ignored. Existing M/S preset thresholds
  were adjusted by about -3 dB (stereo sources) or -6 dB (centred sources) to
  approximate the previous amount of compression in Stereo mode.
- **Compressor Auto Gain helper:** a runtime-only **Auto Gain** button in the
  freed Mid-Solo cell. While active, changing Threshold, Ratio, Attack or
  Release measures the required Makeup once over a short window and writes it
  into the Makeup knob; the value then stays fixed until the controls change
  again. Input level changes do not retrigger it. The Makeup knob is greyed
  out while Auto Gain is active; the resulting Makeup value is stored in the
  preset, the Auto Gain state is not.
- **Early Reflections Mix range:** `IR Mix` now spans `0 … 25 %` (was
  `0 … 50 %`), giving twice the knob resolution for the useful range. Older
  values above 25 % are clamped to 25 % on load and in the factory presets.
- **Tape Drive is gain-normalised:** Drive now changes only the saturation
  curve/character, not the level, even without Auto Gain. Its range starts at
  `0.2` (was `0`) so the signal no longer fades out at minimum Drive. Old
  states/presets are compensated once by shifting `Tape Output Gain`; factory
  presets carry a `tapeDriveGainComp` marker.
- **Tape Auto Gain helper:** a runtime-only **Auto Gain** button under
  Saturation writes the required `Tape Output Gain` once when Drive,
  Saturation, Bias, Input or Speed change, then holds until the controls
  change again. The Output knob is greyed out while active; the resulting
  Output value is stored in the preset.
- **Tape layout:** controls now read `Input → Saturation → Drive → Bias →
  IPS Speed → Output`. Input Gain, Drive and Bias are greyed out while
  `Saturation = 0` (hysteresis bypassed). The small **Sync** buttons sit
  right of the Wow Rate and Flutter Rate knobs, vertically centred on the
  knob circles with a 7 px gap.
- **Master FX overlay:** the panel is now only as wide as the two upper
  sections (ER and stereo COMP, 3 columns each); the Close button sits in a
  footer row below the Tape frame and the panel height grew to fit it.
- **Tutorials and docs:** compressor tutorial, mono/stereo Master FX Chain
  tutorials, manual, README, landing page and factory preset descriptions
  were updated for the stereo compressor, Auto Gain helpers, the 25 % IR Mix
  range and the new Tape controls.

### Fixes

- **Tape Output gain range:** the tape stage's Output control spans
  `-30 … +30 dB` around its `+15 dB` null (internal `-15 … +45 dB`, same
  0.5 dB steps and display offset), so heavily driven Drive/Saturation
  settings can be trimmed down far enough.
- **Master FX overlay top row:** packed left with visible-edge gaps:
  Undo/Redo buttons (mirroring the title bar with UNDO/REDO captions), Amp
  Volume, a naturally sized ER/COMP/TAPE chain box, Master Volume and the
  level meter.
- **Master FX overlay background:** the V05 overlay panel uses the same page
  ground as the main editor and GUI OPTIONS (Warm Paper `#E5E2DC`, Dark
  `#0E0F11`) instead of the darker legacy overlay floor.
- **Centre-readout knob pointers:** the inner end of the rotary pointer is
  pulled 1 px outward on knobs with a centred value readout, so a minus sign
  does not touch the marker.

## 1.6.3 - 2026-12-19

### Fixes

- **Hover explanations (Master FX overlay):** tooltips now dismiss
  immediately when the pointer leaves the anchor (transform-safe hit test for
  the scaled overlay panel) or when clicking anywhere else, auto-hide after
  4 seconds, and reset when the overlay closes instead of lingering over the
  knobs.
- **OSC model dropdown rows:** two-line model rows are now 44 px high with
  compact 20 px name/description line boxes (2 px padding top/bottom) instead
  of a wide gap. The selected-row marker bar is a row-derived capsule (2 px
  inset top/bottom, 4 px wide, 2 px radius) spanning the full row height in
  all dropdowns (22 px single-line, 40 px two-line).
- **GUI OPTIONS layout:** the Dark/Paper toggle is a joined segmented control,
  and the theme toggle, VALUE LABELS and USER FOLDER buttons are compact,
  content-sized and left-aligned instead of spanning the full panel width.
  The overlay relayouts after a theme switch so the compact layout applies
  immediately.
- **Terminal theme removed:** only **Dark** and **Warm Paper** remain selectable
  in the theme toggle; Terminal palette/defaults and its factory theme XMLs
  (plus stale Inverse presets) were removed. Saved Terminal selections fall
  back to Dark; optional Video moves from slot 3 to 2 (gui-state schema 8,
  including old theme-default XML cleanup).
- **Theme customization is now an internal build option:** the three theme
  style columns (TEXT + LINES + FILLS, BACKGROUND, CRT MONITOR), highlight
  picker and Load/Save/Reset Theme row are hidden in standard builds and
  enabled with `-DKLANG_THEME_CUSTOMIZATION=ON`, like `-DKLANG_VIDEO_THEME=ON`.
  GUI OPTIONS keeps the Dark/Paper theme toggle, VALUE LABELS and USER FOLDER.
- **Landing page:** screenshot caption now has a Dark/Paper toggle switching
  between the two themed screenshots; copy reflects the two themes.
- **Master Volume slider ticks:** the middle ticks stay visible because
  only the tick directly under the full-height marker line is omitted; the
  0 dB line on Master Volume sits right of centre.
- **Volume outer ring:** the saturation ring around the Amp Volume knob sits
  farther from the knob (`knob::outerRingGap = 3 px`) instead of hugging its
  edge. The AMP knob row gets 8 px extra height (`knobRingRowExtraV05`) so
  the ring has clearance while the Volume knob keeps the same 44 px diameter
  as Vel > Amp and LFO1 > Amp.

- **Centred sliders:** the full-height centre marker line stays, now drawn
  in the same colour as the small tick marks (`tickScale`); the two small
  centre ticks are omitted on bipolar sliders.
- **Sequencer running light:** the five step boxes now have softly rounded
  corners like the KLANG logo full stop.
- **Atari theme removed:** the theme selector now offers Dark, Paper and
  Terminal (plus optional Video as slot 3 when built with `KLANG_VIDEO_THEME`).
  The Atari palette/defaults and its factory theme XML were removed; saved
  Atari selections fall back to Dark and optional Video slot 4 moves to 3
  (gui-state schema 7, including old theme-default XML cleanup).
- **Paper palette:** all near-black Paper ink (text, active states, knob
  pointers, scope trace, indicator ink, segmented active text) is now the warm
  grey `#6D6962`; muted elements (unselected section titles, segmented
  inactive text) are paler `#9A958C`, dimmed zero-position knob pointers are
  fainter still (`#ADA8A0`), and the ADSR curve shapes use `#9F9A91`. Existing
  Paper highlight defaults migrate from `#211F1C` (gui-state schema 6).
- **LATCH red dot:** the red recording dot inside the active LATCH button
  is back in the Dark/Paper themes (it was only enabled at construction time
  while the new-theme flag was still off).
- **Legacy theme logo dot:** Terminal and Video now show the same
  square full stop after the KLANG logo as Dark/Paper, drawn in the active
  theme accent colour (`accent`).
- **Step buttons (`<` / `>` next to dropdowns):** all dropdown navigation
  buttons now use the title-bar preset spacing: dropdown-to-`<` reduced by
  1 px to the 7 px visible title-bar gap, 2 px between `<` and `>` (previously
  4 px for most inline choices and the IR chooser). The dropdowns expand
  accordingly into the reclaimed pixel.

- **Real-time/performance audit:** the scope no longer holds a permanent
  60 Hz timer next to vblank (60 Hz fallback only before the first vblank and
  when vblank stalls, 2 Hz watchdog while active), caps repaints at ~60 fps
  with whole-vblank skipping instead of 120 fps, and only repaints when an
  atomic sample revision, mode/source/LFO switch or the welcome animation
  requires it. `readScopeSamples()` copies the ring in two contiguous runs
  without per-sample modulo/isfinite checks (sanitising on the audio side
  instead; ~2.4× faster worst-case 32k copy). CLAP debug logging now checks
  `KLANG_CLAP_DEBUG` before building strings, so the audio callback performs
  no String/heap work while logging is off. The mod matrix builds a compact
  enabled-slot plan per block, evaluates each distinct modulation source once
  per voice/chunk and skips amount modulation bookkeeping when no slot targets
  `Matrix/MODnAm`; rendering stays bit-identical to 1.6.2. `KLANG_RANDOM_SEED`
  is an optional offline A/B diagnostic seed (default behaviour unchanged).
- **CRT monitor is now stored per theme:** the On/Off switch uses
  `monitorOn0…4` in `gui-state.json` (schema v5) instead of a global flag, so
  enabling the CRT look in Terminal no longer turns it on in Paper or the other
  themes. The old global value migrates to Terminal; other themes use their
  factory defaults. The settings caption is now **CRT MONITOR (GPU)**
  (`settings.json` schema 22).
- **OSC model dropdown section headings:** group headings use the new
  `popupSection` typography token (16 pt bold, uppercase, tracked) — the same
  size as the model titles themselves.
- **LFO scope CPU/crackle fix:** the scope trace is now decimated to at most
  about two points per horizontal pixel in LFO mode, the scratch buffer is a
  reused member instead of a 128 KB stack zero-init per repaint, and the
  PRE/POST/LFO labels only repaint when the mode changes. This removes the
  message-thread saturation (and resulting audio dropouts) when the scope
  displays slow LFO waveforms; the fix applies to all themes.
- **Model level calibration:** default `oscTrim` values for all 108 Braids and
  Plaits models were recalibrated from the Init preset chord test (master FX
  chain bypassed, sustained 3-note chord + 4-chord progression) combined with
  the raw oscillator level grid. New caps: Init chord RMS `-18 dBFS`, Init
  chord peak `-6 dBFS`, raw grid median RMS `-14 dBFS`, raw grid peak
  `-4 dBFS`. Percussive and Init-macro-quiet models were verified with the raw
  grid/neutral-filter tests so they are not falsely boosted. `oscTrim` range is
  now `±24 dB` (defaults stay within `-20.9 … -1.0 dB`).
- **Paper theme LFO shape slider:** inactive/disabled shape sliders now blend
  into the panel background (`surface::panel`, `#EFECE6`); active sliders use
  the recessed dropdown/control-well fill (`surface::controlWell`, beige in
  Paper). The handle is an opaque active fill (white in Paper) drawn beneath
  the icons, so it acts like a glass over the beige while the curve icons
  remain visible through it.
- **Noise slider scaling:** `noiseLevel` uses the linear middle ground
  between the old square-root mapping and the temporary quadratic mapping:
  the first quarter of the slider travel covers `0 … 0.25` (`0 … 25 %` mix),
  giving finer low-end control than before without compressing the first
  quarter too much. Stored preset values stay unchanged.
- **Noise filter scaling:** the `FILTER` knob next to the noise slider shows
  `0 … 100 %`, but its new `0 %` is the old 50 % cutoff point (about 775 Hz):
  the stored `noiseTilt` range is the old open half `0.5 … 1.0` (20 kHz at
  `100 %`) and the full knob travel maps that span onto the display. Matrix/CLAP
  modulation still clamps to `0 … 1` and can darken below the knob minimum to
  30 Hz; older preset values below 0.5 clamp to the new `0 %`.
- **Envelope curve icon contrast:** all envelope curve icons (Attack,
  Decay and Release) now use the same slightly dimmed accent (`accent`
  darkened 30 %) so they read at equal brightness across every ADSR row.
- **Dark theme naming:** the new dark theme is called simply **Dark** (no
  “V05” prefix) in the editor, manual, README, design docs and landing-page
  caption; internal code/token identifiers keep their historical `V05` names.
- **LFO fixes:** Free mode now fully ignores Delay/Fade/FadeOut including
  matrix/CLAP modulation and no longer freezes when `LFO/LFOxDelay` is
  modulated; mono S&H/Smooth-Random LFOs reseed on every note start; global
  mono LFO Delay/Fade/FadeOut modulation is applied; global mono fade-out
  also triggers on sustain-pedal release, latch release/kill, all-notes-off
  and CLAP note-off with note id; synced LFO rate modulation now reaches the
  50 Hz / 0.01 Hz endpoints and 0 % keeps the synced rate; stale global LFO
  modulation resets once no voice is active; the scope ring buffer is
  thread-safe without locking the audio thread; free poly LFO scopes keep
  running without a held note and the LFO scope window follows the effective
  modulated rate. Also fixed the MIDI all-notes-off/all-sound-off branch
  being shadowed by the generic controller handler.

## 1.6.2 - 2026-12-19

### Features

- **LFO3:** third LFO with full parity to LFO1/LFO2 (Shape, Curve/Rounding,
  Poly/Mono, Free, Synced, Rate/Division, Delay, Fade In/Out, Amount, To Amp,
  scope display). The LFO title switch now shows **LFO1 / LFO2 / LFO3**.
  Mod-matrix sources `LFO/LFO3`, `LFO/LFO3/2`, `LFO/LFO3/4` and destinations
  `LFO/LFO3Rate`, `LFO/LFO3Shape`, `LFO/LFO3Delay`, `LFO/LFO3Fade`,
  `LFO/LFO3FadeOut` are appended without shifting existing choice indices;
  CLAP exposes `lfo3Rate`, `lfo3Delay`, `lfo3Fade`, `lfo3FadeOut` and
  `lfo3Round` as per-voice targets. LFO3 uses isolated random streams so the
  existing LFO1/LFO2/RAND/noise sequences remain unchanged.

### Fixes

- Polyphonic LFO2 and LFO3 now trigger their per-voice Fade Out on note
  release like LFO1.
- **V05 dropdown menus:** the white selection marker bar is now flush with the
  left menu edge in all menus (standard popups, two-column browser menus and
  the model menu) and no longer shifts or indents the row text. In the model
  menu the old tick mark was replaced by the same vertical bar.

## 1.6.1 - 2026-12-19

### Features

- **V05 redesign — "Matte Hardware / Sony Esprit" is the new Dark theme:**
  the complete editor and all overlays now use the V05 look-and-feel (matte
  rounded cards with 1 px hairlines, recessed wells, segmented cap buttons,
  compact typography, no CRT glow/vignette). A runtime palette
  (`klangtheme::Palette`/`activePalette()`) is synchronized from the V05 colour
  slots; the Settings colour controls (TEXT + LINES + FILLS, BACKGROUND,
  HIGHLIGHT and FOLLOW TEXT STYLING) apply to Dark and Paper.
- **New Warm Paper theme:** second theme slot with the Warm Paper colour
  document (`design/DESIGN_COLOURS_WARM_PAPER.md`) and the same V05 geometry.
  Theme order in GUI OPTIONS is now **Dark, Paper, Terminal, Atari** (optional
  Video only when compiled in); **Inverse** has been removed. Terminal and
  Atari keep their classic SquareLookAndFeel look.
- **Theme migration:** `gui-state.json` schema v4 remaps old theme selections
  (old Terminal 1 → 2, Atari 2 → 3, Inverse dropped, Paper fresh), moves the
  old per-theme styling/monitor values and `theme-defaults` XML files, and
  updates `settings.json` to schema 21 with the Paper label.
- **UI refinements:**
  - Header: smaller red full stop after the KLANG logo, new subtitle
    "Mutable Instruments OSCs+Surge Filters+FX", adjusted history block, and
    a compact ER/Mix knob in the FX bar with the same top/bottom gap as the
    white leading bar.
  - OSC section: balanced spacing system for Plaits and Braids with a
    halved gap under the model description and evenly redistributed free
    space below; AUX OSC/NOISE/TRIM titles now share the same left edge as
    all other titles and descriptions.
  - Envelope faders: taller V05 ADSR rows with more vertical travel, tighter
    label area, wider 22×9 px caps, and halved free space above/below.
  - Sequencer: taller step faders, moved step light/sync/range/rate controls,
    and a per-step value readout under the faders while adjusting.
  - LFO section: shape dropdowns of LFO1/LFO2 gained `<`/`>` step buttons;
    active shape icons are white, inactive shapes hide the handle completely,
    and the handle only dims the icon it is over. The Mono LFO / Synced / Free
    row uses a uniform 13 px font cap so "Mono LFO" keeps clear margins.
  - Mod matrix: Amount value readout is now centered under the knob circle.
  - Noise filter: pointer is dimmed at the fully open (default) position on the
    right; drag values appear centered under the knob instead of in the title.
  - Preset browser: the white selection bar is shown only for the currently
    selected preset, not for hover or the selected folder.
  - Tooltips and browser popups use the V05 well/hairline card style; indicator
    ink follows the active palette.
- **Documentation:** `docs/design-system.md` is now the current V05 rulebook
  (Dark standard + Warm Paper variant, legacy Terminal/Atari/Videos, tokens,
  control geometry, spacing, theme migration and acceptance checks). The
  landing page and `docs/screenshot-dark.png` were refreshed for the Dark theme.

## 1.6 - 2026-12-18

### Features

- **Plaits model bank expanded from 16 to 59 models:** the 8 official
  Plaits v1.2 orange-bank models (VA + VCF, Phase Distortion, 6-Op FM banks
  A/B/C, Wave Terrain, String Machine, Chiptune), 34 Plaits Palette
  firmware models (Rubato Labs and community authors) and a stereo String
  variant are now selectable in the single model list. Palette engine DSP
  is vendored under `vendor/eurorack/plaits/dsp/engine2/` (MIT) and
  registered after the 24 stock engines. The model menus of both families
  are now grouped thematically by synthesis family (e.g. `ANALOG & SYNC`,
  `FORMANT & SPEECH`, `CHORDS & STACKS`, `EXPERIMENTAL & BITWISE`) with
  alphabetical order inside each group; every model carries a stable ID
  (`modelId` in presets) so regrouping never invalidates stored presets,
  and each description ends with its source project and author
  (`- <project>, <author>`).
- **Braids SAM1/SAM2 models:** the two SAM speech oscillators from Tom
  Burns' Braids Renaissance firmware (16 scrubbed words each, MIT) join
  the Braids bank at indices 47/48, in the `FORMANT & SPEECH` menu group.
- **Automatic native stereo for Plaits models:** String Machine and the
  stereo-capable Plaits Palette engines render their real left/right image
  automatically, without requiring Pan Spread > 0. The Unison caption counts
  their stereo pair as two internal sources.
- **String (stereo) Plaits model:** appended at Plaits index 58 (global OSC
  index 107), reusing the stock String engine with the fixed L/C/R string pan
  from the Palette reference (three strings at positions 0.15 / 0.5 / 0.85,
  raw exciter omitted). The original String model (index 11) stays mono with
  its AUX OSC raw-exciter path. Native-stereo engines with a negative output
  gain now share a linked stereo limiter; model totals are 108 (49 Braids +
  59 Plaits). New check: `KLANGRender --check-string-stereo`.
- **AUX OSC blend and AUX OSC / NOISE switch:** on Plaits models whose AUX
  output carries an independent sound (for example the synced oscillator pair
  of Classic VA, the sub oscillator of 2-Op FM, the Z-filter/formant output,
  the Hammond drawbars of Harmonic, the root voice of Chords, the high-pass
  of VA + VCF, the free-running Phase Distortion voice, the Wave Terrain
  projection, the NES triangle bass of Chiptune, and the fixed MAIN/AUX
  Palette models), the noise title becomes a clickable `AUX OSC | NOISE`
  switch (AUX OSC is the default view). In AUX OSC mode the same slider
  controls the AUX oscillator blend: `0 %` = main output only (default, so
  existing presets keep their sound), `50 %` = main + AUX both at the
  engine's native post-processed level (marked by a centre tick on the
  slider), `100 %` = AUX output only. The slider displays percentages with
  two decimals. For Chords and Swarm the blend also stays active while Pan
  Spread > 0: the mono aux layer (root/alternate voice group or sine swarm)
  is mixed into both stereo channels while preserving the stereo spread.
  The model description under the title names specifically what each model's
  AUX output adds. Native-stereo models keep AUX as the right channel and
  show the plain NOISE title; the 6-Op FM banks duplicate OUT on AUX and are
  excluded. New host/CLAP parameter `auxOscLevel`; new matrix destination
  `Osc/Aux OSC` (stable ID `78`, appended so old preset indices stay valid).
  Totals: 79 matrix destinations and 57 per-voice CLAP targets.
- **UI refinements:** the AMP volume knob now has the same diameter as the
  other rotary knobs with its saturation ring further out; the model menus
  of both families are grouped thematically by synthesis family with
  alphabetical order inside each group (stable model IDs keep every stored
  preset valid across regroupings), each description ends with its source
  project and author instead of opening with the author name, and the
  Stereo/M-S compressor mode in the master FX overlay now shows an inverse
  fill for the active mode; the Settings credits also name the Plaits
  Palette sources and live in `Documents/KLANG/Credits.json` (two columns,
  reload via Rescan Folder without rebuilding); NOISE / AUX OSC descriptions sit
  directly under their titles, and value dragging replaces only the active
  title text without hiding the connector line or description.
- **Level calibration & TRIM knob:** per-model output trims for all new
  Plaits models and all Braids models (including SAM1/SAM2 and String
  (stereo)) were measured with `OscLevelCheck` and normalized to each
  family's median level with at least 1 dB peak headroom. The new `TRIM`
  knob in the tuning row (before the filter, ±12 dB) shows the calibrated
  level of the selected model and can be adjusted per model; at its
  per-model default the calibrated balance applies.

## 1.5.8 - 2026-12-18

### Features

- **Pan Spread in the mod matrix and CLAP:** new matrix destination
  `Osc/Pan Spread` (stable ID `77`, appended so existing preset choice indices
  stay unchanged). It modulates the unison stack spread and the internal
  stereo spread of Braids `//x3`, `-_x3`, `/\x3`, `SIx3`, `uuuu`, `WTx4` and
  Plaits `Chords` and `Swarm`, per voice and clamped to `0 . 1`. The CLAP
  build exposes `spread` (`Pan Spread`) as an additional per-voice
  polyphonic host target, bringing the totals to 78 destinations and 56
  per-voice CLAP targets.

### Documentation

- Documented `Osc/Pan Spread` in the manual and the modulation-matrix
  reference, updated destination and CLAP target counts, and refreshed the
  landing-page/README screenshot for the current UI.

## 1.5.7 - 2026-12-18

### Features

- **Internal unison voice spread:** **Pan Spread** and **Detune** now also
  spread the internal sources of Braids `//x3`, `-_x3`, `/\x3`, `SIx3`,
  `uuuu`, `WTx4` and Plaits `Chords` and `Swarm` around each synth voice's
  pan position. With Pan Spread at `0` the mono filter path and the previous
  sound stay unchanged; with spread active those models use the stereo
  filter path, including paraphonic mode. The Unison caption shows the
  effective source count (e.g. `UNISON 2x3=6`), the model descriptions place
  `Uses KLANG unison stack.` on the second line, and
  `--check-internal-spread` verifies the behaviour.
- **Compressor Stereo / M-S modes:** the Master FX Chain compressor now has
  a vertical **Stereo / M/S** toggle between the MID and SIDE columns. Stereo
  (new default) runs one linked L/R detector with one shared gain for both
  channels, keeping the stereo width stable while changing the level. M/S
  keeps the independent Mid and Side dynamics for creative width processing.
  Side controls, Solo monitoring and **Link** are available in M/S only;
  **Link** is a control link only (no dynamics link), and its tooltip says so.
  Existing presets without the new `compMode` parameter load as M/S so they
  keep their original sound; `Init.xml` now sets Stereo.
- **Mono compatibility check:** the runtime-only **Mono** button below Link
  folds the final Master FX chain output to mono, so it also works while the
  compressor stage is bypassed and no later stage can widen the signal again.
  Side Solo plus Mono cancels to silence as expected.
- **Save / Save As dialog persistence:** closing the plugin window while Save
  or Save As is open preserves the dialog through editor destruction and
  reopening, including mode, target preset, folder, name, description,
  validation message, **New...** entry, focus and caret position.
- **Master FX / title-bar button refinements:** overlay stage buttons are
  labelled **ER**, **COMP**, **TAPE**; **LATCH** and **KILL** are uppercase on
  the main page; **LATCH** uses the inverse accent fill without underline
  when active (the only inverse button) so its latched state stands out. The
  Master FX overlay is compacted to 984 x 548 px with the Close button aligned
  to the Tape frame bottom, removing the empty band below.
- **Filter stepper order:** the **<** / **>** buttons beside the filter
  dropdown now follow the two-column browser order (root filters first, then
  folders and their alphabetically sorted entries) instead of raw parameter
  indices, so stepping stays within each filter family's folder list.

### Fixes

- **Tutorial path protection:** the `Presets/Tutorial` folder and its
  subfolders are no longer offered as Save As destinations, cannot be created
  via **New...**, and no preset can be saved into that path; existing tutorial
  presets refuse overwrites. Tutorial presets and the Tutorial folder cannot
  be deleted from the preset browser (their menu actions are disabled and the
  underlying operations are guarded), and the Tutorial folder cannot be
  renamed.
- **Theme options hint:** the settings overlay now reads
  `Theme adjustments are saved separately.` instead of the longer wording.
- Updated the manual and M/S compressor reference for the Mono check on the
  final output, tutorial folder protection, dialog persistence and the new
  button labels.

## 1.5.6 - 2026-12-18

### Features

- **Compressor Mid/Side Link:** a new **Link** button between the MID and
  SIDE columns of the Master FX Chain compressor couples the two control
  pairs (threshold, ratio, attack, release, makeup) for local editing.
  Dragging either knob moves its partner by the same delta while preserving
  the current offset; range limits stop both knobs together so the offset
  stays intact up to the edge. Link is UI-only: enabling it changes no
  parameter values, host automation and preset loads stay per-parameter, and
  the state is runtime-only (not stored in presets). The Master FX overlay
  grew from 920 to 984 px to place the button centred between the halves.
- **Consistent Master FX button style:** all Master FX overlay buttons now
  signal their active state with an underline instead of an inverted fill
  (Mid Solo / Side Solo no longer fill with accent), and button labels use
  sentence case (`Er`, `Comp`, `Tape`, `Link`, `Mid Solo`, `Side Solo`,
  `Sync`, `Off`).
- **Preset browser folder order:** the preset browser now lists the folder
  tree first and the root-level presets below it - `Init` first, then the
  remaining root presets alphabetically.
- **Plaits model level calibration:** quiet Plaits models are lifted toward
  the Braids base level with a smoothed per-model output trim (Classic VA,
  Waveshaping, Formant, Harmonic, Wavetable, Chords, Speech, Particle,
  String, Modal, Bass Drum and Hi-Hat; peaks stay at or below full scale).
  Quiet models no longer need filter/amp drive compensation; the new
  `tools/osc_level_check.cpp` tool measures RMS/peak levels for all Braids
  and Plaits models.

### Fixes

- **Free-running poly LFO phase continuity:** free-running poly LFO phase
  offsets are now tied to the unison stack position instead of the absolute
  voice index, so repeated notes keep the shared free-running clock phase
  instead of jumping on every note-on, while unison members remain spread
  around the cycle. Added the `--check-free-lfo` regression check.
- **Fine drag speed:** Shift/right-button fine drag on sliders is now capped
  relative to the normal per-pixel travel, so fine mode stays finer than a
  normal drag and wide or small-range controls no longer jump or feel stuck.

### Documentation

- Added German reference notes for the M/S compressor
  (`docs/M-S-Kompressor-Sinn.md`), the Early Reflections controls
  (`docs/Sinn-der-Early-Reflections-Regler.md`) and Tape rules
  (`docs/Faustregeln-Tape.md`); updated the manual for Compressor Link and
  the preset-browser folder order.

## 1.5.5 - 2026-12-17

### Features

- **Undo across preset switches:** loading a preset is now one undoable
  transaction with a full state snapshot (parameters, preset selection,
  description and tutorial reference). Accidentally switching presets can be
  undone to the previous state, including parameter tweaks made before the
  switch; Redo returns to the newer preset. Parameter undo history is kept
  across preset changes, global theme/UI settings stay untouched, and tutorial
  windows follow the restored tutorial link. Host/project state loads still
  clear the history.
- **Tape Bias direction reversed and more useful:** `Tape Bias` now controls
  hysteresis loss from clean to maximum and defaults to `0`: `0` is the
  narrowest loop (clean/linear), `0.5` is unchanged from before, and `1` is
  the widest loop with the most tape coloration. Presets with non-default bias
  (`Braids/Rings Wow`, `Tutorial/2 MasterFX Lab Stereo`) and the stereo
  tutorial were migrated (`0.4→0.6`, `0.32→0.68`) so their sound stays the
  same.
- **Sequencer note-input root control:** while `Seq/SEQ T` drives
  `Seq/Notes` or `Seq/Pitch` and the sequencer is running (synced transport
  playing or unsynced free-running), incoming MIDI/piano notes no longer
  trigger voices directly; they only update the sequence root pitch. MIDI
  note-off for those root-only keys is ignored; notes held from before the
  mode still release normally. Controllers (bend, mod wheel, sustain,
  aftertouch) and direct notes while the synced transport is stopped behave
  as before.
- **Compressor Solo buttons:** the Master FX Chain compressor now has
  **Mid Solo** and **Side Solo** buttons under the Mid/Side Makeup knobs for
  isolated channel monitoring (click again to return to Mid + Side).
- **Larger dropdown text:** all dropdown lists (preset, filter, choice, IR,
  modulation, OSC model) use 16 pt text; OSC model titles are 18 pt bold
  above their 16 pt description lines (48 px two-line rows).
- **Tutorial series part 2 - Stereo Master:** the updated
  `Tutorial/2 MasterFX Lab Stereo` preset and
  `Master-FX-Chain-Tutorial-Stereo.md` show an already-stereo Plaits Chords
  sound (Unison `3`, Detune `0`, Pan Spread `0.36`) through the Master FX
  Chain: the preset loads with ER, COMP and TAPE off and the chain becomes
  complete stage by stage - ER alone is subtle, COMP alone is subtle,
  ER + COMP together lift the room side dramatically, and Tape adds distortion
  and saturation. The tutorial series is now structured in five steps:
  1 Mono Master (`Tutorial/1 MasterFX Lab Mono`), 2 Stereo Master
  (`Tutorial/2 MasterFX Lab Stereo`), 3 Early Reflections, 4 Compressor,
  5 Tape.
- **Read-only tutorial presets:** tutorial presets can no longer be saved
  onto themselves. Ordinary **Save** is disabled while a tutorial preset is
  selected, **Save As** rejects targets that are existing tutorial presets,
  and `writePreset` guards tutorial files. Saving a copy under another
  name/folder still writes a normal preset without the `tutorial` reference
  (and closes the tutorial window).
- **Save dialog layout aligned with Save As:** the ordinary Save dialog now
  uses the same fielded layout (`PRESET` key box, `DESCRIPTION` field, equal
  spacing and central button row) as Save As; validation errors use a compact
  centered line.
- **Mono Master tutorial refresh:** the `Tutorial/1 MasterFX Lab Mono` base
  preset now uses IR Mix `8 %` (was `15.5 %`), matching the updated tutorial
  text.

### Fixes

- **CRT Glow range:** the Settings **GLOW** slider now spans `0-50%`;
  values above 50% are clamped on load so the monitor effect no longer reaches
  the distorting range.
- **Hidden value labels:** with VALUE LABELS set to Hidden, the oscillator
  macro controls (Harmonics, Timbre, Color, Morph), the Noise slider and the
  Noise filter knob, plus the Sequencer Range and Rate knobs, now hide their
  value readouts while dragging.

## 1.5.4 - 2026-12-17

### Features

- **Early Reflections IR bank refreshed:** five embedded IRs, sorted
  alphabetically in the dropdown: **Small Tiled**, **Small Wooden**,
  **Studio A**, **Studio B** (default) and **Studio C**. Studio A,
  Small Wooden, Small Tiled and Studio C are new 96 kHz / 24-bit early
  reflection + room captures trimmed/normalised like Studio B; Medium Tiled
  was removed. Existing Small Wooden/Studio A/Studio B `irModel` indices stay
  compatible.
- **Tutorial series part 1 - Master FX Chain overview:** new preset
  `Tutorial/1 MasterFX Lab` and `Master-FX-Chain-Tutorial.md` explain the
  Master FX Chain on a short mono source with all effects initially off:
  bring in Early Reflections for stereo width, the M/S compressor for centre
  punch and controlled sides, and Tape for saturation one stage at a time.
- **Tooltip explanations are always on:** the **TOOLTIP EXPLANATIONS** on/off
  row has been removed from Settings; existing `explanationsOn=false` values
  are ignored. The Settings panel shrinks to its content again.
- **USER FOLDER section:** the old **PRESET FOLDER** section is now
  **USER FOLDER**; **Open Folder** opens `Documents/KLANG` itself, and
  **Rescan Folder** rescans all user-folder content (presets, tooltip texts,
  tutorials, UI/theme state).
- **Preset descriptions:** presets can store a description in their XML root
  (`description="..."`); hovering a preset in the browser or the closed
  preset dropdown shows it as a tooltip. **Save** and **Save As** dialogs now
  include a prefilled DESCRIPTION field so the text can be kept or edited;
  Save opens the dialog for the selected preset instead of overwriting
  silently.
- **Per-control tooltips from `Documents/KLANG/Tooltips.json`:** a template
  mapping control/parameter IDs to texts is created on first start; non-empty
  entries show as hover tips for the corresponding controls (knobs, sliders,
  dropdowns, switches, buttons). **Rescan Folder** reloads the file without a
  rebuild.
- **Tutorial image lightbox:** the caption sits directly below the enlarged
  image as an opaque themed panel with a 3 px accent seam and 15 pt dialog
  text (max 3 lines, 2 on short windows); the close hint is an opaque 13 pt
  body-text plate at the bottom. The figure is centred as image + caption and
  uses theme roles for every fill/text colour so it stays readable in all
  themes.
- **Fullscreen respects the current monitor:** title-bar double click
  resolves the display containing the editor on every toggle, uses its live
  usable area (resolution/monitor switches included) and clamps the restored
  size to the current display as well.
- **Docking stays on screen:** when the widened docked tutorial window would
  extend past the display's usable area, the editor scales down
  proportionally; undocking restores the pre-dock window size.
- **Title-bar hit areas:** switching the theme only triggers when clicking
  directly on the KLANG title/subtitle text; the empty title bar to the right
  double-clicks to maximize/fullscreen the plugin window.

## 1.5.3 - 2026-12-17

### Features

- **Tutorial presets with floating Markdown window:** presets can reference a
  Markdown tutorial via `tutorial="..."`; loading `Tutorial/1 MasterFX Lab`
  opens the English Master FX Chain tutorial in a draggable, resizable floating
  window docked to the right edge by default (resize from every edge and
  corner, double-click the title bar to minimize to the title bar and again to
  restore, `X` hides it, the **Dock** button next to `X` widens the plugin
  window to the right by a tutorial section and docks the overlay beside the
  synth, turning into **Undock** while docked, loading a non-tutorial preset
  closes it; reopening a
  tutorial preset resets the window to the right-docked expanded column;
  Atari uses a white maximum-contrast background; images open enlarged in a
  click-to-close lightbox; longer tutorials show an auto-generated clickable
  Contents table of contents at the top that jumps to the chosen section,
  with bold top-level chapters and a gap at the end of each section before
  the next chapter; tutorial images support SVG vector graphics whose
  theme tokens recolour on theme changes, while bitmaps stay neutral grey).
  The viewer renders headings, paragraphs, emphasis, inline code, lists,
  tables,
  blockquotes, code fences and images. Tutorials live in
  `Documents/KLANG/Tutorials` (embedded copies are only fallbacks/initial
  installs), so editing Markdown text or images there and pressing
  **Rescan Folder** or reopening the plugin picks them up without a rebuild;
  Rescan also reloads a changed selected preset XML from
  `Documents/KLANG/Presets`. The Master FX Chain tutorial preset
  `Tutorial/1 MasterFX Lab` (short mono source with Early Reflections,
  compressor and tape brought in stage by stage), step-by-step guide and
  diagram are included in the repo; the guide covers the Master FX Chain
  overview first, with detailed Early Reflections, Compressor and Tape parts
  following in the tutorial series.

### UI

- **Optional explanation tooltips for dropdowns:** hovering a closed dropdown
  shows a description-only tip after a short delay; highlighting an entry in an
  open preset/filter/model/choice/modulation/IR browser shows a description
  card beside the panel. Both are gated in Settings → **TOOLTIP EXPLANATIONS**
  (default on, saved as `explanationsOn` in `Documents/KLANG/ui/gui-state.json`)
  and sizes adapt to the text and the owning section column.
- **Floating tutorial window:** docked fullscreen keeps the widened tutorial
  section scaled and visible; **Dock**/**Undock** widens or restores the plugin
  window around the tutorial section.
- **Factory content synced:** the factory preset bank and theme bank now mirror
  the current `Documents/KLANG` content, including the updated
  `Braids/Feierabend Poly`, `Init`, `Tutorial/1 MasterFX Lab` and the
  `Dark_Orange`, `Dark_Yellow` and `Terminal_Orange+Cyan` themes.
- **OSC model dropdown matches the other dropdowns:** the opened OSC model
  menu no longer uses larger text than the preset, filter and choice menus.
  Model rows now use the shared `popupRow` size (13 pt) instead of the
  previous 16 pt / 44 px exception; the `popupItem` token is removed. The
  description line below each model name uses the same size as the title —
  only not bold and slightly dimmed, not a smaller 11 pt line — so the
  two-line model rows are 36 px high (`presetPopup::twoLineRowH`) instead of
  the 26 px of the single-line menus. The panel keeps its 420 px minimum
  width so model descriptions stay readable.

## 1.5.2 - 2026-12-17

### Sound

- **Noise filter replaces the tilt:** the FILTER knob next to NOISE is now a
  12 dB/oct lowpass cutoff for the added white noise instead of a bipolar
  tilt. `100` (max) is fully open white noise; turning down sweeps the cutoff
  logarithmically from 20 kHz down to 30 Hz, so noise gets darker and quieter
  without any bright-boost side. The host parameter ID remains `noiseTilt`
  (display name and modulation destination renamed to Noise Filter) so
  existing CLAP/automation mappings keep working; its range is now `0…1`
  (default `1`) and CLAP polyphonic modulation uses the same normalized delta
  as `noiseLevel`. The FILTER knob stays adjustable while NOISE is at zero so
  modulated noise levels can still be filtered.
- **Factory presets:** all presets were updated for the new range (`0` →
  `1`, fully open white noise). The three dark/bright noise presets were
  mapped to cutoffs approximating their old colour: `Plaits/Inverse Klopper`
  `0.65`, `Braids/Floating + Wind` `0.75`, `Braids/Random Hold 2` `1.0`.
  Two new Plaits demo presets showcase the extended controls:
  `Plaits/Plaits Mod Controls` (Modal; `Ctrl/+1` offsets for Level / Accent,
  Plaits Decay, Timbre Att and Morph Att) and `Plaits/Plaits FM Controls`
  (2-Op FM; `Ctrl/+1` sets `Plaits FM Att`, LFO1 drives `Osc/FM`).
- **Plaits one-shot modulation timing:** per-chunk matrix/CLAP modulation is
  now applied before the engine block is rendered, so Plaits Snare, Bass Drum
  and Hi-Hat latch the modulated `Osc/Level Accent` (and related Plaits input
  values) on their trigger edge instead of using only the base host value.
- **Braids percussive note trigger:** Braids' physical/percussive models
  (`PLUK`, `BOWD`, `BLOW`, `FLUT`, `BELL`, `DRUM`, `KICK`, `CYMB`, `SNAR`) now
  receive their exciter `Strike()` on every note-on even in Voice Phase Free
  mode. Previously only a model/voice change or the Retrigger phase mode
  struck them, so repeated notes on DRUM/KICK/SNARE could stay silent.
- **Mod-matrix constant source:** new source `Ctrl/+1` sends a constant unipolar
  `+1`. Combined with the bipolar Amount knob (`-100 … +100 %`) it acts as a
  manual offset (`-1 … +1`) for any destination, so host-only parameters such
  as `Plaits Level / Accent`, `Plaits Decay` or `Plaits LPG Colour` can also be
  adjusted from a matrix slot without a panel knob or host automation.
- **Factory themes synced:** the embedded `themes/` bank now matches the
  current `Documents/KLANG/Themes` files: `Dark_Standard.xml`, `Dark&Cold.xml`,
  `Inverse_Standard.xml` and `Inverse_Yellow.xml` (replacing the old
  `Dark_Orange.xml` / `Inverse_Orange.xml` entries).
- **Mod-matrix family filtering:** the destination popup hides Plaits-only
  targets while Braids is selected, and keeps `Osc/FM` available for Plaits
  (it feeds the `Plaits FM Att` frequency-modulation input; on Braids the same
  destination is the direct continuous pitch offset).
- **Master FX IR presets:** the Early Reflections IR selector now offers four
  embedded stereo ER responses instead of one fixed file: **Medium Tiled**
  (brighter, reflective; snare/claps, noise layers, rhythmic stabs, short
  arps), **Small Wooden** (woody, tight, slightly nasal/boxy; vintage/lo-fi
  synth sounds, plucks, percussive clicks), **Studio A** (open and natural;
  pads, leads) and **Studio B** (dry, neutral all-round; default). The captures
  are trimmed to the 565 ms IR window, faded to zero at the end and normalised
  to unit energy per channel. **<** / **>** step buttons next to the dropdown
  switch IRs quickly. The selection is stored as the global host parameter
  `irModel` ("IR Model") with presets and host state and crossfades on change.
  The external `POLY_IR_DIR` dependency is gone: the WAVs live in
  `resources/irs/` and are embedded in the plugin binary.
- **Docs:** Manual and modulation-matrix reference updated to the Noise Filter
  cutoff and destination name `Osc/Noise Filter`; both Noise controls remain
  CLAP polyphonic host parameters `noiseLevel` and `noiseTilt`. Modulation
  Sources documentation explains `Ctrl/+1` as a manual offset; README,
  design-system and status notes updated for four factory themes. The Master
  FX manual section documents the four selectable IR presets with character
  and use, and the port notes describe the embedded IR resources. The
  landing-page screenshot `docs/screenshot-dark.png` stays on the green theme
  matching the homepage.

## 1.5.1 - 2026-12-16

Patch release on top of 1.5.0: sound-neutral performance improvements
(bit-exact per null test against the 1.5.0 reference renders) and the
completed KLANG Manual. No sound, preset-format or parameter changes;
existing presets, themes and `Documents/KLANG` data load unchanged.

### Performance (klangneutral, bit-exakt per Nulltest)

- **Idle-Bypass:** Nach 2 s digitaler Stille (bitweise Null-Mix) überspringt
  die Master-FX-Kette IR-Faltung und Tape-Stage; Amp- und Compressor-Stage
  laufen weiter. Wow/Flutter-Phasen, OU-Noise-Draws und Drift-Draws werden
  zustandsgenau weitergeführt; Smoother-Ramps und Stage-Re-Enables fallen
  vorübergehend auf den vollen Pfad zurück, das Re-Entry ist bit-exakt.
  Stille Instanzen sinken von ~452 µs auf ~54–62 µs pro 512er-Block
  (−86 %, FX default); A/B-Schalter `KLANG_NO_IDLE_BYPASS=1`.
- **Master FX:** IIR-Koeffizienten (IR-LowCut, Tape-Tone) werden nicht mehr
  pro Block allokliert (keine Heap-Allokation auf dem Audio-Thread);
  Compressor-Makeup dB→Gain (2 powf/Sample) nur bei laufendem Smoother;
  `processAmp` ohne Dead-Stores mit gecachten tanh-Termen (Amp > 0 dB);
  Tape-Puffer `setSize` ohne unnötiges clear.
- **processBlock-Prolog:** 40 Mod-Matrix-String-Lookups pro Block durch
  gecachte Pointer ersetzt; LFO-Rate-Ranges, `cutoff` und die CLAP-Ranges
  einmal cachen; `setShapes`-Early-Out. Fixkosten 11,4 → ~4,5 µs/Block
  (1v mit 64er-Block: −31 %) — wirkt besonders bei kleinen Host-Puffern
  und CLAP-Subblocks.
- **Bench/Tests:** neue Bench-Fälle `idle FX default/tapeSat0/noFX` und
  `KLANGRender --idle-render` (Note → Stille → Re-Entry).
- **Getestet und verworfen:** 4-lane-SSE-Oversampler-Pack (≈ 1–1,5 %,
  Komplexität) und MSVC-PGO (~1,5–2 % langsamer als per-TU-Codegen).

### Documentation

- **KLANG Manual completed:** `docs/KLANG-Manual.md` (included in the
  download) now has the full panel operating reference — Envelopes,
  Sequencer, LFOs, Voices/Glide, Amp, Scope, Modulation Sources, Preset
  Browser and Tuning/Bend/Noise chapters — and the filter documentation is
  restructured along the signal flow: Filter panel controls and the
  dropdown below Drive first, then Filter Classes, then Filter Mods as
  its own section with TOC entry.

## 1.5.0 - 2026-12-16

### CLAP

- **KLANG ships as CLAP:** alongside the VST3, the 1.5 release includes a
  CLAP build with per-voice polyphonic modulation. All 77 modulation-matrix
  destinations are exposed as CLAP host parameters; 55 of them are per-note
  targets (`PER_NOTE_ID`, `PER_KEY`, `PER_CHANNEL`, `PER_PORT`), so host
  modulators can address individual voices. CLAP ID `com.studiobischof.klang`.
  The VST3 build keeps the same matrix global. The CLAP artefact is built
  with `KLANG_CLAP_PROTOTYPE=ON` (needs a `vendor/clap-juce-extensions`
  clone; the default VST3/Standalone build is unchanged).

### Theme / GUI

- **Load / Save Theme:** The settings overlay has **Load Theme** and **Save Theme** buttons left of Reset Theme. Load Theme opens the OS file dialog in `Documents/KLANG/Themes` and loads a `KLANGTheme` XML file into the selected theme slot; the loaded theme is also stored as that slot's reset default under `Documents/KLANG/ui/theme-defaults/`. Save Theme writes the selected slot (highlight colour, follow switch, text style, background colour, monitor curve/scan/glow) as `SlotName.xml` into the same folder. Reset Theme restores the slot's saved default (loaded theme, otherwise the built-in factory default).
- **Highlight Color and Background Color per theme:** The TEXT + LINES + FILLS group starts with a HIGHLIGHT swatch/hex field and an RGB/hex picker that now also offers HUE / BRIGHTNESS / SATURATION sliders (preserving the last hue at black or grey). Both colour columns use the same order HUE / BRIGHTNESS / SATURATION (the previous TINT label is now HUE). The BACKGROUND section is edited solely through HUE / BRIGHTNESS / SATURATION (no colour picker), while the highlight colour picker has a per-theme **FOLLOW TEXT STYLING** switch under its saturation slider (default on) that makes the highlight colour follow the text tint/brightness styling when enabled, or keeps it exactly as picked when off. The KLANG title label now uses the theme's highlight colour, the settings overlay footer is shorter and the Close button sits level with the last credits line. All values are stored per theme in `gui-state.json`.

### Factory Data

- **Current factory presets and themes bundled:** The factory preset bank now matches the current presets (including `Braids/Folderidoo.xml`, `Braids/Saturatisfying.xml` and the updated `Braids/Harmonium.xml`). Five factory theme files (`themes/Dark_Orange.xml`, `themes/Dark_Standard.xml`, `themes/Dark&Cold.xml`, `themes/Inverse_Orange.xml`, `themes/Inverse_Standard.xml`, synced from `Documents/KLANG/Themes`) are embedded and installed once into `Documents/KLANG/Themes` when that folder is empty; existing user presets/themes are never overwritten.

### Preset Browser

- **XML-safe preset names and strict Save As validation:** legacy preset files with `&` in their name (such as `Braids/High&Saw.xml`) load again, previous/next skips unreadable presets instead of getting stuck, and the factory `High&Saw.xml` stores an escaped `preset` attribute. Save As, Rename Preset and Rename Folder allow letters, numbers, spaces, `_`, `-`, `+` and `&`, and reject other special characters with an inline dialog error.

### Modulation / Performance

- **Matrix destinations for Filter Drive and LFO timing:** Filter/Drive, LFO/LFO1Delay, LFO/LFO1Fade, LFO/LFO1FadeOut, LFO/LFO2Delay, LFO/LFO2Fade, LFO/LFO2FadeOut are now internal modulation-matrix destinations and documented in the CLAP/mod-matrix reference.
- **Performance:** Envelope modulation fast path skips log/exp range conversion when no envelope destination is modulated; per-voice drive/makeup paths are bypassed when unused. Larger heuristics: tape hysteresis and its 2× oversampling are skipped bit-exactly while saturation is bypassed, the 32K resampling ring lives on the heap outside the per-voice state, and exact 1:1/2:1 engine-to-host ratios use a resampler fast path. The R4 bit-exact optimizations from `clap-prototype` (`bc9a70c`) are merged into `main`; see the CLAP section above for the polyphonic-modulation release build.
- **Sound-neutral performance pass 2 (`24fb319`):** Lockstep unison voices now share their per-chunk LFO evaluation (identical non-random LFO state copies phase/fade/divider results; unused LFOs and dividers still advance state exactly, including random draws). MSVC link-time code generation (/GL + /LTCG) was measured ~10–12 % slower for the large process block/sample loops and is disabled for the Release targets (`KLANG`, `KLANGRender`, `plaits_dsp`, `braids_dsp`). Combined with the filtering optimizations this brings 24v unison8x3 Braids K35-OS noFX from ~1.31 ms to ~1.12 ms min (FX ~1.99 → 1.79 ms, tapeSat0 ~1.55 → 1.36 ms, Diode ~1.09 → 0.87 ms, Plaits ~1.60 → 1.43 ms, 6v ~0.39 → 0.32 ms); all 13 reference renders remain bit-exact. P2 (persistent filter-pack cache) was evaluated and rejected (neutral ±0–1 %).
- **Modulation-matrix destination reference:** `docs/Clap+Mod-Matrix-Desitinations.md`
  documents every destination in English (What / Effect / Use / Details) and is
  staged with release artefacts and the shared VST3 folder. Internal jump
  links use pure Markdown heading anchors (Obsidian-compatible).
- **KLANG Manual:** `docs/KLANG-Manual.md` combines the oscillator-mode reference for all Braids and Plaits modes, the CLAP polyphonic-parameter
  reference, all modulation-matrix destinations, detailed filter-class
  characters and the Master FX chain guide (IR, M/S compressor, tape) with
  practical settings to try; it is staged with release artefacts and the
  shared VST3 folder. Internal jump links use pure Markdown heading anchors
  (Obsidian-compatible).
- **Project status and R4 plan:** `docs/current-status.md` documents the
  current project state, branches and builds; `docs/r4-klangneutral-plan.md`
  contains the implementation plan for the sound-neutral R4 optimization.
- **Pitch Bend / Bend Range**: MIDI pitch-wheel messages from the
  host/controller now shift KLANG's pitch (smoothed). New parameter `Bend
  Range` (0–12 semitones, default 2) controls the direct pitch range; it sits
  as the third rotary knob (`BEND RANGE`) to the right of `COARSE` and `FINE`
  in the OSC section. `Ctrl/BendW` is also available as a bipolar mod-matrix
  source; source submenus are shown alphabetically (e.g. `AT`, `BendW`,
  `MODW`, `VEL` under `CTRL`).
- **Bend Range als Mod-Matrix-Ziel**: `Osc/Bend Range` moduliert den
  Pitch-Bend-Bereich (0–12 Halbtöne, voller normierter Bereich bei 100 %);
  der Ziel-Eintrag ist am Listenende angehängt, alte Indizes bleiben stabil.
- **Envelope mod-matrix destinations**: for each envelope (`Amp`, `Filter`,
  `Aux`) Attack, Decay, Sustain and Release are now modulation targets
  (`Env/Amp Atk` … `Env/Aux Rel`). `Env/Amp Trig`, `Env/Filter Trig` and
  `Env/Aux Trig` retrigger the corresponding envelope on a rising modulation
  edge (the amp envelope only while the note is still held/latched/sustained).
- Existing mod-matrix choice indices are unchanged; the new source and
  destination entries are appended at the end of their lists. Mod-matrix
  source and destination popups now both sort every folder and entry
  alphabetically (numeric runs naturally, e.g. `MOD2Am` before `MOD10Am`), so
  `Amp` lists `Pan` before `Volume`; stored choice indices stay untouched.

### UI

- Hover feedback is shown only by the mouse cursor switching from arrow to the
  pointing hand (like links). The gray hover washes on buttons, toggles, custom
  click targets and surfaces were removed; pressed states keep their wash.
  Standard buttons, combo boxes and custom click controls now all use the
  pointing-hand cursor on hover. Combo boxes apply the pointing hand to their
  whole surface including the inner text label, not only the arrow area.
  **Exception:** open dropdown lists (preset, filter, model, mod-matrix, IR,
  choice) keep their row hover highlight while the dropdown is open.
- GUI options overlay: active toggle buttons (themes, value-label mode, GPU
  monitor) keep the normal button fill and are marked with bold text and an
  accent underline instead of the inverse fill, matching the rest of the synth.
  The GPU monitor button now has the standard 30 px button height, always reads
  `On`, and the title row has more vertical room so the sliders stay below it.
  When the monitor switch is off, the three CRT sliders and their captions are
  greyed out and disabled. The reset button is now labelled `Reset Theme`
  (settings migration rewrites older `settings.json` files); the monitor
  button text is fixed to `On` and the dropdown hand cursor applies to the
  whole combo surface including its inner label text.

## 1.4.0 - 2026-12-15

### Master FX

- Amp Volume sättigt ab 0 dB: Oberhalb von 0 dB wird die Eingangsstufe
  zunehmend weich über eine normierte, leicht asymmetrische tanh-Kennlinie
  komprimiert und fügt so die 2. Harmonische hinzu; ein 25-Hz-DC-Blocker pro
  Kanal entfernt den dabei entstehenden Gleichanteil. Bei ≤ 0 dB bleibt der
  bisherige lineare Pfad bit-transparent. Der Ring am Regler zeigt den
  Sättigungsbereich ab 0 dB; auf hellen Themes dunkelt er nach Schwarz, auf
  dunklen Themes invertiert er nach Hell ab.

### UI

- Drehregler: Bei Amp Volume wird auch die 0-dB-Stellung (Gain 1.0, Mitte)
  wie die Wert-0-Markierung auf `#686868` abgedimmt.
- Dropdown- und Menüsystem vereinheitlicht: Preset, Filter, OSC-Modell,
  Choice, IR sowie Mod-Matrix-Quelle/-Ziel nutzen denselben themefarbenen
  Browser ohne Listen-Überschrift. Native Kontextmenüs bleiben unabhängig von
  der Fill-Brightness lesbar. Alle Regeln (Breite, 2×-Obergrenze inkl.
  Step-Buttons, gleiche Spaltenbreiten, feste Position/Höhe der Hauptliste,
  unabhängig nach unten wachsende Untermenü-Spalte mit transparenter Fläche
  darunter, kompakte Listen ohne Weißabstand, einzeilige OSC-Beschreibung mit
  Ellipse, Scrollbar-Kontrast, großzügige Hover-Karenz) stehen in
  `docs/design-system.md`, Abschnitt 14.
- Ausgewählte Zeilen markieren nur noch Zeilen-Wash und Haken (kein Accent-
  Balken links, keine untere Trennlinie, kein dickerer Rahmen oben/rechts);
  im OSC-Menü sitzt der Haken in der Namenszeile.
- Scrollbars in Popups sind in jedem Theme deutlich kontrastreicher (heller
  Daumen auf dunklen Themes, dunkler Daumen auf Atari) und breiter.
- LFO Free: Der Free-Button schaltet nicht mehr zwangsweise auf einen Mono-LFO.
  Im Poly-Modus bleiben pro Stimme eigene LFOs aktiv, laufen frei mit einem
  kleinen Phasenversatz zueinander und werden beim Einschalten von Free sofort
  versetzt.

## 1.3.0 - 2026-12-15

### Performance

- Umfangreiche DSP-Optimierungen ohne Klangänderung (Nulltests
  byte-identisch): gecachte Parameter-Pointer, Hoisting von Noise-/Pan-/
  Makeup-/LFO-Berechnungen, Filter-Koeffizienten-Sharing, 4-Voice-SIMD-
  Filterpack für Unison-Lockstep, geteiltes Envelope-Processing, aktive
  Stimmenliste mit Fused Path für kleine Stimmenzahlen sowie kompakte
  Mod-Matrix-Slot-Liste.
- IR-Bypass: Early Reflections überspringen Faltung/Pre-Delay/Low-Cut bei
  ausgefadetem Mix; Re-Engage setzt den Wet-Zustand zurück.
- LTCG (`/GL` + `/LTCG`) für MSVC-Release-Targets; optionale AVX2-Option
  `KLANG_AVX2` (Default OFF).
- Gemessener Gewinn bei 24 Stimmen Unison (512 Samples, 48 kHz): ca. 28 %
  mit Master-FX, ca. 37–43 % ohne Master-FX (inkl. IR-Bypass); Details und
  Messmethode in `docs/performance-optimization.md`.

### Mod-Matrix

- Quelle `RAND` heißt jetzt `RAND+-` (bipolar −1…+1); neue Quelle `RAND+`
  (unipolar 0…+1) nutzt denselben pro Note gezogenen Zufallswert. Neuer
  Source-Choice-Index am Listenende, bestehende Preset-Indizes bleiben stabil.

### UI

- Drehregler: Die Wert-Strichmarkierung wird bei Wert 0 (Mittel- oder
  Links-Nullposition) auf `#686868` abgedimmt; der Kreisrand bleibt unverändert.
- Reset unter Themes setzt jetzt auch die CRT-Werte des aktuellen Themes
  (`monitorCurve/Scan/Glow`) auf die Factory-Defaults zurück (fix für Inverse).
- Preset **Save** und **Save As** überschreiben ohne zusätzliche
  „Overwrite …?“-Sicherheitsabfrage; die normale Preset-Bestätigung beim
  Umbenennen bleibt bestehen.
- Mod-Matrix-Ziele: Die Sektion `Level` heißt jetzt `Amp` mit den Unterpunkten
  `Volume` und `Pan`; `LFO1Ramp`/`LFO2Ramp` heißen jetzt `LFO1Rate`/`LFO2Rate`
  (Choice-Indizes bleiben unverändert).

### Presets

- Mod-Matrix-Routen der Braids-Factory-Presets gegen die polyBraids-Originale
  abgeglichen und 13 Presets korrigiert (u. a. Feierabend mit
  LFO1 → Tape/Drive, Chip Cymbals, Harmonium, LFO_Plucks, Random Hold,
  Rings, Teenytiny, Telephone_Sines).
- Weitere Preset-Anpassungen übernommen: High Modem Sounds, Ice Christals,
  Random Hold, Random Hold 2, Rings, Rings Wow sowie neues Preset
  `Feierabend Poly`.
- Rechtsklick auf ein Preset oder einen Ordner im Preset-Browser öffnet ein
  themefarbenes Kontextmenü mit **Rename**, **Show in Explorer** und
  **Delete Preset** bzw. **Delete Folder**. Die angeklickte Zeile bleibt dabei
  sichtbar ausgewählt und gehovert; der Browser bleibt samt rechter Spalte
  offen und schließt erst, wenn die Maus den gesamten Menübereich verlässt.
- **Rename** benennt Preset-Dateien im selben Ordner bzw. Ordner im selben
  Elternordner um. Bei Namenskonflikten wird nachgefragt bzw. ein Hinweis
  angezeigt; Auswahl und Preset-Key des aktuellen Presets werden mitgezogen.
- **Show in Explorer** markiert die Preset-Datei im Explorer; bei Ordnern wird
  der Ordner selbst geöffnet.
- **Delete** fragt mit `Really delete ...?` und **Confirm** / **Cancel** nach
  (ohne Beschreibungstext) und verschiebt Preset oder Ordner über
  `File::moveToTrash()` in den offiziellen System-Papierkorb (Windows
  Mülleimer, macOS Trash). Schlägt das fehl, wird nichts gelöscht. Der
  Preset-Bank-Root ist vor dem Löschen geschützt; war das aktuelle Preset
  betroffen, wird die Auswahl zurückgesetzt.
- **Save As** hat eine FOLDER-Zeile über der NAME-Zeile: Ordnerauswahl
  (`Presets`, `Presets / Braids`, …) im Stil des Preset-Menüs, vorbelegt mit
  dem Ordner des aktuellen Presets, plus **New...** zum Anlegen neuer
  Unterordner. Overwrite-Abfragen zeigen den relativen Pfad.
- **Open Folder** im Settings-Overlay öffnet den Explorer direkt beim aktuellen
  Preset (Datei markiert) und fällt ohne gültige Auswahl auf den Preset-Ordner
  zurück.
- Preset-State speichert den relativen Preset-Key (`Ordner/Datei.xml`), damit
  gleichnamige Presets in verschiedenen Ordnern eindeutig bleiben.

## 1.2.0 - 2026-12-14

### CRT-Monitor

- Fix: Der GPU-CRT-Monitor startet in Bitwig ohne weißes Flackern beim Öffnen.
  Die normale UI bleibt sichtbar, bis der erste GPU-Frame präsentiert ist; das
  eingebettete OpenGL-Kindfenster wird erst danach deckend geschaltet. Details:
  `docs/ui/crt-monitor.md`.

### Themes

- Standard-Themes sind **Dark** (Default), **Terminal** (bisher Inverse),
  **Atari** und **Inverse** (neu); alle vier starten mit den aktuellen
  Nutzer-Einstellungen. Der CRT-Monitor ist standardmäßig eingeschaltet.
- GUI-Options zeigen vier Theme-Buttons in der neuen Reihenfolge. Alte
  `gui-state.json`-Dateien werden migriert (der frühere experimentelle
  Video-Slot unter Index 3 wird verworfen, damit Inverse mit seinen Werten
  startet).

## 1.1.0 - 2026-12-14

### Filter

- 2×-Oversampling nur für **K35 LP/HP**. A/B-Messungen und ein musikalischer
  Blindtest zeigten dort den einzigen belastbaren Alias-Gewinn; Diode, OB-Xd,
  Xpander, Cascade und Vintage Type 3 laufen wieder auf Hostrate. Details:
  `docs/filter-oversampling-ab.md`.
- Neuer Filtertyp **Multi Xpander** mit den 15 OB-Xd-Xpander-Modi
  (LP1-4, HP1-3, BP2/BP4, N2, PH3 und vier Kombimodi); LP1–LP3 pegeln
  auf LP4 ab.
- Neue Filtertypen **LP/HP/BP/N/Peak/AP Cascade 24 dB** (Cytomic Cascade,
  Andy Simper) mit den Varianten Standard/Driven, LP zusätzlich
  Compensated/Driven Compensated.
- Vintage-Ladder-Subtypes zeigen ihre CPU-Kosten (Type 1 = ++, Type 2 = +,
  Type 3 = niedrig); der pauschale „+CPU“-Hinweis am Filtertyp entfällt.

### UI

- Filter-Menü nutzt jetzt denselben zweispaltigen Browser wie die Presets.
  Ordner nur für Familien mit mehreren Filtervarianten (K35, OB-Xd,
  Cascade 24 dB); Vintage Ladder, Diode und Xpander stehen als Root-Einträge.
  Root, Ordner und Inhalte sind alphabetisch sortiert; der aktuelle Filter
  wird beim Öffnen markiert und sichtbar gescrollt.
- `<`/`>`-Buttons neben dem Filter-Dropdown springen direkt durch die
  Filterliste – wie bei Model- und Preset-Dropdown.
- OSC-Modellmenü, Filter-Subtypes und die übrigen Choice-Dropdowns der
  Hauptseite laufen jetzt ebenfalls als In-Editor-Overlay (CRT-Effekt,
  Scrollen, Tastatur). Das Modellmenü zeigt Name + Beschreibung, aber nur die
  Modelle der aktiven Familie; der Wechsel erfolgt bewusst über den
  BRAIDS-/PLAITS-Schalter.
- Untermenüs öffnen per Hover und schließen wieder, sobald kein Eintrag mehr
  gehovert wird; Klick und Tastatur funktionieren weiterhin.
- Zugeklappt startet der Browser in Dropdown-Breite (mind. 200 px); mit
  geöffnetem Ordner wächst er auf die Zweispaltenbreite (460 px). Die Höhe
  folgt den sichtbaren Zeilen und schrumpft beim Schließen wieder (max. 470 px).
- Das OSC-Modellmenü nutzt wieder die alten 16-pt-Textgrößen (44-px-Zeilen,
  420 px breit); Beschreibungstexte sind in dunklen Themes abgedunkelt.
- Ordnernamen im Browser sind nur fett, wenn der aktive Eintrag darin liegt;
  ein Root-Filter öffnet nicht mehr automatisch den Cascade-Ordner.
- K35 (LP/HP), OB-Xd HP und die Cascade-Modi sind pegelseitig angenähert:
  K35-Trim je nach Drive, HP-Filter bei niedrigem Cutoff zusätzlich
  abgesenkt, Cascade-Familientrim.
- Fix: Das Plaits-Modell wurde im Timer auf 0–15 geklemmt. Dadurch lief in
  Plaits jeder Tick ein Layout und schloss offene Preset-/Filter-Dropdowns.
- Trennlinie zwischen zwei ausgewählten Zeilen im Browser nutzt die normale
  Theme-Linienfarbe (`outline`), damit sie im hellen Atari-Theme sichtbar ist.

## 1.0.0 - 2026-12-13

First stable KLANG release.

### Design system

- Verbindliches Design-System (`DESIGN-SYSTEM.md`): Container-Baum,
  Bänder (Titel/Inhalt/Fuß), Tokens, Rollen und Messregeln.
- `shared/DesignTokens.h` als einzige Quelle für Abstände, Höhen und
  Typografie; `shared/ui/UiColumnPlan.h` für Spalten/Stacks.
- Sektionen einer Spalte sind gleich hoch und unten bündig; Sektionshöhen
  ergeben sich aus Bändern und Zeilen statt aus freien `y`-Werten.
- FILTER-Dropdown, rechte Spalte (VOICES/VOICE HOLD/GLIDE/AMP) und die
  Unterkanten sind nach den Regeln ausgerichtet.
- Overlay-Raster und -Typografie, Preset-Popup-Rollen und Settings-Skala
  vereinheitlicht.
- Abnahmeprotokoll: `docs/spacing-acceptance.md`, Messwerkzeuge
  `tools/measure_spacing.py`, `tools/spacing_model.py` und
  `KLANGRender --verify-layout`.

### Release

- Version 1.0.0; das Settings-Overlay zeigt sie als `v1.0`.
- VST3-Code `Klng`, CID `ABCDEF019182FAEB426A726E4B6C6E67`.

## 0.1.0 - 2026-12-13

First KLANG release: the merged successor of polyBraids and polyPlaits.

### Identity

- Standalone plugin `KLANG`, VST3 code `Klng`
  (CID `ABCDEF019182FAEB426A726E4B6C6E67`), bundle ID
  `com.studiobischof.klang`.
- Data folder `Documents/KLANG`; factory bank in `presets/`.
- Deploys to `polyMutable/VST3/KLANG.vst3`.

### Engines

- Braids and Plaits DSP behind one `OscillatorEngine` interface.
- `shape` is a single 63-entry choice (0–46 Braids, 47–62 Plaits); the
  family is derived from the index.
- Family switch in the MACRO OSC title line, with a short voice crossfade.
- Braids starts with CSAW, Plaits with Classic VA and identical macro
  positions.

### Sound

- Braids-only modulation targets: `Osc/Coarse` (±48 semitones, quantised),
  `Osc/Color`, `Osc/FM` (±60 semitones). Plaits keeps `Osc/Harmonics` and
  `Osc/Morph`.
- Mod-matrix destinations are one fixed, grouped table; the UI names the
  oscillator folder `BRAIDS OSC` / `PLAITS OSC`.
- Noise replaced by `noiseLevel` (0…1) and `noiseTilt` (−1…+1, ±12 dB at
  1 kHz, level-compensated); `Osc/Noise Tilt` added.

### Presets

- Factory bank migrated from both legacy products: 26 Braids + 4 Plaits +
  Init. Plaits shape offset, Braids timbre remap, noise conversion and mod
  destination remap are done offline by `tools/migrate-presets.ps1`.
- No runtime legacy migrations in `loadState`.

### Interface

- Custom two-column preset browser: folders + root presets on the left,
  the active folder's presets on the right; the current preset is marked and
  scrolled into view.
- MACRO OSC title line `BRAIDS OSC ─── PLAITS OSC`; fixed 3-knob geometry.
- Themes reordered: Dark (default), Inverse, Atari; experimental Video last.
- Credits include Braids & Plaits & stmlib.
- KLANG branding, subtitle and preset group layout.

## 1.0.5 - 2026-12-13

### Sound

- The OB-Xd 12 dB bandpass now gets a +6 dB output makeup, so its level matches
  the other filter types and Drive no longer has to be maxed out.
- Paraphonic mode now uses the same equal-power centre gain as a centred poly
  voice; switching Poly/Paraphonic no longer jumps +3 dB.

### Interface

- Parameter values are formatted consistently in the editor and the host:
  cutoff in Hz, drive and amp volume in dB, compressor times in ms, IR low cut
  in Hz, wow/flutter in Hz, ADSR 0-100, and no percent signs.
- Coarse and Fine show numbers only inside the knob; the host parameter list
  keeps `st`/`ct`.
- The Glide time readout is wider, and the ER mix value appears below its knob.

### Presets

- The current user presets are the factory bank now. The bank is embedded as a
  folder zip so subfolders survive the factory install.

No preset-format changes; existing presets load unchanged.

## 1.0.4 - 2026-12-13

### Compatibility

- polyPlaits now has its own VST3 class ID (`PPla`) instead of sharing
  polyBraids' ID (`PBrD`). Hosts can distinguish the two plugins reliably and
  both can be installed and used side by side.
- Projects that used polyPlaits 1.0.3 or earlier must insert the plugin once
  again after updating. Preset files are not affected and load unchanged.

No audio, preset-format or layout changes.

## 1.0.3 - 2026-12-13

### Interface

- Added a **Reset** button under the six theme sliders. It restores the
  current theme's text/line/fill and background settings to their palette
  defaults. The button is right-aligned with the "While Dragging" button, and
  the note "Theme adjustments are saved separately from the presets." sits to
  its left.
- Dragging the theme sliders is now smooth: the full GUI restyle runs at most
  ~60 times per second, the slider being dragged is no longer written back
  mid-drag, and `gui-state.json` is written at most once per timer tick (and
  when the editor closes) instead of on every slider step.

No audio or preset-format changes.

## 1.0.2 - 2026-12-13

### Interface

- Per-theme GUI styling: **TEXT + LINES + FILLS** and **BACKGROUND** each have
  brightness, tint (hue) and saturation and are stored separately for Atari,
  inverse and dark. Switching themes loads that theme's values, nothing is
  carried over; presets never contain GUI style. Theme and GUI style are
  stored globally in `Documents\polyPlaits\ui\gui-state.json` and persist
  across projects/instances, independent of the DAW project.
- Fills (knob bodies, combo and button fields, slider greys, knob highlight)
  follow the text/line tint, saturation and brightness.
- Background brightness uses an absolute −100…100 scale (100 % = white,
  −100 % = black) and starts at the brightness of each theme's background
  colour. Saturation defaults: 45 % for text/lines/fills, 35 % for the
  background.
- Settings sliders show their value in place of the title while dragging, the
  dim overlay is removed during adjustment, double-click resets to the theme
  default, and Shift or the right mouse button enables fine adjustment.
- The mod-matrix add-slot marker, inactive slot bars, level meter, toggle
  handles and sequencer step indicators follow the tint.

### Removed / experimental

- The experimental **Video** theme and its embedded frame sequence were removed
  from the build. The implementation is kept behind the `KLANG_VIDEO_THEME`
  CMake option (off by default) and documented in
  [docs/video-theme.md](docs/video-theme.md).

## 1.0.0 - 2026-12-12

First feature-complete release.

### Master FX

- Convolution reverb (IR) with Pre-Delay, Low Cut and Mix; prepared for a later
  IR selection list.
- Mid/Side compressor with separate threshold, ratio, attack, release and
  makeup for both halves.
- Tape stage with drive, saturation, bias, input/output gain, 30/15 IPS loss
  filter and wow/flutter (free or tempo-synced).
- Dedicated **MASTER FX CHAIN** overlay with stage switches and a master
  bypass; the title-bar chain mirrors its state.
- Saturation 0 bypasses the hysteresis level-matched; the IPS compensation
  shelf and the DC blocker follow the active tape settings.

### Modulation

- Modulation sources expanded to 16 and destinations to 44.
- New sources: `ENV Amp`, `ENV Filter`, `ENV AUX`, `LFO1Ramp`, `LFO2Ramp`
  and the half/quarter-rate LFO variants `LFO1/2`, `LFO1/4`, `LFO2/2`,
  `LFO2/4`.
- New tape destinations: Drive, Sat, Bias, In, Out, Wow Depth/Rate/Var/Drift
  and Flutter Depth/Rate.
- Source and destination lists use `Section/Name` labels and grouped submenus.
- Stable source/destination indices: existing presets keep their routings.

### Interface

- Master FX overlay with three section frames, compact chain box and a calmer
  chain text style.
- Settings overlay now shows the version, project link and the
  **THANKS TO THE OPEN SOURCE FROM** credits.
- The former "Reload UI" button was removed.
- `Init` is always pinned to the top of the preset list (menu, combo and
  prev/next).
- Filter type and ladder-compensation switches fade over a few milliseconds
  instead of clicking.
- Header layout: the master FX chain ends flush with the LFO column, the master
  volume starts at the VOICES column, and the level meter sits with equal
  spacing between volume and settings. Inside the chain, the bypass switch
  aligns with the mod-matrix switches and ER to TAPE are evenly distributed.

### Presets & defaults

- New defaults: IR Mix 10 %, Pre-Delay 15 ms, Low Cut 53 Hz; tape bias 0.5,
  tape output null at +15 dB (display ±20 dB); IPS Off; flutter depth/rate
  0.30; compressor mid makeup +1.1 dB.
- Tape/saturation and value displays use the corrected units and decimals.

## 0.7.3

- Inverse theme contrast, scope history, preset dialog and folder fixes.

## 0.7.2

- Refreshed screenshots and UI alignment fixes.

## 0.7.1

- `shared/` as a Git subtree so plain clones build without a sibling folder.

## 0.7

- Aux envelope, sorted section/name mod lists, 10 matrix slots, percent
  sustain levels and the smaller minimum window size.
