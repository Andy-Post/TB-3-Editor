# Parameter-Map

Diese Datei beschreibt alle implementierten TB-3-Parameter. Die Tabelle zwischen den Markern wird ausschließlich aus `Tb3AddressMap` erzeugt. Controllerwerte besitzen sowohl eine dokumentierte DT1-Adresse als auch eine CC-Nummer; die nicht dokumentierte Beziehung zwischen 7-Bit-CC und internem 0..255-Wert wird nicht erfunden.

<!-- GENERATED:START -->
| ID | Name | Adresse | Bytes | Rohbereich | CC | RQ1 | DT1 | Bereich/Umrechnung | Quelle |
|---|---|---:|---:|---:|---:|:---:|:---:|---|---|
|cutoff|Cutoff|00 10 00 00|2|0..255|74|nein|ja|CC 0..127; interner Rohwert 0..255; CC-zu-intern-Skalierung in der Quelle nicht angegeben; DT1 als zwei 4-Bit-Nibbles|TB-3_MI_1.pdf, Version 1.10, Seite 2, 3. Parameter Address Map|
|resonance|Resonance|00 10 00 02|2|0..255|71|nein|ja|CC 0..127; interner Rohwert 0..255; CC-zu-intern-Skalierung in der Quelle nicht angegeben; DT1 als zwei 4-Bit-Nibbles|TB-3_MI_1.pdf, Version 1.10, Seite 2, 3. Parameter Address Map|
|accent|Accent|00 10 00 04|2|0..255|16|nein|ja|CC 0..127; interner Rohwert 0..255; CC-zu-intern-Skalierung in der Quelle nicht angegeben; DT1 als zwei 4-Bit-Nibbles|TB-3_MI_1.pdf, Version 1.10, Seite 2, 3. Parameter Address Map|
|effect|Effect|00 10 00 06|2|0..255|17|nein|ja|CC 0..127; interner Rohwert 0..255; CC-zu-intern-Skalierung in der Quelle nicht angegeben; DT1 als zwei 4-Bit-Nibbles|TB-3_MI_1.pdf, Version 1.10, Seite 2, 3. Parameter Address Map|
|env-mod-x|Env Mod X|00 10 00 08|2|0..255|12|nein|ja|CC 0..127; interner Rohwert 0..255; CC-zu-intern-Skalierung in der Quelle nicht angegeben; DT1 als zwei 4-Bit-Nibbles|TB-3_MI_1.pdf, Version 1.10, Seite 2, 3. Parameter Address Map|
|env-mod-y|Env Mod Y|00 10 00 0A|2|0..255|13|nein|ja|CC 0..127; interner Rohwert 0..255; CC-zu-intern-Skalierung in der Quelle nicht angegeben; DT1 als zwei 4-Bit-Nibbles|TB-3_MI_1.pdf, Version 1.10, Seite 2, 3. Parameter Address Map|
|tuning|Tuning|00 10 00 0C|2|0..255|104|nein|ja|CC 0..127; interner Rohwert 0..255; CC-zu-intern-Skalierung in der Quelle nicht angegeben; DT1 als zwei 4-Bit-Nibbles|TB-3_MI_1.pdf, Version 1.10, Seite 2, 3. Parameter Address Map|
|patch-sw-saw|SW Saw|00 20 00 00|1|0..1|-|ja|ja|Off, On; direkter 7-Bit-Wert|TB-3_MI_1.pdf, Version 1.10, Seite 2, 3. Parameter Address Map|
|patch-mixer-saw|Mixer Saw|00 20 00 01|1|0..127|-|ja|ja|0..127; direkter 7-Bit-Wert|TB-3_MI_1.pdf, Version 1.10, Seite 2, 3. Parameter Address Map|
|patch-sw-sqr|SW Sqr|00 20 00 02|1|0..1|-|ja|ja|Off, On; direkter 7-Bit-Wert|TB-3_MI_1.pdf, Version 1.10, Seite 2, 3. Parameter Address Map|
|patch-mixer-sqr|Mixer Sqr|00 20 00 03|1|0..127|-|ja|ja|0..127; direkter 7-Bit-Wert|TB-3_MI_1.pdf, Version 1.10, Seite 2, 3. Parameter Address Map|
|patch-sw-white-noise|SW White Noise|00 20 00 04|1|0..1|-|ja|ja|Off, On; direkter 7-Bit-Wert|TB-3_MI_1.pdf, Version 1.10, Seite 2, 3. Parameter Address Map|
|patch-mixer-white-noise|Mixer White Noise|00 20 00 05|1|0..127|-|ja|ja|0..127; direkter 7-Bit-Wert|TB-3_MI_1.pdf, Version 1.10, Seite 2, 3. Parameter Address Map|
|patch-sw-pink-noise|SW Pink Noise|00 20 00 06|1|0..1|-|ja|ja|Off, On; direkter 7-Bit-Wert|TB-3_MI_1.pdf, Version 1.10, Seite 2, 3. Parameter Address Map|
|patch-mixer-pink-noise|Mixer Pink Noise|00 20 00 07|1|0..127|-|ja|ja|0..127; direkter 7-Bit-Wert|TB-3_MI_1.pdf, Version 1.10, Seite 2, 3. Parameter Address Map|
|patch-decay|Decay|00 20 00 10|1|0..127|-|ja|ja|0..127; direkter 7-Bit-Wert|TB-3_MI_1.pdf, Version 1.10, Seite 2, 3. Parameter Address Map|
|patch-volume|Volume|00 20 00 20|1|0..127|-|ja|ja|0..127; direkter 7-Bit-Wert|TB-3_MI_1.pdf, Version 1.10, Seite 2, 3. Parameter Address Map|
|distortion-switch|Distortion SW|00 20 10 00|1|0..1|-|ja|ja|Off, On; direkter 7-Bit-Wert / diskrete Liste laut Quelle|TB-3_MI_1.pdf, Version 1.10, Seite 2, 3. Parameter Address Map|
|distortion-type|Distortion Type|00 20 10 01|1|0..24|-|ja|ja|Mid Boost..Muff Fuzz (25 dokumentierte Typen); direkter 7-Bit-Wert / diskrete Liste laut Quelle|TB-3_MI_1.pdf, Version 1.10, Seite 2, 3. Parameter Address Map|
|distortion-drive|Distortion Drive|00 20 10 02|1|0..120|-|ja|ja|0..120; direkter 7-Bit-Wert / diskrete Liste laut Quelle|TB-3_MI_1.pdf, Version 1.10, Seite 2, 3. Parameter Address Map|
|distortion-bottom|Distortion Bottom|00 20 10 03|1|0..100|-|ja|ja|-50..+50; Benutzerwert = Rohwert - 50|TB-3_MI_1.pdf, Version 1.10, Seite 2, 3. Parameter Address Map|
|distortion-tone|Distortion Tone|00 20 10 04|1|0..100|-|ja|ja|-50..+50; Benutzerwert = Rohwert - 50|TB-3_MI_1.pdf, Version 1.10, Seite 2, 3. Parameter Address Map|
|distortion-effect-level|Distortion Effect Level|00 20 10 05|1|0..100|-|ja|ja|0..100; direkter 7-Bit-Wert / diskrete Liste laut Quelle|TB-3_MI_1.pdf, Version 1.10, Seite 2, 3. Parameter Address Map|
|distortion-dry-level|Distortion Dry Level|00 20 10 06|1|0..100|-|ja|ja|0..100; direkter 7-Bit-Wert / diskrete Liste laut Quelle|TB-3_MI_1.pdf, Version 1.10, Seite 2, 3. Parameter Address Map|
|efx1-type|EFX1 Type|00 20 20 00|1|0..10|-|ja|ja|Bypass, CS, RM, BC, TR, CH, FL, PH, DD, PS, EQ; diskrete Typauswahl laut Quelle|TB-3_MI_1.pdf, Version 1.10, Seite 2, 3. Parameter Address Map|
|efx1-parameter-1|EFX1 Parameter 1|00 20 20 02|2|0..255|-|ja|ja|modeabhängig; zwei 4-Bit-Nibbles; gültiger Modusbereich laut EFX-Liste|TB-3_MI_1.pdf, Version 1.10, Seite 2, 3. Parameter Address Map|
|efx1-parameter-2|EFX1 Parameter 2|00 20 20 04|2|0..255|-|ja|ja|modeabhängig; zwei 4-Bit-Nibbles; gültiger Modusbereich laut EFX-Liste|TB-3_MI_1.pdf, Version 1.10, Seite 2, 3. Parameter Address Map|
|efx1-parameter-3|EFX1 Parameter 3|00 20 20 06|2|0..255|-|ja|ja|modeabhängig; zwei 4-Bit-Nibbles; gültiger Modusbereich laut EFX-Liste|TB-3_MI_1.pdf, Version 1.10, Seite 2, 3. Parameter Address Map|
|efx1-parameter-4|EFX1 Parameter 4|00 20 20 08|2|0..255|-|ja|ja|modeabhängig; zwei 4-Bit-Nibbles; gültiger Modusbereich laut EFX-Liste|TB-3_MI_1.pdf, Version 1.10, Seite 2, 3. Parameter Address Map|
|efx1-parameter-5|EFX1 Parameter 5|00 20 20 0A|2|0..255|-|ja|ja|modeabhängig; zwei 4-Bit-Nibbles; gültiger Modusbereich laut EFX-Liste|TB-3_MI_1.pdf, Version 1.10, Seite 2, 3. Parameter Address Map|
|efx1-parameter-6|EFX1 Parameter 6|00 20 20 0C|2|0..255|-|ja|ja|modeabhängig; zwei 4-Bit-Nibbles; gültiger Modusbereich laut EFX-Liste|TB-3_MI_1.pdf, Version 1.10, Seite 3, 3. Parameter Address Map|
|efx1-parameter-7|EFX1 Parameter 7|00 20 20 0E|2|0..255|-|ja|ja|modeabhängig; zwei 4-Bit-Nibbles; gültiger Modusbereich laut EFX-Liste|TB-3_MI_1.pdf, Version 1.10, Seite 3, 3. Parameter Address Map|
|efx1-parameter-8|EFX1 Parameter 8|00 20 20 10|2|0..255|-|ja|ja|modeabhängig; zwei 4-Bit-Nibbles; gültiger Modusbereich laut EFX-Liste|TB-3_MI_1.pdf, Version 1.10, Seite 3, 3. Parameter Address Map|
|efx1-parameter-9|EFX1 Parameter 9|00 20 20 12|2|0..255|-|ja|ja|modeabhängig; zwei 4-Bit-Nibbles; gültiger Modusbereich laut EFX-Liste|TB-3_MI_1.pdf, Version 1.10, Seite 3, 3. Parameter Address Map|
|efx1-parameter-10|EFX1 Parameter 10|00 20 20 14|2|0..255|-|ja|ja|modeabhängig; zwei 4-Bit-Nibbles; gültiger Modusbereich laut EFX-Liste|TB-3_MI_1.pdf, Version 1.10, Seite 3, 3. Parameter Address Map|
|efx1-parameter-11|EFX1 Parameter 11|00 20 20 16|2|0..255|-|ja|ja|modeabhängig; zwei 4-Bit-Nibbles; gültiger Modusbereich laut EFX-Liste|TB-3_MI_1.pdf, Version 1.10, Seite 3, 3. Parameter Address Map|
|efx1-parameter-12|EFX1 Parameter 12|00 20 20 18|2|0..255|-|ja|ja|modeabhängig; zwei 4-Bit-Nibbles; gültiger Modusbereich laut EFX-Liste|TB-3_MI_1.pdf, Version 1.10, Seite 3, 3. Parameter Address Map|
|efx2-type|EFX2 Type|00 20 30 00|1|0..9|-|ja|ja|Bypass, CS, RM, BC, TR, CH, FL, PH, DD, RV; diskrete Typauswahl laut Quelle|TB-3_MI_1.pdf, Version 1.10, Seite 3, 3. Parameter Address Map|
|efx2-parameter-1|EFX2 Parameter 1|00 20 30 02|2|0..255|-|ja|ja|modeabhängig; zwei 4-Bit-Nibbles; gültiger Modusbereich laut EFX-Liste|TB-3_MI_1.pdf, Version 1.10, Seite 3, 3. Parameter Address Map|
|efx2-parameter-2|EFX2 Parameter 2|00 20 30 04|2|0..255|-|ja|ja|modeabhängig; zwei 4-Bit-Nibbles; gültiger Modusbereich laut EFX-Liste|TB-3_MI_1.pdf, Version 1.10, Seite 3, 3. Parameter Address Map|
|efx2-parameter-3|EFX2 Parameter 3|00 20 30 06|2|0..255|-|ja|ja|modeabhängig; zwei 4-Bit-Nibbles; gültiger Modusbereich laut EFX-Liste|TB-3_MI_1.pdf, Version 1.10, Seite 3, 3. Parameter Address Map|
|efx2-parameter-4|EFX2 Parameter 4|00 20 30 08|2|0..255|-|ja|ja|modeabhängig; zwei 4-Bit-Nibbles; gültiger Modusbereich laut EFX-Liste|TB-3_MI_1.pdf, Version 1.10, Seite 3, 3. Parameter Address Map|
|efx2-parameter-5|EFX2 Parameter 5|00 20 30 0A|2|0..255|-|ja|ja|modeabhängig; zwei 4-Bit-Nibbles; gültiger Modusbereich laut EFX-Liste|TB-3_MI_1.pdf, Version 1.10, Seite 3, 3. Parameter Address Map|
|efx2-parameter-6|EFX2 Parameter 6|00 20 30 0C|2|0..255|-|ja|ja|modeabhängig; zwei 4-Bit-Nibbles; gültiger Modusbereich laut EFX-Liste|TB-3_MI_1.pdf, Version 1.10, Seite 3, 3. Parameter Address Map|
|efx2-parameter-7|EFX2 Parameter 7|00 20 30 0E|2|0..255|-|ja|ja|modeabhängig; zwei 4-Bit-Nibbles; gültiger Modusbereich laut EFX-Liste|TB-3_MI_1.pdf, Version 1.10, Seite 3, 3. Parameter Address Map|
|efx2-parameter-8|EFX2 Parameter 8|00 20 30 10|2|0..255|-|ja|ja|modeabhängig; zwei 4-Bit-Nibbles; gültiger Modusbereich laut EFX-Liste|TB-3_MI_1.pdf, Version 1.10, Seite 3, 3. Parameter Address Map|
|efx2-parameter-9|EFX2 Parameter 9|00 20 30 12|2|0..255|-|ja|ja|modeabhängig; zwei 4-Bit-Nibbles; gültiger Modusbereich laut EFX-Liste|TB-3_MI_1.pdf, Version 1.10, Seite 3, 3. Parameter Address Map|
|efx2-parameter-10|EFX2 Parameter 10|00 20 30 14|2|0..255|-|ja|ja|modeabhängig; zwei 4-Bit-Nibbles; gültiger Modusbereich laut EFX-Liste|TB-3_MI_1.pdf, Version 1.10, Seite 3, 3. Parameter Address Map|
<!-- GENERATED:END -->

Die Senderichtung der TB-3-CCs ist in der Primärquelle nicht ausdrücklich beschrieben und bleibt Gegenstand der Hardware-Abnahme.

