# Architektur

Stand: 21.09.2026

Der MVP ist vertikal in vier Ebenen geschnitten:

1. `tb3_core` ist C++20 ohne JUCE. Er enthält State, offizielle TB-3-Protocol Map, Codec, Engine, Library und Diagnostics.
2. `IMidiTransport` ist geräteneutral. `FakeMidiTransport` ist deterministisch; `JuceMidiTransport` implementiert direkten MIDI-Zugriff. Ein späterer Host-Transport kann dieselbe Schnittstelle implementieren.
3. `tb3::protocol` dekodiert Roland SysEx und klassifiziert eingehendes MIDI früh als Clock/Realtime, CC, Note, SysEx oder sonstige Diagnose. `ParameterRegistry` beschreibt technische Fakten und evidenzbasierte Live-/Stored-Endpoints. `PresentationSchema` beschreibt ausschließlich Performance/Sound/Effects, Reihenfolge und Control-Typ. Die UX folgt nicht der SysEx-Speicherstruktur.
4. `TB3Editor` ist die JUCE-9-Standalone-Referenz. Die UI enthält keine CC-Nummern oder SysEx-Adressen außerhalb des Expertenmodus.

Die Verantwortungen bleiben getrennt: Transport öffnet Ports und bewegt Bytes; Device Protocol kodiert/dekodiert und routet MIDI; Parameter Model hält Identität, Wertebereiche, Endpoints und Capability-Status; `StateStore` hält Werte, Herkunft und Synchronisationswissen; `Tb3Engine` entscheidet über Read/Write/Verify, Pending Requests, Timeout und Konflikte. Die UI ruft ausschließlich semantische Operationen wie `userSet(parameter, value)` auf.

Im Normalbetrieb öffnet eine Engine genau einen kanonischen Input und einen kanonischen Output. Beide sind unabhängig wählbar. Dass `TB-3` und `TB-3 CTRL` in den bisherigen Tests dieselben relevanten Eingangsnachrichten lieferten, ist Hardwareevidenz, aber kein Grund für parallele Doppelverarbeitung; die Portnamen sind nicht im State- oder Parametermodell verankert.

## Performance-Pfad

Inbound läuft ohne UI-Protokollwissen über `MIDI bytes → MidiMessageRouter → LiveControlEndpoint(channel, CC) → DEVICE_CC(parameter, value) → StateStore OBSERVED/LIVE → Presentation/UI refresh`. Das gilt für Cutoff, Resonance, Accent, Effect und beide ENV-MOD-Achsen. Ein `DEVICE_CC` enthält absichtlich keine Aussage darüber, ob Pattern, Automation oder ein physischer Regler die Nachricht erzeugt hat.

Outbound läuft über `UI intent → Tb3Engine::userSet → LiveControlEndpoint.hostToDevice → CC encode/send → StateStore WRITTEN`. Nur `AVAILABLE` passiert das Gate. Nach den realen Gates vom 16.–17.09.2026 gilt dies für Cutoff, Resonance, Accent, Effect, ENV MOD X/Y, Tuning/CC 104, Scatter Type/CC 68 und Scatter Depth/CC 69. Tuning und Scatter wurden nur Host→Device über Output `TB-3` bestätigt; daraus folgt keine Hardware→App-Fähigkeit. Insbesondere bleibt die physische Scatter-Zuordnung `UNAVAILABLE`. `UNTESTED` und `UNAVAILABLE` erzeugen weder Transportausgabe noch State-Mutation und werden diagnostisch protokolliert; das betrifft weiterhin andere nicht bestätigte CC-Funktionen. Die UI fragt dieselbe semantische Freigabe ab; CC-Nummer und Kanal bleiben außerhalb der UI.

Clock/Realtime und Notes enden nach semantischer Diagnose im Routerpfad und erreichen den Parameter-State nicht.

Der Shared-Unterbau kennt keine Patch-, Synth-, Cutoff- oder TB-3-Semantik: `studio::midi`, `studio::core` und `studio::diagnostics` verwenden generische IDs. Auch `CapabilityReport` ist leer und generisch; erst `initializeTb3Capabilities` registriert T1–T4 in der TB-3-Domain. TB-3-spezifische Begriffe liegen in `tb3::protocol`, `tb3::engine`, `tb3::library` und der App-Präsentation.

## Ownership

