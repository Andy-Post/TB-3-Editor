# TB-3 Standalone Editor · User Guide

## language

en

## ui

### title

TB-3 Standalone Editor · User Guide

### sub

Version {version} · Interactive and offline

### search

Search the guide

### navigation

Tasks

### stepsHeading

Step by step

### visualHeading

Screenshots and markers

### legendClick

Numbers in the screenshots match the written steps.

### empty

No matching tasks.

### noGraphic

Follow the steps above for this task.

### cropNotice

Original capture from an earlier build · unchanged image area

### language

Language

### zoom

Enlarge screenshot

### close

Close

### details

View details

### skip

Go to task

### pending

A screenshot from the release build is pending.

### notesHeading

Additional notes

### quick

- Connect
- Save a patch
- Open a bassline
- Generate a variation
- Step guide
- MIDI help

## categories

### start

Getting started

### sound

Sound editing

### library

Patch library

### pattern

Pattern Lab and Generator V5

### transfer

Playback and pattern transfer

### help

Troubleshooting and diagnostics

## install

### title

Install the editor and find your way around

### summary

Extract the Windows x64 release and explore the views before working with the TB-3.

### steps

1. Extract the complete ZIP to a writable folder. Keep the executable, runtime DLLs, PatternLab folder, licenses and source archive together.
2. Start TB-3 Standalone Editor.exe. Pattern Lab requires Microsoft Edge WebView2 Runtime.
3. Open views from the left navigation. Where space is tight, Mini shows P, S, E, L, D, PL and PN for Performance, Sound, Effects, Library, Device, Pattern Lab and Panic.
4. Check that Live-Edit is off in the header. The device connection and transport are idle at startup.

### notes

- The target is Windows 10/11 x64. Recorded hardware testing used Windows 10 Pro 22H2. A clean machine without the preinstalled runtimes is untested.

## connect

### title

Connect the TB-3 and read its values

### summary

Connect a Roland AIRA TB-3 directly by USB. The screenshot shows the offline port controls.

### steps

1. Stop the hardware sequencer, lower monitoring volume and close other MIDI applications. Set the TB-3 to channel 2.
2. Open Device and choose Refresh ports if needed.
3. Select the matching TB-3 input and output ports.
4. Click Connect and wait for the TB-3 identity badge and the initial read to finish.
5. Stop playback before using Read all readable. Enable Auto reconnect if needed. Reconnecting never replays previous edits.

## offline

### title

Prepare a session without the device

### summary

Use the Library and Pattern Lab in an isolated folder for a hardware-free session.

### steps

1. Launch the EXE with --offline-data-dir and an absolute, separate folder in quotes. Drive roots and the production default folder are rejected.
2. Open Library for local patches.
3. Open Pattern Lab, load an example and edit A or B. This mode blocks MIDI ports and output.

## performance

### title

Use the Performance controls deliberately

### summary

Cutoff, Resonance, Accent, Effect and Envelope X/Y let you shape the sound on the device.

### steps

1. Open Performance and inspect the values and trust lines. A dash means unknown.
2. Enable Live-Edit only after device identity and the initial read are confirmed.
3. Change one enabled knob or one axis of the Envelope pad. Tuning has a write path. Scatter Type/Depth stay locked without a confirmed write path.
4. Turn Live-Edit off again for inspection. Whole-patch Send is locked.

### notes

- READ/VERIFIED indicate values confirmed by reads. WRITTEN means sent. ASSUMED means local or recovered. Check pending changes or conflicts before writing again.

## sound

### title

Set oscillators and the sound envelope

### summary

The Sound tab groups the official oscillator and sound parameters.

### steps

1. Open Sound with a confirmed connection.
2. With Live-Edit, enable the desired Saw, Square, White Noise and Pink Noise switches and set their separate levels.
3. Adjust Decay and Volume. Check the displayed trust state and turn Live-Edit off when done.

## effects

### title

Set distortion, delay and other effects

### summary

The selected types determine which parameters appear in Distortion, EFX 1 and EFX 2.

### steps

1. Open Effects after confirming the connection. Enable Live-Edit when you intend to change values.
2. Select the Distortion type for bypass or an overdrive/distortion sound. Adjust the visible controls for that mode.
3. Choose EFX 1 and EFX 2 independently, for example Delay and Reverb. Adjust the named parameters. Bypass hides the slots. An unknown type leaves only safe type selection available.

