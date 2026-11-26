# Roland TB-3 Standalone Editor

**A musician-facing editor, patch library and Pattern Lab for the Roland AIRA TB-3 — with direct A/B editing, global transport and an explicit safety model for hardware access.**

**English** | [Deutsch](README.de.md)

> **Development status:** **Standalone U1/U2 functional acceptance PASS**, recorded on production commit `3de45ba` and generator commit `bfa4897`. Repository cleanup/review continued through `192a75e` without changing the accepted standalone product code. Version v0.1.0 is available; clean-machine runtime testing and current U2 screenshots remain pending. See [Current status and evidence](#current-status-and-evidence).

## Download (Windows 10/11 x64)

**[Download v0.1.0 for Windows x64 (ZIP, 38.2 MiB)](https://github.com/Andy-Post/TB-3-Editor/releases/download/v0.1.0/TB3-Standalone-Editor-0.1.0-3de45ba.zip)** · [Release notes](https://github.com/Andy-Post/TB-3-Editor/releases/tag/v0.1.0)

The standalone editor **v0.1.0** passed functional acceptance on a real TB-3 on 26 November 2026. The published package is the exact accepted ZIP, with SHA-256 `460247bdb1d6136c6f7d65f73dbeb1af0314156230da2bddcb30b418af5a9a24`.

Download and extract the entire ZIP, then start `TB-3 Standalone Editor.exe`. Keep the `PatternLab` folder next to the executable. No CMake, Visual Studio or compilation is needed; the Microsoft Edge WebView2 Runtime is required for Pattern Lab.

## Why this editor exists

The TB-3 is immediate and expressive, but detailed sound work and repeatable pattern development are not always convenient on the instrument itself. This project provides a larger, readable workspace without hiding what the device is doing.

Compared with working only on the TB-3, the editor offers:

- named sound and effect parameters with device-dependent names and ranges;
- a clear distinction between values read from the TB-3, values sent by the editor and unconfirmed local intentions;
- a searchable local patch library, favorites, tags and patch/working-state comparison;
- explicit `Receive`, local-only patch loading and recovery after an interrupted session;
- Pattern Generator V5 for reproducible variations plus direct editing of both source A and candidate B;
- persistent A/B patterns, Standard MIDI File import/export and three global playback sources;
- deliberate safeguards: editing starts in view-only mode, whole-patch `Send` is disabled, and reconnects never replay old changes, notes or transport.

The application does not emulate a TB-3 and does not replace its audio engine. A real TB-3 is required for device editing and hardware playback. Most library and Pattern Lab work can be prepared offline.

## Highlights

- **Performance:** Cutoff, Resonance, Accent, Effect, Tuning, Envelope X/Y and Scatter controls; unavailable directions remain visibly locked rather than being presented as working.
- **Sound:** independent oscillator switch/level pairs, Decay and Volume, with an Extended safety area in the same section.
- **Effects:** Distortion plus two independent multi-effect blocks with documented type names, mode-specific parameter names, ranges and validation; genuinely unused slots are hidden without placeholders.
- **Extended Layer:** opt-in, manually read LFO/VCF values based on reverse engineering; only LFO Retrigger has a verified single-value write path. Everything else in this layer is read-only.
- **Library:** local `.tb3patch` files, search, tags, favorites, complete/partial indication and patch-to-working-state comparison.
- **Recovery:** atomic saves, five-second working-state autosave, shutdown save and quarantine of defective recovery files — never automatic replay to hardware.
- **Direct Pattern editing:** Gate/Tie/Rest, Pitch, octave, Accent, Slide, Rotate, Transpose and Last Step for A and B. A edits enter the generation history; B has independent manual Undo/Redo.
- **Pattern Generator V5:** MIDI/JSON import, seeded mutation, five distance zones, deterministic one-edit neighbors, masks, distance comparison, history and SMF export.
- **Global transport:** select `TB-3 · interner Sequencer`, `Pattern Lab · Quelle A` or `Pattern Lab · Kandidat B` on every tab. A↔B changes at the loop boundary; crossing between TB-3 and Pattern Lab stops first and requires a new conscious Start.
- **TB-3 clock/transport:** Start `FA`, continuous Clock `F8` at 24 PPQN and Stop `FC` with the global Pattern Lab tempo. The TB-3 must use `MIDI Clock Source = AUTO`. A sent Start remains visibly unconfirmed because the device does not acknowledge playback state.

## Pattern Generator V5 and the A/B workflow

Pattern Lab treats a bassline as four related layers: **Rhythm, Pitch, Accent and Slide**. Instead of applying unrestricted randomness, it can protect salient notes, preserve selected layers or steps, and search for a candidate at a chosen distance from the source.

The five zones are **Nuance**, **Variante**, **Geschwister**, **Neuinterpretation** (experimental layer replacement) and **Fremd** (experimental generation under source-DNA constraints). A deterministic seed makes a result reproducible when the source, settings and engine version are unchanged.

You can also work without generating anything: **B aus A anlegen** creates an editable copy, and both A and B can be changed directly in the pattern view. Native project format version 2 stores A, B, their values, the selected slot/source, tempo and generator parameters atomically with a previous-version recovery file. Generation history, masks and manual Undo/Redo stacks are session-only.

Pattern Lab is not a DAW or a TB-3 pattern-memory librarian. It never writes to the TB-3's internal pattern memory. The generator starts from an existing source; there is no one-click blank-pattern generator.

[Pattern Generator V5 and direct editing](docs/USER_GUIDE.md#13-pattern-generator-v5-in-detail) · [Complete feature reference](docs/FEATURES.md)

## Screenshots

The curated images below are **historical**, not captures of the accepted U2 interface. They remain as real evidence while current U2 screenshots are prepared.

### S2 Performance layout — historical

![Historical S2 Performance view, commit e756039](docs/screenshots/performance-normal-e756039.png)

### S2 Mini layout — historical

![Historical S2 Mini layout, commit e756039](docs/screenshots/performance-mini-e756039.png)

### Earlier Pattern Lab diagnostics view — historical

![Historical Pattern Lab diagnostics build 3c6e193](docs/screenshots/pattern-lab-diagnostics-3c6e193.png)

*The accepted U2 interface adds the global transport row and direct A/B editor controls, and also refines knobs and effect groups. Current U2 captures remain pending; see the [screenshot plan](docs/SCREENSHOTS.md).*

## System requirements

- **Target platform:** Windows 10/11, 64-bit. The accepted package was built as Release x64 with Visual Studio 2019/v142. Recorded real-hardware evidence names Windows 10 Pro 22H2; Windows 11 is not separately confirmed.
- **Roland AIRA TB-3 (2014)** for hardware functions, connected directly by USB in the tested setup. TB-03, TB-303 and software/PLUG-OUT variants are not supported by this documentation.
- **Microsoft Edge WebView2 Runtime** for Pattern Lab. Without it, the other editor views remain usable and Pattern Lab explains the missing runtime.
- The release package includes the required Microsoft Visual C++ runtime DLLs beside the executable. A machine without any preinstalled WebView2/VC++ runtime has **not** been tested.
- No Node.js, Java, CMake or compiler is needed to run a packaged build.

macOS, Linux, other Windows/driver combinations, MX-1 AIRA Link and split audio/MIDI topologies are not claimed as supported.

## Installation and quick start

1. Extract the **entire** release folder to a writable location. Do not take the executable out of its folder.
2. Keep `PatternLab/` beside `TB-3 Standalone Editor.exe`. Keep the supplied runtime DLLs, licenses and `source/` archive with the package.
3. Connect the TB-3 directly by USB. Stop its sequencer and start at a low monitoring volume. Close other MIDI software and additional editor instances.
4. Start `TB-3 Standalone Editor.exe` without arguments. No device connection or hardware write happens automatically at startup.
5. Open **Device**, choose the same TB-3 input/output port pair, and select **Connect**.
6. Wait until the device chip reads **TB-3** and the initial official-block read has finished. Open ports alone do not authorize writes.
7. Use **Receive** to read and save the current device patch, or open **Pattern Lab** and load an example/MIDI file.
8. Leave **Live-Edit** off while inspecting. Enable it only for deliberate individual parameter changes. `Send` remains disabled in this build.
9. In Pattern Lab, edit A directly, create/mutate B and set **BPM**. In the global transport row, choose `Pattern Lab · Quelle A` or `Pattern Lab · Kandidat B`, then **Start**.
10. To drive the TB-3's internal sequencer instead, set the instrument to `MIDI Clock Source = AUTO`, select `TB-3 · interner Sequencer` and consciously press **Start** again. Switching between TB-3 and Pattern Lab stops the old source first.

For diagnostics, start the same executable from PowerShell with:

```powershell
& ".\TB-3 Standalone Editor.exe" --diagnostics
```

[Complete user guide](docs/USER_GUIDE.md) · [Build from source](docs/BUILD.md) · [Troubleshooting](docs/TROUBLESHOOTING.md)

## Documentation

| Document | English | Deutsch |
|---|---|---|
| GitHub overview | [README.md](README.md) | [README.de.md](README.de.md) |
| Complete feature reference | [FEATURES.md](docs/FEATURES.md) | [FEATURES.de.md](docs/FEATURES.de.md) |
| User guide and Generator V5 | [USER_GUIDE.md](docs/USER_GUIDE.md) | [USER_GUIDE.de.md](docs/USER_GUIDE.de.md) |
| Build and package | [BUILD.md](docs/BUILD.md) | [BUILD.de.md](docs/BUILD.de.md) |
| Troubleshooting | [TROUBLESHOOTING.md](docs/TROUBLESHOOTING.md) | [TROUBLESHOOTING.de.md](docs/TROUBLESHOOTING.de.md) |
| Screenshot inventory and shot list | [SCREENSHOTS.md](docs/SCREENSHOTS.md) | [SCREENSHOTS.de.md](docs/SCREENSHOTS.de.md) |
| Release readiness and licensing checks | [RELEASE_CHECKLIST.md](docs/RELEASE_CHECKLIST.md) | [RELEASE_CHECKLIST.de.md](docs/RELEASE_CHECKLIST.de.md) |
| Changelog | [CHANGELOG.md](CHANGELOG.md) | [CHANGELOG.de.md](CHANGELOG.de.md) |
| U2 functional acceptance | [U2_MANUELLE_ABNAHME.md](docs/U2_MANUELLE_ABNAHME.md) | German original |

Protocol maps, architecture and dated hardware evidence remain available for developers: [PARAMETER-MAP.md](PARAMETER-MAP.md), [SYSEX-MAP.md](SYSEX-MAP.md), [docs/architecture.md](docs/architecture.md), [docs/state-model.md](docs/state-model.md), [docs/testing.md](docs/testing.md) and the public [U2 acceptance report](docs/U2_MANUELLE_ABNAHME.md). Historical planning and acceptance material under `artifacts/` in older revisions is not current user documentation. U3 moved legacy Java/Maven sources and development artifacts out of the active reproducible C++ checkout into an external archive.

## Current status and evidence

The documentation distinguishes four levels: **implemented**, **software-tested**, **confirmed on a specific hardware build**, and **planned/not available**.

- Accepted standalone production commit: `3de45babe949c77eedd865426b9ebec344a2a4e7`.
- Embedded Pattern Lab source: `bfa4897b68017b1eb8b10f898057428999686ba3`.
- Documentation/repository review covered through `192a75e7cb4ba51caab920ae11e66440873a2bcd`; subsequent U3 changes are cleanup/documentation, not another hardware acceptance.
- Final U2-FIX2 manual acceptance on 26 November 2026: **FIX2.01–FIX2.04 PASS; FIX2.05 PASS within the logged scope**. It covered hardware Start/Stop, live tempo, hardware/software switching, Panic and Disconnect/Reconnect.
- Accepted package: `TB3-Standalone-Editor-0.1.0-3de45ba.zip`, SHA-256 `460247bdb1d6136c6f7d65f73dbeb1af0314156230da2bddcb30b418af5a9a24`; ZIP test and all 23 internal checksums passed.
- Final exports contain six `FA` and six `FC`, 75 outgoing Pattern Note On and 75 Note Off, Panic with All Sound Off, and successful Disconnect/Reconnect. Outgoing `F8` ticks are not individually logged; clock acceptance rests on the manual hardware test and software tests, not a claimed complete raw-clock recording.
- The capability report records zero newly measured capabilities and 34 historical `AVAILABLE` entries. Old results are not presented as new measurements.
- Earlier S1/S2/G3 results remain bound to their own commits and are not silently transferred.

### Known limitations

- Whole-patch `Send` is deliberately disabled. Individual supported parameters can be written only through conscious Live-Edit actions after TB-3 identity confirmation.
- There is no import or playback of internal TB-3 pattern memory and no Program Change, pattern/tone selection, factory reset, firmware or bootloader control. The global TB-3 transport starts the pattern already selected on the instrument.
- Live CC values are not all readable through RQ1. Missing device echoes are not simulated; a sent value can remain `WRITTEN` rather than becoming `OBSERVED`.
- `Modulation`, `Expression` and outbound `Pattern Slide`/`Pattern Accent` are not enabled for output. Scatter has no meaningful inbound hardware-gesture mapping.
- Native Pattern Lab A/B playback uses Note On/Off only, without slide CC#102. Only the TB-3 internal-sequencer source generates `FA`/`F8`/`FC`. Software Pattern Lab playback does not follow incoming MIDI Clock.
- Embedded SMF export still writes **source A**, one loop, using the TB-03/TB-3 profile. Playback source B does not change the export target.
- Generation history, masks and manual Undo/Redo stacks are not restored by native persistence. A, B and their current values are restored.
- Pattern Generator V5's broad musical usefulness is not established by technical tests alone. Its distance metric is a guide, not a guarantee of a good bassline.
- The documented title-bar delay remains a non-acceptance-blocking UI issue. The clean-machine test is still open.
- The separate VST3 target does **not** include Pattern Lab or host MIDI/SysEx routing. It must not be treated as equivalent to the standalone application.

See the [release checklist](docs/RELEASE_CHECKLIST.md) for the release-readiness review and remaining checks.

## Besonderer Dank / Special thanks

Ein besonderer Dank gilt **JC ([Dope Robot](https://www.doperobot.com/tb3.html))** für seine grundlegende Reverse-Engineering-Arbeit an der Roland TB-3 und die Veröffentlichung der *Unofficial TB-3 MIDI Sysex Implementation*. Seine Vorarbeit hat die Implementierung der erweiterten LFO- und VCF-Funktionen ermöglicht.

Special thanks to **JC (Dope Robot)** for his pioneering reverse-engineering work on the Roland TB-3 and for sharing his unofficial SysEx implementation with the community. His work made the editor's extended LFO and VCF features possible.

The Extended Layer uses *Dope Robot — Unofficial TB-3 MIDI Sysex Implementation v1.4.1* (23 August 2024). This attribution does not imply DopeRobot's endorsement of this project.

Official protocol behavior is implemented separately from that reverse-engineered layer, using Roland's *TB-3 MIDI Implementation*, version 1.10 (4 July 2014), and the TB-3 Owner's Manual. Source provenance is recorded in [QUELLENLAGE.md](QUELLENLAGE.md) and the code's parameter registry.

The application uses JUCE 9.0.2, Preact, Microsoft WebView2 and the VST3 SDK integrated by JUCE. See [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md). Roland, AIRA, TB-3, JUCE, Bitwig and other named products belong to their respective owners. This is an independent project and is not affiliated with or endorsed by Roland.

## License

The existing project decision licenses the standalone editor, VST3 and Pattern Lab under the **GNU Affero General Public License, version 3 (AGPLv3)**. Copyright (C) 2026 AndyPost. See [LICENSE.md](LICENSE.md) and [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

The published Windows package includes the corresponding editor and Pattern Lab source archives, build instructions and third-party notices. Redistributions must preserve the applicable license and source-offer obligations. The [release checklist](docs/RELEASE_CHECKLIST.md) records the publication scope and remaining checks; no new licensing decision is made here.
