# SysEx-Map

Die TB-3 verwendet laut MIDI Implementation 1.10 die Roland Model-ID `00H 00H 7BH`. RQ1 (`11H`) und DT1 (`12H`) enthalten je vier Address-Bytes; RQ1 enthält zusätzlich vier Size-Bytes. Die Device-ID-Felder sind mit `10H` und `7FH` dokumentiert; die Referenzframes auf Seite 5 verwenden `10H`. Die Extension verwendet deshalb `10H` als installationsseitigen Ausgangswert, ohne daraus eine unbelegte Hardware-Konfiguration abzuleiten.

Die TB-3 beantwortet laut Seite 1 einen Universal Non-Realtime Identity Request `F0 7E dev 06 01 F7`. Seite 2 dokumentiert den Identity Reply und seine Felder. Der dort gedruckte Status-Frame und die unmittelbar folgende Feldbeschreibung sind bei einzelnen Family-/Revision-Bytes typografisch nicht widerspruchsfrei; die Extension sendet daher den belegten Request, verwendet aber keine geratenen Reply-Bytes zur Geräteerkennung. Das ist in `OFFENE-PUNKTE.md` zur Hardware-Verifikation festgehalten.

Alle mehrbyteigen 0..255-Werte der mit `#` markierten Adressen sind als zwei 4-Bit-Nibbles kodiert. Die Tabellen und RQ1-Blöcke werden aus `Tb3AddressMap` erzeugt.

