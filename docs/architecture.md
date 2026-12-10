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

Die Step-Anleitung und der PRM-Export sind getrennt. Die Anleitung validiert das aktuelle A/B und schreibt ohne Backup nur eine Markdown-Datei. Der PRM-Export validiert alle 64 Backup-Dateien samt Hashes, Zielslot und neuem leerem Ausgabeordner, erhält die geprüfte Zielvorlage und schreibt nur PRM und Manifest. Beide Pfade besitzen keine MIDI-Ausgabe.

Die Library trennt markierten `LibraryEntry`, Arbeitsreferenz und lokalen Engine-Arbeitszustand. Neue Dateien erhalten namensunabhängige IDs und werden no-clobber atomar angelegt. Replace verlangt den erwarteten Digest, sichert Originalbytes unter `Library/Trash` und prüft den Digest unmittelbar vor dem atomaren Commit erneut. Metadatenupdates erhalten das übrige JSON-Dokument; Papierkorb und Restore bewegen Originalbytes. Diese Dateiaktionen besitzen keinen MIDI-Transport.

## Threading

JUCE empfängt MIDI auf dem Gerätecallback. Der Core ist über den synchronisierten `StateStore` thread-sicher; die UI liest Snapshots über einen Timer. Gerätekommunikation blockiert den UI-Thread nicht. Timeouts und das 250-ms-Ruhefenster sind benannte `TimingPolicy`-Werte. Der native PatternPlayer gehört dem Controller und läuft unabhängig von Tab-Sichtbarkeit oder WebView-Neuaufbau.
