# Technische Altlasten nach UX-007

Stand: 29.12.2026. Diese Punkte sind festgehalten, aber nicht begonnen. Keiner davon blockiert den Abschluss von UX-007.

## Generator-Repository

| Nr. | Altlast | Auswirkung | Beim Beheben beachten |
|---|---|---|---|
| G-1 | `npm audit` meldet 11 Schwachstellen in Entwicklungsabhängigkeiten (1 kritisch in `vite`, 3 hoch, 7 mittel) | Betrifft Build- und Testwerkzeuge; Laufzeitabhängigkeiten ohne Befund | Ein Update kann die Bundle-Bytes ändern: Bundle neu bauen, Hashes in `BUNDLE.md` und Bundle-Tests nachziehen |
| G-2 | `actions/checkout@v4`, `actions/setup-node@v4` und `actions/setup-python@v5` zielen auf das veraltete Node.js 20; GitHub führt sie zwangsweise mit Node.js 24 aus | Derzeit nur Warnungen, beide Jobs bestehen | Auf neuere Hauptversionen heben; Workflow-Änderungen vor dem ersten Push prüfen lassen |
| G-3 | Node.js ist im Workflow fest auf 22.18.0 gesetzt | Sicherheitsupdates kommen nicht automatisch | Version bewusst anheben und Byte-Identität des Bundles erneut prüfen |
| G-4 | `scripts/setup` startet unter Linux `setup.ps1`, wenn `pwsh` vorhanden ist; dort wird `npm.cmd` aufgerufen | Dürfte unter Linux fehlschlagen (aus dem Code abgelesen, nicht getestet); der Workflow nutzt stattdessen direkt `npm ci` | Aufruf plattformabhängig machen |
| G-5 | Der Workflow vergleicht das Bundle nicht mit den Hashes in `BUNDLE.md` | Eine Abweichung fällt nur bei manueller Prüfung auf | – |
| G-6 | Archivbranch `claude/i1-bridge` enthält mit `8d96b7b` einen Commit, der weder in `main` noch auf GitHub liegt | Nur lokal vorhanden; für das Bundle nicht benötigt | Vor einer Löschung entscheiden, ob er gesichert wird |

## Editor-Repository

| Nr. | Altlast | Auswirkung |
|---|---|---|
| E-1 | Kein CI-Workflow im Repository | CTest und Builds laufen nur lokal |
| E-2 | `tools/test_pattern_lab_bpm_browser.mjs` ist nicht Teil von CTest | Der Browsertest des BPM-Felds muss von Hand gestartet werden |

## Nicht geprüfte Fälle an der Hardware

- UX-007 zusammen mit der Presetverwaltung (UX-001/UX-002): Der gemergte Stand ist automatisiert getestet, die Hardware-Abnahme lief auf Build `ef31807bb86d` ohne diese Kombination.
- Gemeinsame Nutzung eines Clock-Ports mit anderen Anwendungen (Traktor, Bitwig).
- Ob ein Neuanschluss der TB-3 allein den Clock-Eingang verstummen ließ (F-01), ist nicht belegt; die Korrektur deckt den Fall ab.
- Reaktion der TB-3 auf weitergeleitetes `FB` (Continue).
