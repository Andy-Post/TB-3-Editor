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

### UX-001 · UX-002 · Presetverwaltung

Bezug: [#4](https://github.com/Andy-Post/TB-3-Editor/issues/4), [#5](https://github.com/Andy-Post/TB-3-Editor/issues/5). Ursache und Korrektur: [Zustandsmodell](state-model.md#ux-002--doppelte-presetnamen).

**Hardwarefreie Regressionstests.**

- `tb3_ui_tests` · `ux002ReceiveAfterLocalLoadKeepsPresetsApart`: Preset mit `distortion-drive 101` lokal laden, Receive gegen ein Gerät mit `0`. Belegt den Datenpfad (Arbeitswert vorher 101, nach dem Read 0), dass Receive keine Datei schreibt, den eigenen Namensvorschlag `TB-3 Receive …`, Herkunft `Received…`, den Zustand „ungespeichert“ (Dirty), dass das EFFECT-Ziel des geladenen Presets nicht übernommen wird, die bytegleiche Preset-Datei nach Receive und Save, ein unabhängiges neues Preset beim Speichern, ` (2)` bei gleicher Minute, `createdAt` in neuen Dateien sowie unterscheidbare Listeneinträge bei gleichem Namen.
- `tb3_ui_tests` · `receiveRunsReadAllOnceWithoutFile` und `receiveAndSaveNeverReportSavedOnFileErrors`: Receive schreibt auch bei vollständigem Read oder defekter Library keine Datei und meldet `noch nicht gespeichert`.
- `tb3_ui_tests` · `ux001LoadTransferModes`: Load überträgt nur bei freigegebenem Transfer, bestätigter TB-3 und ohne laufenden Read; Sperre gewinnt immer. Texte für älteres Preset ohne EFFECT-Ziel und unbestätigtes Ziel.
- `tb3_main_component_tests` · `ux001ux002PresetWorkflow`: echte `MainComponent`, Fake-Transport und simulierter TB-3-Speicher (DT1 schreibt, RQ1 liest daraus). Ablauf: gesperrtes Load sendet 0 Bytes und meldet `TB-3 unverändert`; Receive danach schreibt keine Datei, setzt den Namensvorschlag, löst die Referenz und zeigt den Dirty-Punkt; Load über diesen ungespeicherten Sound fragt, Abbrechen ändert nichts und sendet nichts; Save legt genau ein neues Preset mit dem gelesenen EFFECT-Ziel an, ein zweites Save fragt nach dem empfangenen, nie nach dem geladenen Preset; Load ohne ungespeicherte Änderungen fragt nicht, nach einer lokalen Änderung schon; `Save As` unter vorhandenem Namen wird ohne Bestätigung abgelehnt, mit Bestätigung gespeichert und unterscheidbar gelistet; im Abnahmezustand überträgt Load nach einer Rückfrage, alle Blöcke werden identisch zurückgelesen und das EFFECT-Ziel `0x36` mit genau einem Zuweisungs-Write wiederhergestellt; ein älteres Preset ohne Ziel ändert die Zuordnung nicht; abgelehnter Transfer sendet nichts.
- Bestehende Regressionen bleiben unverändert aktiv, u. a. null Writes bei Connect/Reconnect/Load, kein Auto-Send nach Reconnect, Replace mit Papierkorb, Restore, Recovery, Identitäts- und Schreibschutz sowie die gesperrte Send-Taste im Produktbuild (`g2SendIsLocked`).

**Ergebnis vom 12.12.2026.** Windows Release x64, inkrementell in `build/public-v0.3.0` (zwei MSBuild-Jobs, ein Compiler-Job je Projekt). Alle 18 CTest-Fälle bestanden (18,9 s), ebenso die 9 hardwarefreien Diagnose-Tests aus #1. `TEMP`/`TMP` zeigten wie bei UX-009 auf einen beschreibbaren Ordner im Workspace. Während der Entwicklung hingen zwei Läufe an nativen Dialogen ohne Message-Loop (Duplikat-Rückfrage in einem veralteten R1-Objekt, Receive-Abschlussdialog); der Abschlussdialog ist seither wie die Rückfragen injizierbar, das Produktverhalten ist unverändert.

**Nach der unabhängigen Prüfung (12.12.2026, Commit `ebcb303`).** Receive schreibt keine Datei mehr, Load schützt ungespeicherte Änderungen. Erneut alle 18 CTest-Fälle bestanden (9,1 s) und die 9 Diagnose-Tests aus #1; die vier betroffenen Tests melden ihre PASS-Zeilen. Ein Zwischenlauf schlug fehl, weil der Test den Dirty-Punkt vor dem nächsten UI-Tick prüfte; der Test wartet seither einen Tick.

**Nach der fehlgeschlagenen Hardware-Abnahme (12.12.2026, Commit `5c8f4f0`).** Inkrementell gebaut wie oben. Alle 18 CTest-Fälle bestanden (20,0 s) im ersten Lauf, ebenso die 14 Python-Tests (9 aus #1, 5 für die neue Probe). PASS-Zeilen: `UX-001 hardware acceptance replay`, `diagnostics export names the complete folder`, `UX-001 Load transfer modes and EFFECT target wording` sowie der bisherige kombinierte Workflow. Vor der Korrektur hätte der Replay-Test schon an der ersten Prüfung gestoppt: Der Transfer endet dort mit dem Log bei 9/15. Das ist aus dem Code abgeleitet, ein Lauf gegen den alten Stand wurde nicht gemacht.

```powershell
cmake --build build/public-v0.3.0 --config Release --parallel 2 -- /p:CL_MPCount=1 /p:MultiProcessorCompilation=false /nr:false
ctest --test-dir build/public-v0.3.0 -C Release --output-on-failure --timeout 120
python -B -m unittest discover -s tests -p bug001_probe_tests.py
```

**Abnahmebuild (historisch).** Bis zur bestandenen Abnahme vom 12.12.2026 hielt der Produktbuild den Gesamtpatch-Transfer gesperrt. Für die Hardware-Abnahmen wurde derselbe Quellstand mit `-DTB3_PATCH_TRANSFER_ACCEPTANCE=ON` gebaut (Fenstertitel `ABNAHMEBUILD Gesamtpatch-Transfer`). Seit der Freigabe gibt es den Schalter nicht mehr; die Abschnitte unten beschreiben den damaligen Stand.

Abnahmebuild aus `5c8f4f0` (ersetzt `ebcb303`): `build/ux-001-acceptance-5c8f4f0/TB-3 Standalone Editor.exe` neben dem Ordner `PatternLab`, SHA-256 `c9223b61927218caca8760627052773012ce6c105c140b95e5af16384c691bfb`, Fenstertitel mit `ABNAHMEBUILD` (Starttest mit `--offline-data-dir`). Er liegt in einem eigenen Ordner, weil der fehlgeschlagene Abnahmebuild aus `build/ux-001-acceptance/` beim Bauen noch lief; jenen Ordner nicht mehr verwenden. Produktbuild aus demselben Stand: `build/public-v0.3.0/TB3Editor_artefacts/Release/TB-3 Standalone Editor.exe`, SHA-256 `312e77e13a4dcccd668989929c1029fc4f5981b92764515d842b3504f9e07345`, Transfer gesperrt, Fenstertitel ohne Zusatz. Beide Builds sind lokale Artefakte. Umschalten: `cmake -S . -B build/public-v0.3.0 -DTB3_PATCH_TRANSFER_ACCEPTANCE=ON|OFF`, danach baut nur `app/Main.cpp` neu.

**Hardware-Abnahme vom 12.12.2026 (Build `ebcb303`) · fehlgeschlagen.** Vier Load-Transfers endeten bei 9/15, ohne Rücklesung und ohne EFFECT-Wiederherstellung, meldeten aber „EFFECT-Ziel bestätigt“. Dazu kamen eine unerwartete Dirty-Rückfrage vor Receive (Schritt 07), ein Replace-Dialog bei Schritt 09 und ein abgeschnittener Pfad im Exportdialog. Ursachen und Korrektur: [Zustandsmodell](state-model.md#ux-002--doppelte-presetnamen). Bereits belegt hat die Sitzung: Receive schreibt keine Datei (aus der Sitzung liegt nur die Datei des Save von 20:49 vor), Save legt ein neues Preset an, und das ältere Preset ohne EFFECT-Ziel überträgt vollständig (39/39, `EFFECT-Ziel unverändert (nicht im Preset)`, Rücklesung der Blöcke identisch).

Ausgewertete Dateien (SHA-256): `session-log.txt` mit Stand 21:01:35 (automatische Log-Sicherung des noch laufenden Editors) `d48dc872649907252dbb2b4316cbb4a7006941e122a7356c91a3c9347f7aac0a`, `capability-report.txt` (Export 20:56:13) `fa34b66f012e6c201f4d3ff45bde4a04362f6db67a9d9bb09f0aa5f1beaa3b40`.

**Automatisierte Prüfungen nach der Korrektur.**

- `tb3_main_component_tests` · `ux001HardwareAcceptanceReplay`: echte `MainComponent` mit der unveränderten Preset-Datei aus der Sitzung (`tests/fixtures/ux001-acceptance-20261212.tb3patch`) und den Sequencer-CCs aus dem Log. Prüft 13/13 gesendet (Pattern Slide/Accent übersprungen und geloggt, nie gesendet), 4/4 Blöcke identisch zurückgelesen, Wiederherstellung eines abweichenden EFFECT-Ziels (`0x36` → `0x45`, genau ein Write), erneute Lesung statt veralteter Beobachtung nach Soundwechsel am Gerät, kein Dirty-Punkt durch Sequencer-CCs, Dirty-Punkt bei Reglerbewegung am Gerät ohne Receive-Rückfrage, Load-Abbruch über den empfangenen Sound, Save als neues Preset ohne Pattern-Werte, Save nach bestätigtem Load als Replace des geladenen Presets sowie die `Workflow:`-Zeilen im Log.
- `tb3_ui_tests` · `ux001LoadTransferModes`: ein unvollständiger Transfer meldet `EFFECT-Ziel NICHT übertragen`, auch wenn eine frühere Lesung zum Preset passt.
- `tb3_main_component_tests` · Diagnosemodus: der Export übergibt den vollständigen Zielordner; `Pfad kopieren` legt ihn vollständig in die Zwischenablage.
- `tests/ux001_probe_tests.py`: die Hardware-Probe gegen einen simulierten TB-3-Speicher (Transfer, Rücklesung, abweichendes EFFECT-Ziel, Rücksicherung auch nach einem verlorenen Block-Write, Ablehnung ohne EFFECT-Ziel vor dem ersten Write).

**Hardware-Probe (automatisiert, ca. 2 min).** [tools/ux001_probe.py](../tools/ux001_probe.py) führt die Geräteoperationen des Load-Transfers ohne Editor aus: Sicherung des aktiven Sounds (zweimal gelesen), abweichendes Ausgangs-Ziel setzen, die vier Preset-Blöcke schreiben und zurücklesen, EFFECT-Ziel wie der Editor wiederherstellen (Lesen, Zwei-Byte-Write, Block-Verify), danach Sicherung zurückschreiben und alle Blöcke bytegleich prüfen. Controller-Werte sind nicht rücklesbar und werden nicht gesendet. Voraussetzungen: Editor geschlossen (er belegt den MIDI-Port), TB-3-Sequencer gestoppt; jede Note oder ein Start bricht vor dem ersten Write ab.

```powershell
python -B tools/ux001_probe.py prepare --baseline build/ux-001-probe/baseline.json --report build/ux-001-probe/prepare.jsonl
python -B tools/ux001_probe.py run --allow-write --baseline build/ux-001-probe/baseline.json --backup-sha256 <SHA aus prepare> --preset tests/fixtures/ux001-acceptance-20261212.tb3patch --report build/ux-001-probe/run.jsonl
```

Erwartet: `blocks_verified_identical: 4`, `effect_target: "restored and verified"` und `"status": "transfer verified, original restored"` (Exit 0). Liegen verdeckte Bytes der Dope-Robot-Sichten nach der Rücksicherung anders, endet die Probe mit Exit 2 und `official view restored; hidden bytes differ`; dann an der TB-3 den Sound hin und zurück wechseln. Bei `stopped` nennt `error` den Grund; die Rücksicherung läuft trotzdem, sonst am Gerät den Sound hin und zurück wechseln.

**Hardware-Probe vom 12.12.2026, 21:24 · Transfer und EFFECT-Wiederherstellung bestanden.** Die Probe lief mit Stand `5c8f4f0` gegen die angeschlossene TB-3 (Port `TB-3`, Identity bestätigt, Sequencer gestoppt, Editor geschlossen). Als Preset diente die Datei aus der Sitzung.

- `prepare`: zwei identische Lesungen aller Blöcke. Ausgangs-Zuordnung `03 08` (`0x38`).
- Abweichendes Start-Ziel `0x36` geschrieben und vollständig bestätigt.
- Die vier Preset-Blöcke wurden geschrieben und **4/4 identisch zurückgelesen**.
- EFFECT-Ziel wie im Editor: Lesung `03 06` ≠ `04 05`, ein Zwei-Byte-Write, Block-Verify `04 05`. Danach ergab eine erneute Lesung `04 05`: **abweichendes Ziel wiederhergestellt**.
- Rücksicherung: alle vier offiziellen Blöcke, der Zuordnungsblock (`0x38`) und die MIDI-Einstellungen bytegleich zur Sicherung. Abweichend blieben nur Bytes der Dope-Robot-Sichten, die kein offizieller Block enthält:
  - EFX 1 Offset 2: `39` → `13`;
  - EFX 2 Offsets `0x24`–`0x27`: `40 00 64 64` → `45 0A 43 3B` (Slots, die der ursprüngliche EFX-2-Typ 9 nicht verwendet).

  Ein Load-Transfer im Editor verhält sich hier genauso, weil auch er nur die offiziellen Blöcke schreibt. Am Gerät wurde nichts gespeichert; ein Soundwechsel an der TB-3 verwirft den Puffer.
- Die Probe meldete diesen Fall zunächst pauschal als `stopped` (`final restore: unexpected bytes in efx1, efx2`). Sie trennt ihn inzwischen: Exit-Code 2, Status `official view restored; hidden bytes differ`, die Bytes stehen unter `hidden_differences`. Hardwarefrei getestet; ein neuer Hardwarelauf war dafür nicht nötig.
- Berichte (SHA-256):
  - `build/ux-001-probe/baseline-20261212-212446.json` `f97c48179a98aec10472a54d6aa23bd87010ccded67922c939bcef54c05d5480`
  - `prepare-20261212-212446.jsonl` `c9ab6f1b157d5d3aff71f503bd4cc3567cfa9b66b90237956d0aab57ff4d58f8`
  - `run-20261212-212446.jsonl` `b3ca3ad16a5ec0e5a338052ffaab7f5f76772c83208a5e2a318a26bb12d201d8`

**Anwenderabnahme (Rest, ca. 10 min).** Nach der Probe den Abnahmebuild `build/ux-001-acceptance-5c8f4f0/TB-3 Standalone Editor.exe` mit `--diagnostics` starten. Leise beginnen; am Gerät nichts speichern.

1. Verbinden, am Gerät einen Sound A mit hörbarem Effekt wählen, Sequencer **laufen lassen**. Erwartet: kein Dirty-Punkt, der nur durch das laufende Pattern entsteht.
2. **Receive**. Erwartet: keine Rückfrage, Statuszeile `Receive OK · 4/4 · im Editor, noch nicht gespeichert`. Dann **Save**: genau ein neuer Library-Eintrag, keine Replace-Rückfrage.
3. Am Gerät Sound B wählen. In Library den Eintrag aus Schritt 2 wählen, **Load → Übertragen**. Erwartet: Statuszeile `… x/x sent · 4/4 blocks verified identical · … · EFFECT-Ziel bestätigt`, ohne `incomplete`/`NICHT`. Hörprobe: Sound A ist wieder zu hören, der EFFECT-Regler wirkt wie in A.
4. **Receive**, dann ein anderes Preset wählen und **Load**. Erwartet: Rückfrage `Ungespeicherte Änderungen`. **Abbrechen**, danach **Save**: ein weiterer neuer Eintrag, kein Replace-Dialog.
5. **Export diagnostics**. Erwartet: der Dialog zeigt den vollständigen Ordner; `Pfad kopieren` und `Ordner öffnen` funktionieren.

Vorher an der TB-3 einmal den Sound wechseln, damit die von der Probe veränderten verdeckten Bytes verworfen werden. Die Geräteseite von Transfer und EFFECT-Wiederherstellung ist durch die Probe belegt. Schritt 3 prüft nur noch den Ablauf im Editor (Statuszeile, Pattern-Werte übersprungen) und die Hörprobe. Rückmeldung: je Schritt OK oder Abweichung, die Statuszeile aus Schritt 3 und den Diagnoseordner. Das Session-Log enthält jetzt die `Workflow:`-Zeilen zu Receive, Load und Save. Nicht mehr Teil der Anwenderabnahme, weil die Sitzung vom 12.12.2026 oder die Regressionstests sie belegen: älteres Preset ohne EFFECT-Ziel, `Nur lokal laden`, kein Transfer nach Reconnect.

**Zweite Anwenderabnahme vom 12.12.2026 (Build `5c8f4f0`) · fehlgeschlagen.** Receive 21:29 und Save 21:30 liefen fehlerfrei. Load 21:31:02 meldete `13/13 sent · 3/4 blocks verified identical`: PATCH Offset 16 (Decay) wurde mit 127 geschrieben und mit 93 zurückgelesen. Die TB-3 klang danach falsch.

Gesicherte Beweisdaten liegen lokal unter `artifacts/ux001-evidence-20261212-213637/` (mit `SHA256SUMS`):

- `session-log.txt` `f1e71c99…ced607`
- `capability-report.txt` `ac7db8b5…63a249`
- `Library/patch-51ac8e2faec58198-12.tb3patch` `af01af34…474029`, als Fixture `tests/fixtures/ux001-acceptance-5c8f4f0.tb3patch`
- `Library/working-state.tb3recovery` `4e549440…c22002`

*Ursache 1 · veraltete Controller-Werte im Preset (Log, Recovery, Code).* Beim Start stellte die Recovery 52 unbestätigte Werte her, darunter alle neun Controller-Werte (`pending: true`). Zwischen Start und Receive meldete die TB-3 keinen dieser CCs. Receive liest nur die vier offiziellen Blöcke und das EFFECT-Ziel. Save übernahm über `capturePatch` jeden `workingValue` ohne Rücksicht auf Konfidenz und Herkunft. So kamen Cutoff 24, Env Mod Y 93, Scatter Type 4, Scatter Depth 76, Effect 99, Tuning 64 usw. aus der Recovery ins Preset.

*Ursache 2 · CCs überschreiben Blockbytes (Hardware).* Load sendete nach den vier DT1-Blöcken neun CCs; erst danach wurde zurückgelesen. `tools/ux001_cc_probe.py` maß je einen CC und las danach alle 16 Sichten zurück. Danach wurde aus der Sicherung wiederhergestellt; jeder Restore ist bytegleich bestätigt.

| CC | Wert | Änderung im aktiven Sound-Puffer |
|---|---|---|
| 13 Env Mod Y | 20 | PATCH Offset 16 (Decay) 127 → 20, VCF-Sicht Offset 7 |
| 17 Effect (Ziel `0x45`) | 110 | Distortion Drive 3 → 103 (offiziell und Sicht; Skala 0–127 → 0–120) |
| 74 Cutoff | 20 | nur VCF-Sicht Offsets 0–1 (`03 00` → `02 08`) |
| 71 Resonance | 20 | nur VCF-Sicht Offsets 2–3 |
| 12 Env Mod X | 20 | nur VCF-Sicht Offsets 4–5 (Env Depth) |
| 16 Accent | 20 | nur Assign-Sicht Offsets 14–15 (Rohwert = 2 × CC) |

Damit ist der Decay-Befund erklärt: CC 13 = 93 überschrieb Decay 127. Effect 99 ergibt Drive 93 und entsprach zufällig dem Blockwert. Effect wirkt immer auf das Ziel, das gerade auf der TB-3 eingestellt ist. Load stellt das Ziel aber erst nach den CCs wieder her. Bei abweichendem Ziel trifft CC 17 also einen fremden Parameter. Scatter und Tuning wurden nicht gesendet: Für sie ist kein rücklesbares Byte bekannt, ein Write wäre nicht nachweisbar umkehrbar. Scatter wirkt laut Roland auf die Pattern-Wiedergabe; Scatter Type 4 mit Depth 76 verändert das laufende Pattern.

*Reichen die offiziellen Blöcke?* Für Decay und das EFFECT-Ziel ja. Cutoff, Resonance, Env Depth und Accent liegen dagegen nur in den Dope-Robot-Sichten, nicht in einem offiziellen Block. Sie lassen sich nur per CC wiederherstellen.

*Korrektur.*

- Ein Preset-Transfer sendet nur noch Cutoff, Resonance, Env Mod X und Accent als CC (`protocol::presetTransfersByCc`).
- Env Mod Y, Effect, Scatter Type/Depth und Tuning werden übersprungen und einzeln geloggt (`Preset send: … not sent as CC`).
- Receive liest Cutoff, Resonance und Env Depth aus der VCF-Sicht (`10 00 0A 00`) und Accent aus der Assign-Sicht (`10 00 14 00`) des aktiven Sounds, nur per RQ1 (CC-Wert = Rohwert / 2, Log `Receive controllers read from the active sound: …`). Es übernimmt sie als Gerätewerte.
- Alle übrigen Controller-Werte (Env Mod Y, Effect, Scatter, Tuning) gehören nicht zum empfangenen Sound. Receive und das folgende Save lassen sie weg, solange sie sich nicht erneut ändern oder ein Preset geladen wird. Das Preset ist dann ehrlich `PARTIAL`. Scheitert das Controller-Lesen, fehlen auch die vier Werte.
- Ein Save ohne vorheriges Receive behält wiederhergestellte lokale Änderungen.

**Nachprüfung auf Basis von `9b58b29`: Soundwechsel in derselben Verbindung.** Die erste Korrektur schloss nur Werte aus, die allein aus der Recovery stammten. Werte eines zuvor gewählten Sounds blieben möglich: Die TB-3 sendet beim Soundwechsel keine Controller-CCs. Das Log belegt das. Load um 21:31:02 sendete CC 12 = 3 (Rohwert 6); bis zur Probe-Sicherung um 21:36 wechselte der Sound, und die Env Depth stand danach auf Rohwert 0. Von der TB-3 kam in der Zeit kein CC 12, nur Effect-Reglerbewegungen und Realtime. Der Editor hätte 3 behalten und mit dem nächsten Receive/Save gespeichert. Deshalb liest Receive die vier Werte jetzt selbst (siehe oben).

*Hardware-Läufe (21:37–21:41, Editor ohne Portbelegung, Sequencer gestoppt).*

- `cc-baseline.json` `595a9215…168ba89`
- `cc-run-report.jsonl` (CC 13/17) `93d3d25e…acad24a`
- `cc-panel-report.jsonl` (CC 74/71/12/16) `80a705df…a4e868`
- Round trip (22:05) `transfer-run-220545.jsonl` `28fad722…979d00`, Sicherung `transfer-baseline-220545.json` (identisch mit `cc-baseline.json`)

Der Panel-Lauf stoppte nach CC 16: Die Probe stellte die Assign-Sicht damals nicht wieder her. Ein gezielter CC 16 = 36 (Original-Rohwert 72) stellte sie her; danach waren alle 16 Sichten bytegleich zur Sicherung (`cc16-restore-report.jsonl` `226ca154…a1ab4c`). Die Probe stellt Accent seither selbst so wieder her und lehnt einen ungeraden Rohwert ab; hardwarefrei getestet. Am Gerät wurde nichts gespeichert.

**Hardware-Round-Trip Receive → Load (22:05) · bestanden.** `ux001_cc_probe.py transfer` liest Sound A wie Receive: offizielle Blöcke, EFFECT-Ziel `04 05`, Cutoff 24, Resonance 33, Env Mod X 0, Accent 36. Danach macht es den Puffer zu einem anderen Sound B (CC 13 für Decay, die vier Controller, Ziel `03 06`). Anschließend lädt es A in der Reihenfolge des Editors: vier DT1-Blöcke, CC 16/74/12/71, Rücklesung, Wiederherstellung des EFFECT-Ziels. Ergebnis: 4/4 Blöcke identisch, Ziel `04 05`, alle vier Controller gleich A, **keine Abweichung zu A in allen 16 Sichten**. Danach Rücksicherung bytegleich, keine verdeckten Abweichungen.

```powershell
python -B tools/ux001_cc_probe.py prepare --baseline <ordner>/cc-baseline.json --report <ordner>/cc-prepare.jsonl
python -B tools/ux001_cc_probe.py run --allow-write --baseline <ordner>/cc-baseline.json --backup-sha256 <SHA aus prepare> --report <ordner>/cc-run.jsonl
python -B tools/ux001_cc_probe.py panel --allow-write --baseline <ordner>/cc-baseline.json --backup-sha256 <SHA aus prepare> --report <ordner>/cc-panel.jsonl
python -B tools/ux001_cc_probe.py transfer --allow-write --baseline <ordner>/cc-baseline.json --backup-sha256 <SHA aus prepare> --report <ordner>/cc-transfer.jsonl
```

*Automatisierte Prüfungen.*

- `tb3_main_component_tests` · `ux001ControllerOverwriteReplay`: echte `MainComponent` mit dem unveränderten Preset dieser Sitzung. Eine Fake-TB-3 wendet CC 13 und CC 17 wie gemessen an. Erwartet: 8/8 gesendet, 4/4 Blöcke identisch, Decay 127 und Drive 93 auf dem Gerät, nur CC 12/16/71/74 gesendet. Nach Receive erscheinen Recovery-Werte nicht im Preset, ein danach am Gerät gedrehter Cutoff dagegen schon. Ohne Receive bleibt ein wiederhergestellter Wert im Save. Soundwechsel ohne CC: Werte von Sound A (Reglerbewegungen, Pad, EFFECT) erscheinen nicht im Receive-Preset von Sound B; es enthält genau die vier aus dem Puffer gelesenen Werte.
- `ux001HardwareAcceptanceReplay` erwartet jetzt 8/8 statt 13/13.
- `tb3_ui_tests` · Receive-Ablauf: nach dem EFFECT-Ziel genau zwei weitere RQ1 (VCF-Sicht, Assign-Sicht), kein Write.
- `tests/ux001_cc_probe_tests.py` prüft die Probe gegen eine simulierte TB-3 mit den gemessenen CC-Wirkungen.

Ergebnis: inkrementell gebaut (Release x64), alle 18 CTest-Fälle bestanden; dazu 10 Python-Tests der beiden UX-001-Proben und 9 aus #1. Gegen den alten Stand lief der neue Replay-Test nicht. Aus dem Code folgt aber, dass er dort an der Blockprüfung scheitert: CC 13 setzt Decay auf 93.

Nach der Nachprüfung (`06d613b`): erneut alle 18 CTest-Fälle bestanden, dazu 12 Python-Tests der UX-001-Proben und 9 aus #1.

**Abnahmebuild aus `06d613b` (ersetzt `5c8f4f0`).** `build/ux-001-acceptance-06d613b/TB-3 Standalone Editor.exe` neben dem Ordner `PatternLab`, SHA-256 `1e4631eff2a332f685579167890df09805f3a82292d619bb2a889e6070a6c721`. Der Fenstertitel lautet `TB-3 Standalone Editor – ABNAHMEBUILD Gesamtpatch-Transfer` (Starttest mit `--offline-data-dir`). Produktbuild aus demselben Stand: `build/public-v0.3.0/TB3Editor_artefacts/Release/TB-3 Standalone Editor.exe`, SHA-256 `3f2b318ca97dc3d8c8d7b0bb5d1efb31611d4cd699d1393b5d4b3933b371e30d`, Fenstertitel ohne Zusatz, Transfer gesperrt. Beide Builds sind lokale Artefakte. Die älteren Abnahmebuilds nicht mehr verwenden.

**Anwenderabnahme (ca. 5 min) · nur noch musikalische Wirkung und Speicherschutz.** Die Geräteseite ist durch Probe und Tests belegt: Blöcke, EFFECT-Ziel, vier Controller, keine überschreibenden CCs, Receive nach Soundwechsel. Offen sind nur Höreindruck und der Schutz der gespeicherten Sounds. Den Editor mit `--diagnostics` starten, leise beginnen und **am Gerät nichts speichern**.

1. Verbinden. Am Gerät einen gespeicherten Sound A wählen, das Pattern laufen lassen und Cutoff, Resonance und Accent auf deutlich hörbare Stellungen drehen. **Receive**, dann **Save**.
2. Am Gerät einen deutlich anderen Sound B wählen, Pattern weiterlaufen lassen. In Library das Preset aus Schritt 1 wählen, **Load → Übertragen**. Erwartet in der Statuszeile: `… sent · 4/4 blocks verified identical · … · EFFECT-Ziel bestätigt`. **Hörprobe:** Klingt es wie A, mit gleichem Decay, Filter, Accent und Effekt, und wirkt der EFFECT-Regler wie in A? Regler danach nicht berühren: Ein berührter Regler übernimmt sofort seine Stellung.
3. **Speicherschutz:** Am Gerät einen anderen Sound und danach wieder B wählen. Erwartet: B klingt wie vor Schritt 2, der Load hat den gespeicherten Sound nicht verändert. Ebenso A kurz anwählen: unverändert.
4. **Export diagnostics.** Rückmeldung: je Schritt OK oder Abweichung, die Statuszeile aus Schritt 2 und den Diagnoseordner.

Der Schutz ungespeicherter Editor-Änderungen beim Load ist durch Regressionstests belegt (`ux001ux002PresetWorkflow`, `ux001HardwareAcceptanceReplay`) und nicht Teil dieser Abnahme.

**Anwenderabnahme vom 12.12.2026 (Build `06d613b`) · bestanden.** Alle vier Schritte wurden bestätigt: Receive und Save von Sound A, Load mit Übertragung auf Sound B samt Hörprobe, Speicherschutz am Gerät sowie Diagnoseexport. Das Session-Log belegt:

- Receive (22:43:17) las die vier Controller aus dem aktiven Sound: `accent=100 cutoff=72 env-mod-x=0 resonance=20`. Fünf nicht lesbare Controller-Werte blieben außerhalb des Presets.
- Save um 22:43:20 legte `patch-31aa8209b2f1ff56-110.tb3patch` an.
- Load mit Übertragung um 22:43:53:
  - `Send finished: 8/8 sent · 4/4 blocks verified identical`, kein Block abweichend, keiner offen oder fehlgeschlagen;
  - genau die vier Controller-Writes CC 16 = 100, CC 74 = 72, CC 12 = 0, CC 71 = 20, also die beim Receive gelesenen Werte;
  - danach eine frische Lesung des EFFECT-Ziels: `0x45`, bereits zugewiesen.

Gesicherte Nachweise unter `artifacts/ux001-acceptance-06d613b-20261212/` (mit `SHA256SUMS`):

- `session-log.txt` `c783d055…828961`
- `capability-report.txt` `acee82e8…847289`
- `_logs_12-12-26_2.rar` (Export des Anwenders) `01b10258…f21811`
- `Library/patch-31aa8209b2f1ff56-110.tb3patch` `577bed89…16e8`

**Freigabe im Produkt.** Der Gesamtpatch-Transfer (`Load` mit Übertragung, `Send`) ist im Produkt freigegeben. Der Schalter `TB3_PATCH_TRANSFER_ACCEPTANCE` und der Fenstertitelzusatz entfallen. Die App gibt die Engine beim Start frei (`MainComponent`). Die Engine selbst startet weiter gesperrt; die Tests prüfen das Sperrverhalten mit ausdrücklich gesperrter Engine. `Send` überträgt den Arbeitsstand über denselben geprüften Weg (`sendToDevice`) wie Load. Hörprobe und Abnahme betrafen den Load-Weg.

Regressionstests nach der Freigabe:

- 18/18 CTest-Fälle bestanden, dazu 12 Python-Tests der UX-001-Proben und 9 aus #1.
- Handbücher neu generiert und validiert, Offline-Browserprüfung DE/EN/FR (Desktop und Mobil) bestanden.
- Hardwaretests wurden nicht wiederholt: Die Änderung betrifft nur die Freigabe in der App, nicht den Übertragungsweg.
- Produktbuild: `build/public-v0.3.0/TB3Editor_artefacts/Release/TB-3 Standalone Editor.exe`, SHA-256 `0ca5de0ec6f113edebfd9d665547fdb3652e56ba21e56c285319e5a4c41d5612`, Fenstertitel `TB-3 Standalone Editor` (Starttest mit `--offline-data-dir`). Er ist ein lokales Artefakt, kein Release.
- PR #13 ist gegen `main` konfliktfrei: `main` hat seit dem Abzweig `a3f5d50` keine neuen Commits.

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

## UX-006 benannte Pattern-Dateien (Issue #6)

`tb3_pattern_lab_tests` prüft hardwarefrei mit `FakeMidiTransport`: exakte A/B-DTO-Roundtrips über 1 und 64 Steps einschließlich Note/Tie/Rest, Pitch, Accent, Slide, Tempo, Steps-per-Beat, Generator-/Metadaten und unbekannten Feldern; versionierten Einzel-Pattern-Umschlag; No-Clobber ohne Freigabe einschließlich eines erst in der Commit-Phase entstehenden Ziels mit unveränderten Fremd-Bytes; bestätigten atomaren Replace mit injiziertem Commit-Fehler; Ablehnung falscher Versionen, Slots und Recovery-Formate sowie reservierter `current/previous`-Ziele trotz Replace-Freigabe. Der Controllerfall prüft getrennte A/B-Save-As-Ziele, Abbruch und bestätigtes Ersetzen beim Load, erhaltenes Gegenpattern und unveränderte Wiedergabe-/KEEP-Auswahl, WebView-Übergabe, Format-/Parsefehler ohne Teilmutation sowie null zusätzliche MIDI-/SysEx-Nachrichten und keine Library-Dateien. `tb3_main_component_tests` prüft die sichtbaren Save/Save-As/Load-Aktionen, ihr Layout bei 720/900/1280 Pixeln Breite, die Entkopplung des Datei-Zielselektors von Playback sowie Save As nach Endungsergänzung: Der Dialog nennt den finalen Pfad, Abbruch verändert weder Bytes noch Zuordnung, erst die Bestätigung ersetzt genau dieses Ziel; neue normalisierte Pfade werden ohne Replace-Dialog angelegt. Die übrigen Pattern-Lab-, SMF-, PRM-, Recovery- und Sicherheitsfälle laufen im selben CTest-Satz weiter.

**Unabhängige praktische Abnahme am 29.12.2026 (bestanden).** Für den WebView2-Release-Build `830f661a7c01b9ecc6b535712ddced2434599061` wurden alle Abnahmetests **A-01 bis A-06** unabhängig geprüft und bestanden. Der Nachweis bezieht sich auf diesen Build; zuvor waren der vollständige Release-CTest-Lauf mit 18/18 und der echte WebView2-Selbsttest ohne Fehler bestanden.

## UX-007 externe MIDI Clock (Issue #3, 12.12.2026)

Drei getrennte Nachweisstufen; Stand vom 12.12.2026, Hardware-Abnahme und Nachabnahme siehe Abschnitt 29.12.2026.

**1. Deterministische Protokollvalidierung (erbracht).** `ExternalClock` mit injizierten Zeitstempeln (Flanken, Position, Tempofenster, Signal-Timeout, SPP, Reset); Controller gegen den Fake-Transport: nur Scharfschalten ohne Ausgabe, Step 1 auf dem ersten `F8` nach `FA`, 6 Clocks je Step über Tempowechsel 60/120/180 BPM, Einstieg an der Loop-Grenze (laufender Transport, `FB`, SPP), A/B-Wechsel, `FC`, Clockverlust, Verbindungsverlust ohne Neustart, 1:1-Weiterleitung an die TB-3 ohne eigene Clock-Bytes. Alle 18 CTest-Fälle bestanden (inklusive der Bestandstests zu #2 und internem Transport), dazu die 9 Python-Probe-Tests zu #1.

**2. Reale Ports und echte Oberfläche (teilweise).**
- Windows-Eingänge: `StudioRack`, `SG Device I/O`, `TB-3`, `TB-3 CTRL`. StudioRack und SG Device I/O liefern eigene Ausgaben nicht am Eingang zurück (je 24 `F8` gesendet, 0 empfangen); ein Loopback ohne Zusatzsoftware existiert nicht.
- Die TB-3 sendet auf `TB-3` dauerhaft eigene Clock (gemessen 130 BPM, 260 `F8` in 5 s). Sie ist kein externer Taktgeber; an die TB-3 zurückgeleitet wird sie nie (Schleife), A/B darf ihr folgen, wo sich der Port öffnen lässt.
- Release-Build mit isoliertem Datenordner: Clock-Quelle Extern wählbar, Portliste, Öffnen von `SG Device I/O`, Status `kein Eingang geöffnet` → `kein Signal`, Start ohne TB-3 gesperrt.
- Empfang echter `F8` am realen Port: am 29.12.2026 mit MX-1 nachgewiesen (139 BPM, auch nach erneutem Öffnen). Prüfwerkzeuge (nur Eingang): `tools\ux007_clock_probe.ps1` und `tb3_main_component_tests --clock-port "<Name>" <Sekunden>` (produktive `ClockInputPort`/`ExternalClock`).

**3. Musikalische Anwenderabnahme (bestanden am 29.12.2026, siehe unten).** Benötigt TB-3 und einen externen Taktgeber auf einem Nicht-TB-3-Eingang. Prüfen: Start/Stop/Tempowechsel hörbar synchron für A/B und für die TB-3-Sequenz (AUTO, Weiterleitung), Sound-Regler während der Wiedergabe, kein Start nach Reconnect.

**Topologie.** `Taktgeber → (eigener Windows-MIDI-Eingang) → Editor → USB-Port TB-3 → TB-3`. Die Clock darf nicht zusätzlich direkt zur TB-3 geführt werden (zwei Taktwege). Auf demselben PC braucht eine DAW dafür ein virtuelles MIDI-Kabel (zusätzliche Software, freigabepflichtig) oder ein physisches Interface; ein anderes Gerät am MIDI-Interface genügt ohne Zusatzsoftware.

**Bewertete Grenzen.** SPP wirkt nur im Stopp (dort sendet der Standard ihn); Positionssprünge im Lauf werden ignoriert. TB-3-Sequenz und A/B laufen bewusst nicht gleichzeitig (monophones Instrument, Doppeltrigger); beide hängen am selben Taktgeber. `FB` wird an die TB-3 weitergereicht, ihre Reaktion darauf ist ungeprüft.

**Persistenz.** Quelle und Port stehen in `clock-source.json` im Datenordner. Wiederherstellung öffnet nur den Eingang; sie schaltet nicht scharf, startet nicht und sendet nichts (Test `UX-007 clock source and port are restored without any start`). Findet sich die Port-Kennung nicht, gilt ein eindeutiger gleicher Portname.

**TB-3-Clock-Eingänge.** Die frühere pauschale Sperre ist entfallen. Gesperrt bleibt nur die Weiterleitung eines TB-3-Eingangs an die TB-3. Ob ein Port doppelt geöffnet werden kann, entscheidet das Betriebssystem.

### Hardware-Abnahme 29.12.2026 und Findings F-01/F-02

Abnahme mit MX-1 als Master (Build `356c6787fffa`): 8 von 10 Hauptprüfungen PASS, zwei PARTIAL. Beide Findings sind behoben. **Nachabnahme bestanden:** Der Anwender (Andreas Post) bestätigte am 29.12.2026 die Abnahme von Build `ef31807bb86d` (EXE-SHA-256 `c7a1e8a4630ab4e1ffb0ccc5e4d5ae6ba16a15ea311f1c653907fb59555254f8`). Vorgegeben waren drei Prüfungen: TB-3 bzw. MX-1 bei externer Clock trennen und wieder verbinden sowie BPM bei laufendem TB-3-Sequencer eintippen; die Bestätigung erfolgte insgesamt, ohne Einzelprotokoll. Ungetestet bleibt die gemeinsame Portnutzung mit anderen Anwendungen (Traktor, Bitwig).

**F-01, Clock-Eingang bleibt stumm.** Der Editor führte einen Eingang als offen, dessen Handle durch eine Neuanmeldung des USB-Geräts tot war; nichts überwachte ihn. Belege: Windows meldete die TB-3 zuletzt um 16:45:58 neu an (Session-Log: Verlust 16:45:51, Identity 16:46:01), den **MX-1** dagegen um 16:56:13 ab und ab 16:56:49 wieder an, unmittelbar vor `kein Signal` (ca. 16:58). Im Zeitfenster des Findings ist also nur ein MX-1-Neuanschluss nachweisbar, kein TB-3-Neuanschluss; ob ein TB-3-Reconnect allein den Eingang stört, ist nicht belegt. `ClockInputRecovery` deckt beide Fälle ab: Port verschwunden → schließen; wieder gelistet → öffnen (höchstens alle 2 s); offen, aber stumm nach Signalverlust oder geänderter Portliste → genau einmal neu öffnen. Ein liefernder Eingang wird nie angefasst, ein ruhender Master nicht wiederholt neu geöffnet. Das Session-Log vermerkt Verlust und Wiederöffnen. Eine scharfe Weiterleitung überlebt das Wiederöffnen; verschwindet der Port ganz, endet sie und braucht erneut Play.

**F-02, Tippen im BPM-Feld stoppt die TB-3.** Das Feld übergab jeden Zwischenwert (`1` → `13` → `139`, leer → `130`). Bei 1 BPM ist das nächste `F8` erst nach 2,5 s fällig (Test vor dem Fix: 1 `F8` in 400 ms statt rund 20), die TB-3 verliert die Clock. **Vorbestehend:** Bundle (SHA-256 `bc37e61a…`) und native Übernahme sind in `649aa09` (0.3.0), `main` und `356c678` identisch. Behoben im Feld und zusätzlich im Controller: Während der Wiedergabe behalten Werte außerhalb 40–300 das aktive Tempo.

Tests: `UX-007 F-01 …` (`tb3_main_component_tests`), `UX-007 F-02 …` und das Wiederöffnen im Relay-Test (`tb3_pattern_lab_tests`). Das ausgelieferte Bundle prüft mit echten Tastendrücken (nicht Teil von CTest): `node tools\test_pattern_lab_bpm_browser.mjs "<Edge oder Chromium>"`.

### Abschluss UX-007 (29.12.2026)

UX-007 ist einschließlich der Generator-Nebenaufgabe abgeschlossen. Issue #3 ist geschlossen, die Änderungen sind mit `409a731` in `main`. Ein Release wurde nicht erstellt.

- **Generator:** Der F-02-Fix ist als `3125609` in Generator-`main` integriert. Der Release-Build daraus ist byteidentisch mit `assets/pattern-lab/` (Hashes in `BUNDLE.md`). Generator-`main` steht auf `f930caa`; die beiden Commits danach betreffen nur Workflow und Skriptrechte.
- **GitHub-Workflow:** „V5 PR CI“, Lauf Nr. 1, am 29.12.2026 vom Anwender manuell auf `main` (`f930caa`) gestartet, Ergebnis Success in 41 s: `verify-quick` bestanden (23 s), `verify-full` bestanden (31 s), 19/19 Testdateien und 171/171 Tests. Nachweis ist ein Screenshot der Laufübersicht; das Repository ist privat, die Job-Logs wurden nicht eingesehen. Der Workflow vergleicht keine Bundle-Hashes.

Offene Restpunkte und nicht geprüfte Fälle stehen getrennt in [technical-debt.md](technical-debt.md).

### Verfügbares Equipment (geprüft 12.12.2026, ohne angeschlossene Geräte)

| Gerät | Als Taktgeber für den Editor | Stand |
|---|---|---|
| Roland MX-1 | erste Wahl: USB-MIDI, Master bei MIDI-Clock-Einstellung `InT` (Herstellerangabe) | am 29.12.2026 als Taktgeber abgenommen |
| Roland TR-8 | USB-MIDI oder DIN MIDI OUT | TR-8-Treiber nicht installiert; kein DIN-Interface nachgewiesen |
| Traktor S4 MK3 / Traktor Pro | Software-zu-Software: benötigt einen virtuellen Port (loopMIDI, nicht installiert) | nicht getestet |
| Roland TB-3 | Zielgerät; Eigen-Clock ist kein externer Master | gemessen 130 BPM |

Ohne zusätzliche Software steht damit mit MX-1 ein geeigneter Taktgeber bereit. loopMIDI ist nur für Traktor oder eine DAW auf demselben PC nötig (laut Hersteller Windows 7–10, mehrere Anwendungen je Port; hier ungeprüft; Installation freigabepflichtig).
