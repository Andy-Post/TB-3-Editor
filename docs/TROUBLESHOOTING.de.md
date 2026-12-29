# Fehlerbehebung

[English](TROUBLESHOOTING.md) | **Deutsch**

Diese Anleitung gilt für den Standalone-Editor 0.3.0. Bei unerwartetem Hardwareverhalten: **Panic → USB trennen → Anwendung schließen**, Datenordner aufbewahren und genau notieren, welche EXE/welcher Commit verwendet wurde. Schreibzugriffe nicht wiederholt erneut versuchen, in der Hoffnung auf ein anderes Ergebnis.

## 1. Start und Pattern-Lab-Laufzeit

### Die EXE startet nicht oder meldet eine fehlende MSVC-Laufzeit-DLL

Verwende den vollständigen Release-Ordner. `MSVCP140.dll`, `VCRUNTIME140.dll` und `VCRUNTIME140_1.dll` müssen die mitgelieferten Release-x64-Dateien neben der EXE sein. Keine Debug-DLLs oder beliebige Downloads als Ersatz verwenden.

Ein Rechner ohne vorinstallierte Laufzeitkomponenten ist noch nicht vollständig abgenommen. Wenn die Paket-DLLs vorhanden sind und der Start trotzdem fehlschlägt, genaue Windows-Version und Fehlertext notieren und Pakethashes vergleichen.

### Pattern Lab meldet eine nicht verfügbare WebView2 Runtime

Installiere oder repariere die **Microsoft Edge WebView2 Runtime** von Microsofts offizieller Seite:

<https://developer.microsoft.com/microsoft-edge/webview2/>

Starte den Editor danach neu. Die übrigen Editoransichten bleiben auch ohne Pattern Lab benutzbar.

### Pattern Lab meldet ein fehlendes Bundle

Diese Struktur muss erhalten bleiben:

```text
TB-3 Standalone Editor.exe
PatternLab/
  index.html
  assets/
```

Die Meldung über fehlendes `PatternLab/index.html` bedeutet, dass die EXE vom Bundle getrennt oder das Paket unvollständig kopiert wurde. Entpacke den gesamten Release-Ordner erneut, statt nur einen leeren Ordner anzulegen.

### Pattern Lab bleibt leer oder wird nicht bereit

- Prüfe WebView2 Runtime und Bundle.
- Warte die Initialisierung der eingebetteten Seite ab, bevor du SMF-Import/-Export verwendest.
- Im Diagnosemodus erzeugt **Ansicht neu laden** die WebView neu; der native Pattern-Zustand bleibt erhalten.
- Öffne die gebündelte HTML nicht per Doppelklick. Sie ist für den lokalen Resource Provider des Editors gedacht, nicht für allgemeine `file://`-Nutzung oder Internetnavigation.
- Bewahre Pattern-Lab-Datenordner und Diagnoseausgaben auf, falls das Problem bleibt.

## 2. MIDI-Ports und Identity

### Es erscheinen keine TB-3-Ports

1. Prüfe, ob die TB-3 eingeschaltet und direkt per USB verbunden ist.
2. Wähle **Refresh ports**.
3. Prüfe Windows-Geräte-Manager/Treiber und versuche ein bekannt gutes Kabel/einen Port, ohne mehrere Variablen gleichzeitig zu ändern.
4. Schließe andere MIDI-Anwendungen und Editorinstanzen.
5. Verwende den im dokumentierten Setup genutzten TB-3-Hauptdatenport. Der separate `… CTRL`-Port war nicht Teil des Ownership-Tests und wird nicht als Ersatz empfohlen.

### Ports sind offen, aber der Chip bleibt `Ports open · identity pending`

Der Editor hat in dieser Sitzung keine TB-3 bestätigt. Writes und Playback bleiben absichtlich gesperrt.

- Prüfe, ob Input und Output zu derselben TB-3 gehören.
- Warte auf Identity-/Leseyklus.
- Prüfe, ob eine andere Anwendung die Antwort verbraucht.
- Trenne die Verbindung und verbinde das richtige Paar einmal erneut; verwende bei Bedarf Diagnose.

