# Änderungsverlauf

[English](CHANGELOG.md)

## 0.1.0 — Funktional abgenommen, öffentliche Veröffentlichung noch offen

Funktional abgenommener Produktionskandidat: `3de45babe949c77eedd865426b9ebec344a2a4e7` (26. November 2026). Eingebetteter Generator: `bfa4897b68017b1eb8b10f898057428999686ba3`. Dokumentations-/Repository-Review bis `192a75e7cb4ba51caab920ae11e66440873a2bcd`.

### U2 — Direkte Pattern-Bearbeitung und globaler Transport

- Quelle A und Kandidat B direkt in der Pattern-Darstellung bearbeiten: Gate/Tie/Rest, Pitch, Oktave, Accent, Slide, Rotate, Transpose und Last Step 1–64.
- `B aus A anlegen` als generatorfreie bearbeitbare Kopie. A-Edits werden Generierungsquellen/History-Knoten; B besitzt unabhängiges manuelles Undo/Redo.
- Locks und Step-Masken wirken nur auf automatische Mutation/Nachbarn, nicht auf manuelle Edits. Distanzen werden aus aktuellen A/B-Werten neu berechnet.
- Natives Projektformat Version 2 speichert A, B, Slot/Quelle, Tempo und Generatorparameter mit atomarer Vorabstand-/Recovery-Datei; Version 1 bleibt lesbar.
- Globale Transportzeile auf jedem Tab mit Start/Stop, Status und Quelle TB-3-intern, Pattern Lab A oder B. A↔B an der Loop-Grenze, Hardware-/Softwarewechsel mit sicherem Stopp und neuem bewusstem Start.
- TB-3-interner Sequencer: `FA`, kontinuierliche `F8` mit 24 PPQN im globalen Pattern-Lab-Tempo und `FC`. Voraussetzung ist `MIDI Clock Source = AUTO`; der Start bleibt als unbestätigt markiert.
- Auswahl nach KEEP/Verwerfen wird konsistent auf A zurückgesetzt, wenn B entfernt wurde.

### U1 — Bedienung und Layout

- Feinere Regler mit ganzzahligen Schritten, Schwellen-/Shift-übergreifender Stabilität und Shift-Feineinstellung.
- Oszillator-Switch-/Level-Paare mit getrennten Bereichen und zwei Trust-Linien.
- Distortion, EFX 1 und EFX 2 in getrennten Gruppenzeilen mit dokumentierten Typnamen einschließlich Bypass; tatsächlich unbenutzte Slots ohne Platzhalter ausgeblendet.
- Extended-Sicherheitspanel nach Sound verlegt; responsive Editor-Controls und Neuinterpretation ohne Wortumbruch.

### U2-FIX2 — Funktionsabnahme

- FIX2.01–FIX2.04 `PASS`, FIX2.05 `PASS im protokollierten Umfang`: Hardware-Start/Stop, Live-Tempo, Hardware-/Softwarewechsel, Panic und Disconnect/Reconnect.
- Finale Exporte: sechsmal `FA`/`FC`, 75 ausgehende Pattern Note On/Off, Panic mit All Sound Off und erfolgreicher Reconnect. Ausgehende `F8` nicht einzeln protokolliert.
- Paket `TB3-Standalone-Editor-0.1.0-3de45ba.zip`, SHA-256 `460247bdb1d6136c6f7d65f73dbeb1af0314156230da2bddcb30b418af5a9a24`; ZIP-Test und alle 23 internen Prüfsummen bestanden.
- Nachweise: [docs/U2_MANUELLE_ABNAHME.md](docs/U2_MANUELLE_ABNAHME.md).

### U3 — Repository-Bereinigung

- Legacy-Java-/Maven-Quellen, Wrapper und Entwicklungs-/Evidenzartefakte aus dem aktiven reproduzierbaren C++-Checkout in ein externes Archiv verschoben.
- Öffentliche U2-Abnahme und Diagnosebelege unter `docs/` erhalten; historische Verweise repariert.

### Bestehender Umfang

- Nativer JUCE-9-Standalone-Editor mit Performance-, Sound-, Effects-, Library-, Device- und Pattern-Lab-Ansicht.
- MIDI-Portwahl, Identity-Bestätigung, offizielle RQ1-Reads, Receive, Reconnect-Vergleich und Recovery ohne Replay.
- Offizielle Sound-, Distortion- und dynamische EFX-Parameter sowie optionale Extended-LFO-/VCF-Reads und bestätigter LFO-Retrigger-Schreibpfad.
- Lokale `.tb3patch`-Bibliothek mit Suche, Tags, Favoriten, Vergleich und atomarer Speicherung.
- Pattern Generator V5 mit MIDI-/JSON-Import, vier Schichten, fünf Abstandszonen, Seed, Masken, Nuance Explorer, Verlauf und SMF-Export.
- Windows-Paketlayout mit Pattern Lab, app-lokaler VC++-Laufzeit, Drittanbieterhinweisen und zugehörigen Quellarchiven.
- Englische und deutsche Repository-/Benutzerdokumentation.

### Einschränkungen und bekannte Punkte

- Gesamtpatch-Send bleibt deaktiviert; kein Schreiben in internen TB-3-Pattern-Speicher, keine Pattern-/Tone-Auswahl und kein Host-MIDI/SysEx im VST3.
- Pattern Lab A/B folgt keiner eingehenden MIDI Clock; `FA`/`F8`/`FC` existieren nur für TB-3-intern.
- A und B bleiben erhalten; Generierungshistory, Masken und manuelle Undo-/Redo-Stapel werden nicht wiederhergestellt.
- SMF-Export schreibt weiterhin Quelle A mit einem Loop, unabhängig von der Wiedergabeauswahl.
- Die Titelleisten-Verzögerung bleibt nicht abnahmeblockierend offen. Clean-Machine-Test, finale Screenshots, Rechte-/Paket- und öffentliche Quellcodeprüfung bleiben vor Distribution zu klären.

Vor einer Veröffentlichung [docs/RELEASE_CHECKLIST.de.md](docs/RELEASE_CHECKLIST.de.md) beachten.
