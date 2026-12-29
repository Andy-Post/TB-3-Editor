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

Richte den Editor einmal vollständig ein, damit du anschließend zwischen Klangbearbeitung, Presets und Bassline-Generator wechseln kannst. Du kannst dich zunächst ohne angeschlossene TB-3 mit der Oberfläche vertraut machen.

### steps

1. Entpacke das vollständige ZIP an einen beschreibbaren Ort. EXE, Laufzeit-DLLs, PatternLab-Ordner, Lizenzen und Quellarchiv gehören zusammen.
2. Starte TB-3 Standalone Editor.exe. Pattern Lab benötigt Microsoft Edge WebView2 Runtime.
3. Öffne links die Ansichten: Performance für Live-Regler, Sound für den Grundklang, Effects für Effekte, Library für Sounds, Device für die Verbindung, Pattern Lab für Basslines und Panic als Notstopp. Bei wenig Platz zeigt das Mini-Layout dafür P, S, E, L, D, PL und PN.
4. Kontrolliere im Kopfbereich, dass Live-Edit aus ist. Beim Start sind Gerät und Wiedergabe inaktiv.

### notes

- Zielplattform Windows 10/11 x64. Der dokumentierte Hardwaretest lief unter Windows 10 Pro 22H2. Die Installation auf einem Rechner ohne vorbereitete Laufzeitumgebung ist offen.

## connect

### title

TB-3 verbinden und Werte lesen

### summary

Damit du die Einstellungen deiner TB-3 am Rechner sehen und verändern kannst, muss der Editor das richtige Instrument erkennen und seine Werte einlesen. Verbinde die Roland AIRA TB-3 direkt per USB; das Bild zeigt die Anschlussauswahl ohne aktive Verbindung.

### steps

1. Stoppe den Hardware-Sequencer, senke die Abhörlautstärke und schließe andere MIDI-Programme. Stelle an der TB-3 Kanal 2 ein.
2. Öffne Device und wähle bei Bedarf Refresh ports.
3. Wähle zusammengehörige TB-3-Eingangs- und Ausgangsports.
4. Klicke Connect. Warte, bis die Anzeige TB-3 bestätigt, dass das richtige Instrument erkannt wurde und das erste Auslesen seiner Einstellungen abgeschlossen ist. Erst dann kannst du gezielt Einstellungen verändern.
5. Stoppe vor Read all readable die Wiedergabe. Aktiviere Auto reconnect nur bei Bedarf. Nach einem Reconnect sendet der Editor alte Änderungen nicht erneut.

## offline

### title

Ohne Gerät vorbereiten

### summary

Ohne angeschlossene TB-3 erzeugt der Standalone-Editor keinen Ton. Du kannst Presets und Patterns trotzdem offline verwalten, bearbeiten und erstellen. Zum Anhören im Editor brauchst du die TB-3. Alternativ kannst du ein Pattern als MIDI-Datei exportieren und in deiner DAW mit einem Software-Instrument abspielen.

### steps

1. Starte die EXE mit dem Zusatz --offline-data-dir und einem vollständigen Pfad zu einem separaten Datenordner in Anführungszeichen. Beispiel in einer Windows-Eingabeaufforderung im Programmordner: "TB-3 Standalone Editor.exe" --offline-data-dir "C:/TB3-Test". Laufwerkswurzeln und der normale Datenordner werden abgelehnt.
2. Öffne Library, um lokale Presets zu verwalten. Bearbeite einen Patch lokal und lege mit Save As eine neue Version an.
3. Öffne Pattern Lab, lade ein Beispiel und bearbeite A oder B oder erzeuge Varianten. Der separate Datenordner hält die Versuche von deiner normalen Library fern. In diesem Modus blockiert der Editor MIDI-Ports und MIDI-Ausgabe.

## performance

### title

Performance-Regler gezielt einsetzen

### summary

Forme den Klang während einer Bassline: Cutoff macht den Filter dunkler oder heller, Resonance betont den Bereich um die Filterfrequenz, Accent beeinflusst die Betonung, Effect den Effektanteil und Envelope X/Y die Klangformung. Mit Live-Edit hörst du freigegebene Änderungen am Instrument.

### steps

1. Öffne Performance und lies die angezeigten Werte und Trust-Zeilen. Unbekannte Werte erscheinen als „–“.
2. Aktiviere Live-Edit erst nach bestätigter Geräte-Identität und abgeschlossener Initiallesung.
3. Ändere einen freigegebenen Regler oder eine Achse des Envelope-Pads und höre, wie sich der Klang verändert. Probiere etwa langsam Cutoff und dann Resonance. Tuning dient der Stimmung und ist schreibbar; Scatter Type/Depth bleiben ohne bestätigten Schreibweg gesperrt.
4. Schalte Live-Edit vor dem bloßen Ansehen wieder aus. Ganze Patches überträgst du mit Load oder Send.

### notes

- Trust zeigt, wie sicher der Editor einen Wert kennt: READ/VERIFIED bestätigen gelesene Werte, WRITTEN bedeutet nur gesendet, ASSUMED lokal angenommen oder wiederhergestellt. Prüfe ausstehende Änderungen oder Konflikte vor weiterem Schreiben.

## sound

### title

Oszillatoren und Klanghüllkurve einstellen

### summary

Baue deinen Bass-Sound aus seinen Klangquellen auf: Sägezahn (Saw) für einen obertonreichen Klang, Rechteck (Square) für eine andere Klangfarbe und weißes oder rosa Rauschen für zusätzliche Textur. Decay beeinflusst das Abklingen, Volume die Lautstärke.

