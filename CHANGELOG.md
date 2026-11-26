# Changelog

[Deutsch](CHANGELOG.de.md)

## 0.1.0 — Functional acceptance passed; public release still open

Functionally accepted production candidate: `3de45babe949c77eedd865426b9ebec344a2a4e7` (26 November 2026). Embedded generator: `bfa4897b68017b1eb8b10f898057428999686ba3`. Documentation/repository review through `192a75e7cb4ba51caab920ae11e66440873a2bcd`.

### U2 — Direct pattern editing and global transport

- Edit source A and candidate B directly in the pattern view: Gate/Tie/Rest, Pitch, octave, Accent, Slide, Rotate, Transpose and Last Step 1–64.
- `B aus A anlegen` creates an editable copy without generation. A edits enter generation history; B has independent manual Undo/Redo.
- Locks and step masks affect only automatic mutation/neighbors, not manual edits. Distances are recalculated from current A/B values.
- Native project format version 2 stores A, B, slot/source, tempo and generator parameters with atomic previous-state recovery; version 1 remains readable.
- Global transport row on every tab with Start/Stop, status and TB-3 internal, Pattern Lab A or B. A↔B at the loop boundary; hardware/software switching stops safely and requires a new conscious Start.
- TB-3 internal sequencer: `FA`, continuous `F8` at 24 PPQN using global Pattern Lab tempo, and `FC`. Requires `MIDI Clock Source = AUTO`; Start remains marked unconfirmed.
- KEEP/Verwerfen consistently returns selection to A when selected B is removed.

### U1 — Controls and layout

- Refined knobs with integer steps, threshold/Shift stability and Shift fine adjustment.
- Oscillator switch/level pairs with separate areas and two trust lines.
- Distortion, EFX 1 and EFX 2 in separate group rows with documented type names including Bypass; genuinely unused slots hidden without placeholders.
- Extended safety panel moved into Sound; responsive editor controls and Neuinterpretation without word wrapping.

### U2-FIX2 — Functional acceptance

- FIX2.01–FIX2.04 `PASS`, FIX2.05 `PASS within the logged scope`: hardware Start/Stop, live tempo, hardware/software switching, Panic and Disconnect/Reconnect.
- Final exports contain six `FA`/`FC`, 75 outgoing Pattern Note On/Off, Panic with All Sound Off and successful reconnect. Outgoing `F8` is not individually logged.
- Package `TB3-Standalone-Editor-0.1.0-3de45ba.zip`, SHA-256 `460247bdb1d6136c6f7d65f73dbeb1af0314156230da2bddcb30b418af5a9a24`; ZIP test and all 23 internal checksums passed.
- Evidence: [docs/U2_MANUELLE_ABNAHME.md](docs/U2_MANUELLE_ABNAHME.md).

### U3 — Repository cleanup

- Legacy Java/Maven sources, wrappers and development/evidence artifacts moved from the active reproducible C++ checkout into an external archive.
- Public U2 acceptance and diagnostic evidence retained under `docs/`; historical links repaired.

### Existing feature base

- Native JUCE 9 standalone editor with Performance, Sound, Effects, Library, Device and Pattern Lab views.
- MIDI port selection, identity confirmation, official RQ1 reads, Receive, reconnect comparison and no-replay recovery.
- Official sound, Distortion and dynamic EFX parameters plus opt-in Extended LFO/VCF reads and verified LFO Retrigger write path.
- Local `.tb3patch` library with search, tags, favorites, comparison and atomic saves.
- Pattern Generator V5 with MIDI/JSON import, four layers, five distance zones, seeds, masks, Nuance Explorer, history and SMF export.
- Windows package layout with Pattern Lab, app-local VC++ runtime, third-party notices and corresponding-source archives.
- English and German repository/user documentation.

### Restrictions and known issues

- Whole-patch Send remains disabled; no internal TB-3 pattern-memory writes, pattern/tone selection or host MIDI/SysEx in VST3.
- Pattern Lab A/B does not follow incoming MIDI Clock; `FA`/`F8`/`FC` exists only for TB-3 internal.
- A and B persist; generation history, masks and manual Undo/Redo stacks are not restored.
- SMF export still writes source A with one loop regardless of playback selection.
- Title-bar delay remains a non-acceptance-blocking issue. Clean-machine test, final screenshots, rights/package review and public source checks remain before distribution.

See [docs/RELEASE_CHECKLIST.md](docs/RELEASE_CHECKLIST.md) before publishing.
