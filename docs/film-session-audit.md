# Film-Session Audit (26.12.2026)

Gegenprüfung aller Anfragen dieser Session gegen den Code-Stand. Status-Legende:
✅ umgesetzt (und deployt) · 🔁 Schleife (mehrfach nachgebessert) · ⏳ umgesetzt, Nutzer-Rückmeldung offen · ❌ noch nicht umgesetzt

## 1. Grundlagen Film-Theme & Leinwand

| Anfrage | Status |
|---|---|
| Film als Test-VST3 (`KLANG-Film`), Prototyp als Vorlage, Sections nacheinander | ✅ |
| Native Prototyp-Leinwand (1388 px) statt Skalierung | 🔁 1388×792 → 748 → 724 → dynamisch → jetzt **feste Proportion 1388:748** |
| Schwarze Balken links/rechts beim Öffnen | ✅ Ursache war der Constrainer (1220:696 formte 1388×748 auf 1311×748@x38 um); Gecko-Fix: Verhältnis film-aware (1388:748, gedockt 1778:748), Stale-Größen (724/792) werden korrigiert |
| Unterer Leerbereich unter Scope | ✅ über Constrainer-/Proportions-Fix (Rand überall 24 px bei exakter Größe) |
| Proportion beim Fensterskalieren erhalten (keine Dehnung) | ✅ feste Proportion, dynamische Höhe auf Nutzerwunsch entfernt |

## 2. Titelleiste / Header

| Anfrage | Status |
|---|---|
| SAVE/SAVE AS wie FX-Buttons | ✅ gefüllt + SemiBold; Füllung nur bei Hover/Press |
| FX-Stages aktiv = weiße Fläche | ✅ 20 % Weiß-Fill (pressed 26 %) + SemiBold |
| Preset-Titel: fester Platz, Kürzung, Tooltip | ✅ 24 Zeichen Budget (analog Dropdown-Textlängen), „...“, Vollname im Hover-Tooltip (Titel fett/weiß/Großbuchstaben über Beschreibung) |
| Undo/Redo-Titelleiste | ✅ Block links bündig am Spaltenrand von Spalte 2 (`columnX(1)`); Captions `UNDO`/`REDO` bei Hover mittig darunter, Breite aus Textbreite + Reserve (nicht mehr auf 28 px abgeschnitten) |
| ER-Mix- + Volume-Wert mittig darunter beim Regeln | ✅ (ER: Wert unterhalb der Zeile; Master: zentriert unter der Spur; im Film immer beim Regeln) |
| Levelmeter-Übersteuerungsanzeige | ✅ Schwelle aufs Ceiling-Niveau (0,98) korrigiert |
| History-Dreiecke (Master-FX-Overlay) gefüllt statt `< >` | ✅ (L&F-Dreiecke für filmArrow-Buttons, ohne Rahmen) |

## 3. OSC-Sektion & Modell-Dropdown

| Anfrage | Status |
|---|---|
| Beschreibungen dunkler, Gruppenüberschriften größer + Luft | ✅ |
| Alle Titel SemiBold, Auswahl nur per weißem Balken | ✅ |
| Hover-Hysterese Familie ↔ Modell (kein Umschlagen in den OSC-Button) | ✅ Sticky-Hover + HitTest-Suppression |
| AUX-Zeile nur bei Modellen mit AUX; Titel = Beschreibung statt „AUX OSC“ | ✅ |
| AUX-Texte kürzen, „Adds the“ überall weg | ✅ alle 29 als Nominalphrasen, gemessen ≤228 px |
| Plaits-Timbre mittig beim Familienwechsel (alle Themes) | ✅ |
| OSC-Suffix erst entfernt, dann wiederhergestellt | ✅ aktuell „BRAIDS OSC/PLAITS OSC“ |
| 12 lange Modellnamen gekürzt (Sideband Bank → „Sideband“) | ✅ |
| Modell-Titel sitzt zu tief (CSAW) | ✅ (SectionTop aus echtem Frame) |

## 4. Filter-Sektion & Dropdowns darunter

| Anfrage | Status |
|---|---|
| Titelabstände nach Prototyp-Regel, für alle Segmente | ✅ Header-Rect y16–36, Grafik ab y50, übrige y44 |
| Gradient-Füllung unter Filter- und ADSR-Kurve | ✅ (curveFillTop 18 % → transparent; ADSR ×0,7) |
| Knopf-Bogenende radial statt horizontal | ✅ Ringsektoren |
| Kompensation linksbündig + Unterstrich korrekt | ✅ (Inset 0, Unterstrich ink-genau, 2 px) |
| Filter-Dropdown wie Preset-Dropdown (24 Zeichen, Fonts, Kürzung) | ✅ (uiScale-Override, Min-Breite 228, geschlossener Titel gekürzt) |
| Kleine Dropdowns (Kompensation/Env-Mode) nur halb so breit | ✅ (gemessene Breite; Subtype-Box textbreit) |
| Prev/Next-Pfeile an kleinen Dropdowns, richtige Position | ✅ Einheitliche Film-Regel für **alle** Titel- und Wert-Dropdowns: zwei flankierende Dreiecke (7 × 9,2 px, `film::arrow::drawFlanking`) 8 px links/rechts am aktuellen Text, Trefferzonen 16 px je Seite (`hitDirection`): links zurück, rechts vor; Klick auf Text: ≤ 2 Einträge togglen, ≥ 3 öffnen Liste. Keine Pfeilzellen hinter dem breitesten Eintrag, kein Median-Anker mehr. Wert-Dropdowns: Text/Caption auf Content-Kante, Komponente um `film::listLayout::valueArrowRoom` (12 px) nach links erweitert (`filmLeftBleed`), Text/Unterstrich/Pfeile aus demselben Glyphen-Layout (`film::dropdown::layoutValueText`); Unterstrich 2 px α 0,48 exakt in Textbreite bei `centreY + 8`. Gilt für Filtertyp, Filter-/Aux-/Amp-Envelope-Titel, Kompensation, Env Mode, LFO Shape, Mod-Matrix Quelle/Ziel, OSC-Familie und OSC-Modell. Visuell per `KLANGRender --snapshot-film-hover` geprüft. |
| ADSR-Buchstaben im Graphen entfernen | ✅ |
| ADSR-Hover-Linie | ✅ durchgehend massiv, startet maximal breit und pulsiert (2,8–4,4 px, 1,1 s) |

## 5. Preset-Dropdown (offen) & Tooltip

