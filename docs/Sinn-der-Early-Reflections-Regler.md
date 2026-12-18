# Sinn der Early-Reflections-Regler — Pre-Delay und Low Cut

Dieses Dokument fasst zwei Aspekte der **Early-Reflections-Stufe (ER)** in
KLANG zusammen: was das **Pre-Delay** klanglich bringt und wann der
**Low Cut / Hochpass** sinnvoll ist. Es ergänzt
[M-S-Kompressor-Sinn.md](M-S-Kompressor-Sinn.md) und den Abschnitt
„Early Reflections IR“ im [KLANG-Manual](KLANG-Manual.md).

Die ER sitzt in der festen Kette:

**Amp → Early Reflections → Kompressor (Stereo / M/S) → Tape → Master**

---

## 1. Pre-Delay — was es im Klang bringt

Das **IR Pre-Delay** ist eine reine Verzögerung des **Wet-Pfads**: Die
Faltung mit der IR läuft wie gewohnt, danach wird das gesamte
Reflexionssignal um `0 … 50 ms` (Default `15 ms`) nach hinten geschoben, bevor
es mit dem trockenen Signal per Equal-Power-Crossfade gemischt wird. Das
trockene Direktsignal bleibt unangetastet. Am Klang ändert das also **nicht**
die IR-Färbung, den Pegel oder den Stereoanteil der Reflexionen – nur den
**zeitlichen Abstand zwischen Direktklang und Raum**.

### Hörbare Wirkung

**1. Klarheit und Durchsetzungskraft des Direktsignals**
Der Transient und der Körper des Direktsounds kommen zuerst allein an, die
Reflexionen folgen später. Dadurch verschmieren sie den Anschlag nicht.
Besonders bei perkussiven Sounds, Plucks und Stabs bleibt der Punch vorn
klar hörbar, während der Raum dahinter aufblüht.

- **Sehr kurzes Pre-Delay (0–5 ms):** Reflexionen fallen fast mit dem
  Direktklang zusammen → wirkt wie eine Verbreiterung/Verdopplung des
  Signals, kann phasig, hohl oder „chorusartig“ klingen und den Transient
  verwaschen.
- **Mittleres Pre-Delay (ca. 10–25 ms):** der typische „trocken vorn, Raum
  dahinter“-Effekt – transparente Tiefe bei klarem Anschlag.
- **Langes Pre-Delay (35–50 ms):** die Reflexionen lösen sich hörbar vom
  Direktsignal; der Klang wirkt weiter entfernt und der Raum größer/
  expansiver. Zu lang bei hohem Mix und rhythmischem Material kann wie ein
  kurzes Echo/Slap wirken oder die Reflexion auf die nächste Note fallen.

**2. Wahrgenommene Entfernung und Raumgröße**
Der Manual beschreibt es genau so: Pre-Delay „separates the direct sound from
the reflections and changes the perceived room size“. Als Hausnummer: 15 ms
Abstand entsprechen rund 5 m zusätzlichem Schallweg, 50 ms rund 17 m. Das ist
keine echte Raumdimension, sondern die Wahrnehmung „Quelle steht weiter
hinten / Raum ist größer“. Deshalb gilt: **großer offener Raum (Studio A)
eher 20–35 ms, intime/enge Räume (Studio C, Small Wooden, Small Tiled) eher
10–25 ms**; für Glue/Substanz (Studio B) 15–20 ms.

**3. Wie es mit dem Kompressor (Stereo / M/S) zusammenwirkt**
Die folgenden Side-/Makeup-Details gelten für den M/S-Modus; im
Stereo-Modus regelt ein gemeinsamer L/R-Gain beide Kanäle.

Das Pre-Delay legt fest, *wann* die Reflexionen beim Kompressor-Detektor
ankommen:

- Der Direktanschlag trifft zuerst ein und löst die Gain-Reduktion aus.
- Die Reflexionen folgen um das Pre-Delay später.
- Ist das **Release kürzer als das Pre-Delay**, hat sich der Kompressor
  erholt, bevor der Raum kommt → der ER-Raum blüht natürlich auf.
- Ist das **Release länger**, wird der Raum nach dem Anschlag mit
  heruntergedrückt → Pumpen/Saugen.
- Da das Pre-Delay den Side-Anteil zeitlich nach hinten schiebt, kann ein
  schneller Side-Attack die Spitzen des Direktsignals bearbeiten, während die
  verzögerten Side-Reflexionen danach noch sauber durch das Side-Makeup
  angehoben werden.

**4. Zeitliche Nebenwirkung**
Das Pre-Delay verlängert die gesamte ER-Ausgabe um den eingestellten Wert
(IR-Fenster 565 ms + Pre-Delay, also bis zu ca. 615 ms Tail). Der
Equal-Power-Crossfade hält den Pegel dabei konstant; das Pre-Delay ändert
also nicht die Lautstärke, nur die zeitliche Staffelung.

> **Kurzformel für die Praxis:** Kleines Pre-Delay = kompakt, dicht, mehr
> Verschmelzung mit dem Direktsignal; mittleres Pre-Delay = klarer Anschlag
> mit hörbarem Raum; großes Pre-Delay = weiter, größer, räumlicher – aber
> Gefahr von Echo und Kollision mit dem Rhythmus.

---

## 2. Low Cut / Hochpass — wann er sinnvoll ist

