# U2 – gemeinsame manuelle Abnahme

Ziel: kompakter Funktions- und Sicherheitscheck des Standalone-Kandidaten. Keine vollständige erneute G1–G3-Abnahme.

## Vorbereitung

- Gesamten Paketordner entpacken und `TB-3 Standalone Editor.exe` starten.
- Für reine Editor-/Persistenzprüfung ist keine TB-3 nötig.
- Für Transportprüfung TB-3 direkt per USB verbinden, im Device-Tab verbinden und bestätigte Identity abwarten.
- Für den internen TB-3-Sequencer am Gerät **MIDI Clock Source = AUTO** einstellen. Der Standalone ist dann der einzige Clock-Master und sendet das Tempo des globalen Pattern-Lab-Transports mit 24 PPQN. `INTERNAL` ist für diesen Ablauf nicht geeignet.
- Keine Pattern-Speicherfunktion an der TB-3 auslösen. Der Editor enthält dafür keinen Schreibpfad.

## Editor, History und Persistenz

- [ ] A: Gate-Zelle durch Note/Tie/Rest schalten; Pitch durch Klick in die Notenfläche und Pitch ± ändern; Oktave ±, Accent und Slide am selben Step prüfen.
- [ ] B über „B aus A anlegen“ oder MUTATE erzeugen und dieselben Bearbeitungen unabhängig von A durchführen.
- [ ] Rotate links/rechts, Transpose ± und Last Step an A und B prüfen; Vergrößern erhält vorhandene Werte, Verkleinern ist sichtbar und undo-bar.
- [ ] Ungültige Länge sowie Pitch-/Oktavgrenzen: verständliche Fehlermeldung, keine stille Begrenzung und kein Datenverlust.
- [ ] Layer-Lock setzen: manuelle Bearbeitung bleibt möglich; MUTATE verändert die gesperrte Schicht nicht automatisch.
- [ ] A editieren, danach MUTATE: die bearbeitete Quelle ist die Generierungsbasis. B editieren: D, Layer-Distanzen und Material-D aktualisieren sich.
- [ ] Undo/Redo A und Undo/Redo B unabhängig prüfen; Generierungsverlauf und Verzweigungen bleiben sichtbar.
- [ ] KEEP und Verwerfen prüfen; Bereichsauswahl, Salienz, Baseline, Nuance Explorer und Nachbarschaftsauswahl bleiben funktionsfähig.
- [ ] Bei ausgewähltem A einen veränderten B-Kandidaten speichern lassen, WebView im Diagnosemodus neu aufbauen und App neu starten: A und B einschließlich manueller Werte sind wiederhergestellt.
- [ ] Neuinterpretation erscheint ohne Wortumbruch; bei Full/Compact/Mini und jeder Section gibt es keinen horizontalen Überlauf. U1-Regler, Effects-Gruppen und Sound Section bleiben unverändert.

## Globaler Transport und MIDI-Sicherheit

- [ ] Quelle A wählen, global Start: Status zeigt eindeutig A und läuft. Während der Wiedergabe Sound- und Effect-Parameter ändern; kein Section-Wechsel stoppt oder startet die Wiedergabe.
- [ ] Während A läuft B wählen: Übergang an der nächsten Loop-Grenze, kein paralleles Abspielen und keine hängende Note.
- [ ] Global Stop aus Pattern Lab, Sound und Effects: kontrollierte Wiedergabe endet, Status zeigt Start/bereit; Panic bleibt separat und sendet All Notes Off/All Sound Off.
- [ ] TB-3 internen Sequencer auswählen und global Start: genau ein kontrollierter Start des bereits auf der TB-3 gewählten Patterns; der Editor schreibt weder Noten noch Pattern-Speicher.
- [ ] Bei `AUTO`: nach Start läuft der interne Sequencer im Tempo des globalen Pattern-Lab-Transports; ein geändertes Transporttempo wird ohne festen 130-BPM-Wert übernommen. Während Pattern-Lab-A/B-Wiedergabe entsteht keine zusätzliche Clock.
- [ ] TB-3 global Stop: interner Sequencer stoppt, keine Noten bleiben hängen. Kein automatischer Neustart nach Section- oder Quellenwechsel.
- [ ] TB-3 ↔ A/B: der alte Lauf wird zuerst gestoppt; neuer Start erst nach erneutem bewusstem Klick. Kein doppelter Sequencer und keine doppelte Clock.
- [ ] Verbindung während jeder Quelle trennen und wieder verbinden: kein Replay und kein automatischer Neustart; kontrollierte Noten werden beim regulären Stop/Shutdown aufgeräumt.