| Anfrage | Status |
|---|---|
| Breite: +50 % → max ~20 → 24 Zeichen | ✅ aktuell 24-Zeichen-Deckel (jeweils letzte Nutzerworgabe) |
| Fonts eine Stufe größer (wie Modell-Liste) | ✅ 18/17 px, 54-px-Zeilen |
| Ordner schließt bei Hover auf Root-Einträge | ✅ |
| Ordner mit aktuellem Preset: weißer Balken links | ✅ (alle Film-Dropdowns) |
| Grau nur für Hover; **aktueller Pfad (Ordnerkette + ausgewählter Eintrag) dauerhaft in der Highlight Color (16 % Alpha), Hover 14 % Weiß zusätzlich; Balken + SemiBold bleiben**; Ordner nicht dauerhaft grau | ✅ (BrowserPopup + FilmModelListOverlay) |
| Tooltip-Titel fett/weiß/Großbuchstaben + Abstand zur Description | ✅ |
| Tooltip fehlt bei „Plaits FM Controls Reso“ im offenen Menü | ⚠️ Preset hat **keine Beschreibung** im XML; im offenen Menü steht der volle Name in der Zeile (23 ≤ 24 Zeichen), daher bewusst kein Tooltip. Header-Tooltip (Titel gekürzt) ist eingebaut – ⏳ Rückmeldung offen |

## 6. VOICES / Mod-Matrix

| Anfrage | Status |
|---|---|
| VOICES gleich hoch wie OSC (448) | ✅ |
| Pan Spread: Knopf bleibt, Label wandert nach unten | ✅ |
| Pan-Spread-Wert beim Regeln sichtbar, Caption komplett ausblenden | ✅ (Wert in Knopfmitte während des Drags) |
| Detune mit Mittelwert | 🔁 erst auf Nutzerwunsch eingebaut, dann auf Korrektur hin wieder entfernt – aktuell **kein** Mittelwert |

## 7. Overlays

| Anfrage | Status |
|---|---|
| Settings-Overlay hellgrau wie Scope | ✅ umgesetzt (SidePanel-Floor) – ⏳ von Nutzer noch nicht bestätigt (Snapshot-Modus öffnet es nicht) |
| Master-FX-Overlay exakt wie Prototyp | ✅ (1084×682, Hero-Zeile, graue Karten, Positionen, IR:-Label, Chain-Schalter in ER-Höhe, History-Dreiecke) |
| Button-Höhen überall gleich (Prototyp-Regel) | ✅ zentrales Token `film::layout::buttonHeight = 26`: Sektionen 26, Glide/Always + Sequencer-Sync 26, Master-FX-Chips (Auto Gain/Sync/IPS/Close) 26, GUI-Options-Overlay alle Buttons/Segmente 26 (`round(26 / scale)` virt., 24 virt. bei 1388 × 748), Tutorial Close/Dock 26, Preset-Dialog 26. Ausnahmen: Titelleiste + Master-FX-Kopfband-Stages 28, SCOPE-Segment 22. |

## 8. Eingangsanimation 🔁 größte Schleife

| Schritt | Ergebnis |
|---|---|
| Ursprünglich kein Fade sichtbar | DeepSeek-Analyse: Uhr lief während GL-Warm-up ab |
| Frame-getrieben + Hand-over erst nach Präsentation | Fade sichtbar, Schwarzpause blieb |
| 500 ms + CPU-Vorlauf | Fade sichtbar, Flackern im Ablauf |
| Guard gegen Doppelstart, Start erst bei Paint/Show, Vorlauf-Cap | im Video danach: Flash→Dip→Fade (Video war Vor-Guard-Stand) |
| DeepSeek-Folgeanalyse: Pass-through-Bug (leeres FBO → schwarzes Grain-Fenster) + Baseline-Klemmung beim Hand-over | ✅ gefixt (Bild durchreichen statt leer returnen; Fortschritt über Handover-Offset stetig fortsetzen) – im deployed Build enthalten |
| Optimierung 26.12.2026: Fade nach GL-Hand-over zeitbasiert (dt ≤ 50 ms) statt Frame-Count; Warm-up-Pre-Run auf 85 % gedeckelt; 2-s-Fallback auch bei „Kontext ready, aber kein präsentierter Frame“; CPU-Fallback ohne Rücksprung; Timer-Kadenz berücksichtigt Halo-Fade | ✅ umgesetzt (refreshunabhängig: 144 Hz/30 Hz verändern die 500 ms nicht mehr; kein 60-Hz-Spin bei fehlendem GL-Frame) |
| Verbleibend | reine GL-Warm-up-Zeit (~0,3–0,5 s bis zum ersten Frame) ist hostbedingt; Fade startet jetzt am ersten präsentierten Frame bzw. läuft im CPU-Pre-Run sichtbar. **Status 26.12.2026 (Abend): vom Nutzer als aktuell stabil gemeldet.** |

## ❌ Noch nicht umgesetzt

1. **Spalte 2 innere Verteilung** (FILTER MODS: Regler oben, unten Leerraum in hohen Panels; analog LFO/Mod-Matrix-Inhalte) – nächster Abschnitt der Sektions-Überarbeitung.
2. **Animations-Restflackern**: Fix ist gebaut; Stand 26.12.2026 vom Nutzer als stabil gemeldet (weiter beobachten).
3. **LFO-Titel / LFO-Wave**: `lfoTitleSwitch` ist noch nicht im Film-Titel-Dropdown-Modus (zeigt weiter LFO1—LFO2—LFO3 als Tabs); die Wave ist noch kein hervorgehobener Titelwert. (Nicht Teil dieser Runde, für eine spätere Sektion vorgemerkt.)

## Nachtrag 26.12.2026 (Abend)