Eine erfolgreiche Portöffnung oder Portliste ist keine Identity-Bestätigung.

### Der Chip zeigt `Not a TB-3`

Die Identity-Antwort wurde nicht als unterstützte Roland AIRA TB-3 validiert. TB-03, TB-303, Softwarevarianten und fremde Geräte werden nicht unterstützt. Wähle das tatsächliche TB-3-Portpaar; die Schreibsperre darf nicht umgangen werden.

### Verbindung bricht ab oder reconnect ständig

- Verwende Direct USB und stabiles Kabel/Port.
- Schließe andere MIDI-Clients; Multi-Client-Verhalten hängt von Plattform/Treiber ab und ist nicht allgemein garantiert.
- Behalte das ursprünglich gewählte Input-/Outputpaar. `Auto reconnect` zielt nur darauf.
- Deaktiviere `Auto reconnect` vorübergehend, wenn du die Auswahl bewusst ändern möchtest.
- Warte nach Reconnect auf Identity und neuen Read. Alte Noten und ausstehende Writes werden nicht erneut gesendet.

## 3. Lesen und Synchronisation

### `Receive` oder `Read all readable` ist deaktiviert

Übliche Gründe:

- keine offene Verbindung oder bereits laufender Read;
- Pattern-Lab-Playback ist aktiv;
- Verbindung/Identity/Read-State ist noch nicht bereit.

Stoppe Playback und warte den aktuellen Verbindungs-/Lesevorgang ab. `Receive` verlangt zusätzlich den Zustand Connected.

### Receive ist unvollständig

Das ist beabsichtigt. Receive speichert nie eine Datei; Erfolg meldet es nur, wenn alle offiziellen Blöcke im selben Lesezyklus gültig antworten. Bereits gelesene Werte stehen wie bei `Read all readable` im Editor.

- Prüfe Status-/Detailtext auf den fehlgeschlagenen Block.
- Halte die Verbindung stabil und versuche es erst nach Ende des vorherigen Versuchs erneut.
- Im Diagnosemodus kann `Read timeout` auf Empfehlung vom Standard 750 ms auf bis zu 5000 ms erhöht werden.
- Ergänze keine Werte aus einer alten Recovery-Datei und bezeichne das Ergebnis danach als vollständigen Receive.

### Werte zeigen nach dem Lesen `–`

`–` bedeutet unbekannt. Einige Live-CC-Werte können nicht über offizielle RQ1-Block-Reads gelesen werden. Bewege den physischen Regler für eine echte eingehende CC-Beobachtung, sofern unterstützt, oder bearbeite bewusst per Live-Edit. Unbekannt ist nicht null.

### Ein Wert bleibt `WRITTEN`

Viele Live-Controls besitzen kein bestätigtes Echo. `WRITTEN` bedeutet Übergabe an den Transport, nicht eine erfundene Bestätigung. Bei DT1-Blockwerten warte auf den Verify-Read. Bei CC-Werten ist eine spätere echte Geräte-CC-Beobachtung erforderlich.

### Ein amber Konflikt oder Reconnect-Unterschied erscheint

Das Gerät meldete einen anderen Wert als deine erhaltene Absicht. Der Editor zeigt den Unterschied und löst ihn nicht durch automatisches Senden deines alten Werts.

Vergleiche Patch/Working/Trust, lies bei Bedarf erneut und ändere nur den ausdrücklich gewünschten Parameter. Eine Gesamtpatch-Übertragung schreibt nur den aktiven Sound-Puffer und prüft die offiziellen Blöcke per Rücklesung. Die früher protokollierte Reconnect-Differenz `distortion-drive 0 → 109` ist weiterhin ungeklärt und sollte bei erneutem Auftreten in der Diagnose erhalten bleiben.

## 4. Parameter bearbeiten

### Ein Regler ändert nichts

