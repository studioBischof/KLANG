# Der Kompressor in KLANG — Stereo/M-S-Modi, Sinn, Einsatz und Zusammenspiel mit den Early Reflections

Dieses Dokument fasst zusammen, **wofür der Kompressor in KLANG gut ist**,
**was er im Unterschied zu den Mid/Side-Makeup-Gains leistet** und **wie er mit
der Early-Reflections-Stufe (ER) zusammenspielt**. Der Kompressor hat zwei
Modi: **Stereo** (Standard, ein gemeinsamer L/R-Detektor, stabile Breite) und
**M/S** (unabhängige Mid/Side-Dynamik, kreative Breitenbearbeitung). Die
M/S-spezifischen Abschnitte unten gelten für den M/S-Modus. Es ergänzt das
[Compressor-Tutorial](Compressor-Tutorial.md), die
[Master-FX-Chain-Tutorials](Master-FX-Chain-Tutorial.md) und den Abschnitt
„Compressor (Stereo / M/S)“ im [KLANG-Manual](KLANG-Manual.md).

---

## 1. Wozu der Kompressor neben den Mid/Side-Gains?

Kurz gesagt: **Die Makeup-Gains sind lineare, zeitlose Pegelsteller. Der
Kompressor ist pegel- und zeitabhängig — er verändert die Hüllkurve des
Signals, nicht nur sein Verhältnis.**

| | Mid/Side-Makeup-Gain | M/S-Kompressor |
|---|---|---|
| Wirkung | fester linearer Faktor auf Mid bzw. Side | Threshold + Ratio + Attack + Release |
| Abhängigkeit | keine — egal ob laut/leise, Transient/Sustain | reagiert auf Pegel und Zeitverlauf |
| Ändert | nur Balance (Breite, Zentrierung) | Dynamik, Hüllkurve, Dichte, Punch, Sustain, dynamische Breite |
| Vor Tape | nein | ja: bestimmt, wie gleichmäßig/hart das Tape angefahren wird |

Im **Stereo-Modus** (Standard, `compMode = Stereo`) ist der KLANG-Kompressor
ein normaler stereoverlinkter Kompressor: ein Detektor auf `max(|L|, |R|)` und
ein gemeinsamer Gain für beide Kanäle. Die Breite bleibt dynamisch konstant;
die Side-Regler werden ausgegraut und ignoriert. Im **M/S-Modus** sind es zwei
**unabhängige Feedback-Kompressoren** auf `Mid = L + R` und `Side = L − R`, die
getrennt komprimiert und danach wieder zu L/R gemischt werden; hier bewegt
sich das Mid/Side-Verhältnis dynamisch. Weil der Detektor das bereits
komprimierte Signal sieht, ist die Antwort in beiden Modi
**programmabhängig**: Transienten werden eher „umarmt“ als hart geklippt,
Sustain-Material sackt stärker in die Gain-Reduktion. Ein fester
**20-Hz-Hochpass** hält Sub-/DC-Anteile aus dem Detektor.

**Merksatz:** Willst du nur das Verhältnis Zentrum/Raum ändern → Makeup-Gains
(nur M/S). Willst du Spitzen zähmen, Dichte/Punch/Sustain formen oder das Tape
gleichmäßiger anfahren, ohne die Breite zu bewegen → Stereo-Modus. Für
bewusste Breitenbewegung oder Side-Kompression mit Side-Makeup → M/S-Modus.
Das Makeup danach ist immer nur der lineare Ausgleich für das, was der
Kompressor weggenommen hat.

### Parameter-Überblick

| Bereich | Threshold | Ratio | Attack | Release | Makeup |
|---|---|---|---|---|---|
| **Mid** | −30 … 0 dB | 1 … 10 | 1 … 100 ms | 10 … 1000 ms | −12 … +24 dB |
| **Side** | −30 … 0 dB | 1 … 10 | 1 … 100 ms | 10 … 1000 ms | −12 … +24 dB |

- `Ratio = 1` schaltet die jeweilige Kompression praktisch aus.
- **Stereo / M/S** (vertikales Toggle in der Mitte zwischen den Spalten)
  wählt den Modus. In Stereo sind die Side-Regler, Mid Solo/Side Solo und Link
  ausgegraut; das linke Reglerpaar steuert den normalen Stereokompressor.
