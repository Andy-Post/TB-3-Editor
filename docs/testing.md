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

### UX-009 · EFFECT-Regler-Zuordnung

**Gerätelesung am 10.12.2026.** Auf dem USB-Port `TB-3` bestätigte ein Universal Identity Reply die angeschlossene TB-3. Zwei Leseanfragen für den gesamten Assign-Block und eine gezielte Anfrage für zwei Bytes lieferten übereinstimmend `04 05` (`0x45`). Der Soundname wurde am Gerät nicht abgelesen. In Dope Robots Tabelle und Originalpanel ist das Ziel Distortion Drive. Der Mitschnitt enthält nur Identity Request und RQ1 als Ausgangsnachrichten.

| Richtung | Rohframe |
|---|---|
| Host → TB-3, Block | `F0 41 10 00 00 7B 11 10 00 14 00 00 00 00 12 4A F7` |
| TB-3 → Host, Block (zweimal gleich) | `F0 41 10 00 00 7B 12 10 00 14 00 01 00 00 17 04 0A 04 05 03 08 03 0A 04 01 02 0F 00 64 1B F7` |
| Host → TB-3, zwei Bytes | `F0 41 10 00 00 7B 11 10 00 14 06 00 00 00 02 54 F7` |
| TB-3 → Host, zwei Bytes | `F0 41 10 00 00 7B 12 10 00 14 06 04 05 4D F7` |

**Softwareprüfung.** `tb3_core_tests` prüft diese Rohframes, Antwortvalidierung und Frist, den Wechsel auf eine zweite ID im Fake, die unveränderte Patch-Serialisierung sowie CC17 getrennt in beide Richtungen. `tb3_main_component_tests` betätigt den echten Performance-Button mit Fake-Transport und prüft Name, Quellenhinweis, unbekannte ID, Program Change und Trennen. Beide Testziele enthalten auch die Regression zu #1.

```powershell
cmake -S . -B build/public-v0.3.0
cmake --build build/public-v0.3.0 --config Release --parallel 1 -- /p:CL_MPCount=1 /p:MultiProcessorCompilation=false /nr:false
ctest --test-dir build/public-v0.3.0 -C Release --output-on-failure
python -B -m unittest discover -s tests -p bug001_probe_tests.py
```

**Ergebnis vom 10.12.2026.** Windows Release x64 aus `bd4d3335054a` gebaut und mit isoliertem Arbeitsverzeichnis gestartet. Alle 18 CTest-Fälle und 9 hardwarefreien Diagnose-Tests aus #1 bestanden. `tb3_r2_target_guard` und `tb3_r2_no_midi` scheiterten im ersten Lauf mit `Zugriff verweigert` bei `weakly_canonical` im Standard-Temp-Ordner. Der gezielte Wiederholungslauf bestand mit `TEMP` und `TMP` auf einem beschreibbaren Ordner im Workspace. Der inkrementelle Build lief 12 min 51 s mit einem MSBuild-Job und einem Compiler-Job. Die CTest-Läufe dauerten zusammen 13,4 s.

**Windows-Abnahmebuild.** `build/ux-009-acceptance/TB-3 Standalone Editor.exe`, neben dem zugehörigen `PatternLab`-Ordner. SHA-256 `c53ed4f45bb6fd16750721c113a764144ad058ba673613fdd462480d96b8f5ef`. Der Build ist ein lokales Abnahmeartefakt.

**Autorisierter Live-Schreibtest am 10.12.2026.** `tools/ux009_probe.py prepare` sicherte den gestoppten aktiven Sound über zwei identische Lesungen von 16 Blöcken, darunter die elf Dope-Robot-Soundblöcke, die vier offiziellen Soundblöcke und die MIDI-Einstellungen. Nach Prüfung des SHA-256 und erneuter Identity-/Pufferprüfung bestätigte der Gleichwert-Write auf `04 05` den Rückweg. Der gezielte DT1 `F0 41 10 00 00 7B 12 10 00 14 06 03 06 4D F7` setzte die ID auf `0x36` (VCF Cutoff). Block und Einzel-RQ1 bestätigten den Wechsel ausschließlich in den zwei Assign-Bytes. Der Restore mit `04 05` bestätigte anschließend alle 16 Blöcke bytegleich. Die Originaldatei (`9df1969176e61216934c88f691b704c8e424d63925e7ae52510992b0e44dad60`) und das JSONL-Protokoll liegen unter `build/ux-009-hardware/`. Dieser Lauf umfasste keinen User-Slot-Speichervorgang und keine Klangmessung.

**Matrix, Persistenz und Wiederherstellung am 10.12.2026.** Alle 18 geprüften Ziel-IDs ließen sich im aktiven Puffer setzen und per Blocklesung bestätigen. Beim anschließenden Speichern von U15 blieben die Testzuordnung `03 06` und ein geänderter VCF-Cutoff (`0C 07` statt `0B 0B`) im Slot. Nach ausdrücklicher Freigabe stellte `ux009_probe.py restore` ausschließlich diese zwei Differenzen her (DT1 `10 00 14 06` ← `04 05`, DT1 `10 00 0A 00` ← `0B 0B`). Alle 16 Blöcke waren im aktiven Puffer bytegleich zur Sicherung. Nach Speichern am Gerät und Neustart bestätigte `check-original` erneut 16/16 Blöcke (Protokolle unter `build/ux-009-hardware/`). Die Sicherung liegt unter `artifacts/ux-009-u15-original/`.

