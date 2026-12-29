# Changelog

[Deutsch](CHANGELOG.de.md)

## Unreleased

- External clock input recovers by itself after its USB device (or another MIDI device) was re-enumerated; reception only, nothing is armed, started or sent (Issue #3, F-01).
- The Pattern Lab BPM field hands on complete values from 40 to 300 only. Typing a tempo no longer runs the TB-3 clock at 1 or 13 BPM in between, which stopped the instrument (Issue #3, F-02; already present in 0.3.0).
- External MIDI Clock ([Issue #3](https://github.com/Andy-Post/TB-3-Editor/issues/3)): selectable clock source and independent input-only clock port; Pattern Lab A/B follows `F8`/`FA`/`FB`/`FC` phase-locked; the TB-3 sequencer source relays the external clock to the TB-3 instead of generating one. User acceptance with a Roland MX-1 as master and a TB-3 passed on 29 Dec 2026.
- Preset management (UX-001/UX-002, [#4](https://github.com/Andy-Post/TB-3-Editor/issues/4), [#5](https://github.com/Andy-Post/TB-3-Editor/issues/5)): Receive stored the hardware sound under the name of a preset that had only been loaded locally, hence duplicate entries with different effects. Receive now only takes the hardware sound into the editor (proposed name `TB-3 Receive <date time>`, no file); only `Save`/`Save As` creates a new preset, never over the preset loaded before. Receive and Load ask when unsaved changes would be replaced. Library lists equally named presets with origin, date and ID tail; `Save As` under an existing name asks first; new files get `createdAt`. `Load locally` is now `Load`; with a confirmed TB-3 it transfers after confirmation with read-back and EFFECT target restore, otherwise it reports `TB-3 unverändert`.
- Whole-patch transfer released in the product (`Load` with transfer, `Send`) after the passed user acceptance of build `06d613b` on 12 Dec 2026 (8/8 sent, 4/4 blocks identical, EFFECT target confirmed, listening test and device memory protection confirmed). The acceptance-build switch `TB3_PATCH_TRANSFER_ACCEPTANCE` is gone.
- Second hardware acceptance (build `5c8f4f0`) found Decay read back as 93 instead of 127: CC 13 (Env Mod Y) overwrites PATCH Decay and CC 17 (Effect) the assigned EFFECT target. A transfer now sends as controllers only Cutoff, Resonance, Env Mod X and Accent. Receive reads these four from the active sound (RQ1 only) and leaves every other controller value out, so values of an earlier sound or of the recovery file never reach a received preset. New reversible probe `tools/ux001_cc_probe.py`.
- After the failed hardware acceptance of 12 Dec 2026: a Load transfer stopped on presets saved while the TB-3 sequencer ran (Pattern Slide/Accent are device output and cannot be written) and still reported the EFFECT target as confirmed. Pattern Slide/Accent are no longer saved, are skipped by a transfer and never count as unsaved changes. An incomplete transfer reports `EFFECT-Ziel NICHT übertragen`, and after a complete transfer the EFFECT target is always read again. Receive asks only about local edits. Receive, Load and Save appear as `Workflow:` lines in the session log. The diagnostics export shows the complete folder path for copying and can open the folder. New reversible hardware probe `tools/ux001_probe.py`.
- Performance can reassign the physical EFFECT knob target in the active sound buffer (Live-Edit, known original target): preflight read, a two-byte write and a full-block read-back verification. User acceptance confirmed that the knob then controls VCF Cutoff and that the original target can be restored. The target is stored as an optional preset field (Receive reads it once) and carried by Save and Load. The restore after a whole-patch transfer uses the same verified path ([Issue #5](https://github.com/Andy-Post/TB-3-Editor/issues/5)). Older presets without it never write.

## 0.3.0 — R1+R2 standalone release

- Step guide created immediately from current A or B independently of playback and without a backup: one local Markdown file only, no PRM/manifest output and no MIDI output.
- Separate PRM export with explicit bank/place and unchanged safety checks: complete 64-file backup, SHA-256 manifest, protected target template and a new empty output directory; no step guide, no restore and no MIDI output.
- Strict PRM parser/serializer preserving the real 64-file corpus byte-for-byte, including line endings, metadata, inactive steps and latent rest pitches. Source-side F2 Slide/Tie, F3 Rest and F4 Accent, with explicit grid, length and pitch guards.
- Previewed PRM import into confirmed A/B targets, preserving the counterpart pattern and playback source. Pending bridge edits block stale exports; cancellation and invalid input change nothing.
- `--offline-data-dir` selects an isolated data root and blocks real MIDI enumeration, port opening and sends.
- New CTest gates `tb3_r2_prm_roundtrip`, `tb3_r2_mapping`, `tb3_r2_ab_selection`, `tb3_r2_target_guard`, `tb3_r2_no_midi` and `tb3_r2_import`. All 20 integrated baseline/R1/R2/VST3-foundation tests and the real offline WebView self-test passed for the release binary. The public standalone-only source tree omits internal VST3 development files.
- Direct pattern SysEx based on Dope Robot Editor 2.21: five DT1 blocks totaling 196 bytes, original RQ1 frames including pitch request size 50, single-step DT1, read-before-write, confirmed identity/slot and live verification through the existing MIDI stack. Released productively after SYSEX-P6 with guided REALTIME REC/cold-start saving.
- Operator-run SYSEX-P4 on slot 34: baseline RQ1 and one separately released step-1 pitch DT1 confirmed live 36→37 and 63/63 unchanged non-target slots in the live backup. The target PRM after the first power cycle remained byte-identical at pitch 36: persistence **FAIL**; stopped before regular cold read, with no retry or restore.
- SYSEX-P5 with Roland-researched REALTIME REC storage action: one press at STOP after the SysEx DT1 opened `rEC` record standby; without notes or running recording, pitch 37 persisted through a regular cold start, RQ1 and final PRM, with 63/63 unchanged non-target slots.
- SYSEX-P6 confirmed the complete deterministic 17-step, five-block transfer on slot 34: exact 196 bytes, all five live/cold blocks, final PRM and 63/63 non-target slots. Product release includes confirmed target slot and guided REALTIME REC/cold-start saving; F2/F4 wire mapping confirmed, musical semantics remain a separate R2 mapping boundary.
- P2 USB restore and the earlier external-MIDI articulation route remain historical failures and are not used. The persistent five-block transfer is accepted through P6; guided panel entry remains available as an alternative. Original-state restoration is not part of this release.

## 0.2.0 — R1 scope, fully included in 0.3.0

### Safe preset management

- New patches, Receive and duplicates allocate free, name-independent IDs; equal or similar names and Unicode do not collide.
- Library entries carry their actual source path and SHA-256 digest. Manually renamed files, duplicate legacy internal IDs and Windows case-insensitivity remain safe; traversal, symlink/reparse and recovery targets are rejected.
- `Save` confirms the concrete loaded/saved target independently of selection and filtering. Stale or deleted references lead to `Save As`; cancellation and errors preserve both file and dirty/working state.
- `Save As` uses the working state, while `Duplicate` uses the selected saved patch. Rename and metadata preserve IDs, raw blocks, Performance, Extended, Complete/Partial, origin, old timestamps and compatible unknown JSON fields.
- Same-volume Trash with unique entries, original bytes and original filenames. Restore works after restart, with `Keep both` or `Abort` on conflict and no automatic purge. Replace backs up the expected previous version and verifies it again immediately before the atomic commit.
- Recovery stores the working reference's filename and digest; selection, working data and hardware state stay separate. Library actions emit no MIDI and are not replayed after reconnect.
- Visible Save/Save As, Rename, Duplicate, Metadata, Trash and Restore actions in Full/Compact/Mini; Library content scrolls in small windows.

### Software evidence and limits

- New individually runnable CTest cases: `tb3_r1_identity`, `tb3_r1_trash`, `tb3_r1_save_targets`, `tb3_r1_failure_atomic`, `tb3_r1_metadata`, `tb3_r1_no_midi`.
- Tests use only isolated temporary libraries and fake transport, including injected write failures, locked files, real no-clobber/replace races, fixture hashes and a playback control run.
- Local release candidate, not a publication or new hardware acceptance. Clean-machine behavior and final package/controller checks remain separate. Historical 0.1.0 hardware evidence is unchanged.

## 0.1.0 — Functional acceptance passed; historical public release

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
- The historical acceptance results remain summarized here; raw hardware evidence is not part of the public source tree.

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

- In 0.1.0, whole-patch Send remained disabled; internal pattern-memory writes and pattern/tone selection were not available.
- Pattern Lab A/B does not follow incoming MIDI Clock; `FA`/`F8`/`FC` exists only for TB-3 internal.
- A and B persist; generation history, masks and manual Undo/Redo stacks are not restored.
- SMF export still writes source A with one loop regardless of playback selection.
- Title-bar delay remains a non-acceptance-blocking issue. Clean-machine test, final screenshots, rights/package review and public source checks remain before distribution.

See [docs/RELEASE_CHECKLIST.md](docs/RELEASE_CHECKLIST.md) before publishing.
