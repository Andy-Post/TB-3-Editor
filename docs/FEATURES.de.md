# Vollständige Funktionsübersicht

[English](FEATURES.md) | **Deutsch**

Geltungsbereich: **Roland TB-3 Standalone Editor 0.3.0** mit eingebetteter Pattern-Lab-Quelle `bfa4897`, einschließlich direktem U1/U2-Editor, globalem Transport und sicherer Presetverwaltung. Die Hardwareabnahme von 0.1.0 auf `3de45ba` bleibt historisch und wird nicht erneut ausgestellt. Der öffentliche Quellbaum enthält ausschließlich die Standalone-Anwendung.

## Statusbegriffe

- **Implementiert:** Ein Codepfad und, falls relevant, ein Bedienelement sind vorhanden.
- **Per Software getestet:** Durch dokumentierte automatisierte Tests oder einen Software-Selbsttest abgedeckt.
- **Auf Hardware bestätigt:** Auf einer realen TB-3 mit dem ausdrücklich genannten früheren Build beobachtet. Das ist nicht automatisch ein Nachweis für den aktuellen S2-Kandidaten.
- **Nicht verfügbar/ungetestet:** Wird nicht als funktionierende Fähigkeit angeboten, auch wenn ein Bedienelement oder Protokolleintrag sichtbar ist.

Aktueller Abnahmenachweis: finales U2-FIX2 vom 26. November 2026, **FIX2.01–FIX2.04 PASS und FIX2.05 PASS im protokollierten Umfang**, auf `3de45ba`. Das abgenommene ZIP und alle 23 internen Prüfsummen bestanden. Ausgehende Clock-Ticks sind nicht einzeln protokolliert; die Clock-Abnahme beruht auf manueller Hardwareprüfung und Softwaretests. Das historische Ergebnis ist hier und in [RELEASE_CHECKLIST.de.md](RELEASE_CHECKLIST.de.md) zusammengefasst; rohe Hardwareberichte gehören nicht zum öffentlichen Quellbaum.

## 1. Anwendung und Geräteverbindung

### Standalone-Oberfläche

- Native JUCE-9-Desktopanwendung, Version 0.3.0, Fenstergröße von 720×480 bis 2200×1400 veränderbar.
- Ansichten: **Performance, Sound, Effects, Library, Device, Pattern Lab**.
- Full-, Compact- und Mini-Layout; die Mini-Navigation verwendet `P/S/E/L/D/PL` und `ST/PN`.
- Obere Aktionen: Patch-Name, `Live-Edit`, `Save`, `Send`, `Receive`, `Settings` (Full-Layout), Dirty-Anzeige und Verbindungsstatus.
- Eine zweite globale Transportzeile bietet Start/Stop, Wiedergabestatus und genau eine Quelle: `TB-3 · interner Sequencer`, `Pattern Lab · Quelle A` oder `Pattern Lab · Kandidat B` (B nur wenn vorhanden).
- Der Normalmodus blendet Entwicklungsdiagnose aus. `--diagnostics` aktiviert sie nur für einen Prozess und wird nicht als Benutzereinstellung gespeichert.
- Mehrere Anwendungsinstanzen sind technisch zulässig. Dennoch sollte nur eine Instanz laufen, um konkurrierende Zugriffe auf Gerät und Datendateien zu vermeiden.

### MIDI-Erkennung und Identity

- Getrennte Auswahl von MIDI-Input und -Output, `Refresh ports`, `Connect`/`Disconnect`.
- Keine automatische Verbindung beim Programmstart.
- Die Prüfung per Universal Identity Request/Reply unterscheidet `No device`, `Ports open · identity pending`, `TB-3` und `Not a TB-3`.
- Schreibzugriffe verlangen geöffnete Ports **und** eine in der aktuellen Verbindungsgeneration bestätigte TB-3-Identity.
- Das initiale Lesen umfasst die vier offiziell per RQ1 lesbaren Blöcke Patch, Distortion, EFX1 und EFX2. Es schreibt keine Standardwerte.
- Das optionale `Auto reconnect` verwendet nur das vorherige, weiterhin ausgewählte Portpaar. Ein Reconnect liest erneut; er sendet keine ausstehenden Werte und startet kein Pattern-Playback.
- Ein read-only Reconnect-Vergleich zeigt gegebenenfalls früheren Arbeitswert, frühere Gerätebeobachtung, neu gelesenen Wert und erhaltene lokale Absicht.
- Direct USB ist die getestete Topologie. MX-1 AIRA Link, getrennte MIDI-/Audioverbindungen und andere Treiber/Topologien werden nicht als unterstützt zugesagt.

### Globaler Transport und MIDI Clock

- Globale Quellenwahl und Start/Stop sind auf jedem Editor-Tab verfügbar; Panic bleibt separat in der Navigation.
- Pattern Lab A und B wechseln an der nächsten Loop-Grenze ohne zweiten Player. Ein Wechsel von TB-3 zu A/B oder zurück stoppt die alte Quelle und verlangt einen neuen bewussten Start.
- Mit Clock-Quelle **Intern** (Standard) nutzt Pattern Lab A/B das eigene Tempo des PatternPlayer und ausschließlich Note On/Off, ohne MIDI Clock.
- Mit Clock-Quelle **Extern** (Device-Ansicht, eigener reiner Clock-Eingang) empfängt der Editor `F8`/`FA`/`FB`/`FC` selbst und zeigt Signal, Tempo und Transport. Play schaltet nur scharf: A/B startet mit dem nächsten externen Start (Step 1 auf dem ersten `F8` nach `FA`) oder steigt bei laufendem Transport an der nächsten Loop-Grenze ein; 6 Clocks je Step (8 bei Triolenraster), damit bleiben Tempowechsel und A/B-Wechsel phasengleich. Song Position Pointer wird im Stopp übernommen. `FC`, 500 ms ohne Clock, Stop oder Verbindungsverlust beenden die Noten; nichts startet von selbst neu. A/B darf jedem Eingang folgen, auch der Eigen-Clock der TB-3, sofern das Betriebssystem den Port öffnen lässt.
- Mit Clock-Quelle **Extern** und Quelle `TB-3 · interner Sequencer` leitet Play die externen `FA`/`FB`/`FC`/`F8` unverändert an die TB-3 (AUTO) weiter; sie startet mit dem nächsten externen Start. Nur ein Taktgeber: Der Editor erzeugt keine Clock, und es spielt entweder die TB-3-Sequenz oder A/B, nie beides. Clockverlust sendet einmal `FC`. Ein TB-3-Anschluss wird hier als Quelle abgelehnt (die Clock liefe im Kreis).
- Clock-Quelle und Clock-Port werden gespeichert (`clock-source.json` im Datenordner) und beim Start wiederhergestellt; das schaltet nie scharf und startet nichts. Ein fehlender Port wird benannt und mit **Refresh ports** wieder aufgenommen.
- Für `TB-3 · interner Sequencer` sendet Start `FA`, danach erzeugt ein eigener Clock-Thread `F8` mit 24 PPQN im Tempo des globalen Pattern-Lab-Transports. Stop sendet `FC`, beendet Clock und sendet All Notes Off; Panic zusätzlich All Sound Off.
- Die TB-3 muss auf `MIDI Clock Source = AUTO` stehen. `INTERNAL` folgt diesem externen Tempo nicht. Gestartet wird das bereits am Instrument gewählte Pattern; kein Pattern-Speicher wird beschrieben.
- Ein gesendeter TB-3-Start erscheint als `START GESENDET · UNBESTÄTIGT`, weil das Gerät seinen Wiedergabezustand nicht bestätigt.
- Eingehende MIDI Clock (`F8`) wird gezählt und protokolliert, ohne das begrenzte Log zu überfluten, verändert keinen Parameterzustand und wird nicht zurückgekoppelt.
- Disconnect, Wechsel der Verbindungsgeneration und Shutdown stoppen Clock/Playback ohne automatischen Neustart oder Replay.