**Anwenderabnahme.** TB-3 verbinden, Performance öffnen und bei gestoppter Wiedergabe **EFFECT-Ziel lesen** klicken. Nach einem Soundwechsel erneut lesen. Die Abnahme verwendet zwei bestehende Sounds mit unterschiedlichen angezeigten IDs und protokolliert die Soundnummern und IDs. Für den geprüften Puffer mit `04 05` lautet die Anzeige Distortion Drive. Für weitere IDs gilt die Quellen- bzw. Unbekannt-Kennzeichnung. Im Diagnosemodus lässt sich die Geräteantwort anhand der obigen Rohframes kontrollieren. Für den Test reichen Lesen und Auswahl bestehender Sounds ohne ungesicherte Edits. Die Neuzuweisung ist mit **Ziel zuweisen** (Live-Edit, aktiver Puffer) möglich.

**Anwenderabnahme am 10.12.2026 (bestanden).** Mit dem Abnahmebuild (SHA-256 `DD9DCDA4851A096E8137D24C7B3824251C1139FE6B549300AEDD18DA41BDD5AB`) bestätigte der Anwender: Das EFFECT-Ziel wurde korrekt ausgelesen. VCF Cutoff ließ sich zuweisen, und der physische EFFECT-Regler veränderte danach tatsächlich den VCF Cutoff (Klangwirkung am Gerät belegt). Das ursprüngliche Ziel wurde erfolgreich wieder zugewiesen. Nach einem Soundwechsel las die App das zugehörige Ziel korrekt aus. Soundnummern und IDs wurden vom Anwender nicht einzeln mitgeteilt. **Preset-Integration:** Die Zuordnung ist optionales Preset-Feld. Hardwarefrei geprüft in `tb3_core_tests` (Codec, Rückwärtskompatibilität, strenge Dekodierung, Restore mit exakt einem Write über Vorab-Lesung und Blocklesung, kein Write bei älterem Preset, gleichem, unbenanntem oder unbekanntem Original-Ziel) und `tb3_ui_tests` (Receive liest genau einen zusätzlichen RQ1). Die Preset-Wiederherstellung nach Send ist im Client nicht erreichbar, solange der Gesamtpatch-Send gesperrt ist, und wurde am Gerät nicht ausgeführt. Der Nachweis ist dem bestehenden [Issue #5](https://github.com/Andy-Post/TB-3-Editor/issues/5) zugeordnet. Die Anwenderabnahme der EFFECT-Zuweisung selbst ist davon unabhängig bestanden. [Quellen und Schreibsperre](protocol.md#effect-regler-zuordnung-ux-009)

### BUG-001 · EFX 1 Tremolo Level

Der Core-Test verwendet `FakeMidiTransport) bei gestoppter Wiedergabe. Er prüft die exakten offiziellen Frames für BPM Sync, Shape, Depth und den auf Tremolo begrenzten Referenzpfad für Level. Ein gültiger Referenzwert ist Voraussetzung für den ersten Edit. Falsche Prüfsummen, unangeforderte Referenzantworten und überholte Rücklesungen übernehmen keinen Gerätewert. Der Test prüft den Erhalt von Level 64 nach einem offiziellen Readback von 0, das konsistente Receive-Patch, einen frischen Soll-/Ist-Konflikt, den Reconnect mit reinen Reads und die unveränderte Slot-9-Adresse für Chorus. Der MainComponent-Test prüft die Konfliktmeldung am Level-Regler und ihr Verschwinden nach einem passenden Readback.

#### Hardware-Abnahme vom 10.12.2026 · fehlgeschlagen

Der Capability-Export bestätigt Windows, die TB-3-Identität und Release-Build `4b9f3cc2e557`. Die dort aufgeführten historischen Capabilities wurden in dieser Session nicht neu gemessen. Die Auswertung des Raw-Logs bestätigt 203 Level-DT1 an `00 20 20 12` mit gültigem Frame, zwei kanonischen Nibbles, passendem Wert und gültiger Prüfsumme. Ein OUT-Eintrag belegt die Übergabe an den asynchronen MIDI-Transport. Eine Gerätewirkung muss separat beobachtet werden.

| Verify-RQ1 | Level-Writes davor | Letzter Sollwert | Rücklesung |
|---|---:|---:|---:|
| 10 | 55 | 73 | 0 |
| 11 | 54 | 79 | 0 |
| 12 | 57 | 73 | 0 |
| 13 | 36 | 48 | 0 |
| 14 | 1 | 49 | 0 |

Alle fünf RQ1 folgen im Log auf den zugehörigen letzten Write. Die fünf vollständigen 26-Byte-Antworten sind identisch mit der Ausgangsantwort auf Request 9. Der Block zeigt EFX 1 = Tremolo, Switch = On, Wellenform = Square, Phase = 0, Rate = 64, BPM Sync = Off, Shape = 100, Depth = 100, Pan Select = PAN und Level = 0. Im selben Mitschnitt werden die Typwechsel 1, 2, 3 und 4 erfolgreich zurückgelesen. Timeouts und verworfene ältere Verify-Antworten fehlen im Log. Der letzte Versuch belegt die Abweichung auch mit einem einzelnen Write zwischen zwei Rücklesungen.

```text
13:41:25 OUT  Level 49   F0 41 10 00 00 7B 12 00 20 20 12 03 01 2A F7
13:41:25 OUT  RQ1 #14    F0 41 10 00 00 7B 11 00 20 20 00 00 00 00 1A 26 F7
13:41:26 IN   DT1 #14    F0 41 10 00 00 7B 12 00 20 20 00 04 00 00 01 00 04 00 00 04 00 00 00 06 04 06 04 00 01 00 00 00 00 00 00 00 00 1E F7
```

Zuordnung der unveränderten Originalexporte per SHA-256:

- `session-log.txt`: `56bd946b34658de5a5a11580639541cdc295e72c37ca33590d48852f5dbefe97`
- `capability-report.txt`: `3007892c634d328d7eff7b046991111fa4752fd8d20e4df4f4675e9e007e4a3d`

#### Referenz und offene Ursachen

Roland dokumentiert Level als Slot 9 mit 0–100 und Pan Select als Slot 8 mit TRE = 0 und PAN = 1. Die Tabelle nennt keine Schreibabhängigkeit von Pan Select oder Switch. Switch war im fehlgeschlagenen Lauf bereits On. Für die damaligen Vergleichstests an BPM Sync, Shape und Depth gibt es den Befund in Issue #1. Die neue Session enthält für diese drei Slots keine Writes. [Roland MIDI Implementation, S. 2–3](https://static.roland.com/assets/media/pdf/TB-3_MI_1.pdf)

Dope Robot 2.21 verwendet im Originalpanel eine andere Endpoint-Familie. Die aktiven Ctrlr-Reglerformeln adressieren Level mit `10 00 10 20`, Switch mit `10 00 10 18` und Pan Select mit `10 00 10 1F`. BPM Sync, Shape und Depth verwenden dort `10 00 10 1C/1D/1E`. Level nutzt ein Datenbyte. Der EFX-1-Dump liest ab `10 00 10 00` 95 Bytes und der Parser liest Level bei Datenoffset `0x20` (Frame-Index 43). Die genannten Regler haben keinen Lua-Wert- oder Sende-Callback, der zwischen TRE und PAN umschaltet. Die dekomprimierte Datei wurde bytegleich zum lokalen Panel geprüft. Das Originalarchiv hat SHA-256 `65fe7f6a15b223dbe06451197026c8da44de346bd3cd3c6ca44b742709ed47c7`. Die Wirkung dieses Pfads und die Beziehung zum Roland-Block wurden im anschließenden Geräteversuch separat geprüft. [Dope-Robot-Panel 2.21](https://www.doperobot.com/TB-3%20Editor%202.21.bpanelz) · [Dope-Robot-SysEx-Tabelle 1.4.1](https://www.doperobot.com/TB-3%20Sysex%20Implementation%20v1.4.1%20by%20Dope%20Robot.txt)

#### Hardware-Folgeprüfung vom 10.12.2026 · widersprüchliche Ausgangswerte

Der lokale WinMM-Zugriff über **TB-3** bestätigte die Identity. Der USB-Audioeingang **IN (TB-3)** war sichtbar. Zwei Lesungen sicherten Patch (33 Bytes), Distortion (7), Roland EFX 1 (26), Roland EFX 2 (22), Dope Robot EFX 1 (95) und MIDI-Einstellungen (3) bytegleich. EFX 1 stand auf Bypass. Der offizielle Typ-DT1 an `00 20 20 00` aktivierte Tremolo. Im Dope-Robot-Block änderte sich nur das Typbyte.

Zwei Abfragen nach dem Typwechsel bestätigten in beiden Sichten Typ 4, Switch = On, Pan Select = PAN und Depth = 100. **Bereits vor jedem Level-Write** meldete die gültige Roland-Antwort Level **0** (`00 00` an Datenoffset `0x12/0x13`). Der gültige Dope-Robot-Dump meldete Level **100** (`64` an Datenoffset `0x20`). Die unterschiedlichen Zahlen belegen eine Abweichung zwischen den Gerätesichten. Sie bestimmen weder den hörbar wirksamen Wert noch einen bestätigten Restore-Wert für einen offiziellen Level-Write.

Der Messlauf stoppte an der Baseline-Sperre. Der einzige nachfolgende Write stellte Typ 0 wieder her. Alle sechs Blöcke waren anschließend bytegleich mit dem Original. Die beiden Typ-Writes waren die einzigen DT1-Ausgaben. Es gab keinen Level-, Switch-, Pan- oder Depth-Write und keine Audioaufnahme. Für den nachfolgenden autorisierten Versuch wurde ein separater Restore vorbereitet. [Issue #1](https://github.com/Andy-Post/TB-3-Editor/issues/1)

- `preparation-20261210-181442324.jsonl`, SHA-256 `0cd2788354ba23a991115c68f8e1c68b3721efea4d009da50ef17e5d4e5efc66`
- `live-20261210-181558041.jsonl`, SHA-256 `2cac5da121713efdef5df1f9053c3a548d18e7c85d63fae8113ca7fe6ccc1c91`

#### Hardware-Nachweis des Dope-Robot-Level-Pfads

Am 10.12.2026 bestätigte die Prüfung des Originalpanels 2.21 für den Regler eine Schrittweite von 1 im Bereich 0–100 und ein direktes 7-Bit-Datenbyte mit Roland-Prüfsumme. Der autorisierte Versuch nutzte einen temporären Tremolo-Klang mit Switch On und Pan Select PAN. Zwei Lesungen sicherten vor der ersten Änderung alle sechs Originalblöcke. Nach der bestätigten Typumschaltung wurden beide aktiven EFX-1-Sichten separat gesichert. Eine unabhängige PowerShell/WinMM-Implementierung sendete zuerst den bereits vorhandenen Level 100. Beide Sichten blieben bytegleich. Die unabhängige Implementierung stellte nach dem Experiment Level 100 wieder her.

| Zustand | Offizieller Level, Offset `0x12/0x13` | Referenz-Level, Offset `0x20` |
|---|---:|---:|
| Aktive Ausgangslage | 0 (`00 00`) | 100 (`64`) |
| Nach Write `F0 41 10 00 00 7B 12 10 00 10 20 40 00 F7` | 0 (`00 00`) | 64 (`40`) |
| Nach Restore `F0 41 10 00 00 7B 12 10 00 10 20 64 5C F7` | 0 (`00 00`) | 100 (`64`) |

Beim Write änderte sich nur das Level-Byte im Referenzdump. Nach Level-Restore waren die aktiven Blöcke bytegleich. Nach Rückkehr zu Bypass waren auch alle sechs ursprünglichen Blöcke bytegleich. Der USB-Stereoeingang wurde gefunden, aber das Öffnen des Streams schlug mit WinMM-Code 1 fehl. Auch bei einer vom MIDI-Lauf getrennten Prüfung ließ sich der Stream mit 44,1, 48 und 96 kHz nicht öffnen. Der Befund belegt die Gerätewertänderung und Rücksicherung. Eine hörbare Wirkung wurde nicht verifiziert.

Ein weiterer Lauf verwendete `Tb3Engine` und echte MIDI-Antworten derselben TB-3 am USB-Port **TB-3**. Der Einzel-Edit 100 → 64 wurde als `OBSERVED` bestätigt und blieb nach Receive und Reconnect auf 64. Der Reconnect sendete ausschließlich Identity und RQ1. Die offiziellen Vergleichsparameter wurden ebenfalls erfolgreich geprüft und zurückgesetzt. BPM Sync 0 → 4 → 0, Shape 100 → 94 → 100 und Depth 100 → 92 → 100. Der ursprüngliche Bypass-Zustand und sämtliche sechs Blöcke wurden abschließend bytegleich verifiziert. Die Messungen betreffen den angeschlossenen Aufbau und PAN.

- `reference-level-20261210-182319988.jsonl`, SHA-256 `e561dcf973e1083f2bf12877ad41408f09924ccb234ccd5a9021585c7bf069a7`
- `engine-smoke-20261210-183149428.jsonl`, SHA-256 `edff66f22ce2fd21e6fffd4c0da3bcd08bbc859affbf13f6272caad750264cdb`

Die unabhängige Anwenderabnahme bestätigte TRE und PAN, hörbare Level-Änderung, Werterhalt und Receive. Der Hörbefund stammt aus dieser Abnahme. Beim automatisierten Hardwarelauf war der USB-Audiostream in Windows nicht verfügbar.

Der nachgezogene Timeout-Test simuliert eine verspätete Referenzantwort für Level 64, nachdem der Editor bereits 65 geschrieben hat. Vor der Korrektur überschrieb die Antwort den jüngeren Wert. Mit der Korrektur bleibt 65 unbestätigt, Receive meldet die unvollständige EFX-1-Rücklesung, und erst nach Neuverbinden wird der Level wieder ausgelesen. Der Test deckt auch eine Antwort ab, die nach der Frist und vor dem nächsten Timer-Tick eintrifft. Beide Fälle laufen mit Fake-MIDI.

#### Diagnose des offiziellen Pfads · TRE/PAN und hörbare Wirkung

Der Windows-Ablauf in [tools/bug001_probe.py](../tools/bug001_probe.py) nutzt WinMM aus der Python-Standardbibliothek. Er ergänzt das bestehende JUCE-Hardware-Harness, dessen T3 und DT1 getrennte Befehle ohne gemeinsamen Dope-Robot-Vergleich und Restore sind. Der Ablauf läuft unabhängig vom gebauten Editor. Die TB-3 muss für die kurze Sitzung im gestoppten Zustand mit einem temporären Tremolo-Testklang und Switch = On erreichbar sein. Bei belegtem MIDI-Port muss die Anwendung, die ihn hält, die Verbindung freigeben.

```powershell
python -B tools/bug001_probe.py ports
python -B tools/bug001_probe.py read --report build/bug-001-probe/baseline.jsonl
python -B tools/bug001_probe.py run --allow-write --report build/bug-001-probe/measurement.jsonl
```

Jeder Aufruf benötigt einen neuen Reportpfad in einem existierenden Ordner. `ports` enumeriert Geräte. `read` sendet nach Prüfung der TB-3-Identität ausschließlich das Roland-EFX-1-RQ1 und das aus Dope Robot belegte EFX-1-RQ1. Bei mehreren TB-3-Paaren wählen `--input` und `--output` die von `ports` angezeigten Indizes. Am 10.12.2026 meldeten weder Windows PnP noch WinMM einen TB-3-MIDI-Port in der lokalen Ausführungsumgebung. Die lokale Zugriffsprüfung endete vor dem Öffnen eines Ports.

Der Messlauf sichert vor dem ersten Write zwei stabile Blocklesungen im JSONL. Typ, Switch, Pan Select, Level und Depth müssen zwischen den beiden Sichten übereinstimmen. Der MIDI-Eingangskanal für den Testton wird aus dem lesenden Dope-Robot-Settings-Dump ermittelt. Ist der Kanal nicht lesbar, läuft die MIDI-Messung ohne automatisch erzeugten Ton weiter. Der Ablauf wechselt nur die für BUG-001 benötigten offiziellen EFX-1-Slots Pan Select, Level und Depth und verwendet für jedes Klangfenster denselben Testton, sofern sein Kanal bestätigt ist.

1. In beiden Pan-Modi jeweils einmal Level schreiben und Roland- und Dope-Robot-Block zurücklesen. Der Testton deckt den Ausgangswert, die Zeit zwischen Write und Readback, den Zeitraum danach und den zurückgesetzten Wert ab.
2. In TRE Depth als Positivkontrolle deutlich ändern und beide Blöcke erneut lesen. Die Originalwerte werden zwischen den Messungen und beim Verlassen des Tests restauriert. Nach einem Timeout oder Abbruch versucht derselbe Lauf die Rücksicherung auf der verifizierten Verbindung. Erfolg setzt bytegleiche Endblöcke voraus. `restore-unverified` verlangt eine manuelle Prüfung des Testklangs vor einem weiteren Write.
3. Das JSONL enthält Raw-Frames, Messwerte, Zeitpunkte und Restore-Vergleich. Falls ein eindeutiger TB-3-USB-Audioeingang verfügbar ist, schreibt der Ablauf außerdem ein Stereo-WAV, Kanalpegel in 100-ms-Fenstern und den Vergleich zur Ausgangs- und Rücksicherungsphase. Die Pegel sind Messdaten, keine automatische Beurteilung einer klanglichen Gleichheit. Nur bei fehlender oder unklarer Aufnahme genügt einmaliges Mithören der benannten Phasen. Der Ablauf verwendet keine Speicherbefehle und keinen Dope-Robot-Write.

| Beobachtung | Folgerung für BUG-001 |
|---|---|
| Der frische Readback bestätigt den Level nur in TRE | Modusabhängigkeit für diese Konstellation nachgewiesen. Vor einer Schreibgrenze das PAN-Verhalten mit der Tonbeobachtung abgleichen. |
| Der Ton ändert sich bei Level-Write, der Readback bleibt 0 | Schreibwirkung ist hörbar belegt. Dauer der Wirkung festhalten und den offiziellen Rückleseweg gegen den belegten Dope-Robot-Dump zunächst rein lesend vergleichen. |
| Beide Modi lesen 0 und Level bleibt ohne erkennbare Tonwirkung, Depth wirkt | Der offizielle Level-Einzelwrite hat unter diesen Bedingungen keine beobachtbare Wirkung. Ein rein lesender Referenzvergleich hat Vorrang vor einem alternativen Write. |
| Beide Modi bestätigen den neuen Level | Den Unterschied zum früheren Aufbau (z. B. Klang oder Port) anhand beider Logs eingrenzen und einen erneuten Abnahmelauf machen. |
| Depth und Level bleiben akustisch unklar | Die Rücklesedaten bleiben auswertbar. Der Hörtest erlaubt keine Aussage über die Schreibwirkung. |

Zeigt der Dope-Robot-Dump nach einem offiziellen Write den Sollwert bei Roland-Readback 0, ist die Abweichung zwischen den beiden Gerätesichten auch ohne Hörbefund messbar. Dann ist der getrennte Referenzlesepfad der nächste Kandidat für die Implementierung. Bleiben beide Sichten bei 0, helfen Audio und Depth-Kontrolle, die fehlende Beobachtung einzugrenzen. Ein Versuch mit alternativer Schreibadresse bleibt von einer gesicherten Rücksicherung und expliziter Freigabe abhängig.

Hardwarefrei prüft `python -B tests/bug001_probe_tests.py` unter anderem die konkreten MIDI-Frames, die Trennung von PAN/TRE und beiden Gerätesichten, den Abbruch bei widersprüchlicher Baseline, den Restore nach einem Timeout und die Stereo-Auswertung.

Manuelle UI-Abnahme: Größen 1280+, 900–1279 und 720×480 prüfen; UNKNOWN muss `–` ohne Zeiger zeigen, jedes Control besitzt eine Trust Line, Status- und Produktakzentfarben bleiben getrennt. Device/Diagnostics muss ohne Gerät bedienbar bleiben.

`tb3_pattern_core_tests` prüft hardwarefrei außerdem die E3-Neufassung auf Engine-Ebene: Receive/Read-all und manuelle allgemeine Reads bleiben während Playback ohne neue RQ1-Ausgabe gesperrt; zwei bewusste Decay-DT1 (Änderung und Restore) erzeugen anschließend genau den zugehörigen Verify-RQ1, ohne Playback zu unterbrechen. Weitere Fälle sichern Stop/Panic, Disconnect ohne Replay, Shutdown ohne hängende Note und das Verbot von Pattern-Memory-Writes auf dem Playback-Nachrichtenpfad. Der separate direkte SysEx-Pfad wird anhand der Originalquelle auf fünf Frames mit 16/45/45/45/45 Bytes (196 gesamt), exakte RQ1 einschließlich Pitch-Requestgröße 50, Einzel-Step-Adressen und Gate-Polarität geprüft. Fake-Engine-Läufe belegen 5×RQ1 → genau 1×DT1 → 5×RQ1 sowie den verifizierten Fünfblocktransfer, Slot-/Identity-/Bestätigungssperren und getrennt fehlschlagende Live-/Persistenzauswertung.

`tb3_pattern_lab_tests` prüft mit geskripteter WebView-Gegenseite, dass Playback bei verborgenem Tab weiterläuft und bei der Rückkehr `playing=true` gemeldet wird. Fünf WebView-Neuaufbauten während laufender Wiedergabe behalten genau einen Listener, den aktuellen nativen Zustand und keine hängende Note. Der gemischte Test mit realer `AsyncMidiSender`-Queue deckt Editor-CC, Disconnect mit wartender Queue und fehlendes Replay ab.

Der MIDI-Recording-Fallback wird hardwarefrei auf drei Ebenen geprüft: Der Core testet strenges PRM-Parsing, Soll-/Ist-Auswertung einschließlich leerer CLEAR-Baseline, 63 Neben-Slots und Kaltstartpersistenz sowie das unabhängige 8-Step-Sollmuster. Der Player muss genau fünf Note Ons/Offs, 16 Artikulations-CCs (CC102/103), keinen zweiten Durchlauf und kein SysEx erzeugen. Der Controller testet FA/Clock/FC, gesperrten Start und manuellen Abbruch. Dasselbe Testprogramm wertet mit `--evaluate-recording <before> <recorded> <cold> <operator.json> <neuer-bericht.json>` reale Backups aus. Die reale Auswertung ist von den hardwarefreien Tests getrennt; Fake-Ergebnisse und der Selbsttest gegen alte P2-Daten sind keine Hardwarefreigabe.

Für den direkten SysEx-Minimaltest wertet dasselbe Programm zusätzlich `--evaluate-sysex-probe <session-log.txt> <before> <live> <cold> <operator.json> <neuer-bericht.json>` aus. Es verlangt genau einen Einzel-Pitch-DT1, drei Pitch-RQ1-Sequenzen für Baseline/Live/Kaltstart, die ausschließliche Zieländerung, 63/63 unveränderte Neben-Slots und getrennte Bedienerbestätigungen. Der Bericht enthält `livePassed` und `persistencePassed` getrennt. Der synthetische End-to-End-Selbsttest ist keine Hardwareevidenz; Umfang und Ergebnis der realen P4-Abnahme sind in [QUELLENLAGE.md](../QUELLENLAGE.md) und [protocol.md](protocol.md) dokumentiert.

`tb3_main_component_tests` prüft die echte Oberfläche mit injiziertem Fake-Transport: globales Stop/Panic auf Sound/Effects/Device/Library/Performance, Sperren für Receive/Read-all/Send, Weiterlauf und Rückkehr zum Pattern Lab. Im Diagnosemodus wird das Session-Log während Playback nicht geschrieben und nach Stop wieder automatisch aktualisiert; Normalmodus und Shutdown-Flush bleiben separat abgesichert.

S2 ergänzt den produktiven Normalmodus: Inspector und „Send my value again“ sind in allen Ansichten und Breitenklassen unsichtbar und ohne reservierte Fläche; die Inhalte reichen bis zum rechten Inhaltsrand. Der Diagnosemodus behält den vollständigen Inspector und die explizite Playback-Freigabe. Im Normalmodus startet erst die bewusste Play-Aktion mit gültigem Pattern und bestätigter Identity, ohne zusätzlichen Schalter. Ohne Identity bleiben Play und Ausgabe gesperrt. Stop zieht die aktionsbezogene Freigabe zurück; lokale und globale Transportzustände bleiben synchron. Pattern Lab enthält keine lokale Panic-Taste und keine doppelte WebView-Play-/Stop-Taste. `tb3_pattern_lab_tests` prüft außerdem Normalmodus-Reconnect ausschließlich mit dem bestehenden Aufräum-CC123, ohne Note-On-Replay, automatischen Neustart oder dauerhafte Freigabe. Der native WebView2-Selbsttest prüft die fehlende doppelte Transporttaste im tatsächlich ausgelieferten Bundle.

S3 prüft die tatsächlich ausgegebenen MIDI-Noten für die PatternLab-Hörauswahl. `savePattern` hält die persistierte Quelle A und das additive `playbackPattern`/`slot` getrennt; Mutation, Nuance Explorer, Tab, KEEP und History müssen dadurch am nativen Fake-Transport ihre jeweils deterministische Notenfolge erzeugen. Der Wechsel ersetzt bereits vorgeplante Note-Ons des nächsten alten Loops, ohne Note-Offs klingender Noten zu verwerfen. Weitere Fälle sichern Play nach History-Auswahl bei gestoppter Wiedergabe, getrennte Wiederherstellung von Quelle und Kandidat nach WebView-Neuaufbau sowie die Ablehnung ungültiger Wiedergabe-DTOs und Slots. Die Generator-Tests `tests/bridge/playback.test.ts` prüfen dieselbe A/B-Zuordnung vor der Bridge-Übergabe.

Die Standalone-UI-Regression prüft außerdem die feinere Reglerbedienung: `127 -> 126 -> 127` mit kleinen Bewegungen, keine Wertsprünge an der Klickschwelle oder beim Shift-Wechsel, Fine-Adjust und Begrenzung; das Mausrad scrollt weiterhin. Sound fasst Saw, Square, White Noise und Pink Noise als unabhängig bedienbare Switch-/Level-Paare mit zwei Trust-Linien zusammen. Das Extended-Safety-Panel liegt in Sound. Effects beginnt Distortion, EFX1 und EFX2 jeweils in einer neuen Gruppenzeile, zeigt dokumentierte Typnamen und blendet nur tatsächlich unbenutzte Slots ohne Platzhalter aus; unbekannte Typen und die Rohwerte bleiben erhalten.

`tb3_ui_tests` prüft für den globalen Standalone-Button `Receive` hardwarefrei mit `FakeMidiTransport`:

- Receive startet nicht ohne Verbindung und nicht während eines laufenden Reads (Connect-Read, eigener Read);
- Receive führt genau einmal den `Read all readable`-Pfad aus und sendet ausschließlich dessen offizielle RQ1-Frames und danach genau einen weiteren RQ1 für das EFFECT-Ziel (bei bestätigter Identity), keine Writes;
- der Library-Patch mit neuer unabhängiger `patch-…`-ID entsteht erst nach abgeschlossenem Read und genau einmal;
- unvollständiger Read (Timeout) und Verbindungsverlust speichern keinen Patch und melden keinen Erfolg;
- `Read all readable` bleibt danach unverändert nutzbar.


R1 ergänzt sechs einzeln aufrufbare CTest-Fälle: `tb3_r1_identity`, `tb3_r1_trash`, `tb3_r1_save_targets`, `tb3_r1_failure_atomic`, `tb3_r1_metadata` und `tb3_r1_no_midi`. Sie prüfen mit isolierten temporären Libraries unabhängige IDs und tatsächliche Quellpfade/Digests, Originalbytes im Papierkorb, Restore-Konflikte, getrennte Save-Ziele, injizierte und reale Datei-/Race-Fehler, verlustfreie Metadaten sowie null zusätzliche MIDI-Nachrichten auch gegen einen Playback-Kontrolllauf. Der Digest wird mit einem unabhängig gehashten Bestandsfixture verglichen; Hardware wird nicht angesprochen.

R2 ergänzt `tb3_r2_prm_roundtrip`, `tb3_r2_mapping`, `tb3_r2_ab_selection`, `tb3_r2_target_guard`, `tb3_r2_no_midi` und `tb3_r2_import`. Geprüft werden der vollständige echte 64er-PRM-Korpus aus `tests/fixtures/prm-corpus/` bytegleich einschließlich Zeilenenden, die unabhängige Solltabelle für Note/Rest/Reattack/Tie/Accent/Slide und Loopkante, Längen/Raster/Pitchgrenzen, A/B unabhängig von Playback und ausstehenden Bridge-Edits, Backup-/Hash-/Zielschutz ohne Originaländerung, null MIDI beim Dateizugriff, der hardwarefreie Offline-Datenschalter sowie bestätigte und abgebrochene PRM-Importe mit erhaltenem Gegenpattern. Die Step-Anleitung wird nachweislich ohne Backup direkt aus dem gewählten A/B erzeugt und schreibt nur eine Markdown-Datei ohne PRM, Manifest oder MIDI. Der getrennte PRM-Export erfordert weiterhin das vollständige Backup, erzeugt nur PRM und Manifest und durchläuft dieselben Backup-/Hash-/Zielschutzprüfungen. Beide lokalen Wege werden nicht als automatischer Gerätetransfer oder Hardware-PASS ausgegeben.

## UX-007 externe MIDI Clock (Issue #3, 12.12.2026)

Drei getrennte Nachweisstufen; nur die ersten beiden sind (teilweise) erbracht.

**1. Deterministische Protokollvalidierung (erbracht).** `ExternalClock` mit injizierten Zeitstempeln (Flanken, Position, Tempofenster, Signal-Timeout, SPP, Reset); Controller gegen den Fake-Transport: nur Scharfschalten ohne Ausgabe, Step 1 auf dem ersten `F8` nach `FA`, 6 Clocks je Step über Tempowechsel 60/120/180 BPM, Einstieg an der Loop-Grenze (laufender Transport, `FB`, SPP), A/B-Wechsel, `FC`, Clockverlust, Verbindungsverlust ohne Neustart, 1:1-Weiterleitung an die TB-3 ohne eigene Clock-Bytes. Alle 18 CTest-Fälle bestanden (inklusive der Bestandstests zu #2 und internem Transport), dazu die 9 Python-Probe-Tests zu #1.

**2. Reale Ports und echte Oberfläche (teilweise).**
- Windows-Eingänge: `StudioRack`, `SG Device I/O`, `TB-3`, `TB-3 CTRL`. StudioRack und SG Device I/O liefern eigene Ausgaben nicht am Eingang zurück (je 24 `F8` gesendet, 0 empfangen); ein Loopback ohne Zusatzsoftware existiert nicht.
- Die TB-3 sendet auf `TB-3` dauerhaft eigene Clock (gemessen 130 BPM, 260 `F8` in 5 s). Sie ist kein externer Taktgeber; an die TB-3 zurückgeleitet wird sie nie (Schleife), A/B darf ihr folgen, wo sich der Port öffnen lässt.
- Release-Build mit isoliertem Datenordner: Clock-Quelle Extern wählbar, Portliste, Öffnen von `SG Device I/O`, Status `kein Eingang geöffnet` → `kein Signal`, Start ohne TB-3 gesperrt.
- Offen: Empfang echter `F8` durch den Editor an einem realen Port. Prüfwerkzeuge (nur Eingang): `tools\ux007_clock_probe.ps1` und `tb3_main_component_tests --clock-port "<Name>" <Sekunden>` (produktive `ClockInputPort`/`ExternalClock`).

**3. Musikalische Anwenderabnahme (offen).** Benötigt TB-3 und einen externen Taktgeber auf einem Nicht-TB-3-Eingang. Prüfen: Start/Stop/Tempowechsel hörbar synchron für A/B und für die TB-3-Sequenz (AUTO, Weiterleitung), Sound-Regler während der Wiedergabe, kein Start nach Reconnect.

**Topologie.** `Taktgeber → (eigener Windows-MIDI-Eingang) → Editor → USB-Port TB-3 → TB-3`. Die Clock darf nicht zusätzlich direkt zur TB-3 geführt werden (zwei Taktwege). Auf demselben PC braucht eine DAW dafür ein virtuelles MIDI-Kabel (zusätzliche Software, freigabepflichtig) oder ein physisches Interface; ein anderes Gerät am MIDI-Interface genügt ohne Zusatzsoftware.

**Bewertete Grenzen.** SPP wirkt nur im Stopp (dort sendet der Standard ihn); Positionssprünge im Lauf werden ignoriert. TB-3-Sequenz und A/B laufen bewusst nicht gleichzeitig (monophones Instrument, Doppeltrigger); beide hängen am selben Taktgeber. `FB` wird an die TB-3 weitergereicht, ihre Reaktion darauf ist ungeprüft.

**Persistenz.** Quelle und Port stehen in `clock-source.json` im Datenordner. Wiederherstellung öffnet nur den Eingang; sie schaltet nicht scharf, startet nicht und sendet nichts (Test `UX-007 clock source and port are restored without any start`). Findet sich die Port-Kennung nicht, gilt ein eindeutiger gleicher Portname.

**TB-3-Clock-Eingänge.** Die frühere pauschale Sperre ist entfallen. Gesperrt bleibt nur die Weiterleitung eines TB-3-Eingangs an die TB-3. Ob ein Port doppelt geöffnet werden kann, entscheidet das Betriebssystem.

### Hardware-Abnahme 29.12.2026 und Findings F-01/F-02

Abnahme mit MX-1 als Master (Build `356c6787fffa`): 8 von 10 Hauptprüfungen PASS, zwei PARTIAL. Beide Findings sind im Code behoben; die **Nachabnahme an der Hardware steht aus**.

**F-01, Clock-Eingang bleibt stumm.** Der Editor führte einen Eingang als offen, dessen Handle durch eine Neuanmeldung des USB-Geräts tot war; nichts überwachte ihn. Belege: Windows meldete die TB-3 zuletzt um 16:45:58 neu an (Session-Log: Verlust 16:45:51, Identity 16:46:01), den **MX-1** dagegen um 16:56:13 ab und ab 16:56:49 wieder an, unmittelbar vor `kein Signal` (ca. 16:58). Im Zeitfenster des Findings ist also nur ein MX-1-Neuanschluss nachweisbar, kein TB-3-Neuanschluss; ob ein TB-3-Reconnect allein den Eingang stört, ist nicht belegt. `ClockInputRecovery` deckt beide Fälle ab: Port verschwunden → schließen; wieder gelistet → öffnen (höchstens alle 2 s); offen, aber stumm nach Signalverlust oder geänderter Portliste → genau einmal neu öffnen. Ein liefernder Eingang wird nie angefasst, ein ruhender Master nicht wiederholt neu geöffnet. Das Session-Log vermerkt Verlust und Wiederöffnen. Eine scharfe Weiterleitung überlebt das Wiederöffnen; verschwindet der Port ganz, endet sie und braucht erneut Play.

**F-02, Tippen im BPM-Feld stoppt die TB-3.** Das Feld übergab jeden Zwischenwert (`1` → `13` → `139`, leer → `130`). Bei 1 BPM ist das nächste `F8` erst nach 2,5 s fällig (Test vor dem Fix: 1 `F8` in 400 ms statt rund 20), die TB-3 verliert die Clock. **Vorbestehend:** Bundle (SHA-256 `bc37e61a…`) und native Übernahme sind in `649aa09` (0.3.0), `main` und `356c678` identisch. Behoben im Feld und zusätzlich im Controller: Während der Wiedergabe behalten Werte außerhalb 40–300 das aktive Tempo.

Tests: `UX-007 F-01 …` (`tb3_main_component_tests`), `UX-007 F-02 …` und das Wiederöffnen im Relay-Test (`tb3_pattern_lab_tests`). Das ausgelieferte Bundle prüft mit echten Tastendrücken (nicht Teil von CTest): `node tools\test_pattern_lab_bpm_browser.mjs "<Edge oder Chromium>"`.

### Verfügbares Equipment (geprüft 12.12.2026, ohne angeschlossene Geräte)

| Gerät | Als Taktgeber für den Editor | Stand |
|---|---|---|
| Roland MX-1 | erste Wahl: USB-MIDI, Master bei MIDI-Clock-Einstellung `InT` (Herstellerangabe) | Treiber installiert, nicht getestet |
| Roland TR-8 | USB-MIDI oder DIN MIDI OUT | TR-8-Treiber nicht installiert; kein DIN-Interface nachgewiesen |
| Traktor S4 MK3 / Traktor Pro | Software-zu-Software: benötigt einen virtuellen Port (loopMIDI, nicht installiert) | nicht getestet |
| Roland TB-3 | Zielgerät; Eigen-Clock ist kein externer Master | gemessen 130 BPM |

Ohne zusätzliche Software steht damit mit MX-1 ein geeigneter Taktgeber bereit. loopMIDI ist nur für Traktor oder eine DAW auf demselben PC nötig (laut Hersteller Windows 7–10, mehrere Anwendungen je Port; hier ungeprüft; Installation freigabepflichtig).