Prüfe alles:

- `Live-Edit` muss eingeschaltet sein.
- Ziehe vertikal über die kleine Schwelle; ein Klick wählt nur aus.
- Das Gerät muss als `TB-3` bestätigt sein.
- Die Ausgaberichtung muss freigegeben sein. Modulation, Expression und ausgehende Pattern Slide/Accent sind gesperrt; fast alle Extended-Werte sind schreibgeschützt.
- Der Wert muss im aktuellen Bereich liegen und ein EFX-Slot muss vom gewählten Effekttyp verwendet werden.

Das Mausrad bearbeitet absichtlich nie.

### Ein EFX-Slot zeigt `Unused for selected type`

Der gewählte Effekt verwendet diesen Slot nicht. Das ist kein fehlender Parameter. Wähle den beabsichtigten Effekttyp oder einen verwendeten Slot.

### Ein EFX-Slot meldet unbekannten Typ

Lies zuerst das Gerät. Slotnamen/-bereiche können ohne bekannten Typ nicht sicher bestimmt werden.

### Live-Edit änderte nur einen Wert statt des ganzen Patches

Das ist korrekt. Live-Edit schreibt einzelne Parameter. `Load` überträgt den ganzen Patch nur nach seiner Rückfrage, Gesamtpatch-`Send` nur auf Knopfdruck.

### Ein Sound steht zweimal mit gleichem Namen in der Library

Bis zu UX-002 speicherte `Receive` den Gerätesound unter dem Namen des zuvor nur lokal geladenen Presets. Der zweite Eintrag zeigt deshalb den tatsächlichen Hardwarezustand (z. B. EFX1 Bypass statt Tremolo). Beide Dateien sind intakt. Vergleiche sie in der Library, benenne den Hardware-Eintrag um oder verschiebe ihn in den Papierkorb. Receive übernimmt den Sound jetzt nur in den Editor (Namensvorschlag `TB-3 Receive <Datum Uhrzeit>`); erst `Save`/`Save As` legt ein neues Preset an, nie über dem zuvor geladenen.

### Receive hat keinen Library-Eintrag angelegt

Das ist korrekt. Receive übernimmt den Hardware-Sound nur in den Editor. Mit **Save** oder **Save As** speicherst du ihn als neues Preset. Bis dahin ist der Dirty-Punkt sichtbar, und Load oder ein weiteres Receive fragen vor dem Ersetzen.

### Save fragt, ob ein vorhandenes Preset ersetzt werden soll

`Save` ersetzt das Preset, das zuletzt geladen oder gespeichert wurde; der Dialog nennt es. Nach einem Receive gibt es dieses Ziel nicht, bis `Save` ein neues Preset anlegt. Ein bestätigtes Load danach macht wieder das geladene Preset zum Ziel. Im Diagnosemodus zeigt das Session-Log die `Workflow:`-Zeilen zu Receive, Load und Save. Willst du ein neues Preset, wähle **Save As**.

### Load-Transfer meldet `Transfer incomplete` oder `EFFECT-Ziel NICHT übertragen`

Ein Teil des Presets wurde nicht gesendet; Rücklesung und EFFECT-Ziel entfallen dann. Bis zur Korrektur vom 12.12.2026 brachen Presets ab, die bei laufendem TB-3-Sequencer gespeichert wurden (Pattern Slide/Accent). Diese Werte werden jetzt übersprungen. Tritt die Meldung weiter auf, exportiere die Diagnose; das Session-Log nennt den abgelehnten Wert.

### Extended-Werte lassen sich nicht bearbeiten

Nur **LFO Retrigger** besitzt einen bestätigten Schreibpfad. Alle anderen Extended-Controls sind schreibgeschützt. `Extended lesen` verlangt aktivierte Layer, aktive Verbindung und kein Pattern-Playback.

## 5. Library und Recovery

### Eine ältere Patchversion wird benötigt

