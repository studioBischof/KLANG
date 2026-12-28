# KLANG - naechste Session (Stand 28.12.2026)

Kurzer Einstieg fuer eine neue Session: aktueller Stand, Verifikationspflichten,
Befehle und die offenen Punkte.

## Ausgangslage

- **Release 1.7.0** vorbereitet: KLANG ist **Film-only** (normales KLANG.vst3/
  KLANG.clap), gui-state v10, einheitliche numerische Werteanzeige mit
  Einheiten und Feinmodus-Dezimalen, Tab-Fokusrahmen, Performance-Runde,
  neues Film-Landingpage/Manual/Screenshot. Release-Paket:
  out/KLANG-1.7.0-win64.zip (10.709.075 Bytes, SHA-256
  9848F0D02EB1BF3DE6E3EBE172EED73246EA9075AB531B79F85CA77DC41B9428).
- Deployt: ../VST3/KLANG.vst3 und ../Clap/KLANG.clap; der alte Test-VST
  KLANG-Film.vst3 wurde aus ../VST3 entfernt.
- Verifikation: pwsh tools/run-checks.ps1 -> **39/39 OK**, Nulltest 11/11,
  Bench 14/14 (auch mit -BuildDir build-clap).
- Shared UI API 2: klang_ui (neutral), klang_ui_legacy (SCHLAG),
  klang_ui_film (KLANG/Film). SCHLAG-Submodul ist auf den KLANG-Stand
  mit API 2 gezogen (6e8c65).
- Offen fuer Folgephasen: Code-Abbau der inaktiven Legacy-Theme-/Video-Pfade
  (Phase B/C), GPU-Zwei-Pass-Bloom, Token-/Builder-Konsolidierung und
  Tab-Fokus-Vervollstaendigung (Details in docs/roadmap.md).
- Verifikationspflichten und Befehle aus der vorherigen Fassung gelten weiter:
  pwsh tools/run-checks.ps1 (39 Checks inkl. --check-film-theme),
  --unit-tests, --verify-layout tools/spacing-expect.json (Film 1388x748).