### steps

1. Öffne Sound mit bestätigter Verbindung.
2. Aktiviere bei Live-Edit die gewünschten Klangquellen Saw, Square, White Noise und Pink Noise mit ihren Schaltern. Stelle ihre Level (Lautstärkeanteile) getrennt ein: Probiere zuerst Saw allein, dann etwas Rauschen dazu.
3. Passe Decay und Volume an. Prüfe jeweils den angezeigten Wertzustand und schalte Live-Edit anschließend aus.

## effects

### title

Distortion, Delay und weitere Effekte einstellen

### summary

Gib der Bassline Charakter oder Raum: Distortion erzeugt einen raueren Klang, Delay hörbare Wiederholungen und Reverb einen Raumeindruck. Wähle erst den Effekttyp; der Editor zeigt dann die dazu passenden Regler.

### steps

1. Öffne Effects nach bestätigter Verbindung und aktiviere Live-Edit, wenn du Werte ändern möchtest.
2. Wähle den Distortion-Typ: Bypass schaltet den Effekt aus, Overdrive/Distortion macht den Bass rauer. Passe die sichtbaren Regler an und vergleiche den Klang mit und ohne Effekt.
3. Wähle EFX 1 und EFX 2 unabhängig, zum Beispiel Delay und Reverb. Passe die benannten Parameter an. Bypass blendet die Slots aus. Bei unbekanntem Typ steht nur die sichere Typauswahl zur Verfügung.

## extended

### title

Extended Layer lesen und LFO Retrigger ändern

### summary

Extended Layer zeigt zusätzliche Einstellungen für Filter (VCF) und automatische Klangbewegung (LFO). Sie wurden durch Untersuchung des Geräts erschlossen und sind keine vollständig bestätigten Schreibfunktionen. Sichere die TB-3 und kläre die Wiederherstellung vor jedem Schreibversuch.

### steps

1. Scrolle in Sound zum Extended-Sicherheitsbereich.
2. Schalte Enable Extended Layer ein. Das allein sendet nichts.
3. Stoppe Playback und wähle Extended lesen bei bestätigter Verbindung. Die violetten EXT-Panels zeigen gespeicherte Patch-Werte.
4. Ändere bei freigegebenem Live-Edit ausschließlich LFO Retrigger. Diese Einstellung betrifft den Neustart der automatischen Klangbewegung bei einer Note. VCF Cutoff/Resonance und alle übrigen Extended-Werte sind nur zum Ansehen, nicht zum Verändern freigegeben.

## patch-save

### title

Arbeitsstand als Patch speichern

### summary

Speichere einen gelungenen Sound als Patch, also als Klangvorgabe auf dem Rechner. Save As erzeugt eine neue .tb3patch-Datei für eine Variante; Save aktualisiert nach Bestätigung den geladenen Patch.

### steps

1. Wähle Save As, gib einen Namen ein und speichere eine neue Kopie.
2. Verwende Save, wenn du den derzeit geladenen Patch aktualisieren willst. Ein anderer Eintrag in der Liste oder ein Suchfilter ändert dieses Speicherziel nicht.
3. Prüfe im Dialog die Zielversion und bestätige Replace nur für den passenden Patch. Die Vorgängerversion bleibt in Trash. Bei fehlender oder extern geänderter Referenz wechselt der Editor zu Save As.

### notes

- Beide Aktionen speichern nur auf dem Rechner. Complete bedeutet, dass die erforderlichen Werte bekannt sind. Partial bedeutet, dass Werte fehlen können, etwa wenn sie nur über MIDI-Control-Change (CC) gesendet werden können.

## patch-receive

### title

Patch von der TB-3 übernehmen

### summary

Wenn dir der aktuelle Klang deiner TB-3 gefällt, holst du ihn mit Receive in den Editor. Receive liest die offiziellen Datenblöcke und übernimmt die auslesbaren Einstellungen als Arbeitsstand, legt aber noch keine Datei an. Der Patch-Name schlägt `TB-3 Receive <Datum Uhrzeit>` vor, nie den Namen eines zuvor geladenen Presets. Erst Save oder Save As speichert den Sound als neues Preset; ein zuvor geladenes Preset wird dabei nicht überschrieben.

### steps

1. Verbinde die TB-3, warte auf die bestätigte Identität und stoppe die Wiedergabe.
2. Klicke Receive, um die Klangwerte von der TB-3 auf den Rechner zu holen. Bei lokalen Änderungen, die noch nicht gespeichert sind, fragt der Editor vorher; Änderungen am Gerät selbst übernimmt Receive ohne Rückfrage. Warte auf die Abschlussmeldung `Receive OK … im Editor, noch nicht gespeichert`.
3. Klicke Save oder Save As, um den Sound als neues Preset in der Library zu speichern. Bis dahin zeigt der Dirty-Punkt ungespeicherte Änderungen, und Load fragt vor dem Ersetzen. Ein gespeicherter empfangener Patch kann Partial sein.

## patch-find

### title

Patches finden, vergleichen und laden

### summary

Finde beispielsweise deinen Lieblingsbass, vergleiche ihn mit den gerade angezeigten Einstellungen und lade ihn mit Load. Load macht den Patch zum Arbeitsstand (Sollzustand). Mit verbundener TB-3 fragt Load, ob der Patch übertragen werden soll. Ohne Übertragung bleibt der Klang am Instrument unverändert, und die Statuszeile meldet `TB-3 unverändert`.

### steps