## extended

### title

Read the Extended Layer and edit LFO Retrigger

### summary

The optional VCF and LFO values are reverse engineered. Back up the TB-3 and know how to restore it before trying a write.

### steps

1. In Sound, scroll to the Extended safety area.
2. Turn on Enable Extended Layer. The toggle alone sends nothing.
3. Stop playback and choose Extended lesen with the device confirmed. Violet EXT panels show stored patch values.
4. With Live-Edit enabled, change only LFO Retrigger. VCF Cutoff/Resonance and the other Extended values are read-only.

## patch-save

### title

Save the working state as a patch

### summary

Save As creates a new .tb3patch. Save can replace the working reference after confirmation.

### steps

1. Choose Save As, enter a name and save a new copy.
2. Use Save for the current working reference. List selections and filters leave this target unchanged.
3. Check the named target and confirm Replace only for the intended patch. The previous version goes to Trash. A missing or externally changed reference falls back to Save As.

### notes

- Both operations are local. Complete means the required values are known. A patch may be Partial if it contains live CC values that could not be read.

## patch-receive

### title

Receive a patch from the TB-3

### summary

Receive reads the complete official blocks before creating a new local file.

### steps

1. Connect the TB-3, wait for identity confirmation and stop playback.
2. Click Receive and wait for the result.
3. Find the new entry in Library. Incomplete reads, invalid data and timeouts save no file. A successfully received patch can still be Partial.

## patch-find

### title

Find, compare and load patches locally

### summary

Prepare a sound in the working state and inspect differences before editing the instrument.

### steps

1. Search Library by name, category, tags or notes.
2. Use Favorites only to narrow the results if needed.
3. Select a patch and read the comparison of differing patch, working and trust values.
4. Choose Load locally to validate the patch and adopt known values locally. It sends no MIDI. Missing values stay unchanged and without a patch reference.

## patch-metadata

### title

Name, tag and duplicate patches

### summary

Use metadata to find patches and Duplicate to make an independent copy.

### steps

1. Select a patch and open Metadata. Edit the name, comma-separated tags, Favorite, category or notes and save.
2. Use Rename to change only the name.
3. Choose Duplicate for an independent file with a new ID and the original sound data.

## patch-restore

### title

Trash and restore a patch

### summary

Trash is a local recycle bin with no automatic purge. It also holds older versions from Save.

### steps

1. Select a patch, click Trash and confirm Move to Trash.
2. Select an entry in the trash list and click Restore.
3. If the target filename already exists, Keep both restores under a new name. Abort leaves both files unchanged.

## data-recovery

### title

Back up patch files and recover a session

### summary

The editor saves the working state every five seconds and on regular shutdown.

### steps

1. Back up .tb3patch files from %APPDATA%/TB3Editor/Library with Explorer. TB3EDITOR_DATA_DIR can relocate the data root.
2. Copy patches into Library as needed, then change search/filter or restart to refresh.
3. After a restart, inspect recovered values and intentions. They are unconfirmed and are never resent automatically.
4. Keep broken .bad files for diagnosis and check permissions, disk space and other running instances. PatternLab contains current.tb3pattern and previous.tb3pattern.

## first-pattern

### title

Open your first bassline

### summary

Load an existing bassline as source A. You can inspect and edit its steps offline.

### steps

1. Open Pattern Lab and wait for the embedded view.
2. Use Beispiele … for a supplied pattern or LOAD for your own file.
3. Set BPM between 40 and 300.
4. Inspect Pitch, Gate, Accent and Slide in A. Use global transport to hear it on the TB-3.

## midi-import

### title

Import and check a MIDI bassline

### summary

A monophonic clip with 16 or 32 sixteenth-note steps is a good starting point.

### steps

1. Set Accent ≥, initially 100, then choose SMF importieren… and a .mid/.midi file (format 0 or 1, up to 128 KiB). LOAD also accepts MIDI.
2. For polyphony, explicitly choose highest or lowest note per step. For clips over 32 steps, explicitly choose the first 32 if appropriate.
3. Review Importannahmen for quantization, durations/ties, accent, slide, root and detected repetition.

### notes

- Microtiming, swing, exact velocity and per-note gate are lost. Same-pitch slides can re-import as ties.

## json-import

### title

Load a pattern or project JSON file