## 2. Bearbeitungsmodell und Sicherheit

### Betrachten versus Live-Edit

- `Live-Edit` ist bei jedem Start ausgeschaltet.
- Mit ausgeschaltetem Live-Edit wählt ein Klick ein Bedienelement nur aus; Wert und MIDI-Ausgabe bleiben unverändert.
- Mit eingeschaltetem Live-Edit werden Regler vertikal gezogen, Schalter angeklickt, das linke/rechte Drittel von Typwahlern verwendet oder das Envelope-X/Y-Pad gezogen.
- Ein Regler verlangt eine Vier-Pixel-Schwelle; ein zittriger Klick schreibt nichts. Das Ziehen erfolgt in ganzzahligen Schritten ohne Sprünge an der Schwelle oder beim Shift-Wechsel. Shift aktiviert Feineinstellung mit mindestens sechsfacher Zeigerbewegung pro Schritt.
- Das Mausrad scrollt die umgebende Ansicht und ändert niemals Parameterwerte.
- Nicht unterstützte Ausgaberichtungen und schreibgeschützte Extended-Parameter bleiben deaktiviert.
- Das Laden eines Library-Patches erfolgt atomar; MIDI schreibt es erst nach der Übertragungsrückfrage.
- Der Gesamtpatch-`Send` überträgt den Arbeitsstand in den aktiven Sound-Puffer mit Rücklese-Prüfung (freigegeben nach der UX-001-Anwenderabnahme vom 12.12.2026). Die Engine behält eine Sperre, die die App freigibt; solange sie greift, weisen Knopf und Tooltip darauf hin. Einzelne unterstützte Werte können weiterhin per Live-Edit geschrieben werden.

### Wertzustand und Trust-Anzeigen

Jeder Parameter besitzt einen Arbeitswert sowie getrennte Herkunfts- und Vertrauensinformationen:

| Zustand | Bedeutung |
|---|---|
| `UNKNOWN` | Kein Zahlenwert bekannt; die Oberfläche zeigt `–`. |
| `ASSUMED` | Lokaler, aus Patch oder Recovery stammender beziehungsweise anderweitig unbestätigter Wert. Die Trust-Linie ist gestrichelt. |
| `WRITTEN` | Ein Wert wurde an den MIDI-Transport übergeben, aber noch keine bestätigende Gerätebeobachtung übernommen. |
| `OBSERVED` | Der Wert stammt aus einer gültigen Geräte-CC-/DT1-Nachricht. |
| Konflikt | Ein späterer Geräte­wert ersetzte den Arbeitswert, während eine abweichende lokale Absicht erhalten bleibt. Die Trust-Linie blinkt einmal amber und bleibt amber. |

Zusätzlich werden Quelle, ausstehende Absicht, Patch-Referenz, Dirty-Flag, Outside-Reference-Flag und Zeitverlauf geführt. Die normale Oberfläche zeigt dies über Trust-Linien, Tooltips und Dirty-Punkt; der Diagnose-Inspector zeigt die Detailfelder.

Offizielle DT1-Einzelwrites lösen nach einer Ruhepause ein Verify-RQ1 des zugehörigen Blocks aus. CC-Werte ohne bestätigtes Echo werden nicht künstlich zu `OBSERVED`. Controller-RQ1-Antworten liefern nachweislich keinen brauchbaren Live-State und werden auch nicht so behandelt.

### Transfer- und Playback-Sperren

- `Receive`, `Read all readable` und allgemeine Block-Reads sind während Pattern-Playback gesperrt.
- Bewusste Einzelwert-Writes und ihre Verify-Reads bleiben während des Playback möglich.
- Die Gesamtpatch-Übertragung (`Load` mit Übertragung, `Send`) ist während der Pattern-Wiedergabe gesperrt.
- Disconnect, Wechsel der Verbindungsgeneration und Shutdown stoppen Playback und verwerfen ungesendete Events. Nach einem Reconnect gibt es kein Note-On-Replay.
- `Stop` sendet ausstehende Note-Off-Nachrichten und All Notes Off (CC123); `Panic` zusätzlich All Sound Off (CC120).

## 3. Performance-Parameter

Alle Live-Endpunkte verwenden MIDI-Kanal 2 und UI-Werte 0–127. Die zugehörigen internen Controller-Einträge verwenden 0–255, aber der Editor erfindet keine Skalierungsformel zwischen CC und internem Wert.

| Bedienelement | MIDI | Gerät → Editor | Editor → Gerät | Hinweise |
|---|---:|---|---|---|
| Cutoff | CC74 | Bestätigt | Bestätigt | Kein bestätigtes Echo; Written bleibt bis zu einer echten Beobachtung. |
| Resonance | CC71 | Bestätigt | Bestätigt | Kein bestätigtes Echo. |
| Accent | CC16 | Bestätigt | Bestätigt | Kein bestätigtes Echo. |
| Effect | CC17 | Bestätigt | Bestätigt | Kein bestätigtes Echo. |
| Env Mod X | CC12 | Bestätigt | Bestätigt | Gemeinsames X/Y-Pad, unabhängiger Zustand je Achse. |
| Env Mod Y | CC13 | Bestätigt | Bestätigt | Gemeinsames X/Y-Pad, unabhängiger Zustand je Achse. |
| Tuning | CC104 | Ungetestet | Bestätigt | Ausgehende hörbare Wirkung wurde protokolliert; eingehend wird nichts zugesagt. |
| Scatter Type | CC68 | Aus Hardwarebewegung nicht ableitbar | Bestätigt | Segmentwahl; kein aussagekräftiges Inbound-Mapping. |
| Scatter Depth | CC69 | Aus Hardwarebewegung nicht ableitbar | Bestätigt | Kein aussagekräftiges Inbound-Mapping. |
| Modulation | CC1 | Ungetestet | **Gesperrt** | Sichtbar, aber nicht schreibbar. |
| Expression | CC11 | Ungetestet | **Gesperrt** | Sichtbar, aber nicht schreibbar. |
| Pattern Slide | CC102 | Bestätigt | **Gesperrt** | Nur eingehende Beobachtung. |
| Pattern Accent | CC103 | Bestätigt | **Gesperrt** | Nur eingehende Beobachtung. |