Öffne die Papierkorb-Auswahl in **Library** und wähle **Restore**. Bestätigte Replace-Vorgänge und `Trash` legen dort Originalbytes und -namen ab. Existiert der Originalname erneut, wähle **Keep both**, um keine Version zu ersetzen, oder **Abort**. Der Papierkorb wird nicht automatisch geleert. Für unabhängige Varianten verwende **Save As** oder **Duplicate**; beide erzeugen neue namensunabhängige IDs.

### Ein kopierter Patch erscheint nicht

- Prüfe die Erweiterung `.tb3patch` und dass die Datei direkt im Library-Ordner liegt, nicht in einem Unterordner.
- Ändere Suche oder `Favorites only` zur Aktualisierung oder starte neu.
- Wird die Datei als unlesbar genannt, sind JSON/Schema/Rohwerte ungültig. Eine beliebige JSON-Datei durch Umbenennen in `.tb3patch` wird dadurch nicht ladbar.

### `Complete` wurde `Partial` oder Receive ist Partial

Die Bezeichnung betrifft bekannte Werte, nicht Klangqualität. Unlesbare Live-CC-Werte können einen empfangenen Patch Partial machen. Sie bedeutet nicht, dass alle lesbaren Sound-Blöcke fehlgeschlagen sind.

### Recovery stellt keinen Wert als gerätebestätigt wieder her

Wiederhergestellte Werte sind bewusst `ASSUMED`, niemals aktuelle Gerätewahrheit. Nichts wird automatisch erneut gesendet. Lies das Gerät und vergleiche vor der Bearbeitung.

### Eine `.bad`-Datei erscheint

Die Anwendung hat defekte Recovery-/Pattern-Daten quarantänisiert statt gelöscht. Bewahre die Datei zur Diagnose auf. War `previous.tb3pattern` gültig, konnte Pattern Lab sie automatisch wiederherstellen. Stelle aus deiner separaten Sicherung wieder her, wenn der Inhalt nicht dem erwarteten entspricht.

### Autosave oder Save meldet einen Fehler

Prüfe freien Speicherplatz, Schreibrechte und Verfügbarkeit des Datenordners. Die vorherige gültige Datei soll unverändert bleiben. Arbeite nicht stundenlang mit ungelöstem Fehler weiter; fertige eine separate Kopie des Datenordners an, sobald er zugänglich ist.

## 6. Pattern-Import und Generierung

### MIDI-Import meldet keine Noten oder keine MIDI-Datei

Verwende eine gültige Standard-MIDI-Datei (`.mid`/`.midi`) mit Noten. Der native Import prüft den `MThd`-Header und akzeptiert höchstens 128 KiB. Eine Audiodatei mit Endung `.mid` ist keine MIDI-Datei.

### Der Clip ist mehrstimmig

Generator V5 arbeitet mit monophonen Basslines. Der native Knopf **SMF importieren…** bricht bei erkannter Mehrstimmigkeit ab. Bereinige den Clip in deiner DAW oder öffne ihn mit **LOAD**, um ausdrücklich die höchste oder tiefste Note pro Step zu wählen. Lies die Warnungen, denn die Auflösung verändert den musikalischen Inhalt.

### Der Clip ist zu lang

Wiederholte 16-/32-Step-Perioden können automatisch gefaltet werden. Bleiben mehr als 32 Steps, bricht **SMF importieren…** ab. Kürze den Clip in deiner DAW oder wähle über **LOAD** ausdrücklich nur die ersten 32 Steps.

### Accent oder Slide sieht nach Import/Export anders aus

Das Modell speichert boolesches Accent statt exakter Velocity und Step-basiertes Slide statt beliebigem Microtiming. Nativer Import verwendet gewählte Velocity-Schwelle und Überlappungsregeln. Slides auf gleicher Tonhöhe können nach einem Roundtrip zu Ties werden. Das sind dokumentierte verlustbehaftete Konvertierungen, keine zufälligen Fehler.

### MUTATE erzeugt keine Änderung oder erreicht das Ziel nicht

