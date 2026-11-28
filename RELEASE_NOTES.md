# TB-3 Standalone Editor 0.3.0

This release combines R1 safe preset management and R2 pattern workflows, including the persistent five-block transfer previously accepted on a real TB-3. The Windows package is distributed as a GitHub Release asset; the public Git repository contains only standalone source code and documentation.

## Included

- Name-independent patch IDs, source/digest-checked Save/Save As, confirmed replacement, atomic recovery, Trash/Restore, Rename, Duplicate and lossless metadata.
- Step guide directly from current A/B without a backup: one local Markdown file only, with no PRM/manifest output or MIDI access.
- Strict byte-identical PRM processing and separate A/B PRM export with complete 64-file backup validation, SHA-256 manifest and target guards; PRM re-import still requires preview and confirmed target.
- Direct transfer to the pattern buffer currently selected on the instrument: five DT1 messages totaling 196 bytes, read-before-write, confirmed TB-3 identity and target slot, plus complete live read-back.
- Guided permanent saving: after live verification, press **REALTIME REC exactly once** at STOP; REALTIME REC ON, PLAY/STOP blinking, display `rEC`. No notes, no START/STOP and no second press. Perform a regular cold start directly from `rEC`, then select another slot and the target again.
- Offline Pattern Lab bundle, WebView2 UI, VC++ runtime DLLs, licenses and corresponding source.

## Acceptance

SYSEX-P6 confirmed a deterministic 17-step transfer on test slot 34 with changes in all five blocks: exact 196 bytes, complete live and cold read-back after a regular cold start, exact expected final PRM and **63/63 byte-identical non-target slots**. No restore or manual note entry was part of this transfer.

The integrated release build passes **20/20 CTests** and **27/27 real offline EXE WebView self-tests**. See `RELEASE_INFO.txt` for details and `SHA256SUMS.txt` for every packaged file hash.

## Getting started

1. Extract the complete ZIP to a writable location; do not separate the EXE from its folder.
2. Start `TB-3 Standalone Editor.exe`. Keep `PatternLab/` beside it.
3. Pattern Lab requires Microsoft Edge WebView2 Runtime. The rest of the editor remains usable without it.
4. Back up important device data before pattern transfers and follow `docs/USER_GUIDE.md`.

## Limits

- Hardware acceptance specifically used slot 34; other slots were not individually tested.
- F2/F3/F4 are confirmed at wire and PRM level. Musical F2 Slide/Tie and F4 Accent semantics follow the existing R2 mapping and were not independently re-accepted acoustically.
- REALTIME REC is not a general save-only button; the released workflow is the P5/P6 sequence described above.
- Clean-machine behavior without preinstalled WebView2/VC++ runtime remains separately untested.
- No automatic retry, PRM restore or replay after reconnect.
