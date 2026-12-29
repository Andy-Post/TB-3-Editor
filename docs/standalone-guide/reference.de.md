# Roland TB-3 Standalone Editor — Benutzerhandbuch

[English](USER_GUIDE.md) | **Deutsch**

Dieses Handbuch richtet sich an TB-3-Besitzer, die Sounds bearbeiten, Patches verwalten und Basslines entwickeln möchten, ohne Quellcode zu lesen. Es beschreibt ausschließlich die **Standalone-Anwendung**, die über dieses Repository bereitgestellt wird.

Behandelte Version: **0.3.0** mit eingebetteter Pattern-Lab-Quelle `bfa4897`. Die neuen Library-Funktionen sind softwareseitig getestet; die historische Hardwareabnahme von 0.1.0 wird dadurch nicht erneut ausgestellt. Lies vor einem Einsatz in Performance oder Produktion den Abschnitt [Aktuelle Einschränkungen](#18-aktuelle-einschränkungen).

## 1. Was du benötigst

- Eine **Roland AIRA TB-3 (2014)** für Gerätebearbeitung und Playback.
- Eine direkte USB-Verbindung zwischen TB-3 und Computer. Das ist der getestete Aufbau.
- **Windows 10 oder 11, 64 Bit**, als Zielplattform des Pakets. Die dokumentierte reale Hardwareumgebung ist Windows 10 Pro 22H2; Windows 11 ist nicht separat bestätigt.
- Die **Microsoft Edge WebView2 Runtime** für Pattern Lab. Der übrige Editor funktioniert auch ohne sie.
- Den vollständigen Release-Ordner mit EXE, `PatternLab/`, Laufzeit-DLLs, Lizenzen und Quellcodearchiv.

Der MIDI-Kanal der TB-3 muss zum fest eingestellten **Kanal 2** des Editors passen. Stelle ihn wie im Roland Owner's Manual beschrieben am Instrument ein; die Standalone-Oberfläche besitzt keine Kanalauswahl.

Für die Nutzung eines Pakets werden weder Compiler noch Node.js, Java, eine DAW oder ein Internetkonto benötigt.

## 2. Installation und erster Start

1. Entpacke den gesamten ZIP-/Ordnerinhalt an einen beschreibbaren Ort deiner Wahl.
2. Verschiebe `TB-3 Standalone Editor.exe` nicht ohne `PatternLab/` und die mitgelieferten DLLs.
3. Schließe die TB-3 an und schalte sie ein. Stoppe ihren internen Sequencer und reduziere die Abhörlautstärke.
4. Schließe für die erste Einrichtung andere MIDI-Anwendungen und Editorinstanzen.
5. Starte `TB-3 Standalone Editor.exe` per Doppelklick.
6. Der Editor öffnet **Performance** mit ausgeschaltetem `Live-Edit` und ohne automatische Geräteverbindung. Beim Start werden weder Patch noch Standardwert oder Note gesendet.

Die folgenden Performance-Bilder sind historische S2-Aufnahmen. Die abgenommene U2-Oberfläche ergänzt eine globale Transportzeile unter der oberen Leiste und überarbeitet die Controls:

![Historische S2-Performance](screenshots/performance-normal-e756039.png)

In schmalen Fenstern kürzt die Section-Navigation auf `P/S/E/L/D/PL`; globales Start/Stop verwendet `GO/ST` und Panic `PN`:

![Historisches S2-Mini-Layout](screenshots/performance-mini-e756039.png)

## 3. TB-3 verbinden

1. Öffne **Device** in der linken Navigation.
2. Wähle im Input-Feld den MIDI-Eingang der TB-3 und im Output-Feld den zugehörigen MIDI-Ausgang.
3. Falls Ports fehlen, prüfe USB und Treiber und wähle danach **Refresh ports**.
4. Wähle **Connect**.
5. Warte auf zwei getrennte Dinge:
   - Der Geräte-Chip wechselt von `Ports open · identity pending` zu **`TB-3`**.
   - Das initiale Lesen von Patch, Distortion, EFX1 und EFX2 ist abgeschlossen.
6. Lies die Statuszeile unten, falls ein Block ungelesen bleibt.

Geöffnete Ports allein bestätigen das Gerät nicht. Bei `Not a TB-3` oder ausstehender Identity bleiben Schreibzugriffe und Pattern-Playback gesperrt.

`Auto reconnect` ist zunächst aktiviert. Es verbindet nach einem Verbindungsverlust nur dasselbe ausgewählte Portpaar erneut. Dabei wird das Gerät wieder gelesen, aber weder deine alten Änderungen erneut gesendet noch ein Pattern neu gestartet.

## 4. Oberfläche und Bedienelemente

### Obere Leiste

| Bedienelement | Funktion |
|---|---|
| `TB-3 EDITOR` | Produktbezeichnung. |
| Geräte-Chip | `No device`, `Ports open · identity pending`, `TB-3` oder `Not a TB-3`. Nur bestätigtes `TB-3` erlaubt Writes. |
| `Live-Edit` (`Live` in Mini) | Wechselt zwischen Auswahl ohne Schreiben und bewussten Einzelparameter-Writes. Bei jedem Start aus. |
| Patch-Name | Von `Save` verwendeter Name. `Receive` schlägt einen eigenen Namen vor (`TB-3 Receive <Datum Uhrzeit>`). |
| Dirty-Punkt | Mindestens ein Wert weicht von der aktuellen gespeicherten Referenz ab. Die Erläuterung erscheint per Tooltip. |
| `Save` | Speichert den Arbeitszustand in der bestätigten Arbeitsreferenz; ohne gültige Referenz wie `Save As`. Sendet nichts. |
| `Save As` (`As` in Mini) | Legt aus dem Arbeitszustand immer eine neue Datei mit freier, namensunabhängiger ID an. |
| `Send` | Überträgt den ganzen Arbeitsstand in den aktiven Sound-Puffer der TB-3 und prüft die Blöcke per Rücklesung. Gespeicherte Sounds ändern sich erst, wenn du am Gerät speicherst. |
| `Receive` | Übernimmt den Hardware-Sound in den Editor: liest alle offiziell lesbaren Blöcke und setzt sie als Arbeitsstand. Es entsteht keine Datei; erst `Save`/`Save As` legt ein neues Preset an. |
| `Settings` | Öffnet Device; im Full-Layout verfügbar. Device ist immer in der Navigation erreichbar. |
| Status-Pill | Synchronisations-/Verbindungsübersicht; in Mini ein Punkt mit Tooltip. |
| Globale Transportzeile | Start/Stop, Wiedergabestatus und Quellenauswahl: `TB-3 · interner Sequencer`, `Pattern Lab · Quelle A` oder `Pattern Lab · Kandidat B`. B ist nur aktiv, wenn es existiert. |
| Untere Statuszeile | Details zu Speichern, Receive, Read, Autosave und Ablehnungen. Längere Texte erscheinen per Tooltip. |

### Linke Navigation

- **Performance:** Live-Controller, Envelope X/Y und Scatter.
- **Sound:** Oszillatoren, Mixer, Decay, Volume und optionale Extended-Werte.
- **Effects:** Distortion, EFX 1 und EFX 2.
- **Library:** gespeicherte Patches, Suche, Tags, Favoriten und Vergleich.
- **Device:** Ports, Verbindung, Reconnect, offizielle Reads und Extended Layer.
- **Pattern Lab:** Pattern-Import, Varianten, Playback und SMF-Export.
- **Panic:** stoppt Noten und sendet All Notes Off plus All Sound Off, sofern die Verbindung dies erlaubt. Bei hängenden Noten verwenden. Globales Start/Stop befindet sich in der Transportzeile, nicht in der Section-Navigation.

### Sicher bearbeiten

Mit ausgeschaltetem **Live-Edit** wählt ein Klick einen Parameter nur aus. So solltest du einen Patch zunächst ansehen.

Mit eingeschaltetem **Live-Edit**:

- Regler vertikal ziehen;
- Schalter anklicken;
- linkes oder rechtes Drittel einer Segmentauswahl zum Verringern/Erhöhen anklicken;
- auf `ENVELOPE X / Y` ziehen, um beide Achsen zu ändern.

Ein Regler verlangt eine kleine Ziehbewegung vor dem Schreiben. Halte **Shift** für Feineinstellung; ein Shift-Wechsel während des Ziehens erzeugt keinen Wertsprung. Das Mausrad scrollt nur und bearbeitet nie. Werte außerhalb zulässiger Bereiche, unbenutzte Effekt-Slots und nicht unterstützte Ausgaberichtungen werden ohne Write abgelehnt.

Schalte Live-Edit nach einer bewussten Änderung sofort wieder aus, besonders während ein Pattern läuft.

### Trust-Linien und unbekannte Werte

Ein Strich (`–`) bedeutet **unbekannt**, nicht null. Die Linie unter einem Control und sein Tooltip erklären den Zustand:

- **OBSERVED:** von der TB-3 gelesen;
- **WRITTEN:** vom Editor gesendet, aber noch nicht durch spätere Gerätebeobachtung bestätigt;
- **ASSUMED:** lokal, geladen oder wiederhergestellt, nicht bestätigt;
- **amber Konflikt:** Das Gerät meldete einen anderen Wert, während deine frühere Absicht erhalten bleibt.

Nicht jedes Control sendet ein Echo. `WRITTEN` ist deshalb nicht automatisch ein Fehler. Umgekehrt beweist eine gesendete MIDI-Nachricht allein keine hörbare Geräteänderung.

## 5. Performance

Die schreibbaren Live-Regler sind **Cutoff, Resonance, Accent, Effect, Tuning, Env Mod X, Env Mod Y, Scatter Type und Scatter Depth**. Sie verwenden Kanal 2 und Werte 0–127.

`ENVELOPE X / Y` bearbeitet zwei unabhängige Werte mit einem Pad. Jede Achse besitzt einen eigenen Trust-Zustand.

**Modulation, Expression, Pattern Slide und Pattern Accent** sind sichtbar, aber für Live-Edit nicht zur Ausgabe freigegeben. Pattern Slide/Accent kann aus eingehenden CCs beobachtet werden. Diese Unterscheidung ist beabsichtigt; ein sichtbares Control bedeutet keinen freigegebenen Schreibpfad. Der frühere experimentelle MIDI-Aufnahmetest ist nach dem fehlgeschlagenen Artikulationsnachweis in der Oberfläche deaktiviert; R2 verwendet ausschließlich die geführte Step-Eingabe.

Live-CC-Werte lassen sich nicht alle durch den offiziellen Block-Read zurücklesen. Ein `Receive` kann deshalb einige Performance-Werte unbekannt lassen.

## 6. Sound

Der offizielle Sound-Bereich enthält:

- **Saw Switch, Square Switch, White Noise Switch, Pink Noise Switch**;
- **Saw Level, Square Level, White Noise Level, Pink Noise Level** (0–127);
- **Decay** und **Volume** (0–127).

Quellschalter und Pegel sind unabhängig. Jedes Paar erscheint als ein Sound-Control mit getrennten Switch-/Level-Bereichen und zwei Trust-Linien. Lies den aktuellen Geräte-Patch vor der Bearbeitung, damit du eine beabsichtigte Einstellung nicht durch einen angenommenen lokalen Wert ersetzt.

Die optionale Extended-Ebene wird unter [Extended Layer](#10-extended-layer) beschrieben.

## 7. Effects

### Distortion

Vorhanden sind **Distortion Switch, Type, Drive, Bottom, Tone, Effect Level und Dry Level**. Type wird numerisch von 0–24 gewählt. Die übrigen Bereiche stehen in [FEATURES.de.md](FEATURES.de.md#distortion).

### EFX 1 und EFX 2

Jeder Block besitzt eine numerische Typauswahl und Parameterslots. Die Slots ändern Namen und zulässige Bereiche mit dem Effekttyp.

- Typ 0 ist **Bypass**. EFX 1 unterstützt außerdem Compressor, Ring Modulator, Bit Crusher, Tremolo, Chorus, Flanger, Phaser, Delay, Pitch Shifter und EQ.
- EFX 2 unterstützt die ersten acht plus Reverb.
- Distortion, EFX 1 und EFX 2 beginnen in getrennten Gruppenzeilen. Tatsächlich unbenutzte Slots werden ohne Platzhalter ausgeblendet und können nicht bearbeitet werden.
- Bei unbekanntem Effekttyp musst du vor der Slot-Bearbeitung das Gerät lesen; unbekannte Rohwerte werden nicht durch Defaults ersetzt.

Alle Modi, Parameter und Rohbereiche stehen in den vollständigen Tabellen unter [FEATURES.de.md](FEATURES.de.md#dynamisches-efx-verhalten). Die Oberfläche arbeitet mit ganzzahligen Rohwerten; nicht jeder Rohschritt entspricht einer physischen Millisekunde, einem Dezibel oder Grad, sofern die Tabelle dies nicht ausdrücklich angibt.

## 8. Library: speichern, empfangen, laden und vergleichen

### Aktuellen Arbeitszustand speichern

1. Gib in der oberen Leiste einen aussagekräftigen Patch-Namen ein.
2. Wähle **Save As**, um eine neue unabhängige Version des aktuellen Arbeitszustands anzulegen. Tags, Favorit, Kategorie und Notiz kannst du danach im Library-Detailbereich ergänzen und mit **Metadata** speichern.
3. Wähle **Save**, wenn du die zuletzt geladene oder gespeicherte Arbeitsreferenz aktualisieren möchtest. Der Dialog nennt das konkrete Ziel. Erst nach **Replace** wird die Datei ersetzt; ihre Vorversion bleibt im Papierkorb.
4. Kontrolliere unten die Meldung und bei Bedarf ihren Tooltip mit ID und tatsächlichem Dateipfad.

Das Speichern ist rein lokal und sendet nichts an die TB-3. Neue IDs werden zufällig und unabhängig vom Namen vergeben: `Acid 1`, `Acid1` und gleiche Namen kollidieren nicht. Ein geänderter Patch-Name führt bei **Save** zu **Save As**, statt die alte Datei umzubenennen. Ist die Referenz gelöscht oder extern verändert worden, bleibt die fremde Datei erhalten und **Save** legt ebenfalls eine neue Datei an.

**Auswahl und Speicherziel sind getrennt:** Nach dem Laden von X kannst du Y markieren oder filtern. **Save** nennt und ersetzt weiterhin nur X; Y bleibt unverändert. **Save As** verwendet dagegen immer den aktuellen Arbeitszustand, **Duplicate** ausschließlich den markierten gespeicherten Patch.

### Umbenennen, duplizieren und Metadaten

- **Rename** ändert den Anzeigenamen des markierten gespeicherten Patch unter stabiler ID, nicht den Arbeitszustand.
- **Duplicate** erzeugt aus dem markierten gespeicherten Patch eine Kopie mit neuer ID. Unbekannte kompatible JSON-Felder, Rohblöcke, Performance-/Extended-Daten, Complete/Partial, Herkunft und alte Zeitwerte bleiben erhalten.
- **Metadata** speichert Name, Tags, Favorit, Kategorie und Notiz des markierten Patch. Andere Felder und der Arbeitszustand bleiben unverändert.

### Papierkorb und Wiederherstellen

- **Trash** verschiebt den markierten Patch nach Bestätigung in `Library\Trash`. Der Arbeitszustand bleibt erhalten; war die Datei die Arbeitsreferenz, führt das nächste **Save** zu **Save As**.
- Die Papierkorb-Auswahl zeigt auch nach einem Neustart die Originaldateinamen. **Restore** stellt Originalbytes und Dateinamen wieder her.
- Existiert der Originalname bereits, bietet der Dialog **Keep both** mit einem neuen Dateinamen oder **Abort** an. In beiden Fällen geht keine vorhandene Version verloren. Auch Ersetzungen legen ihre Vorversion hier ab.
- Der Papierkorb wird **niemals automatisch geleert**. Prüfe und sichere seine Einträge, bevor du sie selbst im Explorer entfernst.

### Patch von der TB-3 empfangen

1. Stoppe Pattern-Lab-Playback.
2. Bei lokalen, noch nicht gespeicherten Änderungen fragt der Editor zuerst, weil Receive den Arbeitsstand ersetzt. Am Gerät gedrehte Regler und die Pattern-Slide/Accent-Meldungen des laufenden Sequencers lösen keine Rückfrage aus.
3. Wähle **Receive** und warte auf den Abschlussdialog.
4. Nach vollständigem Read steht der Hardware-Sound im Editor, mit dem Namensvorschlag `TB-3 Receive <Datum Uhrzeit>` und Dirty-Punkt. Receive legt keine Datei an; unvollständiges Lesen oder Disconnect meldet einen Fehler.
5. Wähle **Save** oder **Save As**, um ihn als neues Preset zu speichern. Ein zuvor geladenes Preset wird dabei nicht ersetzt.

Da einige Live-CC-Werte nicht per RQ1 gelesen werden können, kann der gespeicherte Patch als `Partial` erscheinen. Das ist eine Angabe zur Informationsvollständigkeit, keine fehlgeschlagene Audioübertragung.

### Laden und vergleichen

- Wähle einen Patch, um `Complete`/`Partial` und den read-only Vergleich `patch / working / trust` zu sehen.
- **Load** validiert den Patch und macht ihn zum Arbeitsstand (Sollzustand). Bei ungespeicherten Änderungen fragt Load vorher; Abbrechen ändert nichts. Ohne bestätigte TB-3 sendet Load nichts; die Statuszeile meldet `TB-3 unverändert`.
- Mit bestätigter TB-3 fragt Load einmal und überträgt dann in den aktiven Sound-Puffer mit Rücklese-Prüfung ([Tests](testing.md#ux-001--ux-002--presetverwaltung)). Als Controller sendet der Transfer nur Cutoff, Resonance, Env Mod X und Accent. Das Ergebnis nennt geprüfte Blöcke und den Zustand des EFFECT-Ziels. Ältere Presets ohne EFFECT-Ziel lassen die Zuordnung am Gerät unverändert.
- Ein empfangener und gespeicherter Patch heißt `TB-3 Receive <Datum Uhrzeit>`, sofern du den Vorschlag nicht änderst. Gleichnamige Presets zeigt die Liste mit Herkunft, Datum und ID-Ende; `Save As` unter vorhandenem Namen fragt nach.
- Im Patch fehlende Werte bleiben unverändert, besitzen aber keine Patch-Referenz. Sie werden nicht durch erfundene Defaults ersetzt.
- Bearbeite danach einzelne Werte per Live-Edit. Send überträgt den ganzen Arbeitsstand.

Die Suche umfasst Name, Kategorie, Notizen und Tags. `Favorites only` begrenzt die Liste. Unlesbare Patchdateien werden namentlich gemeldet statt still übersprungen.

### Patchdateien manuell kopieren

Die Library liegt normalerweise unter:

```text
%APPDATA%\TB3Editor\Library
```

Jeder Patch ist eine `.tb3patch`-JSON-Datei. Du kannst diese Dateien mit dem Windows-Explorer sichern oder kopieren. Es gibt keinen allgemeinen Patch-Import-/Exportknopf. Nach dem Kopieren während des Programmlaufs aktualisiere die Liste durch eine Such-/Filteränderung oder starte neu. Auch manuell umbenannte Dateien und zwei Dateien mit derselben internen Alt-ID bleiben getrennt, weil Aktionen den tatsächlichen Quellpfad und dessen SHA-256-Version prüfen. Ungültige Dateien sowie Symlink-/Reparse-Ziele und Pfade außerhalb der Library werden abgelehnt. Vermeide gleichzeitige Bearbeitung durch andere Programme; vor einem Replace wird die erwartete Version erneut unmittelbar vor dem atomaren Commit geprüft.

## 9. Recovery und Speicherorte

Standard-Datenordner:

```text
%APPDATA%\TB3Editor
```

- `Library\`: Patches, `Trash\` mit wiederherstellbaren Originalversionen und `working-state.tb3recovery` mit Dateiname und Digest der Arbeitsreferenz.
- `PatternLab\`: `current.tb3pattern`, `previous.tb3pattern`, mögliche `.bad`-Quarantänedateien und WebView2-Daten.
- `session-log.txt` und `capability-report.txt`: nur Diagnosemodus.

Der Arbeitszustand wird alle fünf Sekunden und beim regulären Schließen gespeichert. Beim Start sind wiederhergestellte Werte unbestätigt; nichts wird automatisch gesendet. Bei einem Absturz können Änderungen seit dem letzten Autosave fehlen. Defekte Recovery-Dateien werden beiseitegelegt statt gelöscht.

Fortgeschrittene/portable Setups können vor dem Start `TB3EDITOR_DATA_DIR` auf einen anderen Datenstamm setzen. Verwende für Tests einen separaten Ordner und nicht denselben Ordner für mehrere laufende Instanzen.

Für einen vollständig hardwarefreien Lauf steht zusätzlich `--offline-data-dir "<absoluter isolierter Ordner>"` zur Verfügung. Dieser Schalter verwendet den angegebenen Datenordner und sperrt reale MIDI-Enumeration, Port-Opens und sämtliche MIDI-Sends. Relative Pfade, Dateipfade, Laufwerkswurzeln und der produktive Standard-Datenordner werden abgelehnt. Ohne den Schalter bleibt das bisherige Verhalten unverändert.

Ohne angeschlossene TB-3 bleibt der Editor stumm. Presets und Patterns lassen sich offline verwalten, bearbeiten und erstellen. Zum Anhören im Editor ist die TB-3 erforderlich. Ein exportiertes MIDI-Pattern kannst du alternativ in einer DAW mit einem Software-Instrument abspielen.

## 10. Extended Layer

**Vorsicht:** Diese Funktionen stammen aus Reverse Engineering und sind nicht von Roland dokumentiert. Sichere dein Gerät vor Experimenten und stelle sicher, dass du die Sicherung zurückspielen kannst.

1. Öffne **Sound** und scrolle unter den offiziellen Controls zum Extended-Sicherheitspanel.
2. Aktiviere **Enable Extended Layer**. Das allein sendet nichts.
3. Wähle **Extended lesen**, während du verbunden bist und kein Pattern läuft.
4. Violette `EXT`-Panels zeigen gespeicherte VCF- und LFO-Werte.
5. Nur **LFO Retrigger** ist schreibbar, mit denselben Live-Edit-/Identity-Schutzregeln. Alle anderen Extended-Controls sind schreibgeschützt.

Extended VCF Cutoff und Resonance sind gespeicherte Sound-Werte, nicht die Live-Regler Cutoff/Resonance in Performance. Das Aktivieren startet keine automatischen Extended-Reads. Beim Deaktivieren bleiben Extended-Patchdaten inert.

## 11. Pattern Lab: erstes Pattern

1. Öffne **Pattern Lab** und warte, bis die eingebettete Ansicht geladen ist.
2. Wähle über **Beispiele …** ein mitgeliefertes Pattern, über **LOAD** eine MIDI-/JSON-Datei oder den nativen Knopf **SMF importieren…**.
3. Lasse beim MIDI-Import **Accent ≥** zunächst auf 100 oder wähle die Velocity-Schwelle deines Clips.
4. Lies **Importannahmen**. Dort stehen Quantisierung, Länge, Root-Schätzung, Accent, Slide, Wiederholungsfaltung und verworfenes/aufgelöstes Material.
5. Stelle **BPM** ein (40–300).
6. Wähle bei bestätigter TB-3-Verbindung in der globalen Transportzeile `Pattern Lab · Quelle A` und drücke **Start** oder die Leertaste, während Pattern Lab den Fokus hat.
7. Drücke globales **Stop**, bevor du `Receive` oder `Read all readable` verwendest.

Im Normalmodus ist Start selbst die bewusste Wiedergabeanforderung. Es gibt keine zusätzliche Freigabecheckbox. Im Diagnosemodus verlangt Hardware-Playback zusätzlich die ausdrückliche Freigabe.

Für Pattern Lab A/B sendet der Editor Noten auf Kanal 2. Accent wird zu höherer Velocity, Slide zu kurzer Legato-Überlappung ohne CC#102. Diese Wiedergabe schreibt nicht in den Pattern-Speicher der TB-3.

Um stattdessen den **internen TB-3-Sequencer** zu verwenden:

1. Stelle `MIDI Clock Source = AUTO` an der TB-3 ein, wie im Owner's Manual beschrieben. `INTERNAL` folgt der Editor-Clock nicht.
2. Wähle das gewünschte Pattern am Instrument selbst. Der Editor kann interne Patterns nicht auswählen; dieser Transport schreibt selbst keine Pattern-Speicherdaten.
3. Wähle `TB-3 · interner Sequencer` in der globalen Transportzeile und drücke **Start**.
4. Der Editor sendet `FA`, danach `F8` mit 24 PPQN im Pattern-Lab-BPM. Der Status bleibt `START GESENDET · UNBESTÄTIGT`, weil die TB-3 ihren Wiedergabezustand nicht bestätigt.
5. Globales Stop sendet `FC` und beendet die Clock. Panic sendet zusätzlich All Sound Off.

A↔B wechselt an der nächsten Loop-Grenze. Ein Wechsel zwischen TB-3 und Pattern Lab stoppt die alte Quelle zuerst und verlangt einen erneuten bewussten Start. Keine Quelle startet automatisch nach Programmstart oder Reconnect.

## 11.1 Step-Anleitung, PRM-Export und PRM-Rückimport

Diese lokalen Wege übertragen **nicht automatisch** in die TB-3. Step-Anleitung und PRM-Export sind getrennte Funktionen. Der gescheiterte P2-USB-Einzelrestore bleibt FAIL und wird nicht verwendet.

Wähle in der nativen Pattern-Lab-Leiste **A oder B**. Diese Quelle ist unabhängig von der gerade hörbaren Quelle A/B/TB-3. B ohne KEEP kann verwendet werden; fehlendes B wird abgelehnt. Der **Zielslot** wird über Bank/Platz gewählt; Vorgabe ist der freigegebene Testslot 34 = Bank 5, Platz 2.

### Step-Anleitung ohne Backup

1. Wähle **Step-Anleitung…** und anschließend direkt den Speicherort für die Markdown-Datei. Ein Backup ist nicht erforderlich.
2. Der Editor erzeugt die Anleitung unmittelbar aus dem gewählten aktuellen Pattern A oder B und schreibt nur `STEP-GUIDE.md` beziehungsweise die gewählte `.md`-Datei. Es entstehen weder PRM-Datei noch `manifest.json`; kein Backup wird gelesen und keine MIDI-Nachricht wird gesendet.
3. Folge der Schrittliste im regulären STEP-REC-Modus der TB-3.

### PRM-Export mit Backupprüfung

1. Erstelle weiterhin ein vollständiges Backup mit allen 64 PRM-Dateien, wenn du eine PRM-Vergleichsdatei benötigst.
2. Wähle **PRM exportieren…**, danach den vollständigen Backup-Ordner und anschließend einen **neuen, leeren lokalen Ausgabeordner**.
3. Der Editor validiert alle 64 Dateien, berechnet ihre SHA-256-Werte und schreibt nur `manifest.json` und genau die Zieldatei `TB3_PTN<n>.PRM`. Original-Backup und Gegenpattern bleiben unverändert. Keine Step-Anleitung und keine MIDI-Nachricht wird erzeugt.
4. Die PRM-Datei ist **kein Restore-File**. Nach einer manuellen Eingabe dient ein neues Vollbackup dem Soll/Ist-Vergleich.

Unterstützt sind 1–32 Steps, normales und triolisches Raster (`stepsPerBeat` 4/3), Note, Rest, Reattack, Tie, Accent und Slide einschließlich Loopkante. Der dokumentierte Sequenz-Pitchbereich ist MIDI 12–96 (C0–C6). Länge 33–64, andere Raster, ungültige Ties oder Pitches werden ohne Ausgabe abgelehnt. Die Anleitung verwendet ausschließlich die aktuellen Werte des gewählten Patterns. Nur der PRM-Export verwendet die geprüfte Zielvorlage aus dem Backup und erhält deren `GATE_WIDTH`, `BANK`, `PATCH`, inaktive Steps und latente Rest-Pitches. F2 ist quellseitig Slide/Tie, F3 Rest, F4 Accent.

**PRM importieren…** liest eine einzelne PRM-Datei streng ein und zeigt zuerst die Schrittfolge. Erst nach Bestätigung wird sie in das in der Auswahl genannte Ziel A oder B übernommen. Das jeweilige Gegenpattern und die Wiedergabequelle bleiben erhalten; Abbruch und beschädigte/unbekannte Dateien verändern nichts. Auch dieser Vorgang sendet keine MIDI-Nachrichten.

## 11.2 Direkter SysEx-Patterntransfer mit geführtem Speichern

Dope Robot Editor 2.21 belegt fünf Blöcke auf dem **aktuell am Instrument gewählten Pattern-Puffer**: Settings `30 00 00 00`, Pitch `30 00 02 00`, Slide `30 00 04 00`, Gate `30 00 06 00` und Accent `30 00 08 00`. Die fünf DT1-Frames umfassen 196 Bytes. Die Adressen enthalten keine Slotnummer; die Software kann die physische Slotwahl nicht selbst prüfen.

SYSEX-P6 bestätigte den vollständigen Transfer auf Slot 34: exakte 196 Bytes, alle fünf Live- und Cold-Blöcke, finales PRM und 63/63 unveränderte Nichtziel-Slots. Der produktive Ablauf ist deshalb mit dem an P5/P6 abgenommenen Panel-Speichervorgang freigegeben:

1. Sichere wichtige Patterns mit einem vollständigen Backup. Wähle Quelle **A/B** und den Zielslot in der nativen Leiste. Wähle denselben Slot an der TB-3, Pattern Lock **OFF**, Sequencer **STOP**.
2. **Aktuellen Slot lesen…** liest zuerst alle fünf Blöcke. Prüfe den bestätigten Zielslot; ein Wechsel zwischen Read und Write ist nicht zulässig.
3. **DT1-Schreiben bestätigen…** und der Warndialog senden genau einmal fünf DT1 mit 196 Bytes. Warte auf die vollständige Live-Rücklesung. Bei Fehler oder Abweichung nicht wiederholen.
4. Zum dauerhaften Speichern an der TB-3 bei STOP **REALTIME REC genau einmal** drücken. Beobachteter Zustand: REALTIME REC ON, PLAY/STOP blinkt, Display `rEC`. Keine Noten, kein START/STOP und kein zweiter Druck.
5. Direkt aus `rEC` USB/MIDI trennen und die TB-3 regulär kaltstarten. Anschließend anderen Slot und erneut den Zielslot wählen. Mit erneutem RQ1 und einem Vollbackup prüfen, ob der Zielinhalt persistent ist.

Es gibt keinen automatischen Retry oder Restore. Die P4/P5/P6-Belege sind in [QUELLENLAGE.md](../QUELLENLAGE.md) und [SYSEX-MAP.md](../SYSEX-MAP.md) zusammengefasst; temporäre Controller-Arbeitsdateien gehören nicht zum integrierten Quellbestand. F2/F3/F4 und inaktive Steps wurden in P6 wire- und PRM-seitig verifiziert; die musikalische F2-Slide-/Tie- und F4-Accent-Semantik folgt dem bestehenden R2-Mapping und wurde durch den Bytevergleich nicht unabhängig akustisch neu bewiesen. Andere Slots verwenden denselben aktuellen Edit-Puffer, waren aber nicht Gegenstand separater Hardwareläufe.

## 12. MIDI- und JSON-Import im Detail

### MIDI

Der Editor und die TB-3 arbeiten monophon. Mehrstimmigkeit kann in der importierten MIDI-Datei vorkommen. Als Vorlage eignet sich eine monophone Bassline mit 16 oder 32 Sechzehntel-Steps.

- Onsets werden auf 16tel quantisiert.
- Aus Dauern entstehen Noten und Ties.
- Velocity ab der Accent-Schwelle wird zu Accent; die exakte ursprüngliche Velocity bleibt nicht erhalten.
- Überlappung mit der Folgenote wird zu Slide; Microtiming, Swing und Gate pro Note werden angenähert oder gehen verloren.
- Wiederholte 16-/32-Step-Perioden können auf eine Periode gefaltet werden.
- **LOAD** in der eingebetteten Ansicht bietet bei erkannter Mehrstimmigkeit die höchste oder tiefste Note pro Step an. Bei C, E und G auf demselben Step bleibt also G oder C übrig. Bei mehr als 32 Steps nach einer möglichen Wiederholungsfaltung kannst du ausdrücklich nur die ersten 32 übernehmen.
- Der native Knopf **SMF importieren…** oberhalb der eingebetteten Ansicht akzeptiert MIDI-Formate 0 und 1 bis 128 KiB. Bei erkannter Mehrstimmigkeit oder verbleibenden mehr als 32 Steps bricht der Import ab. Bereite die Datei in der DAW vor oder verwende **LOAD** für die angebotene Reduktion.

### JSON

`LOAD` akzeptiert `.apl.json`-Pattern und Projekt-JSON. Ein geladenes Projekt kann für die aktuelle Sitzung Verlauf liefern. Das native Projektformat Version 2 speichert A, B, gewählten Slot/Quelle, BPM und ausgewählte Generatoreinstellungen; Version-1-Dateien bleiben lesbar. Generierungshistory, Masken und manuelle Undo-/Redo-Stapel werden nicht wiederhergestellt. Browser-Downloadknöpfe für Pattern-JSON/Projekt sind im eingebetteten Editor nicht verfügbar.

## 13. Pattern Generator V5 im Detail

### Musikalische Grundidee

Eine brauchbare Variante ändert oft Details und bewahrt gleichzeitig die Noten, durch die eine Bassline wiedererkennbar ist. Generator V5 behandelt Rhythm, Pitch, Accent und Slide getrennt und gibt dir Kontrolle über dieses Verhältnis.

Er ahmt nicht die eigene Zufalls-Pattern-Generierung der TB-3 nach. Statt einfach eine neue Folge zu erzeugen, startet er von **deiner** Quelle, misst den Abstand zwischen Quelle und Kandidat, schützt wichtige Steps in einstellbarem Maße und lässt dich jedes Ergebnis annehmen oder verwerfen.

Die Distanzzahl ist eine Orientierung, kein Hörtest. Beurteile das Ergebnis immer musikalisch.

### Quelle und Kandidat

- **A — Quelle:** Grundlage der Generierung und eine von zwei nativen Wiedergabemöglichkeiten.
- **B — Kandidat:** vorgeschlagene Mutation oder unabhängig bearbeitbare Kopie. Geänderte Zellen werden markiert und Quell-Pitches als Schatten gezeigt. B kann spielen, ohne zu A zu werden.
- **D:** gewichtete Gesamtdistanz. Einzelne Balken zeigen Rhythm (`r`), Pitch (`p`), Accent (`a`) und Slide (`s`). Material-D berücksichtigt zusätzlich Rotationen und eine begrenzte Transpositionsausrichtung.
- **Salienz:** zeigt strukturell prägnante Noten. Es ist eine Information, kein direkter Stärkeregler pro Step.

### A und B direkt bearbeiten

Du musst den Generator nicht verwenden, um ein Pattern zu ändern:

1. Lade A und bearbeite es direkt oder wähle **B aus A anlegen**, um eine bearbeitbare Kopie zu erzeugen.
2. Wähle einen Step im **Step**-Selektor der Seite oder arbeite direkt in ihrer Pattern-Darstellung.
3. Klicke Gate-, Accent- oder Slide-Zellen. Gate wechselt Rest → Note → Tie (wenn zulässig) → Rest. Ein Klick in die Pitch-Fläche erzeugt eine Note auf dieser Tonhöhe.
4. Verwende **Pitch −/+**, **Oktave −/+**, **Rotate ← links / rechts →**, **Transpose −/+** und **Last Step** nach Bedarf.
5. Last Step akzeptiert 1–64. Verlängern ergänzt Rests mit letztem latentem Pitch; Verkürzen ist sichtbar und undo-bar. Ungültige Werte werden abgelehnt statt still begrenzt.
6. Verwende **Undo A/Redo A** für Generierungshistory und **Undo B/Redo B** für unabhängige manuelle B-Bearbeitung. Tastatur-Undo/Redo folgt der gewählten Seite.

A-Edits werden neue Generierungsquellen-/History-Knoten; das nächste MUTATE beginnt daher von deinem bearbeiteten A. B bleibt Kandidat mit eigenem manuellen Bearbeitungsstapel. Distanzen und Material-D werden nach jeder Seitenänderung neu berechnet.

Layer-Locks und Step-Bereiche begrenzen nur automatische Mutation und Nachbarn; bewusste manuelle Bearbeitung bleibt möglich. Aktuelle A/B-Werte und manuelle B-Edits überstehen Neustart und WebView-Neuaufbau. Generierungshistory, Masken und Undo-/Redo-Stapel bleiben nicht persistent.

### Änderungsumfang wählen

Der **Abstand**-Regler reicht von 5 % bis 120 % einer quellspezifischen Zufalls-Baseline. Die Baseline ist der Median der Distanz von 300 deterministischen Zufallspatterns mit gleicher Länge/Skala. 100 % bedeutet nicht wörtlich „zufällig“, sondern diese Referenzdistanz.

| Zone | Einsatz |
|---|---|
| **Nuance** (10–15 %) | Wenige subtile Änderungen; gut für Fills und Artikulation. |
| **Variante** (25–35 %) | Erkennbar verwandte Alternative für die nächsten ein bis zwei Takte. |
| **Geschwister** (45–60 %) | Eigenständigeres Pattern aus derselben musikalischen Familie. |
| **Neuinterpretation** (70–85 %, experimentell) | Pitch oder Rhythmus ersetzen und anderes Material gezielt behalten. |
| **Fremd** (95–120 %, experimentell) | Weitgehend neues Pattern, das weiterhin groben Dichte-/Accent-/Slide-/Pitch-Set-Bedingungen der Quelle folgt. |

Der Regler erlaubt auch Positionen zwischen den benannten Bereichen; die nächstgelegene Zone bestimmt die Methode.

### Seed und Reproduzierbarkeit

**Seed** steuert den deterministischen Zufallsstrom. Mit `−`/`+` oder `[`/`]` probierst du Alternativen mit gleichen Einstellungen.

Für Reproduktion müssen Quelle, Seed, Abstand, Rhythmus-Semantik, Swap-Modus, Masken und Engine-Version gleich bleiben. Ein Seed allein ist kein vollständiges Preset. Die Ergebnisse verwenden nicht den Zufallsstrom des alten Python-Prototyps.

### Rhythmus-Semantik

- **step-fest:** Pitch, Accent und Slide bleiben bei Rhythmusänderungen an ihrem Step. Verwende dies, wenn eine bestimmte Note an eine bestimmte Position gehört.
- **303-Liste:** Die geordnete Liste aus Pitch/Accent/Slide bleibt erhalten und wird über eine neue Timingliste gelegt. Verwende dies, wenn die melodische Reihenfolge wichtiger ist als die ursprünglichen Onsets.

### Sperren und Step-Bereiche

Für Nuance, Variante, Geschwister und Nuance Explorer:

- Klicke **[L]** neben Rhythm, Pitch, Accent oder Slide, um diese Schicht unverändert zu lassen.
- Ziehe über die Step-Nummern, um Änderungen auf einen Bereich zu begrenzen, etwa Steps 13–16 für ein Fill.
- **Maske zurücksetzen** löscht Sperren/Bereich.
- Ist dein Ziel unter diesen Bedingungen unmöglich, meldet die Anwendung erreichten/geschätzten Maximalabstand statt endlos zu suchen.

**Neuinterpretation und Fremd ignorieren diese Masken.** Nicht umsonst sind sie als experimentell markiert.

### Variante erzeugen, anhören und behalten

1. Beginne mit **Variante**, Standard-Seed und ohne Sperren.
2. Drücke **MUTATE** oder `M`.
3. Prüfe B, geänderte Zellen, Distanzkomponenten und optional das Operator-Protokoll.
4. Wähle mit **A/B** oder `Tab` B für native Wiedergabe. Der Wechsel erfolgt an der nächsten Loop-Grenze; B muss vorher nicht gesichert werden.
5. Bearbeite B bei Bedarf direkt. Seine manuellen Änderungen bleiben unabhängig von A erhalten.
6. Drücke **KEEP** oder `Enter` nur wenn B die neue Generierungsquelle A werden und in die Generierungshistory eingehen soll.
7. Arbeite von der neuen Quelle weiter, verwende Undo/Redo/Verlaufsknoten für A oder B oder wähle TB-3-intern, um Pattern Lab zu stoppen und diese Quelle bewusst neu zu starten.
8. Verwende **Verwerfen** oder `Esc`, um B zu verwerfen. War B ausgewählt, kehren native/globale/WebView-Auswahl konsistent zu A zurück.

### Nuance Explorer

Der **Nuance Explorer** listet alle gültigen distinkten Varianten mit genau einem typisierten Eingriff, sortiert nach Distanz. Filtere nach Schicht und schalte mit `←`/`→` weiter. Für eine bestimmte kleine Änderung ist das oft kontrollierter als wiederholte Zufallsmutation.

### Neuinterpretation: Schicht ersetzen

Wähle einen von drei Modi unter **Schichttausch**:

- **Rhythmus behalten / Pitch ersetzen:** Timing behalten und melodische Linie ersetzen. Nützlich, wenn der Groove bereits funktioniert.
- **Pitch behalten / Rhythmus ersetzen:** Geordnetes Pitch-Material behalten und neuen Rhythmus erzeugen. Nützlich zum Umformulieren eines Motivs.
- **Rhythmus + Accent behalten / Pitch ersetzen:** Groove und Betonung behalten, Noten ändern.

Der Generator erzeugt 48 Kandidaten und bewertet sie gegen den gewünschten Abstand. Sperren/Bereiche gelten nicht.

### Fremd: weitgehend Neues erzeugen

**Fremd** erzeugt Rhythm, Pitch, Accent und Slide anhand des groben Quellprofils neu. Es benötigt eine vorhandene Quelle; einen „Aus leerem Pattern erzeugen“-Knopf gibt es nicht.

Wähle eine Quelle, deren Dichte, Notenvorrat und Artikulation dem Ziel ähneln. Der Generator verwendet diese Bedingungen, versteht aber weder Genre noch die Harmonie deiner DAW oder dein Arrangement. Probiere mehrere Seeds und behalte nur musikalisch funktionierende Ergebnisse.

## 14. Praktische Beispiele

### Subtiles Fill auf dem letzten Takt

1. Lade eine funktionierende 16-Step-Bassline.
2. Sperre Pitch, wenn die Noten gleich bleiben sollen.
3. Wähle Steps 13–16.
4. Wähle **Nuance**, probiere einige Seeds und prüfe Accent-/Slide-/Rhythm-Änderungen.
5. Behalte den besten Kandidaten und spiele ihn als neue Quelle.

### Gleicher Groove, neue Noten

1. Wähle **Neuinterpretation**.
2. Wähle **Rhythmus + Accent behalten / Pitch ersetzen**.
3. Probiere mehrere Seeds. Prüfe, ob betonte Noten weiterhin zur Harmonie deines Tracks passen.
4. Erst nach dem Hören behalten und exportieren.

### Motiv umformulieren

1. Wähle **Neuinterpretation → Pitch behalten / Rhythmus ersetzen**.
2. Vergleiche die Phrasierung mit der Quelle.
3. Ist das Ergebnis zu weit entfernt, gehe zu **Variante** mit gesperrtem Pitch zurück.

### Reproduzierbares A-/B-Section-Paar

1. Entwickle und behalte A.
2. Exportiere A als `song_A.mid`.
3. Notiere Quellname, Seed, Abstand, Semantik und Engine-Version in deinen Projektnotizen.
4. Verwende **Variante** oder **Geschwister**, behalte B und exportiere `song_B.mid`.
5. Bewahre die native Pattern-Lab-Datei als zusätzliche Arbeitssicherung auf, nicht als einziges Archivformat.

## 15. SMF-Export und DAW-Zusammenspiel

1. Stelle sicher, dass das gewünschte Pattern die aktuelle **Quelle A** ist; sichere einen Kandidaten vorher mit KEEP.
2. Wähle oberhalb der eingebetteten Ansicht das native **SMF exportieren…**.
3. Wähle ein `.mid`-Ziel und bestätige Überschreiben nur, wenn es beabsichtigt ist.
4. Importiere die Datei in deine DAW oder eine andere MIDI-Anwendung.

Der eingebettete Export verwendet das **TB-03/TB-3-Profil**: ein Loop, 96 PPQ, Velocity 64/127, 50 % Gate, 10 % Slide-Überlappung, aktuelles BPM und CC#102 um Slide-Ziele. Die Datei verwendet im SMF-Profil MIDI-Kanal 1; beim Zurückspielen zur TB-3 muss die DAW-Spur auf den tatsächlichen **Kanal 2** des Instruments eingestellt oder der Kanal in der DAW neu zugewiesen werden.

Stoppe natives Pattern-Lab-Playback, bevor die DAW dieselben Noten spielt, sonst können Noten doppelt erklingen. Pattern Lab A/B folgt keiner eingehenden DAW-MIDI-Clock. Die separate Quelle TB-3-interner-Sequencer kann stattdessen `FA`/`F8`/`FC` im Pattern-Lab-BPM senden, wenn die TB-3 auf AUTO steht. Verwende genau einen Clock-Master und vermeide konkurrierende Noten-/Clock-Pfade.

## 16. Diagnose

Starte für normale musikalische Arbeit ohne Argumente. Falls Support Diagnosedaten anfordert:

```powershell
& ".\TB-3 Standalone Editor.exe" --diagnostics
```

Dadurch erscheinen für diesen Prozess Inspector, MIDI Monitor, Raw expert mode, Read timeout, Export diagnostics, Capability-Details, Test Host sowie Pattern-Lab-Freigabe/Neu laden.

`Export diagnostics` schreibt `capability-report.txt` und `session-log.txt` in den Datenordner; der Dialog zeigt den vollständigen Pfad mit `Pfad kopieren` und `Ordner öffnen`. Receive, Load und Save stehen als `Workflow:`-Zeilen im Session-Log. Der Diagnosemodus schreibt das Session-Log zusätzlich automatisch im Leerlauf und beim Schließen. Prüfe Logs vor dem Weitergeben auf Portnamen, Dateipfade und andere lokale Informationen, die du nicht veröffentlichen möchtest.

Verwende `Test Host: Cutoff` nicht als Musikfunktion. Es ist ein Entwicklungstest der Automation.

## 17. Sicherheits-Checkliste

Vor Bearbeitung oder Playback über Hardware:

- Sichere wichtige Patches/Patterns mit vertrauenswürdigen Methoden; der Editor bietet kein vollständiges Geräte-Backup.
- Stoppe den TB-3-Sequencer und beginne leise.
- Verwende eine Editorinstanz und für die erste Einrichtung keine andere MIDI-Anwendung.
- Warte auf bestätigte `TB-3`-Identity.
- Lasse Live-Edit außer bei bewussten Änderungen aus.
- Behandle Extended Layer als experimentell.
- Denke daran: Save sendet nichts, Load überträgt nur nach Rückfrage, Live-Edit schreibt Einzelwerte sofort.
- Load-Übertragung und Send ändern nur den aktiven Sound-Puffer; speichere am Gerät, um den Sound zu behalten.
- Stoppe Playback vor Receive/Read all.
- Stelle für TB-3-internen-Sequencer-Transport am Instrument `MIDI Clock Source = AUTO` ein und verwende den Editor als einzigen Clock-Master. Steuere dieselben Noten/Clock nicht gleichzeitig aus einer DAW.
- Bei hängenden Noten oder unerwartetem Verhalten: **Panic → USB trennen → Anwendung schließen**. Datenordner und Diagnose für die Analyse aufbewahren.

## 18. Aktuelle Einschränkungen

- U2-Funktionsabnahme auf `3de45ba` bestanden; die dokumentierte Titelleisten-Verzögerung bleibt ein nicht abnahmeblockierender UI-Punkt. Frühere Hardware-Pässe gelten nur für ihre protokollierten Commits.
- Das Verhalten auf einem Rechner ohne vorinstallierte WebView2-/VC++-Laufzeit ist ungetestet.
- Es gibt keine vollständige Geräte-Backup-/Restore-Funktion.
- Der Fünfblock-Patterntransfer ist nach SYSEX-P6 mit geführtem REALTIME-REC-/Kaltstart-Speichern freigegeben; Hardwarebeleg konkret auf Slot 34, andere Slots nicht einzeln getestet. Keine Pattern-/Tone-Auswahl, Program Change, Firmware oder Reset. TB-3-Transport startet das bereits am Instrument gewählte Pattern ohne Speicherwrite.
- Pattern Lab A/B folgt keiner eingehenden MIDI Clock. Ausgehende `FA`/`F8`/`FC` existieren nur für die Quelle TB-3-interner-Sequencer und verlangen AUTO.
- Aktuelle A- und B-Werte bleiben erhalten, Generierungshistory, Masken und manuelle Undo-/Redo-Stapel dagegen nicht.
- Direkte Zellbearbeitung und `B aus A anlegen` existieren; Ein-Klick-Leerpattern nicht. Neuinterpretation/Fremd sind experimentell und ignorieren Masken.
- Der eingebettete SMF-Export schreibt immer Quelle A, nicht das zur Wiedergabe gewählte B.
- Pattern-Distanz beweist keine musikalische Qualität; die breitere Hörtest-Validierung des Generators ist weiterhin begrenzt.
- Nur die dokumentierte Windows-/Direct-USB-Umgebung ist durch aktuelle Nachweise abgedeckt. Andere Geräte, Betriebssysteme und Topologien verlangen gesonderte Prüfung.

Lösungen für häufige Probleme stehen in [TROUBLESHOOTING.de.md](TROUBLESHOOTING.de.md). Sämtliche Parameter und Algorithmen stehen in [FEATURES.de.md](FEATURES.de.md).
