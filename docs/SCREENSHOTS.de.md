# Screenshot-Bestand und Shotlist

[English](SCREENSHOTS.md) | **Deutsch**

Alle Bilder in `docs/screenshots/` sind echte Anwendungsaufnahmen aus den im Repository dokumentierten Layout-Nachweisen. Es werden keine Oberflächenmodelle oder synthetischen Screenshots verwendet.

## Enthaltene Bilder

| Datei | Ansicht und Quelle | Stand/Einschränkung |
|---|---|---|
| [performance-normal-e756039.png](screenshots/performance-normal-e756039.png) | Performance, Normalmodus, 1600×759, S2-Commit `e756039`; aus `artifacts/S2/final/e756039/layout-normal/view-0/requested-1600.png` | **Historisches S2.** Abgenommenes U2 ergänzt globale Transportzeile und überarbeitete Controls. Offline-Werte unbekannt; durch abgenommenes U2-Bild ersetzen. |
| [performance-mini-e756039.png](screenshots/performance-mini-e756039.png) | Performance/Mini-Navigation, Normalmodus, 900×759, gleiche Quelle/gleicher Commit | **Historisches S2.** Durch aktuelles U2-Mini mit `GO/ST` und `PN` ersetzen. |
| [pattern-lab-diagnostics-3c6e193.png](screenshots/pattern-lab-diagnostics-3c6e193.png) | Pattern-Lab-Start, Diagnosebuild `3c6e193`, 1700×699; aus `artifacts/G3/a2/3c6e193/layout-pattern-lab-final/requested-1700.png` | **Historisch.** Inspector, lokale Panic-/Reload-Knöpfe, Hardware-Freigabecheckbox und doppelte WebView-Transportsteuerung entsprechen nicht dem aktuellen Normalmodus. Vor Release ersetzen. |

Ältere private VST3-Nachweisbilder sind nicht im öffentlichen Repository enthalten und werden nicht in der README verwendet.

## Regeln für Ersatzaufnahmen

- Exakten Release-Kandidaten verwenden und Commit/EXE-SHA-256 im Evidenzvermerk festhalten.
- Für Full-Layout möglichst 1600×900 äußere Fenstergröße und für Mini-Beispiele 900×900; Skalierung innerhalb einer Serie einheitlich halten.
- Für Benutzerbilder Normalmodus verwenden, sofern der Abschnitt nicht ausdrücklich Diagnose erklärt.
- Aussagekräftige, weiterverteilbare Beispieldaten laden. Keine privaten Patch-Namen, Benutzerordner, Portkennungen oder anderen persönlichen/lokalen Informationen ohne ausdrückliche Freigabe zeigen.
- `–` nur zeigen, wenn unbekannte Werte erklärt werden. Funktionsbilder sollten normalerweise abgeschlossenes Lesen und reale Werte zeigen.
- PNG, beschreibende kleingeschriebene Dateinamen und relative Markdown-Links verwenden. Kein Evidenzbild so überschreiben, dass ein anderer Commit vorgetäuscht wird; Ersatz hinzufügen und Bildunterschriften aktualisieren.
- Ursprüngliche Abnahmebilder unter `artifacts/` unverändert lassen. Die kuratierten Dateien hier sind Präsentationskopien.

## Vor der öffentlichen Veröffentlichung erforderlich

Priorität 1 wird für eine vollständige benutzerorientierte Release-Seite benötigt. Priorität 2 vervollständigt das Nachschlagewerk.

| Priorität | Vorgeschlagener Dateiname | Genaue Ansicht und gewünschter Bildinhalt |
|---:|---|---|
| 1 | `performance-connected.png` | Aktuelles normales Performance nach bestätigter Identity und vollständigem Read; sinnvolle Werte, Trust-Linien und bestätigter `TB-3`-Chip. |
| 1 | `pattern-lab-variant.png` | Abgenommenes U2-Normal-Pattern-Lab mit weiterverteilbarer 16-Step-Quelle A, erzeugtem Kandidaten B, Diff-Markierung, Distanzbalken, direkten Editor-Controls, Zonen-/Seed-Reglern und globalem (nicht doppeltem) Transport. Ersetzt das historische Diagnosebild. |
| 1 | `global-transport.png` | Globale Transportzeile mit Quellenselektor TB-3/A/B und für TB-3-intern wahrheitsgemäßem `START GESENDET · UNBESTÄTIGT`; Kontext aus Pattern Lab. |
| 1 | `sound.png` | Aktuelle Sound-Ansicht mit vom Gerät gelesenen offiziellen Oszillator-/Mixer-/Decay-/Volume-Werten. |
| 1 | `effects-dynamic.png` | Aktuelle Effects-Ansicht mit gewähltem Effekt wie Delay oder EQ, umbenannten dynamischen Slots und gültigen Bereichen. |
| 1 | `library-compare.png` | Library mit nicht privatem Patch, Tags/Favorite, Complete-/Partial-Label und aussagekräftigem Patch-/Working-/Trust-Vergleich. |
| 1 | `device-connected.png` | Normale Device-Ansicht mit freigegebenen Beispiel-Portnamen, bestätigter Identity, abgeschlossenem Read und ausgeschalteter Extended Layer. |
| 2 | `pattern-lab-masks.png` | Quelle mit Schichtsperre und ausgewählten Steps 13–16 sowie Zielabstands-/Maskenrückmeldung. |
| 2 | `pattern-lab-neuinterpretation.png` | Neuinterpretation gewählt und Schichttausch-Selektor geöffnet oder klar sichtbar; experimenteller Hinweis sichtbar. |
| 2 | `pattern-lab-fremd.png` | Fremd-Ergebnis mit DNA-begrenzter Generierung und Experimenthinweis; keine musikalische Validierung behaupten. |
| 2 | `pattern-lab-history.png` | Mehrere gesicherte Knoten, Undo/Redo, ein Zweig und Operator-Protokoll. |
| 2 | `pattern-lab-import-assumptions.png` | Importierte MIDI mit geöffneten Importannahmen; weiterverteilbarer Clip und kein lokaler Pfad. |
| 2 | `extended-layer.png` | Sound mit Extended-Warnung/aktivem Zustand, Sicherheitspanel und manuell gelesenen LFO-/VCF-Werten. Read-only versus schreibbarem Retrigger klar zeigen. |
| 2 | `pattern-lab-mini.png` | Aktuelles Mini Pattern Lab mit umbrechender nativer Toolbar und benutzbarem Inhalt im kleinsten Layout. |
| 2 | `diagnostics.png` | Ausdrücklich nur Diagnose: Inspector/MIDI Monitor/Capability-Ansicht, als `--diagnostics` beschriftet; Pfade und Rohdaten bereinigen. |
| 3 | `receive-complete.png` | Abschlussdialog nach erfolgreichem Receive mit unbedenklichem Beispiel-Patch-Namen und ohne privaten Pfad. |
| 3 | `recovery-conflict.png` | Trust-Konflikt/Reconnect-Vergleich mit erhaltener Absicht, ohne automatischen Write zu suggerieren. |

## Abschließende Sichtprüfung

Nach dem Ersetzen alle README-/Handbuch-Links auf GitHub prüfen, sicherstellen, dass kein historisches Bild als aktuell erscheint, und sichtbare Bezeichnungen mit dem finalen Build vergleichen. Die Shotlist nicht allein wegen vorhandener Platzhalterdateien als erledigt markieren.
