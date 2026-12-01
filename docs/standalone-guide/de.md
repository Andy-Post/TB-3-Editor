# TB-3 Standalone Editor · Bedienungsanleitung

## language

de

## ui

### title

TB-3 Standalone Editor · Bedienungsanleitung

### sub

Version {version} · Interaktiv und offline

### search

Anleitung durchsuchen

### navigation

Vorgänge

### stepsHeading

Schritt für Schritt

### visualHeading

Ansichten und Markierungen

### legendClick

Nummern in Bild und Anleitung gehören zusammen.

### empty

Keine passenden Vorgänge.

### noGraphic

Die Schritte oben beschreiben diesen Vorgang.

### cropNotice

Originalaufnahme aus einem früheren Build · unveränderter Bildausschnitt

### language

Sprache

### zoom

Bild vergrößern

### close

Schließen

### details

Details zur Ansicht

### skip

Zum Vorgang

### pending

Aufnahme im Release-Build fehlt.

### notesHeading

Weitere Hinweise

### quick

- Verbinden
- Patch speichern
- Bassline öffnen
- Variante erzeugen
- Step-Anleitung
- MIDI-Hilfe

## categories

### start

Erste Schritte

### sound

Sound bearbeiten

### library

Presetverwaltung

### pattern

Pattern Lab und Generator V5

### transfer

Wiedergabe und Pattern-Transfer

### help

Fehlerbehebung und Diagnose

## install

### title

Editor installieren und orientieren

### summary

Entpacke den Windows-x64-Release und lerne die Ansichten kennen, bevor du mit der TB-3 arbeitest.

### steps

1. Entpacke das vollständige ZIP an einen beschreibbaren Ort. EXE, Laufzeit-DLLs, PatternLab-Ordner, Lizenzen und Quellarchiv gehören zusammen.
2. Starte TB-3 Standalone Editor.exe. Pattern Lab benötigt Microsoft Edge WebView2 Runtime.
3. Öffne die Ansichten links. Bei weniger Platz zeigt das Mini-Layout P, S, E, L, D, PL und PN für Performance, Sound, Effects, Library, Device, Pattern Lab und Panic.
4. Kontrolliere im Kopfbereich, dass Live-Edit aus ist. Beim Start sind Gerät und Wiedergabe inaktiv.

### notes

- Zielplattform Windows 10/11 x64. Der dokumentierte Hardwaretest lief unter Windows 10 Pro 22H2. Die Installation auf einem Rechner ohne vorbereitete Laufzeitumgebung ist offen.

## connect

### title

TB-3 verbinden und Werte lesen

### summary

Verbinde eine Roland AIRA TB-3 direkt per USB. Das Bild zeigt die Port-Auswahl im Offline-Zustand.

### steps

1. Stoppe den Hardware-Sequencer, senke die Abhörlautstärke und schließe andere MIDI-Programme. Stelle an der TB-3 Kanal 2 ein.
2. Öffne Device und wähle bei Bedarf Refresh ports.
3. Wähle zusammengehörige TB-3-Eingangs- und Ausgangsports.
4. Klicke Connect und warte auf den Geräte-Chip TB-3 sowie das Ende der automatischen Initiallesung.
5. Stoppe vor Read all readable die Wiedergabe. Aktiviere Auto reconnect nur bei Bedarf. Nach einem Reconnect sendet der Editor alte Änderungen nicht erneut.

## offline

### title

Ohne Gerät vorbereiten

### summary

Die Library und Pattern Lab lassen sich für einen hardwarefreien Probelauf in einem isolierten Ordner verwenden.

### steps

1. Starte die EXE mit --offline-data-dir und einem absoluten, separaten Datenordner in Anführungszeichen. Laufwerkswurzeln und der produktive Standardordner werden abgelehnt.
2. Öffne Library für lokale Patches.
3. Öffne Pattern Lab, lade ein Beispiel und bearbeite A oder B. In diesem Modus blockiert der Editor MIDI-Ports und MIDI-Ausgabe.