Connect, Initial Read und Reconnect senden nur Identity/RQ1. Preset Load sendet gar nichts. Der globale Standalone-Button `Receive` startet genau einmal denselben Initial-Read-Pfad wie `Read all readable` (`Tb3Engine::startInitialRead`, ausschließlich die offiziellen RQ1-Blöcke), wartet dessen Abschluss ab und speichert erst danach genau einen Library-Patch `received-…` aus dem frisch gelesenen Zustand; er sendet keine CC-Abfragen und keine Writes. Während eines laufenden Reads startet Receive nicht. Bei unvollständigem Read oder Verbindungsverlust wird kein Patch gespeichert und kein Erfolg gemeldet. Nur per CC lesbare Performance-Werte dürfen dabei `UNKNOWN` bleiben. CC/DT1 entstehen nur durch direkte Control-Bedienung, `Send`, `Send my value again` oder einen ausdrücklich freigeschalteten Diagnoselauf. Reads dürfen begrenzt wiederholt werden; Writes nie.

Während Pattern-Playback sind Receive, Read all readable und manuelle allgemeine Block-Reads gesperrt. Davon ausgenommen ist ausschließlich `RequestKind::VerifyBlock` nach einem bereits freigegebenen, bewusst ausgelösten Einzelwrite. Der eine native `PatternPlayer` gehört dem Pattern-Lab-Controller, nicht der Sichtbarkeit des Tabs; der Controller-Tick läuft auch bei verborgenem WebView weiter. Tabwechsel und WebView-Neuaufbau verändern den Player nicht. Die globalen Stop/Panic-Tasten und die Pattern-Lab-Tasten rufen denselben Controller auf. Disconnect und Shutdown bleiben explizite Lifecycle-Eingriffe; nach Reconnect erfolgt kein Replay.

## Diagnose-Result-Schicht

Auswertbare Diagnoseläufe folgen dem Fluss `Runner → HarnessRunResult → Formatter`. `HarnessRunResult` ist das kanonische, formatterunabhängige Laufmodell. Es enthält Schema-Version, Run-ID, UTC-Zeit, Harness-Version, Command, Dauer und Gesamtstatus sowie optionale Port-, Identity-, Step- und MIDI-Diagnostik. Strukturierte Fehler besitzen einen stabilen Code und eine lesbare Meldung. Die Formatter für Text, JSON und JSONL lesen ausschließlich dieses Modell und verändern es nicht.

Die fünf Laufstatus sind eigenständig und werden nicht auf Boolean reduziert:

- `PASS`: ausgeführt und erfolgreich;
- `FAIL`: ausgeführt und fachlich fehlgeschlagen;
- `SKIP`: bewusst nicht ausgeführt;
- `UNTESTED`: erforderliche reale Prüfung ohne belastbare Aussage;
- `ERROR`: technische Durchführung gescheitert.

Bei der Aggregation dominiert `ERROR` vor `FAIL`, `UNTESTED`, `SKIP` und `PASS`. Daher kann ein technisch erfolgreicher `port-hold`- oder `gate-t1`-Lauf insgesamt `UNTESTED` sein: Der reale Schritt `T1.port-ownership` bleibt mit `reason = physical multi-host ownership test pending` offen. Fake-Runner und Serializer erzeugen keine Hardwareevidenz.

`schemaVersion = 1` bezeichnet das vollständige JSON-Laufschema. JSONL verwendet dieselbe Feldsemantik, zerlegt einen Lauf aber in eigenständig gültige Events: `run_start`, `available_port`, `port`, `identity`, `step`, `midi` und `run_complete`. Neue Hardwaretests ergänzen Runner und Adapter zum kanonischen Modell; sie implementieren keine eigene JSON- oder Console-Fachlogik.

## Threading

JUCE empfängt MIDI auf dem Gerätecallback. Der Core ist über den synchronisierten `StateStore` thread-sicher; die UI liest den Snapshot über einen Timer. Gerätekommunikation blockiert den UI-Thread nicht. Zeitouts und das 250-ms-Ruhefenster sind benannte `TimingPolicy`-Werte.

## Legacy-Wiederverwendung

Aus der Java-/Bitwig-Implementierung wurden die offizielle 48-Einträge-SysEx-Map, vier Blockgrenzen, Roland-Checksumme, Referenzframes und Parser-Negativfälle portiert. Lifecycle, State und UI wurden neu gebaut, weil das Legacy-Modell Intended/Observed/Conflict nicht erhalten konnte.