- **Mid Solo / Side Solo** (nur M/S) hören nur die Mid- bzw. Side-Hälfte ab;
  erneuter Klick zurück auf Mid+Side. Solo ist reines Monitoring und wird
  nicht im Preset gespeichert.
- **Link** (nur M/S) koppelt nur die Reglerbewegungen (gleiches Delta, Offset
  bleibt); die Detektoren/Gains bleiben unabhängig. Kein Dynamics-Link.
- **Mono** (unter Link) faltet das Ausgangssignal der Master-FX-Kette zur
  Mono-Kontrolle auf Mono; reines Monitoring, nicht im Preset gespeichert, in
  beiden Modi nutzbar (auch bei umgangenem Kompressor). Side Solo + Mono ergibt
  erwartungsgemäß Stille.
- **COMP** im Overlay/der Titelzeile schaltet die Stufe, **Master FX** die
  ganze Kette.
- Wertebereiche und Grenzen stehen in `MasterFx.cpp`; das Manual nennt
  Defaults (Stereo/Mid: Thr −15,9 dB, Ratio 5,1, Attack 20,8 ms, Release
  601 ms, Makeup +1,1 dB; Side: Thr −20,3 dB, Ratio 3,0, Attack 15,8 ms,
  Release 805 ms, Makeup 0 dB). Alte Presets ohne `compMode` öffnen in M/S.
- **Threshold-Referenz:** Gleiche Threshold-Zahlen bedeuten in Stereo und M/S
  nicht dasselbe. Stereo erkennt `max(|L|, |R|)`; M/S erkennt `Mid = L + R`
  und `Side = L − R` (ohne `/2`). Bei zentriertem Material (`L = R`) ist der
  Mid-Detektor bis zu +6 dB heißer als der L/R-Detektor im Stereo-Modus (z. B.
  `L = R = 0,5` → `Mid = 1,0`). Mid- und Side-Thresholds sind auch
  untereinander nicht direkt vergleichbar, da Side bei üblicher Breite
  deutlich leiser ist. Beim Umschalten von Stereo auf M/S mit unveränderten
  Werten komprimiert die Mitte daher meist stärker — Threshold danach
  anpassen. Die `/2`-Rekonstruktion verhindert nur einen Gesamtpegel-Boost,
  nicht die unterschiedliche Detektor-Referenz.

---

## 2. Was der Kompressor konkret bringt

**Stereo-Modus (normaler, verlinkter Kompressor):**
- Glue und Dichte auf dem Bus: Spitzen werden eingefangen, das Material klingt
  voller statt nur lauter; die Stereobreite bleibt stabil.
- Punch-Formung: schneller Attack (5–15 ms) betont den Einschlag, sehr
  schneller Attack (1 ms) macht den Anfang weich/rund, langsamer Attack
  (30–100 ms) lässt den Punch durch.
- Sustain/Atmung: kurzes Release hält lebendig, langes Release (600–1000 ms)
  erzeugt Pumpen und zieht die Tails zusammen.
- Peak-Kontrolle vor dem Tape (gleichmäßigere Sättigung).
- **Mono**-Button prüft, wie das komprimierte Signal im Mono-Folddown klingt.

**M/S-Modus:**

**Mid-Kanal (Zentrum):**
- Glue und Dichte auf dem Bus, Zentrum formen: Spitzen werden eingefangen,
  das Material klingt voller statt nur lauter.
- Punch-Formung (Attack wie oben) und Sustain/Atmung (Release wie oben).
- Peak-Kontrolle vor dem Tape (gleichmäßigere Sättigung).

**Side-Kanal (Breite/Raum):**
- **Dynamisches Breitenmanagement:** breite Spitzen werden gezähmt, während
  die mittlere Breite bleibt. Achtung: Da Mid und Side unabhängig laufen,
  kann die Breite über die Zeit atmen/pumpen – das ist der kreative
  Width-Effekt dieses Modus, kein transparenter Bus-Kompressor.