## performance

### title

Performance-Regler gezielt einsetzen

### summary

Cutoff, Resonance, Accent, Effect und Envelope X/Y eignen sich zum gezielten Verändern des Klangs am Gerät.

### steps

1. Öffne Performance und lies die angezeigten Werte und Trust-Zeilen. Unbekannte Werte erscheinen als „–“.
2. Aktiviere Live-Edit erst nach bestätigter Geräte-Identität und abgeschlossener Initiallesung.
3. Ändere einen freigegebenen Regler oder eine Achse des Envelope-Pads. Tuning hat einen Schreibpfad, Scatter Type/Depth bleiben ohne bestätigten Schreibpfad gesperrt.
4. Schalte Live-Edit vor dem bloßen Ansehen wieder aus. Gesamtpatch-Send ist gesperrt.

### notes

- READ/VERIFIED bestätigen gelesene Werte. WRITTEN steht für gesendet, ASSUMED für lokal oder wiederhergestellt. Eine ausstehende Änderung oder einen Konflikt vor weiterem Schreiben prüfen.

## sound

### title

Oszillatoren und Klanghüllkurve einstellen

### summary

Der Sound-Tab bündelt die offiziellen Oszillator- und Klangparameter.

### steps

1. Öffne Sound mit bestätigter Verbindung.
2. Aktiviere mit Live-Edit gezielt die gewünschten Switches für Saw, Square, White Noise und Pink Noise und stelle ihre separaten Level ein.
3. Passe Decay und Volume an. Prüfe jeweils den angezeigten Wertzustand und schalte Live-Edit anschließend aus.

## effects

### title

Distortion, Delay und weitere Effekte einstellen

### summary

Die ausgewählten Typen bestimmen, welche Parameter in Distortion, EFX 1 und EFX 2 sichtbar sind.

### steps

1. Öffne Effects nach bestätigter Verbindung und aktiviere Live-Edit, wenn du Werte ändern möchtest.
2. Wähle den Distortion-Typ für Bypass oder Overdrive/Distortion. Passe die sichtbaren Parameter im gewählten Modus an.
3. Wähle EFX 1 und EFX 2 unabhängig, zum Beispiel Delay und Reverb. Passe die benannten Parameter an. Bypass blendet die Slots aus. Bei unbekanntem Typ steht nur die sichere Typauswahl zur Verfügung.

## extended

### title

Extended Layer lesen und LFO Retrigger ändern

### summary

Die optionalen VCF- und LFO-Werte beruhen auf Reverse Engineering. Sichere die TB-3 und kläre die Wiederherstellung vor einem Schreibversuch.

### steps

1. Scrolle in Sound zum Extended-Sicherheitsbereich.
2. Schalte Enable Extended Layer ein. Das allein sendet nichts.
3. Stoppe Playback und wähle Extended lesen bei bestätigter Verbindung. Die violetten EXT-Panels zeigen gespeicherte Patch-Werte.
4. Ändere nur LFO Retrigger bei freigegebenem Live-Edit. VCF Cutoff/Resonance und die übrigen Extended-Werte sind schreibgeschützt.

## patch-save

### title

Arbeitsstand als Patch speichern

### summary

Save As legt eine neue .tb3patch-Datei an. Save kann nach Bestätigung die Arbeitsreferenz ersetzen.

### steps

1. Wähle Save As, gib einen Namen ein und speichere eine neue Kopie.
2. Verwende Save für die momentan geladene Arbeitsreferenz. Die Listenauswahl oder ein Filter ändert dieses Ziel nicht.
3. Prüfe im Dialog die Zielversion und bestätige Replace nur für den passenden Patch. Die Vorgängerversion bleibt in Trash. Bei fehlender oder extern geänderter Referenz wechselt der Editor zu Save As.

### notes

- Beide Speichervorgänge sind lokal. Complete bedeutet, dass die erforderlichen Werte bekannt sind. Partial kann beispielsweise bei reinen CC-Werten auftreten.