1. Suche in Library nach Name, Kategorie, Tags oder Notes.
2. Schränke die Treffer bei Bedarf mit Favorites only ein.
3. Wähle einen Patch. Der Vergleich zeigt nur Unterschiede: Patch ist der gespeicherte Klangwert, Working der aktuell im Editor stehende Wert, Trust sein Bestätigungsstatus. So erkennst du beispielsweise einen anderen Cutoff-Wert.
4. Wähle Load, um die bekannten Werte nach Validierung zu übernehmen. Fehlende Werte bleiben unverändert und ohne Patch-Referenz. Bei ungespeicherten Änderungen fragt Load vorher; Abbrechen ändert nichts. Mit bestätigter TB-3 fragt Load, ob der Patch auf die TB-3 übertragen werden soll, und prüft ihn danach per Rücklesung. Ohne Verbindung wird kein MIDI gesendet.

## patch-metadata

### title

Patches benennen, markieren und duplizieren

### summary

Gib Sounds verständliche Namen und Stichwörter, etwa Acid, weich oder Live-Set. So findest du sie später schnell wieder. Mit Duplicate erzeugst du eine eigene Kopie, um eine neue Klangidee getrennt zu verwalten.

### steps

1. Wähle einen Patch und öffne Metadata (Informationen zum Sound). Gib ihm einen Namen, Tags durch Kommas getrennt, markiere ihn als Favorite, wähle eine Kategorie oder hinterlege unter Notes eine Notiz, etwa für welchen Track er gedacht ist. Speichere.
2. Mit Rename kannst du nur den Namen ändern.
3. Wähle Duplicate für eine eigene Datei mit neuer ID und den originalen Klangdaten.

## patch-restore

### title

Patch in den Papierkorb legen und zurückholen

### summary

Räume deine Preset-Liste auf, ohne einen Sound endgültig zu verlieren. Trash verschiebt lokale Dateien in den Papierkorb, der nicht automatisch geleert wird. Auch Vorgängerversionen von Save lassen sich dort wiederfinden.

### steps

1. Wähle den Patch, klicke Trash und bestätige Move to Trash.
2. Wähle im Papierkorb den gewünschten Eintrag und klicke Restore.
3. Ist der ursprüngliche Dateiname schon vergeben, wähle Keep both, um beide Versionen unter getrennten Namen zu behalten. Abort bricht ab und lässt beide Dateien unverändert.

## data-recovery

### title

Patch-Dateien sichern und Sitzung wiederherstellen

### summary

Schütze deine Sounds und Basslines vor Datenverlust. Der Editor speichert den Arbeitsstand alle fünf Sekunden und beim regulären Schließen; eine zusätzliche Kopie deiner Dateien schützt dich auch bei Problemen mit dem Rechner.

### steps

1. Sichere .tb3patch-Dateien im Ordner %APPDATA%/TB3Editor/Library über den Explorer. TB3EDITOR_DATA_DIR kann den Datenstamm verlegen.
2. Kopiere Patches bei Bedarf in Library und ändere Suche/Filter oder starte neu, damit sie erscheinen.
3. Prüfe nach einem Neustart, welche Werte und beabsichtigten Änderungen wiederhergestellt wurden. Sie zeigen den letzten Arbeitsstand, nicht zwingend den aktuellen Hardware-Sound. Sie sind unbestätigt und werden nicht erneut gesendet.
4. Sichere defekte .bad-Dateien zur Diagnose und prüfe Ordnerrechte, Speicherplatz und parallel laufende Instanzen. PatternLab enthält current.tb3pattern und previous.tb3pattern.

## first-pattern

### title

Eine erste Bassline öffnen

### summary

Starte mit einem musikalischen Motiv statt mit einem leeren Raster. Quelle A ist deine Ausgangsbassline; ihre Steps sind die Positionen im wiederholten Notenmuster. Du kannst sie auch ohne TB-3 ansehen und verändern.

### steps

1. Öffne Pattern Lab und warte, bis die eingebettete Ansicht bereit ist.
2. Wähle Beispiele … für ein mitgeliefertes Pattern oder LOAD für eine eigene Datei.
3. Setze BPM zwischen 40 und 300.
4. Lies das Raster in A: Pitch ist die Tonhöhe, Gate unterscheidet Note, Pause (Rest) und gehaltene Note (Tie). Accent betont eine Note, Slide lässt Übergänge gleiten. Höre das Pattern mit dem globalen Transport auf der TB-3 an.

## midi-import

### title

Eine MIDI-Bassline importieren und prüfen

### summary

Verwende eine Bassline aus deiner DAW (Musiksoftware) als Ausgangspunkt im Generator. Der Editor und die TB-3 arbeiten monophon, also mit einer Note zur gleichen Zeit. Mehrstimmigkeit betrifft hier nur die importierte MIDI-Datei. Ein monophoner Clip mit 16 oder 32 Sechzehntel-Steps eignet sich am besten.

### steps

1. Stelle Accent ≥ zunächst auf 100. Noten ab dieser Anschlagstärke werden als Accent übernommen. Für einen passenden Clip wähle SMF importieren… oberhalb der eingebetteten Ansicht und öffne eine .mid/.midi-Datei (Format 0 oder 1, bis 128 KiB). Der native Import bricht bei erkannter Mehrstimmigkeit oder bei mehr als 32 Steps nach einer möglichen Wiederholungsfaltung ab.
2. Nutze LOAD in der eingebetteten Ansicht, wenn du mehrere Noten pro Step auf eine reduzieren oder einen zu langen Clip kürzen möchtest. Erklingen C, E und G im selben Step, behält die Auswahl der höchsten Note nur G, die Auswahl der tiefsten Note nur C. Bleiben nach der Wiederholungsfaltung mehr als 32 Steps, kannst du ausdrücklich nur die ersten 32 importieren.
3. Lies die Importannahmen: Wie wurden Noten auf das Raster gelegt (Quantisierung), gehaltene Noten (Ties), Accent und Slide erkannt, welcher Grundton und welche Wiederholung wurden angenommen? Prüfe, ob das Ergebnis zu deiner Bassline passt.