### summary

A JSON project can supply history for this session. The native working file keeps a different set of data.

### steps

1. Choose LOAD and an .apl.json or .apl-project.json file.
2. Check source A and any loaded project history.
3. Back up the native current.tb3pattern when needed. Version 2 stores A/B, selected slot and source, tempo and generator settings. Version 1 remains readable.

### notes

- The native file does not restore generation history, masks or manual Undo/Redo stacks on restart.

## direct-edit

### title

Edit A and B by hand

### summary

Shape a bassline one step at a time or make an independent candidate copy with B aus A anlegen.

### steps

1. Load A. Edit A directly or choose B aus A anlegen.
2. Select a step or click the grid. The pitch area sets a note. Gate cycles Rest → Note → valid Tie → Rest. Accent and Slide have separate cells.
3. Use Pitch, Octave, Rotate, Transpose and Last Step. Length is 1–64. Extending appends rests and shortening is undoable.
4. Use the selected side’s Undo/Redo. Edits to A create new history nodes. B has its own manual undo stack.

### notes

- A tie on the first step or after a rest normalizes to a rest. Manual edits remain available with masks on.

## mutate

### title

Generate a variation with Generator V5

### summary

MUTATE develops candidate B from A. Distance gives you a reference when listening.

### steps

1. Set Abstand to 5–120%. Start with Variante (25–35%, default 30%). Use Nuance (10–15%) for small edits or Geschwister (45–60%) for greater independence. Gaps use the nearest zone.
2. Set Seed (default 7) and rhythm semantics. step-fest binds Pitch/Accent/Slide to their step. 303-Liste places the ordered note list over the new timing.
3. Click MUTATE or press M.
4. Inspect B, highlighted differences and D (Rhythm/Pitch/Accent/Slide). Material-D additionally accounts for rotation and limited transposition.

### notes

- 100% is the median distance over 300 deterministic reference patterns with matching length and scale. For reproducibility record source, seed, distance, semantics, swap mode, masks and engine version.

## locks

### title

Limit a fill to the last four steps

### summary

Layer locks and the step mask preserve the rest of the bassline.

### steps

1. Load 16 steps and lock Pitch with [L] to preserve the notes. Other [L] buttons protect Rhythm, Accent or Slide.
2. Drag across step numbers 13–16.
3. Choose Nuance and try seeds with MUTATE. Audition the best result and accept it with KEEP.
4. Use Maske zurücksetzen to clear the locks and range.

### notes

- Nuance, Variante, Geschwister and Nuance Explorer honor the mask. Neuinterpretation and Fremd ignore it. An unreachable target is reported with the achieved or estimated maximum distance.

## neighbors

### title

Find a small edit in Nuance Explorer

### summary

Browse distinct valid neighbors, each exactly one edit away from A.

### steps

1. Open Nuance Explorer in Pattern Lab.
2. Select all layers or choose Rhythm, Pitch, Accent or Slide.
3. Use ←/→ to browse neighbors in distance order. Inspect the change in B before accepting it.

## reinterpret

### title

Revoice a groove or rephrase a motif

### summary

Neuinterpretation (70–85%) and Fremd (95–120%) are experimental zones and ignore layer locks and step masks.

### steps

1. In Schichttausch, pick Rhythmus behalten / Pitch ersetzen, Pitch behalten / Rhythmus ersetzen or Rhythmus + Accent behalten / Pitch ersetzen.
2. Try several seeds with MUTATE and compare groove, emphasis or phrasing with A. For a closer result, try Variante with Pitch locked.
3. Choose Fremd to regenerate every layer within A’s broad density, note vocabulary and articulation. The swap selector has no effect in this zone.

## keep-history

### title

Audition, keep and revisit candidates

### summary

You can edit B and play it on the TB-3 before using KEEP.

### steps

1. Use A/B or Tab in Pattern Lab to select B. If A is playing the switch occurs at the loop boundary.
2. Use KEEP or Enter to promote B to source A and add a history node.
3. Alternatively choose Verwerfen or press Esc to discard B. If B was selected, KEEP or discard returns the source to A.
4. Use Undo/Redo or a history node for A. B has its own manual stack. Export useful A versions and record generator settings for repeatable song sections.

## play-pattern

### title

Audition A or B on the TB-3

### summary

