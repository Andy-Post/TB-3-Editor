# Architektur des Standalone-Editors

Stand: 28.11.2026, Version 0.3.0

Der öffentliche Quellbaum enthält ausschließlich die Standalone-Anwendung und ihren gemeinsam genutzten Produktkern.

## Ebenen

1. `tb3_core` ist C++20 ohne JUCE und enthält State, offizielle TB-3-Protocol Map, Codec, Engine, Library, Patternverarbeitung und produktbezogene Diagnose.
2. `IMidiTransport` ist geräteneutral. `FakeMidiTransport` ist deterministisch; `JuceMidiTransport` implementiert direkten MIDI-Zugriff. Der Offline-Modus sperrt reale Enumeration, Port-Opens und Sends.
3. `tb3::protocol` dekodiert Roland SysEx und klassifiziert eingehendes MIDI als Clock/Realtime, CC, Note oder SysEx. `ParameterRegistry` beschreibt technische Fakten und evidenzbasierte Live-/Stored-Endpoints; `PresentationSchema` beschreibt Performance/Sound/Effects und Control-Typen.
4. `TB3Editor` ist die JUCE-9-Standalone-Anwendung. `PatternLabController` besitzt native A/B-Patterns und Wiedergabe; die WebView stellt das lokal gebündelte Pattern Lab über die Bridge dar.

Transport öffnet Ports und bewegt Bytes. Device Protocol kodiert/dekodiert und routet MIDI. `StateStore` hält Werte, Herkunft und Synchronisationswissen; `Tb3Engine` entscheidet über Read/Write/Verify, Pending Requests, Timeouts und Konflikte. Die UI verwendet semantische Operationen und keine SysEx-Adressen außerhalb des Expertenmodus.

## Sichere Reads und Writes

Connect, Initial Read und Reconnect senden nur Identity/RQ1. Preset Load sendet nichts. `Receive` verwendet denselben offiziellen Initial-Read-Pfad wie `Read all readable` und speichert erst nach erfolgreichem Abschluss genau einen Library-Patch mit neuer unabhängiger `patch-…`-ID. Nach dem Read folgt ein einzelner RQ1 für das EFFECT-Ziel (optionales Preset-Feld). Unvollständige Reads oder Verbindungsverlust erzeugen weder Patch noch Erfolgsmeldung.

Während Pattern-Playback sind Receive, Read all readable und manuelle allgemeine Block-Reads gesperrt. Davon ausgenommen ist ausschließlich `RequestKind::VerifyBlock` nach einem bewusst freigegebenen Einzelwrite. Der direkte Pattern-SysEx-Pfad verwendet `PatternRead`/`PatternVerify`, bestätigte Identity und Zielslot sowie vollständiges Read-before-write und Live-Verify. Die dauerhafte Speicherung folgt dem dokumentierten REALTIME-REC-/Kaltstart-Ablauf; Live-Verify allein ist keine Persistenzaussage. Disconnect und Shutdown erzeugen kein Replay nach Reconnect.

## Lokale Dateipfade

`PatternStore` trennt die A/B-Recovery (`tb3-pattern-project` Version 2 in `current/previous.tb3pattern`) von benannten Einzel-Pattern-Dateien (`tb3-pattern` Version 1). Letztere enthalten genau ein vollständiges DTO samt kompatiblen unbekannten Feldern und Herkunftsslot. `PatternLabController::saveNamedPattern` schreibt atomar ohne Pattern-/Playback-Mutation; neue Dateien verwenden einen atomaren No-Clobber-Commit, der auch ein erst während des Schreibens entstandenes Ziel ablehnt. Die für Recovery reservierten `current/previous.tb3pattern`-Pfade sind auch mit Replace-Freigabe gesperrt. `loadNamedPattern` validiert und speichert den neuen Arbeitsstand, bevor nur das ausdrücklich gewählte A oder B ersetzt und an die WebView übergeben wird. Die Dateizuordnung ist sitzungsbezogen. Die UI bestätigt Datei-Replace und das Ersetzen eines belegten Arbeitsbereichs getrennt; kein Pfad ruft Engine- oder Transport-Sends auf.

Die Step-Anleitung und der PRM-Export sind getrennt. Die Anleitung validiert das aktuelle A/B und schreibt ohne Backup nur eine Markdown-Datei. Der PRM-Export validiert alle 64 Backup-Dateien samt Hashes, Zielslot und neuem leerem Ausgabeordner, erhält die geprüfte Zielvorlage und schreibt nur PRM und Manifest. Beide Pfade besitzen keine MIDI-Ausgabe.

Die Library trennt markierten `LibraryEntry`, Arbeitsreferenz und lokalen Engine-Arbeitszustand. Neue Dateien erhalten namensunabhängige IDs und werden no-clobber atomar angelegt. Replace verlangt den erwarteten Digest, sichert Originalbytes unter `Library/Trash` und prüft den Digest unmittelbar vor dem atomaren Commit erneut. Metadatenupdates erhalten das übrige JSON-Dokument; Papierkorb und Restore bewegen Originalbytes. Diese Dateiaktionen besitzen keinen MIDI-Transport.

## Threading

JUCE empfängt MIDI auf dem Gerätecallback. Der Core ist über den synchronisierten `StateStore` thread-sicher; die UI liest Snapshots über einen Timer. Gerätekommunikation blockiert den UI-Thread nicht. Timeouts und das 250-ms-Ruhefenster sind benannte `TimingPolicy`-Werte. Der native PatternPlayer gehört dem Controller und läuft unabhängig von Tab-Sichtbarkeit oder WebView-Neuaufbau.

## Externe MIDI Clock und Portabilität (UX-007)

`ExternalClock` (Core, reines C++20 ohne MIDI-API) wertet die Bytes aus; `app/ClockInputPort.h` öffnet ausschließlich über `juce::MidiInput` einen Eingang; der Controller folgt oder leitet über `IMidiTransport` weiter. Physische und virtuelle Ports (IAC, loopMIDI) erscheinen gleich in der JUCE-Enumeration und werden gleich behandelt. Es gibt keinen betriebssystemspezifischen Code und keine Abhängigkeit von loopMIDI. Betriebssystemwerkzeuge liegen getrennt unter `tools/` (`ux007_clock_probe.ps1` ist nur Windows-Diagnose und wird weder gebaut noch ausgeliefert); der Port-Check `tb3_main_component_tests --clock-port` nutzt nur JUCE.

**macOS / Apple Silicon: nicht gebaut und nicht getestet.** Statisch geprüft ist nur der Clock-Code. Bekannte Lücke der Anwendung außerhalb von UX-007: Die Pattern-Lab-Oberfläche wird nur unter Windows (WebView2) gebaut (`CMakeLists.txt`, `if(WIN32 AND TB3_PATTERN_LAB_WEBVIEW)`); unter macOS fehlt damit der Pattern-Editor, bis ein WKWebView-Pfad umgesetzt ist. Zu prüfen mit einer macOS-Umgebung: Build mit Clang/arm64, IAC-Treiber als Clock-Quelle, Timer-Genauigkeit, Weiterleitung an die TB-3, Treiberlage der TB-3.