- Eine vollständig gesperrte Maske erlaubt keinen Operator.
- Ein enger Step-Bereich/eine Schichtsperre kann das Ziel unmöglich machen.
- Eine Quelle mit wenig Pitch-/Rhythmusmaterial begrenzt brauchbare Operatoren.
- Lies erreichten und maximal erreichbaren Abstand, lockere Sperren/Bereich oder wähle ein kleineres Ziel.

Neuinterpretation und Fremd ignorieren Masken; verwende sie nicht bei striktem Erhaltungsbedarf.

### Derselbe Seed ergibt ein anderes Ergebnis

Reproduktion verlangt gleiche Quelle, Engine-Version, Abstand, Semantik, Swap-Modus und Masken. `KEEP` ändert die Quelle; derselbe Seed arbeitet danach auf einer neuen Baseline. Der TypeScript-Generator verwendet nicht den alten Python-Zufallsstrom.

### Es gibt keinen Knopf für ein leeres Pattern

Ein-Klick-Leerpattern ist nicht implementiert. Lade eine Quelle und verwende Fremd für begrenzte Generierung, wähle **B aus A anlegen** und lösche/bearbeite Steps manuell oder erzeuge die Quelle in einer DAW und importiere sie. Direkte Zellbearbeitung und Last Step 1–64 sind verfügbar.

## 7. Playback und Export

### Start ist deaktiviert

Prüfe bei A/B ein geladenes gültiges Pattern und bei jeder Quelle bestätigte `TB-3`-Identity. B ist nur aktiv, wenn ein Kandidat existiert. Im Diagnosemodus ist zusätzlich die ausdrückliche Hardware-Freigabe erforderlich. Im Normalmodus ist globaler Start selbst die bewusste sitzungsbezogene Anforderung.

### Start läuft, aber nichts ist zu hören

- Prüfe, ob die TB-3 ihre eigene Synth-Audioausgabe hörbar macht und die Lautstärke sicher eingestellt ist.
- Verwende am Instrument MIDI-Kanal 2.
- Die Quelle muss Noten enthalten, nicht nur Rests/Ties.
- Stoppe den internen TB-3-Sequencer, falls er mit dem Editor konkurriert.
- Vermeide bei gleichzeitiger DAW-Nutzung doppelte oder konkurrierende Notenpfade.

Der Editor sendet MIDI-Noten; er erzeugt kein Audio.

### Kandidat B spielt nicht

Erzeuge B mit MUTATE, Nuance Explorer oder **B aus A anlegen** und wähle anschließend `Pattern Lab · Kandidat B` in der globalen Transportzeile oder Tab. B muss vorher nicht gesichert werden. Der Wechsel erfolgt an der nächsten Loop-Grenze. Von TB-3 zu B wird die alte Quelle zuerst gestoppt; drücke danach erneut bewusst Start.

### Noten hängen oder Playback verhält sich unerwartet

Verwende **Panic**, danach Stop, trenne bei Bedarf USB und schließe die Anwendung. Panic zielt auf Note Off, CC123 und CC120, sofern eine bestätigte Verbindung Ausgabe erlaubt. Bewahre Diagnose auf. Nach Reconnect soll kein automatischer Neustart erfolgen; spiele dieselbe Sequenz während der Untersuchung nicht wiederholt manuell ab.

### Playback läuft beim Tabwechsel weiter

Das ist im aktuellen Build beabsichtigt. Verwende globales **Stop** oder **Panic** in der linken Navigation. Das Verstecken von Pattern Lab allein stoppt nicht.

### Playback-Tempo folgt nicht der DAW oder TB-3-Transport startet nicht

Mit Clock-Quelle Intern folgt Pattern Lab A/B dem BPM-Feld. Um einer DAW zu folgen: Clock-Quelle Extern (Device-Ansicht) und den Eingang des Taktgebers wählen; `kein Signal` heißt, dass dort kein `F8` ankommt, ein nicht zu öffnender Port gehört gerade einer anderen Anwendung. Für `TB-3 · interner Sequencer` am Instrument `MIDI Clock Source = AUTO` einstellen; ein gesendeter oder weitergeleiteter Start erscheint absichtlich als unbestätigt.