## patch-receive

### title

Patch von der TB-3 übernehmen

### summary

Receive liest die offiziellen Datenblöcke vollständig und legt erst danach eine neue lokale Datei an.

### steps

1. Verbinde die TB-3, warte auf die bestätigte Identität und stoppe die Wiedergabe.
2. Klicke Receive und warte auf die Abschlussmeldung.
3. Suche den neuen Eintrag in Library. Unvollständige Reads, ungültige Daten oder ein Timeout legen keine Datei an. Ein erfolgreicher Patch kann Partial sein.

## patch-find

### title

Patches finden, vergleichen und lokal laden

### summary

Bereite einen Sound im Arbeitsstand vor und prüfe Unterschiede, bevor du am Instrument etwas änderst.

### steps

1. Suche in Library nach Name, Kategorie, Tags oder Notes.
2. Schränke die Treffer bei Bedarf mit Favorites only ein.
3. Wähle einen Patch und lies im Vergleich nur die Abweichungen zwischen Patch, Working und Trust.
4. Wähle Load locally, um die bekannten Werte nach Validierung lokal zu übernehmen. Es wird kein MIDI gesendet. Fehlende Werte bleiben unverändert und ohne Patch-Referenz.

## patch-metadata

### title

Patches benennen, markieren und duplizieren

### summary

Nutze Metadaten zum Wiederfinden und Duplicate für eine unabhängige Kopie.

### steps

1. Wähle einen Patch und öffne Metadata. Ändere Name, kommaseparierte Tags, Favorite, Kategorie oder Notes und speichere.
2. Mit Rename kannst du nur den Namen ändern.
3. Wähle Duplicate für eine eigene Datei mit neuer ID und den originalen Klangdaten.

## patch-restore

### title

Patch in den Papierkorb legen und zurückholen

### summary

Trash ist ein lokaler Papierkorb ohne automatische Löschung. Auch ältere Save-Versionen sind dort auffindbar.

### steps

1. Wähle den Patch, klicke Trash und bestätige Move to Trash.
2. Wähle im Papierkorb den gewünschten Eintrag und klicke Restore.
3. Bei gleicher Zieldatei stellt Keep both unter neuem Dateinamen wieder her. Abort belässt beide Dateien unverändert.

## data-recovery

### title

Patch-Dateien sichern und Sitzung wiederherstellen

### summary

Der Editor speichert den Arbeitsstand alle fünf Sekunden und beim regulären Schließen.

### steps

1. Sichere .tb3patch-Dateien im Ordner %APPDATA%/TB3Editor/Library über den Explorer. TB3EDITOR_DATA_DIR kann den Datenstamm verlegen.
2. Kopiere Patches bei Bedarf in Library und ändere Suche/Filter oder starte neu, damit sie erscheinen.
3. Prüfe nach einem Neustart wiederhergestellte Werte und Absichten. Sie sind unbestätigt und werden nicht erneut gesendet.
4. Sichere defekte .bad-Dateien zur Diagnose und prüfe Ordnerrechte, Speicherplatz und parallel laufende Instanzen. PatternLab enthält current.tb3pattern und previous.tb3pattern.

## first-pattern

### title

Eine erste Bassline öffnen

### summary

Lade eine vorhandene Bassline als Quelle A. Schon offline kannst du ihre Steps anschauen und verändern.

### steps

1. Öffne Pattern Lab und warte, bis die eingebettete Ansicht bereit ist.
2. Wähle Beispiele … für ein mitgeliefertes Pattern oder LOAD für eine eigene Datei.
3. Setze BPM zwischen 40 und 300.
4. Prüfe Pitch, Gate, Accent und Slide in A. Für das Anhören an der TB-3 nutze den globalen Transport.

## midi-import

### title

Eine MIDI-Bassline importieren und prüfen

### summary

Ein monophoner Clip mit 16 oder 32 Sechzehntel-Steps ist ein guter Ausgangspunkt.

### steps

