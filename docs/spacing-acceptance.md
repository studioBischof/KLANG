# Spacing Acceptance — KLANG

**Datum:** 13.12.2026
**Schema:** 54
**Editor:** 1220 × 696
**Regeln:** `DESIGN-SYSTEM.md` · **Auftrag:** `DESIGN-SPACING-BRIEFING.md`

---

## 1. Ergebnis

Die Zielgeometrie aus `DESIGN-SYSTEM.md` §5.3 ist erreicht. Alle fünf Spalten
enden auf **678**, alle Sektions-Gaps sind **16**, der Content-Top ist **32**.
Die Rahmenhöhen kommen aus `UiColumnPlan.h`, nicht aus JSON.

| Spalte | x | Höhen | Gaps | Unterkante |
|---|---:|---|---|---:|
| 1 | 18 | 436, 162 | 16 | 678 |
| 2 | 258 | 290, 308 | 16 | 678 |
| 3 | 498 | 299, 299 | 16 | 678 |
| 4 | 738 | 316, 282 | 16 | 678 |
| 5 | 978 | 290, 74, 86, 116 | 16, 16, 16 | 678 |

---

## 2. Prüfungen

| Prüfung | Ergebnis |
|---|---|
| Build `KLANGRender` (Release) | grün, nur bestehende DSP-Warnungen |
| `measure_spacing.py --expect` (Dark) | **Exit 0** — alle Erwartungen erfüllt |
| `KLANGRender --verify-layout` | **Exit 0** — 5 Spalten, 12 Sektionen |
| `spacing_model.py` | **Exit 0** — Regeln R1–R6 erfüllt |
| T4 → T5 Snapshot | **byte-identisch** (`D81599B7…`) |
| Inverse/Atari gerendert | gesichtet, Geometrie identisch |
| `uiSchemaVersion` | 54; Sektions-JSONs ohne `height`/`spaceAfterSectionTitle` |
| UI-Sicherung | `Documents/KLANG/ui-backup-pre-t4` |

**Beweise:** In den Ausgaben bezeichnet `Content-Top 64` bzw. `contentTop 64`
den Spaltenstart (`columnTop 64` = `headerHeight`; nicht zu verwechseln mit
`contentTop = 32` lt. Design-System §4).

```text
measure: Editor 1220x696
         Content-Top 64 · Column-Bottom 678 · Margin L/R 18/18
         Col 1 18 224 2 436,162 16 678
         Col 2 258 224 2 290,308 16 678
         Col 3 498 224 2 299,299 16 678
         Col 4 738 224 2 316,282 16 678
         Col 5 978 224 4 290,74,86,116 16,16,16 678
         Alle Erwartungen erfuellt.

verify:  Layout OK: 5 Spalten, 12 Sektionen, contentTop 64, Unterkante 678.

model:   gemeinsame Oberkante 96, gemeinsame Unterkante 678, Gap 16.
```

*Fußnote:* Das Literal `contentTop 64` im Verify-Output ist der Spaltenstart
(`headerHeight` 64), nicht der Rahmen-Content-Top 32 (Design-System §4).

---

## 3. Was sich sichtbar geändert hat

- **FILTER:** Dropdown bei y=96, 8 px unter dem Titeltext (vorher 4 px).
- **Envelopes:** Content beginnt bei y=96, kein Überlappen des Titel-Switch;
  `vSliderRow` 234 → 199, Sektionen 299 statt 304.
- **Spalte 3:** Unterkante 678 statt 696, Gap 16 statt 24.
- **Spalte 4:** LFO 316, Mod-Matrix 282, Gap 16 statt 18.
- **Spalte 5:** Voices 290, Voice Hold 74, Glide 86, Amp 116.
- **Titel:** Inset 12; Switch bei y+9, Breite 200.
- **FILTER MODS:** 84 px Luft unten (70 Slack + 14 Fußband) — bewusst.

---

## 4. Overlays / T8

| Prüfung | Ergebnis |
|---|---|
| `masterFx::*` / `presetPopup::*` Tokens | eingeführt und verwendet |
| Overlay-Typografie | `overlayTitle`, `dialogTitle`, `popupRow`, `popupHeader`, `popupItem` |
| Popup-Farben | `scrollThumb`, `rowHover`, `rowSelected` |
| Settings-Skala | 676 → 696; Panel sitzt vollständig im Bild |
| Haupt-Snapshot | byte-identisch zu T5 (`D81599B7…`) |
| Font-Literale außerhalb `DesignTokens.h` | **0** im Standardbuild; Ausnahme `KLANG_CUSTOM_FONT`-Block in `UiTheme.h` (15/13) |
| `withAlpha` außerhalb `UiTheme.h` | dokumentierte Ausnahmen: `VideoBackdrop` (nur `KLANG_VIDEO_THEME`), `BrowserPopup` (Akzent-Alpha der aktuellen OSC-Beschreibung), `PluginEditor`/`PolyWidgets` (Alpha-Normalisierung auf 1.0), `MonitorEffect` (Scanline-Stärke) |
| `activeTheme` im Painting-Code | **0** außerhalb `UiTheme.h` (nur Log/Dump: `RenderTest.cpp:372/405`, `PluginEditor.cpp:1802`); bekannte `atariLook`-Direktbranches (`PluginEditor.cpp:2011`, `BrowserPopup.h:746`) als offene Nachführung vermerkt |
| `--audit-interaction` | **Exit 0** — Stand 16.12.2026: 133 deklariert, 217 Standard, 164 Hand |

