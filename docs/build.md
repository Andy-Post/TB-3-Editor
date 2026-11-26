# Build

Voraussetzungen sind CMake 3.22+, ein C++20-Compiler und unter Windows die Visual Studio 2019 Build Tools oder neuer einschließlich Windows SDK. Der unterstützte und abgenommene Produktbuild ist Windows x64 mit JUCE 9.0.2.

## Vollständiger Editor

```powershell
cmake -S . -B build/full -G "Visual Studio 16 2019" -A x64
cmake --build build/full --config Release --parallel 4
ctest --test-dir build/full -C Release --output-on-failure
```

`TB3_BUILD_APP` und `TB3_BUILD_VST3` sind standardmäßig `ON`. Für nur den Standalone-Editor kann `-DTB3_BUILD_VST3=OFF` verwendet werden.

Produkte:

- `build/full/TB3Editor_artefacts/Release/TB-3 Standalone Editor.exe`
- `build/full/TB3Editor_artefacts/Release/PatternLab/`
- `build/full/TB3VST3_artefacts/Release/VST3/TB-3 Editor.vst3`

`TB3_FETCH_JUCE=ON` lädt JUCE 9.0.2 aus dem öffentlichen JUCE-Repository, wenn kein lokales JUCE-9-Paket gefunden wird. Für eine lokale Installation `TB3_FETCH_JUCE=OFF` und `JUCE_DIR` setzen. JUCE wird in diesem Projekt auf dem AGPLv3-Weg genutzt; `LICENSE.md` und `THIRD_PARTY_NOTICES.md` sind bei Weitergabe zu beachten.

## Pattern Lab und WebView2

Das fertige Pattern-Lab-Release-Bundle einschließlich Herkunft und Prüfsummen ist in `assets/pattern-lab/` versioniert. Der separate Generator-Worktree ist zum Konfigurieren, Bauen oder Ausführen des Editors nicht erforderlich. Generator-Commit `bfa4897b68017b1eb8b10f898057428999686ba3` ist die verbindliche Quelle des abgenommenen Bundles.

Unter Windows lädt CMake standardmäßig das öffentliche NuGet-Paket `Microsoft.Web.WebView2` 1.0.3485.44 und prüft es gegen SHA-256 `bc09150b179246ac90189649b13be8e6b11b3ac200e817e18df106e1f3cf489e`. Alternativ kann `TB3_WEBVIEW2_PACKAGE_LOCATION` auf einen Ordner zeigen, der das entpackte Verzeichnis `Microsoft.Web.WebView2.1.0.3485.44` enthält.

Mit `-DTB3_PATTERN_LAB_WEBVIEW=OFF` ist ein Build ohne WebView möglich; die App zeigt dann die dokumentierte Fallback-Ansicht. Dies ist nicht der vollständige Produktbuild. Die WebView2 Runtime wird nicht mit dem SDK heruntergeladen und muss auf dem Zielsystem vorhanden sein.

## Nur Core ohne JUCE

```powershell
cmake -S . -B build/core -DTB3_BUILD_APP=OFF -DTB3_BUILD_VST3=OFF
cmake --build build/core --config Release
ctest --test-dir build/core -C Release --output-on-failure
```

Dieser Build benötigt weder JUCE noch WebView2 und führt die hardwarefreien Core-, Pattern-Core- und VST3-Adaptertests aus.
