# Roland TB-3 Standalone Editor

**Ein musikerorientierter Editor, eine Patch-Bibliothek und ein Pattern Lab für die Roland AIRA TB-3 — mit direkter A/B-Bearbeitung, globalem Transport und ausdrücklichem Sicherheitsmodell für Hardwarezugriffe.**

[English](README.md) | **Deutsch**

> **Release-Status:** Version **0.3.0** ist das Standalone-R1+R2-Release mit sicherer Presetverwaltung, PRM-/A/B-Patternfunktionen und dem zuvor durch SYSEX-P6 abgenommenen persistenten Fünfblocktransfer. Die Release-Anwendung wurde auf Ausgangscommit `d541cec63f0b601e3997092e5c55bd8902eb0fb6` verifiziert. Clean-Machine-Test und ergänzende Hardwareaufnahmen stehen weiterhin aus. Siehe [Aktueller Stand und Nachweise](#aktueller-stand-und-nachweise) und die [Release Notes 0.3.0](RELEASE_NOTES.de.md).

## Download (Windows 10/11 x64)

**[v0.3.0 für Windows x64 herunterladen (ZIP)](https://github.com/Andy-Post/TB-3-Editor/releases/download/v0.3.0/TB3-Standalone-Editor-0.3.0-rc-d541cec63f0b.zip)** · [Release Notes](https://github.com/Andy-Post/TB-3-Editor/releases/tag/v0.3.0) · [SHA-256-Prüfsumme](https://github.com/Andy-Post/TB-3-Editor/releases/download/v0.3.0/TB3-Standalone-Editor-0.3.0-rc-d541cec63f0b.zip.sha256)

Version **0.3.0** bestand 20/20 CTests und jeweils 27/27 Offline-WebView-Selbsttests der Build- und der entpackten Paketanwendung. ZIP und internes SHA-256-Manifest sind geprüft. Für dieses Paket wurde keine neue Hardwareabnahme durchgeführt.

ZIP herunterladen, vollständig entpacken und `TB-3 Standalone Editor.exe` starten. Der Ordner `PatternLab` muss neben der EXE bleiben. Weder CMake noch Visual Studio oder eine eigene Kompilierung sind nötig; das Pattern Lab benötigt die Microsoft Edge WebView2 Runtime.

## Warum dieser Editor?

Die TB-3 ist unmittelbar und ausdrucksstark, aber detaillierte Klangarbeit und reproduzierbare Pattern-Entwicklung sind am Instrument selbst nicht immer komfortabel. Dieses Projekt bietet dafür einen großen, gut lesbaren Arbeitsplatz, ohne zu verschleiern, was das Gerät tut.

Gegenüber der ausschließlichen Bedienung an der TB-3 bietet der Editor:

- benannte Klang- und Effektparameter mit vom gewählten Effekt abhängigen Namen und Wertebereichen;
- eine klare Trennung zwischen vom Gerät gelesenen Werten, von der Software gesendeten Werten und unbestätigten lokalen Absichten;
- eine durchsuchbare lokale Patch-Bibliothek mit Favoriten, Tags und Vergleich zwischen Patch und Arbeitszustand;
- ausdrückliches `Receive`, rein lokales Laden von Patches und Wiederherstellung nach einer unterbrochenen Sitzung;
- Pattern Generator V5 für reproduzierbare Varianten sowie direkte Bearbeitung von Quelle A und Kandidat B;
- persistente A/B-Patterns, Standard-MIDI-File-Import/-Export und drei globale Wiedergabequellen;
- bewusste Schutzmechanismen: Der Editor startet im Betrachtungsmodus, Gesamtpatch-Übertragungen (`Load` mit Übertragung, `Send`) fragen vorher und prüfen per Rücklesung, und nach einem Reconnect werden weder alte Änderungen noch Noten oder Transport erneut gesendet.

Die Anwendung emuliert keine TB-3 und ersetzt nicht ihre Audio-Engine. Für Gerätebearbeitung und Hardware-Playback ist eine echte TB-3 erforderlich. Bibliotheks- und Pattern-Lab-Arbeit lässt sich weitgehend offline vorbereiten.

## Die wichtigsten Funktionen

- **Performance:** Cutoff, Resonance, Accent, Effect, Tuning, Envelope X/Y und Scatter. Nicht verfügbare Übertragungsrichtungen bleiben sichtbar gesperrt, statt als funktionierend dargestellt zu werden.
- **Sound:** unabhängige Oszillator-Switch-/Level-Paare, Decay und Volume sowie ein Extended-Sicherheitsbereich in derselben Section.
- **Effects:** Distortion sowie zwei unabhängige Multieffektblöcke mit dokumentierten Typnamen, effektabhängigen Parameternamen, Wertebereichen und Prüfung. Tatsächlich unbenutzte Slots werden ohne Platzhalter ausgeblendet.
- **Extended Layer:** optional aktivierbare, manuell gelesene LFO-/VCF-Werte auf Grundlage von Reverse Engineering. Nur für LFO Retrigger existiert ein bestätigter Einzelwert-Schreibpfad; alle anderen Extended-Werte sind schreibgeschützt.
- **Library:** lokale `.tb3patch`-Dateien mit namensunabhängigen IDs, quellpfad-/Digest-prüfendem Save/Save As, bestätigtem Replace, Papierkorb/Restore, Rename/Duplicate und verlustfreien Metadaten; Suche, Tags, Favoriten, Complete-/Partial-Anzeige und Vergleich bleiben erhalten.
- **Recovery:** atomare Speicherung, Autosave des Arbeitsstands alle fünf Sekunden, Speichern beim Schließen und Quarantäne defekter Recovery-Dateien — niemals automatisches Replay an die Hardware.
- **Direkte Pattern-Bearbeitung:** Gate/Tie/Rest, Pitch, Oktave, Accent, Slide, Rotate, Transpose und Last Step für A und B. A-Edits werden Teil der Generierungshistory; B besitzt unabhängiges manuelles Undo/Redo.
- **Pattern Generator V5:** MIDI-/JSON-Import, Mutation mit Seed, fünf Abstandszonen, deterministische Ein-Eingriff-Nachbarn, Masken, Distanzvergleich, Verlauf und SMF-Export.
- **Globaler Transport:** Auf jedem Tab `TB-3 · interner Sequencer`, `Pattern Lab · Quelle A` oder `Pattern Lab · Kandidat B` wählen. A↔B wechselt an der Loop-Grenze; ein Wechsel zwischen TB-3 und Pattern Lab stoppt zuerst und verlangt einen neuen bewussten Start.
- **TB-3-Clock/Transport:** Start `FA`, kontinuierliche Clock `F8` mit 24 PPQN und Stop `FC` im Tempo des globalen Pattern-Lab-Transports. Die TB-3 muss `MIDI Clock Source = AUTO` verwenden. Ein gesendeter Start bleibt sichtbar unbestätigt, weil das Gerät seinen Wiedergabezustand nicht bestätigt.

## Pattern Generator V5 und der A/B-Arbeitsablauf

Pattern Lab zerlegt eine Bassline in vier zusammenhängende Schichten: **Rhythm, Pitch, Accent und Slide**. Statt uneingeschränkt Zufallswerte zu erzeugen, kann der Generator prägnante Noten schützen, ausgewählte Schichten oder Steps erhalten und gezielt einen Kandidaten mit gewünschtem Abstand zur Quelle suchen.

Die fünf Zonen heißen **Nuance**, **Variante**, **Geschwister**, **Neuinterpretation** (experimenteller Schichttausch) und **Fremd** (experimentelle Generierung unter den DNA-Bedingungen der Quelle). Ein deterministischer Seed macht Ergebnisse reproduzierbar, solange Quelle, Einstellungen und Engine-Version unverändert bleiben.

Du kannst auch ganz ohne Generierung arbeiten: **B aus A anlegen** erzeugt eine bearbeitbare Kopie, und A wie B lassen sich direkt in der Pattern-Darstellung ändern. Das native Projektformat Version 2 speichert A, B, deren aktuelle Werte, gewählten Slot/Quelle, Tempo und Generatorparameter atomar mit Vorabstand und Recovery. Generierungshistory, Masken und manuelle Undo-/Redo-Stapel bleiben sitzungsbezogen.

Pattern Lab ist keine DAW. A/B-Playback und TB-3-Transport allein schreiben nicht in den internen Pattern-Speicher. Der separate, ausdrücklich bestätigte Fünfblock-SysEx-Patterntransfer ist nach SYSEX-P6 mit Read-before-write, 196-Byte-Live-Verifikation und geführtem REALTIME-REC-/Kaltstart-Speichervorgang freigegeben. Der Generator benötigt eine vorhandene Quelle; einen Ein-Klick-Generator für leere Patterns gibt es nicht.

[Pattern Generator V5 und direkte Bearbeitung](docs/USER_GUIDE.de.md#13-pattern-generator-v5-im-detail) · [Vollständige Funktionsübersicht](docs/FEATURES.de.md)

## Screenshots

Die [interaktive Offline-Anleitung](docs/TB-3-Standalone-Guide.html) enthält Aufnahmen zu 0.3.0. Der [Abnahmebericht](docs/standalone-guide/ABNAHME.md) dokumentiert ihre Herkunft. Die folgenden Bilder belegen frühere Builds.

### S2-Performance-Layout — historisch

![Historische S2-Performance, Commit e756039](docs/screenshots/performance-normal-e756039.png)

### S2-Mini-Layout — historisch

![Historisches S2-Mini-Layout, Commit e756039](docs/screenshots/performance-mini-e756039.png)

### Frühere Pattern-Lab-Diagnoseansicht — historisch

![Historisches Pattern Lab im Diagnosebuild 3c6e193](docs/screenshots/pattern-lab-diagnostics-3c6e193.png)

*Die abgenommene U2-Oberfläche ergänzt die globale Transportzeile und direkte A/B-Bedienelemente. Auch Regler und Effektgruppen wurden überarbeitet. Der [Screenshot-Plan](docs/SCREENSHOTS.de.md) enthält den ursprünglichen Aufnahmeumfang.*

## Systemvoraussetzungen

- **Zielplattform:** Windows 10/11, 64 Bit. Das abgenommene Paket wurde als Release x64 mit Visual Studio 2019/v142 erstellt. Die dokumentierte reale Hardwareumgebung ist Windows 10 Pro 22H2; Windows 11 ist nicht separat bestätigt.
- **Roland AIRA TB-3 (2014)** für Hardwarefunktionen, im geprüften Aufbau direkt per USB. TB-03, TB-303 und Software-/PLUG-OUT-Varianten werden von dieser Dokumentation nicht als unterstützt bezeichnet.
- **Microsoft Edge WebView2 Runtime** für Pattern Lab. Ohne diese Laufzeit bleiben die übrigen Editoransichten benutzbar; Pattern Lab zeigt einen entsprechenden Hinweis.
- Das Release-Paket enthält die benötigten Microsoft-Visual-C++-Laufzeit-DLLs neben der Anwendung. Ein Rechner ganz ohne vorinstallierte WebView2-/VC++-Laufzeit wurde **nicht** getestet.
- Zum Starten eines Pakets werden weder Node.js noch Java, CMake oder ein Compiler benötigt.

macOS, Linux, andere Windows-/Treiberkombinationen, MX-1 AIRA Link und getrennte Audio-/MIDI-Topologien werden nicht als unterstützt zugesagt.

## Installation und Quick Start

1. Den **gesamten** Release-Ordner an einen beschreibbaren Ort entpacken. Die EXE nicht aus ihrem Ordner herauslösen.
2. `PatternLab/` muss neben `TB-3 Standalone Editor.exe` liegen. Die mitgelieferten Laufzeit-DLLs, Lizenzen und das `source/`-Archiv gehören ebenfalls zum Paket.
3. Die TB-3 direkt per USB anschließen. Ihren Sequencer stoppen und mit niedriger Abhörlautstärke beginnen. Andere MIDI-Programme und weitere Editorinstanzen schließen.
4. `TB-3 Standalone Editor.exe` ohne Argumente starten. Beim Programmstart erfolgt weder automatisch eine Geräteverbindung noch ein Hardware-Schreibzugriff.
5. **Device** öffnen, dasselbe TB-3-Portpaar für Input und Output wählen und **Connect** betätigen.
6. Warten, bis der Geräte-Chip **TB-3** anzeigt und das initiale Lesen der offiziellen Blöcke abgeschlossen ist. Geöffnete Ports allein geben keine Schreibfreigabe.
7. Mit **Receive** den aktuellen Geräte-Patch lesen und speichern oder **Pattern Lab** öffnen und ein Beispiel/eine MIDI-Datei laden.
8. **Live-Edit** zum bloßen Ansehen ausgeschaltet lassen. Nur für bewusste Einzelparameteränderungen einschalten. `Load` mit Übertragung und `Send` schreiben ganze Patches in den aktiven Sound-Puffer.
9. In Pattern Lab A direkt bearbeiten, B erzeugen/mutieren und **BPM** einstellen. In der globalen Transportzeile `Pattern Lab · Quelle A` oder `Pattern Lab · Kandidat B` wählen und **Start** drücken.
10. Um stattdessen den internen TB-3-Sequencer zu steuern, am Instrument `MIDI Clock Source = AUTO` einstellen, `TB-3 · interner Sequencer` wählen und erneut bewusst **Start** drücken. Der Wechsel zwischen TB-3 und Pattern Lab stoppt die alte Quelle zuerst.

Für die Diagnose wird dieselbe EXE aus PowerShell gestartet:

```powershell
& ".\TB-3 Standalone Editor.exe" --diagnostics
```

[Interaktive Offline-Anleitung (DE / EN / FR)](docs/TB-3-Standalone-Guide.html) · [Benutzerhandbuch](docs/USER_GUIDE.de.md) · [Aus dem Quellcode bauen](docs/BUILD.de.md) · [Fehlerbehebung](docs/TROUBLESHOOTING.de.md)

Lade die HTML-Rohdatei herunter und öffne sie im Browser. Sie enthält Originalaufnahmen des Standalone Editors, eine Suche und interaktive Schrittmarkierungen. Sie funktioniert ohne Webserver und ohne Internetverbindung.

## Dokumentation

| Dokument | English | Deutsch |
|---|---|---|
| GitHub-Übersicht | [README.md](README.md) | [README.de.md](README.de.md) |
| Vollständige Funktionsübersicht | [FEATURES.md](docs/FEATURES.md) | [FEATURES.de.md](docs/FEATURES.de.md) |
| Interaktive Offline-Anleitung | [HTML (DE / EN / FR)](docs/TB-3-Standalone-Guide.html) | [Wartung](docs/standalone-guide/README.md) |
| Benutzerhandbuch und Generator V5 | [USER_GUIDE.md](docs/USER_GUIDE.md) | [USER_GUIDE.de.md](docs/USER_GUIDE.de.md) |
| Build und Paket | [BUILD.md](docs/BUILD.md) | [BUILD.de.md](docs/BUILD.de.md) |
| Fehlerbehebung | [TROUBLESHOOTING.md](docs/TROUBLESHOOTING.md) | [TROUBLESHOOTING.de.md](docs/TROUBLESHOOTING.de.md) |
| Screenshot-Bestand und Shotlist | [SCREENSHOTS.md](docs/SCREENSHOTS.md) | [SCREENSHOTS.de.md](docs/SCREENSHOTS.de.md) |
| Veröffentlichungsreife und Lizenzprüfung | [RELEASE_CHECKLIST.md](docs/RELEASE_CHECKLIST.md) | [RELEASE_CHECKLIST.de.md](docs/RELEASE_CHECKLIST.de.md) |
| Änderungsverlauf | [CHANGELOG.md](CHANGELOG.md) | [CHANGELOG.de.md](CHANGELOG.de.md) |

[Guide utilisateur en français](docs/USER_GUIDE.fr.md)

Protokolltabellen, Architektur und Softwaretest-Dokumentation bleiben für Entwickler verfügbar: [PARAMETER-MAP.md](PARAMETER-MAP.md), [SYSEX-MAP.md](SYSEX-MAP.md), [docs/architecture.md](docs/architecture.md), [docs/state-model.md](docs/state-model.md) und [docs/testing.md](docs/testing.md). Historische Abnahmeergebnisse sind in dieser README und im Changelog zusammengefasst; rohe Hardwareberichte, internes Entwicklungsmaterial und Release-Binärdateien werden nicht im öffentlichen Quellbaum versioniert.

## Aktueller Stand und Nachweise

Die Dokumentation unterscheidet vier Ebenen: **implementiert**, **per Software getestet**, **auf einem bestimmten Hardwarebuild bestätigt** und **geplant/nicht verfügbar**.

- Standalone-Release 0.3.0: Binär-Ausgangscommit `d541cec63f0b601e3997092e5c55bd8902eb0fb6`; 20/20 CTests und je 27/27 Offline-Selbsttests von Build und entpacktem Paket bestanden. Der historische SYSEX-P6-Lauf bestätigte den persistenten Fünfblocktransfer auf Slot 34 mit 63/63 unveränderten Nichtziel-Slots; es wird kein neuer Hardwarelauf behauptet.
- Abgenommener Standalone-0.1.0-Produktionscommit: `3de45babe949c77eedd865426b9ebec344a2a4e7`.
- Quellstand des eingebetteten Pattern Lab: `bfa4897b68017b1eb8b10f898057428999686ba3`.
- Dokumentation/Repository-Review bis `192a75e7cb4ba51caab920ae11e66440873a2bcd`; die späteren U3-Änderungen sind Bereinigung/Dokumentation, keine erneute Hardwareabnahme.
- Finale manuelle U2-FIX2-Abnahme vom 26. November 2026: **FIX2.01–FIX2.04 PASS; FIX2.05 PASS im protokollierten Umfang**. Geprüft wurden Hardware-Start/Stop, Live-Tempo, Hardware-/Softwarewechsel, Panic und Disconnect/Reconnect.
- Abgenommenes Paket: `TB3-Standalone-Editor-0.1.0-3de45ba.zip`, SHA-256 `460247bdb1d6136c6f7d65f73dbeb1af0314156230da2bddcb30b418af5a9a24`; ZIP-Test und alle 23 internen Prüfsummen bestanden.
- Die finalen Exporte enthalten sechsmal `FA` und sechsmal `FC`, 75 ausgehende Pattern Note On und 75 Note Off, Panic mit All Sound Off sowie erfolgreichen Disconnect/Reconnect. Ausgehende `F8`-Ticks sind nicht einzeln protokolliert; die Clock-Abnahme beruht auf manueller Hardwareprüfung und Softwaretests, nicht auf einer behaupteten vollständigen Rohaufzeichnung.
- Der Capability-Report enthält null neu vermessene Fähigkeiten und 34 historische `AVAILABLE`-Einträge. Alte Ergebnisse werden nicht als neue Messungen dargestellt.
- Frühere S1-/S2-/G3-Ergebnisse bleiben an ihre eigenen Commits gebunden und werden nicht stillschweigend übertragen.

### Bekannte Einschränkungen

- Gesamtpatch-Übertragungen (`Load` mit Übertragung, `Send`) schreiben nach bestätigter TB-3-Identity nur den aktiven Sound-Puffer und prüfen jeden offiziellen Block per Rücklesung; gespeicherte Sounds ändern sich erst beim Speichern am Gerät. Einzelne unterstützte Parameter werden nur durch bewusste Live-Edit-Aktionen geschrieben.
- Der direkte Pattern-Fünfblocktransfer ist nach SYSEX-P6 mit bestätigtem Zielslot, Live-Rücklesung und geführtem REALTIME-REC-/Kaltstart-Speichern freigegeben. Die Hardwareabnahme erfolgte auf Slot 34; andere Slots wurden nicht einzeln getestet. Program Change, Pattern-/Tone-Auswahl, Factory Reset, Firmware und Bootloader werden nicht gesteuert. Der globale TB-3-Transport startet das bereits am Instrument gewählte Pattern, ohne Pattern-Speicher zu schreiben.
- Nicht alle Live-CC-Werte sind per RQ1 lesbar. Fehlende Geräte-Echos werden nicht simuliert; ein gesendeter Wert kann deshalb `WRITTEN` statt `OBSERVED` bleiben.
- `Modulation`, `Expression` sowie ausgehende `Pattern Slide`-/`Pattern Accent`-Steuerung sind nicht freigegeben. Für Scatter existiert kein aussagekräftiges Inbound-Mapping von Hardwarebewegungen.
- Natives Pattern-Lab-A/B-Playback verwendet ausschließlich Note On/Off, ohne Slide-CC#102. Nur die Quelle TB-3-interner-Sequencer erzeugt `FA`/`F8`/`FC`. Mit Clock-Quelle Extern folgt das A/B-Playback einer externen MIDI Clock, und die TB-3-Sequenz erhält sie weitergeleitet.
- Der eingebettete SMF-Export schreibt weiterhin **Quelle A**, einen Loop, mit dem TB-03/TB-3-Profil. Die Wiedergabequelle B ändert das Exportziel nicht.
- Generierungshistory, Masken und manuelle Undo-/Redo-Stapel werden durch native Persistenz nicht wiederhergestellt. A, B und ihre aktuellen Werte werden wiederhergestellt.
- Die breite musikalische Brauchbarkeit von Pattern Generator V5 ist durch technische Tests allein nicht bewiesen. Die Distanzmetrik ist eine Orientierung, keine Garantie für eine gute Bassline.
- Die dokumentierte Titelleisten-Verzögerung bleibt ein nicht abnahmeblockierender UI-Punkt. Der Clean-Machine-Test ist weiterhin offen.

Die [Release-Checkliste](docs/RELEASE_CHECKLIST.de.md) dokumentiert die Veröffentlichungsprüfung und die verbleibenden Prüfpunkte.

## Besonderer Dank / Special thanks

Ein besonderer Dank gilt **JC ([Dope Robot](https://www.doperobot.com/tb3.html))** für seine grundlegende Reverse-Engineering-Arbeit an der Roland TB-3 und die Veröffentlichung der *Unofficial TB-3 MIDI Sysex Implementation*. Seine Vorarbeit hat die Implementierung der erweiterten LFO- und VCF-Funktionen ermöglicht.

Special thanks to **JC (Dope Robot)** for his pioneering reverse-engineering work on the Roland TB-3 and for sharing his unofficial SysEx implementation with the community. His work made the editor's extended LFO and VCF features possible.

Die Extended Layer verwendet *Dope Robot — Unofficial TB-3 MIDI Sysex Implementation v1.4.1* (23. August 2024). Der direkte Pattern-Puffer wurde zusätzlich aus *Dope Robot Editor 2.21* verifiziert. Diese Würdigung bedeutet nicht, dass DopeRobot dieses Projekt unterstützt oder empfiehlt.

Das offizielle Protokollverhalten ist getrennt davon anhand von Rolands *TB-3 MIDI Implementation*, Version 1.10 (4. Juli 2014), und dem TB-3 Owner's Manual implementiert. Die Quellenherkunft ist in [QUELLENLAGE.md](QUELLENLAGE.md) und in der ParameterRegistry des Codes festgehalten.

Die Anwendung verwendet JUCE 9.0.2, Preact und Microsoft WebView2. Siehe [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md). Roland, AIRA, TB-3, JUCE, Bitwig und andere genannte Produkte gehören ihren jeweiligen Rechteinhabern. Dies ist ein unabhängiges Projekt ohne Verbindung zu oder Unterstützung durch Roland.

## Lizenz

Die bereits vorhandene Projektentscheidung lizenziert Standalone-Editor und Pattern Lab unter der **GNU Affero General Public License, Version 3 (AGPLv3)**. Copyright (C) 2026 AndyPost. Siehe [LICENSE.md](LICENSE.md) und [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

Das veröffentlichte Windows-Paket enthält die zugehörigen Quellcodearchive für den Editor und das Pattern Lab, Build-Anleitungen und Drittanbieterhinweise. Bei Weitergabe müssen die jeweiligen Lizenz- und Quellcodepflichten erhalten bleiben. Die [Release-Checkliste](docs/RELEASE_CHECKLIST.de.md) dokumentiert den Veröffentlichungsumfang und die verbleibenden Prüfungen. Hiermit wird keine neue Lizenzentscheidung getroffen.