### notes

- Microtiming, Swing, exakte Velocity und individuelle Gate-Dauer bleiben nicht erhalten. Gleich hohe Slides können beim Rückimport als Ties erscheinen.

## json-import

### title

Pattern- oder Projekt-JSON laden

### summary

Öffne eine früher gespeicherte Bassline oder ein Generatorprojekt. JSON ist hier lediglich ein Dateiformat; ein Projekt kann frühere Varianten für diese Sitzung mitbringen. Die automatische Arbeitsdatei speichert andere Informationen.

### steps

1. Wähle LOAD und eine .apl.json oder .apl-project.json.
2. Prüfe Quelle A im Raster. Wenn du ein Projekt geöffnet hast, stehen gegebenenfalls auch frühere Versionen im Verlauf bereit.
3. Für eine benannte Datei wähle im nativen A/B-Feld das Ziel und nutze Pattern Save As… oder Pattern Load…. Save aktualisiert die zugeordnete Datei nach Bestätigung; Load ersetzt einen belegten Arbeitsbereich nur nach Bestätigung und lässt Gegenpattern, Wiedergabe und KEEP-Kontext unverändert. Diese lokalen Aktionen senden kein MIDI/SysEx. Sichere bei Bedarf zusätzlich den nativen Arbeitsstand current.tb3pattern. Version 2 speichert A/B, ausgewählten Slot und Quelle, Tempo und Generatorparameter. Version 1 bleibt lesbar. Benannte .tb3pattern-Dateien sind davon, von Sound-Presets, SMF/PRM und Hardwaretransfer getrennt.

### notes

- Generierungsverlauf, Masken und manuelle Undo/Redo-Stapel aus dem nativen Arbeitsstand kommen beim Neustart nicht zurück.

## direct-edit

### title

A und B von Hand bearbeiten

### summary

Spiele mit Tonhöhe, Pausen, gehaltenen Noten, Betonungen und gleitenden Übergängen wie an einem Step-Sequencer. A ist dein Ausgangsmotiv; mit B aus A anlegen kannst du eine zweite Idee ausprobieren, ohne A zu verändern.

### steps

1. Lade A. Bearbeite A direkt oder wähle B aus A anlegen.
2. Wähle einen Step oder klicke ins Raster. Pitch setzt eine Note auf der gewünschten Tonhöhe. Gate wechselt zwischen Pause (Rest), neu gespielter Note und zulässiger gehaltener Note (Tie), dann wieder Pause. Accent betont, Slide verbindet Noten gleitend; beide haben eigene Zellen.
3. Mit Pitch und Oktave änderst du die Tonhöhe; Rotate verschiebt das Muster zyklisch im Raster, Transpose versetzt die gesamte Bassline in der Tonhöhe. Last Step bestimmt die Länge (1–64). Verlängern fügt Pausen hinzu, Kürzen kannst du rückgängig machen.
4. Nutze Undo/Redo der gewählten Seite. A-Änderungen werden neue Verlaufsknoten. B hat einen separaten manuellen Undo-Stapel.

### notes

- Eine Bindung am ersten Step oder nach einer Pause normalisiert zu einer Pause. Manuelle Edits bleiben auch mit aktiven Masken möglich.

## mutate

### title

Mit Generator V5 eine Variante erzeugen

### summary

Lass den Generator aus deiner Bassline A eine neue Version B vorschlagen, etwa für den zweiten Teil eines Tracks. Der Abstand bestimmt, wie stark B sich ungefähr von A unterscheiden soll; der Seed liefert unterschiedliche Vorschläge bei gleicher Vorgabe. A bleibt erhalten, bis du B bewusst übernimmst.

### steps

1. Stelle Abstand (5–120 %) ein: Wie stark soll sich der neue Basslauf vom Original unterscheiden? Beginne mit Variante (25–35 %, Standard 30 %) für eine erkennbare Antwort auf A. Nuance (10–15 %) eignet sich für einen kleinen Fill, Geschwister (45–60 %) für eine eigenständigere Bassline. Zwischen den Bereichen gilt die nächstgelegene Methode.
2. Seed (Standard 7) ist die Startnummer für die Auswahl der Änderungen, kein Klangregler: Nur den Seed von 7 auf 8 ändern, um bei gleichem Abstand eine andere Idee zu suchen. Rhythmus-Semantik bestimmt, was bei einer Rhythmusänderung mit Noten, Accent und Slide passiert: step-fest hält sie am jeweiligen Step (z. B. C auf Step 1); 303-Liste hält ihre Reihenfolge und verteilt sie auf das neue Timing (z. B. C–G–C bleibt ein melodisches Motiv).
3. Klicke MUTATE oder drücke M. Der Vorschlag erscheint in B; A bleibt als Vergleich erhalten. Probiere bei Bedarf einen anderen Seed, ohne den Abstand zu ändern.
4. Prüfe die markierten Änderungen in B und höre A und B an. D zeigt die gemessene Gesamtdistanz, die Einzelbalken Rhythm/Pitch/Accent/Slide zeigen, welche musikalischen Eigenschaften sich unterscheiden. Material-D berücksichtigt zusätzlich zyklisches Verschieben und begrenztes Transponieren, damit ähnliche Motive besser erkennbar bleiben. Die Zahlen bewerten nicht, ob die Musik gut klingt.

