# Tests

`tb3_core_tests` ist ohne Hardware deterministisch und prüft derzeit:

- dokumentierte Roland-Checksummen und bytegenaue RQ1-/DT1-Frames;
- Decode-Ablehnung bei Checksumme, Kürze, Adresse und unerwarteter Antwort;
- allgemeine und typabhängige EFX-Wertebereiche sowie Nibble-Pair-Kanonizität;
- getrennte, vollständige Protocol-/Presentation-Registries;
- UNKNOWN ohne Zahl;
- null Writes bei Connect, Reconnect und Preset Load;
- Write → WRITTEN → Verify → OBSERVED;
- Verify-Konflikt mit gleichzeitig erhaltenem Intended A und Observed B;
- DT1-Echo-Unterdrückung; bestätigtes fehlendes CC-Echo wird nicht durch heuristische Filterung simuliert;
- CC-Send auf dem real bestätigten Kanal 2 bleibt `WRITTEN`, bis eine echte Eingangsnachricht `OBSERVED/LIVE` erzeugt;
- gleiche eingehende CC-Werte werden nach einem Write nicht irrtümlich als Echo verworfen;
- MIDI Clock, Notes und CCs auf dem falschen Kanal verändern keinen Parameter-State;
- Controller-RQ1-artige DT1-Daten werden wegen fehlender semantischer Lesbarkeit nicht als State übernommen;
- Live-/Stored-Endpoints behalten per Richtung `AVAILABLE`, `UNAVAILABLE` und `UNTESTED`, insbesondere ohne Ableitung ungetesteter CC-Outputs oder DT1-Writes;
- alle sechs real bestätigten Performance-Inbound-Mappings erzeugen den richtigen Parameterwert mit `DEVICE_CC + OBSERVED/LIVE`;
- alle sechs bestätigten Performance-Controls sowie Tuning und Scatter Type/Depth passieren das Outbound-Gate, senden den jeweils gemappten Kanal-2-CC und bleiben ohne Geräteantwort `WRITTEN`;
- weiterhin ungetestete CC-Funktionen wie Modulation und Expression werden vor Transport und State-Mutation blockiert und geloggt;
- ENV MOD X/Y bleiben unabhängig aktualisierbar und sind im PresentationSchema als Dimensionen desselben logischen XY-Controls markiert;
- Disconnect/Pending/Reconnect ohne Auto-Send;
- abgebrochene Mehrblockübertragung;
- begrenzte Read-Timeout-Retries;
- Patch-JSON-Roundtrip und Working-State-Autosave;
- Capability-Default `UNTESTED`.
- Der Port-Hold-Runner meldet Input-/Output-Openfehler getrennt, hält geöffnete Ports kontrolliert und schließt sie wieder.
- Der passive Port-Hold sendet keine MIDI-Daten; der optionale Probe sendet ausschließlich einen Universal Identity Request und unterscheidet fehlende von gültiger TB-3-Antwort.
- Das kanonische Harness-Result serialisiert `PASS`, `FAIL`, `SKIP`, `UNTESTED` und `ERROR` als getrennte Zustände.
- JSON wird mit einem hardwarefreien Syntaxparser geprüft; Pflichtfelder und Statuswerte bleiben vorhanden und ANSI-frei.
- Jede JSONL-Eventzeile wird einzeln auf gültige JSON-Syntax geprüft; Start, mehrere Steps, MIDI und Abschluss bleiben getrennt.
- Text-, JSON- und JSONL-Formatter verändern das zugrunde liegende Result weder inhaltlich noch im Status.
- Port-Hold-Adapter erhalten getrennte IN-/OUT-Fehlercodes; Identity-Erfolg, Timeout und technischer Sendefehler bleiben strukturell verschieden.
- `T1.port-ownership` bleibt in allen softwarebasierten Adapter-/Formattertests `UNTESTED` mit `physical multi-host ownership test pending`.
- Dekodierung des real gemessenen TB-3 Identity Reply ohne erfundene Firmware.
- Getrennte Capabilities für Controller-RQ1-Antwortpräsenz und semantische Live-State-Lesbarkeit.
- Übernahme der datierten realen Hardwarebefunde ohne Ableitung ungetesteter T2-/DT1-Fähigkeiten.
- Per-Controller-T2-Capabilities verhindern, dass bestätigte Cutoff-/Resonance-/Accent-/Effect-/ENV-MOD-/Tuning-/Scatter-Befunde pauschal auf andere CCs übertragen werden.
- Die sechs realen Performance-Nicht-Echo-Befunde sowie die separaten Tuning- und Scatter-Nicht-Echo-Befunde lassen das aggregierte Echo-Ergebnis für andere, nicht getestete CC-Funktionen weiterhin `UNTESTED`.
- Reale Host→Device- und Non-Echo-Evidenz wird für alle sechs Performance-Controls, Tuning und Scatter Type/Depth separat gespeichert; beide Output-Ports sind nur für Cutoff und Effect belegt, Tuning und Scatter nur für Output `TB-3`.
- Fehlendes Echo darf eine bestätigte Gerätewirkung nicht in `UNAVAILABLE` umdeuten.
- Der sichere CC-Test-Runner sendet im Fake exakt Kanal, Controller, Wertesequenz und abschließenden Restore-Wert; zwei Capture-Inputs werden gleichzeitig ausgewertet.
- Echo wird pro Input nur aus passenden, nach dem jeweiligen Send beobachteten CC-Nachrichten abgeleitet; Clock, Notes, fremde CCs und anderer Traffic erzeugen kein falsches Echo.
- `user-supplied` und ein semantisch validierter `readable-initial` erlauben den Fake-Lauf; `no-safe-restore` sowie ein nicht lesbarer Ausgangswert verweigern ihn vor jedem Write.
- `written-test-baseline` sendet im Fake Baseline → Testwerte → Baseline, kennzeichnet die Baseline nur als `WRITTEN` und behauptet weder einen bekannten noch einen wiederhergestellten Originalzustand.
- Ein fehlender Baseline-Wert verweigert den Baseline-Lauf vor Portöffnung und Write.
- Der Test-Runner mutiert keine Hardware-Capability. Tuning/CC 104 wird ausschließlich aufgrund des separat berichteten akustischen Hardwarebefunds freigeschaltet, nicht aufgrund erfolgreicher Fake-Abläufe oder des MIDI-Writes allein.