1. Wähle Accent ≥, anfangs 100, dann SMF importieren… und eine .mid/.midi-Datei (Format 0 oder 1, bis 128 KiB). LOAD unterstützt ebenfalls MIDI.
2. Bei Polyphonie wähle bewusst höchste oder tiefste Note pro Step. Bei mehr als 32 Steps kannst du ausdrücklich die ersten 32 übernehmen.
3. Lies Importannahmen zu Quantisierung, Längen/Ties, Accent, Slide, Grundton und erkannten Wiederholungen.

### notes

- Microtiming, Swing, exakte Velocity und individuelle Gate-Dauer bleiben nicht erhalten. Gleich hohe Slides können beim Rückimport als Ties erscheinen.

## json-import

### title

Pattern- oder Projekt-JSON laden

### summary

Ein JSON-Projekt kann Verlauf für die laufende Sitzung mitbringen. Der native Arbeitsspeicher sichert einen anderen Umfang.

### steps

1. Wähle LOAD und eine .apl.json oder .apl-project.json.
2. Prüfe Quelle A und bei einem Projekt gegebenenfalls den importierten Verlauf.
3. Sichere bei Bedarf den nativen Arbeitsstand current.tb3pattern. Version 2 speichert A/B, ausgewählten Slot und Quelle, Tempo und Generatorparameter. Version 1 bleibt lesbar.

### notes

- Generierungsverlauf, Masken und manuelle Undo/Redo-Stapel aus dem nativen Arbeitsstand kommen beim Neustart nicht zurück.

## direct-edit

### title

A und B von Hand bearbeiten

### summary

Forme eine Bassline Step für Step oder lege mit B aus A anlegen eine unabhängige Kandidatenkopie an.

### steps

1. Lade A. Bearbeite A direkt oder wähle B aus A anlegen.
2. Wähle einen Step oder klicke ins Raster. Die Pitch-Fläche setzt eine Note. Gate wechselt Rest → Note → zulässiger Tie → Rest. Accent und Slide sind eigene Zellen.
3. Nutze Pitch, Oktave, Rotate, Transpose und Last Step. Die Länge liegt bei 1–64. Verlängern ergänzt Pausen, Kürzen lässt sich rückgängig machen.
4. Nutze Undo/Redo der gewählten Seite. A-Änderungen werden neue Verlaufsknoten. B hat einen separaten manuellen Undo-Stapel.

### notes

- Eine Bindung am ersten Step oder nach einer Pause normalisiert zu einer Pause. Manuelle Edits bleiben auch mit aktiven Masken möglich.

## mutate

### title

Mit Generator V5 eine Variante erzeugen

### summary

MUTATE entwickelt aus A einen Kandidaten B. Die Distanz dient zur Orientierung beim Hören.

### steps

1. Wähle Abstand 5–120 %. Beginne bei Variante (25–35 %, Standard 30 %). Nuance (10–15 %) passt für kleine Änderungen, Geschwister (45–60 %) für eigenständigere Antworten. Zwischen den Zonen greift die nächste Methode.
2. Setze Seed (Standard 7) und wähle Rhythmus-Semantik. step-fest behält Pitch/Accent/Slide am Step. 303-Liste legt die geordnete Notenliste über die neue Zeitliste.
3. Klicke MUTATE oder drücke M.
4. Prüfe B, markierte Unterschiede und D (Rhythm/Pitch/Accent/Slide). Material-D berücksichtigt zusätzlich Rotation und begrenzte Transposition.

### notes

- 100 % bezieht sich auf den Median von 300 deterministischen Vergleichspatterns gleicher Länge und Skala. Für Wiederholbarkeit halte Quelle, Seed, Abstand, Semantik, Schichttausch, Masken und Engine-Version fest.

## locks

### title

Einen Fill auf die letzten vier Steps begrenzen

### summary

Mit Layer-Locks und Step-Maske bewahrst du den Rest deiner Bassline.

### steps

