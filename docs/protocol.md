# Offizielles TB-3-Protokoll

Quelle der portierten Fakten ist `TB-3_MI_1.pdf`, Version 1.10. Die bestehende `PARAMETER-MAP.md` und `SYSEX-MAP.md` bleiben die ausführlichen Quellenbelege.

- Hersteller: `41`
- Model-ID: `00 00 7B`
- Standard Device-ID: `10`, Broadcast: `7F`
- RQ1: `11`, DT1: `12`
- Checksumme: `(128 - (Summe mod 128)) mod 128`

Für die vier offiziellen Blöcke wurde am 15.09.2026 auf einer realen TB-3 jeweils eine passende, checksum-valid DT1-Antwort auf RQ1 beobachtet:

| Block | Start | Größe |
|---|---|---:|
| Patch | `00 20 00 00` | `0x21` |
| Distortion | `00 20 10 00` | `0x07` |
| EFX 1 | `00 20 20 00` | `0x1A` |
| EFX 2 | `00 20 30 00` | `0x16` |

Die sieben Controller-Adressen sind Nibble-Pairs 0…255. Reale RQ1-Probes ergaben 7/7 formal passende, checksum-valid DT1-Antworten. Nach deutlichen Hardware-Regleränderungen blieben diese Antworten jedoch bytegleich auf Wert 0. Daher ist nur `response-present = AVAILABLE`; `live-state-readable = UNAVAILABLE` für den beobachteten Versuch. Der Core ignoriert diese Daten als State-Quelle. Der UI-/CC-Weg bleibt strikt 0…127; eine unbelegte Skalierung zwischen beiden Räumen wird nicht erfunden. Die Performance-Oberfläche enthält außerdem die offiziellen CCs 1, 11, 68, 69, 102 und 103.

Jeder Parameter kann unabhängig einen `LiveControlEndpoint` und einen `StoredEndpoint` besitzen. Der Live-Endpoint hält MIDI-Kanal, CC sowie getrennte Device→Host-, Host→Device- und Echo-Capabilities. Der Stored-Endpoint hält SysEx-Adresse sowie Read-, Write- und Verify-Capability. Diese Statuswerte stammen ausschließlich aus realen Befunden; die älteren `ReadCapability`-/`WriteCapability`-Felder beschreiben lediglich den Vertrag der jeweils ausdrücklich bezeichneten Protokollquelle und sind keine Hardwareevidenz.

Für Live-Controls ist die bloße Existenz eines CC-Mappings keine Schreibfreigabe. `Tb3Engine` sendet ausschließlich bei `LiveControlEndpoint.hostToDevice == AVAILABLE`. Dies gilt nach den realen Gates vom 16.–17.09.2026 für Cutoff, Resonance, Accent, Effect, ENV MOD X/Y, Tuning sowie Scatter Type/Depth. Andere nicht getestete CC-Funktionen bleiben ausgangsseitig blockiert.

Aktueller evidenzbasierter Ausschnitt:

| Parameter | Endpoint | Read/Input | Write/Output | Verify/Echo |
|---|---|---|---|---|
| Cutoff | Live CC 74, Kanal 2 | `AVAILABLE` | `AVAILABLE` | Echo `UNAVAILABLE` |
| Resonance | Live CC 71, Kanal 2 | `AVAILABLE` | `AVAILABLE` | Echo `UNAVAILABLE` |
| Accent | Live CC 16, Kanal 2 | `AVAILABLE` | `AVAILABLE` | Echo `UNAVAILABLE` |
| Effect | Live CC 17, Kanal 2 | `AVAILABLE` | `AVAILABLE` | Echo `UNAVAILABLE` |
| ENV MOD X/Y | Live CC 12/13, Kanal 2 | `AVAILABLE` | `AVAILABLE` | Echo `UNAVAILABLE` |
| Tuning | Live CC 104, Kanal 2 | `UNTESTED` | `AVAILABLE` | Echo `UNAVAILABLE` |
| Scatter Type | Live CC 68, Kanal 2 | `UNAVAILABLE` | `AVAILABLE` | Echo `UNAVAILABLE` |
| Scatter Depth | Live CC 69, Kanal 2 | `UNAVAILABLE` | `AVAILABLE` | Echo `UNAVAILABLE` |
| Distortion Drive | Stored `00 20 10 02` | `AVAILABLE` | `AVAILABLE` | Verify `AVAILABLE` |
| übrige Parameter in vier RQ1-Blöcken | Stored | `AVAILABLE` | `UNTESTED` | `UNTESTED` |