- **Dropdown-Hover-Pfeile / Unterstrich / Öffnung** in Filter-, ADSR- und Mod-Matrix-Sektion sowie OSZ/Titelschaltern auf eine gemeinsame Token-/Helper-Regel umgestellt: `film::arrow::drawFlanking` / `hitDirection` (Dreiecke links/rechts am aktuellen Text, 8 px Abstand, 16-px-Trefferzonen je Seite; links zurück, rechts vor), `film::dropdown::layoutValueText` (Text, Unterstrich und Pfeile aus demselben gefitteten Glyphen-Layout; 2 px Unterstrich α `film::alpha::underline` = 0,48 bei `centreY + 8`), `film::listLayout::valueArrowRoom` = 12 px. Film-ComboBoxen blenden das JUCE-Label komplett aus (`positionComboBoxText`), Wert-Captions setzen Border 0; die alte 5-px-Label-Border-Verschiebung (Unterstrich links zu lang, rechts zu kurz) ist damit weg. Wert-Dropdown-Komponenten werden per `filmLeftBleed` / `filmTextLeftInset` nach links erweitert, Mod-Matrix-Spaltenabstände entsprechend. Öffnungspositionen nutzen die Textkante (`filmTextLeftX`).
- **Button-/Toggle-Höhen** über Sektionen, Titelleiste, Master-FX-Chain, Settings-/GUI-Options-Overlay, Tutorial und Preset-Dialog vereinheitlicht (26 px Standard; 28 px Titelleiste/Kopfband-Stages; 22 px SCOPE-Segment).
- **Token-Prinzip (Designlogik):** Farb-Washes laufen über
  `film::alpha::*` (hairline 20 %, displayBorder 30 %, disabled 32 %, border
  42 %, mutedText 60 %, listDesc 62 %, labelText 82 %, hover 8 %, stageHover
  10 %, curveGlowWash 10 %, rowHover/meterWell 14 %, pressed/divider 16 %,
  activeFill 20 %, stagePressed 26 %, stageArrow 78 %);
  Rahmen über `film::frame` (1,0 / 0,5); Control-Höhen über
  `film::layout::controlHeight` (28) und `buttonHeight` (26); Text-Inserts und
  Listenmaße über `film::listLayout` (`titleTextInset` 16, `presetTextInset` 18,
  Row-Indent 10, Nested-Indent 14, Marker 3 px, Scrollbar 3 px,
  Hover-Row 48 px, `valueArrowRoom` 12 px, `panelContentWidth` 228 px);
  Pfeil-Geometrie/Clipping
  zentral in `film::arrow` (`textGap` 8, `hitReach` 16, `drawFlanking`,
  `hitDirection`), Text-/Unterstrichlayout in `film::dropdown`; Modell-
  Titel-Präfix in `film::modelField` (`Model: `). Schriftgrößen über
  `film::typography` (inkl. `listTitleScale` 18, `listDescriptionScale` 17,
  `presetListTitleScale` 16, `presetListDescriptionScale` 15). Werte nicht
  mehr im Control hartkodieren, sondern über diese Token/Helper beziehen.
  Offene bewusste Abweichungen: Stage-Toggles im roten Master-FX-Kopfband
  bleiben 28 px; SCOPE-Segment 22 px.
- **Neuer Dev-Snapshot:** `KLANGRender --snapshot-film-hover out.png` rendert das Film-Theme mit erzwungenem Hover aller Dropdowns/Titelschalter zur headless Sichtprüfung der Pfeilgeometrie.
- **Dropdown-Pfad-Highlight:** Der Pfad bis zum aktuell ausgewählten Listeneintrag (offene Ordnerzeilen + ausgewählter Eintrag) ist dauerhaft in der Highlight Color hinterlegt (`roles::rowHover()`, 16 % Alpha, wie im Alt-Theme); Hover 14 % Weiß kommt zusätzlich auf jeder Zeile (auch Pfadzeilen); weißer Markerbalken + SemiBold bleiben. In `BrowserPopup.h` und `FilmModelListOverlay` umgesetzt und in `docs/film-design-system.md` §9 als Designregel festgehalten.
- **Dropdown-Öffnungsposition:** Alle Dropdown-Fenster öffnen horizontal bündig mit dem linken Textrand (erste Glyph-Kante) des Feldes, aus dem sie stammen – `BrowserPopup` über `anchorTextLeftX` / `filmTextLeftX` (Titel-Dropdown +16, Preset +18, Wert-Dropdowns `filmTextLeftInset` inkl. 12-px-`valueArrowRoom`), `FilmModelListOverlay` mit demselben Textmaß wie der geschlossene Titel. Nur Canvas-Klemmung schiebt bei Platzmangel nach links. Designregel in `docs/film-design-system.md` §9.
- **Modell-Titel-Präfix:** Bei Braids steht im geschlossenen Film-Modellfeld `MODEL: <CODE>` (z. B. `MODEL: SUB-`); die offene Modellliste zeigt nur den nackten Titel. Plaits (lange beschreibende Namen) bleibt ohne Präfix. Property `filmModelPrefix`, Logik in `updateModelText` / `film::modelField::title`; Hover-Hitbox und Listen-Anker nutzen denselben Präfix-Text.
- **Dropdown-Unterstrich:** Wert-Dropdown-Unterstrich war um die 5-px-JUCE-Label-Border nach links versetzt und rechts zu kurz. Film-ComboBoxen malen Text/Unterstrich/Pfeile jetzt selbst aus einem gemeinsamen Glyphen-Layout; Captions setzen Border 0. Unterstrich 2 px exakt in Textbreite bei `centreY + 8`.
- **Titelschalter & Wert-Dropdowns:** Filter-, Filter-Envelope-, Amp-Envelope-Titel (SectionTitleSwitch) auf flankierende Pfeile umgestellt (`setFilmArrowsAfterWidest` entfernt); nach oben/unten durchgehend gleiches Prinzip wie OSC-Familie/Modell. `<`/`>`-Pfeile und Klickzonen in `film::arrow` zentralisiert.
- **Rahmenstärke global auf 1,0 px:** `film::frame::thickness` von 1,6 auf 1,0 px und `inset` von 0,8 auf 0,5 px reduziert (gilt für alle gerahmten Buttons, Chips, Segmente inkl. SCOPE `PRE|POST|LFO` und Overlay-Buttons; Titel-Unterstriche bleiben 1,6 px). Dokumentation in `docs/film-design-system.md` §1/§8/§12/§15 nachgezogen.
- **Master-FX-Overlay:** Undo/Redo 26×26 mit Hover-Label `UNDO`/`REDO` wie Titelleiste; ER/COMP/TAPE-Stages aktiv weiß (20 %/pressed 26 %, SemiBold); IR-Label + Dropdown 14 px SemiBold uppercase, vertikal auf Knob-Reihenmitte zentriert; IR-Text 14 px eingerückt (Platz für linken Pfeil, kein Überlappen des `IR:`-Labels), Klick auf Text öffnet die 5-Einträge-IR-Liste, Pfeile schalten vor/zurück. Button-/Toggle-Höhen geprüft: Overlay-Chips 26 px, Kopfband-Stages 28 px.
- **LFO-Sektion:** Prototyp-Layout umgesetzt: Titel-Dropdown `LFO 1/2/3` (nur aktiver Titel, Pfeile, Klick zykliert), Shape als Titelwert rechts (Label `SHAPE` entfällt), Kurvenleiste flach, MONO/SYNC/FREE 26 px mit 8 px Abstand, vier 42-px-Knobs (RATE/DELAY/IN/OUT), andere Themes unverändert.
- **Mod Matrix:** Prototyp-Layout umgesetzt: 4×16-Balkenschalter (aktiv weiß, inaktiv Kontur), Source/Dest mit flankierenden Pfeilen links/rechts und Großbuchstaben (Box + Liste), Amount horizontaler Slider (Wert nur beim Regeln mittig darunter), Add-Zeile als Hairline mit `+` (Hover hellt die ganze Zeile auf), Seitenwechsel über Titel-Dropdown `MOD MATRIX 1/2` bei >1 Seite; V05 unverändert.
- **LATCH Record-Punkt:** Im Film aktiver LATCH-Button mit weißem gefülltem Record-Punkt vor dem Text.
- **Slider-Wertanzeige beim Regeln:** Alle horizontalen Slider: bevorzugt Wert rechts neben dem Label (z. B. `AUX OSCILLATOR 0.66`), sonst Label ausblenden und Wert mittig über dem Slider, sonst mittig unter dem Slider (Mod-Matrix-Amount).
- **Pfeiltasten im Hover (global):** Dropdowns, Toggles/Segmentgruppen und Slider/Drehregler reagieren auf Pfeiltasten, solange der Zeiger über ihnen steht (zusätzlich zum bestehenden Fokusmodus nach Listeneintrag). `MacroSixEditor` verfolgt das Ziel per globalem Mouse-Listener und leiht dem `content` nur dann den Fokus, wenn das Editor-Peer bereits fokussiert ist; vorheriger Fokus wird beim Verlassen wiederhergestellt. Offene Browser/Listen, Modals und Textfelder blockieren das Routing. Slider/Knobs nutzen den Fine-Step (`MacroSixSlider::arrowStep`, 0,1 % Proportion, Skew/Snap beachtet). Verifiziert per Build/`--unit-tests` (1404 pass) und `--audit-interaction` (OK).
- **Dropdown-Breiten allgemein:** Jede Liste/Spalte ist mindestens halb so breit wie eine Sektion (130 px), darüber entscheidet der längste Eintrag der jeweiligen Liste (bis 24 Zeichen). Root- und Unterordner-Spalte werden getrennt gemessen. Film-Listen nutzen immer die Editor-Skalierung; die LFO-Shape-Liste hat damit dieselbe Schriftgröße wie die anderen Dropdowns.
- **Retrig-Zellen:** Beide RETRIG-Zellen (`VOICE PHASE`, `STEAL MODE`) haben 16 px Textluft links/rechts (Textbreite + 16) bei gleicher Breite und gleichem rechten Rand.
- **Glide-Segment:** `OFF | PORTAMENTO | ALWAYS`, links direkt nach dem gemessenen `GLIDE`-Label mit 11 px Abstand, rechts bis Content-Rand; OFF und ALWAYS mit 16 px Innenluft, PORTAMENTO nimmt die Restzelle.
- **Glide-Modi (Fix):** Legato zählt nur noch Stimmen mit gehaltenem Gate (`env.isGateHeld()`), keine Release-Tails mehr. `PORTAMENTO` gleitet daher nur bei Overlap, `ALWAYS` auch nach abgesetztem Ton von der zuletzt gespielten Note. Regressionstest: `KLANGRender --check-glide-modes`.
- **Settings-Overlay:** Link-Unterstrich nutzt die tatsächliche Label-Schrift und volle Textbreite; Link sitzt 2 px unter der Versionsnummer, vor `THANKS …` sind 16 px Abstand (Panelhöhe entsprechend +8 px).
- **Scope-Intro (Version, vorerst deaktiviert):** `scopeVersionIntroEnabled =
  false` in `ScopeComponent.h`; das Scope startet sofort mit dem normalen
  ruhigen Leerzustand/Trace, ohne Versions-Einblendung. Die zuletzt gebaute
  Variante (hohle Versionskontur `v1.6.13` klappt vertikal aus der Mittellinie
  auf, Breite konstant, Hold, faltet zurück; einmalig pro VST-Instanz per
  `scopeIntroClaimed`) bleibt hinter dem Schalter erhalten. Der Film-Fade-In
  (500 ms) läuft weiterhin nur einmal pro VST-Instanz (`filmIntroClaimed`),
  nicht bei jedem erneuten Öffnen des Editorfensters.