- **Der Widening-Trick:** Side komprimieren (z. B. Ratio 4, Thr −24 dB,
  10 ms, 250 ms) und danach Side Makeup anheben (+6 dB). Ergebnis: **breiter
  als das Original**, aber mit kontrollierten Spitzen (Kern des
  Compressor-Lab-Tutorials).
- **Fokussieren:** Side-Threshold runter / Ratio hoch / Side-Makeup runter →
  das Bild zieht zur Mitte, der Mid dominiert.
- **Pegelabhängige Breite:** Mid und Side unterschiedlich komprimiert → laute
  Passagen öffnen oder fokussieren stärker als leise. Eine zeitliche/
  pegelabhängige Bewegung, die reine Gains nicht erzeugen.

**Grenzen:** kein externes Sidechain-Keying (Detektor nutzt das eigene
Signal), kein EQ im Detektor außer dem festen 20-Hz-Hochpass, kein
Dry/Wet-Mix. Vor allem ist der Kompressor **kein Separation-/Clarity-Werkzeug**:
Er formt Hüllkurve, Dichte, Punch und Breite, trennt aber keine Stimmen oder
Partiale. Klarheit entsteht über Arrangement, Modell-/Filter-/EQ-Wahl und das
Vermeiden von Frequenz-Masking; zu viel Kompression oder extreme M/S-Breite
kann die Balance sogar unruhiger machen oder im Mono-Folddown dünn klingen.

---

## 3. Gute Einsatzbeispiele zur Kompression

| Ziel | Einstellung |
|---|---|
| **Sanfter Glue** (Stereo, kaum hörbar) | Ratio 2–3, Threshold knapp an den Spitzen, Attack 20–40 ms, Release 150–400 ms, Makeup +1–2 dB. |
| **Punchiges Zentrum** (Stereo) | Attack 5–15 ms, Release 80–150 ms, Ratio 4–6, moderates Makeup. |
| **M/S sanfter Glue** | Mid: Ratio 2–3, Threshold knapp an den Spitzen, Attack 20–40 ms, Release 150–400 ms, Makeup +1–2 dB. Side: Ratio 1,5–2,5, Threshold 4–6 dB höher. |
| **Breiter & offen** (M/S) | Mid stärker komprimieren, Side-Threshold hoch/Ratio niedrig, Side-Makeup +1–3 dB (bzw. Tutorial: Side Ratio 4, Thr −24, Attack 10 ms, Release 250 ms, Makeup +6 dB); mit Mono prüfen. |
| **Mono / fokussiert** (M/S) | Side-Threshold runter, Side-Ratio hoch, Side-Makeup negativ. |
| **Lo-fi-Squash vor Tape** | Mid/Stereo: Ratio 6–10, niedriger Threshold, schneller Attack, langsames Release, Makeup hoch; danach Tape für Farbe. |
| **Pumpen / Breathing als Effekt** | Stereo oder M/S: Release 600–1000 ms, Threshold so, dass die Phrase durchgehend über der Schwelle liegt. |
| **Mono-Quelle stereo machen** | ER erzeugt den Side-Anteil; im M/S-Modus hält der Mid-Kompressor zusammen und Side-Makeup weitet den Raum, im Stereo-Modus regelt der Kompressor die Summe. |
| **Drifting Ambient** | Studio A, langsamer Comp-Attack, Wow/Variance/Drift — der Kompressor hält die langsamen Bewegungen zusammen. |

**Praktisch zum Einstellen:**
- Zuerst den passenden **Modus** wählen: Stereo für normalen Glue/Druck,
  M/S für Breite/Width-Bewegung.
- Im M/S-Modus **Mid Solo / Side Solo** nutzen, um eine Hälfte isoliert
  einzustellen, dann zurück auf Mid+Side.
- **Mono** zum Prüfen der Monokompatibilität nutzen (in beiden Modi).
- **COMP** als A/B-Referenz togglen.
- Tutorial-Startpunkt (Compressor Lab):
  `Mid Thresh −20 dB · Ratio 4,0 · Attack 10 ms · Release 250 ms · Makeup +4,5 dB`
  und
  `Side Thresh −24 dB · Ratio 4,0 · Attack 10 ms · Release 250 ms · Makeup +6 dB`.

---

## 4. Zusammenspiel mit den Early Reflections