### notes

- 100 % heißt nicht, dass alle Noten geändert werden. Der Maßstab ist die mittlere Distanz (Median) zu 300 reproduzierbar erzeugten Zufallspatterns mit gleicher Länge und Skala. Gleiche Quelle, gleicher Seed und dieselben Einstellungen ergeben bei gleicher Generator-Version dasselbe Ergebnis. Halte Quelle, Seed, Abstand, Rhythmus-Semantik, Schichttausch, Masken und Engine-Version fest.

## locks

### title

Einen Fill auf die letzten vier Steps begrenzen

### summary

Erzeuge einen kleinen Fill am Taktende, ohne das Hauptmotiv umzubauen. Layer Locks sind Sperren für musikalische Eigenschaften wie Tonhöhe; die Step-Maske bestimmt, an welchen Positionen der Generator überhaupt Änderungen versuchen darf.

### steps

1. Lade 16 Steps. Klicke [L] neben Pitch, wenn der Generator die Tonhöhen nicht verändern darf. [L] neben Rhythm schützt das Spiel-/Pausenmuster, Accent die Betonungen, Slide die gleitenden Übergänge. Sperre nur, was musikalisch gleich bleiben soll.
2. Ziehe über die Step-Nummern 13–16, damit die erlaubten Änderungen nur am Taktende stattfinden können. So bleibt der Anfang der Bassline erhalten.
3. Wähle Nuance und probiere verschiedene Seed-Nummern mit MUTATE. Suche einen Fill, der sich gut an den Anfang anschließt. Höre die beste Version an und übernimm sie mit KEEP.
4. Wähle Maske zurücksetzen, um Sperren und Bereich aufzuheben.

### notes

- Nuance, Variante, Geschwister und Nuance Explorer respektieren Sperren und Step-Bereich; du selbst kannst die Steps weiterhin von Hand ändern. Achtung: Neuinterpretation und Fremd ignorieren die Maske. Ist die gewünschte Distanz mit den Sperren nicht erreichbar, zeigt der Editor den erreichten oder geschätzten Maximalabstand.

## neighbors

### title

Im Nuance Explorer eine kleine Änderung finden

### summary

Wenn dir eine Bassline fast gefällt, suche gezielt eine kleine Änderung statt einer völlig neuen Version. Der Nuance Explorer zeigt unterschiedliche gültige Varianten, die jeweils genau einen Eingriff von A entfernt sind, etwa eine andere Betonung.

### steps

1. Öffne den Nuance Explorer in Pattern Lab.
2. Prüfe alle Schichten oder filtere gezielt: Wähle zum Beispiel Accent, wenn du nur eine Betonung ändern willst, oder Pitch für eine andere Tonhöhe. Rhythm betrifft Noten/Pausen, Slide die gleitenden Übergänge.
3. Blättere mit ←/→ durch die nach Distanz geordneten Nachbarn. Vergleiche die Änderung in B, bevor du sie übernimmst.

## reinterpret

### title

Groove neu vertonen oder ein Motiv umformulieren

### summary

Erfinde einen neuen Basslauf über den alten Groove oder verwandle die Phrasierung eines Motivs. Neuinterpretation (70–85 %) und Fremd (95–120 %) sind experimentelle Bereiche für größere Sprünge; beide ignorieren Layer Locks und Step-Masken.

### steps

1. Wähle den Schichttausch nach dem musikalischen Ziel: Rhythmus behalten / Pitch ersetzen für denselben Groove mit neuen Noten; Pitch behalten / Rhythmus ersetzen für dein Motiv in einer neuen Phrasierung; Rhythmus + Accent behalten / Pitch ersetzen für neue Noten bei gleichem Groove und gleicher Betonung.
2. Probiere mit MUTATE mehrere Seeds und vergleiche Groove, Betonungen oder Phrasierung mit A. Bei zu großer Abweichung kann Variante mit Pitch-Lock besser passen.
3. Wähle Fremd, um alle Schichten anhand der groben Dichte, des Notenvorrats und der Artikulation von A neu zu erzeugen. Schichttausch hat dabei keinen Einfluss.

## keep-history

### title

Kandidaten anhören, behalten und im Verlauf zurückgehen

### summary

Vergleiche deinen ursprünglichen Basslauf A mit dem Vorschlag B, bearbeite B bei Bedarf und höre beide an. KEEP macht eine gelungene Idee zum neuen Ausgangspunkt; der Verlauf hilft dir, ältere A-Versionen wiederzufinden.

### steps

1. Wähle A/B oder Tab im Pattern Lab für B. Bei laufendem A ändert sich die Wiedergabe an der Loop-Grenze.
2. Wähle KEEP oder Enter erst, wenn dir B musikalisch gefällt. B wird zum neuen A, erscheint im Verlauf und ist die Grundlage für den nächsten MUTATE-Vorschlag.
3. Wähle stattdessen Verwerfen oder Esc, um B zu entfernen. Wenn B gewählt war, springt die Quelle bei KEEP oder Verwerfen zu A.
4. Nutze Undo/Redo oder einen Verlaufsknoten für A. B nutzt seinen eigenen manuellen Stapel. Exportiere gute A-Stände und notiere Generatorparameter für reproduzierbare Songteile.

## play-pattern

### title

A oder B auf der TB-3 anhören

### summary

