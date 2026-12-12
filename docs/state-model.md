# State-Modell

Jeder registrierte Parameter beginnt als `UNKNOWN` und besitzt dann ausdrücklich keinen Zahlenwert.

`ParameterState` hält getrennt:

- `workingValue`: aktuell in der Oberfläche verwendeter Wert;
- `observedDeviceValue`: zuletzt tatsächlich vom Gerät empfangener Wert;
- `intendedValue`: noch nicht verifiziertes oder nach Konflikt erneut sendbares Soll;
- `presetReferenceValue`: Basis für Dirty-Vergleich;
- Source, Confidence, konkrete Provenance, Scope der letzten Gerätebeobachtung, Protocol, Dirty, Pending, Conflict, Zeit und fünf History-Einträge.

Die Achsen sind absichtlich orthogonal:

- `Confidence`: `UNKNOWN`, `WRITTEN`, `OBSERVED` oder `ASSUMED` beschreibt, was über den aktuellen Working-Wert bekannt ist.
- `Provenance`: `DEVICE_CC`, `DEVICE_DT1`, `EDITOR_CC`, `EDITOR_DT1`, `PRESET`, `HOST` oder `UNKNOWN` beschreibt die konkrete Herkunft des letzten Wertübergangs.
- `observedDeviceScope`: `LIVE` qualifiziert einen tatsächlich eingegangenen Geräte-CC; `STORED` qualifiziert einen per DT1 empfangenen lesbaren Blockwert. `NONE` ist keine Gerätebeobachtung.

`observedDeviceProvenance` und `observedDeviceScope` gehören zum erhaltenen `observedDeviceValue`; `intendedProvenance` gehört zum gleichzeitig erhaltbaren `intendedValue`. Damit bleiben im Konflikt nicht nur Soll A und Hardwarewert B, sondern auch deren jeweilige Herkunft direkt rekonstruierbar. Ein nachfolgender Editor-Write darf den letzten Hardwarebefund nicht löschen, macht den neuen Working-Wert aber ausschließlich `WRITTEN`.

## Übergänge

- Preset Load → Working/Intended, `PRESET + ASSUMED`, kein MIDI.
- lokale Bedienung verbunden → Send, `EDITOR_CC` oder `EDITOR_DT1` + `WRITTEN`.
- lokale Bedienung getrennt → `ASSUMED + pending`, kein Send.
- tatsächlich eingehender gemappter CC → `DEVICE_CC + OBSERVED/LIVE`; er wird neutral als Geräte-CC behandelt, nicht als bewiesene manuelle Reglerbewegung.
- passende DT1-Read-Verifikation eines lesbaren Stored-Endpoints → `DEVICE_DT1 + OBSERVED/STORED`, Intended wird gelöscht.
- abweichende Verifikation A→B → Working/Observed=B, Intended=A bleibt, Conflict=true.
- erfolgreicher Send ohne Geräteantwort → bleibt `WRITTEN`; insbesondere erzeugt fehlendes CC-Echo niemals `OBSERVED`.
- Disconnect → Werte, Herkunft und letzter beobachteter Wert bleiben erhalten, Confidence wird `ASSUMED`; lokale Änderungen bleiben Pending.

Bei EFX 1 kann ein weiterer Live-Edit eintreffen, während ein Verify-RQ1 läuft. Die Antwort auf diese ältere Anfrage aktualisiert weder den Parameterzustand noch den gespeicherten Block. Die geplante Verifikation nach dem letzten Write entscheidet über `OBSERVED` oder einen Konflikt. Meldet sie einen anderen Wert, bleibt der Gerätewert sichtbar und der Tooltip am Regler nennt Sollwert und Gerätewert. Orange kennzeichnet dabei den Konflikt. Türkis kennzeichnet einen beobachteten Wert.

Für EFX 1 Tremolo Level bestätigt der separate Referenzdump die Beobachtung. Der Wert aus dem offiziellen Slot 9 liefert für Tremolo keine Gerätebeobachtung. Vollständiges Receive wartet auf beide Antworten und speichert den bestätigten Wert konsistent in den logischen Daten und im Patch-Block. Der Rohdaten-Cache behält die tatsächliche offizielle Antwort für den byteweisen Vergleich. Nach Reconnect wird der Referenzwert neu gelesen. Ein jüngerer Edit macht einen bereits laufenden Referenz-Readback überholt.
- Reconnect → nur Reads; Pending wird niemals automatisch gesendet.

Controller-RQ1/DT1-Antworten werden nicht in den State übernommen, weil ihre semantische Lesbarkeit real widerlegt wurde. Die formale Antwortpräsenz bleibt separat im Capability Report dokumentiert.

Die globale Sync-Pill priorisiert Disconnect/Transferfehler/Konflikt/Busy und zeigt `Synchron` nur ohne Unknown. Nicht rücklesbare, selbst geschriebene Performance-Werte werden als Written erhalten.