### Exportierte MIDI verwendet falschen Kanal oder anderes Slide-Verhalten

Der eingebettete SMF-Export verwendet Kanal 1 in der Datei; route/weise ihn in der DAW auf Kanal 2 der TB-3 um. Der Export enthält Slide-CC#102, natives Playback dagegen nur Note-On/Off-Legato-Überlappung. Das sind getrennte Ausgabepfade.

Der Export verwendet immer aktuelle Quelle, einen Loop und das TB-03/TB-3-Profil. Sichere den Kandidaten mit KEEP vor seinem Export.

## 8. DAW-Timeline und MIDI-Routing

Für einen DAW-Timeline-Workflow verwende den SMF-Export des Standalone-Editors. Route dieselben Noten nicht gleichzeitig über Standalone und DAW. Pattern Lab und seine nativen Datei-Workflows gehören zur Standalone-Anwendung.

## 9. Brauchbare Diagnose sammeln

Aus PowerShell starten:

```powershell
& ".\TB-3 Standalone Editor.exe" --diagnostics
```

Danach:

1. Reproduziere das Problem einmal mit möglichst wenigen Aktionen; vermeide unnötige Hardware-Writes.
2. Verwende **Export diagnostics** in Device.
3. Bewahre `capability-report.txt`, `session-log.txt`, genauen EXE-SHA-256 und Anwendungsdatenordner auf.
4. Notiere Windows-Version, TB-3-Verbindung, gewählte Ports, bestätigte Identity und letzte sichtbare Meldung.
5. Prüfe Logs vor öffentlichem Teilen auf lokale Pfade und Portnamen.

Der Diagnosemodus schreibt `session-log.txt` automatisch im Leerlauf und beim Schließen. Während aktivem Pattern-Playback oder im MIDI-Sendepfad wird das Log nicht geschrieben.

## 10. Build-spezifische Probleme

### `JUCE 9 is required`

Stelle JUCE 9.0.2 über den festen FetchContent-Pfad bereit oder setze `JUCE_DIR` auf ein gültiges JUCE-9-CMake-Paket. Für Offline-Builds aus dem Quellpaket `FETCHCONTENT_SOURCE_DIR_JUCE` und `FETCHCONTENT_FULLY_DISCONNECTED=ON` verwenden.

### Konfiguration meldet `TB3 Pattern Lab WebView2: OFF`

Setze `TB3_WEBVIEW2_PACKAGE_LOCATION` auf das **Elternverzeichnis**, das `Microsoft.Web.WebView2.1.0.3485.44` enthält — nicht auf den Repository-Stamm oder innere Paketdateien. Außerdem `TB3_PATTERN_LAB_WEBVIEW=ON` und Windows als Ziel sicherstellen.

### Paket-Eingaben sind unvollständig

Der öffentliche Checkout enthält absichtlich kein internes Paketskript. Verwende das manuelle Paketlayout in [BUILD.de.md](BUILD.de.md) und das abgenommene U2-Paket als Referenz. Ein erfolgreicher CMake-Build ist noch kein fertiges weiterverteilbares Paket: Laufzeit-DLLs, `PatternLab/`, Lizenzen, zugehöriger Quellcode und Prüfsummen müssen ebenfalls vorhanden sein.

### Die gebaute Anwendung meldet Source Commit `unknown`

Außerhalb eines Git-Checkouts kann CMake den Commit nicht einbetten. Vergleiche stattdessen Quellarchivnamen/-hashes und `RELEASE_INFO.txt`; `unknown` allein beweist keinen Unterschied.

Genaue Befehle und Ausgabepfade stehen in [BUILD.de.md](BUILD.de.md). Veröffentlichungsblocker stehen in [RELEASE_CHECKLIST.de.md](RELEASE_CHECKLIST.de.md).
