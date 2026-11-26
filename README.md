# TB-3 Editor

Der **TB-3 Editor** ist ein eigenständiges Musikerprodukt für die kreative Nutzung der **Roland AIRA TB-3 (2014)**. Er verbindet einen hardwarefrei testbaren Editor-Core mit einer JUCE-Standalone-Oberfläche und dem integrierten **Acid Pattern Laboratory** einschließlich Pattern Generator V5 und Step-Editor.

Das Repository enthält ausschließlich das Editor-Produkt. Interne Reverse-Engineering-, Hardware-Gate- und Entwicklungswerkzeuge des separaten privaten Swiss-Army-Knife-Projekts sind nicht Bestandteil dieses Repositorys und werden zum Bauen nicht benötigt.

## Download (Windows 10/11 x64)

**[Zu den Releases / Downloads](https://github.com/Andy-Post/TB-3-Editor/releases)**

Der Standalone-Editor **v0.1.0** wurde am 26.11.2026 funktional mit einer realen TB-3 abgenommen. Das fertige Windows-Paket `TB3-Standalone-Editor-0.1.0-3de45ba.zip` ist derzeit noch nicht öffentlich als Release bereitgestellt.

Sobald das ZIP dort verfügbar ist: herunterladen, vollständig entpacken und `TB-3 Standalone Editor.exe` starten. Der Ordner `PatternLab` muss neben der EXE bleiben. Zum Ausführen des fertigen Pakets sind weder CMake noch Visual Studio erforderlich.

## Besonderer Dank / Special thanks

Ein besonderer Dank gilt **JC ([Dope Robot](https://www.doperobot.com/tb3.html))** für seine grundlegende Reverse-Engineering-Arbeit an der Roland TB-3 und die Veröffentlichung der *Unofficial TB-3 MIDI Sysex Implementation*. Seine Vorarbeit hat die Implementierung der erweiterten LFO- und VCF-Funktionen ermöglicht.

Special thanks to **JC (Dope Robot)** for his pioneering reverse-engineering work on the Roland TB-3 and for sharing his unofficial SysEx implementation with the community. His work made the editor's extended LFO and VCF features possible.

## Funktionsumfang

- Bearbeitung von Performance-, Sound- und Effects-Parametern über MIDI und Roland SysEx
- direkte Verbindung mit der TB-3 über USB oder einen bidirektionalen MIDI-Pfad
- Patch-Library sowie explizites Senden und Empfangen ohne automatische Writes beim Laden
- kontrollierter globaler Transport für TB-3-Sequencer, Pattern A oder Pattern B
- integriertes Acid Pattern Laboratory mit Generator, A/B-Kandidaten, Mutation, History, Undo/Redo und unabhängigem Step-Editor
- Bearbeitung von Gate/Tie/Rest, Pitch, Oktave, Accent, Slide, Rotate, Transpose und Last Step
- atomare Pattern-Projektpersistenz einschließlich Quelle A, Kandidat B, Tempo und Generatorparameter
- optionale, anwenderseitige Diagnosefunktionen über `--diagnostics`
- vorhandene VST3-Grundlagen mit host-neutraler Parameter-API und JUCE-Adapter

Nicht implementiert sind Program Change, Pattern-/Tone-Wechsel, Factory Reset sowie Firmware-/Bootloader-Kommandos. Der Editor schreibt nicht in die Pattern-Speicher der TB-3.

## Unterstützte Hardware und Systemvoraussetzungen

Unterstützt wird ausschließlich die **Roland AIRA TB-3 von 2014**, nicht TB-03, TB-303 oder Software-/Plug-Out-Varianten.

Der abgenommene Standalone-Build läuft unter **Windows 10/11 x64**. Für die integrierte Pattern-Lab-Ansicht wird die Microsoft Edge WebView2 Runtime benötigt; sie ist auf aktuellen Windows-Systemen in der Regel bereits installiert. Andere Betriebssysteme sind derzeit nicht als unterstützte Zielplattformen abgenommen.

## Installation und Bedienung

1. Den vollständigen Standalone-Paketordner an einen lokalen Ort entpacken.
2. `TB-3 Standalone Editor.exe` starten. Der Ordner `PatternLab` muss neben der EXE bleiben.
3. TB-3 per USB verbinden oder einen bidirektionalen MIDI-Ein- und -Ausgang wählen.
4. Im Device-Bereich die gewünschten Ports auswählen, verbinden und die bestätigte TB-3-Identity abwarten.
5. Patches und Pattern-Projekte über die jeweiligen Editorfunktionen speichern.

Für eine gezielte Anwenderdiagnose wird dieselbe EXE mit folgendem Parameter gestartet:

```powershell
& ".\TB-3 Standalone Editor.exe" --diagnostics
```

Der Diagnosemodus gilt nur für den laufenden Prozess. Diagnosedateien werden im Anwendungsdatenordner geschrieben, standardmäßig `%APPDATA%\TB3Editor`; `TB3EDITOR_DATA_DIR` kann einen anderen Ordner festlegen.

### MIDI, USB und Clock Source AUTO

- Für SysEx und Parameteränderungen wird ein bidirektionaler MIDI-Pfad benötigt.
- Für die Tempoführung des internen TB-3-Sequencers muss am Gerät **MIDI Clock Source = AUTO** eingestellt sein. Bei `INTERNAL` ignoriert die TB-3 die externe Tempoführung.
- Der Editor sendet nach einem bewussten Start MIDI Start (`FA`) und MIDI Clock (`F8`) mit 24 PPQN. Stop sendet MIDI Stop (`FC`) und beendet die Clock.
- Es darf nur eine aktive Clock-Quelle auf dem gewählten MIDI-Pfad geben. Eingehende Clock wird nicht zurückgekoppelt.
- Da die TB-3 ihren Wiedergabezustand nicht rückbestätigt, zeigt der Editor nach dem Start ausdrücklich einen gesendeten, aber unbestätigten Start an.
- Stop, Panic, Disconnect und reguläres Shutdown beenden kontrollierte Wiedergabe und Noten ohne automatischen Neustart nach einem Reconnect.

## Acid Pattern Laboratory

Das Acid Pattern Laboratory ist vollständig in den Standalone-Editor integriert. Das fertige, offline ausgelieferte Pattern-Generator-V5-Bundle liegt versioniert unter `assets/pattern-lab/`; Herkunft und SHA-256-Prüfsummen stehen in [assets/pattern-lab/BUNDLE.md](assets/pattern-lab/BUNDLE.md). Das separate Generator-Repository ist weder eine Build- noch eine Laufzeitabhängigkeit.

Quelle A und Kandidat B besitzen getrennte Bearbeitungs- und Undo/Redo-Zustände. Locks schützen Layer vor automatischer Mutation, nicht vor manueller Bearbeitung. Der globale Transport bleibt beim Wechsel der Editor-Sections aktiv. Ein Wechsel zwischen A und B erfolgt an der nächsten Loop-Grenze; ein Wechsel von oder zur TB-3 verlangt nach einem kontrollierten Stop einen erneuten bewussten Start.

## Build-Voraussetzungen und Release-Build

- Windows 10/11 x64
- CMake 3.22 oder neuer
- Visual Studio 2019 Build Tools oder neuer mit C++20- und Windows-SDK-Unterstützung
- Netzwerkzugriff beim ersten Konfigurieren für die öffentlich beziehbaren, fest gepinnten Abhängigkeiten JUCE 9.0.2 und Microsoft WebView2 SDK 1.0.3485.44

Ein frischer Release-Build einschließlich der vorhandenen VST3-Grundlagen:

```powershell
cmake -S . -B build/full -G "Visual Studio 16 2019" -A x64 -DCMAKE_BUILD_TYPE=Release
cmake --build build/full --config Release --parallel 4
ctest --test-dir build/full -C Release --output-on-failure
```

Bei einem neueren installierten Visual-Studio-Generator kann `-G` entsprechend angepasst oder bei nur einem installierten Generator weggelassen werden. Für einen reinen Standalone-Build kann `-DTB3_BUILD_VST3=OFF` gesetzt werden.

JUCE kann alternativ über `JUCE_DIR` bereitgestellt werden. Ein bereits entpacktes WebView2-NuGet-Paket kann über `TB3_WEBVIEW2_PACKAGE_LOCATION` angegeben werden; andernfalls lädt CMake das hash-geprüfte Paket aus dem öffentlichen NuGet-Repository. Weitere Details stehen in [docs/build.md](docs/build.md), die Testübersicht in [docs/testing.md](docs/testing.md).

## Entwicklungsstand und Standalone-Abnahme

**STANDALONE U1/U2: FUNCTIONAL ACCEPTANCE PASS**

Die finale manuelle Standalone-Nachabnahme fand am 26.11.2026 mit dem Release-Build `3de45babe949c77eedd865426b9ebec344a2a4e7` statt. Start/Stop, Live-Tempo, Wechsel zwischen Hardware- und Software-Sequencer, Panic sowie Disconnect/Reconnect wurden mit einer realen TB-3 über USB und Clock Source `AUTO` abgenommen. Die produktiven Editor- und Pattern-Lab-Dateien sind bei der Repository-Trennung unverändert übernommen worden; die frühere Hardwareabnahme bleibt daher gültig und wurde nicht wiederholt.

Das unveränderte Abnahmepaket heißt `TB3-Standalone-Editor-0.1.0-3de45ba.zip`. Details und Grenzen dokumentiert [docs/U2_MANUELLE_ABNAHME.md](docs/U2_MANUELLE_ABNAHME.md). Eine bekannte Verzögerung der Titelleiste bleibt als nicht abnahmeblockierender UI-Restpunkt offen.

Die nächste Produktphase ist die Weiterentwicklung und Produktivierung des **VST3-Plugins**. Die vorhandenen Adapter, Targets und Softwaretests sind die Grundlage; der abgenommene Standalone-Funktionsumfang wird dadurch nicht ersetzt.

## Dokumentation und Lizenz

- [Architektur](docs/architecture.md), [State-Modell](docs/state-model.md) und [Protokoll](docs/protocol.md)
- [Parameter-Map](PARAMETER-MAP.md) und [SysEx-Map](SYSEX-MAP.md)
- [Quellen und Attributionen](REFERENCES.md)
- [Drittanbieterhinweise](THIRD_PARTY_NOTICES.md)

Der TB-3 Editor einschließlich Standalone-Anwendung, VST3-Grundlagen und Pattern Lab wird unter der **GNU Affero General Public License, Version 3 (AGPLv3)** weitergegeben. Die bisherige Lizenzentscheidung bleibt unverändert. Volltext: [LICENSE.md](LICENSE.md).

Copyright (C) 2026 AndyPost. Dieses Programm wird ohne jede Gewährleistung bereitgestellt; siehe `LICENSE.md`, Abschnitte 15 und 16. Roland und TB-3 sind Marken der jeweiligen Inhaber; dieses Projekt wird nicht von Roland herausgegeben oder unterstützt.
