# Checkliste zur Veröffentlichungsreife

[English](RELEASE_CHECKLIST.md) | **Deutsch**

Prüfbasis: funktional abgenommener Standalone-Produktionscommit `3de45babe949c77eedd865426b9ebec344a2a4e7` mit eingebetteter Pattern-Lab-Quelle `bfa4897b68017b1eb8b10f898057428999686ba3`, öffentliche Repository-Historie bis `8511b70` und kuratierte Dokumentation aus `cb78af2`. Diese Checkliste erteilt keine Veröffentlichungsfreigabe und trifft keine neue Lizenzentscheidung.

## 1. Erledigte Produkt- und öffentliche Repository-Grundlagen

- [x] **Standalone U1/U2: FUNCTIONAL ACCEPTANCE PASS** auf `3de45ba`: FIX2.01–FIX2.04 PASS und FIX2.05 PASS im protokollierten Umfang.
- [x] Abgenommenes Paket `TB3-Standalone-Editor-0.1.0-3de45ba.zip` hat SHA-256 `460247bdb1d6136c6f7d65f73dbeb1af0314156230da2bddcb30b418af5a9a24`; ZIP-Test und alle 23 internen Prüfsummen bestanden.
- [x] Öffentliche Hardware-Abnahmezusammenfassung bleibt unverändert in [U2_MANUELLE_ABNAHME.md](U2_MANUELLE_ABNAHME.md).
- [x] Produktiver Anwendungscode und abgenommenes Pattern-Lab-Bundle bleiben unverändert.
- [x] Das öffentliche Repository enthält nur Produkt und kuratierte öffentliche Dokumentation; keine private Git-Historie wurde importiert.
- [x] Kein privates Swiss-Army-Knife-Projekt, Rohdiagnosearchiv, internes Paketskript oder DopeRobot-Grafikasset wurde ergänzt.
- [x] Downloadbereich und persönliche JC-/Dope-Robot-Würdigung aus `8511b70` sind in beiden README-Dateien erhalten.
- [x] Englische und deutsche Funktionsübersicht, Benutzerhandbuch, Build-Anleitung und Fehlerbehebung beschreiben das abgenommene U2-Verhalten und die öffentliche CMake-Konfiguration.
- [x] Vorhandene AGPLv3-Entscheidung und Copyright sind dokumentiert; keine neue Projektlizenzentscheidung wurde getroffen.
- [x] DopeRobot-Attribution verweist auf die öffentliche Ressourcenseite und bleibt von offiziellen Roland-Quellen getrennt.
- [x] Preacts MIT-Hinweis steht in `THIRD_PARTY_NOTICES.md` und `licenses/preact-LICENSE.txt`.
- [x] Changelog und öffentlicher Abnahmebericht sind aktuell.

## 2. Durch dieses Repository gelöste Veröffentlichungsgrenzen

- **Private Historie:** nicht importiert. Das öffentliche Repository beginnt mit kuratierter Produkthistorie statt älterer interner Artefakte.
- **Diagnosebelege:** Roh-Sessionlogs und Capability-Exporte bleiben außerhalb des öffentlichen Repositories; die öffentliche U2-Zusammenfassung dokumentiert relevante Ergebnisse und Grenzen.
- **Generatorquelle:** Das abgenommene Paket enthält bereits `pattern-lab-generator-source-bfa4897.zip`; für die Corresponding-Source-Distribution ist kein separates öffentliches Generator-Repository erforderlich. Prüfen, dass dieses Archiv im Release-Paket bleibt.
- **DopeRobot-Grafiken:** nicht enthalten. Stattdessen sachliche Textattribution und öffentlicher Dope-Robot-Link.
- **Legacy-Werkzeuge:** Java-/Maven- und Swiss-Army-Knife-Quellen sind keine aktiven Build-Targets oder Abhängigkeiten des öffentlichen Produkts.
- **Paketierung:** Abgenommenes U2-Paket und `source/BAUEN.txt` sind die Referenzen für dieses Release. Für die Dokumentationsaktualisierung ist weder neuer Build noch neuer Paketlauf erforderlich.