Der Universal Identity Reply `F0 7E 10 06 02 41 7B 02 00 00 00 03 01 00 F7` wird anhand Hersteller `41`, Family Code `7B 02` und Family Member `00 00` als Roland TB-3 erkannt. Die Software-Revision-Bytes `00 03 01 00` bleiben Rohdaten und werden nicht als Firmware interpretiert.

T2 bestätigte für reale manuelle Hardwarebewegungen auf MIDI-Kanal 2: Cutoff CC 74, Resonance CC 71, Accent CC 16, Effect CC 17 sowie ENV MOD X/Y als gekoppeltes Paar CC 12/13. Diese Nachrichten erschienen auf `TB-3` und `TB-3 CTRL`. Scatter-Bewegung erzeugte im gestoppten und laufenden Test keine unterscheidbare ausgehende CC-68/69-Nachricht. CC 102/103 und Noten während der Wiedergabe waren auch ohne Padberührung vorhanden und gelten deshalb als Pattern-Ausgabe, nicht als Scatter-Evidenz.

Reversible Host→Device-Tests bestätigten zunächst Cutoff CC 74 und Effect CC 17 auf Kanal 2 über beide Output-Ports. Am 17.09.2026 wurden Resonance CC 71, Accent CC 16 und ENV MOD X/Y CC 12/13 ebenfalls mit hörbarer Wirkung und erfolgreichem Restore bestätigt. Für keinen der sechs Performance-CCs erschien ein Echo auf `TB-3` oder `TB-3 CTRL`. Die Output-Port-Differenzierung der ergänzten vier Tests wurde im übermittelten Befund nicht weiter spezifiziert und wird nicht erfunden. Ebenfalls am 17.09.2026 bestätigte ein separater Test Tuning CC 104 auf Kanal 2 über Output `TB-3`: die Sequenz `WRITTEN`-Baseline 64 → 32 → 64 → 96 → Baseline 64 erzeugte eindeutige Tonhöhenänderungen; auf keinem der beiden Inputs erschien ein CC104-Echo. Scatter Depth CC 69 wirkte über Output `TB-3` mit Baseline 0 und den Werten 32/64/96 deutlich hörbar. Scatter Type CC 68 zeigte bei Depth nahe 0 keine hörbare Wirkung, erzeugte aber bei kontrollierter Depth 64 mit den Werten 0/16/32/48/64/80/96/112 sehr deutliche unterschiedliche Effekte. Auch CC68/69 erschienen auf keinem Input als Echo. Die Originalzustände blieben `UNKNOWN`; finale Baselines waren nur `WRITTEN`. Daraus folgt weder eine Hardware→App-Fähigkeit für Tuning oder Scatter noch eine Aussage zu anderen Output-Ports. Gerätewirkung und Echo bleiben getrennte Eigenschaften; andere CCs bleiben ungetestet.

Die Eingangsrouting-Reihenfolge trennt Clock/Realtime, CC, Notes, SysEx und sonstige Diagnostics vor jeder State-Änderung. Nur ein auf Kanal 2 gemappter Parameter-CC kann `OBSERVED/LIVE` erzeugen. Clock und Notes werden diagnostisch protokolliert, verändern aber keinen Parameter-State. Da Patternbetrieb ebenfalls CCs und Notes erzeugt, wird ein Geräte-CC nicht als manuelle Benutzeraktion bezeichnet.

ENV MOD bleibt in der Protocol Map als zwei unabhängige Endpoints (X/CC 12 und Y/CC 13) erhalten. Das PresentationSchema ordnet beide dem logischen Control `env-mod-xy` mit expliziten Dimensionen `X` und `Y` zu. Eine Achse kann dadurch allein beobachtet und dargestellt werden; gemeinsame Ankunft wird nicht vorausgesetzt.

Für `distortion-drive` an `00 20 10 02` ist die reversible Sequenz `Read 0 → Write 1 → Read 1 → Restore 0 → Read 0` real bestätigt. Der separate Hardwarebefund für EFX 1 Tremolo Level steht unten.