- **Noise-Reihe (Film OSC):** Rechter halbbreiter Slider heißt `NOISE LP`
  (statt `NOISE FILTER`).
- **Master-Volume (Titelleiste):** Spur beginnt bündig an der linken Kante
  der fünften Spalte (VOICES) und läuft bis vor das Level-Meter.
- **Settings-Link:** Unterstrich nutzt die echte Label-Schrift über die
  volle Linkbreite; der Link rückt näher an die Versionsnummer (2 px),
  vor `THANKS TO THE OPEN SOURCE FROM` liegen 16 px Abstand.
- **Hover-Oszilloskop/ADSR:** Die Hover-Linie der ADSR-Segmente ist im Film
  eine durchgehende, massive Linie, die beim Hover-Eintritt **mit maximaler
  Breite startet** und dann pulsiert (Dicke 2,8–4,4 px, Helligkeit/Glow
  synchron, 1,1 s Periode; Phase wird bei jedem neuen Hover auf Maximum
  zurückgesetzt); andere Themes behalten die gestrichelte rote Linie (1,8 px).
- **Dropdown-Unterordner (alle Dropdowns):** `BrowserPopup` läuft für alle
  Menüs im kaskadierenden Spaltenmodus (`hierarchicalFolders` +
  `hierarchicalColumnsAtPointer`): jeder Unterordner öffnet eine weitere
  Spalte rechts, die vertikal an der Oberkante seiner Ordnerzeile in der
  vorherigen Spalte beginnt (im Menübereich geklemmt; auch beim Öffnen mit
  vorbelegtem Pfad). **Breite pro Spalte:** jede offene Spalte wird einzeln
  nach der Film-Regel gemessen (mindestens halbe Sektion = 130 px, darüber
  längster Eintrag dieser Spalte), statt eine gemeinsame Breite aus dem
  gesamten Baum zu erben; kurze Untermenüs wie HP K35 / LP K35 bleiben so
  130 px breit. Snapshot-Prüfung Presets: `KLANGRender
  --snapshot-film-presets out.png [hoverRow0] [hoverRow1]`.
- **Dropdown-Glow ohne Rahmen:** Offene Film-Listen behalten ihr rahmenloses
  dunkles Sheet, bekommen aber wieder einen dezenten warm-weißen Glow außen
  herum (`film::dropdown::glow` = 0,50, 12 mehrschichtige weiche Außenringe
  direkt in `BrowserPopup::paint` – unabhängig vom Postprocess-Halo und auch
  im CPU-Pfad/Snapshot sichtbar).