Höre deine Bassline mit dem echten Klang der TB-3, bevor du dich für eine Variante entscheidest. Der gemeinsame Transport (Start/Stop) steht auf jedem Tab bereit. Pattern Lab sendet MIDI-Noten, Accent über die Anschlagstärke und Slide als kurze Notenüberlappung für gleitende Übergänge.

### steps

1. Verbinde die TB-3, bestätige die Identität und setze das Tempo in Pattern Lab.
2. Wähle im globalen Quellenfeld Pattern Lab · Quelle A oder Pattern Lab · Kandidat B. B muss vorhanden sein.
3. Drücke global Start oder die Leertaste, wenn Pattern Lab aktiv ist. Wechselst du beim Anhören zwischen A und B, spielt die neue Version ab dem nächsten Beginn der Schleife weiter statt mitten im Takt zu springen.
4. Drücke global Stop zum Beenden. Bei Hängern nutze Panic. Stoppe vor Receive und Read all readable.

### notes

- Im Normalmodus gibt Start die laufende Session frei. Mit --diagnostics ist zusätzlich die Hardwarefreigabe erforderlich. Tabwechsel unterbricht Playback nicht.

## clock

### title

Internen TB-3-Sequencer mit MIDI Clock starten

### summary

Lass die TB-3 ihre eigenen gespeicherten Patterns zum Tempo des Editors spielen. MIDI Clock ist der gemeinsame Taktschlag; der Editor sendet Tempo sowie Start/Stop, aber du wählst das Pattern am Instrument.

### steps

1. Setze MIDI Clock Source am Gerät auf AUTO und wähle dort den gewünschten Pattern-Slot.
2. Wähle global TB-3 · interner Sequencer. Beim Wechsel zwischen Pattern Lab und TB-3 stoppt die alte Quelle.
3. Drücke bewusst erneut Start. Die Clock gibt der TB-3 das Tempo von Pattern Lab vor (24 MIDI-Taktimpulse pro Viertelnote, 24 PPQN). Der Status meldet den gesendeten Start als unbestätigt: Prüfe am Gerät, ob es tatsächlich spielt.
4. Drücke Stop, um Transport und Clock zu beenden. Panic sendet zusätzlich All Sound Off.

### notes

- Der Editor folgt keiner eingehenden DAW-Clock. Nach Start oder Reconnect gibt es kein automatisches Playback.

## smf-export

### title

A als MIDI-Datei für die DAW exportieren

### summary

Nimm eine gelungene Bassline als MIDI-Clip mit in deine DAW, um sie dort zu arrangieren. SMF (Standard MIDI File) enthält Noten und Spielinformationen statt Audio; der Export nutzt die TB-03/TB-3-Dateivorgabe für Quelle A.

### steps

1. Prüfe A und BPM. Nutze KEEP zuerst, wenn du B exportieren willst.
2. Wähle SMF exportieren… über der eingebetteten Ansicht.
3. Speichere eine .mid-Datei und bestätige ein Überschreiben nur bei Bedarf.
4. Importiere die .mid-Datei in eine MIDI-Spur deiner DAW und stelle deren Ausgang für die TB-3 auf MIDI-Kanal 2. So kannst du die Noten im Arrangement bearbeiten und den Sound am Instrument abspielen.

### notes

- Die Datei enthält einen Loop, Format 0, 96 PPQ, Kanal 1, Velocity 64/127, 50 % Gate, 10 % Slide-Überlappung und CC#102 bei Slide-Zielen. A/B-Livewiedergabe nutzt Kanal 2 ohne diesen Slide-CC.

## step-guide

### title

Step-Anleitung für die manuelle Eingabe erstellen

### summary

Wenn du lieber am Instrument programmierst, erstelle mit Step-Anleitung… in Version 0.3.0 eine lesbare Liste der einzugebenden Noten, Pausen und Artikulationen aus A oder B. Du brauchst dafür kein Backup; die Datei allein verändert nichts an der TB-3.

### steps

1. Wähle natives A oder B und das Ziel per Bank/Platz. Diese Auswahl ist unabhängig von der Wiedergabe. B muss vorhanden sein.
2. Klicke Step-Anleitung… und speichere STEP-GUIDE.md oder einen eigenen .md-Dateinamen.
3. Öffne die Datei in einem Texteditor. Prüfe, ob A/B, Bank/Platz und die Reihenfolge der einzugebenden Steps stimmen. Warte zuvor, bis ausstehende Pattern-Lab-Änderungen in der Hauptansicht angekommen sind.
4. Gib die Steps an der TB-3 im üblichen STEP REC ein und prüfe das Ergebnis dort.

### notes

- Unterstützt werden 1–32 Steps, normales/triolisches Raster und relevante MIDI-Tonhöhen 12–96 (C0–C6). Ungültige Ties, Tonhöhen, Raster oder Längen führen zu einer Ablehnung ohne Ausgabe. Der Vorgang sendet kein MIDI.

## prm-export

### title

PRM-Vergleichsdatei mit vollständigem Backup erzeugen

### summary

Vergleiche nach manueller Eingabe, ob das gespeicherte Hardware-Pattern dem Entwurf entspricht. PRM ist das Pattern-Dateiformat der TB-3; PRM exportieren… erzeugt lokal eine erwartete Ziel-Datei und einen Prüfbericht, keine Datei zum direkten Wiederherstellen am Instrument.

### steps