Fake-Ergebnisse sind ausschließlich Softwaretests. Sie werden nie in den Hardware-Capability-Report übernommen.

Manuelle UI-Abnahme: Größen 1280+, 900–1279 und 720×480 prüfen; UNKNOWN muss `–` ohne Zeiger zeigen, jedes Control besitzt eine Trust Line, Status- und Produktakzentfarben bleiben getrennt. Device/Diagnostics muss ohne Gerät bedienbar bleiben.

`tb3_pattern_core_tests` prüft hardwarefrei außerdem die E3-Neufassung auf Engine-Ebene: Receive/Read-all und manuelle allgemeine Reads bleiben während Playback ohne neue RQ1-Ausgabe gesperrt; zwei bewusste Decay-DT1 (Änderung und Restore) erzeugen anschließend genau den zugehörigen Verify-RQ1, ohne Playback zu unterbrechen. Weitere Fälle sichern Stop/Panic, Disconnect ohne Replay, Shutdown ohne hängende Note und das Verbot von Pattern-Memory-Writes.

`tb3_pattern_lab_tests` prüft mit geskripteter WebView-Gegenseite, dass Playback bei verborgenem Tab weiterläuft und bei der Rückkehr `playing=true` gemeldet wird. Fünf WebView-Neuaufbauten während laufender Wiedergabe behalten genau einen Listener, den aktuellen nativen Zustand und keine hängende Note. Der gemischte Test mit realer `AsyncMidiSender`-Queue deckt Editor-CC, Disconnect mit wartender Queue und fehlendes Replay ab.