RE-Parameter verwenden denselben `StateStore` und dieselbe Trust-/Confidence-Semantik. Das Extended Gate ändert keine vorhandene Confidence und erhebt insbesondere `WRITTEN` nie zu `OBSERVED`. Bei deaktivierter Extended Layer werden eingehende RE-Werte nicht übernommen und Extended-Patchwerte nicht geladen. Ein späteres Abschalten darf lokal vorhandene Werte behalten, blendet sie aber aus und sperrt Reads, Writes und Patch-Anwendung; es löst selbst keine Hardwareaktion aus.

## UX-002 · Doppelte Presetnamen

**Ursache (Datenpfad, v0.3.0).** Der gemeldete zweite Eintrag mit gleichem Namen, aber anderen Effektzuständen (u. a. EFX1 Bypass statt Tremolo) entsteht ohne Dateifehler aus drei korrekten Einzelschritten:

1. `Load locally` (`MainComponent::loadPatch` → `Tb3Engine::loadPreset` → `StateStore::setFromPreset`) setzt nur den Arbeitsstand auf die Preset-Werte (ASSUMED, Referenz = Preset) und den Patch-Namen in der oberen Leiste. Es wird kein MIDI gesendet; die TB-3 spielt weiter ihren bisherigen Sound.
2. `Receive` startet `startInitialRead`. Jede DT1-Antwort läuft durch `StateStore::observe`, das `workingValue` durch den Gerätewert ersetzt. Danach enthält der Arbeitsstand den Hardware-Sound.
3. `ReceiveFlow::poll` speicherte per `PatchLibrary::create` eine neue Datei (neue ID, kein Überschreiben) unter `patchName_` – also unter dem Namen des zuvor nur lokal geladenen Presets. Die Arbeitsreferenz zeigte weiterhin auf das alte Preset; ein folgendes `Save` hätte nach Bestätigung das alte Preset mit dem Hardware-Sound ersetzt.

Der Hardware-Nachweis ist für die Ursache nicht nötig: Der hardwarefreie Test `ux002ReceiveAfterLocalLoadKeepsPresetsApart` (`tb3_ui_tests`) und `ux001ux002PresetWorkflow` (`tb3_main_component_tests`, echte `MainComponent` mit simuliertem TB-3-Speicher) bilden Load → Receive → Save nach und prüfen den Arbeitswert vor und nach dem Read.

**Korrektur.**

- Receive übernimmt nur den Hardware-Sound in den Editor und schreibt keine Datei. Erst `Save` oder `Save As` legt ein Library-Preset an.
- Der empfangene Arbeitsstand erhält den Namensvorschlag `TB-3 Receive <Datum Uhrzeit>` (eindeutig gegen die Library, sonst ` (2)`, ` (3)` …) und das gelesene EFFECT-Ziel (`adoptObservedEffectAssignment`; ohne Lesung keines, nie das Ziel des zuvor geladenen Presets). Der Name des geladenen Presets wird nicht verwendet.
- Receive löst die Arbeitsreferenz vom zuvor geladenen Preset. `Save` geht deshalb in den `Save As`-Pfad und legt ein neues Preset an; erst danach ist dieses neue Preset Vergleichsbasis (`adoptSavedReference`) und Ziel weiterer `Save`. Andere Preset-Dateien bleiben bytegleich.
- Bis zum Speichern gilt der empfangene Sound als ungespeichert: Dirty-Punkt sichtbar, Load und ein weiteres Receive fragen vor dem Ersetzen.
- Ersetzt Load einen Arbeitsstand mit ungespeicherten Änderungen, fragt der Editor vorher (`MainComponent::workingStateUnsaved`, dieselbe Regel wie der Dirty-Punkt). Receive fragt nur bei lokalen Änderungen oder einem noch nicht gespeicherten Receive (`localChangesUnsaved`, Korrektur nach der Abnahme vom 12.12.2026, siehe unten). Abbrechen ändert weder Arbeitsstand noch Gerät.
- `PatchLibrary::create` setzt `createdAt`/`modifiedAt` (UTC), falls leer. Die Library-Liste zeigt bei gleichem Namen Herkunft, Erstelldatum und ID-Ende. `Save As` unter einem vorhandenen Namen verlangt eine Bestätigung. IDs, Replace mit Papierkorb-Sicherung, Restore und Recovery bleiben unverändert.

**Hardware-Abnahme vom 12.12.2026 (Build `ebcb303`) · fehlgeschlagen, Ursachen.** Ausgewertet wurden `session-log.txt` und `capability-report.txt` der Sitzung. Der TB-3-Sequencer lief durchgehend: `FA` um 20:47:12, `FC` um 21:02:16, dazwischen bei jedem Step `Pattern Accent`/`Pattern Slide` (CC 103/102).

