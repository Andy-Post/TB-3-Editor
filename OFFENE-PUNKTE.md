# Offene Punkte

Die funktionale Standalone-Abnahme U1/U2 ist bestanden. Folgende Punkte bleiben Produkt- oder Liefergrenzen und erfordern durch die Repository-Trennung keine erneute Hardwareabnahme:

1. **Titelleisten-Verzögerung:** Die bekannte Verzögerung der Standalone-Titelleiste ist ein nicht abnahmeblockierender UI-Restpunkt.
2. **CC-Dokumentation und Skalierung:** Die offizielle MIDI Implementation dokumentiert weder für alle CCs eine Senderichtung noch eine allgemeine Abbildung von CC `0..127` auf interne Werte `0..255`. Der Editor extrapoliert diese Zusammenhänge nicht.
3. **Nicht bestätigte CC-Funktionen:** Nicht ausdrücklich freigegebene CC-Ausgänge bleiben gesperrt. Fehlendes Echo wird nicht mit fehlender Gerätewirkung gleichgesetzt.
4. **VST3-Produktivierung:** Host-Parameteradapter, Targets und Softwaretests sind vorhanden. Die nächste Entwicklungsphase umfasst die weitere Produktivierung des VST3-Plugins einschließlich erneuter Lizenz-/Markenprüfung für die spätere Plugin-Auslieferung.
5. **Plattformen und Topologien:** Abgenommen ist Windows x64 mit direkter USB-Verbindung. Andere Betriebssysteme, MX-1/AIRA-Link, Split-Routing, Audio-Return, Latenzausgleich und allgemeine Multi-Client-Eigenschaften werden nicht pauschal als abgenommen behauptet.

Nicht implementiert sind Program Change, Pattern-/Tone-Wechsel, Factory Reset, Firmware-/Bootloader-Kommandos und nicht freigegebene undokumentierte Adressen.