1. Lade 16 Steps und sperre Pitch mit [L], wenn die Noten gleich bleiben sollen. Weitere [L] schützen Rhythm, Accent oder Slide.
2. Ziehe über die Step-Nummern 13–16.
3. Wähle Nuance und probiere Seeds mit MUTATE. Höre die beste Version an und speichere sie mit KEEP.
4. Wähle Maske zurücksetzen, um Sperren und Bereich aufzuheben.

### notes

- Nuance, Variante, Geschwister und Nuance Explorer respektieren die Maske. Neuinterpretation und Fremd ignorieren sie. Bei unerreichbarem Ziel zeigt der Editor den erreichten oder geschätzten Maximalabstand.

## neighbors

### title

Im Nuance Explorer eine kleine Änderung finden

### summary

Durchsuche gültige, unterschiedliche Nachbarn, die jeweils genau einen Eingriff von A entfernt sind.

### steps

1. Öffne den Nuance Explorer in Pattern Lab.
2. Wähle alle Schichten oder Rhythm, Pitch, Accent beziehungsweise Slide.
3. Blättere mit ←/→ durch die nach Distanz geordneten Nachbarn. Vergleiche die Änderung in B, bevor du sie übernimmst.

## reinterpret

### title

Groove neu vertonen oder ein Motiv umformulieren

### summary

Neuinterpretation (70–85 %) und Fremd (95–120 %) sind experimentelle Generatorzonen und ignorieren Layer-Locks und Step-Masken.

### steps

1. Wähle unter Schichttausch Rhythmus behalten / Pitch ersetzen, Pitch behalten / Rhythmus ersetzen oder Rhythmus + Accent behalten / Pitch ersetzen.
2. Probiere mit MUTATE mehrere Seeds und vergleiche Groove, Betonungen oder Phrasierung mit A. Bei zu großer Abweichung kann Variante mit Pitch-Lock besser passen.
3. Wähle Fremd, um alle Schichten anhand der groben Dichte, des Notenvorrats und der Artikulation von A neu zu erzeugen. Schichttausch hat dabei keinen Einfluss.

## keep-history

### title

Kandidaten anhören, behalten und im Verlauf zurückgehen

### summary

B kann vor KEEP bearbeitet und auf der TB-3 abgespielt werden.

### steps

1. Wähle A/B oder Tab im Pattern Lab für B. Bei laufendem A ändert sich die Wiedergabe an der Loop-Grenze.
2. Wähle KEEP oder Enter, um B zur neuen Quelle A und zum Verlaufsknoten zu machen.
3. Wähle stattdessen Verwerfen oder Esc, um B zu entfernen. Wenn B gewählt war, springt die Quelle bei KEEP oder Verwerfen zu A.
4. Nutze Undo/Redo oder einen Verlaufsknoten für A. B nutzt seinen eigenen manuellen Stapel. Exportiere gute A-Stände und notiere Generatorparameter für reproduzierbare Songteile.

## play-pattern

### title

A oder B auf der TB-3 anhören

### summary

Nutze den globalen Transport auf jedem Tab. Pattern Lab spielt MIDI-Noten, Accent über Velocity und Slide als kurze Legato-Überlappung.

### steps

1. Verbinde die TB-3, bestätige die Identität und setze das Tempo in Pattern Lab.
2. Wähle im globalen Quellenfeld Pattern Lab · Quelle A oder Pattern Lab · Kandidat B. B muss vorhanden sein.
3. Drücke global Start, oder Leertaste mit Fokus in Pattern Lab. A/B-Wechsel greifen zur nächsten Loop-Grenze.
4. Drücke global Stop zum Beenden. Bei Hängern nutze Panic. Stoppe vor Receive und Read all readable.

### notes

- Im Normalmodus gibt Start die laufende Session frei. Mit --diagnostics ist zusätzlich die Hardwarefreigabe erforderlich. Tabwechsel unterbricht Playback nicht.

## clock

### title

Internen TB-3-Sequencer mit MIDI Clock starten

### summary