## U2-FIX2 – finale Nachabnahme und Standalone-Abschluss

**STANDALONE U1/U2: FUNCTIONAL ACCEPTANCE PASS**

U1 und U2 sind funktional abgeschlossen. Die finale manuelle Nachabnahme U2-FIX2 fand am 26.11.2026 mit dem Release-Build aus Commit `3de45babe949c77eedd865426b9ebec344a2a4e7` statt. Hardwarekonfiguration: Roland TB-3 über USB, MIDI Clock Source `AUTO`.

| Prüfung | Ergebnis |
|---|---|
| FIX2.01 Hardware-Start und Stop | **PASS** |
| FIX2.02 Live-Temposteuerung | **PASS** |
| FIX2.03 Hardware-/Software-Sequencer-Wechsel | **PASS** |
| FIX2.04 Stop, Panic und Disconnect/Reconnect | **PASS** |
| FIX2.05 Logkontrolle | **PASS im protokollierten Umfang** |

Damit sind alle drei bisherigen U2-Befunde behoben:

- inkonsistente Wiedergabeauswahl nach KEEP und Verwerfen;
- fehlender Start des internen TB-3-Sequencers;
- veralteter Hardware-Playback-Freigabedialog.

### Diagnosebelege

Die Auswertung der intern archivierten, unveränderten finalen Exporte und der vorangegangenen Transportdiagnose bestätigt:

- Build `3de45babe949` im Capability-Report;
- sechsmal MIDI Start `FA` und sechsmal MIDI Stop `FC`;
- tatsächlich eingehende Pattern-Noten sowie Accent-/Slide-Nachrichten während Hardware-Playback;
- 75 ausgehende Pattern Note On und 75 Note Off;
- Panic einschließlich All Sound Off;
- erfolgreichen Disconnect/Reconnect;
- keine protokollierten MIDI-Fehler oder Timeouts.

Ausgehende `F8`-Ticks sind im Session-Log nicht einzeln nachweisbar. Die funktionale Clock-Abnahme beruht daher auf der manuellen Hardwareprüfung und den bestandenen Softwaretests, nicht auf einer angeblichen vollständigen Rohaufzeichnung der ausgehenden Clock.

Der Capability-Report enthält **0 in dieser Session neu vermessene Einträge** und **34 historische AVAILABLE-Einträge**. Diese historischen Messungen wurden mit diesem Build nicht erneut durchgeführt und werden nicht als neue Capability-Messungen dargestellt.

Die Transportdiagnose vor dem finalen Stand belegte: Variante 1 (`FA` ohne `F8`, TB-3 auf `AUTO`) **FAIL**; Variante 2 (`FA`, anschließend `F8` mit 24 PPQN bei 130 BPM, TB-3 auf `AUTO`) **PASS**. MIDI Stop über den Standalone nach physischem Start **PASS**. Variante 3 wurde nicht benötigt und bleibt **UNTESTED**. KEEP und Verwerfen, gestoppt und während Playback, waren bereits auf `511dcfb` **PASS**.

Das abgenommene Paket `TB3-Standalone-Editor-0.1.0-3de45ba.zip` bleibt unverändert. Sein SHA-256 ist `460247bdb1d6136c6f7d65f73dbeb1af0314156230da2bddcb30b418af5a9a24`; der ZIP-Test und alle 23 internen Prüfsummen sind bestanden. Das Pattern-Lab-Bundle stammt von Generator-Commit `bfa4897b68017b1eb8b10f898057428999686ba3`.

Die bekannte Titelleisten-Verzögerung bleibt ein **nicht abnahmeblockierender offener Punkt**. Sie ändert am funktionalen Abschlussstatus nichts.