- *Transfer 9/15 (20:52:00, 20:52:13, 20:52:59, 20:55:00).* Das um 20:49 gespeicherte Preset enthielt neben den vier Blöcken elf Performance-Werte, darunter `pattern-accent` und `pattern-slide`. Gesendet wurden die vier Blöcke und Accent, Cutoff, Effect, Env Mod X/Y (9). `Tb3Engine::sendParameter` lehnte `pattern-accent` ab (Geräteausgabe, Host→Gerät nicht verfügbar), `sendToDevice` brach deshalb ab. Resonance, Scatter und Tuning blieben ungesendet, es startete keine Rücklesung (`Verify pending`) und keine EFFECT-Wiederherstellung. Der Transfer des älteren Presets um 20:54:44 enthielt keine Pattern-Werte und lief mit 39/39 vollständig.
- *„EFFECT-Ziel bestätigt“ trotz Abbruch.* `loadEffectTargetText` verglich das Preset-Ziel `0x45` mit einer früheren Lesung (Receive 20:47:55) und meldete „bestätigt“, obwohl nichts übertragen war. Eine abweichende Ausgangszuordnung kam in der Sitzung nicht vor (alle Lesungen `04 05`); die Wiederherstellung war daher nicht belegt. Zudem übersprang die Wiederherstellung nach einem vollständigen Transfer den Write, wenn eine ältere Lesung bereits passte; ein inzwischen am Gerät gewählter anderer Sound blieb so unbemerkt.
- *Dirty-Rückfrage bei Schritt 07.* `workingStateUnsaved` zählte jeden vom Gerät beobachteten Unterschied zum Preset, auch die wechselnden Pattern-CCs des Sequencers und die in Schritt 06 vorgesehene Drehung am EFFECT-Regler. Receive liest diese Gerätezustände ohnehin neu ein; verloren geht dabei nichts.
- *Replace-Dialog bei Schritt 09.* Zwischen Receive (20:53:45) und dem Save stehen im Log zwei ausgeführte Loads: 20:54:42 ein älteres Preset (mit Transfer) und 20:54:58 erneut `TB-3 Receive 2026-12-12 20:47` (Transfer 20:55:00). Ein Load macht das geladene Preset zum Ziel von `Save`; der Replace-Dialog für das Preset von 20:47 folgt daraus. Im Code setzen nur Load, Save, Umbenennen und Recovery dieses Ziel; Receive und ein abgebrochenes Load setzen es nicht. Weder die Antworten auf die Rückfragen noch Save standen im Log, darum blieb offen, ob in Schritt 08 bewusst „Verwerfen und laden“ gewählt wurde. Die Library enthält aus der Sitzung nur die Datei von 20:49; der Replace wurde also nicht ausgeführt.
- *Unterschiedliche Hardware-Datenblöcke.* 20:46:06 ist der Verbindungs-Read vor der Soundwahl (Schritt 1). Zwischen 20:47:55 und 20:53:45 unterscheiden sich EFX 2 (Editor-Edits 20:48:10–20:48:53, vor dem Speichern), Decay (`7F`→`23`) und Distortion Drive (`1E`→`5A`). Drive ist das EFFECT-Ziel `0x45`; die Regelbewegungen am Gerät erscheinen im Log als CC 17. Die Unterschiede sind Gerätezustände, kein Lesefehler.

**Korrektur.**

- `protocol::deviceOutputOnly` kennzeichnet Werte, die die TB-3 nur meldet (Pattern Slide/Accent). Sie werden nicht mehr in neue Presets übernommen, ein Transfer überspringt sie mit Log-Eintrag statt abzubrechen, und sie zählen nie als ungespeicherte Änderung. Ältere Dateien mit diesen Werten bleiben lesbar und übertragbar.
- Ein unvollständiger Transfer meldet `EFFECT-Ziel NICHT übertragen (Transfer unvollständig)`. Nach einem vollständigen Transfer wird die Zuordnung immer frisch gelesen; „bestätigt“ gilt erst nach dieser Lesung oder dem verifizierten Write.
- Receive fragt nur noch bei lokalen Änderungen oder einem noch nicht gespeicherten Receive (`localChangesUnsaved`). Load fragt weiterhin bei jedem ungespeicherten Unterschied, auch bei Reglerbewegungen am Gerät.
- Receive-Ergebnis, Load (bestätigt/abgebrochen) und Save (neu/ersetzt/abgebrochen) stehen als `Workflow:`-Zeilen im Session-Log, einschließlich des Presets, auf das sich `Save` danach bezieht.
- Der Diagnose-Export zeigt den vollständigen Zielordner in einem markier- und kopierbaren Feld und bietet `Pfad kopieren` und `Ordner öffnen`.

**Sollzustand und Hardwarezustand.** Load setzt den Sollzustand (ASSUMED). Ohne freigegebenen Transfer meldet die Statuszeile `TB-3 unverändert`. Erst ein bestätigter Transfer schreibt (`WRITTEN`); erst die Rücklesung macht Werte `OBSERVED`. Ein Reconnect liest nur und sendet nie automatisch.