Use global transport from any tab. Pattern Lab plays MIDI notes with accent velocity and a brief legato overlap for slide.

### steps

1. Connect the TB-3, confirm identity and set the tempo in Pattern Lab.
2. Choose Pattern Lab · Quelle A or Pattern Lab · Kandidat B in the global source field. B must exist.
3. Press global Start, or Space with focus in Pattern Lab. A/B switches at the next loop boundary.
4. Press global Stop to finish. Use Panic for stuck notes. Stop before Receive or Read all readable.

### notes

- In normal mode, Start authorizes the playback session. With --diagnostics, playback also needs hardware release. Changing tabs does not stop playback.

## clock

### title

Start the internal TB-3 sequencer with MIDI Clock

### summary

The editor sends transport and clock. Select the pattern on the TB-3 itself.

### steps

1. Set MIDI Clock Source on the device to AUTO and select the desired hardware slot.
2. Choose global TB-3 · interner Sequencer. Switching between Pattern Lab and TB-3 stops the old source.
3. Press Start again deliberately. Clock runs at the Pattern Lab tempo, 24 PPQN. Status reports the sent start as unconfirmed.
4. Press Stop to end transport and clock. Panic also sends All Sound Off.

### notes

- The editor does not follow incoming DAW clock. There is no automatic playback on startup or reconnect.

## smf-export

### title

Export A as a MIDI file for your DAW

### summary

Native SMF export renders source A using the TB-03/TB-3 file profile for a MIDI track.

### steps

1. Check A and BPM. Use KEEP first if you want to export B.
2. Choose SMF exportieren… above the embedded view.
3. Save a .mid file and confirm overwrite only when intended.
4. Import into your DAW and route to MIDI channel 2 for the TB-3.

### notes

- The file holds one loop, format 0, 96 PPQ, channel 1, velocity 64/127, 50% gate, 10% slide overlap and CC#102 at slide targets. Live A/B playback uses channel 2 without that slide CC.

## step-guide

### title

Create a step guide for manual entry

### summary

In 0.3.0, Step-Anleitung… saves a single Markdown file directly from A or B. It requires no backup.

### steps

1. Select native A or B and the bank/place target. This selection is independent of playback. B must exist.
2. Click Step-Anleitung… and save STEP-GUIDE.md or your own .md filename.
3. Open the file and verify source, target and steps. Let pending edits synchronize first.
4. Enter the steps on the TB-3 in its usual STEP REC mode and check the result on the instrument.

### notes

- Supported patterns use 1–32 steps, a normal or triplet grid and applicable MIDI pitches 12–96 (C0–C6). Invalid ties, pitch, grids or lengths are rejected without output. This sends no MIDI.

## prm-export

### title

Create a PRM comparison file from a complete backup

### summary

PRM exportieren… prepares the expected state of one target slot in two local files.

### steps

1. Make a full USB backup with 64 PRM files. Choose native A/B and check the bank/place. The default is slot 34, bank 5 / place 2.
2. Click PRM exportieren…, choose the backup folder and then a new empty output folder.
3. Check manifest.json and the one target file TB3_PTN<n>.PRM. SHA-256 checks cover the full backup. The target template preserves GATE_WIDTH, BANK, PATCH, inactive steps and latent rest pitches.
4. After manual entry, make a fresh full backup for the expected/actual comparison. The single export is not a restore file.

### notes

- The manual guide’s step limits apply. Source-side F2 is Slide/Tie, F3 Rest and F4 Accent. The original backup stays intact. The export performs no restore and sends no MIDI.

## prm-import

### title

Import a PRM file into A or B

### summary

Re-import validates one file and previews the step sequence before applying it to the selected side.

### steps

1. Select native target A or B and open one PRM file with PRM importieren….
2. Inspect the preview and confirm the shown A/B target only if the step sequence matches.
3. Check the imported pattern in the grid. The other pattern and playback source are preserved. Cancelling or opening invalid input changes nothing.

## sysex-transfer

### title

Transfer a pattern directly and save it on the device

### summary

The confirmed SysEx route works on the TB-3’s currently selected pattern buffer. The editor’s slot selector cannot verify or change the device selection.

### steps

