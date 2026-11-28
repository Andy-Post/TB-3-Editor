# Checkliste zur Veröffentlichungsreife — v0.3.0

[English](RELEASE_CHECKLIST.md) | **Deutsch**

Prüfbasis: Standalone 0.3.0 mit Binär-Ausgangscommit `d541cec63f0b601e3997092e5c55bd8902eb0fb6` und eingebetteter Pattern-Lab-Quelle `bfa4897b68017b1eb8b10f898057428999686ba3`. Die bestehende öffentliche Historie auf `main` bleibt erhalten. Diese Checkliste ersetzt nicht die abschließende Freigabe durch den Projektinhaber und trifft keine neue Lizenzentscheidung.

## 1. Produktumfang abgeschlossen

- [x] R1 sichere Presetverwaltung: unabhängige IDs, geprüftes Save/Save As, bestätigtes Replace, Papierkorb/Restore, Rename/Duplicate und Metadaten.
- [x] R2-PRM-/A/B-Workflows einschließlich korrigierter, unmittelbarer Step-Anleitung ohne Backup und getrennt abgesichertem PRM-Export.
- [x] Der bestehende Fünfblock-SysEx-Transfer bleibt unverändert; historische SYSEX-P6-Ergebnisse bleiben an ihren ursprünglichen Lauf gebunden und werden nicht als neue Hardwareprüfung dargestellt.
- [x] Deutsche und englische README, Funktionsübersicht, Benutzerhandbuch, Build-/Fehlerbehebungsdokumentation, Changelog und Release Notes beschreiben Version 0.3.0.
- [x] Downloadlinks verweisen auf Tag `v0.3.0` und die ZIP-/Prüfsummen-Assets, ohne einen selbstreferenziellen ZIP-Hash in der versionierten README einzubetten.

## 2. Grenzen des öffentlichen Repositorys

- [x] Enthalten sind nur Standalone-Anwendungsquellen, gemeinsamer Produktcode, Softwaretests und öffentliche Benutzer-/Entwicklerdokumentation.
- [x] Es werden keine internen VST3- oder Swiss-Army-Knife-Quellen, Controller-/Handoff-Dateien, rohen Hardwareberichte, Sessionlogs, internen Paketskripte oder Entwicklungsstatus-Artefakte ergänzt.
- [x] Keine EXE, DLL, Release-ZIP oder andere Build-Ausgabe wird in Git versioniert.
- [x] `build/`, `artifacts/` und andere lokale Ausgabeordner bleiben ignoriert.
- [x] Die öffentliche Historie wird durch einen normalen Commit fortgeschrieben; kein Force-Push und kein Merge privater Historie.
- [x] DopeRobot-Grafiken und Roland-Quell-PDFs werden nicht weiterverteilt. Sachliche Attribution und öffentliche Quellenlinks bleiben erhalten.

## 3. Verifiziertes Release-Paket

Asset-Name: `TB3-Standalone-Editor-0.3.0-rc-d541cec63f0b.zip`.

- [x] Die bereits verifizierte Build-Anwendung bleibt bytegleich erhalten.
- [x] Das Paket enthält `PatternLab/`, Release-x64-VC++-Laufzeit-DLLs, Lizenzen, zweisprachige Benutzerhandbücher, Release Notes, Changelog und `SHA256SUMS.txt`.
- [x] Das ursprüngliche interne Editor-Quellarchiv wird durch ein Archiv des bereinigten öffentlichen Standalone-Quellcommits ersetzt.
- [x] `source/` enthält außerdem das fixierte Generator-, JUCE-, Preact- und WebView2-Material sowie `BAUEN.txt`.
- [x] `RELEASE_INFO.txt` unterscheidet Binär-Ausgangscommit und öffentlichen Quellcommit und enthält keine privaten Build-Pfade.
- [x] Bestehende Paketnachweise: 20/20 CTests, 27/27 Offline-Selbsttests der Build-Anwendung und 27/27 der entpackten Paketanwendung.
- [x] ZIP-CRC-/Pfadprüfung und alle 30 internen SHA-256-Einträge bestehen auch nach dem Ersatz des öffentlichen Quellarchivs.
- [x] Die ZIP-SHA-256-Sidecar-Datei wird aus dem finalen Asset erzeugt und nicht in dieses eingebettet.

## 4. Lizenz- und Corresponding-Source-Prüfung

Die vorhandene Projektentscheidung verwendet **AGPLv3** für Standalone-Editor und Pattern Lab. `LICENSE.md` enthält Lizenztext und Copyright `(C) 2026 AndyPost`.

Das Paket muss weiterhin enthalten:

- `LICENSE.md`, `THIRD_PARTY_NOTICES.md` und `licenses/`;
- das exakte öffentliche Standalone-Editor-Quellarchiv und die Generatorquelle;
- unveränderte JUCE-Quelle und -Lizenz;
- Preact-Paket und MIT-Hinweis;
- WebView2-NuGet-Paket, LICENSE und NOTICE;
- Release-x64-MSVC-Laufzeit-DLLs und deren Hinweis;
- `source/BAUEN.txt`, `RELEASE_INFO.txt` und `SHA256SUMS.txt`.

## 5. Verbleibende Freigabe- und Veröffentlichungsschritte

- [ ] Finalen lokalen Commit, öffentliche Dateiliste und Release-Assets prüfen.
- [ ] Ausdrückliche Freigabe des Projektinhabers für die externe Veröffentlichung einholen.
- [ ] `origin/main` ohne Force-Push per Fast-Forward auf den geprüften lokalen Commit bringen.
- [ ] Den annotierten lokalen Tag `v0.3.0` pushen.
- [ ] GitHub-Release `TB-3 Standalone Editor 0.3.0` mit den vorbereiteten zweisprachigen Hinweisen erstellen.
- [ ] Nur das finale ZIP und seine `.zip.sha256`-Sidecar-Datei als Release-Assets hochladen.
- [ ] Beide veröffentlichten Assets herunterladen und ihre Hashes sowie die README-Releaselinks prüfen.

## 6. Dokumentierte, nicht blockierende Folgepunkte

- Clean-Machine-Verhalten ohne vorinstallierte WebView2-/VC++-Laufzeit bleibt ungetestet.
- Aktuelle Screenshots stehen weiterhin aus; vorhandene Bilder sind ausdrücklich als historisch gekennzeichnet.
- Die bekannte Titelleisten-Verzögerung, SMF-Quelle-A-Verhalten und übrige Produktgrenzen bleiben in `OFFENE-PUNKTE.md`, README und Benutzerhandbuch dokumentiert.

## 7. Nachweisreferenzen

- Release Notes: [../RELEASE_NOTES.md](../RELEASE_NOTES.md) / [../RELEASE_NOTES.de.md](../RELEASE_NOTES.de.md)
- Pattern-Bundle-Identität/-Hashes: [../assets/pattern-lab/BUNDLE.md](../assets/pattern-lab/BUNDLE.md)
- Drittanbieterübersicht: [../THIRD_PARTY_NOTICES.md](../THIRD_PARTY_NOTICES.md)
- Aktuelle Produkt-/Liefergrenzen: [../OFFENE-PUNKTE.md](../OFFENE-PUNKTE.md)