1. Erstelle ein vollständiges USB-Backup mit 64 PRM-Dateien. Wähle natives A/B und überprüfe Bank/Platz. Der Standard ist Slot 34, Bank 5 / Platz 2.
2. Klicke PRM exportieren… und wähle erst den Backup-Ordner, dann einen neuen leeren Ausgabeordner.
3. Prüfe manifest.json (Prüfprotokoll) und die eine Ziel-Datei TB3_PTN<n>.PRM. Digitale Fingerabdrücke (SHA-256) prüfen das gesamte Backup. Die Vorlage erhält GATE_WIDTH, BANK, PATCH, inaktive Steps und intern gespeicherte Tonhöhen von Pausen.
4. Nutze nach manueller Eingabe ein neues vollständiges Backup zum Soll-Ist-Vergleich. Der einzelne Export ist keine Restore-Datei.

### notes

- Es gelten die Step-Grenzen der manuellen Anleitung. F2 steht quellseitig für Slide/Tie, F3 für Rest und F4 für Accent. Das Original-Backup bleibt unverändert. Kein Restore und keine MIDI-Ausgabe.

## prm-import

### title

Ein PRM als Pattern A oder B importieren

### summary

Hole ein in einer PRM-Datei gespeichertes TB-3-Pattern zurück in den Generator, etwa um aus einem Lieblingspattern neue Varianten zu machen. Du siehst die Notenfolge zur Kontrolle, bevor A oder B geändert wird.

### steps

1. Wähle natives Ziel A oder B und öffne mit PRM importieren… eine PRM-Datei.
2. Lies die Vorschau der Noten und Artikulationen wie Accent und Slide. Bestätige das angezeigte A/B-Ziel nur, wenn du genau diese Schrittfolge dort übernehmen möchtest.
3. Kontrolliere im Raster das übernommene Pattern. Gegenpattern und Wiedergabequelle bleiben erhalten. Abbruch oder eine ungültige Datei ändern nichts.

## sysex-transfer

### title

Pattern direkt übertragen und am Gerät speichern

### summary

Übertrage ein Pattern direkt an die TB-3, statt die Steps von Hand einzutippen. SysEx sind MIDI-Nachrichten für gerätespezifische Daten. Der bestätigte Weg verändert den aktuell gewählten Arbeitsspeicher (Patternpuffer) der TB-3; der Editor kann die Geräteauswahl weder prüfen noch ändern. Sicheres Speichern erfordert alle folgenden Schritte.

### steps

1. Sichere wichtige Patterns. Wähle A/B und Ziel im Editor und exakt denselben Slot am Gerät. Stelle Pattern Lock auf OFF und stoppe den Sequencer.
2. Wähle Aktuellen Slot lesen… und prüfe das Ziel und die fünf gelesenen Datenblöcke. Der Editor benötigt die aktuellen Daten als sichere Grundlage, bevor er schreibt. Wechsle den Slot danach nicht.
3. Bestätige DT1-Schreiben bestätigen… samt Warnung. Damit schreibst du die fünf DT1-Datenblöcke (je 196 Byte) in den Patternpuffer. Warte, bis der Editor alle fünf erneut gelesen und verglichen hat (Live-Read-back). Bei Abweichung oder Fehler nicht erneut senden.
4. Speichere bei STOP mit genau einem Druck auf REALTIME REC. Das Display zeigt rEC. Keine Noten spielen, kein PLAY/STOP und kein zweiter Druck.
5. Trenne direkt aus rEC USB/MIDI und schalte die TB-3 regulär aus und wieder ein (Kaltstart). Wähle einen anderen Slot, dann das Ziel. Lies das Ziel erneut per RQ1 und erstelle ein vollständiges USB-Backup, um zu prüfen, ob das Pattern dauerhaft gespeichert wurde.

### notes

- Persistenz und 63 unveränderte Nebenslots sind für Testslot 34 belegt. Andere Slots wurden nicht einzeln abgenommen. Es gibt keinen automatischen Wiederholungs- oder Restore-Vorgang.

## midi-help

### title

Ports, Leseprobleme und Trust-Konflikte beheben

### summary

Wenn Reglerwerte fehlen oder die Verbindung nicht klappt, prüfe zuerst Kabel und MIDI-Anschlüsse (Ports). Anschließend zeigt dir Trust, wie verlässlich ein angezeigter Wert ist: direkt gelesen, nur gesendet oder lokal angenommen.

### steps

1. Prüfe Strom, Direkt-USB, Treiber und konkurrierende MIDI-Programme. Wähle Refresh ports und das zugehörige Portpaar.
2. Bleibt identity pending stehen, prüfe die Ports erneut. Bei Not a TB-3 trenne und wähle das richtige Paar. Bei Reconnect-Schleifen teste ohne Auto reconnect.
3. Stoppe Playback. Warte auf Initiallesung und laufende Vorgänge. Lies Read all readable erneut, wenn die Verbindung stabil ist. Manche reine CC-Werte bleiben „–“.
4. Bei WRITTEN (gesendet), Pending (ausstehend) oder einem Konflikt prüfe im Inspector, ob der vom Gerät gelesene Wert mit deiner gewünschten Einstellung übereinstimmt. Sende einen Einzelwert nur bewusst mit Live-Edit und bestätigter Geräte-Identität erneut.

## runtime-help

### title

Startfehler oder leeres Pattern Lab beheben

### summary

Wenn das Programm nicht startet oder das Bassline-Raster leer bleibt, prüfe zuerst die mitgelieferten Dateien und die Windows-Komponente, welche Pattern Lab anzeigt. So vermeidest du unnötige Änderungen an deinen Sounds oder Patterns.

### steps