Die Kette hat die feste Reihenfolge

**Amp → Early Reflections → Kompressor (Stereo / M/S) → Tape → Master**

Deshalb gilt: **ER erzeugt den Side-Anteil und den Raum, der Kompressor zähmt
und dosiert ihn.** Im Stereo-Modus geschieht das über den gemeinsamen
L/R-Gain (die Breite bleibt stabil); die folgenden Side- und M/S-Kopplungen
gelten für den M/S-Modus.

### 4.1 Warum ER → COMP so gut passt

- **ER ist bei Mono-Quellen die einzige Quelle für echten Side-Anteil.** Ein
  trockenes Monosignal hat `L − R = 0`; im M/S-Modus hätte der Side-Kompressor
  nichts zu tun, und im Stereo-Modus gibt es keinen Unterschied zwischen L und
  R. Erst die links/rechts unterschiedlich ankommenden Reflexionen der ER
  (Stereo-IR; Wet-Pfad mit Pre-Delay und Low Cut) erzeugen Stereo/Side. Der
  Kompressor sitzt danach und kann diesen Anteil formen.
- **COMP allein erzeugt keinen Raum.** Im Stereo-Tutorial ist COMP allein
  genauso subtil wie ER allein. **ER + COMP zusammen** öffnen den Raum: ER
  liefert bei 8,5 % Mix einen leisen, aber breiten Side-Anteil; der
  Side-Kompressor mit schnellem Attack (1 ms) hält die Spitzen flach und
  **Side Makeup (+10,8 dB)** hebt diesen Anteil in einen deutlich hörbaren
  Raum, während der Mid-Kompressor das Zentrum punchy hält.
- **Der Kompressor macht ER nicht rückgängig:** Er verändert nicht
  Pre-Delay, IR-Charakter oder Reflexionszeit, sondern nur Hüllkurve
  (Attack/Release) und das Mid/Side-Verhältnis danach. Dafür kontrolliert er
  die Spitzen, die ER + Dry in die **Tape**-Stufe weitergeben —
  gleichmäßigere Sättigung.

### 4.2 Die konkreten Kopplungen

**ER-Mix bestimmt, wie viel Side der Kompressor sieht.**
Mehr Mix = mehr Side und mehr Gesamtpegel. Deshalb liegt der Side-Threshold
oft deutlich unter dem Mid-Threshold (Mono-Lab z. B. Mid −20,6 / Side
−25,1 dB; Compressor Lab Mid −20 / Side −24). Alternativ: Mix klein halten
und die Breite über Side Makeup holen (Stereo-Tutorial: 8,5 % Mix +
Side Makeup +10,8 dB). Das ist der Kern des „ER + COMP“-Tricks: lieber leisen,
sauberen ER-Side-Anteil mit dem Kompressor anheben als ER aufreißen und den
Raum matschig machen.

**Attack/Release treffen auf Pre-Delay und Reflexions-Tail.**
- Der Direktklang trifft den Detektor zuerst, die Reflexionen kommen um das
  **Pre-Delay (0–50 ms)** verzögert und laufen dann als Tail aus.
- **Kurzes Release (< Pre-Delay):** Der Kompressor hat sich erholt, bevor die
  Reflexionen ankommen → der Raum blüht natürlich auf, wirkt offener.
- **Langes Release (deutlich länger als Pre-Delay/Tail):** Der Kompressor
  hält die Reflexionen unten → der Raum „atmet“ oder wird nach jedem
  Einschlag weggedrückt (Pumping/Saugen). Als Effekt reizvoll, für
  natürlichen Raum kontraproduktiv.
- **Schneller Side-Attack** (z. B. 1 ms) bügelt die breiten Spitzen der
  Reflexionen sofort ab und macht die Breite stabil; **langsamer Side-Attack**
  lässt die breitesten Einschläge durch → das Stereobild springt hörbar.

**IR-Charakter und Low Cut.**
- **Kurze, trockene IRs** (Small Tiled, Small Wooden, Studio C) liefern
  kompakte, eher transiente Side-Energie — der Side-Kompressor greift direkt
  an den Reflexionsspitzen an.
