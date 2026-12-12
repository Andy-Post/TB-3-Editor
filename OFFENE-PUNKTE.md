# Offene Punkte

Die funktionale Standalone-Abnahme U1/U2 ist bestanden. Folgende Punkte bleiben Produkt- oder Liefergrenzen und erfordern durch die Repository-Trennung keine erneute Hardwareabnahme:

1. **Titelleisten-Verzögerung:** Die bekannte Verzögerung der Standalone-Titelleiste ist ein nicht abnahmeblockierender UI-Restpunkt.
2. **CC-Dokumentation und Skalierung:** Die offizielle MIDI Implementation dokumentiert weder für alle CCs eine Senderichtung noch eine allgemeine Abbildung von CC `0..127` auf interne Werte `0..255`. Der Editor extrapoliert diese Zusammenhänge nicht.
3. **Nicht bestätigte CC-Funktionen:** Nicht ausdrücklich freigegebene CC-Ausgänge bleiben gesperrt. Fehlendes Echo wird nicht mit fehlender Gerätewirkung gleichgesetzt.
4. **Plattformen und Topologien:** Abgenommen ist Windows x64 mit direkter USB-Verbindung. Andere Betriebssysteme, MX-1/AIRA-Link, Split-Routing, Audio-Return, Latenzausgleich und allgemeine Multi-Client-Eigenschaften werden nicht pauschal als abgenommen behauptet.

Nicht implementiert sind Program Change, Pattern-/Tone-Auswahl, Factory Reset und Firmware-/Bootloader-Kommandos. Der direkte Fünfblock-Patterntransfer auf den aktuell am Gerät gewählten Slot ist nach SYSEX-P6 mit 196-Byte-Live-Verifikation und geführtem REALTIME-REC-/Kaltstart-Speichervorgang freigegeben. P6 bestätigte alle fünf Blöcke persistent und 63/63 Nichtziel-Slots; musikalische F2-/F4-Semantik folgt dem bestehenden R2-Mapping. Andere Slots wurden nicht einzeln hardwaregetestet. Andere nicht freigegebene undokumentierte Adressen bleiben ausgeschlossen.

**EFFECT-Zuweisung und Presets:** Die Zuordnung ist optionales Preset-Feld (Receive, Save, Load). Die Wiederherstellung am Gerät nach Load-Transfer ist implementiert und hardwarefrei getestet, im Produktbuild aber mit dem gesperrten Gesamtpatch-Transfer inaktiv. Die Anwenderabnahme der Zuweisung ist bestanden.

**Presetverwaltung (UX-001/UX-002):** Ursache der doppelten Presetnamen belegt und behoben; Receive schreibt keine Datei mehr, Load schützt ungespeicherte Änderungen ([#4](https://github.com/Andy-Post/TB-3-Editor/issues/4), [state-model.md](docs/state-model.md#ux-002--doppelte-presetnamen)). Der Load-Transfer ([#5](https://github.com/Andy-Post/TB-3-Editor/issues/5)) ist nur im Abnahmebuild freigegeben. Offen ist die Hardware-Abnahme (Receive ohne Datei, Save als neues Preset, Load-Schutz, Transfer, Rücklesung, EFFECT-Ziel-Wiederherstellung, musikalische Wirkung, älteres Preset ohne Ziel; [Ablauf](docs/testing.md#ux-001--ux-002--presetverwaltung)). Erst danach wird der Transfer im Produktbuild freigegeben. Die Library-Aufnahme im Handbuch zeigt noch die frühere Beschriftung `Load locally`.
