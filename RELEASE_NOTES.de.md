# TB-3 Standalone Editor 0.3.0

Dieses Release kombiniert die sichere Presetverwaltung aus R1 und die Patternfunktionen aus R2 einschließlich des zuvor an einer realen TB-3 abgenommenen persistenten Fünfblocktransfers. Das Windows-Paket wird als GitHub-Release-Asset verteilt; das öffentliche Git-Repository enthält nur Standalone-Quellcode und Dokumentation.

## Enthalten

- Namensunabhängige Patch-IDs, quell-/digest-geprüftes Save/Save As, bestätigtes Replace, atomare Recovery sowie Papierkorb/Restore, Rename, Duplicate und verlustfreie Metadaten.
- Step-Anleitung direkt aus dem aktuellen A/B ohne Backup: ausschließlich eine lokale Markdown-Datei, ohne PRM-/Manifest-Ausgabe oder MIDI-Zugriff.
- Strikte, bytegleiche PRM-Verarbeitung und separater PRM-Export aus A/B mit vollständiger 64er-Backupprüfung, SHA-256-Manifest und Zielschutz; PRM-Rückimport weiterhin mit Vorschau und bestätigtem Ziel.
- Direkter Transfer des aktuell am Instrument gewählten Pattern-Puffers: fünf DT1 mit 196 Bytes, Read-before-write, bestätigte TB-3-Identity und Zielslotwahl sowie vollständige Live-Rücklesung.
- Geführte dauerhafte Speicherung: nach Live-Verify bei STOP genau einmal **REALTIME REC** drücken; REALTIME REC ON, PLAY/STOP blinkt, Display `rEC`. Keine Noten, kein START/STOP und kein zweiter Druck. Direkt aus `rEC` regulär kaltstarten, danach anderen Slot und erneut den Zielslot wählen.
- Offline-Pattern-Lab-Bundle, WebView2-Oberfläche, VC++-Laufzeit-DLLs, Lizenzen und Corresponding Source.

## Abnahme

SYSEX-P6 bestätigte auf Testslot 34 einen deterministischen 17-Step-Transfer mit Änderungen in allen fünf Blöcken: exakte 196 Bytes, vollständige Live- und Cold-Rücklesung nach regulärem Kaltstart, exakt erwartetes finales PRM und **63/63 bytegleiche Nichtziel-Slots**. Kein Restore und keine manuelle Noteneingabe waren Teil dieses Transfers.

Der integrierte Freigabestand besteht **20/20 CTests** und **27/27 reale EXE-Offline-WebView-Selbsttests**. Details stehen in `RELEASE_INFO.txt`; alle Dateihashes stehen in `SHA256SUMS.txt`.

## Start

1. Gesamtes ZIP an einen beschreibbaren Ort entpacken; die EXE nicht aus ihrem Ordner isolieren.
2. `TB-3 Standalone Editor.exe` starten. `PatternLab/` muss neben der EXE bleiben.
3. Microsoft Edge WebView2 Runtime wird für Pattern Lab benötigt. Der übrige Editor bleibt ohne sie nutzbar.
4. Vor Patternübertragungen wichtige Gerätedaten mit einem vollständigen Backup sichern und die Anleitung in `docs/USER_GUIDE.de.md` beachten.

## Grenzen

- Hardwareabnahme konkret auf Slot 34; andere Slots wurden nicht einzeln getestet.
- F2/F3/F4 sind wire- und PRM-seitig bestätigt. Musikalische F2-Slide-/Tie- und F4-Accent-Semantik folgt dem bestehenden R2-Mapping und wurde nicht unabhängig akustisch neu abgenommen.
- REALTIME REC ist keine allgemeine Save-only-Taste; freigegeben ist der oben beschriebene, an P5/P6 belegte Ablauf.
- Clean-Machine-Verhalten ohne vorinstallierte WebView2-/VC++-Laufzeit bleibt separat ungetestet.
- Kein automatischer Retry, PRM-Restore oder Replay nach Reconnect.
