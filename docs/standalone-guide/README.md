# Standalone-Anleitung pflegen

Die Offline-Ausgabe liegt in [TB-3-Standalone-Guide.html](../TB-3-Standalone-Guide.html). Lade die Rohdatei herunter und öffne sie im Browser. Dieselben Arbeitsschritte und Hinweise stehen in den generierten Markdown-Handbüchern für [Deutsch](../USER_GUIDE.de.md), [Englisch](../USER_GUIDE.md) und [Französisch](../USER_GUIDE.fr.md).

## Texte bearbeiten

- **de.md, en.md, fr.md** enthalten UI-Texte, Kategorien und die aufgabenorientierte Anleitung. Ein Vorgang beginnt mit seiner stabilen ID als zweite Überschrift. Die Pflichtfelder sind title, summary und steps. Eine Zeile pro Schritt, nummeriert ab 1. notes und visuals nehmen Aufzählungszeilen auf. search nimmt zusätzliche Begriffe als Text oder Aufzählung auf.
- **reference.de.md, reference.en.md, reference.fr.md** enthalten die vertiefenden Handbuchkapitel. Die Kapitelnummern verbinden diese Abschnitte mit den Vorgängen. Markdown-Links sind relativ zum generierten Handbuch in docs. Die HTML-Details zeigen die verlinkten Begriffe als Text und bleiben offline nutzbar.
- **FEATURES, TROUBLESHOOTING, Protokoll- und Build-Dokumentation** bleiben eigenständige Referenzen. Halte in der Anleitung die Bedienfolge und ihre Voraussetzungen fest. Wertebereiche, Implementierungsdetails und Build-Anweisungen gehören in die bestehenden Fachreferenzen.

Bearbeite die Quellen und generiere alle vier Ausgaben gemeinsam. Gib in allen Sprachen dieselben Aufgaben und dieselbe Schrittfolge an. Bei optionalen Hinweisen oder Bildtexten muss die Anzahl zwischen den drei Sprachen übereinstimmen. Andere Suchbegriffe pro Sprache sind sinnvoll. Schreibweisen auf den Schaltflächen bleiben wie in der App.

Die niedergelegten Abschnitte der bisherigen deutschen und englischen Handbücher bleiben samt Kapiteln, Links und Ankern erhalten. Sie stehen im Markdown nach der Aufgabenübersicht. Im HTML sind sie pro Vorgang aufklappbar.

## Vorgang und Markierungen ergänzen

Die gemeinsame Struktur steht in [structure.json](../../tools/standalone-guide/structure.json). Jede Operation hat eine id, eine Kategorie cat, eine geordnete Liste der Bild-IDs unter visuals und eine Liste controls in Schrittreihenfolge. Ein null-Eintrag bedeutet, dass es zu diesem Schritt keine Bildmarkierung gibt. manual enthält die passenden Kapitelnummern, durch Leerzeichen getrennt. quick enthält die IDs der Schnellnavigation.

Für eine Aufnahme:

1. Lege das Original-PNG in tools/standalone-guide/assets ab. Ergänze bei assets Dateipfad, Pixelbreite, Pixelhöhe, SHA-256 und vollständigen Aufnahmecommit. Nutze lossless PNG und synthetische Daten für öffentlich vorgesehene Aufnahmen.
2. Übernimm die benötigten Einträge aus dem Aufnahmemanifest in [manifest-coordinates.json](../../tools/standalone-guide/manifest-coordinates.json). Die Einträge sind pro Bild und Sequenznummer adressiert und enthalten name sowie bounds mit x, y, width, height in Originalpixeln. Exportiere nur die verwendeten Zeilen und lasse lokale Pfade sowie unveröffentlichte Nutzerdaten weg.
3. Ergänze einen Control-Eintrag mit asset und element (Sequenznummer). Trage seinen Schlüssel beim passenden Schritt ein und das Bild in visuals desselben Vorgangs. Der Build übernimmt die Koordinaten automatisch und prüft, dass jede Markierung vollständig im sichtbaren Bereich liegt.
4. Bei einer älteren Aufnahme kann crop den unveränderten Ausschnitt als [x, y, Breite, Höhe] in Originalpixeln angeben. Das Originalbild bleibt bytegleich. Verwende für die neue Bedienfolge eine echte Aufnahme des aktuellen Builds und setze pendingVisual, falls eine erforderliche Abbildung fehlt.

Die CSS-, HTML- und JavaScript-Vorlagen liegen unter [tools/standalone-guide](../../tools/standalone-guide). Farben, Layout, Markierungskonzept und Markdown-Schema stammen aus dem Frontpanel Guide von Andy Post und wurden für mehrere Standalone-Ansichten, Ausschnitte und die gemeinsame Handbuchausgabe angepasst. [Frontpanel-Vorlage](https://github.com/Andy-Post/TB-3-Supportfiles/tree/main/docs/frontpanel-guide) · [MIT-Lizenzhinweis](../../tools/standalone-guide/FRONTPANEL-MIT.txt)

## Bauen und prüfen

Node.js 18 oder neuer genügt für Build und Validierung. Eine npm-Installation ist entbehrlich. Die Skripte suchen ihre Quellen relativ zur eigenen Datei.

```text
node tools/build_standalone_guide.mjs
node tools/build_standalone_guide.mjs --check
```

Der Build prüft Sprachschema, IDs, Referenzen, Schritt-/Bildzuordnung, Koordinaten, PNG-Signaturen, Maße und Prüfsummen, bevor er Ausgaben schreibt. Mit --check prüft er zusätzlich, ob HTML und alle drei Markdown-Ausgaben mit den Quellen übereinstimmen. Zeitstempel, Netzwerk und das aktuelle Arbeitsverzeichnis beeinflussen die Ausgabe nicht.

Der optionale Browser-Smoke-Test verwendet Node.js 22+ und eine vorhandene Edge- oder Chromium-Binärdatei. Er öffnet die Datei direkt unter file:// und schaltet das Netzwerk für die Seite ab. Ein optionaler zweiter Parameter speichert eine Vorschau.

```powershell
node tools/test_standalone_guide_browser.mjs 'C:/Program Files (x86)/Microsoft/Edge/Application/msedge.exe'
```

Auf GitHub existiert keine zusätzliche Build-Pipeline für die Anleitung. Quellen, Originalaufnahmen und generierte Dateien gemeinsam committen. Das Release-Paket ist ein eigener Veröffentlichungsschritt. Die Prüfergebnisse und die verbleibenden Aufnahmen stehen im [Abnahmebericht](ABNAHME.md).