Bilder: `docs/assets/t8/settings-dark.png`, `settings-inverse.png`,
`overlay-dark.png`. Audit-Dump: `tools/interaction-audit.json`.

---

## 4b. Nachtrag: OSC-Modellbeschreibung

- Die Beschreibung reserviert **zwei Zeilen** (34 px) und beginnt immer
  **oben** im Slot; sie wird nicht vertikal zentriert.
- Sie bleibt einzeilig, wenn der Text passt, und nutzt bei Bedarf die zweite
  Zeile. Kein horizontales Stauchen, kein Abschneiden.
- Geometrie unverändert: MACRO OSC 436, SCOPE 162.
- Evidenz: `docs/assets/t10/desc7-dark.png`.
- Verify/Measure bleiben Exit 0.

---

## 4c. Nachtrag: horizontale Ausrichtung

- Horizontale Slider-Tracks laufen jetzt über die volle 200-px-Content-Breite;
  der Thumb-Radius-Inset entfällt, der Thumb wird an den Enden geklemmt.
  Captions beginnen an der Content-Kante.
- Der horizontale Thumb hat die rotierte Vertikalform: **11 × 18 px**
  (vertikale Fader: 18 × 11 px). Der Noise-Slider nutzt die volle Breite bis
  zum Tilt-Knopf.
- Mod-Matrix-Zeile: Switch 6 px bündig links, 4 px Gap, zwei gleich breite
  Dropdowns (76 px), 8 px Gap, Amount-Knob 24 px bündig rechts.
- Evidenz: `docs/assets/t11/thumb-dark.png`.
- Geometrie, Verify und Measure bleiben unverändert (Exit 0).

---

## 4d. Nachtrag: Scope-Titelzeile

- PRE/POST/LFO sitzen im selben Textband wie der SCOPE-Titel (y 11…24).
- Die Titel-Linie endet 8 px vor der **sichtbaren** PRE-Tinte; der Inset ist
  auf 100 gesetzt (nicht auf das unsichtbare Switch-Rechteck bezogen).
- Evidenz: `docs/assets/t12/line-dark.png`.

---

## 4e. Nachtrag: Token-Hygiene (16.12.2026)

- **Tokens:** Die Row-Tokens (`rowToggle`, `rowChoice`, `rowChoiceTitled`,
  `rowSlider`, `rowKnobs`, `rowTitle`) stehen in `DesignTokens.h` und werden in
  den C++-Fallback-Specs (`UiLayout.h`) verwendet. Ergänzt: `titleRuleY`
  (`titleInsetY + titleRuleOffset` = 17), `sliderTrackInset` (13) und
  `roles::zeroMarker()` (Highlight abgeschwächt Richtung `page`; korrigiert
  16.12.: kein Festwert-Grau mehr, Farbton folgt dem Theme-Highlight).
- **Editor/Spalten:** `editorWidth`/`editorHeight` werden im Editor verwendet;
  `columnX(n) = edgeMargin + n × (columnWidth + columnGap)` leitet die
  Spalten-x-Positionen in `PluginEditor.cpp` ab.
- **ModMatrix:** Effektives `contentTop` ist 32 — das Custom-Layout offsettet
  die Header um +32 vom Slot-Rand; der `canvasSlot`-Default 0 ist beabsichtigt
  (Kommentar im Code).
- **84-px-Invariante:** `spacing_model.py` erzwingt für FILTER MODS
  `slack == 70` und `h == 308` (84 px Luft = 70 Slack + 14 Fußband).
- **Verifikation:** KLANGRender-Build grün; `--verify-layout` Theme 0–3 Exit 0;
  `spacing_model.py` Exit 0; Audit Exit 0 (133 deklariert, 217 Standard,
  164 Hand). Keine Verhaltensänderung, Geometrie unverändert.

---

## 5. Offen

- **T9 (erledigt):** Hover-Policy ist in VST3/CLAP umgesetzt und vom Nutzer
  im laufenden Editor abgestimmt; Nachweis über den Interaktions-Audit
  (§9.3 im Design-System), nicht über statische Snapshots.
- **Einzige Designentscheidung:** FILTER MODS behält 84 px Luft. Eine Änderung
  braucht einen Inhaltsbeschluss, keine Höhenänderung. Die 84 px sind in
  `spacing_model.py` als Invariante abgesichert (`slack == 70`, `h == 308`).

---

## 6. Befehle

```powershell
$klang = 'C:\Users\bjoern\Documents\OpenCode\KLANG'
$cmake = 'C:\Program Files\Microsoft Visual Studio\18\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe'
$exe = "$klang\build\KLANGRender_artefacts\Release\KLANGRender.exe"

& $cmake --build "$klang\build" --config Release --target KLANGRender
pwsh C:\Users\bjoern\Documents\OpenCode\polyMutable\tools\render-snapshots.ps1
python C:\Users\bjoern\Documents\OpenCode\polyMutable\tools\measure_spacing.py `
  C:\Users\bjoern\Documents\OpenCode\polyMutable\docs\assets\t5\schema-dark.png `
  --expect C:\Users\bjoern\Documents\OpenCode\polyMutable\tools\spacing-expect.json
python C:\Users\bjoern\Documents\OpenCode\polyMutable\tools\spacing_model.py
& $exe --verify-layout C:\Users\bjoern\Documents\OpenCode\polyMutable\tools\spacing-expect.json
```