`tb3_main_component_tests` prüft die echte Oberfläche mit injiziertem Fake-Transport: globales Stop/Panic auf Sound/Effects/Device/Library/Performance, Sperren für Receive/Read-all/Send, Weiterlauf und Rückkehr zum Pattern Lab. Im Diagnosemodus wird das Session-Log während Playback nicht geschrieben und nach Stop wieder automatisch aktualisiert; Normalmodus und Shutdown-Flush bleiben separat abgesichert.

S2 ergänzt den produktiven Normalmodus: Inspector und „Send my value again“ sind in allen Ansichten und Breitenklassen unsichtbar und ohne reservierte Fläche; die Inhalte reichen bis zum rechten Inhaltsrand. Der Diagnosemodus behält den vollständigen Inspector und die explizite Playback-Freigabe. Im Normalmodus startet erst die bewusste Play-Aktion mit gültigem Pattern und bestätigter Identity, ohne zusätzlichen Schalter. Ohne Identity bleiben Play und Ausgabe gesperrt. Stop zieht die aktionsbezogene Freigabe zurück; lokale und globale Transportzustände bleiben synchron. Pattern Lab enthält keine lokale Panic-Taste und keine doppelte WebView-Play-/Stop-Taste. `tb3_pattern_lab_tests` prüft außerdem Normalmodus-Reconnect ausschließlich mit dem bestehenden Aufräum-CC123, ohne Note-On-Replay, automatischen Neustart oder dauerhafte Freigabe. Der native WebView2-Selbsttest prüft die fehlende doppelte Transporttaste im tatsächlich ausgelieferten Bundle.

S3 prüft die tatsächlich ausgegebenen MIDI-Noten für die PatternLab-Hörauswahl. `savePattern` hält die persistierte Quelle A und das additive `playbackPattern`/`slot` getrennt; Mutation, Nuance Explorer, Tab, KEEP und History müssen dadurch am nativen Fake-Transport ihre jeweils deterministische Notenfolge erzeugen. Der Wechsel ersetzt bereits vorgeplante Note-Ons des nächsten alten Loops, ohne Note-Offs klingender Noten zu verwerfen. Weitere Fälle sichern Play nach History-Auswahl bei gestoppter Wiedergabe, getrennte Wiederherstellung von Quelle und Kandidat nach WebView-Neuaufbau sowie die Ablehnung ungültiger Wiedergabe-DTOs und Slots. Die Generator-Tests `tests/bridge/playback.test.ts` prüfen dieselbe A/B-Zuordnung vor der Bridge-Übergabe.

Die Standalone-UI-Regression prüft außerdem die feinere Reglerbedienung: `127 -> 126 -> 127` mit kleinen Bewegungen, keine Wertsprünge an der Klickschwelle oder beim Shift-Wechsel, Fine-Adjust und Begrenzung; das Mausrad scrollt weiterhin. Sound fasst Saw, Square, White Noise und Pink Noise als unabhängig bedienbare Switch-/Level-Paare mit zwei Trust-Linien zusammen. Das Extended-Safety-Panel liegt in Sound. Effects beginnt Distortion, EFX1 und EFX2 jeweils in einer neuen Gruppenzeile, zeigt dokumentierte Typnamen und blendet nur tatsächlich unbenutzte Slots ohne Platzhalter aus; unbekannte Typen und die Rohwerte bleiben erhalten.

`tb3_ui_tests` prüft für den globalen Standalone-Button `Receive` hardwarefrei mit `FakeMidiTransport`:

- Receive startet nicht ohne Verbindung und nicht während eines laufenden Reads (Connect-Read, eigener Read);
- Receive führt genau einmal den `Read all readable`-Pfad aus und sendet ausschließlich dessen offizielle RQ1-Frames, keine Writes;
- der Library-Patch `received-…` entsteht erst nach abgeschlossenem Read und genau einmal;
- unvollständiger Read (Timeout) und Verbindungsverlust speichern keinen Patch und melden keinen Erfolg;
- `Read all readable` bleibt danach unverändert nutzbar.