- **Untere Wert-Dropdowns (Filter-Subtyp + Env Modes):** Das Label links ist
  Regular (`filmLabelFont`, nicht mehr Medium), der Dropdown-Wert rechts ist
  SemiBold (`filmValueSemiBold`-Property; Messung/Hit-Zonen nutzen dieselbe
  Schrift). 
- **FX:-Button-Hover:** Der Hover-Wash/Hitbereich des `FX:`-Labels füllt die Lücken beidseitig bis an die rechte Kante des Balken-Buttons (links) und die linke Kante des `ER`-Buttons (rechts); Text und Unterstrich bleiben an ihrer Position (Inset-Property `filmFxTitleInset`), alle Button-Positionen unverändert.
- **Grafiklinien bis zum Rand:** Film-Filter-Response und beide Envelope-
  Graphen laufen horizontal ohne Innenabstand bis an die linke/rechte
  Rahmenkante (`bounds.reduced(0.5f)`); die Hüllkurven starten/enden dadurch
  in den unteren linken/rechten Ecken und nutzen die volle Rahmenhöhe.
- **VOICES-Marker bei 12:** Der Standardwert 12 sitzt exakt oben mittig
  (12 Uhr) am Drehregler; die Skalenprojektion ist zweistückweise linear
  (1→Start, 12→Mitte, 24→Ende) über die Slider-Property
  `klangRotaryAnchorValue` in `KlangLookAndFeel::drawRotarySlider`, Parameter
  und Doppelklick-Default bleiben unverändert.
- **Center-Readout neutral:** `VOICES`/`UNISON` blenden bei `1` den Wert aus, `COARSE`/`FINE`/`BEND` bei `0`; Marker bleibt gedimmt. Markierung der Center-Readout-Knobs 0,72–0,92 R (kürzer), Fontverhalten unverändert (3-stellig 12,5 px).
- **Filter/Env-Dropdowns einzeilig:** `COMP` links, Wert rechtsbündig bündig an der Content-/Graphkante auf 28-px-Zeile (Label gemessen, 34 px unter Knobs, 16 px Fußabstand); für die Hover-Pfeile reserviert der Section-Builder rechts denselben 12-px-`valueArrowRoom` wie links, sodass der Text trotzdem exakt an der Kante endet. Ladder-Texte auf `TYPE 1 COMP. (CPU+)` / `TYPE 2 COMP.` / `TYPE 3 COMP.` / `TYPE 1 (CPU+)` / `TYPE 2` / `TYPE 3`, Cascade-LP `DRIVEN COMP.`; Env Mode ohne Kürzung.
- **VOICES / AMP Prototyp-Layout:** VOICES folgt der Prototyp-Anordnung (4 Knobs 42 px ab y+50, PAN/SPREAD-Zweizeilen-Caption; beim Regeln ersetzt der Wert die Caption unter dem Regler statt einer Center-Anzeige, VOICE PHASE / STEAL MODE / PORTAMENTO / HOLD als Label-links + rechtsbündige Segmente 26 px, VOICE PHASE FREE|RETRIG 125 px, STEAL MODE CURRENT|RETRIG 137 px mit proportionalen Zellbreiten und RETRIG-Kürzel (RETRIG-Zellen 16 px Textluft), Glide-Toggle OFF|PORTAMENTO|ALWAYS mit 16 px Innenluft für OFF/ALWAYS, GLIDE TIME als horizontale Slider-Zeile, Hairlines bei y+268/y+389; alte Glide-Buttons im Film versteckt). AMP: 36-px-Kleinregler gestapelt links, 48-px-Volume rechts (80×84 px Zelle), gemäß Prototyp-Koordinaten; V05 unverändert. Sättigungsring der Amp-Volume endet am Maximal-Zeigerwinkel (1,0); Film-Ring 3,2 px stark, 8,5 px außerhalb des Wertbogens.
- **Titelleiste/Master-FX inaktive Pfeile:** Auch deaktivierte Arrow-Buttons (`REDO` ohne Historie) zeigen im Hover die 8-%-Wash-Fläche; Pfeil bleibt gedimmt.
- **OSC-Modelltext:** `preventWidowLine` verhindert Einzelwort-Waisen in Zeile 2 (z. B. Classic VA endet mit „hard sync“).
- **Icon-Modus:** Film-GUI-State stand auf Animations „Off“ (Icons versteckt); auf „Icon“ gesetzt (Registry `animationMode: 2`), Snapshot mit Hover zeigt Spektrum-/Playhead-Icons.
- **Öffnungsbreite unten in Filter/Envelopes:** Die offenen Wert-Dropdown-Listen in der Filter-Sektion (Filter-Subtyp: Compensation/Slope/…) und in den Envelope-Sektionen (Env Mode Filter/Aux/Amp) öffnen jetzt mit derselben Breite wie der Filter-Titeldropdown oben (`film::layout::panelContentWidth` = 228 px, skaliert). `showChoiceMenu` setzt die Mindestbreite parameterabhängig; andere Wert-Dropdowns behalten ihre gemessene Breite.
- **Cursor für Slider/Regler:** Horizontale Slider, Rotary und vertikale Fader zeigen wieder den Standard-Mauspfeil (`NormalCursor`); die eigenen Richtungspfeil-Cursor sind entfernt. Zeigefinger bleibt nur auf klickbaren Hover-Flächen/Buttons/Dropdowns. `UiInteraction.h` enthält keine eigenen Cursor-Bitmaps mehr; Audit-Tokens auf `arrow`/`hand` reduziert. Designregel in `docs/archive/design-system-legacy.md` §9 (Legacy) und `docs/film-design-system.md` §8.
- **Titelleiste:** Undo/Redo-Block links am Spaltenrand von Spalte 2; `UNDO`/`REDO`-Captions bei Hover mittig unter dem Button in gemessener Breite (lesbar statt abgeschnitten). Preset-Budget auf **24 Zeichen** erhöht. ER-Mix-Wert erscheint beim Regeln mittig unter dem Knopf (`erMixValueLabel`, Chakra 15,5 px).
- **ADSR-Grafik-Hover:** hoverbare A/D/R-Segmente werden im Film als durchgehende Linie hervorgehoben, die beim Hover-Eintritt maximal breit startet und dann in Dicke/Helligkeit/Glow pulsiert (2,8–4,4 px, 1,1 s); andere Themes rot gestrichelt 1,8 px. Snapshot-Prüfung: `KLANGRender --snapshot-film-hover out.png [segment] [pulse]`.
- **Titelleiste (Film, aktueller Stand):** Master-FX-Chain wieder mit
  Originalbreite **284 px** (8-px-Abstände), zentriert zwischen SAVE AS und
  Master-Volume. **Undo/Redo** sind als Buttons entfernt und nur noch über
  Tastatur erreichbar: **Ctrl+Z** / **Ctrl+Shift+Z** (`MacroSixEditor::
  keyPressed` → `requestHistoryStep`). Die beiden Buttonplätze links in Spalte 2
  (`columnX(1)` = 294) sind jetzt zwei **gerahmte Preset-Prev/Next-Buttons**
  (28 × 28, 2 px Abstand, Dreieck-Ink statt `UNDO`/`REDO`-Label). Direkt rechts
  daneben beginnt der Preset-Titel (10 px Abstand zur Box). Das Preset-Feld
  zeichnet **keine eigenen Hover-Pfeile** mehr (`filmPresetNoArrows`); die
  Navigation läuft ausschließlich über die beiden Buttons.
