# Build and package guide

**English** | [Deutsch](BUILD.de.md)

This guide builds the **standalone editor** from the public repository on Windows. The documented toolchain is Windows x64, CMake 4.1.3, Visual Studio 2019 Build Tools (MSVC 19.29/v142), Windows SDK 10.0.19041, JUCE 9.0.2 and WebView2 SDK 1.0.3485.44. Newer compatible MSVC toolsets are accepted by the source but are not covered by the recorded release evidence.

No build or test was run while preparing or updating this documentation. Results quoted here belong to accepted production commit `3de45ba` and embedded generator commit `bfa4897`, not to a new environment.

## 1. Prerequisites

Required:

- Git;
- **CMake 3.22 or newer**;
- a **C++20 compiler** — Visual Studio 2019 Build Tools or newer with “Desktop development with C++”;
- a Windows SDK;
- **JUCE 9.0.2**, fetched by CMake or supplied locally;
- network access on first configuration when dependencies are fetched.

Only when rebuilding Pattern Lab from TypeScript source:

- **Node.js 22 and npm** (Node 18+ is declared by the generator; Node 22 is the tested version).

A packaged application does not need these development tools at runtime.

## 2. Repository inputs

The public editor repository already contains the accepted offline Pattern Lab bundle in `assets/pattern-lab/`. The separate generator repository is **not** a configure, build or runtime dependency. `assets/pattern-lab/BUNDLE.md` records the source commit and hashes.

For a full WebView2-enabled build, CMake can download the public `Microsoft.Web.WebView2` NuGet package version 1.0.3485.44 and verifies SHA-256 `bc09150b179246ac90189649b13be8e6b11b3ac200e817e18df106e1f3cf489e`.

To use an existing local package instead, unpack it as:

```text
<dependencies>/
  Microsoft.Web.WebView2.1.0.3485.44/
    LICENSE.txt
    NOTICE.txt
    ...
```

A `.nupkg` is a ZIP archive. Pass `<dependencies>` — the **parent** of the package directory — as `TB3_WEBVIEW2_PACKAGE_LOCATION`. The WebView2 Runtime is separate from the SDK and must be installed on the target machine.

## 3. Recommended standalone Release build

From the repository root in PowerShell:

```powershell
cmake -S . -B build/standalone -G "Visual Studio 16 2019" -A x64 `
  -DTB3_BUILD_APP=ON `
  -DTB3_BUILD_VST3=OFF `
  -DTB3_PATTERN_LAB_WEBVIEW=ON `
  -DTB3_FETCH_JUCE=ON
```

To use a local WebView2 SDK, add:

```powershell
  -DTB3_WEBVIEW2_PACKAGE_LOCATION="D:\tb3-dependencies"
```

Replace that example path with your actual parent directory. On first configuration, `TB3_FETCH_JUCE=ON` fetches the pinned JUCE tag `9.0.2`. If no WebView2 location is supplied, CMake downloads and hash-checks the public NuGet package.

Confirm that configuration prints:

```text
TB3 Pattern Lab WebView2: ON
```

Then build and run the software tests:

```powershell
cmake --build build/standalone --config Release --parallel 4
ctest --test-dir build/standalone -C Release --output-on-failure
```

The ordinary CTest path uses fake transports/isolated data folders. Do not run hardware tests as part of a documentation or routine application build.

### Output

```text
build/standalone/TB3Editor_artefacts/Release/TB-3 Standalone Editor.exe
build/standalone/TB3Editor_artefacts/Release/PatternLab/
```

Keep `PatternLab/` beside the executable. CMake stages the bundled files there after linking.

## 4. Offline or local-dependency builds

### Local JUCE source

Use the exact JUCE 9.0.2 source tree and prevent network access:

```powershell
cmake -S . -B build/standalone -G "Visual Studio 16 2019" -A x64 `
  -DTB3_BUILD_APP=ON `
  -DTB3_BUILD_VST3=OFF `
  -DTB3_FETCH_JUCE=ON `
  -DFETCHCONTENT_FULLY_DISCONNECTED=ON `
  -DFETCHCONTENT_SOURCE_DIR_JUCE="D:\tb3-dependencies\JUCE-9.0.2" `
  -DTB3_WEBVIEW2_PACKAGE_LOCATION="D:\tb3-dependencies"
```

Alternatively, set `TB3_FETCH_JUCE=OFF` and `JUCE_DIR` to a local JUCE 9 CMake package directory containing `JUCEConfig.cmake`.

### Without the WebView2 SDK

The editor can compile without WebView2, but Pattern Lab will show the documented fallback instead of the full embedded view:

```powershell
cmake -S . -B build/no-webview -G "Visual Studio 16 2019" -A x64 `
  -DTB3_BUILD_APP=ON `
  -DTB3_BUILD_VST3=OFF `
  -DTB3_PATTERN_LAB_WEBVIEW=OFF