## 3. Tatsächlich verbleibende Punkte vor bzw. nach Veröffentlichung

| ID | Punkt | Aktueller Nachweis | Erforderliche Auflösung |
|---|---|---|---|
| R1 | **Laufzeittest auf sauberem Rechner fehlt** | Das abgenommene U2-Paket bestand interne Prüfungen, aber ein Start auf einem Rechner ohne vorinstallierte WebView2-/VC++-Laufzeit ist nicht dokumentiert. | Gesamtes abgenommenes Paket auf unterstütztem sauberem Windows-Ziel testen: Normalstart, Pattern Lab und Fallback bei fehlender WebView. OS-/Laufzeitdetails dokumentieren. |
| R2 | **Aktuelle U2-Screenshots fehlen** | Alle kuratierten Bilder sind historisch: S2-Performance-Layouts und eine ältere Pattern-Lab-Diagnoseansicht. | Priorität-1-Bilder aus [SCREENSHOTS.de.md](SCREENSHOTS.de.md) auf dem abgenommenen U2-Build aufnehmen und Bildtexte/Links prüfen. Historische Bilder sind entsprechend gekennzeichnet. |
| R3 | **Downloadstatus nach Veröffentlichung aktualisieren** | Der erhaltene `8511b70`-Text sagt zutreffend, dass das ZIP noch nicht öffentlich bereitgestellt ist. Ein separater `v0.1.0`-Entwurf ist für spätere Veröffentlichung vorbereitet. | Unmittelbar nach Veröffentlichung README-Status auf tatsächliche Verfügbarkeit ändern und Release-Asset-URL/Hash prüfen. Verfügbarkeit nicht vorher behaupten. |

R1 und R2 sind Dokumentations-/Abnahmelücken, kein Fehlernachweis im abgenommenen Produkt. R3 ist eine erforderliche Aktualisierung nach Veröffentlichung und kein Grund für ein weiteres Release.

## 4. Dokumentierte Einschränkungen, keine aktuellen Abnahmeblocker

- **Titelleisten-Verzögerung:** dokumentierter, nicht abnahmeblockierender UI-Punkt.
- **Frühere Reconnect-Beobachtung:** `distortion-drive 0 → 109` auf S1 `29e2331` war read-only ohne ausgehenden Write und bleibt ungeklärt. U2-Disconnect/Reconnect bestand, aber die alte Beobachtung wird nicht als ursächlich gelöst erklärt.
- **Musikalische Validierung von Generator V5:** Technische Tests und U2-Funktionsabnahme beweisen keine breite musikalische Brauchbarkeit des Distanzmodells.
- **Clock-Nachweis:** Ausgehende `F8` sind nicht einzeln protokolliert. Die Abnahme beruht auf manueller Hardwarebeobachtung und Softwaretests.
- **SMF-Ziel:** Der Export schreibt Quelle A, auch wenn B zur Wiedergabe gewählt ist.
- **VST3-Produktivierung:** separate spätere Phase, kein Ersatz für und kein Blocker des abgenommenen Standalone-Produkts.

## 5. Lizenz- und Attributionsprüfung

Die vorhandene Projektentscheidung verwendet **AGPLv3** für Standalone-Editor, VST3 und Pattern Lab. `LICENSE.md` enthält Lizenztext und Copyright `(C) 2026 AndyPost`.

Vor Veröffentlichung des vorbereiteten Releases muss sein Paket weiterhin enthalten:

- `LICENSE.md` und `THIRD_PARTY_NOTICES.md`;
- exakte Editor- und Generator-Corresponding-Source-Archive;
- unveränderte JUCE-Quelle und -Lizenz;
- Preact-Paket und MIT-Hinweis;
- WebView2-NuGet-Paket, LICENSE und NOTICE;
- Release-x64-MSVC-Laufzeit-DLLs und deren Hinweis;
- `source/BAUEN.txt`, `RELEASE_INFO.txt` und `SHA256SUMS.txt`.

