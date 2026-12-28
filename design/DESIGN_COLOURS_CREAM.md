# Cream / Architectural — Farbdokument

Stand: 20.12.2026 · Nur Farben (keine Geometrie, keine Typografie).
Referenz: `preview/KlangThemePreview.cpp` (`applyPreviewPalette(2)`), Palette-Felder aus
`shared/legacy/KlangLookAndFeel.h` (`klangtheme::Palette`).

## Basisfarben

| Rolle | Feld | Wert | Beschreibung |
|---|---|---|---|
| Hintergrund | `bg` | `#E5E2DC` | Warmes Steingrau / Papier |
| Topbar | `topbar` | `#EAE7E1` | Header-/Leistenfläche |
| Panel | `panel` | `#EFECE6` | Karten / Sektionen |
| Hairline | `hairline` | `#CFCAC0` | 1-px-Rahmen, Trennlinien |
| Control Well | `controlWell` | `#D8D4CC` | Eingelassene Nuten, Dropdowns, Toggle-Bett |
| Control Cap | `controlCap` | `#F6F4EF` | Matte Kappen (Knobs, Fader, aktive Zellen) |
| Kappen-Kante | `capEdge` | `#C2BDB3` | Hairline um Kappen |
| Well-Innenkante | `wellInner` | `#B7B1A6` | Dunkle Innenkante der Nuten |
| Oberer Bevel | `bevelTop` | `#FFFFFF` @ 50 % (`#80FFFFFF`) | Feine Lichtkante oben auf aktiven Kappen |
| Gestrichelt | `dashed` | `#9D978C` | Add-Slot-/Inaktive-Rahmen |
| Kontaktschatten | `contactShadow` | `#000000` @ 12 % (`#1F000000`) | Enger Schatten unter Kappen/Karten |

## Text & Icons

| Rolle | Feld | Wert |
|---|---|---|
| Primärtext | `textPrimary` | `#6D6962` |
| Label | `textLabel` | `#635F59` |
| Muted / Hilfstext | `textMuted` | `#807B73` |
| Skalen-Ticks | `tickScale` | `#B8B2A7` |
| Akzent (Signalrot) | `accentRed` | `#C8372D` |
| Akzent gedimmt | `accentRedMuted` | `#C8372D` @ 25 % (`#40C8372D`) |
| Knob-Zeiger | `knobPointer` | `#6D6962` (= `textPrimary`) |
| Knob-Zeiger gedimmt | `knobPointerDim` | `#ADA8A0` |
| Indikator-Füllung | `indicatorInk` | `#6D6962` (Meter-Inhalt, Schalter-/Auswahlbalken, äußerer Volume-/Sat-Ring) |
| Knob-Körper-Bevel | `knobBodyBevel` | `#32363E` (V05-Default, unverändert) |

## Scope (invertiert: helles Display, dunkle Linie)

| Rolle | Feld | Wert |
|---|---|---|
| Scope-Hintergrund | `scopeBg` | `#F6F4EF` |
| Scope-Nulllinie | `scopeGrid` | `#CFCAC0` (= `hairline`) |
| Scope-Trace | `scopeTrace` | `#6D6962` (= `textPrimary`) |

## Segmented Controls

| Rolle | Feld | Wert |
|---|---|---|
| Bett | `segmented.bed` | `#D8D4CC` (= `controlWell`) |
| Inaktiv Fill | `segmented.inactiveFill` | `#D8D4CC` |
| Inaktiv Border | `segmented.inactiveBorder` | `#ABA59A` |
| Inaktiv Text | `segmented.inactiveText` | `#9A958C` |
| Aktiv Fill | `segmented.activeFill` | `#F6F4EF` |
| Aktiv Border | `segmented.activeBorder` | `#C2BDB3` |
| Aktiv Text | `segmented.activeText` | `#6D6962` |
| Listen-Zeile Hover/Auswahl | `list.rowHighlight` | `#D8D4CC` (dunkler als Panel `#EFECE6`) |

## Kurzreferenz (copy/paste)

```
bg            #E5E2DC
topbar        #EAE7E1
panel         #EFECE6
hairline      #CFCAC0
controlWell   #D8D4CC
controlCap    #F6F4EF
capEdge       #C2BDB3
wellInner     #B7B1A6
bevelTop      #FFFFFF 50%   (#80FFFFFF)
dashed        #9D978C
contactShadow #000000 12%   (#1F000000)
textPrimary   #6D6962
textLabel     #635F59
textMuted     #807B73
tickScale     #B8B2A7
accentRed     #C8372D
accentRedMuted #C8372D 25%  (#40C8372D)
knobPointer   #6D6962
knobPointerDim #9A958C
indicatorInk  #6D6962
knobBodyBevel #32363E
scopeBg       #F6F4EF
scopeGrid     #CFCAC0
scopeTrace    #6D6962
seg.bed       #D8D4CC
seg.inactiveFill   #D8D4CC
seg.inactiveBorder #ABA59A
seg.inactiveText   #9A958C
seg.activeFill     #F6F4EF
seg.activeBorder   #C2BDB3
seg.activeText     #6D6962
list.rowHighlight  #D8D4CC
```