EFX 1/2 besitzen eine zentrale, typabhängige Slot-Matrix aus der offiziellen EFX-Liste. Name, Nutzbarkeit und Wertebereich eines Slots werden aus dem beobachteten/geladenen EFX-Typ abgeleitet und vor jedem Einzel-DT1 geprüft.

Für EFX 1 = Tremolo (Typ 4) bezeichnet Roland die Slots 5, 6, 7 und 9 als BPM Sync, Shape, Depth und Level. Die DT1-Adressen enden auf `0A`, `0C`, `0E` und `12`. Das offizielle Slot-9-Format sind zwei Nibbles für den Bereich 0–100. Die reale TB-3 meldete im offiziellen EFX-1-Block an `00 20 20 00` für diesen Slot 0, während der Dope-Robot-Referenzdump den gespeicherten Wert 100, nach einem gezielten Write 64 und nach Rücksicherung wieder 100 meldete. [Roland TB-3 MIDI Implementation, S. 2–3](https://static.roland.com/assets/media/pdf/TB-3_MI_1.pdf) · [Hardwareprotokoll und Auswertung](testing.md#hardware-nachweis-des-dope-robot-level-pfads)

Der Editor verwendet für den Einzel-Edit von EFX 1 Tremolo Level genau den bestätigten DT1 an `10 00 10 20`, kodiert als ein 7-Bit-Datenbyte mit Wertebereich 0–100. Der Write setzt bestätigte TB-3-Identity, ausgelesenen Typ 4 und einen gültigen Referenzwert in derselben Verbindung voraus. Ein RQ1 an `10 00 10 00` mit `0x5F` Bytes liest den Level an Datenoffset `0x20`. Der Parser übernimmt ausschließlich diesen Wert aus einer korrelierten, checksum-valid Antwort für Typ 4. Andere Slots und EFX-Typen benutzen das bestehende Mapping. Komplette Patch-Sends verwenden den offiziellen Blockpfad und dessen bytegenaue Verifikation. [Dope-Robot-SysEx-Tabelle 1.4.1](https://www.doperobot.com/TB-3%20Sysex%20Implementation%20v1.4.1%20by%20Dope%20Robot.txt)

Codec und Parser prüfen Rahmen, Manufacturer, Device, Model, Command, 7-Bit-Daten, Checksumme und Whitelist. Die Anfrage-ID ist lokal für das Protokoll. DT1 enthält auf der Leitung keine Anfrage-ID. Gleiche Adresse und Länge können daher Antworten auf Wiederholungen derselben RQ1 nicht sicher unterscheiden. Der Tremolo-Referenzpfad verwirft Antworten ab Ablauf der Frist und sperrt nach einem Timeout weitere Referenzanfragen und Level-Writes bis zur Neuverbindung. Der Wiederanlauf liest den Gerätezustand und sendet keine ausstehenden Änderungen. [Roland TB-3 MIDI Implementation, S. 1–2](https://static.roland.com/assets/media/pdf/TB-3_MI_1.pdf)

## EFFECT-Regler-Zuordnung (UX-009)

Roland beschreibt die Wirkung des EFFECT-Reglers als soundabhängig. `CC17` und der offizielle Controller-Eintrag `00 10 00 06/07` bezeichnen den Reglerwert. Die Ziel-ID gehört zum Parameter-Assign-Block des aktiven Sound-Puffers. Dope Robot dokumentiert dafür `10 00 14 06/07` als zwei Nibbles in der Reihenfolge High/Low. [Roland Owner’s Manual](https://cdn.roland.com/assets/media/pdf/TB-3_OM.pdf) · [Roland MIDI Implementation, S. 2](https://static.roland.com/assets/media/pdf/TB-3_MI_1.pdf#page=2) · [Dope Robot v1.4.1, S. 13 und 20–26](https://www.doperobot.com/TB-3%20Sysex%20Implementation%20v1.4.1%20by%20Dope%20Robot.pdf#page=13)

Das Originalpanel 2.21 bezieht die ID aus Frame-Byte 17 und 18 (nullbasiert) der `10 00 14 00`-Antwort und verwendet sie als Index in `parameterIdTable`. Das Panel enthält außerdem einen DT1 an `10 00 14 06` mit zwei Nibbles. Das bestätigt die Implementierung im Panel. Der Editor schreibt diesen Endpunkt nur nach Live-Edit, bestätigter Identity, gelesenem bekanntem Originalziel und übereinstimmendem Vorab-Read, und er bestätigt das Ergebnis mit einer Lesung des Blocks `10 00 14 00` (18 Bytes). Die Hardware-Evidenz (18 Ziel-IDs setz- und rücklesbar, Restore des aktiven Puffers) steht in [testing.md](testing.md). Die Wirkung auf den Klang ist je Ziel nicht einzeln belegt. Die Anwenderabnahme steht aus. [Originalpanel 2.21](https://www.doperobot.com/TB-3%20Editor%202.21.bpanelz) · [Dope Robot, Parameter Recall](https://www.doperobot.com/howtodoperobot/2019/03/20/roland-tb-3-extended-features-parameter-recall/)

Der Editor fragt nach bestätigter TB-3-Identity auf Anforderung genau zwei Bytes an `10 00 14 06` ab. Die Antwort muss zu einer ausstehenden Anfrage vor Fristablauf passen und die Roland-Rahmenprüfung, Checksumme und Nibble-Prüfung bestehen. Ein Timeout sperrt weitere Zuordnungsanfragen bis zur Neuverbindung. Erkannter Program Change, erneutes Lesen der Patch-Blöcke und Trennen der Verbindung verwerfen die Anzeige. Nach einem Soundwechsel am Gerät erneut lesen, da eine Program-Change-Meldung für diesen Bedienvorgang hier nicht nachgewiesen ist. Die Zuordnung ist ein optionales Feld des lokalen Presets (`effectAssignment`, 8-Bit-ID 0–255 im JSON neben `blocks`). Sie ist keine `BlockId` und gelangt nicht in die generische Schreibliste. Ältere Presets ohne das Feld bleiben unverändert ladbar und lösen weder Lesen noch Schreiben der Zuordnung aus. **Erfassen:** Receive liest nach vollständigem Block-Read genau einmal die zwei Bytes `10 00 14 06` (nur RQ1) und speichert die ID, falls die Antwort gültig ist. Ohne bestätigte Identity oder ohne Antwort wird das Preset ohne Zuordnung gespeichert. Der Arbeitsstand (Speichern, Send) übernimmt entweder das mit **Load** geladene Ziel oder ein im aktiven Sound gelesenes bzw. verifiziert zugewiesenes Ziel. **Restore (derzeit nicht erreichbar):** Der Gesamtpatch-Send ist gesperrt (`patchSendReleased_ = false`). Der Restore ist deshalb im produktiven Client inaktiv und nur hardwarefrei per Test belegt. Seine produktive Freigabe und Hardwareabnahme gehören zur Presetverwaltung-Überarbeitung ([Issue #5](https://github.com/Andy-Post/TB-3-Editor/issues/5)). Der implementierte Ablauf: Nach einem vollständigen Send liest die Engine bei vorhandenem, verifiziert benanntem Preset-Ziel die aktive Zuordnung (falls noch nicht gelesen) und nutzt dann den bestehenden Schreibpfad mit Vorab-Lesung, Zwei-Byte-DT1 und Blocklesung. Bei gleichem Ziel, unbekanntem Preset-Ziel, unbekanntem Original-Ziel, Mismatch, Timeout oder gesperrtem Gerät erfolgt kein Write. Ein Soundwechsel, Receive oder Verbindungswechsel verwirft das Arbeitsziel. Persistent wird die Zuordnung auch hier erst durch Speichern am Gerät. [Rohframes und Abnahmeschritte](testing.md#ux-009--effect-regler-zuordnung)

Die UI nennt eine Auswahl übereinstimmender Quellen-IDs (in Hex) für LFO/VCF (`00`, `36`, `37`), Distortion (`45`–`48`), EFX 1 (`6A`, `6C`, `71`, `79`, `84`, `91`) und EFX 2 (`C9`, `CB`, `D8`, `F0`, `F9`). Die Namen sind Quellenangaben. Der aktive Sound lieferte `45`, in beiden Quellen Distortion Drive. Für `D0` widersprechen sich Panel und Tabelle (EFX 2 Chorus Depth bzw. Phaser Type). Diese ID, Quellenlücken und IDs außerhalb der geprüften Auswahl erscheinen mit ihrer Nummer als unbekannt. Die beiden Quellen wurden gegen das Originalarchiv mit SHA-256 `65fe7f6a15b223dbe06451197026c8da44de346bd3cd3c6ca44b742709ed47c7` abgeglichen. [Dope-Robot-SysEx-Tabelle 1.4.1](https://www.doperobot.com/TB-3%20Sysex%20Implementation%20v1.4.1%20by%20Dope%20Robot.txt)

## Direkter Pattern-Puffer nach Dope Robot Editor 2.21

Der separate Pattern-Pfad gehört nicht zur offiziellen Roland-Map und verändert deren vier Blöcke nicht. Quelle ist die verifizierte Originaldatei `TB-3 Editor 2.21.bpanelz` (SHA-256 `65fe7f6a15b223dbe06451197026c8da44de346bd3cd3c6ca44b742709ed47c7`). `LoadPattern` schneidet 196 Bytes in 16/45/45/45/45-Byte-Frames und sendet diese fünf Frames unverändert.

| Block | Adresse | DT1-Payload | RQ1-Größe |
|---|---|---:|---:|
| Settings: Triplet, Last Step, Gate Width | `30 00 00 00` | 3 | 3 |
| Pitch Steps 1–32 | `30 00 02 00` | 32 | **50** |
| Slide Steps 1–32 | `30 00 04 00` | 32 | 32 |
| Gate Steps 1–32, `0=ON`, `1=OFF` | `30 00 06 00` | 32 | 32 |
| Accent Steps 1–32 | `30 00 08 00` | 32 | 32 |

Einzel-Step-DT1 verwendet die Blockadresse plus dem nullbasierten Stepindex im niedrigsten Adressbyte und ein Datenbyte. Pitch ist im Originalpanel 12–108; die bereits abgenommene PRM-/Step-Transfer-Produktzuordnung bleibt enger bei 12–96. Es gibt keine Slotnummer in diesen Adressen und keinen belegten separaten Commit-Befehl.

`Tb3Engine` akzeptiert Pattern-DT1 nur als exakt erwartete Antwort auf einen ausstehenden Pattern-Request. Voraussetzungen sind bestätigte Identity, freie Übertragung, kein Playback und ein vollständiger Read in derselben Verbindung. Jeder Write verlangt zusätzlich eine bestätigte Slotwahl; Verify vergleicht alle fünf Blöcke. Erfolgreiche Live-Rücklesung wird ausdrücklich nicht als Persistenz gewertet; der produktive Abschluss führt deshalb durch REALTIME REC und regulären Kaltstart. SYSEX-P4 bestätigte am 28.11.2026 die Live-Pufferänderung 36→37 und 63/63 unveränderte Nichtziel-Slots im Live-Backup. Das Ziel-PRM nach dem ersten Power-Cycle blieb dagegen bytegleich zum Ausgangsstand bei Pitch 36: Persistenz **FAIL**. Der reguläre Cold-Read wurde nach dieser Abweichung nicht wiederholt oder fortgesetzt. SYSEX-P5 belegte anschließend für Slot 34, Step 1, Pitch einen engen Speicherweg: Ein REALTIME-REC-Druck bei STOP nach dem DT1 öffnete `rEC`-Aufnahmebereitschaft; ohne Noten oder laufende Aufnahme war Pitch 37 nach regulärem Kaltstart per RQ1 und im finalen PRM persistent, 63/63 Nichtziel-Slots blieben bytegleich. Der Druck ist keine allgemeine Save-only-Funktion. SYSEX-P6 bestätigte anschließend den vollständigen Fünfblocktransfer: exakte 196 Bytes, alle fünf Live-/Cold-Blöcke, finales PRM und 63/63 Nichtziel-Slots. Der produktive Transfer ist mit bestätigtem Zielslot und geführtem REALTIME-REC-/Kaltstart-Speichern freigegeben; F2-/F4-Wiremapping ist bestätigt, ihre musikalische Semantik folgt weiterhin R2. Kein Retry oder Restore erfolgt automatisch.

## Extended-/RE-Grenze

Undokumentierte Funktionen werden nicht in die offizielle Map gemischt. Dieselbe `ParameterRegistry` führt dafür `ProtocolClass` und `CapabilityStatus`; die gemeinsame Gate-Entscheidung ergibt `HIDDEN`, `EXPERIMENTAL` oder `NORMAL`. Offizielle Einträge bleiben davon unberührt. Ein RE-Eintrag kann nur bei ausdrücklich aktivierter Extended Layer sichtbar werden. `UNTESTED` und `UNAVAILABLE` bleiben verborgen, `EXPERIMENTAL` wird entsprechend gekennzeichnet und nur `RE_VERIFIED + AVAILABLE` wird normal und schreibbar behandelt.

Die Extended Layer ist standardmäßig aus. Aktivierung erzeugt weder RQ1 noch DT1 oder CC. Der automatische Initial-Read bleibt auf die vier offiziellen Blöcke begrenzt. Decoder-Whitelist, eingehende State-Übernahme, Einzelwrites, Patch-Load/-Send und Blockreads prüfen dasselbe Gate. Die stabile Host-API exponiert weiterhin ausschließlich offizielle Parameter.

Das Patchschema bleibt bei `schema: 1`. Nur wenn tatsächlich Extended-Werte vorhanden sind, kommt ein getrenntes Objekt hinzu:

```json
"extended": {
  "protocolVersion": 1,
  "values": {}
}
```

Offizielle Patches ohne dieses Objekt werden unverändert gelesen und geschrieben. Extended-Werte werden bei deaktivierter Layer weder geladen noch gesendet; unbekannte oder nicht verifizierte Einträge passieren die Registry-/Capability-Gates auch bei aktiviertem Opt-in nicht.

Der eng begrenzte Slice-12-RE-Ausschnitt stammt ausschließlich aus **Dope Robot – Unofficial TB-3 MIDI Sysex Implementation v1.4.1 (23.08.2024)**. Diese Quelle ist ausdrücklich inoffizielles Reverse Engineering und keine Roland-Dokumentation. Registry-Einträge, Block-Provenienz und Testausgabe führen sie deshalb ausschließlich als `RE/Extended`; die vier offiziellen Blöcke und ihre Evidenz bleiben unverändert getrennt.

| RE-Block | Start | Payload | Codec-erzeugtes RQ1 | Hardwareevidenz 26.09.2026 |
|---|---|---:|---|---|
| Extended LFO | `10 00 00 00` | 13 Byte (`00 00 00 0D`) | `F0 41 10 00 00 7B 11 10 00 00 00 00 00 00 0D 63 F7` | `RE_VERIFIED + AVAILABLE`; exakter 13-Byte-Read und Retrigger-Restore bestätigt |
| Extended VCF | `10 00 0A 00` | 11 Byte (`00 00 00 0B`) | `F0 41 10 00 00 7B 11 10 00 0A 00 00 00 00 0B 5B F7` | `RE_VERIFIED + AVAILABLE` ausschließlich für den exakten 11-Byte-Read |

Die veröffentlichten RQ1-Frames werden nicht als Raw-Konstanten gesendet. Tests belegen, dass der vorhandene `RolandCodec` aus Adresse und Größe exakt diese Frames einschließlich der Checksummen `63` und `5B` erzeugt. DT1-Antworten durchlaufen denselben Decoder, die Extended-Whitelist sowie zusätzlich exakte Adress-, Payloadlängen- und Parameterbereichsprüfungen.

Der LFO-Block enthält die 13 belegten Bytes Rate, Delay, Saw, Square, Triangle, Sine, CV Offset, S&H, Depth VCO/VCF/VCA (`0..127`) sowie BPM Sync und Retrigger (`0|1`). Der VCF-Block enthält drei kanonische Nibble-Pairs für Cutoff, Resonance und Envelope Depth (`0..255`) sowie Attack, Decay, Sustain, Release und Key Follow (`0..127`). Es wurden keine weiteren RE-Blöcke ergänzt.

Als einziger schreibbarer RE-Endpunkt ist `LFO RETRIGGER` an `10 00 00 0C` mit `0|1` registriert. Alle anderen LFO- und sämtliche VCF-RE-Parameter bleiben technisch read-only. Der reale T4-Lauf bestätigte nur für Retrigger `Baseline 0 → Write 1 → Read 1 → Restore 0 → Read 0`; der vollständige finale LFO-Payload war bytegleich zur persistenten Baseline. Der reguläre Editor-/Patch-Pfad erlaubt diesen Endpunkt nur nach ausdrücklichem Extended-Opt-in und expliziter Benutzeraktion; die Host-API exponiert weiterhin keine RE-Parameter.