- **VOICES / UNISON:** Das Label bleibt immer `UNISON` (kein angehängter
  Wert wie `1x2=2`); den Wert zeigt der Regler selbst.
- **Mod-Matrix (Film):** Der Linkspfeil der Quelle steht jetzt links hinter dem
  On/Off-Balken des Slots (eigener `filmLeftArrowShift` = 16 px, Kombo nach
  links erweitert, Text bleibt auf der Quellspalte; Trefferzone folgt dem
  Pfeil). Tooltips/Hover-Erklärungen in der Mod-Matrix (Quelle, Ziel, Amount,
  Slot-Schalter, Add) sind entfernt.
- **Preset-Kontextmenü (Rechtsklick):** Unter `Rename` öffnet `Move to
  Folder...` eine Ordner-Übersichtsliste (einschließlich Root = `Presets
  (root)`, Tutorial-Ordner ausgenommen); der aktuelle Ordner ist markiert und
  deaktiviert. Zielordner werden bei Bedarf angelegt, Namenskonflikte fragen
  vor dem Überschreiben, die Auswahl wird nach dem Verschieben (auch als
  aktueller Preset-Pfad im State) beibehalten. Das Kontextmenü nutzt 18-px-
  Text (wie die offene Dropdown-Liste, eigene LookAndFeel-Instanz mit
  `setPopupMenuTextHeight`).
- **Titelleiste (Film):** Undo/Redo 24 px weiter links (Abstand zum Untertitel
  statt an der Spaltenkante), Preset-Titel 56 px nach dem Redo-Button (18 px
  weiter rechts); die FX-Gruppe bleibt zentriert zwischen Save As und
  Master-Volume.
- **Ladder-Texte:** `TYPE 1 COMP. (CPU+)` und `TYPE 1 (CPU+)` statt `(CPU)`
  (Choice-Labels in `PluginProcessor.cpp`).
- **Settings-Overlay / Master-FX-Overlay:** Im Film-Theme randlos – die
  dünne 1-px-Kontur um das Panel entfällt, da der Hintergrund bereits
  abgedimmt ist. Im Master-FX-Overlay sind alle Kartenabstände auf **12 px**
  vereinheitlicht (roter Header → ER/COMP, ER ↔ COMP, ER/COMP → TAPE; ER und
  COMP je 426 px breit), Steuerungen und Trennlinien entsprechend mitgeführt.
- **Latch-Button:** Im Film-Theme pulsiert der aktive Latch-Button dezent
  (weißer Aufhell-Wash 5–16 %, 1,4 s Periode, 30 Hz nur solange aktiv), ohne
  Geometrie oder Textstärke zu ändern.
- **Settings-Overlay:** Close-Button in die rechte untere Ecke des Panel-Inhalts (24-virt.-Rand) verschoben.
- **Button-Höhen-Token:** `film::layout::buttonHeight = 26` zentral für Sektions-Toggles, Master-FX-Chips/Close/Undo-Redo und Settings-Buttons (Settings: 24 virt. px ≈ 26 px im Referenzfenster); damit sind Theme, Value Labels, Animations, IPS Speed, Auto Gain und Sync auf derselben Höhe (26 px bei 1388 × 748). Auto Gain/Sync nutzen dasselbe Token wie IPS Speed.
- **Intro-Optimierung:** Fade nach GL-Hand-over zeitbasiert statt Frame-Count (refreshunabhängig, Stall-sicher durch dt-Cap), Warm-up-Pre-Run auf 85 % gedeckelt, 2-s-Fallback auch bei fehlendem präsentiertem GL-Frame, CPU-Fallback setzt am erreichten Fortschritt fort, Timer bleibt bei aktivem Dropdown-Halo auf 60 Hz.

## Update 27.12.2026 – konsolidierter Stand

- **Eingangsanimationen:** Der Film-Fade-In (500 ms) und die Scope-Intro
  (`scopeIntroClaimed`) laufen nur noch einmal pro VST-Instanz, nicht beim
  erneuten Öffnen des Editorfensters. Die Scope-Versionsanimation ist vorerst
  deaktiviert (`scopeVersionIntroEnabled = false`); die letzte Variante
  (hohle Versionskontur klappt vertikal aus der Mittellinie auf und wieder zu)
  bleibt hinter dem Schalter erhalten.
- **Dropdowns (alle Menüs):** Kaskadierende Spalten für Ordnerhierarchien;
  jede neue Spalte öffnet an der Oberkante der Ordnerzeile in der vorherigen
  Spalte. Jede Spalte wird einzeln nach der Film-Breitenregel gemessen
  (mindestens 130 px = halbe Sektion, sonst längster Eintrag), auch kurze
  Untermenüs wie HP K35 / LP K35. Rahmenlose Listen haben einen dezenten
  warm-weißen Glow direkt um die Box. Snapshot: `KLANGRender
  --snapshot-film-presets out.png [hoverRow0] [hoverRow1]`.
- **Wertzeilen unten (Filter-Subtyp, Filter-/Amp-Env):** Label links Regular,
  Dropdown-Wert rechts SemiBold und bündig an der Content-/Graphkante
  (Pfeilraum beidseitig reserviert).
- **Grafiken:** Filter-Response und beide Envelope-Graphen laufen horizontal
  bis an die Rahmenkanten; die Hüllkurven entstehen aus den unteren
  linken/rechten Ecken und nutzen die volle Rahmenhöhe.
- **ADSR-Hover:** durchgehende Linie (keine Striche), startet bei jedem Hover
  maximal breit und pulsiert danach (2,8–4,4 px, Helligkeit/Glow, 1,1 s).
- **VOICES:** `VOICES`-Marker für den Standardwert 12 exakt auf 12 Uhr
  (`klangRotaryAnchorValue`); RETRIG-Zellen 125/137 px mit 16 px Textluft;
  `OFF`/`ALWAYS` 16 px Innenluft, `PORTAMENTO` Restzelle; Glide-Toggle beginnt
  11 px nach dem gemessenen `GLIDE`-Label.