1. Bei fehlender DLL entpacke das gesamte Release erneut und prüfe die mitgelieferten Laufzeitdateien neben der EXE.
2. Installiere die Microsoft Edge WebView2 Runtime, falls sie fehlt: Diese Windows-Komponente zeigt Pattern Lab im Editor an. Bei fehlenden Pattern-Lab-Dateien prüfe PatternLab/index.html und dessen assets im Release-Ordner.
3. Bei leerer Ansicht warte auf den Start, prüfe Diagnose und Bundle und nutze in --diagnostics gegebenenfalls den Reload-Knopf. Sichere Daten vor manuellen Reparaturen.

## play-help

### title

Stille, hängende Noten oder Start-Sperre prüfen

### summary

Bei Stille ist nicht unbedingt die Bassline schuld: MIDI überträgt Spielbefehle, keinen hörbaren Klang. Prüfe getrennt die Wiedergabe im Editor, die Einstellungen des Instruments und den Audio-Ausgang.

### steps

1. Bei gesperrtem Start bestätige TB-3 und Daten für die gewählte Quelle. In --diagnostics prüfe zusätzlich die Hardwarefreigabe.
2. Bei Stille prüfe Kanal 2, Audio-Ausgang, Lautstärke und bei internem Sequencer MIDI Clock Source = AUTO. Bei B prüfe seine Existenz und warte die Loop-Grenze ab.
3. Wenn ein Ton nicht endet, drücke zuerst Stop, dann Panic, um hängende Töne zu beenden. Starte bewusst neu, wenn das Gerät stabil und der richtige Wiedergabemodus gewählt ist.
4. Bei DAW-MIDI prüfe Routing und Kanal 2. Anhaltenden Ausfall mit einem lokalen Diagnoselog dokumentieren.

## pattern-help

### title

Import- und Generierungsfehler eingrenzen

### summary

Wenn ein Import scheitert oder der Generator kaum etwas verändert, beginne mit einem einfachen gültigen Ausgangspattern A. Zu viele gesperrte Eigenschaften oder zu wenige freigegebene Steps können verhindern, dass die gewünschte Veränderung erreicht wird.

### steps

1. Bei Importfehlern prüfe Dateiformat und MIDI-Noten. Für SMF importieren… bereite in der DAW einen monophonen 16- oder 32-Step-Clip vor. Bei LOAD kannst du erkannte Mehrstimmigkeit oder Überlänge mit den angebotenen Optionen auflösen.
2. Bei MUTATE ohne Änderung prüfe A, Abstand, Seed und Sperren. Wenn etwa Pitch, Rhythm, Accent und Slide gleichzeitig gesperrt sind, hat der Generator keinen Spielraum. Hebe eine Sperre auf oder erweitere den Step-Bereich, wenn die Zieldistanz unerreichbar ist.
3. Für denselben Seed müssen auch Quelle, Abstand, Rhythmus-Semantik, Schichttausch, Masken und Engine-Version übereinstimmen. Nutze ein bestehendes Pattern oder Beispiel als Ausgangspunkt.

## diagnostics

### title

Diagnose zu einem reproduzierbaren Fehler sammeln

### summary

Wenn sich ein Fehler wiederholen lässt, sammle Informationen für die Fehlersuche, statt wahllos Einstellungen zu ändern. Inspector zeigt die Herkunft von Werten, MIDI Monitor die übertragenen Nachrichten und der Capability-Report die verfügbaren Funktionen.

### steps

1. Starte die EXE mit --diagnostics und stelle den Fehler mit möglichst wenigen Schritten nach. Hardware-Playback erfordert eine ausdrückliche Freigabe.
2. Prüfe im Inspector Trust, Herkunft, Pending, Referenz und Konflikte. Lies MIDI Monitor bei Bedarf mit Raw expert mode für Protokolldetails.
3. Wähle Export diagnostics, um capability-report.txt und session-log.txt im Anwendungsdatenordner zu speichern. Der Dialog zeigt den vollständigen Ordner; mit Pfad kopieren oder Ordner öffnen gelangst du direkt zu den Dateien. Damit kann der Support die verfügbaren Funktionen und den Ablauf nachvollziehen. Bei wiederholter Zeitüberschreitung (Timeout) kann die Diagnose-Einstellung Read timeout relevant sein.
4. Notiere Version, Windows-Version, Verkabelung, Schritte und Status. Prüfe das Log auf private Daten, bevor du es weitergibst.

## transfer-help

### title

Abgelehnte Step-Anleitung, PRM oder SysEx prüfen

### summary

Wenn die Ausgabe einer Step-Liste, der PRM-Vergleich oder die direkte Übertragung abgelehnt wird, zeigt die Statuszeile, welcher Vorgang gestoppt wurde. Ändere weder Arbeitsstand noch Backup, bis klar ist, warum.

### steps

1. Prüfe A/B und warte, bis ausstehende Pattern-Lab-Änderungen synchronisiert sind. B muss vorhanden sein.
2. Prüfe bei Step-Anleitung und PRM-Export die Länge (1–32 Steps), das normale oder triolische Raster, zulässige Bindungen (Ties) und Tonhöhen. Ein abgelehnter PRM-Import lässt beide Patterns unverändert.
3. Verwende beim PRM-Export die vollen 64 PRM-Dateien und einen anderen, neuen leeren Ausgabeordner. Wenn du nur die Step-Liste brauchst, verwende Step-Anleitung….
4. Bei SysEx-Fehler, Read-back-Abweichung oder unsicherer Geräte-Slotauswahl keine Schreibbestätigung und keinen erneuten Transfer auslösen. Dokumentiere den Zustand und nutze die Prüfschritte im direkten Transfer.

### search

Validierung, Backup fehlt, Export gesperrt, Transferfehler, Zielslot