1. Back up important patterns. Choose A/B and the target in the editor and select that exact slot on the TB-3. Set Pattern Lock to OFF and stop its sequencer.
2. Choose Aktuellen Slot lesen… and confirm the target and five read blocks. Do not change slots afterward.
3. Confirm DT1-Schreiben bestätigen… and its warning. Wait for live read-back of all five DT1 blocks (196 bytes). Never resend after a mismatch or error.
4. At STOP, press REALTIME REC exactly once. The display shows rEC. Play no notes, avoid PLAY/STOP and do not press a second time.
5. Disconnect USB/MIDI directly from rEC and perform a regular cold start. Select a different slot then the target. Verify persistence with another RQ1 and a full backup.

### notes

- Persistence and 63 unchanged non-target slots were verified for test slot 34. Other slots were not individually accepted. The editor performs no automatic retry or restore.

## midi-help

### title

Resolve port, read and trust issues

### summary

Check the physical connection first, then inspect the status of the affected value.

### steps

1. Check power, direct USB, drivers and competing MIDI apps. Use Refresh ports and select the matching pair.
2. If identity remains pending, check the ports again. For Not a TB-3, disconnect and choose the correct pair. For reconnect loops, try with Auto reconnect off.
3. Stop playback. Wait for the initial read and any operation to finish. Try Read all readable again once stable. Some CC-only values remain a dash.
4. For WRITTEN, pending values or conflicts, compare the read value with the local intention in Inspector. Resend a single value only deliberately with Live-Edit and confirmed identity.

## runtime-help

### title

Fix startup errors or a blank Pattern Lab

### summary

Check the complete package and the embedded editor’s runtime first.

### steps

1. For a missing DLL, extract the complete release again and check for the supplied runtime files beside the EXE.
2. Install Microsoft Edge WebView2 Runtime if it is missing. For a missing bundle, check PatternLab/index.html and its assets within the release folder.
3. If the view stays blank, wait for initialization, check diagnostics and the bundle, and try the reload control available with --diagnostics. Back up data before manual repairs.

## play-help

### title

Check silence, stuck notes or a disabled Start

### summary

Check separately whether the editor sends MIDI and whether you can hear audio from the TB-3.

### steps

1. If Start is disabled, verify TB-3 identity and data for the selected source. In --diagnostics also check hardware release.
2. If there is no sound, check channel 2, the audio output, volume and MIDI Clock Source = AUTO for the internal sequencer. For B, verify it exists and wait for the loop boundary.
3. For stuck notes, use Stop then Panic. Restart deliberately after checking device stability and mode.
4. For DAW MIDI, check routing and channel 2. Capture diagnostics if the fault persists.

## pattern-help

### title

Diagnose import and generator failures

### summary

Simplify the clip or generator constraints and check that A is a valid source.

### steps

1. Check the format and MIDI note content on import failure. Export a monophonic 16- or 32-step clip or confirm options for polyphony and excess length.
2. If MUTATE makes no change, check A, distance, seed and locks. Relax a lock or widen the step range if the target is unreachable.
3. Reusing a seed also requires the same source, distance, rhythm semantics, swap mode, masks and engine version. Start with an existing pattern or example.

## diagnostics

### title

Collect diagnostics for a reproducible issue

### summary

Inspector, MIDI Monitor and the capability report complement the visible status messages.

### steps

1. Start the EXE with --diagnostics and reproduce the issue in as few steps as possible. Hardware playback requires explicit release.
2. Inspect trust, origin, pending values, reference and conflicts in Inspector. Use Raw expert mode in MIDI Monitor if protocol details are needed.
3. Export diagnostics writes capability-report.txt and session-log.txt to the data root. For recurring timeouts, check the diagnostics Read timeout setting.
4. Record the app and Windows versions, wiring, steps and status. Review the log for private information before sharing.

## transfer-help

### title

Troubleshoot rejected step guides, PRM or SysEx

### summary

Read the native status line to see which operation stopped. Keep the working state and backup intact until you know the cause.

### steps

1. Check A/B and let pending Pattern Lab changes synchronize. B must exist.
2. For the step guide and PRM export, check length (1–32), grid and valid ties/pitches. A rejected PRM import preserves both patterns.
3. For PRM export use all 64 PRM files and a separate, new empty output folder. For the step list alone, use Step-Anleitung….
4. After a SysEx error, read-back mismatch or uncertain device slot, avoid confirming writes or retrying the transfer. Record the state and follow the direct-transfer verification steps.

### search

validation, missing backup, export blocked, transfer error, target slot
