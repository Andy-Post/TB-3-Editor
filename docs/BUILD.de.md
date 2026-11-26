# Build- und Paketanleitung

[English](BUILD.md) | **Deutsch**

Diese Anleitung baut den **Standalone-Editor** aus dem öffentlichen Repository unter Windows. Die dokumentierte Werkzeugkette ist Windows x64, CMake 4.1.3, Visual Studio 2019 Build Tools (MSVC 19.29/v142), Windows SDK 10.0.19041, JUCE 9.0.2 und WebView2 SDK 1.0.3485.44. Neuere kompatible MSVC-Toolsets akzeptiert der Quellcode, sie sind aber nicht durch die vorliegende Release-Evidenz abgedeckt.

Während der Erstellung und Aktualisierung dieser Dokumentation wurden weder Build noch Tests ausgeführt. Genannte Ergebnisse stammen aus den Aufzeichnungen zum abgenommenen Produktionscommit `3de45ba` und Generator-Commit `bfa4897`, nicht aus neuen Zusagen für andere Umgebungen.

## 1. Voraussetzungen

Erforderlich:

- Git;
- **CMake 3.22 oder neuer**;
- ein **C++20-Compiler** — Visual Studio 2019 Build Tools oder neuer mit „Desktopentwicklung mit C++“;
- ein Windows SDK;
- **JUCE 9.0.2**, durch CMake heruntergeladen oder lokal bereitgestellt;
- Netzwerkzugriff beim ersten Konfigurieren, falls Abhängigkeiten heruntergeladen werden.

Nur zum erneuten Bauen von Pattern Lab aus TypeScript:

- **Node.js 22 und npm** (der Generator deklariert Node 18+; getestet wurde Node 22).

Ein fertiges Anwendungspaket benötigt diese Entwicklungswerkzeuge zur Laufzeit nicht.

## 2. Eingaben des Repositories

Das öffentliche Editor-Repository enthält bereits das abgenommene Offline-Pattern-Lab-Bundle in `assets/pattern-lab/`. Das separate Generator-Repository ist **keine** Konfigurations-, Build- oder Laufzeitabhängigkeit. `assets/pattern-lab/BUNDLE.md` enthält Quellcommit und Hashes.

Für den vollständigen WebView2-Build kann CMake das öffentliche NuGet-Paket `Microsoft.Web.WebView2` Version 1.0.3485.44 herunterladen und gegen SHA-256 `bc09150b179246ac90189649b13be8e6b11b3ac200e817e18df106e1f3cf489e` prüfen.

Alternativ wird ein vorhandenes lokales Paket so entpackt:

```text
<dependencies>/
  Microsoft.Web.WebView2.1.0.3485.44/
    LICENSE.txt
    NOTICE.txt
    ...
```

Eine `.nupkg` ist ein ZIP-Archiv. Als `TB3_WEBVIEW2_PACKAGE_LOCATION` wird `<dependencies>` übergeben — das **übergeordnete** Verzeichnis des Paketordners. Die WebView2 Runtime ist getrennt vom SDK und muss auf dem Zielrechner installiert sein.

## 3. Empfohlener Standalone-Release-Build

Im Repository-Stamm in PowerShell:

```powershell
cmake -S . -B build/standalone -G "Visual Studio 16 2019" -A x64 `
  -DTB3_BUILD_APP=ON `
  -DTB3_BUILD_VST3=OFF `
  -DTB3_PATTERN_LAB_WEBVIEW=ON `
  -DTB3_FETCH_JUCE=ON
```

Für ein lokales WebView2-SDK ergänze:

```powershell
  -DTB3_WEBVIEW2_PACKAGE_LOCATION="D:\tb3-dependencies"
```

Ersetze den Beispielpfad durch dein tatsächliches übergeordnetes Verzeichnis. Bei der ersten Konfiguration lädt `TB3_FETCH_JUCE=ON` den festen JUCE-Tag `9.0.2`. Ohne angegebenen WebView2-Ort lädt CMake das öffentliche NuGet-Paket und prüft seinen Hash.

Die Konfiguration muss ausgeben:

```text
TB3 Pattern Lab WebView2: ON
```

Danach bauen und Softwaretests ausführen:

```powershell
cmake --build build/standalone --config Release --parallel 4
ctest --test-dir build/standalone -C Release --output-on-failure
```

Der normale CTest-Pfad verwendet Fake-Transports/isolierte Datenordner. Hardwaretests gehören nicht zu einem Dokumentations- oder routinemäßigen Anwendungsbuild.