- **Lange, offene IRs** (Studio A) liefern dichten, diffusen Side-Tail. Die
  Feedback-Topologie sackt bei Sustain stärker ab — hier lohnt ein etwas
  zahmeres Side-Verhältnis bzw. kürzeres Release, damit der Raum nicht
  zusammengedrückt wird.
- **IR Low Cut** wirkt nur auf den Wet-Pfad. Er hält den Bass trocken und
  verhindert, dass tieffrequente Reflexionen den Side-Detektor auslösen — das
  Zentrum bleibt unten stabil und der Side-Kompressor reagiert nur auf den
  Raumanteil, den man wirklich formen will (typisch 80–300 Hz, je nach IR).

**Programmabhängiges Verhalten nutzen.**
Weil der Detektor das bereits komprimierte Signal sieht, reagiert der
Kompressor auf die *Summe* aus Dry + Reflexionen: Laute Direktanschläge
nehmen Gain weg, die leiseren Reflexionen dahinter werden mitgenommen. Genau
das macht den Klang „dichter bei kontrollierter Breite“. Mit **Mid Solo /
Side Solo** prüfen: Side Solo mit ER an / COMP aus zeigt den rohen ER-Raum;
COMP an zeigt, was der Side-Kompressor daraus macht. **COMP** und **ER**
einzeln togglen ist der schnellste A/B-Test.

### 4.3 Bewährte Kombinationen

| Ziel | ER | Kompressor (Modus) |
|---|---|---|
| **Mono-Quelle weit & offen** | Studio A/B, Mix 20–50 %, Pre-Delay 15–25 ms, Low Cut 80–120 Hz | **M/S:** Mid: Thr −20, Ratio 4, Attack 10 ms, Release 250 ms, Makeup +4,5 dB · Side: Thr −24, Ratio 4, Attack 10 ms, Release 250 ms, Makeup +6 dB |
| **Großer Raum auf Stereosynth** | Studio C, Mix ~8,5 %, Pre-Delay 15 ms, Low Cut 53 Hz | **M/S:** Mid: Thr −23, Ratio 5,5, Attack 23 ms, Release 164 ms, Makeup +5 dB · Side: Thr −18, Ratio 2,8, Attack 1 ms, Release ~250 ms, Makeup hoch (+8–11 dB) |
| **Sanfter Glue** | Studio B, Mix 8–12 %, Pre-Delay 15–20 ms, Low Cut 80–120 Hz | **Stereo:** Ratio 2–3, Attack 20–40 ms, Release 150–400 ms, Makeup +1–2 dB. **M/S:** zusätzlich Side Ratio 1,5–2,5, Thr 4–6 dB höher, Makeup klein |
| **Fokussiert / schmal** | kurze IR (Small Tiled/Wooden/Studio C), Mix 8–15 % | **M/S:** Side: Ratio hoch, Thr runter, Makeup 0 oder negativ; Mid normal |
| **Pumpender Raum als Effekt** | Studio A, Mix 30–50 %, längerer Pre-Delay | **M/S:** Mid-Release 600–1000 ms (drückt den Tail), Side-Release mittel–lang |

### 4.4 Was man vermeiden sollte

- **Hoher ER-Mix + sehr niedriger Side-Threshold + hohes Side-Makeup**
  gleichzeitig: Der Side-Kompressor pumpt den Raum zusammen, das Makeup hebt
  danach auch Phasey-/Hohl-Anteile an.
- **Langes Release bei langem IR-Tail:** Der Raum wird nach jedem Anschlag
  hörbar „weggesaugt“.
- **Ohne Side Solo einstellen (M/S):** Mid-Änderungen verändern den
  Gesamtpegel und damit auch den Eindruck der Breite. Erst Side Solo prüfen,
  dann Mid+Side; mit **Mono** die Monokompatibilität gegenprüfen.
- **M/S für transparenten Glue missbrauchen:** Für stabilen Glue/Druck den
  **Stereo-Modus** verwenden; M/S ist die kreative Width-/Charaktervariante.
- **ER-Mix als Lautstärkeregler missbrauchen:** Der Equal-Power-Crossfade hält
  die Energie konstant, aber der Kompressor sieht trotzdem mehr Pegel —
  Thresholds danach neu setzen.