- **Glide-Fix:** Legato zählt nur gehaltene Gates (`env.isGateHeld()`), keine
  Release-Tails; `PORTAMENTO` gleitet nur bei Overlap, `ALWAYS` auch nach
  abgesetztem Ton. Regression: `KLANGRender --check-glide-modes`.
- **Titelleiste:** FX:-Hover/Hitbereich reicht links bis an den Balken-Button
  und rechts bis an die linke Kante des `ER`-Buttons; Text/Unterstrich bleiben
  an ihrer Position.
- **Weitere Details:** Undo/Redo deaktiviert mit Hover-Wash; Master-Volume
  bündig an Spalte 5; `NOISE LP`; Settings-Link 2 px unter Version; Filter-
  Response-Linien bis zum Rand.

## Feinschliff 27.12.2026 (Abend)

- **ADSR-Live-Punkte:** Voice-Slots werden einzeln verfolgt (`EnvelopeDisplay::readSlots`); nach abgeschlossenem Release wandert der Punkt entlang der Release-Tangente weiter aus dem Graphen (Fade, 60 Hz) statt am Endpunkt zu verschwinden.
- **Value Labels = Hidden:** Alle Werte verschwinden wirklich, auch Center-Readouts (VOICES/UNISON/COARSE/FINE/BEND), ADSR-/Envelope-Werte (`forceDragValue`), Mod-Amount, Sequencer- und Header-Werte (ER/Master). Nur Shift+Drag oder Rechtsklick-Drag zeigen Werte.
- **Center-Readout-Marker:** gleicher Außenabstand zum Ring wie normale Film-Knobs (`markerOuter = 0.84R - 1`), Innenende für Center-Knobs 2 px weiter innen (`0.72R - 3`).
- **Center-Readout-Zahlen vertikal:** Im Film-Theme Label-Offset 0 statt −1 (V05 bleibt bei −1): die Ziffernmitte liegt damit (2-stellig 16 px und 3-stellig 12,5 px identisch) bei y=464,5 vs. Kreiszentrum y=465 – innerhalb 0,5 px mittig, unabhängig vom Wert.
- **Logo:** Film-Wortmarke `KLANG` auf **26 px** vergrößert (Wellen skalieren mit), Titelband y=9..40; Untertitel auf y=37 hochgezogen, sodass er näher unter dem größeren Logo sitzt.
- **Titelleiste:** Preset-Prev/Next-Buttons und Preset-Text enger (7 px sichtbarer Abstand; Box rückt dafür um den 18-px-Text-Inset nach links). Master-FX-Chain 284 px (8-px-Abstände); die linke Kante des `ER`-Buttons ist bündig mit Spalte 4 (`columnX(3)` = 834). Die linke Kante des `SAVE`-Buttons liegt bündig mit Spalte 3 (`columnX(2)` = 564); Testweise ist der **Text** `SAVE` so weit nach links geschoben, dass sein „S“ exakt bei x=564 beginnt (Button-Box um das innere Zentrier-Padding nach links versetzt, SAVE AS folgt mit 6 px). Die 217-px-Presetbox endet unverändert 6 px vor Spalte 3; die daraus folgende 217-px-Presetbox hat nach Wegfall der Hover-Pfeile ein Textbudget von 195 px (nur 4 px rechter Rand): **21 Zeichen** passen vollständig (`2 MASTERFX LAB STEREO` = 194,3 px), ab dem 22. Zeichen wird mit `...` gekürzt (`film::listLayout::presetTitleMaxChars = 21`); die Pixel-Kürzung nutzt den Platz bis 19 Zeichen + `...` aus. Der `FX:`-Hoverbereich endet rechts bündig an der rechten Kante von Spalte 3 (`columnX(2) + colWidth` = 824), der Text bleibt unverändert breit.
- **Tooltips bei gekürzten Presets ohne Beschreibung:** `ExplanationTip::paint` zeichnet jetzt auch reine Titel-Tips (`title` gesetzt, `text` leer). Damit erscheinen Vollname-Tooltips für gekürzte Presets ohne XML-Beschreibung sowohl am Header-Titel als auch als Karte in der offenen Liste (z. B. „Plaits FM Controls Reso“).
- **Master-FX-Overlay (Film, Tape):** TAPE-Karte auf Normallänge (x=28..892, 864 × 256) und links/rechts bündig mit ER/COMP/Hero; `TAPE`-Titel bei x=44. Input integriert in der linken Sektion (Input/Saturation/Drive/Bias x=44/132/220/308, je 88 px; Auto Gain darunter bei x=216, IPS Speed ab x=189); Trennlinien bei x=412/644. WOW bei x=428/524 (Sync y=484, Variance/Drift y=536). FLUTTER: Depth bei (660,408), Output rechts daneben bei (772,408), Flutter Rate (und Division) darunter bei (660,484), Sync-Button darunter bei (664,560); rechte Kante mit 16 px Karten-Innenabstand (Zellen enden x=876) bündig zum Master-Rand.
- **ADSR-Auslaufpunkte:** Sobald die Release-Phase den Endpunkt erreicht (auch beim Eintritt in die analoge Residual-Release-Stufe, die Surge mit Phase ~1 hält, `>= 3.99`), wird der Live-Punkt ausgeblendet und als Tail am Endpunkt (4.0) gestartet; dieser wandert mit 3,2/s bis 0,62 Extra-Einheiten weiter, bleibt auf die Graph-Bounds geclippt (kein `setPaintingIsUnclipped`) und wird im unsichtbaren Außenbereich entfernt. Kein Punkt bleibt in der rechten unteren Ecke liegen.
- **Master-FX-Overlay (Film):** Die Undo/Redo-Pfeile samt Captions im roten Kopfband sind entfernt (Undo/Redo nur noch per Ctrl+Z / Ctrl+Shift+Z); V05 behält sie.
- **Sequencer (Film):** mehr Luft unter dem Titel (Fader-Top y+40), vertikale Fader 190 px lang, Lauflichter tiefer, Sync + RANGE/RATE tiefer; Sync-Textmitte auf Höhe der Reglermitte (`seqKnobY + 12`).
- **PAN/SPREAD-Caption:** Beim Wechsel von der zweizeiligen Caption auf den einzeiligen Wert (und zurück) wird zusätzlich der Elternbereich in Label-Größe neu gezeichnet; die untere `SPREAD`-Zeile bleibt nicht mehr als Rest stehen.
- **Mod-Matrix-Slots (keine Stauchung):** Film-Textbudget im geschlossenen Slot bei 14 px/0,02 Tracking: **49 px Quelle / 63 px Ziel** (ca. 7 bzw. 9 Zeichen). `filmValueNoCondense` setzt `minimumHorizontalScale = 1.0`; alle Quell-/Zielnamen werden per `modSlotDisplayName` abgekürzt, sodass jeder Slot-Titel voll passt. Parameter-Choices behalten die Vollnamen; das Mod-Matrix-Menü zeigt dieselben Kürzel wie der Slot (keine zweite Benennung) und die Tooltip-Karte nennt über `BrowserEntry::fullName` den ausführlichen Namen. Kürzel: `Env Filter`→`Env Flt`, `Filter Strength`→`Flt Str`, `Amp Strength`→`Amp Str`, `Aux Strength`→`Aux Str`, LFO-Fade-Paare `LFO1/2/3Fade`→`LFO1/2/3 FIn` und `LFO1/2/3FadeOut`→`LFO1/2/3 FOut`; Plaits-spezifisch mit `P_`: `Level Accent`→`P_Level`, `Plaits Decay`→`P_Decay`, `LPG Colour`→`P_LPG`, `Harmonics`→`P_Harm`, `Morph`→`P_Morph`, `FM Att`→`P_FM`, `Timbre Att`→`P_Timbre`, `Morph Att`→`P_MorphA`, `Aux OSC`→`P_Aux`; Braids-spezifisch mit `B_`: `Coarse`→`B_Coarse`, `Color`→`B_Color`; außerdem `Noise Filter`→`Noise Flt`, `Bend Range`→`Bend Rng`, `Pan Spread`→`Pan Sprd`, `Wow Depth`→`Wow Dep`, `Filter Trig`→`Flt Trig`, `Resonance`→`Reson`, `Flut Depth`→`Flut Dep`. Regression: `--unit-tests` (`testModMatrixSlotLabels`) und `KLANGRender --film-mod-probe`.
- **Tooltips in offenen Film-Listen:** Die Titel-Karte entsteht für alle Film-Listen (nicht nur die zweizeilige Preset-Liste) und prüft die tatsächlich verwendete Zeilenschrift (Regular/SemiBold je nach Beschreibung/Auswahl). Zusätzlich liefert `BrowserEntry::fullName` für abgekürzte Mod-Matrix-Einträge den ungekürzten Namen als Tooltip-Karte; abgeschnittene Listentitel (auch Mod-Matrix) zeigen weiter den vollen Namen als Karte.
- **Mod-Matrix-Menü = Slot-Namen:** Das Mod-Matrix-Menü (`buildModMenuTree`) verwendet dieselben Kürzel wie die geschlossenen Slots; keine zweite Benennung mehr. Abgekürzte Einträge tragen den vollen Namen in `BrowserEntry::fullName` für die Tooltip-Karte.
- **Master-FX-Overlay (Film):** `MASTER VOLUME`-Label/Knob-Zelle auf dieselbe Oberkante wie `AMP VOLUME` gezogen (`y = 59` statt `62`), damit beide Header-Label auf gleicher Höhe sitzen.
- **Master-FX-Overlay (Film, Rahmen):** Panel auf **920 × 682** verkleinert (vorher 1084); die 864-px-Karteninhalte behalten ihre Screen-Position, bekommen aber einheitlich **28 px** Seitenrand. Titel `MASTER FX CHAIN` bei x = 28 linksbündig mit den Karten, Close-Button (110 px) rechtsbündig bis x = 892 (`x = 782`) mit demselben 28-px-Abstand zur Panelkante.
- **FILTER MODS Toggle (Film):** `POLY | PARAPHONIC` wird exakt 50/50 geteilt (Eigenschaft `filmSplitEven` am Filter-Mode-Toggle, Mittellinie in der Mitte); die VOICES-Toggles mit `filmEqualSecondCell` behalten ihre feste rechteste Zellbreite.
- **Scope-Latenz & Paint-Optimierung:** Die Audio-Trigger-Suche nimmt jetzt den **neuesten** passenden Nulldurchgang (statt des ältesten im 8192-Sample-Verlauf) und liest im Audio-Modus nur noch `window + 2*Periode + 8` Samples (kein 8192-Sample-Minimum mehr). Damit zeigt der Scope eine Änderung statt ~170 ms später in wenigen Perioden (~20–35 ms inkl. Frame/Block). Audio- und LFO-Pfade werden auf ~2 Punkte pro Pixel dezimiert; der `juce::Path` wird als Member wiederverwendet. Zusätzlich: Scope-APVTS-Switches (`getScopeMode`) gecacht, VBlank-/Timer-Callbacks pausieren bei verdecktem Editor.
- **ADSR-Zeiten in ms/s:** Amp-, Filter- und Aux-Envelope zeigen Attack/Decay/Release jetzt als echte Zeit statt normalisiert 0..100: `<10 ms` mit 2 Dezimalen, `<100 ms` mit 1 Dezimal, sonst ganze ms, ab 1 s Sekunden mit 2 Dezimalen (`4.00 ms`, `428 ms`, `2.36 s`); Host und UI nutzen dieselbe Formatierung.
- **Tab-Fokus-Highlight:** Tab/Shift+Tab wandert durch die sichtbaren Controls (Titelbar → Spalten, bzw. Overlay-Inhalt), zeichnet einen weißen 2-px-Fokusrahmen über `paintOverChildren` und leitet Pfeiltasten/Enter/Space an das fokussierte Control; Mausklick/Esc löscht das Highlight.
- **Performance-Quick-Wins (Audio/GPU):** `MasterFxChain` cacht alle APVTS-Parameterzeiger einmalig im Konstruktor (`readParam`/`readBool` ohne Map-Lookup pro Block). `FilmEffect` verwendet den Prefix-Puffer als Member und verzichtet auf Neu-Allokationen/Null-Fills pro Frame. `MonitorEffectGL` cacht den OpenGL-Graphics-Context für die aktuelle Framebuffer-Größe und erhält die echte Design-Größe (`designSize`-Uniform statt hardcodiertem `1388×748`) für Bloom/Grain/Halo — auch im gedockten Fenster korrekt.

## Einstieg für die nächste Session

1. Rückmeldungen abgleichen: Dropdown-Pfeile (Filter/ADSR/Mod-Matrix), Button-/Toggle-Höhen (Master-FX & GUI-Options), Animation (zuletzt stabil), Start-Balken, Settings-Grau.
2. Dann Spalte 2 (FILTER MODS interne Verteilung) als nächsten Abschnitt.
3. Vor jedem Release: `pwsh tools/run-checks.ps1` (Test-Builds nutzen weiterhin nur Build + `--check-film-theme` + Snapshot).
