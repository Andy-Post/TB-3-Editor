# Änderungsverlauf

[English](CHANGELOG.md)

## Unveröffentlicht

- Der externe Clock-Eingang erholt sich selbst, wenn Windows sein USB-Gerät (oder ein anderes MIDI-Gerät) neu angemeldet hat; nur Empfang, nichts wird scharfgeschaltet, gestartet oder gesendet (Issue #3, F-01).
- Das BPM-Feld im Pattern Lab übergibt nur noch vollständige Werte von 40 bis 300. Beim Eintippen läuft die TB-3-Clock nicht mehr zwischenzeitlich mit 1 oder 13 BPM, was das Gerät anhielt (Issue #3, F-02; bereits in 0.3.0 vorhanden).
- Externe MIDI Clock ([Issue #3](https://github.com/Andy-Post/TB-3-Editor/issues/3)): wählbare Clock-Quelle und unabhängiger, reiner Clock-Eingang; Pattern Lab A/B folgt `F8`/`FA`/`FB`/`FC` phasengleich; die Quelle TB-3-Sequencer leitet die externe Clock an die TB-3 weiter, statt selbst eine zu erzeugen. Die Anwenderabnahme mit Roland MX-1 als Taktgeber und TB-3 wurde am 29.12.2026 bestanden.
- Presetverwaltung (UX-001/UX-002, [#4](https://github.com/Andy-Post/TB-3-Editor/issues/4), [#5](https://github.com/Andy-Post/TB-3-Editor/issues/5)): Receive speicherte den Hardware-Sound unter dem Namen eines nur lokal geladenen Presets; daher die doppelten Einträge mit abweichenden Effekten. Receive übernimmt den Hardware-Sound jetzt nur in den Editor (Namensvorschlag `TB-3 Receive <Datum Uhrzeit>`, keine Datei); erst `Save`/`Save As` legt ein neues Preset an, nie über dem zuvor geladenen. Receive und Load fragen, wenn ungespeicherte Änderungen ersetzt würden. Gleichnamige Presets zeigt die Library mit Herkunft, Datum und ID-Ende; `Save As` unter vorhandenem Namen fragt nach; neue Dateien erhalten `createdAt`. `Load locally` heißt `Load`; mit bestätigter TB-3 überträgt es nach Rückfrage mit Rücklesung und EFFECT-Ziel-Wiederherstellung, sonst meldet es `TB-3 unverändert`.
- Gesamtpatch-Transfer im Produkt freigegeben (`Load` mit Übertragung, `Send`) nach der bestandenen Anwenderabnahme von Build `06d613b` am 12.12.2026 (8/8 gesendet, 4/4 Blöcke identisch, EFFECT-Ziel bestätigt, Hörprobe und Speicherschutz am Gerät bestätigt). Der Abnahmeschalter `TB3_PATCH_TRANSFER_ACCEPTANCE` entfällt.
- Die zweite Hardware-Abnahme (Build `5c8f4f0`) las Decay als 93 statt 127 zurück: CC 13 (Env Mod Y) überschreibt PATCH Decay, CC 17 (Effect) das zugewiesene EFFECT-Ziel. Ein Transfer sendet als Controller nur noch Cutoff, Resonance, Env Mod X und Accent. Receive liest diese vier aus dem aktiven Sound (nur RQ1) und lässt alle anderen Controller-Werte weg; Werte eines früheren Sounds oder der Recovery gelangen so nicht in ein empfangenes Preset. Neue reversible Probe `tools/ux001_cc_probe.py`.
- Nach der fehlgeschlagenen Hardware-Abnahme vom 12.12.2026: Ein Load-Transfer brach bei Presets ab, die bei laufendem TB-3-Sequencer gespeichert wurden (Pattern Slide/Accent sind Geräteausgaben und nicht schreibbar), und meldete trotzdem „EFFECT-Ziel bestätigt“. Pattern Slide/Accent werden jetzt nicht mehr gespeichert, beim Transfer übersprungen und zählen nicht als ungespeicherte Änderung. Ein unvollständiger Transfer meldet `EFFECT-Ziel NICHT übertragen`, und nach einem vollständigen Transfer wird das EFFECT-Ziel immer frisch gelesen. Receive fragt nur noch bei lokalen Änderungen. Receive, Load und Save stehen als `Workflow:`-Zeilen im Session-Log. Der Diagnose-Export zeigt den vollständigen Pfad zum Kopieren und öffnet auf Wunsch den Ordner. Neue reversible Hardware-Probe `tools/ux001_probe.py`.
- Performance kann das Ziel des physischen EFFECT-Reglers im aktiven Sound-Puffer neu zuweisen (Live-Edit, bekanntes Originalziel): Vorab-Lesung, Zwei-Byte-Write und Rücklesung des ganzen Blocks. Die Anwenderabnahme bestätigte, dass der Regler danach VCF Cutoff steuert und das Original wieder zuweisbar ist. Das Ziel wird als optionales Preset-Feld gespeichert (Receive liest es einmal) und von Save und Load mitgeführt. Die Wiederherstellung nach einer Gesamtpatch-Übertragung nutzt denselben verifizierten Pfad ([Issue #5](https://github.com/Andy-Post/TB-3-Editor/issues/5)). Ältere Presets ohne Feld schreiben nie.

## 0.3.0 — R1+R2-Standalone-Release

- Step-Anleitung unmittelbar aus dem aktuellen A oder B unabhängig von der Wiedergabe und ohne Backup: nur eine lokale Markdown-Datei, keine PRM-/Manifest-Ausgabe und keine MIDI-Ausgabe.
- Separater PRM-Export mit expliziter Bank/Platz und unveränderten Sicherheitsprüfungen: vollständiges 64er-Backup, SHA-256-Manifest, geschützte Zielvorlage und neuer leerer Ausgabeordner; keine Step-Anleitung, kein Restore und keine MIDI-Ausgabe.
- Strikter PRM-Parser/-Serializer bewahrt den echten 64er-Korpus bytegleich einschließlich Zeilenenden, Metadaten, inaktiven Steps und latenten Rest-Pitches. F2 quellseitig Slide/Tie, F3 Rest, F4 Accent; Längen-, Raster- und Pitchgrenzen sind explizit.
- PRM-Rückimport mit Vorschau und bestätigtem A/B-Ziel; Gegenpattern und Wiedergabequelle bleiben erhalten. Ausstehende Bridge-Edits sperren veraltete Exporte; Abbruch und ungültige Eingaben verändern nichts.
- `--offline-data-dir` wählt einen isolierten Datenstamm und sperrt reale MIDI-Enumeration, Port-Opens und Sends.
- Neue CTest-Gates `tb3_r2_prm_roundtrip`, `tb3_r2_mapping`, `tb3_r2_ab_selection`, `tb3_r2_target_guard`, `tb3_r2_no_midi` und `tb3_r2_import`. Für die Release-Anwendung bestanden alle 20 integrierten Baseline-/R1-/R2-/VST3-Grundlagentests und der echte Offline-WebView-Selbsttest. Der öffentliche Standalone-Quellbaum enthält keine internen VST3-Entwicklungsdateien.
- Direkter Pattern-SysEx nach Dope Robot Editor 2.21: fünf DT1-Blöcke mit 196 Bytes, originale RQ1 einschließlich Pitch-Requestgröße 50, Einzel-Step-DT1, Read-before-write, bestätigte Identity/Slotwahl und Live-Verifikation im bestehenden MIDI-Stack. Nach SYSEX-P6 produktiv mit geführtem REALTIME-REC-/Kaltstart-Speichern freigegeben.
- Bedienerseitiger SYSEX-P4-Minimaltest auf Slot 34: Baseline-RQ1 und separat freigegebener Step-1-Pitch-DT1 bestätigten live 36→37 sowie 63/63 unveränderte Nichtziel-Slots im Live-Backup. Das Ziel-PRM nach dem ersten Power-Cycle blieb bytegleich bei Pitch 36: Persistenz **FAIL**; Test vor regulärem Cold-Read gestoppt, kein Retry oder Restore.
- SYSEX-P5 mit Roland-recherchierter REALTIME-REC-Speicheraktion: Ein Druck bei STOP nach dem SysEx-DT1 öffnete `rEC`-Aufnahmebereitschaft; ohne Noten oder laufende Aufnahme war Pitch 37 nach regulärem Kaltstart per RQ1 und im finalen PRM persistent, 63/63 Nichtziel-Slots bytegleich.
- SYSEX-P6 bestätigte den vollständigen deterministischen 17-Step-Fünfblocktransfer auf Slot 34: exakt 196 Bytes, alle fünf Live-/Cold-Blöcke, finales PRM und 63/63 Nichtziel-Slots. Produktive Freigabe mit bestätigtem Zielslot und geführtem REALTIME-REC-/Kaltstart-Speichern; F2-/F4-Wiremapping bestätigt, musikalische Semantik weiterhin getrenntes R2-Mapping.
- P2 USB-Restore und der frühere externe MIDI-Artikulationstransfer bleiben historisch FAIL und werden nicht verwendet. Der persistente Fünfblocktransfer ist durch P6 abgenommen; geführte Paneleingabe bleibt als Alternative verfügbar. Eine Original-Rücksicherung ist nicht Bestandteil des Releases.

## 0.2.0 — R1-Umfang, vollständig in 0.3.0 enthalten

### Sichere Presetverwaltung

- Neue Patches, Receive und Duplikate erhalten freie, namensunabhängige IDs; gleiche oder ähnliche Namen und Unicode kollidieren nicht.
- Library-Einträge führen tatsächlichen Quellpfad und SHA-256-Digest. Manuell umbenannte Dateien, doppelte interne Alt-IDs und Windows-Groß-/Kleinschreibung bleiben sicher; Traversal-, Symlink-/Reparse- und Recovery-Ziele werden abgelehnt.
- `Save` bestätigt das konkret geladene/gespeicherte Ziel unabhängig von Auswahl und Filter. Veraltete oder gelöschte Referenzen führen zu `Save As`; Abbruch und Fehler ändern weder Datei noch Dirty-/Arbeitszustand.
- `Save As` verwendet den Arbeitszustand, `Duplicate` den markierten gespeicherten Patch. Rename und Metadaten bewahren ID, Rohblöcke, Performance, Extended, Complete/Partial, Herkunft, alte Zeitwerte und unbekannte kompatible JSON-Felder.
- Papierkorb auf demselben Volume mit eindeutigen Einträgen, Originalbytes und Originalnamen. Restore nach Neustart, Konflikt wahlweise `Keep both` oder `Abort`; keine automatische Leerung. Replace sichert die erwartete Vorversion vor dem atomaren Commit und prüft sie unmittelbar davor erneut.
- Recovery speichert Dateiname und Digest der Arbeitsreferenz; Auswahl, Arbeitsdaten und Hardwarezustand bleiben getrennt. Sämtliche Library-Aktionen senden keine MIDI-Nachrichten und werden nach Reconnect nicht nachgeholt.
- Sichtbare, in Full/Compact/Mini erreichbare Aktionen Save/Save As, Rename, Duplicate, Metadata, Trash und Restore; der Library-Inhalt scrollt bei kleinen Fenstern.

### Software-Nachweise und Grenzen

- Neue einzeln aufrufbare CTest-Fälle: `tb3_r1_identity`, `tb3_r1_trash`, `tb3_r1_save_targets`, `tb3_r1_failure_atomic`, `tb3_r1_metadata`, `tb3_r1_no_midi`.
- Tests nutzen ausschließlich isolierte temporäre Libraries und Fake-Transport, einschließlich injizierter Schreibfehler, gesperrter Dateien, echter no-clobber-/Replace-Races, Fixture-Hashes und Playback-Kontrolllauf.
- Lokaler Release-Kandidat, keine Veröffentlichung und keine neue Hardwareabnahme. Clean-Machine-Verhalten und der endgültige Paket-/Controller-Check bleiben separat. Die historische 0.1.0-Hardwareevidenz bleibt unverändert.

## 0.1.0 — Funktional abgenommen; historische öffentliche Veröffentlichung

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
- Die historischen Abnahmeergebnisse bleiben hier zusammengefasst; rohe Hardwarenachweise gehören nicht zum öffentlichen Quellbaum.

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

- In 0.1.0 blieb Gesamtpatch-Send deaktiviert; Schreiben in internen Pattern-Speicher und Pattern-/Tone-Auswahl waren nicht verfügbar.
- Pattern Lab A/B folgt keiner eingehenden MIDI Clock; `FA`/`F8`/`FC` existieren nur für TB-3-intern.
- A und B bleiben erhalten; Generierungshistory, Masken und manuelle Undo-/Redo-Stapel werden nicht wiederhergestellt.
- SMF-Export schreibt weiterhin Quelle A mit einem Loop, unabhängig von der Wiedergabeauswahl.
- Die Titelleisten-Verzögerung bleibt nicht abnahmeblockierend offen. Clean-Machine-Test, finale Screenshots, Rechte-/Paket- und öffentliche Quellcodeprüfung bleiben vor Distribution zu klären.

Vor einer Veröffentlichung [docs/RELEASE_CHECKLIST.de.md](docs/RELEASE_CHECKLIST.de.md) beachten.