```

This is a deliberately reduced build, not a release-equivalent package.

## 5. Build options

The public repository exposes only the product options below. There are no `TB3_BUILD_SAK` or `TB3_BUILD_HARDWARE_HARNESS` targets in this checkout.

| Option | Default | Purpose |
|---|---:|---|
| `TB3_BUILD_APP` | ON | Standalone JUCE application |
| `TB3_BUILD_VST3` | ON | Separate, non-equivalent VST3 editor |
| `TB3_FETCH_JUCE` | ON | Fetch pinned JUCE 9.0.2 if no package is found |
| `TB3_PATTERN_LAB_WEBVIEW` | ON | Embed Pattern Lab when the SDK is available |
| `TB3_WEBVIEW2_PACKAGE_LOCATION` | empty | Optional local parent of the WebView2 package; otherwise public download |

### Core only, without JUCE

```powershell
cmake -S . -B build/core `
  -DTB3_BUILD_APP=OFF `
  -DTB3_BUILD_VST3=OFF
cmake --build build/core --config Release
ctest --test-dir build/core -C Release --output-on-failure
```

This runs the hardware-free Core, Pattern Core and VST3 adapter tests without JUCE or WebView2.

### VST3

Enable `TB3_BUILD_VST3=ON` in a JUCE-enabled configuration. The output is normally under:

```text
build/<config>/TB3VST3_artefacts/Release/VST3/TB-3 Editor.vst3
```

The VST3 has no Pattern Lab and no host MIDI/SysEx bus. Its earlier host evidence does not replace standalone or current hardware verification.

## 6. Rebuild Pattern Generator V5 (optional)

Only perform this section in the separate Pattern Generator source tree, not as an implicit part of an editor build. Use the exact source commit identified in `assets/pattern-lab/BUNDLE.md` and the release package's generator-source archive when reproducing the accepted package.

From `acid-pattern-lab/`:

```powershell
npm ci
npm test
npm run build:release
```

- `npm test` runs the Vitest suites.
- `npm run build:release` performs the strict TypeScript check and creates a sourcemap-free release bundle in `dist/`.
- `npm run build` has different output settings and is not the recorded release-bundle command.
- The U2 source adds direct-editor and A/B playback-mapping tests. Record results from your exact generator commit rather than carrying an older test count forward.

Do not replace `assets/pattern-lab/` casually. Record the generator commit, compare file hashes and rerun native WebView/package tests. `assets/pattern-lab/BUNDLE.md` contains the expected bundle hashes for the accepted candidate.

## 7. Packaging for users

CMake does **not** create an installer or complete redistributable ZIP. A release folder should contain at least:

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

The accepted package uses Release x64 Microsoft Visual C++ runtime DLLs from the licensed Visual Studio 2019 redistributable directory. Do not copy Debug runtime DLLs. Windows 10/11 supplies the Universal CRT components.

`source/` contains the corresponding source required by the project's AGPLv3 distribution approach: exact editor snapshot, Pattern Lab generator source, unmodified JUCE source, Preact package and WebView2 NuGet package. `licenses/` contains the dependency notices/license texts. Keep this material with the distributed binary.

The accepted reference is `TB3-Standalone-Editor-0.1.0-3de45ba.zip` (SHA-256 `460247bdb1d6136c6f7d65f73dbeb1af0314156230da2bddcb30b418af5a9a24`). Its ZIP test and all 23 internal checksums passed, and U2-FIX2 hardware acceptance passed on the same production commit. Use its layout and `source/BAUEN.txt` as references, not as proof for a new build.

No internal packaging script is part of the public checkout. A new package needs its own reviewed packaging configuration and verification on its exact commit.

## 8. Rebuild from the corresponding-source archive

The source package includes build instructions in `source/BAUEN.txt`. In outline:

1. Extract the editor, generator, JUCE and Preact archives.
2. Extract the `.nupkg` into `<sdk>/Microsoft.Web.WebView2.1.0.3485.44`.
3. Configure with `TB3_BUILD_APP=ON` and `TB3_BUILD_VST3=OFF`.
4. Use `FETCHCONTENT_FULLY_DISCONNECTED=ON` and `FETCHCONTENT_SOURCE_DIR_JUCE` for offline JUCE resolution.
5. Set `TB3_WEBVIEW2_PACKAGE_LOCATION` to the SDK parent.
6. Build Release, run CTest and compare the staged Pattern Lab hashes.

Outside Git, the embedded source-commit field can be `unknown`; this does not by itself indicate different source.

## 9. Verification and support

Useful read-only checks on a finished package:

```powershell
Get-FileHash ".\TB-3 Standalone Editor.exe" -Algorithm SHA256
Get-Content ".\SHA256SUMS.txt"
```

Compare against `RELEASE_INFO.txt` and the release announcement. Do not present these checks as hardware acceptance.

For missing SDKs, generator mismatches and runtime problems, see [TROUBLESHOOTING.md](TROUBLESHOOTING.md). Third-party components and their licenses are listed in [THIRD_PARTY_NOTICES.md](../THIRD_PARTY_NOTICES.md); outstanding publication checks are in [RELEASE_CHECKLIST.md](RELEASE_CHECKLIST.md).