Der **IR Low Cut** in KLANG ist ein **2-Pol-Hochpass (12 dB/Okt, Butterworth,
Q ≈ 0,71)** auf dem **Wet-Pfad**, direkt nach dem Pre-Delay und vor dem
Equal-Power-Mix. Er sitzt also **nur auf den Reflexionen** – das trockene
Direktsignal bleibt unberührt. Einstellbereich `20 … 1000 Hz`, Default
`53 Hz`.

### Warum man ihn überhaupt braucht

- **Tiefe Frequenzen in Reflexionen klingen schnell mulmig und dröhnend.**
  Raum-IRs haben im Bass oft lange Nachschwingungen/Moden. Ungeschnitten kann
  das den Bass verwaschen, die Tonhöhe verschmieren und den gesamten Mix
  „aufquellen“ lassen.
- **Der Bass bleibt trocken, stabil und zentriert.** Bässe sind rundum
  abgestrahlt und sollen im Mix meist mittig und definiert sitzen. Wenn nur
  der Wet-Pfad beschnitten wird, bleiben die tiefen Anteile trocken und
  punktförmig, während die Reflexionen nur Mitten/Höhen und damit „Luft“ und
  Räumlichkeit beisteuern.
- **Der Side-Kompressor wird nicht von Sub-Energie ausgelöst.** Der
  Kompressor hat zwar einen festen 20-Hz-Hochpass im Detektor, aber
  tieffrequente Reflexionen (z. B. 80–150 Hz) würden dennoch Side-Energie
  erzeugen, die den Side-Detektor unnötig in Gain-Reduktion treiben würde.
  Ein Low Cut hält den Side-Anteil der ER auf dem Bereich, den man wirklich
  formen will.
- **Mehr Headroom, gleichmäßigeres Tape.** Weniger Bass im Wet-Pfad heißt
  weniger Summenpegel und weniger Tiefton-Sättigung im nachfolgenden Tape.

### Wann der Low Cut sinnvoll ist

Im Grunde **immer dann, wenn die ER nicht den Bass mitverräumen soll** – also
bei fast allen perkussiven, basslastigen und dichten Sounds. Die Faustregel:
**Je tiefer und trockener der Bass bleiben soll, desto höher der Low Cut; je
mehr der Raum als Ganzes wirken soll, desto tiefer.**

Typische Bereiche:

| Anwendung | Low Cut |
|---|---|
| **Default / Standard** | `53 Hz` – nimmt nur Rumpeln/Subsonik heraus, lässt den Raum ansonsten voll |
| **Glue auf Bass/Pads (Studio B)** | `80–120 Hz` – Bass bleibt trocken, Raum nur in Mitten/Höhen |
| **Pads/Leads (Studio A)** | `100–200 Hz` – offener Raum ohne Bass-Matsch |
| **Snare/Claps/Stabs (Small Tiled)** | `120–250 Hz` – Reflexionen bleiben knackig, kein Dröhnen |
| **Vintage/Plucks (Small Wooden)** | `120–300 Hz` |
| **Tighte/dunkle Räume (Studio C)** | `80–200 Hz` |
| **Bassfreundlicher Raum (Sub bleibt drin)** | `30–60 Hz`, Mix unter 15 % – nur bei Bedarf, wenn der Bass im Raum „stehen“ soll |
| **Lo-fi/dünner Wash** | `250–600 Hz` – bewusst nur Hochmitten/Höhen reflektieren, klingt dünn/telefonig |

### Wann man eher weniger / tiefer schneiden sollte

- **Sub- oder Dub-Bässe, Ambient-Drifts, langsame Flächen**, bei denen der
  Raum bewusst auch unten herum tragen soll: Low Cut bei `30–60 Hz` lassen und
  stattdessen den Mix klein halten (`< 15 %`), damit der Bass trotzdem
  kontrolliert bleibt.
- **Wenn der Sound nach dem ER-Einsatz dünn oder hohl wirkt:** Der Low Cut
  kann zu hoch sein – besonders bei hohem Mix. Dann Cut senken oder Mix
  reduzieren, statt den Kompressor mit Makeup gegenarbeiten zu lassen.
- **Bei rein mittigen/höhenbetonten Quellen** (Hi-Hats, helle Plucks) ist der
  Low Cut ohnehin fast wirkungslos – dort schadet ein tiefer Wert nicht,
  bringt aber auch wenig.

### Zusammen mit Kompressor und Mix

- **Mix hoch + Low Cut hoch** ist eine typische Kombination für „viel Raum,
  aber kein Bass-Matsch“ – z. B. Studio A mit Mix 20–30 %, Pre-Delay
  20–35 ms, Low Cut 150 Hz.
- **Mix niedrig + Low Cut moderat** (Default 53–120 Hz) ist der Allround-Glue.
- Prüfen mit **ER aus/an** und ggf. **Side Solo**: Wandert beim Einschalten
  der Bass oder wird er nur räumlich? Wenn der Bass wandert oder wummert → Low
  Cut höher. Wenn der Raum insgesamt zu dünn wird → Low Cut tiefer.
- Da der Filter nur 12 dB/Okt flieht, ist der Wert eine Eckfrequenz, keine
  harte Wand – Restenergie knapp darunter bleibt hörbar. Deshalb lieber in
  kleinen Schritten (z. B. 53 → 80 → 120 → 200 Hz) und immer mit demselben
  Mix/Pre-Delay vergleichen.