<!-- GENERATED:START -->
| Parameter | Roland Address | Byte-Länge | Rohwertbereich | Benutzerwert | Umrechnung | RQ1 | DT1 | Bereich | Quelle |
|---|---:|---:|---:|---|---|:---:|:---:|---|---|
|Cutoff|00 10 00 00|2|0..255|CC 0..127; interner Rohwert 0..255|CC-zu-intern-Skalierung in der Quelle nicht angegeben; DT1 als zwei 4-Bit-Nibbles|nein|ja|Controller (Persistenz nicht dokumentiert)|TB-3_MI_1.pdf, Version 1.10, Seite 2, 3. Parameter Address Map|
|Resonance|00 10 00 02|2|0..255|CC 0..127; interner Rohwert 0..255|CC-zu-intern-Skalierung in der Quelle nicht angegeben; DT1 als zwei 4-Bit-Nibbles|nein|ja|Controller (Persistenz nicht dokumentiert)|TB-3_MI_1.pdf, Version 1.10, Seite 2, 3. Parameter Address Map|
|Accent|00 10 00 04|2|0..255|CC 0..127; interner Rohwert 0..255|CC-zu-intern-Skalierung in der Quelle nicht angegeben; DT1 als zwei 4-Bit-Nibbles|nein|ja|Controller (Persistenz nicht dokumentiert)|TB-3_MI_1.pdf, Version 1.10, Seite 2, 3. Parameter Address Map|
|Effect|00 10 00 06|2|0..255|CC 0..127; interner Rohwert 0..255|CC-zu-intern-Skalierung in der Quelle nicht angegeben; DT1 als zwei 4-Bit-Nibbles|nein|ja|Controller (Persistenz nicht dokumentiert)|TB-3_MI_1.pdf, Version 1.10, Seite 2, 3. Parameter Address Map|
|Env Mod X|00 10 00 08|2|0..255|CC 0..127; interner Rohwert 0..255|CC-zu-intern-Skalierung in der Quelle nicht angegeben; DT1 als zwei 4-Bit-Nibbles|nein|ja|Controller (Persistenz nicht dokumentiert)|TB-3_MI_1.pdf, Version 1.10, Seite 2, 3. Parameter Address Map|
|Env Mod Y|00 10 00 0A|2|0..255|CC 0..127; interner Rohwert 0..255|CC-zu-intern-Skalierung in der Quelle nicht angegeben; DT1 als zwei 4-Bit-Nibbles|nein|ja|Controller (Persistenz nicht dokumentiert)|TB-3_MI_1.pdf, Version 1.10, Seite 2, 3. Parameter Address Map|
|Tuning|00 10 00 0C|2|0..255|CC 0..127; interner Rohwert 0..255|CC-zu-intern-Skalierung in der Quelle nicht angegeben; DT1 als zwei 4-Bit-Nibbles|nein|ja|Controller (Persistenz nicht dokumentiert)|TB-3_MI_1.pdf, Version 1.10, Seite 2, 3. Parameter Address Map|
|SW Saw|00 20 00 00|1|0..1|Off, On|direkter 7-Bit-Wert|ja|ja|Patch|TB-3_MI_1.pdf, Version 1.10, Seite 2, 3. Parameter Address Map|
|Mixer Saw|00 20 00 01|1|0..127|0..127|direkter 7-Bit-Wert|ja|ja|Patch|TB-3_MI_1.pdf, Version 1.10, Seite 2, 3. Parameter Address Map|
|SW Sqr|00 20 00 02|1|0..1|Off, On|direkter 7-Bit-Wert|ja|ja|Patch|TB-3_MI_1.pdf, Version 1.10, Seite 2, 3. Parameter Address Map|
|Mixer Sqr|00 20 00 03|1|0..127|0..127|direkter 7-Bit-Wert|ja|ja|Patch|TB-3_MI_1.pdf, Version 1.10, Seite 2, 3. Parameter Address Map|
|SW White Noise|00 20 00 04|1|0..1|Off, On|direkter 7-Bit-Wert|ja|ja|Patch|TB-3_MI_1.pdf, Version 1.10, Seite 2, 3. Parameter Address Map|
|Mixer White Noise|00 20 00 05|1|0..127|0..127|direkter 7-Bit-Wert|ja|ja|Patch|TB-3_MI_1.pdf, Version 1.10, Seite 2, 3. Parameter Address Map|
|SW Pink Noise|00 20 00 06|1|0..1|Off, On|direkter 7-Bit-Wert|ja|ja|Patch|TB-3_MI_1.pdf, Version 1.10, Seite 2, 3. Parameter Address Map|
|Mixer Pink Noise|00 20 00 07|1|0..127|0..127|direkter 7-Bit-Wert|ja|ja|Patch|TB-3_MI_1.pdf, Version 1.10, Seite 2, 3. Parameter Address Map|
|Decay|00 20 00 10|1|0..127|0..127|direkter 7-Bit-Wert|ja|ja|Patch|TB-3_MI_1.pdf, Version 1.10, Seite 2, 3. Parameter Address Map|
|Volume|00 20 00 20|1|0..127|0..127|direkter 7-Bit-Wert|ja|ja|Patch|TB-3_MI_1.pdf, Version 1.10, Seite 2, 3. Parameter Address Map|
|Distortion SW|00 20 10 00|1|0..1|Off, On|direkter 7-Bit-Wert / diskrete Liste laut Quelle|ja|ja|Patch|TB-3_MI_1.pdf, Version 1.10, Seite 2, 3. Parameter Address Map|
|Distortion Type|00 20 10 01|1|0..24|Mid Boost..Muff Fuzz (25 dokumentierte Typen)|direkter 7-Bit-Wert / diskrete Liste laut Quelle|ja|ja|Patch|TB-3_MI_1.pdf, Version 1.10, Seite 2, 3. Parameter Address Map|
|Distortion Drive|00 20 10 02|1|0..120|0..120|direkter 7-Bit-Wert / diskrete Liste laut Quelle|ja|ja|Patch|TB-3_MI_1.pdf, Version 1.10, Seite 2, 3. Parameter Address Map|
|Distortion Bottom|00 20 10 03|1|0..100|-50..+50|Benutzerwert = Rohwert - 50|ja|ja|Patch|TB-3_MI_1.pdf, Version 1.10, Seite 2, 3. Parameter Address Map|
|Distortion Tone|00 20 10 04|1|0..100|-50..+50|Benutzerwert = Rohwert - 50|ja|ja|Patch|TB-3_MI_1.pdf, Version 1.10, Seite 2, 3. Parameter Address Map|
|Distortion Effect Level|00 20 10 05|1|0..100|0..100|direkter 7-Bit-Wert / diskrete Liste laut Quelle|ja|ja|Patch|TB-3_MI_1.pdf, Version 1.10, Seite 2, 3. Parameter Address Map|
|Distortion Dry Level|00 20 10 06|1|0..100|0..100|direkter 7-Bit-Wert / diskrete Liste laut Quelle|ja|ja|Patch|TB-3_MI_1.pdf, Version 1.10, Seite 2, 3. Parameter Address Map|
|EFX1 Type|00 20 20 00|1|0..10|Bypass, CS, RM, BC, TR, CH, FL, PH, DD, PS, EQ|diskrete Typauswahl laut Quelle|ja|ja|Patch|TB-3_MI_1.pdf, Version 1.10, Seite 2, 3. Parameter Address Map|
|EFX1 Parameter 1|00 20 20 02|2|0..255|modeabhängig|zwei 4-Bit-Nibbles; gültiger Modusbereich laut EFX-Liste|ja|ja|Patch|TB-3_MI_1.pdf, Version 1.10, Seite 2, 3. Parameter Address Map|
|EFX1 Parameter 2|00 20 20 04|2|0..255|modeabhängig|zwei 4-Bit-Nibbles; gültiger Modusbereich laut EFX-Liste|ja|ja|Patch|TB-3_MI_1.pdf, Version 1.10, Seite 2, 3. Parameter Address Map|
|EFX1 Parameter 3|00 20 20 06|2|0..255|modeabhängig|zwei 4-Bit-Nibbles; gültiger Modusbereich laut EFX-Liste|ja|ja|Patch|TB-3_MI_1.pdf, Version 1.10, Seite 2, 3. Parameter Address Map|
|EFX1 Parameter 4|00 20 20 08|2|0..255|modeabhängig|zwei 4-Bit-Nibbles; gültiger Modusbereich laut EFX-Liste|ja|ja|Patch|TB-3_MI_1.pdf, Version 1.10, Seite 2, 3. Parameter Address Map|
|EFX1 Parameter 5|00 20 20 0A|2|0..255|modeabhängig|zwei 4-Bit-Nibbles; gültiger Modusbereich laut EFX-Liste|ja|ja|Patch|TB-3_MI_1.pdf, Version 1.10, Seite 2, 3. Parameter Address Map|
|EFX1 Parameter 6|00 20 20 0C|2|0..255|modeabhängig|zwei 4-Bit-Nibbles; gültiger Modusbereich laut EFX-Liste|ja|ja|Patch|TB-3_MI_1.pdf, Version 1.10, Seite 3, 3. Parameter Address Map|
|EFX1 Parameter 7|00 20 20 0E|2|0..255|modeabhängig|zwei 4-Bit-Nibbles; gültiger Modusbereich laut EFX-Liste|ja|ja|Patch|TB-3_MI_1.pdf, Version 1.10, Seite 3, 3. Parameter Address Map|
|EFX1 Parameter 8|00 20 20 10|2|0..255|modeabhängig|zwei 4-Bit-Nibbles; gültiger Modusbereich laut EFX-Liste|ja|ja|Patch|TB-3_MI_1.pdf, Version 1.10, Seite 3, 3. Parameter Address Map|
|EFX1 Parameter 9|00 20 20 12|2|0..255|modeabhängig|zwei 4-Bit-Nibbles; gültiger Modusbereich laut EFX-Liste|ja|ja|Patch|TB-3_MI_1.pdf, Version 1.10, Seite 3, 3. Parameter Address Map|
|EFX1 Parameter 10|00 20 20 14|2|0..255|modeabhängig|zwei 4-Bit-Nibbles; gültiger Modusbereich laut EFX-Liste|ja|ja|Patch|TB-3_MI_1.pdf, Version 1.10, Seite 3, 3. Parameter Address Map|
|EFX1 Parameter 11|00 20 20 16|2|0..255|modeabhängig|zwei 4-Bit-Nibbles; gültiger Modusbereich laut EFX-Liste|ja|ja|Patch|TB-3_MI_1.pdf, Version 1.10, Seite 3, 3. Parameter Address Map|
|EFX1 Parameter 12|00 20 20 18|2|0..255|modeabhängig|zwei 4-Bit-Nibbles; gültiger Modusbereich laut EFX-Liste|ja|ja|Patch|TB-3_MI_1.pdf, Version 1.10, Seite 3, 3. Parameter Address Map|
|EFX2 Type|00 20 30 00|1|0..9|Bypass, CS, RM, BC, TR, CH, FL, PH, DD, RV|diskrete Typauswahl laut Quelle|ja|ja|Patch|TB-3_MI_1.pdf, Version 1.10, Seite 3, 3. Parameter Address Map|
|EFX2 Parameter 1|00 20 30 02|2|0..255|modeabhängig|zwei 4-Bit-Nibbles; gültiger Modusbereich laut EFX-Liste|ja|ja|Patch|TB-3_MI_1.pdf, Version 1.10, Seite 3, 3. Parameter Address Map|
|EFX2 Parameter 2|00 20 30 04|2|0..255|modeabhängig|zwei 4-Bit-Nibbles; gültiger Modusbereich laut EFX-Liste|ja|ja|Patch|TB-3_MI_1.pdf, Version 1.10, Seite 3, 3. Parameter Address Map|
|EFX2 Parameter 3|00 20 30 06|2|0..255|modeabhängig|zwei 4-Bit-Nibbles; gültiger Modusbereich laut EFX-Liste|ja|ja|Patch|TB-3_MI_1.pdf, Version 1.10, Seite 3, 3. Parameter Address Map|
|EFX2 Parameter 4|00 20 30 08|2|0..255|modeabhängig|zwei 4-Bit-Nibbles; gültiger Modusbereich laut EFX-Liste|ja|ja|Patch|TB-3_MI_1.pdf, Version 1.10, Seite 3, 3. Parameter Address Map|
|EFX2 Parameter 5|00 20 30 0A|2|0..255|modeabhängig|zwei 4-Bit-Nibbles; gültiger Modusbereich laut EFX-Liste|ja|ja|Patch|TB-3_MI_1.pdf, Version 1.10, Seite 3, 3. Parameter Address Map|
|EFX2 Parameter 6|00 20 30 0C|2|0..255|modeabhängig|zwei 4-Bit-Nibbles; gültiger Modusbereich laut EFX-Liste|ja|ja|Patch|TB-3_MI_1.pdf, Version 1.10, Seite 3, 3. Parameter Address Map|
|EFX2 Parameter 7|00 20 30 0E|2|0..255|modeabhängig|zwei 4-Bit-Nibbles; gültiger Modusbereich laut EFX-Liste|ja|ja|Patch|TB-3_MI_1.pdf, Version 1.10, Seite 3, 3. Parameter Address Map|
|EFX2 Parameter 8|00 20 30 10|2|0..255|modeabhängig|zwei 4-Bit-Nibbles; gültiger Modusbereich laut EFX-Liste|ja|ja|Patch|TB-3_MI_1.pdf, Version 1.10, Seite 3, 3. Parameter Address Map|
|EFX2 Parameter 9|00 20 30 12|2|0..255|modeabhängig|zwei 4-Bit-Nibbles; gültiger Modusbereich laut EFX-Liste|ja|ja|Patch|TB-3_MI_1.pdf, Version 1.10, Seite 3, 3. Parameter Address Map|
|EFX2 Parameter 10|00 20 30 14|2|0..255|modeabhängig|zwei 4-Bit-Nibbles; gültiger Modusbereich laut EFX-Liste|ja|ja|Patch|TB-3_MI_1.pdf, Version 1.10, Seite 3, 3. Parameter Address Map|

### RQ1-Blöcke

| Block | Startadresse | Größe | Quelle |
|---|---:|---:|---|
|patch|00 20 00 00|33|TB-3_MI_1.pdf, Version 1.10, Seite 2, 3. Parameter Address Map|
|patch-distortion|00 20 10 00|7|TB-3_MI_1.pdf, Version 1.10, Seite 2, 3. Parameter Address Map|
|patch-efx1|00 20 20 00|26|TB-3_MI_1.pdf, Version 1.10, Seite 2, 3. Parameter Address Map|
|patch-efx2|00 20 30 00|22|TB-3_MI_1.pdf, Version 1.10, Seite 3, 3. Parameter Address Map|
<!-- GENERATED:END -->

Die Effektparameter behalten die stabilen Namen `EFX1 Parameter n` und `EFX2 Parameter n`. Ihre aktuelle Bedeutung und ihr zulässiger Rohbereich folgen dem gewählten Typ aus der ebenfalls kanonischen EFX-Liste; nicht belegte Zwischenwert-Umrechnungen werden nicht ergänzt.