Die sieben Controller-Adressen können auf RQ1 antworten, aber ihre Antworten folgen physischen Reglerbewegungen nicht zuverlässig genug für einen Live-State. Der Editor verwendet deshalb tatsächlich eingehende CCs für diese Live-Werte.

**EFFECT-Ziel lesen** zeigt in Performance die aus der TB-3 gelesene Ziel-ID des aktiven Sounds. Für ausgewählte IDs steht der Name aus der Dope-Robot-Referenz dabei. Andere IDs erscheinen als unbekannt mit ihrem Rohwert. Die Anzeige ist eine Momentaufnahme. Nach einem Soundwechsel erneut lesen. Mit Live-Edit und bekanntem Originalziel lässt sich das Ziel im aktiven Sound-Puffer ändern (**Ziel zuweisen**). Der Editor prüft zuerst das aktuelle Ziel, schreibt nur die zwei Zuweisungs-Bytes und bestätigt per Blocklesung. Dauerhaft wird die Zuweisung erst durch Speichern am Gerät. Unbekannte Originalziele bleiben gesperrt. Das Ziel ist Teil der lokalen Presets (optionales Feld): Receive liest es einmal mit, und Save und Load führen es mit. Nach einer vollständigen Gesamtpatch-Übertragung liest der Editor das aktive Ziel erneut und stellt das Ziel des Presets über denselben verifizierten Pfad wieder her ([Issue #5](https://github.com/Andy-Post/TB-3-Editor/issues/5), Anwenderabnahme am 12.12.2026 bestanden). Ältere Presets ohne Ziel ändern die Zuweisung am Gerät nie. CC17 steuert weiterhin die Position des EFFECT-Reglers. [Protokoll und Nachweis](protocol.md#effect-regler-zuordnung-ux-009)

## 4. Sound-Parameter

Diese offiziellen gespeicherten Parameter werden per DT1 bearbeitet, wenn Live-Edit und bestätigte Identity den Schreibzugriff erlauben. Angegeben sind die rohen UI-Wertebereiche.

| Gruppe | Bedienelement | Bereich |
|---|---|---:|
| Oscillator | Saw Switch | 0–1 |
| Oscillator | Square Switch | 0–1 |
| Oscillator | White Noise Switch | 0–1 |
| Oscillator | Pink Noise Switch | 0–1 |
| Mixer | Saw Level | 0–127 |
| Mixer | Square Level | 0–127 |
| Mixer | White Noise Level | 0–127 |
| Mixer | Pink Noise Level | 0–127 |
| Envelope | Decay | 0–127 |
| Output | Volume | 0–127 |

Schalter und Mixerpegel sind unabhängige Werte. Die Oberfläche fasst jedes Paar in einem Sound-Control mit getrennten Switch-/Level-Bereichen und zwei Trust-Linien zusammen. Der Code setzt beim Ausschalten keinen Pegel auf null und ändert beim Pegelziehen keinen Schalter.

## 5. Effects

### Distortion

| Bedienelement | Bereich |
|---|---:|
| Distortion Switch | 0–1 |
| Distortion Type | 0–24 |
| Distortion Drive | 0–120 |
| Distortion Bottom | 0–100 |
| Distortion Tone | 0–100 |
| Distortion Effect Level | 0–100 |
| Distortion Dry Level | 0–100 |

Der Typwähler zeigt den Zahlenwert. Es wird keine nicht implementierte Liste von Distortion-Typnamen erfunden. Ein reversibler Distortion-Drive-DT1-Roundtrip mit Read-back-Verify wurde auf früherer Hardware bestätigt.

### Dynamisches EFX-Verhalten

- **EFX 1 Type:** 0–10, mit zwölf physischen Parameterslots.
- **EFX 2 Type:** 0–9, mit zehn physischen Parameterslots.
- Typ 0 heißt **Bypass**. Die übrigen angezeigten Typnamen sind Compressor, Ring Modulator, Bit Crusher, Tremolo, Chorus, Flanger, Phaser, Delay sowie Pitch Shifter/EQ für EFX 1 und Reverb für EFX 2.
- Slotnamen und zulässige Bereiche ändern sich mit dem gewählten Typ. Distortion, EFX 1 und EFX 2 beginnen jeweils in einer neuen Gruppenzeile.
- Tatsächlich unbenutzte Slots werden ohne Platzhalter ausgeblendet und können nicht bearbeitet werden. Unbekannte Typen und Rohwerte werden nicht durch Defaults ersetzt; ein unbekannter Typ lässt Slots deaktiviert.
- Bei unbekanntem Typ fordern die Slot Controls zum Lesen des Geräts auf und bleiben deaktiviert.
- Werte werden sowohl vor der Zustandsänderung als auch vor der MIDI-Ausgabe geprüft. Die Patch-Preflight prüft ebenfalls Werte und Rohblöcke.
- Bypass besitzt keine Slot-Zuordnung in der Registry. Typen 1–8 verwenden in beiden Blöcken die folgenden Bedeutungen.

### Gemeinsame EFX-Modi 1–8

Jeder Eintrag nennt das tatsächliche dynamische Label, das rohe Maximum (Minimum ist 0) und die in der Registry hinterlegte Anzeigebedeutung.

| Typ / Slots | Parameter |
|---|---|
| **1 — Compressor** (8) | Compressor Switch 1 (Off/On); Compressor Attack 124 (0–800 ms); Compressor Release 124 (0–8000 ms); Compressor Threshold 40 (−40–0 dB); Compressor Ratio 13 (1:1.0–1:INF); Compressor Knee 9 (Hard, Soft1–Soft9); Compressor Gain 80 (−40–40 dB); Compressor Balance 100 (−50–50) |
| **2 — Ring Mod** (8) | Ring Mod Switch 1; Ring Mod Frequency 127; Ring Mod Sensitivity 127; Ring Mod Polarity 1 (Up/Down); Ring Mod EQ Low 30 (−15–15 dB); Ring Mod EQ High 30 (−15–15 dB); Ring Mod Balance 100 (−50–50); Ring Mod Level 127 |
| **3 — Bit Crusher** (6) | Bit Crusher Switch 1; Bit Crusher Filter 127; Bit Crusher Sample Rate 127; Bit Crusher EQ Low 30 (−15–15 dB); Bit Crusher EQ High 30 (−15–15 dB); Bit Crusher Level 127 |
| **4 — Tremolo** (9) | Tremolo Switch 1; Tremolo Type 5 (Tri–Random); Tremolo Phase 100 (0–360 Grad); Tremolo Rate 100 (8000–20 ms); Tremolo BPM Sync 20 (Off–3/128); Tremolo Shape 100; Tremolo Depth 100; Tremolo Pan Select 1 (Tremolo/Pan); Tremolo Level 100 |
| **5 — Chorus** (9) | Chorus Switch 1; Chorus Mode 2 (Mono, Stereo1, Stereo2); Chorus Rate 100 (8000–20 ms); Chorus BPM Sync 20; Chorus Depth 100; Chorus Pre Delay 80 (0–80 ms); Chorus HPF 17 (Flat–800 Hz); Chorus LPF 14 (630 Hz–Flat); Chorus Level 100 |
| **6 — Flanger** (10) | Flanger Switch 1; Flanger Rate 100 (8000–20 ms); Flanger BPM Sync 20; Flanger Depth 100; Flanger Manual 100 (−50–50); Flanger Resonance 100; Flanger Separation 100; Flanger HPF 10 (Flat–800 Hz); Flanger Effect Level 100; Flanger Direct Level 100 |
| **7 — Phaser** (10) | Phaser Switch 1; Phaser Type 3 (4/8/12 Stage, Bi-Phase); Phaser Rate 100 (8000–20 ms); Phaser BPM Sync 20; Phaser Depth 100; Phaser Manual 100 (−50–50); Phaser Resonance 127; Phaser Step Rate 20 (Off–3/128); Phaser Effect Level 100; Phaser Direct Level 100 |
| **8 — Delay** (10) | Delay Switch 1; Delay Type 2 (Single, Pan, Stereo); Delay Time 100 (0–100 ms); Delay Tap Time 100 (0–100 %); Delay BPM Sync 13 (Off–3/128); Delay Feedback 100; Delay LPF 14 (630 Hz–Flat); Delay HF Damp 30 (−30–0 dB); Delay Effect Level 100; Delay Direct Level 100 |

Rohwerte sind keine beliebigen physischen Fließkommawerte. Ein Delay-Time-Rohwert von 50 bedeutet daher nicht automatisch 50 ms; der Endpunkttext der Registry beschreibt die Zuordnung nur auf dem dokumentierten Niveau.

### Nur EFX 1

| Typ / Slots | Parameter |
|---|---|
| **9 — Pitch Shifter** (12) | Pitch Shifter Switch 1; Pitch Shifter Voice 2 (1Mono, 2Mono, 2Stereo); Pitch 1 48 (−2400–2400 Cent); Pitch 1 Pre Delay 100 (0–100 ms); Pitch Feedback 100; Pitch 1 Effect Level 100; Pitch 2 48 (−2400–2400 Cent); Pitch 2 Pre Delay 100; Pitch 2 Effect Level 100; Pitch Direct Level 100 |
| **10 — EQ** (12) | EQ Switch 1; EQ Low Cut 17 (Flat–800 Hz); EQ Low Gain 40 (−20–20 dB); EQ Low Mid Frequency 27 (20 Hz–10 kHz); EQ Low Mid Q 5 (0,5–16); EQ Low Mid Gain 40; EQ High Mid Frequency 27; EQ High Mid Q 5; EQ High Mid Gain 40; EQ High Cut 14 (630 Hz–Flat); EQ High Gain 40; EQ Level 40 (alle Gains/Level −20–20 dB) |

### Nur EFX 2

| Typ / Slots | Parameter |
|---|---|
| **9 — Reverb** (10) | Reverb Switch 1; Reverb Type 6 (Ambient–Modulation); Reverb Time 99; Reverb Pre Delay 100 (0–100 ms); Reverb HPF 17 (Flat–800 Hz); Reverb LPF 14 (630 Hz–Flat); Reverb Density 10; Reverb Effect Level 100; Reverb Direct Level 100; Reverb Spring Sensitivity 100 |

## 6. Extended Layer (optional, Reverse Engineering)

Die Extended Layer basiert auf DopeRobots *Unofficial TB-3 MIDI Sysex Implementation v1.4.1* (23. August 2024), nicht auf Rolands offizieller MIDI Implementation.

- Beim Start deaktiviert; `Enable Extended Layer` und das Sicherheitspanel befinden sich in **Sound** unter den offiziellen Sound-Controls.
- Ein-/Ausschalten allein sendet kein MIDI und löst keine automatischen Extended-Reads aus.
- `Extended lesen` liest die LFO- und VCF-Blöcke manuell. Ohne Verbindung oder während Pattern-Playback ist dies nicht verfügbar.
- Extended-Werte erscheinen in **Sound** unter den offiziellen Sound-Parametern mit violetten `EXT`-Markierungen.
- Extended-Patchdaten besitzen ein separates optionales `extended`-Objekt mit `protocolVersion: 1`. Bei deaktivierter Layer bleiben sie inert.
- Nur **LFO Retrigger** ist schreibbar. Sein reversibler 0→1→0-Roundtrip und die byteidentische Blockwiederherstellung wurden auf früherer Hardware bestätigt.
- Alle übrigen Extended-Parameter sind schreibgeschützt. Aus einem erfolgreichen Read oder Write wird keine hörbare Wirkung abgeleitet.

| Gruppe | Bedienelemente und Bereiche |
|---|---|
| VCF | VCF Cutoff 0–255; VCF Resonance 0–255; VCF Key Follow 0–127; VCF Envelope Depth 0–255; VCF Envelope Attack, VCF Envelope Decay, VCF Envelope Sustain und VCF Envelope Release, jeweils 0–127 |
| LFO | LFO Rate 0–127; LFO Delay 0–127; LFO BPM Sync 0–1; **LFO Retrigger 0–1 (schreibbar)** |
| LFO-Wellenform/Offset | LFO Wave Saw, LFO Wave Square, LFO Wave Triangle, LFO Wave Sine, LFO Wave S&H und CV Offset LFO jeweils 0–127 |
| LFO-Ziele | LFO Depth VCO, LFO Depth VCF und LFO Depth VCA jeweils 0–127 |

Extended VCF Cutoff/Resonance sind gespeicherte Patchwerte und nicht dieselben Bedienelemente wie die Live-Regler Cutoff/Resonance in Performance.

## 7. Patch-Bibliothek, Vergleich und Recovery

### Library

- Eine `.tb3patch`-JSON-Datei je Patch, standardmäßig in `%APPDATA%\TB3Editor\Library`; `TB3EDITOR_DATA_DIR` kann den Datenstamm verschieben.
- `Save` ersetzt die bestätigte Arbeitsreferenz nach konkreter Zielbestätigung; `Save As` erzeugt immer eine neue Datei aus dem Arbeitszustand. Beide senden kein MIDI. Auswahl und Filter ändern das Speicherziel nicht; gelöschte oder extern veränderte Referenzen führen zu Save As.
- Neue IDs sind frei und namensunabhängig. Quellpfad und SHA-256-Digest werden bei jeder Aktion geprüft; Neuanlage/Duplikat/Restore sind no-clobber-atomar. Replace sichert die erwartete Vorversion im Papierkorb und prüft das Ziel unmittelbar vor dem Commit erneut.
- Die Oberfläche bearbeitet Name, kommagetrennte Tags, Favorite, Kategorie und Notizen. Rename/Duplicate/Metadata bewahren unbekannte kompatible JSON-Felder, Rohblöcke, Performance, Extended, Complete/Partial, Herkunft und Zeitwerte.
- `Trash`/`Restore` erhalten Originalbytes und -namen über Neustarts; Restore bietet bei Konflikt `Keep both` oder `Abort`. Es gibt keine automatische Leerung.
- Die Suche umfasst Name, Kategorie, Notizen und Tags. `Favorites only` filtert die Liste. Unlesbare Dateien sowie unzulässige Symlink-/Reparse-/Traversal-Ziele werden gemeldet oder abgelehnt.
- `Complete`/`Partial` zeigt, ob die von der Patch-Registry verlangten Werte bekannt sind — nicht Klangqualität oder Bestätigung aller Hardwarerichtungen.
- `Load` validiert zuerst den vollständigen Patch und macht ihn danach zum Arbeitsstand (Sollzustand). Ohne bestätigte TB-3 ohne MIDI-Write; die Statuszeile meldet `TB-3 unverändert` und nennt Teil-Presets. Mit bestätigter TB-3 bietet Load nach einer Rückfrage den verifizierten Transfer in den aktiven Sound-Puffer an: die vier offiziellen Blöcke mit Rücklesung, als Controller nur Cutoff, Resonance, Env Mod X und Accent (Env Mod Y und Effect würden Blockbytes überschreiben), danach Wiederherstellung des gespeicherten EFFECT-Ziels; ältere Presets ohne Ziel ändern die Zuordnung nie. Bei ungespeicherten Änderungen (Dirty-Punkt, auch ein noch nicht gespeicherter empfangener Sound) fragt Load vorher; Abbrechen ändert nichts. Kein Transfer nach Reconnect. Fehlende Werte bleiben unverändert und ohne Referenz; es werden keine Defaults erfunden.
- Gleichnamige Presets zeigt die Liste mit Herkunft (`Receive`/`Editor`), Erstelldatum und ID-Ende. `Save As` unter einem vorhandenen Namen verlangt eine Bestätigung. Neue Dateien erhalten `createdAt`.
- Der Vergleich listet nur Unterschiede als `patch / working / trust`. Er sendet keine Werte.
- Es gibt keinen allgemeinen Patch-Import-/Exportdialog. `.tb3patch`-Dateien können manuell in den/aus dem Library-Ordner kopiert werden; bei Kopie während des Laufs durch Such-/Filteränderung aktualisieren oder die Anwendung neu starten.

### Receive

- `Receive` führt einen vollständigen Read der offiziellen Blöcke aus, liest danach einmal das EFFECT-Ziel (nur RQ1, bei bestätigter Identity) und übernimmt den Hardware-Sound als Arbeitsstand in den Editor. Es schreibt keine Library-Datei.
- Der empfangene Sound erhält den Namensvorschlag `TB-3 Receive <Datum Uhrzeit>` (eindeutig gemacht) statt des Namens im Arbeitsstand und keine gespeicherte Referenz; er gilt als ungespeichert (Dirty-Punkt). Erst `Save` oder `Save As` legt ein Preset mit neuer unabhängiger `patch-…`-ID an; dieses neue Preset ist danach Ziel weiterer `Save`. Ein zuvor geladenes Preset wird nie ersetzt (UX-002, [Ursache](state-model.md#ux-002--doppelte-presetnamen)).
- Receive fragt vorher, wenn lokale Änderungen oder ein noch nicht gespeicherter empfangener Sound verloren gingen. Am Gerät gedrehte Regler und die Pattern-Slide/Accent-Meldungen des laufenden Sequencers übernimmt Receive ohnehin; sie lösen keine Rückfrage aus. Pattern Slide/Accent sind Geräteausgaben, keine Klangwerte: Sie zählen nie als ungespeichert, werden nicht in neue Presets geschrieben und beim Transfer übersprungen.
- Timeout, ungültige Daten, Disconnect oder unvollständiges Lesen speichern nichts; bereits gelesene Werte stehen wie bei `Read all readable` im Editor.
- Nur per CC verfügbare Live-Werte, die nicht per RQ1 lesbar sind, können unbekannt bleiben; ein gespeicherter empfangener Patch kann deshalb Partial sein.

### Recovery und Persistenz

- Autosave des Arbeitsstands alle fünf Sekunden und beim regulären Schließen.
- Recovery speichert Arbeitswerte, ausstehende Absichten, Referenz inklusive Dateiname/Digest und Dirty-State. Wiederhergestellte Werte sind `ASSUMED`, keine Gerätewahrheit; nichts wird erneut gesendet. Fehlt die referenzierte Datei oder passt ihr Digest nicht, entsteht beim nächsten Save eine neue Datei.
- Atomare Dateifolge: neue temporäre Datei, geprüftes Schreiben/Flush/Schließen, Read-back-Vergleich, dann Rename. Bei einem Fehler bleibt das vorherige gültige Ziel erhalten. Die Haltbarkeit des Verzeichniseintrags wird nicht über die Implementierung hinaus zugesagt.
- Defekte Recovery-Dateien werden als `.bad` beiseitegelegt statt gelöscht. Die ältere `working-state.tb3patch`-Recovery wird mit reduziertem Kontext unterstützt.
- Nach abruptem Prozessverlust können Änderungen seit dem letzten Fünf-Sekunden-Autosave fehlen.

## 8. Pattern-Modell und Playback

### Software-Pattern-Modell

- Steps enthalten Event `n` (Note), `t` (Tie) oder `r` (Rest), MIDI-Pitch 0–127 sowie Accent- und Slide-Flags.
- Pitch/Flags können auf Rests/Ties latent erhalten bleiben; für die Wiedergabe zählen die abgeleiteten Notenereignisse.
- Ties verlängern eine Note. Ein Tie auf Step 1 oder nach einem Rest wird zu einem Rest normalisiert.
- Ein wirksamer Slide verlangt ein Slide-Flag in der Quell-Tie-Kette und eine folgende Note, auch über die Loop-Grenze.
- Der aktuelle MIDI-Import erzeugt Patterns mit 16 oder 32 Steps bei vier Steps pro Beat (16tel-Raster). Das native DTO kann 1–64 Steps und 1–16 Steps/Beat validieren; direkte Last-Step-Bearbeitung unterstützt 1–64, während Steps-per-Beat/Raster nicht editierbar sind.
- BPM-Regler in der Oberfläche: 40–300. Standard: 130.

### Direkte A/B-Bearbeitung

- `B aus A anlegen` erzeugt eine bearbeitbare Kandidatenkopie ohne Generator.
- Gate-, Accent- und Slide-Zellen reagieren auf Klicks. Gate wechselt Rest → Note → Tie (wenn zulässig) → Rest. Ein Klick in die Pitch-Fläche erzeugt eine Note auf dieser Tonhöhe.
- Controls pro Seite wählen Step, ändern Pitch um Halbtöne oder Oktaven, schalten Accent/Slide, rotieren links/rechts, transponieren ±1 Halbton und setzen Last Step von 1 bis 64.
- Verlängern ergänzt Rests mit letztem latentem Pitch; Verkürzen ist sichtbar und undo-bar. Ungültige Pitch-/Längenwerte werden mit Meldung abgelehnt statt still begrenzt.
- A-Edits erzeugen neue Generierungsquellen-/History-Knoten und werden Basis später Mutationen. B besitzt unabhängiges manuelles Undo/Redo.
- Undo/Redo folgt der gewählten Seite: A verwendet Generierungshistory, B den manuellen Bearbeitungsstapel. Distanzen und Material-D werden aus aktuellen A/B-Werten neu berechnet.
- Layer-Locks und Step-Masken begrenzen nur automatische Mutation und Nachbarschaftserzeugung; bewusste manuelle Bearbeitung bleibt möglich.
- Aktuelle A- und B-Werte, manuelle B-Edits und gewählter Slot/Quelle bleiben erhalten. Generierungshistory und manuelle Undo-/Redo-Stapel bleiben nicht persistent.

### Native Wiedergabequellen

- Jede Quelle verlangt bestätigte TB-3-Identity und im Diagnosemodus eine ausdrückliche Freigabe für den Prozess. A/B verlangt zusätzlich das entsprechende gültige Pattern.
- Im Normalmodus ist globaler Start die bewusste Freigabe nur für diese Wiedergabesession. Stop/Panic zieht sie zurück.
- Pattern Lab A/B: MIDI-Kanal 2, normale Velocity 64, Accent-Velocity 127, 50 % Gate, 10 % Slide-Überlappung, interne Planung mit 96 PPQ. Slide ist Legato-Überlappung ohne Slide-CC#102.
- Tab oder die globale Auswahl wählt A oder B. A↔B wird an der nächsten Loop-Grenze wirksam; ein nicht gesichertes B kann spielen, ohne zu A zu werden. Pattern- und A/B-Quellenwechsel erfolgen an dieser Grenze.
- KEEP und Verwerfen entfernen B und setzen native/globale/WebView-Auswahl konsistent auf A, wenn B gewählt war. Eine bereits gewählte TB-3-Quelle bleibt TB-3.
- TB-3-interner Sequencer: Start sendet `FA` und 24-PPQN-Clock im aktuellen globalen Tempo; Stop sendet `FC`. Für diese Quelle werden weder Noten noch Pattern-Speicherdaten geschrieben. Siehe [Globaler Transport und MIDI Clock](#globaler-transport-und-midi-clock).
- Mehr als 250 ms verspätete Note-On-Events werden mit ihrem Note Off übersprungen statt als Burst gesendet.
- Playback läuft über Editor-Tabs und WebView-Neuaufbauten weiter. Es gibt kein automatisches Playback beim Start und kein Replay nach Reconnect.
- Globales Start/Stop und separates Panic ist auf jedem Editor-Tab verfügbar. Beim regulären Schließen wird versucht, Aufräumnachrichten vor dem Port-Close zuzustellen.
- Auf dem Pattern-Nachrichtenpfad sind kein SysEx, RQ1/DT1, Program Change oder Schreiben in den internen Pattern-Speicher zulässig.

### Benannte Pattern-Dateien

- **Pattern Save**, **Pattern Save As…** und **Pattern Load…** verwenden eine eigene A/B-Zielauswahl, die weder Wiedergabequelle noch KEEP noch Transferauswahl verändert. Save As wählt eine Datei und ordnet sie für die Sitzung zu; Save ersetzt diese erst nach konkreter Bestätigung, ohne Zuordnung öffnet Save Save As. Nach einer Endungsergänzung verlangt Save As eine separate Bestätigung, die den endgültigen vollständigen Pfad nennt.
- Eine `.tb3pattern`-Datei hat den versionierten Umschlag `format: "tb3-pattern", version: 1`, Herkunftsslot und genau ein vollständiges `apl-pattern`-DTO. Alle musikalischen Daten, Tempo/Raster sowie kompatible unbekannte DTO-Felder bleiben erhalten. Schreiben ist atomar; ein vorhandenes Ziel verlangt ausdrückliche Ersetzungsfreigabe.
- Load validiert das gesamte Dokument vor jeder Mutation und bestätigt das Ersetzen eines belegten A/B-Arbeitsbereichs. Gegenpattern, Wiedergabequelle und KEEP-Kontext bleiben erhalten. Benannte Dateien, Sound-Presets, `current/previous.tb3pattern`-Recovery, SMF-/PRM-Import/-Export und Hardware-SysEx sind getrennte Pfade; Pattern-Dateiaktionen senden kein MIDI/SysEx. Dateizuordnungen sind sitzungsbezogen und werden nicht zur Recovery-Referenz.

### Step-Anleitung und lokale PRM-Verarbeitung

- **Step-Anleitung…** erzeugt direkt aus dem aktuell gewählten A/B eine Markdown-Schrittliste für die manuelle STEP-REC-Eingabe. Dafür ist kein Backup erforderlich; es entstehen keine PRM-/Manifest-Dateien und keine MIDI-Ausgabe.
- **PRM exportieren…** ist davon getrennt und erzeugt nur die Ziel-PRM und `manifest.json`. Vollständiges 64er-Backup, SHA-256-Prüfung, gültige Zielvorlage, bestätigter Slot und neuer leerer Ausgabeordner bleiben verbindlich. Original-Backup und Gegenpattern bleiben unverändert; kein Restore und keine MIDI-Ausgabe.
- Beide Pfade unterstützen 1–32 Steps, Normal-/Triolenraster, Note, Rest, Reattack, Tie, Accent und Slide. Nur der PRM-Export erhält Metadaten, inaktive Steps und latente Rest-Pitches der Backup-Zielvorlage.
- **PRM importieren…** prüft eine einzelne Datei streng, zeigt eine Vorschau und übernimmt sie erst nach Bestätigung nach A oder B; Gegenpattern und Wiedergabequelle bleiben erhalten.

### Direkter Pattern-SysEx-Pfad (Abnahme begrenzt)

- Dope Robot Editor 2.21 belegt Settings/Pitch/Slide/Gate/Accent unter `30 00 00/02/04/06/08 00`, fünf DT1 mit 196 Bytes sowie Einzel-Step-DT1 durch Addition des nullbasierten Stepindex.
- Der Core kodiert exakt diese Frames und die originalen RQ1; Pitch wird mit Requestgröße 50 angefragt, aber mit 32 Payloadbytes verifiziert. Gate ist `0=ON`, `1=OFF`.
- Die Engine liest vor jedem Write alle fünf Blöcke des aktuell am Instrument gewählten Puffers, verlangt bestätigte Identity und eine separate Slotbestätigung und vergleicht danach alle fünf Blöcke live.
- Diese Adressen wählen keinen Slot und belegen keinen Kaltstart-Commit. Live-Rücklesung und Persistenz werden getrennt bewertet; es gibt keinen automatischen Retry oder Restore.
- SYSEX-P6 bestätigte einen deterministischen 17-Step-Transfer: exakte 196 Bytes, alle fünf Live-/Cold-Blöcke, finales PRM und 63/63 Nichtziel-Slots. Der produktive Transfer ist mit geführtem Speichern freigegeben: bei STOP einmal REALTIME REC (`rEC`), keine Noten/laufende Aufnahme, direkt regulär kaltstarten.
- Wire-/PRM-Mapping ist für alle fünf Blöcke bestätigt. F2-Slide-/Tie- und F4-Accent-Semantik folgt weiterhin dem R2-Mapping und wurde nicht unabhängig akustisch neu abgenommen. Der bisherige Playback-Nachrichtenpfad bleibt frei von SysEx und Pattern-Memory-Writes.

### SMF-Import/-Export im eingebetteten Editor

- Natives `SMF importieren…` akzeptiert Standard MIDI File Formate 0 und 1 (`.mid`/`.midi`), maximal 128 KiB, und zeigt Importannahmen/Warnungen. Der Export schreibt eine Format-0-Datei mit einer Spur.
- Quantisiert auf 16tel, leitet Ties aus der Dauer, Accent aus einer einstellbaren Velocity-Schwelle (Standard ≥100) und Slide aus Überlappung (Standard ≥2 % eines Steps) ab.
- Erkennt wiederholte 16-/32-Step-Perioden und faltet sie auf eine Periode.
- Der native SMF-Import bricht bei erkannter Mehrstimmigkeit oder bei mehr als 32 Steps nach möglicher Wiederholungsfaltung ab.
- Über das eingebettete `LOAD` kannst du in diesen Fällen ausdrücklich die höchste oder tiefste Note pro Step wählen beziehungsweise nur die ersten 32 Steps importieren.
- Exakte Velocity, Microtiming, Swing und Gate pro Note bleiben nicht erhalten. Slides auf gleicher Tonhöhe können beim Re-Import zu Ties werden.
- Natives `SMF exportieren…` schreibt die aktuelle Quelle mit dem TB-03/TB-3-Profil: 96 PPQ, Velocity 64/127, 50 % Gate, 10 % Überlappung, ein Loop, aktuelles BPM, MIDI-Kanal 1 in der Datei und CC#102 um Slide-Ziele. Für die Wiedergabe auf der TB-3 auf Kanal 2 routen/umweisen.
- Der Export erfolgt atomar und schreibt nicht auf die TB-3. Der eingebettete Export bietet weder Profil-/Loop-Downloadknöpfe der Browserversion noch Kandidatenexport.

Das eingebettete `LOAD` kann zusätzlich `.mid`, `.apl.json` und `.apl-project.json` über die WebView lesen. Projekt-/Verlaufs laden gilt für die aktuelle Sitzung. Das native `current.tb3pattern`-Projektformat Version 2 speichert A, B, gewählten Slot und Wiedergabequelle, Tempo und Generatorparameter; Version-1-Dateien bleiben lesbar. Generierungshistory, Masken und manuelle Undo-/Redo-Stapel werden nicht gespeichert. Eine gespeicherte TB-3-Quellenauswahl startet beim Programmstart nicht automatisch die Wiedergabe.

## 9. Pattern Generator V5

### Generierungs- und Distanzmodell

Der Generator zerlegt die Quelle in Rhythm, Pitch, Accent und Slide. Eine salienzgewichtete Alignment-Distanz `D` kombiniert die vier Schichten:

- Rhythm 0,35, Pitch 0,30, Accent 0,20, Slide 0,15.
- Die Onset-Ausrichtung erlaubt kleine Verschiebungen mit Kosten 0,45 pro Step und Salienzgewichtung; Einfügungen/Löschungen und Dauerunterschiede beeinflussen ebenfalls Rhythm.
- Pitch-Kosten behandeln Oktaväquivalenz anders als andere Tonhöhenänderungen und skalieren größere Intervalle.
- `Material-D` sucht zusätzlich über Rotationen und eine kleine Transpositionsausrichtung. Der Abstandsregler verwendet das positionsfeste `D`, nicht Material-D.

`D` ist auf 0–1 normalisiert, aber keine wahrnehmungspsychologische Ähnlichkeitsgarantie. Die Baseline ist der Median der Distanz von 300 deterministischen Zufallspatterns mit Länge und Skala der Quelle; 100 % am Regler bedeutet diese Baseline, nicht „vollständig zufällig“.

### Fünf Modi und Regler

| Zone | Baseline-Anteil | Methode | Musikalische Absicht |
|---|---:|---|---|
| Nuance | 10–15 % | Typisierte Operatorsuche | Kleine Artikulations-, Pitch- oder Rhythmusänderungen, starker Ankerschutz. |
| Variante | 25–35 % | Typisierte Operatorsuche | Deutlich verwandte Variation über entsperrte Schichten. |
| Geschwister | 45–60 % | Typisierte Operatorsuche | Eigenständigere Schwesterpatterns; Ankerschutz wird mit wachsendem Abstand schwächer. |
| Neuinterpretation | 70–85 % | **Experimenteller** Schichttausch | Pitch oder Rhythmus ersetzen und ausgewähltes musikalisches Material behalten. |
| Fremd | 95–120 % | **Experimentelle** begrenzte Generierung | Neue Schichten unter den DNA-Bedingungen der Quelle erzeugen. |

Der kontinuierliche Regler deckt 5–120 % ab. Lücken wählen die nächstgelegene Zone. Standard ist 30 % (`Variante`), Seed 7.

Für **Neuinterpretation** bietet `Schichttausch`:

- `Rhythmus behalten / Pitch ersetzen`
- `Pitch behalten / Rhythmus ersetzen`
- `Rhythmus + Accent behalten / Pitch ersetzen`

Für **Fremd** werden alle Schichten neu erzeugt; der Selektor wird nicht verwendet. Beide experimentellen Methoden ignorieren Schichtsperren und Step-Bereichsmasken und weisen in der Oberfläche darauf hin.

### Typisierte Operatoren

- Pitch: nächster Skalenton, Oktave auf/ab, Ton aus dem Notenvorrat der Quelle.
- Accent: umschalten.
- Slide: umschalten.
- Rhythm: stumm, aktiv, Tie setzen, Tie lösen, Onset um einen Step in einen angrenzenden Rest schieben (einschließlich zulässigem Wraparound).

Die Suche verwendet bis zu 400 Versuche mit höchstens 24 Operatoren pro Kandidat. Die Toleranz lautet `clamp(0,12 × Ziel-D, 0,008, 0,03)`. Behalten wird der Kandidat mit dem geringsten Fehler zur Zieldistanz plus DNA-Strafwert.

Prägnante Steps — Downbeats, Accents, Slides, einmalige/extreme Pitches und Synkopen — werden geschützt; dieser Schutz wird mit wachsendem Zielabstand schwächer. Die DNA-Leitplanken bestrafen standardmäßig Dichte unter 25 %, Dichteänderung über 20 Prozentpunkte sowie Accent- oder Slide-Anteil über 60 %.

### Seeds, Semantik und Masken

- Der Kern verwendet `splitmix32` + `xoshiro128**` mit Seed; `Math.random()` wird nicht verwendet.
- Gleiche Quelle, Seed, Abstand, Semantik, Swap-Modus, Masken und Engine-Version reproduzieren ein Ergebnis. Der TypeScript-Seed reproduziert nicht den Zufallsstrom des alten Python-Prototyps.
- `step-fest` hält Pitch/Accent/Slide bei Rhythmusänderungen an ihrem Step.
- `303-Liste` erhält die geordnete Notenliste und legt sie über die neue Timingliste.
- `[L]` sperrt eine Schicht für Operatorsuche und Nachbarschaft.
- Ziehen über Step-Köpfe begrenzt die Mutation auf diesen Bereich. Tie-Ketten und Shifts werden so eingeschränkt, dass Sperren/Masken nicht still verletzt werden.
- Ist das Ziel nicht erreichbar, meldet die Oberfläche den erreichten Wert und gegebenenfalls eine Schätzung des maximal erreichbaren Abstands.

### Nuance Explorer, Vergleich und Verlauf

- Zählt gültige, distinkte, normalisierte Nachbarn mit genau einem Eingriff auf, entfernt Duplikate und sortiert nach Distanz.
- Schichtfilter: alle, Rhythm, Pitch, Accent oder Slide. Linke/rechte Pfeile durchschalten die Nachbarn.
- Die Kandidatenansicht markiert geänderte Zellen und zeigt die Quell-Pitches als Schatten.
- Distanzbalken zeigen Gesamt-D, r/p/a/s-Komponenten und Material-D.
- `A/B` wechselt angezeigte und native Wiedergabeseite an der nächsten Loop-Grenze. B muss vor der Wiedergabe nicht gesichert werden.
- `KEEP` ergänzt einen Verlaufsknoten und macht den Kandidaten zur neuen Quelle. `Verwerfen` verwirft ihn. Wird das gewählte B entfernt, wechselt die Wiedergabeauswahl konsistent zu A.
- Undo/Redo und Klick auf einen Verlaufsknoten erlauben nichtlineare Zweige für A; B verwendet den unabhängigen manuellen Bearbeitungsstapel. Das Operator-Protokoll listet generierte Eingriffe und Steps.
- Die native Persistenz speichert A, B, gewählten Slot/Quelle, BPM, Seed, Abstandsanteil, Rhythmus-Semantik und Swap-Modus. Generierungshistory, Masken und manuelle Undo-/Redo-Stapel bleiben sitzungsbezogen.
- `current.tb3pattern` wird atomar ersetzt; die vorherige gültige Datei wird `previous.tb3pattern`. Eine defekte aktuelle Datei wird quarantänisiert und nach Möglichkeit die vorherige verwendet.

### Im eingebetteten Editor nicht enthalten

Der interne Vorhörsynth, die Web-MIDI-Auswahl, Test Mode und Browser-Downloads der separaten Browserversion sind nicht verfügbar. Direkte Zellbearbeitung ist implementiert; Ein-Klick-Leerpattern, interner TB-3-Pattern-Transfer und Cloud-Dienste sind nicht enthalten. Die Mutationsalgorithmen wurden durch die direkte U2-Bearbeitung nicht verändert.

## 10. Diagnose

Sofern nicht anders angegeben, nur mit `--diagnostics` verfügbar:

- Inspector mit Wert, Trust, Quelle, Pending, Dirty, Referenz, Zeitstempel, Verlauf und Konflikten.
- `Send my value again` für eine erhaltene Absicht, nur mit Live-Edit und erlaubtem Ausgabepfad.
- MIDI Monitor mit begrenzter Ausgabe; `Raw expert mode` zeigt ansonsten gekürzte Protokolldetails.
- `Read timeout` von 100 bis 5000 ms in 50-ms-Schritten (Standard 750 ms).
- `Read all readable` ist auch im Normalmodus verfügbar, aber während Playback/Leseaktivität gesperrt.
- `Export diagnostics` schreibt `capability-report.txt` und `session-log.txt` in den Anwendungsdatenordner. Der Abschlussdialog zeigt den vollständigen Ordnerpfad zum Markieren und Kopieren und bietet `Pfad kopieren` und `Ordner öffnen`. Receive, Load und Save stehen als `Workflow:`-Zeilen im Session-Log.
- Der Diagnosemodus schreibt `session-log.txt` automatisch im Leerlauf und nach dem Shutdown-Aufräumen; während Playback wird das Log nicht geschrieben und der MIDI-Sendepfad bleibt frei von Dateizugriffen. Das Speicher-Log ist auf 20.000 Ereignisse begrenzt und meldet verworfene ältere Ereignisse.
- `Test Host: Cutoff` ist ein Entwicklungstest der Host-Automation, keine DAW-Integrationsfunktion.
- Pattern Lab ergänzt Hardware-Freigabe und Neu laden der Ansicht im Diagnosemodus.

## Ausdrücklich nicht implementiert oder nicht freigegeben

- Pattern-Auswahl, Program Change, Tone-Wechsel, Factory Reset, Firmware- oder Bootloader-Operationen. Der ausdrücklich bestätigte Transfer des aktuellen Pattern-Puffers ist separat oben dokumentiert.
- Audioverarbeitung, TB-3-Klangengine, DAW oder interner Synth im eingebetteten Pattern Lab.
- MIDI-Clock-Ausgabe an andere Geräte oder Ports (Clock-Thru über die TB-3 hinaus) sowie MIDI Clock über denselben Windows-Port wie die TB-3-Verbindung.
- Ein-Klick-Erzeugung leerer Patterns. Direkte Step-Bearbeitung und `B aus A anlegen` sind implementiert.
- Allgemeine Patch-Import-/Exportdialoge, Cloud-Konten, Telemetrie, Pattern-Marketplace oder Machine Learning.
- Unterstützungszusagen für TB-03, TB-303, PLUG-OUT-Varianten, macOS, Linux oder ungetestete Verbindungstopologien.