### Ergebnis

```text
build/standalone/TB3Editor_artefacts/Release/TB-3 Standalone Editor.exe
build/standalone/TB3Editor_artefacts/Release/PatternLab/
```

`PatternLab/` muss neben der EXE liegen. CMake legt die Bundle-Dateien nach dem Linken dort ab.

## 4. Offline-Builds oder lokale Abhängigkeiten

### Lokale JUCE-Quelle

Exakten JUCE-9.0.2-Quellbaum verwenden und Netzwerkzugriff verhindern:

```powershell
cmake -S . -B build/standalone -G "Visual Studio 16 2019" -A x64 `
  -DTB3_BUILD_APP=ON `
  -DTB3_BUILD_VST3=OFF `
  -DTB3_FETCH_JUCE=ON `
  -DFETCHCONTENT_FULLY_DISCONNECTED=ON `
  -DFETCHCONTENT_SOURCE_DIR_JUCE="D:\tb3-dependencies\JUCE-9.0.2" `
  -DTB3_WEBVIEW2_PACKAGE_LOCATION="D:\tb3-dependencies"
```

Alternativ `TB3_FETCH_JUCE=OFF` setzen und `JUCE_DIR` auf ein lokales JUCE-9-CMake-Paketverzeichnis mit `JUCEConfig.cmake` zeigen lassen.

### Ohne WebView2 SDK

Der Editor lässt sich ohne WebView2 kompilieren, aber Pattern Lab zeigt dann den dokumentierten Fallback statt der vollständigen eingebetteten Ansicht:

```powershell
cmake -S . -B build/no-webview -G "Visual Studio 16 2019" -A x64 `
  -DTB3_BUILD_APP=ON `
  -DTB3_BUILD_VST3=OFF `
  -DTB3_PATTERN_LAB_WEBVIEW=OFF
```

Das ist ein bewusst reduzierter Build, kein gleichwertiges Release-Paket.

## 5. Build-Optionen

Das öffentliche Repository bietet nur die folgenden Produktoptionen. In diesem Checkout existieren weder `TB3_BUILD_SAK` noch `TB3_BUILD_HARDWARE_HARNESS` als Targets.

| Option | Standard | Zweck |
|---|---:|---|
| `TB3_BUILD_APP` | ON | Standalone-JUCE-Anwendung |
| `TB3_BUILD_VST3` | ON | Separates, nicht gleichwertiges VST3 |
| `TB3_FETCH_JUCE` | ON | Festen JUCE-9.0.2-Stand laden, falls kein Paket gefunden wird |
| `TB3_PATTERN_LAB_WEBVIEW` | ON | Pattern Lab einbetten, wenn das SDK verfügbar ist |
| `TB3_WEBVIEW2_PACKAGE_LOCATION` | leer | Optionales lokales Elternverzeichnis des WebView2-Pakets; sonst öffentlicher Download |

### Nur Core, ohne JUCE

```powershell
cmake -S . -B build/core `
  -DTB3_BUILD_APP=OFF `
  -DTB3_BUILD_VST3=OFF
