# Surge XT 1.4 Filter – Status in KLANG

Stand: 26.12.2026. Info zur Einordnung der mit Surge XT 1.4 (Dezember 2026)
neu vorgestellten Filter gegenüber dem KLANG-Filterangebot.

## Übersicht

| Surge XT 1.4 Filter | In KLANG? | Umsetzung / Grund |
|---|---|---|
| **Oberheim Xpander (15 Typen)** | Ja | Filtertyp `Multi Xpander` (Index 9) auf `sst::filters::fut_obxd_xpander`; `xpanderSubtype` 0–14 = `LP1…LP4, HP1…HP3, BP2, BP4, N2, PH3, HP2+LP1, HP3+LP1, N2+LP1, PH3+LP1`. Siehe `src/PluginProcessor.cpp`, `src/FilterResponseGraph.h`, Manual-Abschnitt „Multi Xpander“. |
| **Vintage Ladder Type 3 (sparsamer)** | Ja | Filtertyp `LP Vintage Ladder` auf `sst::filters::fut_vintageladder`; `ladderSubtype` bietet zusätzlich `Type 3 Comp.` und `Type 3` (sst-Subtypes 4/5). Type 3 ist die günstigste Variante. Siehe `src/PluginProcessor.cpp`, Manual-Abschnitt „LP Vintage Ladder“. |
| **Fast SVF (6 Typen, Cytomic SVF)** | Nein, bewusst nicht angebunden | Siehe Entscheidung unten. Der Code liegt zwar in der vendored `sst-filters`-Library (`fut_cytomic_svf`, „MULTI Fast SVF“), ist aber nicht an `filterType`, das Filtermenü, den Response-Graph oder die Subtype-Auswahl angebunden. |

## Entscheidung zu Fast SVF

Der Fast SVF wurde bewusst nicht als Filtertyp aufgenommen, weil er
gegenüber dem vorhandenen Angebot keinen eigenen Klangcharakter beisteuert:

- Er ist von Andy Simper als sehr günstiger, gutmütiger State-Variable-Filter
  für schnelle Modulations-Sweeps gedacht (Performance-/Allround-Werkzeug),
  nicht als Charakter-Filter.
- Die Rolle eines sauberen State-Variable-/Cytomic-Filters decken bereits
  **OB-Xd 12 dB** (`Standard`/`Pushed`) und die **Cascade-24-dB**-Familie
  (sechs Topologien, `Standard`/`Driven`) ab.
- Xpander und Vintage Ladder Type 3 wurden dagegen übernommen, weil sie klar
  unterscheidbare Klangfarben bzw. den günstigen Ladder-Zusatz bringen.

Die übrigen neuen Surge-XT-1.4-Filter sind damit abgedeckt; eine spätere
Aufnahme des Fast SVF wäre nur eine Parameter-/Menü-/Graph-Erweiterung, da
die DSP in `vendor/sst-filters` bereits vorhanden ist.