Der Editor sendet Transport und Clock. Die Pattern-Auswahl erfolgt direkt an der TB-3.

### steps

1. Setze MIDI Clock Source am Gerät auf AUTO und wähle dort den gewünschten Pattern-Slot.
2. Wähle global TB-3 · interner Sequencer. Beim Wechsel zwischen Pattern Lab und TB-3 stoppt die alte Quelle.
3. Drücke bewusst erneut Start. Clock läuft mit dem Pattern-Lab-Tempo, 24 PPQN. Der Status meldet den gesendeten Start als unbestätigt.
4. Drücke Stop, um Transport und Clock zu beenden. Panic sendet zusätzlich All Sound Off.

### notes

- Der Editor folgt keiner eingehenden DAW-Clock. Nach Start oder Reconnect gibt es kein automatisches Playback.

## smf-export

### title

A als MIDI-Datei für die DAW exportieren

### summary

Der native SMF-Export rendert Quelle A in die TB-03/TB-3-Dateivorgabe für eine MIDI-Spur.

### steps

1. Prüfe A und BPM. Nutze KEEP zuerst, wenn du B exportieren willst.
2. Wähle SMF exportieren… über der eingebetteten Ansicht.
3. Speichere eine .mid-Datei und bestätige ein Überschreiben nur bei Bedarf.
4. Importiere die Datei in die DAW und route sie für die TB-3 auf MIDI-Kanal 2.

### notes

- Die Datei enthält einen Loop, Format 0, 96 PPQ, Kanal 1, Velocity 64/127, 50 % Gate, 10 % Slide-Überlappung und CC#102 bei Slide-Zielen. A/B-Livewiedergabe nutzt Kanal 2 ohne diesen Slide-CC.

## step-guide

### title

Step-Anleitung für die manuelle Eingabe erstellen

### summary

Step-Anleitung… speichert in 0.3.0 eine einzelne Markdown-Datei direkt aus A oder B. Ein Backup ist dafür entbehrlich.

### steps

1. Wähle natives A oder B und das Ziel per Bank/Platz. Diese Auswahl ist unabhängig von der Wiedergabe. B muss vorhanden sein.
2. Klicke Step-Anleitung… und speichere STEP-GUIDE.md oder einen eigenen .md-Dateinamen.
3. Öffne die Datei und prüfe Quelle, Ziel und Schrittfolge. Ausstehende Bearbeitung zuerst synchronisieren.
4. Gib die Steps an der TB-3 im üblichen STEP REC ein und prüfe das Ergebnis dort.

### notes

- Unterstützt werden 1–32 Steps, normales/triolisches Raster und relevante MIDI-Tonhöhen 12–96 (C0–C6). Ungültige Ties, Tonhöhen, Raster oder Längen führen zu einer Ablehnung ohne Ausgabe. Der Vorgang sendet kein MIDI.

## prm-export

### title

PRM-Vergleichsdatei mit vollständigem Backup erzeugen

### summary

PRM exportieren… bereitet den erwarteten Zustand eines Zielslots in zwei lokalen Dateien vor.

### steps

1. Erstelle ein vollständiges USB-Backup mit 64 PRM-Dateien. Wähle natives A/B und überprüfe Bank/Platz. Der Standard ist Slot 34, Bank 5 / Platz 2.
2. Klicke PRM exportieren… und wähle erst den Backup-Ordner, dann einen neuen leeren Ausgabeordner.
3. Prüfe manifest.json und die eine Ziel-Datei TB3_PTN<n>.PRM. Die SHA-256-Prüfung deckt das vollständige Backup ab. Die Zielvorlage bewahrt GATE_WIDTH, BANK, PATCH, inaktive Steps und latente Rest-Tonhöhen.
4. Nutze nach manueller Eingabe ein neues vollständiges Backup zum Soll-Ist-Vergleich. Der einzelne Export ist keine Restore-Datei.

### notes

- Es gelten die Step-Grenzen der manuellen Anleitung. F2 steht quellseitig für Slide/Tie, F3 für Rest und F4 für Accent. Das Original-Backup bleibt unverändert. Kein Restore und keine MIDI-Ausgabe.