cmake --build build/core --config Release
ctest --test-dir build/core -C Release --output-on-failure
```

Dabei laufen hardwarefreie Core-, Pattern-Core- und VST3-Adaptertests ohne JUCE oder WebView2.

### VST3

`TB3_BUILD_VST3=ON` in einer JUCE-fähigen Konfiguration aktivieren. Das Ergebnis liegt normalerweise unter:

```text
build/<config>/TB3VST3_artefacts/Release/VST3/TB-3 Editor.vst3
```

Das VST3 besitzt weder Pattern Lab noch Host-MIDI-/SysEx-Bus. Seine früheren Host-Nachweise ersetzen weder Standalone- noch aktuelle Hardwareprüfung.

## 6. Pattern Generator V5 neu bauen (optional)

Diesen Abschnitt nur im separaten Pattern-Generator-Quellbaum ausführen, nicht implizit als Teil eines Editor-Builds. Für die Reproduktion des abgenommenen Pakets den exakten Quellcommit aus `assets/pattern-lab/BUNDLE.md` und das Generator-Quellarchiv des Release-Pakets verwenden.

Aus `acid-pattern-lab/`:

```powershell
npm ci
npm test
npm run build:release
```

- `npm test` führt die Vitest-Suiten aus.
- `npm run build:release` führt die strenge TypeScript-Prüfung aus und erzeugt ein sourcemap-freies Release-Bundle in `dist/`.
- `npm run build` hat andere Ausgabeeinstellungen und ist nicht der dokumentierte Release-Bundle-Befehl.
- Die U2-Quelle ergänzt Tests für direkte Bearbeitung und A/B-Wiedergabe-Zuordnung. Dokumentiere Ergebnisse deines exakten Generator-Commits, statt eine ältere Testzahl zu übernehmen.

`assets/pattern-lab/` nicht beiläufig ersetzen. Generator-Commit festhalten, Dateihashes vergleichen und native WebView-/Pakettests erneut ausführen. `assets/pattern-lab/BUNDLE.md` enthält die erwarteten Bundle-Hashes des abgenommenen Kandidaten.

## 7. Paket für Benutzer erstellen

CMake erzeugt **keinen** Installer und kein vollständiges weiterverteilbares ZIP. Ein Release-Ordner sollte mindestens enthalten:

```text
TB-3 Standalone Editor.exe
PatternLab/
MSVCP140.dll
VCRUNTIME140.dll
VCRUNTIME140_1.dll
LICENSE.md
licenses/
source/
RELEASE_INFO.txt
SHA256SUMS.txt
```

Das abgenommene Paket verwendet Release-x64-DLLs der Microsoft Visual C++ Runtime aus dem lizenzierten Visual-Studio-2019-Redistributable-Verzeichnis. Keine Debug-Laufzeit-DLLs kopieren. Windows 10/11 stellt die Universal-CRT-Komponenten bereit.

`source/` enthält den zum AGPLv3-Distributionsweg des Projekts gehörenden Quellcode: exakten Editor-Snapshot, Pattern-Lab-Generatorquelle, unveränderte JUCE-Quelle, Preact-Paket und WebView2-NuGet-Paket. `licenses/` enthält Abhängigkeits- und Lizenztexte. Dieses Material muss mit der Binärdatei weitergegeben werden.

Die abgenommene Referenz ist `TB3-Standalone-Editor-0.1.0-3de45ba.zip` (SHA-256 `460247bdb1d6136c6f7d65f73dbeb1af0314156230da2bddcb30b418af5a9a24`). ZIP-Test und alle 23 internen Prüfsummen bestanden; auf demselben Produktionscommit bestand auch die U2-FIX2-Hardwareabnahme. Verwende Layout und `source/BAUEN.txt` als Referenz, nicht als Nachweis für einen neuen Build.

Im öffentlichen Checkout liegt kein internes Paketskript. Ein neues Paket benötigt eine eigene geprüfte Paketkonfiguration und Verifikation auf seinem exakten Commit.

## 8. Neuaufbau aus dem Quellcodearchiv

Das Quellpaket enthält eine Bauanleitung in `source/BAUEN.txt`. Grundsätzlich:

1. Editor-, Generator-, JUCE- und Preact-Archive entpacken.
2. Die `.nupkg` nach `<sdk>/Microsoft.Web.WebView2.1.0.3485.44` entpacken.
3. Mit `TB3_BUILD_APP=ON` und `TB3_BUILD_VST3=OFF` konfigurieren.
4. Für Offline-JUCE `FETCHCONTENT_FULLY_DISCONNECTED=ON` und `FETCHCONTENT_SOURCE_DIR_JUCE` verwenden.
5. `TB3_WEBVIEW2_PACKAGE_LOCATION` auf das SDK-Elternverzeichnis setzen.
6. Release bauen, CTest ausführen und die abgelegten Pattern-Lab-Hashes vergleichen.

Außerhalb von Git kann die eingebettete Commit-Angabe `unknown` lauten; das allein bedeutet keinen anderen Quellstand.

## 9. Verifikation und Support

Nützliche lesende Prüfungen eines fertigen Pakets:

```powershell
Get-FileHash ".\TB-3 Standalone Editor.exe" -Algorithm SHA256
Get-Content ".\SHA256SUMS.txt"
```

Mit `RELEASE_INFO.txt` und der Release-Ankündigung vergleichen. Diese Prüfungen sind keine Hardwareabnahme.

Fehlende SDKs, Generatorabweichungen und Laufzeitprobleme werden in [TROUBLESHOOTING.de.md](TROUBLESHOOTING.de.md) behandelt. Drittkomponenten und Lizenzen stehen in [THIRD_PARTY_NOTICES.md](../THIRD_PARTY_NOTICES.md); offene Veröffentlichungsprüfungen in [RELEASE_CHECKLIST.de.md](RELEASE_CHECKLIST.de.md).