Roland-Handbücher in `docs/primary/` sind bewusst ignoriert und werden nicht weiterverteilt. DopeRobots Dokument wird als technische Quelle zitiert; Zitation allein gibt kein Recht zur Weitergabe der Quell-PDF oder zugehöriger Grafiken. Keine DopeRobot-Grafik ist in diesem öffentlichen Repository enthalten.

Die archivierte Java-/Maven-/Bitwig-Extension ist nicht Teil dieses Produktbuilds. Bei einer separaten Veröffentlichung wäre eine eigene Abhängigkeits- und Paketprüfung erforderlich.

## 6. Öffentliche und interne Bestandteile

Öffentliche Produktdokumentation umfasst:

- `README.md`, `README.de.md`, `CHANGELOG*.md`, `LICENSE.md`, `THIRD_PARTY_NOTICES.md`, `licenses/`;
- `docs/FEATURES*`, `USER_GUIDE*`, `BUILD*`, `TROUBLESHOOTING*`, `SCREENSHOTS*`, `RELEASE_CHECKLIST*`, `U2_MANUELLE_ABNAHME.md` und kuratierte `docs/screenshots/`;
- erforderliche Produktquellen und Protokollreferenzen nach Prüfung.

Außerhalb des öffentlichen Repositories bleiben:

- private Historie und Entwicklungs-/Evidenzartefakte;
- Roh-Sessionlogs und Capability-Exporte;
- interne Paketskripte und maschinenspezifische Pfade;
- DopeRobot-Grafiken mit ungeklärten Weiterverteilungsrechten;
- Build-Ausgaben und das abgenommene ZIP als unnötiges doppeltes Repository-Artefakt.

Das ist eine Veröffentlichungsgrenze, keine Erlaubnis zum Löschen erhaltener interner Evidenz.

## 7. Abschließende Prüfung dieses Dokumentationsupdates und des vorbereiteten Releases

- [x] `origin/main` per Fast-Forward auf `8511b70` integrieren; kein Force-Push und kein Merge privater Historie.
- [x] Downloadbereich und persönliche JC-/Dope-Robot-Würdigung erhalten.
- [x] Produktiven Code, Pattern-Lab-Bundle, abgenommenes ZIP und Hardwareabnahme unverändert lassen.
- [x] Build-Anleitung an öffentliche CMake-Optionen und hash-geprüften WebView2-Download anpassen.
- [x] Zweisprachige Struktur, Markdown-Links/Anker, Release-Hashes und öffentliche Dateimenge ohne Builds oder Hardwaretests prüfen.
- [ ] Vorhandenen `v0.1.0`-Entwurf separat durch den vorgesehenen menschlichen Workflow veröffentlichen; kein weiteres GitHub-Release für diesen Dokumentationscommit erzeugen.
- [ ] Veröffentlichen Asset-Namen und SHA-256 `460247bdb1d6136c6f7d65f73dbeb1af0314156230da2bddcb30b418af5a9a24` gegen `TB3-Standalone-Editor-0.1.0-3de45ba.zip` prüfen.
- [ ] README-Downloadstatus nach Veröffentlichung aktualisieren und Releases-Link prüfen.
- [ ] Historische Screenshots ersetzen und Clean-Machine-Test durchführen, sobald die erforderliche Umgebung verfügbar ist.

## 8. Nachweisreferenzen

- Abgenommener öffentlicher U2-Bericht: [U2_MANUELLE_ABNAHME.md](U2_MANUELLE_ABNAHME.md)
- SHA-256 des abgenommenen Pakets: `460247bdb1d6136c6f7d65f73dbeb1af0314156230da2bddcb30b418af5a9a24`
- Pattern-Bundle-Identität/-Hashes: `assets/pattern-lab/BUNDLE.md`
- Drittanbieterübersicht: `THIRD_PARTY_NOTICES.md`
- Aktuelle Produkt-/Liefergrenzen: `OFFENE-PUNKTE.md`