## prm-import

### title

Ein PRM als Pattern A oder B importieren

### summary

Der Rückimport prüft eine Datei und zeigt die Schrittfolge, bevor sie in das gewählte Ziel übernommen wird.

### steps

1. Wähle natives Ziel A oder B und öffne mit PRM importieren… eine PRM-Datei.
2. Prüfe die Vorschau und bestätige das angezeigte A/B-Ziel nur bei passender Schrittfolge.
3. Kontrolliere im Raster das übernommene Pattern. Gegenpattern und Wiedergabequelle bleiben erhalten. Abbruch oder eine ungültige Datei ändern nichts.

## sysex-transfer

### title

Pattern direkt übertragen und am Gerät speichern

### summary

Der bestätigte SysEx-Weg arbeitet am aktuell gewählten TB-3-Patternpuffer. Die Slot-Auswahl im Editor überprüft oder ändert die Geräteauswahl nicht.

### steps

1. Sichere wichtige Patterns. Wähle A/B und Ziel im Editor und exakt denselben Slot am Gerät. Stelle Pattern Lock auf OFF und stoppe den Sequencer.
2. Wähle Aktuellen Slot lesen… und prüfe Ziel und fünf gelesene Blöcke. Wechsle den Slot danach nicht.
3. Bestätige DT1-Schreiben bestätigen… samt Warnung. Warte auf vollständigen Live-Read-back der fünf DT1-Blöcke (196 Byte). Bei Abweichung oder Fehler nicht erneut senden.
4. Speichere bei STOP mit genau einem Druck auf REALTIME REC. Das Display zeigt rEC. Keine Noten spielen, kein PLAY/STOP und kein zweiter Druck.
5. Trenne direkt aus rEC USB/MIDI und führe einen regulären Kaltstart aus. Wähle einen anderen Slot, dann das Ziel, und prüfe die Speicherung mit erneutem RQ1 und vollständigem Backup.

### notes

- Persistenz und 63 unveränderte Nebenslots sind für Testslot 34 belegt. Andere Slots wurden nicht einzeln abgenommen. Es gibt keinen automatischen Wiederholungs- oder Restore-Vorgang.

## midi-help

### title

Ports, Leseprobleme und Trust-Konflikte beheben

### summary

Gehe erst die physische Verbindung durch und prüfe dann die Zustandsanzeige für den konkreten Wert.

### steps

1. Prüfe Strom, Direkt-USB, Treiber und konkurrierende MIDI-Programme. Wähle Refresh ports und das zugehörige Portpaar.
2. Bleibt identity pending stehen, prüfe die Ports erneut. Bei Not a TB-3 trenne und wähle das richtige Paar. Bei Reconnect-Schleifen teste ohne Auto reconnect.
3. Stoppe Playback. Warte auf Initiallesung und laufende Vorgänge. Lies Read all readable erneut, wenn die Verbindung stabil ist. Manche reine CC-Werte bleiben „–“.
4. Vergleiche bei WRITTEN, Pending oder Konflikt den gelesenen Wert mit der lokalen Absicht im Inspector. Sende einen Einzelwert nur bewusst mit Live-Edit und bestätigter Identität erneut.

## runtime-help

### title

Startfehler oder leeres Pattern Lab beheben

### summary

Prüfe zuerst das vollständige Paket und die Laufzeit des eingebetteten Editors.

### steps

1. Bei fehlender DLL entpacke das gesamte Release erneut und prüfe die mitgelieferten Laufzeitdateien neben der EXE.
2. Bei fehlendem WebView2 installiere die Microsoft Edge WebView2 Runtime. Bei fehlendem Bundle prüfe PatternLab/index.html und dessen assets im Release-Ordner.
3. Bei leerer Ansicht warte auf den Start, prüfe Diagnose und Bundle und nutze in --diagnostics gegebenenfalls den Reload-Knopf. Sichere Daten vor manuellen Reparaturen.

