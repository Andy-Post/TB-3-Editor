# Quellenlage

## Offizielle Primärquellen

Die Roland-Dokumente wurden vor der Implementierung geprüft. Aus Gründen der Weiterverteilungsrechte sind sie nicht Bestandteil dieses Repositorys; ihre Prüfsummen und öffentlichen Fundorte werden hier festgehalten.

| Dokument | Version | Datum | SHA-256 | Fundort |
|---|---:|---:|---|---|
| Roland TB-3 MIDI Implementation, `TB-3_MI_1.pdf` | 1.10 | 2014-07-04 | `691ec88de3202127c70a8a45109c88ec05ae84ae728888de44ce721f94be778f` | <https://static.roland.com/assets/media/pdf/TB-3_MI_1.pdf> |
| Roland TB-3 Owner's Manual, `TB-3_OM.pdf` | keine Versionsnummer im Dokument | 2014 | `e57d219112cdb5e9a2a5229dfbf02cfc861fdeebdb9ca5cbc4be4c7482d14252` | Roland-Produktdokumentation; lokale Prüfkopie nicht weiterverteilt |

## Verwendete Fundstellen

- MIDI Implementation 1.10, Seite 1, „Data Transmission“: Model-ID `00H 00H 7BH`, RQ1-/DT1-Struktur, Device-ID sowie Address-/Size-Felder.
- MIDI Implementation 1.10, Seite 2, „Identity Reply Message (TB-3)“: Identity Request und Reply-Frame.
- MIDI Implementation 1.10, Seiten 2–4, „Parameter Address Map“ und „EFX List“: offizielle Adressen, Längen, Rohbereiche und Effektbedeutungen.
- MIDI Implementation 1.10, Seite 5, „Example of an Exclusive Message and Calculating a Checksum“: Referenzframes und Roland-Checksumme.
- Owner's Manual, „MIDI and Other Settings“ sowie „Synchronizing with Other MIDI Devices“: MIDI-Kanal, Clock Source und empfangene Clock-/Start-/Stop-Nachrichten.

## Grenzen

Nicht dokumentierte Program-, Pattern- oder Tone-Steuerung sowie Firmware- und Bootloader-Kommandos werden nicht aus ähnlichen Roland-Geräten abgeleitet. Die optionale Extended Layer verwendet ausschließlich den separat attribuierten Dope-Robot-RE-Ausschnitt und vermischt ihn nicht mit der offiziellen Map.

Der direkte Pattern-Puffer ist zusätzlich aus der Originaldatei **Dope Robot Editor 2.21** (`https://doperobot.com/TB-3%20Editor%202.21.bpanelz`, SHA-256 `65fe7f6a15b223dbe06451197026c8da44de346bd3cd3c6ca44b742709ed47c7`) verifiziert. Die extrahierte `LoadPattern`-Funktion belegt fünf Frames mit insgesamt 196 Bytes und die separaten Step-Blöcke. Diese Inoffizielle Quelle beweist Framing und Mapping, aber weder physische Slotwahl noch Kaltstartpersistenz oder Nachbarschaftssicherheit. SYSEX-P4 belegte Live-Übernahme ohne dauerhafte PRM-Speicherung. SYSEX-P5 belegte anschließend für Slot 34, Step 1, Pitch Persistenz nach einem REALTIME-REC-Druck bei STOP, regulärem Kaltstart und Cold-RQ1; Rolands Tutorial „Press REALTIME REC to save“ wurde über eine archivierte Originalfassung geprüft. SYSEX-P6 bestätigte anschließend den vollständigen 196-Byte-Fünfblocktransfer auf Slot 34 einschließlich aller Live-/Cold-Blöcke, finalem PRM und 63/63 Nichtziel-Slots. Der Transfer ist mit dem an P5/P6 belegten REALTIME-REC-/Kaltstart-Speichervorgang freigegeben; musikalische F2-/F4-Semantik bleibt als getrennte R2-Mappinggrenze dokumentiert.

Auffälligkeiten der Primärquelle werden nicht stillschweigend korrigiert: Seite 2 enthält einmal die fremde Bezeichnung „SH-01“; Model, Titel, Model-ID und TB-3-Tabellen identifizieren das Dokument dennoch eindeutig. Für die sieben Controller-Einträge dokumentiert die Tabelle keine allgemeine Senderichtung und keine Skalierung zwischen CC-Werten und internen Nibble-Pair-Werten.
