# Abnahme der interaktiven Standalone-Anleitung 0.3.0

| Prüffeld | Ergebnis |
|---|---|
| Bedienumfang | 35 Aufgaben in DE, EN und FR. Installation, alle Hauptansichten, Library und Recovery, Generator V5, Wiedergabe und Clock, Step-Anleitung, PRM, direkter SysEx-Transfer und Diagnose. |
| Redaktion | HTML und drei Markdown-Handbücher entstehen aus denselben Aufgaben und Vertiefungen. Die bisherigen DE/EN-Handbuchkapitel sowie ihre Anker bleiben erhalten. |
| Bilder und Markierungen | 63 eingebettete Originalaufnahmen. 36 unveränderte Vollbilder aus dem Anhang, 22 Originale mit sichtbarem Ausschnitt und fünf Neuaufnahmen aus 0.3.0. 65 Control-Zuordnungen aus den Aufnahmemanifesten. |
| Struktur | Wiederholter Build und --check bestanden. Validiert wurden Sprachschema, Referenzen, Bildmaße und -hashes, Koordinaten und Aktualität aller vier Ausgaben. |
| Browser | Microsoft Edge unter file:// mit Offline-Emulation, ohne HTTP(S)-Anfragen. DE, EN, FR, Desktop und 390-px-Ansicht. Direktlinks, Suche mit Akzentfaltung, Leertreffer, Schnellnavigation, Browser-Zurück, Tastaturmarkierungen, Zoom, Fokuswiederherstellung und Handbuchdetails geprüft. |
| Release-Software | Isolierter Offline-Lauf der verifizierten EXE. Step-Anleitung A schrieb nur die Markdown-Datei. Der getrennte PRM-Export mit synthetischem 64er-Backup schrieb genau eine Ziel-PRM und manifest.json. PRM-Rückimport wurde bis zur Vorschau für B geöffnet. |
| Hardware | Kein neuer MIDI- oder Hardware-Abnahmelauf. Die Anleitung übernimmt den dokumentierten SYSEX-P6-Nachweis für Slot 34 und die Grenzen aus der vorhandenen Dokumentation. |

## Gezielt geprüfte Versionsabweichung

Anhang: 7dcad640ff69e6a25ca75acd870eb83796064b28. Herausgegebene Binärdatei: d541cec63f0b601e3997092e5c55bd8902eb0fb6. Öffentlicher Release-Quellstand: 649aa091f7879b27d91a1402c5b4c89c9d1fec29. Die Release-EXE wurde vor den Neuaufnahmen gegen die veröffentlichte Paketdokumentation geprüft (SHA-256 ca0f64a51c9b9f7c45ad6e7ef17df59d4b34a3f9edc259fa9e161c63afd4d461). [Release v0.3.0](https://github.com/Andy-Post/TB-3-Editor/releases/tag/v0.3.0)

Der UI-Quellvergleich betrifft PatternLabComponent und PatternLabController. Sichtbar betroffen sind die 24 Pattern-Lab-Vollaufnahmen, die fünf Pattern-Transfer-Aufnahmen und der Diagnose-Dialog Hardware-Playback freigeben mit Pattern Lab im Hintergrund. Bei 21 weiterverwendeten Generator-Aufnahmen zeigt der Guide den unveränderten eingebetteten Bereich, beim Diagnose-Dialog nur den Dialog. Die übrigen älteren Pattern-Lab-Aufnahmen aus dieser Gruppe und alle fünf älteren Transfer-Aufnahmen sind entfallen. Die nicht betroffenen Views verwenden ihre Originalaufnahmen. Zwei redundante Library-Zustände wurden ausgelassen. Die bereits dokumentierte visuelle Qualitätsprüfung der Sammlung wurde nicht wiederholt.

Die neue Toolbar zeigt Step-Anleitung…, PRM exportieren… und PRM importieren… getrennt. Die verifizierte Release-EXE zeigt weiterhin lokale Play-/Stop-Schaltflächen. Die Anleitung beschreibt den auf allen Tabs erreichbaren globalen Transport. Neu aufgenommen wurden Normal- und Mini-Ansicht, erfolgreiche Step-Anleitung, erfolgreicher PRM-Export und PRM-Vorschau für B. Die Dateiauswahldialoge zeigen lokale Pfade und sind deshalb im Guide nicht enthalten.

## Noch aufzunehmen

Ergänzende Belegbilder, wenn eine reale TB-3 am Release 0.3.0 verfügbar ist:

1. **Device** mit bestätigtem TB-3-Chip und abgeschlossener Initiallesung. Das vorhandene Bild zeigt den Offline-Portdialog.
2. **Direkter SysEx-Transfer** nach erfolgreichem Lesen der fünf Blöcke mit sichtbarer Aktion DT1-Schreiben bestätigen… und anschließendem Live-Read-back/Anleitung zum Speichern. Nutze einen ausdrücklich freigegebenen, gesicherten Testslot. Der Guide markiert die dokumentierte Folge als bildlich noch offen.

Beide Aufgaben sind bereits in DE, EN und FR beschrieben. Die Softwareaufnahmen entstanden im isolierten Offline-Modus mit synthetischen Beispielen.
