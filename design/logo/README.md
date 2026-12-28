# KLANG Logo — drei Sinuswellen (Vektorvorschlag)

Vektorfassung des Logo-Vorschlags: Wortmarke **KLANG** in der aktuellen
Synthesizer-Schrift, direkt dahinter die drei Sinuswellen, darunter der
Untertitel in derselben Schrift.

## Dateien

| Datei | Inhalt |
| --- | --- |
| `klang-waves.svg` | Nur das Mark: drei Sinuswellen, `viewBox 0 0 204 222` |
| `klang-logo-dark.svg` | Komplettes Lockup, Dark-Theme (Topbar `#15171A`) |
| `klang-logo-cream.svg` | Komplettes Lockup, Cream-Theme (`#EAE7E1`) |
| `header-preview.html` | Header-Mockups in echten Plugin-Maßen (1× / Zoom 3×), Varianten A–D (A: 24 px, 2,2 px vom G) |
| `generate_logo.py` | Generator (Pfade, Kenntext, Lockups, Preview) |

Alle Texte in den SVG-Lockups sind **Konturen** (keine Font-Abhängigkeit) aus
`C:\Windows\Fonts\verdanab.ttf` (KLANG) und `verdana.ttf` (Untertitel).

## Schrift

Das Plugin nutzt die eingebetteten Film-Schriften (IBM Plex Sans / Chakra
Petch); der frühere `KLANG_CUSTOM_FONT`-Schalter ist entfernt. Ohne
Film-Schriften greift der JUCE-Default (auf Windows **Verdana**, siehe
`juce_DirectWriteTypeface_windows.cpp`).

- Logo: 26 px Bold → em 21,39 px, Laufweite ≈ 82,2 px (ohne Extra-Tracking,
  wie im Header)
- Untertitel: 10,5 px Regular → em 8,64 px, Laufweite ≈ 151,6 px
- Glyphen-Start im Header: x = 23 (Logo) / x = 25 (Untertitel), wegen
  `Label`-Border links = 5 px; Grundlinien y = 34,5 / y = 50,4

## Wellen-Geometrie

- Eine volle Sinusperiode pro Welle, Start auf der Mittellinie nach unten
  (erstes Tal), dann Berg, Ende auf der Mittellinie.
- Alle drei Wellen starten und enden im selben Punkt.
- Amplituden (äußerste → innerste): **100 / 74 / 50** Einheiten (Verhältnis
  1,0 / 0,74 / 0,50).
- Abschwächung (Opazität): **38 % / 62 % / 100 %**; die kleinste Welle trägt
  die Highlight-Farbe (`accent::red`).
- Strichstärke **12 Einheiten** für alle drei Wellen (ca. 1,3 px bei 24 px
  Headergröße – bei 10 Einheiten sonst zu filigran),
  `stroke-linecap="round"` für die weich abgerundeten Enden, kein Glow
  (V05-Policy).

## Header-Maße und Untertitel-Frage (1× = 1220 × 64 px)

| Element | x / y |
| --- | --- |
| KLANG | x 23 … 105,2, Versal y 18,9 … 34,5 |
| Welle (H = 24 px, 1,54 × Versalhöhe) | x 107,4 … 129,5 (Abstand zum G: 2,2 px), y 14,7 … 38,7 |
| Untertitel | x 25 … 176,6, Glyphen-Oberkante y ≈ 44,1, Grundlinie 50,4 |
| Undo/Redo | x = 244 |

Ergebnis: Der Untertitel muss **nicht** verkleinert werden. Bei 24 px
Wellenhöhe endet die Welle bei y ≈ 38,7 und die Untertitel-Glyphen beginnen
erst bei y ≈ 44 → ca. **5,4 px Luft**. Die Welle steht zwar horizontal über
dem Wortende des Untertitels (`polyphonic`), aber in einer eigenen Zeile
darüber.

Grenzen:

- Variante B (26,5 px, 1,7 × Versalhöhe, Mockup-Proportion) passt ebenfalls
  (Unterkante 40 px, 4 px Luft).
- Ab ca. 28 px Wellenhöhe (oder tieferer Zentrierung) berührt die Welle die
  Untertitelzeile (Variante C im Preview: 32 px = 0,36 × Wortbreite, wie im
  großen Mockup-Verhältnis → läuft in `polyphonic`).
- Abgesetzt hinter dem Untertitel (x ≥ 183) wäre kollisionsfrei, wirkt aber
  mit 78 px Abstand zum G getrennt und drängt an Undo/Redo (x = 244).

## Farben

| Theme | Hintergrund | Wortmarke | Untertitel | Akzent |
| --- | --- | --- | --- | --- |
| Dark | `#15171A` | `#EEF0F4` | `#989DA6` | `#D93B3B` |
| Cream | `#EAE7E1` | `#6D6962` | `#9A958C` | `#C8372D` |

Im Plugin würde die Welle `accent::red` (V05) bzw. `accent` (Legacy/Video)
übernehmen; der bisherige rote Vollpunkt entfällt im Vorschlag.