## play-help

### title

Stille, hängende Noten oder Start-Sperre prüfen

### summary

Überprüfe getrennt, ob der Editor MIDI sendet und ob du Audio von der TB-3 hörst.

### steps

1. Bei gesperrtem Start bestätige TB-3 und Daten für die gewählte Quelle. In --diagnostics prüfe zusätzlich die Hardwarefreigabe.
2. Bei Stille prüfe Kanal 2, Audio-Ausgang, Lautstärke und bei internem Sequencer MIDI Clock Source = AUTO. Bei B prüfe seine Existenz und warte die Loop-Grenze ab.
3. Bei Hängern nutze zuerst Stop, dann Panic. Starte bewusst neu, wenn das Gerät stabil und der richtige Modus gewählt ist.
4. Bei DAW-MIDI prüfe Routing und Kanal 2. Anhaltenden Ausfall mit einem lokalen Diagnoselog dokumentieren.

## pattern-help

### title

Import- und Generierungsfehler eingrenzen

### summary

Vereinfache den Clip oder die Generatorbedingungen und prüfe, ob A als gültige Quelle vorliegt.

### steps

1. Bei Importfehlern prüfe Dateiformat und MIDI-Noten. Exportiere einen monophonen 16- oder 32-Step-Clip oder bestätige Importoptionen für Polyphonie und Überlänge.
2. Bei MUTATE ohne Änderung prüfe A, Abstand, Seed und Sperren. Hebe eine Sperre auf oder erweitere den Step-Bereich, wenn die Zielentfernung unerreichbar ist.
3. Für denselben Seed müssen auch Quelle, Abstand, Rhythmus-Semantik, Schichttausch, Masken und Engine-Version übereinstimmen. Nutze ein bestehendes Pattern oder Beispiel als Ausgangspunkt.

## diagnostics

### title

Diagnose zu einem reproduzierbaren Fehler sammeln

### summary

Inspector, MIDI Monitor und Capability-Report ergänzen die sichtbaren Statusmeldungen.

### steps

1. Starte die EXE mit --diagnostics und stelle den Fehler mit möglichst wenigen Schritten nach. Hardware-Playback erfordert eine ausdrückliche Freigabe.
2. Prüfe im Inspector Trust, Herkunft, Pending, Referenz und Konflikte. Lies MIDI Monitor bei Bedarf mit Raw expert mode für Protokolldetails.
3. Export diagnostics schreibt capability-report.txt und session-log.txt in den Anwendungsdatenordner. Bei wiederholtem Timeout kann der für Diagnose einstellbare Read timeout relevant sein.
4. Notiere Version, Windows-Version, Verkabelung, Schritte und Status. Prüfe das Log auf private Daten, bevor du es weitergibst.

## transfer-help

### title

Abgelehnte Step-Anleitung, PRM oder SysEx prüfen

### summary

Die native Statuszeile meldet, welcher Vorgang abgebrochen wurde. Lass den Arbeitsstand und das Backup unverändert, bis die Ursache klar ist.

### steps

1. Prüfe A/B und warte, bis ausstehende Pattern-Lab-Änderungen synchronisiert sind. B muss vorhanden sein.
2. Prüfe für Step-Anleitung und PRM-Export Länge (1–32), Raster und gültige Ties/Tonhöhen. Ein fehlerhafter PRM-Import lässt beide Patterns unverändert.
3. Verwende beim PRM-Export die vollen 64 PRM-Dateien und einen anderen, neuen leeren Ausgabeordner. Wenn du nur die Step-Liste brauchst, verwende Step-Anleitung….
4. Bei SysEx-Fehler, Read-back-Abweichung oder unsicherer Geräte-Slotauswahl keine Schreibbestätigung und keinen erneuten Transfer auslösen. Dokumentiere den Zustand und nutze die Prüfschritte im direkten Transfer.

### search

Validierung, Backup fehlt, Export gesperrt, Transferfehler, Zielslot
