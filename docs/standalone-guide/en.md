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

Set up the complete editor once so you can switch between sound editing, presets and the bassline generator. You can explore the interface before connecting your TB-3.

### steps

1. Extract the complete ZIP to a writable folder. Keep the executable, runtime DLLs, PatternLab folder, licenses and source archive together.
2. Start TB-3 Standalone Editor.exe. Pattern Lab requires Microsoft Edge WebView2 Runtime.
3. Open views on the left: Performance for live controls, Sound for the basic tone, Effects for effects, Library for sounds, Device for connection, Pattern Lab for basslines and Panic as an emergency stop. When space is tight, Mini shows P, S, E, L, D, PL and PN.
4. Check that Live-Edit is off in the header. The device connection and transport are idle at startup.

### notes

- The target is Windows 10/11 x64. Recorded hardware testing used Windows 10 Pro 22H2. A clean machine without the preinstalled runtimes is untested.

## connect

### title

Connect the TB-3 and read its values

### summary

To view and change your TB-3’s settings on the computer, the editor must recognize the correct instrument and read its values. Connect your Roland AIRA TB-3 directly by USB; the screenshot shows the port selection without an active connection.

### steps

1. Stop the hardware sequencer, lower monitoring volume and close other MIDI applications. Set the TB-3 to channel 2.
2. Open Device and choose Refresh ports if needed.
3. Select the matching TB-3 input and output ports.
4. Click Connect. Wait for the TB-3 badge to confirm that the correct instrument was recognized and for the first read of its settings to finish. Only then change settings deliberately.
5. Stop playback before using Read all readable. Enable Auto reconnect if needed. Reconnecting never replays previous edits.

## offline

### title

Prepare a session without the device

### summary

The standalone editor produces no sound without a connected TB-3. You can still manage, edit and create presets and patterns offline. To hear them from the editor, connect the TB-3. You can also export a pattern as a MIDI file and play it in your DAW with a software instrument.

### steps

1. Launch the EXE with --offline-data-dir followed by the full path of a separate data folder in quotes. Example in a Windows command prompt in the program folder: "TB-3 Standalone Editor.exe" --offline-data-dir "C:/TB3-Test". Drive roots and the regular data folder are rejected.
2. Open Library to manage local presets. Edit a patch locally and use Save As to create a new version.
3. Open Pattern Lab, load an example and edit A or B or generate variations. A separate data folder keeps experiments out of your regular Library. This mode blocks MIDI ports and output.

## performance

### title

Use the Performance controls deliberately

### summary

Shape the sound while a bassline plays: Cutoff changes the filter from darker to brighter, Resonance emphasizes the area around the cutoff frequency, Accent shapes the emphasis, Effect controls the effect amount and Envelope X/Y shapes the sound. Live-Edit lets you hear permitted changes on the instrument.

### steps

1. Open Performance and inspect the values and trust lines. A dash means unknown.
2. Enable Live-Edit only after device identity and the initial read are confirmed.
3. Change one enabled knob or one axis of the Envelope pad and listen to the result. Try moving Cutoff slowly, then Resonance. Tuning adjusts tuning and can be written; Scatter Type/Depth remain locked without a confirmed write method.
4. Turn Live-Edit off again for inspection. Transfer whole patches with Load or Send.

### notes

- Trust tells you how reliably the editor knows a value: READ/VERIFIED confirm read values, WRITTEN means only sent, ASSUMED means assumed locally or restored. Check pending changes or conflicts before writing further.

## sound

### title

Set oscillators and the sound envelope

### summary

Build a bass sound from its sound sources: Saw for a harmonically rich tone, Square for a different timbre, and white or pink noise for texture. Decay shapes how the sound dies away; Volume sets its level.

### steps

1. Open Sound with a confirmed connection.
2. With Live-Edit on, turn on the desired Saw, Square, White Noise and Pink Noise sources using their switches. Set their separate levels: try Saw alone, then add a little noise.
3. Adjust Decay and Volume. Check the displayed trust state and turn Live-Edit off when done.

## effects

### title

Set distortion, delay and other effects

### summary

Give the bassline character or space: Distortion adds grit, Delay repeats the sound and Reverb creates a sense of space. Choose the effect type first; the editor then shows the controls that belong to it.

### steps

1. Open Effects after confirming the connection. Enable Live-Edit when you intend to change values.
2. Select the Distortion type: Bypass turns the effect off, while overdrive/distortion adds grit. Adjust the visible controls and compare the sound with and without the effect.
3. Choose EFX 1 and EFX 2 independently, for example Delay and Reverb. Adjust the named parameters. Bypass hides the slots. An unknown type leaves only safe type selection available.

## extended

### title

Read the Extended Layer and edit LFO Retrigger

### summary

Extended Layer reveals additional filter (VCF) and modulation (LFO) settings. They were discovered by examining the device, not established as fully verified write functions. Back up the TB-3 and know how to restore it before trying a write.

### steps

1. In Sound, scroll to the Extended safety area.
2. Turn on Enable Extended Layer. The toggle alone sends nothing.
3. Stop playback and choose Extended lesen with the device confirmed. Violet EXT panels show stored patch values.
4. With Live-Edit enabled, change only LFO Retrigger. This setting concerns restarting the modulation movement when a note plays. VCF Cutoff/Resonance and all other Extended values are read-only.

## patch-save

### title

Save the working state as a patch

### summary

Save a sound you like as a patch, a sound preset on your computer. Save As creates a new .tb3patch file for a variation; Save updates the loaded patch after confirmation.

### steps

1. Choose Save As, enter a name and save a new copy.
2. Use Save when you want to update the currently loaded patch. Selecting another list entry or changing a search filter does not change this save target.
3. Check the named target and confirm Replace only for the intended patch. The previous version goes to Trash. A missing or externally changed reference falls back to Save As.

### notes

- Both actions save only on the computer. Complete means required values are known. Partial means some values may be missing, for example when they are only available through MIDI Control Change (CC) messages.

## patch-receive

### title

Receive a patch from the TB-3

### summary

If you like the current sound of your TB-3, use Receive to bring it into the editor. Receive reads the official data blocks and adopts the readable settings as the working state, but creates no file yet. The patch name proposes `TB-3 Receive <date time>`, never the name of a preset loaded before. Only Save or Save As stores the sound as a new preset; a preset loaded before is not overwritten.

### steps

1. Connect the TB-3, wait for identity confirmation and stop playback.
2. Click Receive to bring the sound settings from the TB-3 to the computer. With local edits not yet saved the editor asks first; changes made on the device itself are taken over without a question. Wait for the completion message `Receive OK … im Editor, noch nicht gespeichert`.
3. Click Save or Save As to store the sound as a new preset in Library. Until then the dirty dot shows unsaved changes and Load asks before replacing them. A saved received patch can still be Partial.

## patch-find

### title

Find, compare and load patches

### summary

Find a favorite bass sound, compare it with the settings currently shown and load it with Load. Load makes the patch the working state (target). With a TB-3 connected, Load asks whether to transfer the patch. Without a transfer the sound on the instrument stays unchanged and the status line reports `TB-3 unverändert`.

### steps

1. Search Library by name, category, tags or notes.
2. Use Favorites only to narrow the results if needed.
3. Select a patch. The comparison shows only differences: Patch is the saved sound setting, Working is the current editor value and Trust shows its confirmation status. For example, spot a different Cutoff value.
4. Choose Load to validate the patch and adopt its known values. Missing values stay unchanged and without a patch reference. With unsaved changes Load asks first; Cancel changes nothing. With a confirmed TB-3, Load asks whether to transfer the patch to the TB-3 and then verifies it by reading it back. Without a connection no MIDI is sent.

## patch-metadata

### title

Name, tag and duplicate patches

### summary

Give sounds memorable names and tags, such as Acid, mellow or live set, so you can find them again. Duplicate makes an independent copy for a new sound idea.

### steps

1. Select a patch and open Metadata (information about the sound). Give it a name, comma-separated tags, mark it as Favorite, choose a category or add Notes, for example which track it is for. Save.
2. Use Rename to change only the name.
3. Choose Duplicate for an independent file with a new ID and the original sound data.

## patch-restore

### title

Trash and restore a patch

### summary

Tidy up your preset list without permanently losing a sound. Trash moves local files into a recycle bin that is not emptied automatically. Previous versions from Save are also kept there.

### steps

1. Select a patch, click Trash and confirm Move to Trash.
2. Select an entry in the trash list and click Restore.
3. If the original filename is already in use, choose Keep both to retain both versions under separate names. Abort cancels and leaves both files unchanged.

## data-recovery

### title

Back up patch files and recover a session

### summary

Protect your sounds and basslines from data loss. The editor saves its working state every five seconds and on regular shutdown; a separate copy of your files also helps if your computer fails.

### steps

1. Back up .tb3patch files from %APPDATA%/TB3Editor/Library with Explorer. TB3EDITOR_DATA_DIR can relocate the data root.
2. Copy patches into Library as needed, then change search/filter or restart to refresh.
3. After restarting, check which values and intended edits were recovered. They reflect your last working state, not necessarily the current hardware sound. They are unconfirmed and are never resent automatically.
4. Keep broken .bad files for diagnosis and check permissions, disk space and other running instances. PatternLab contains current.tb3pattern and previous.tb3pattern.

## first-pattern

### title

Open your first bassline

### summary

Start with a musical idea instead of an empty grid. Source A is your starting bassline; its steps are the positions in the repeating note pattern. You can inspect and edit it without the TB-3.

### steps

1. Open Pattern Lab and wait for the embedded view.
2. Use Beispiele … for a supplied pattern or LOAD for your own file.
3. Set BPM between 40 and 300.
4. Read the grid in A: Pitch is note height, Gate distinguishes a note, a rest and a held note (Tie). Accent emphasizes a note and Slide creates gliding transitions. To hear the pattern on the TB-3, use global transport.

## midi-import

### title

Import and check a MIDI bassline

### summary

Use a bassline from your DAW (music software) as a starting point for the generator. The editor and the TB-3 are monophonic and use one note at a time. Polyphony here refers only to the imported MIDI file. A monophonic clip of 16 or 32 sixteenth-note steps works best.

### steps

1. Set Accent ≥ to 100 initially. Notes at or above this MIDI velocity become accented. For a compatible clip, choose SMF importieren… above the embedded view and open a .mid/.midi file (format 0 or 1, up to 128 KiB). Native import stops if it detects polyphony or if the clip still exceeds 32 steps after any repetition folding.
2. Use LOAD in the embedded view to reduce multiple notes per step to one or shorten a clip that is too long. If C, E and G sound together on the same step, the highest-note option keeps only G and the lowest-note option keeps only C. If more than 32 steps remain after repetition folding, you can explicitly import just the first 32.
3. Review Importannahmen: how notes were aligned to the grid (quantization), how held notes (ties), accents and slides were interpreted, and what root note and repetition were detected. Check whether the result fits your bassline.

### notes

- Microtiming, swing, exact velocity and per-note gate are lost. Same-pitch slides can re-import as ties.

## json-import

### title

Load a pattern or project JSON file

### summary

Open a previously saved bassline or generator project. JSON is simply a file format here; a project can include earlier variations for this session. The automatic working file keeps a different set of information.

### steps

1. Choose LOAD and an .apl.json or .apl-project.json file.
2. Check source A in the grid. If you opened a project, earlier versions may also be available in history.
3. For a named file, select its target in the native A/B field and use Pattern Save As… or Pattern Load…. Save updates the associated file after confirmation; Load replaces an occupied working pattern only after confirmation and leaves the counterpart, playback and KEEP context unchanged. These local actions send no MIDI/SysEx. Back up the native current.tb3pattern separately when needed. Version 2 stores A/B, selected slot and source, tempo and generator settings. Version 1 remains readable. Named .tb3pattern files are separate from it, sound presets, SMF/PRM and hardware transfer.

### notes

- The native file does not restore generation history, masks or manual Undo/Redo stacks on restart.

## direct-edit

### title

Edit A and B by hand

### summary

Work with pitches, rests, held notes, accents and glides as on a step sequencer. A is your starting idea; B aus A anlegen makes a second version to experiment with without changing A.

### steps

1. Load A. Edit A directly or choose B aus A anlegen.
2. Select a step or click the grid. Pitch sets a note at the desired pitch. Gate cycles through rest, a newly played note and a valid held note (Tie), then back to rest. Accent emphasizes and Slide makes notes glide; each has its own cells.
3. Pitch and Octave change note height; Rotate shifts the pattern cyclically around the grid, and Transpose moves the whole bassline up or down in pitch. Last Step sets length (1–64). Extending adds rests; shortening can be undone.
4. Use the selected side’s Undo/Redo. Edits to A create new history nodes. B has its own manual undo stack.

### notes

- A tie on the first step or after a rest normalizes to a rest. Manual edits remain available with masks on.

## mutate

### title

Generate a variation with Generator V5

### summary

Let the generator suggest a new version B of bassline A, for example for the second half of a track. Distance sets roughly how different B should be from A; Seed gives you alternative suggestions with the same settings. A stays intact until you deliberately accept B.

### steps

1. Set Abstand (5–120%): how different should the new bassline be from the original? Start at Variante (25–35%, default 30%) for a recognizable answer to A. Nuance (10–15%) suits a small fill; Geschwister (45–60%) suits a more independent bassline. Between ranges, the nearest method applies.
2. Seed (default 7) is the starting number for selecting edits, not a sound control: change just the seed from 7 to 8 to seek another idea at the same distance. Rhythm semantics determines what happens to notes, accents and slides when the rhythm changes: step-fest keeps them at their steps (e.g. C at step 1); 303-Liste keeps their order and distributes them over the new timing (e.g. C–G–C remains a melodic motif).
3. Click MUTATE or press M. The suggestion appears in B; A remains for comparison. Try another seed if needed without changing distance.
4. Inspect the highlighted edits in B and listen to A and B. D shows the measured overall distance; the Rhythm/Pitch/Accent/Slide bars show which musical properties differ. Material-D additionally accounts for cyclic shifts and limited transposition to recognize similar motifs. The numbers do not rate musical quality.

### notes

- 100% does not mean every note changes. The reference is the median distance from 300 reproducibly generated random patterns of the same length and scale. The same source, seed and settings produce the same result with the same generator version. Record source, Seed, distance, rhythm semantics, swap mode, masks and engine version.

## locks

### title

Limit a fill to the last four steps

### summary

Create a short fill at the end of a bar without rebuilding the main riff. Layer Locks protect musical properties such as pitch; the step mask selects the positions where the generator may attempt changes.

### steps

1. Load 16 steps. Click [L] beside Pitch if the generator must not change pitches. [L] beside Rhythm protects the note/rest pattern, Accent the emphasis, Slide the gliding transitions. Lock only what must remain musically unchanged.
2. Drag across step numbers 13–16 so permitted edits can occur only at the end of the bar. This preserves the beginning of the bassline.
3. Choose Nuance and try different Seed numbers with MUTATE. Look for a fill that leads naturally back into the beginning. Audition the best version and accept it with KEEP.
4. Use Maske zurücksetzen to clear the locks and range.

### notes

- Nuance, Variante, Geschwister and Nuance Explorer honor locks and step ranges; you can still edit steps manually. Warning: Neuinterpretation and Fremd ignore the mask. If the requested distance is impossible under the locks, the editor reports the achieved or estimated maximum distance.

## neighbors

### title

Find a small edit in Nuance Explorer

### summary

If a bassline is almost right, look for a specific small change instead of a whole new version. The Nuance Explorer browses distinct valid variations exactly one edit away from A, such as a changed accent.

### steps

1. Open Nuance Explorer in Pattern Lab.
2. Browse all layers or filter deliberately: choose Accent if you only want to change an emphasis, or Pitch for a different note height. Rhythm concerns notes/rests and Slide concerns gliding transitions.
3. Use ←/→ to browse neighbors in distance order. Inspect the change in B before accepting it.

## reinterpret

### title

Revoice a groove or rephrase a motif

### summary

Invent a new bassline over the original groove or rephrase an existing motif. Neuinterpretation (70–85%) and Fremd (95–120%) are experimental ranges for bigger changes; both ignore Layer Locks and step masks.

### steps

1. Choose Schichttausch based on your musical goal: Rhythmus behalten / Pitch ersetzen keeps the groove with new notes; Pitch behalten / Rhythmus ersetzen gives your motif new phrasing; Rhythmus + Accent behalten / Pitch ersetzen gives new notes with the same groove and emphasis.
2. Try several seeds with MUTATE and compare groove, emphasis or phrasing with A. For a closer result, try Variante with Pitch locked.
3. Choose Fremd to regenerate every layer within A’s broad density, note vocabulary and articulation. The swap selector has no effect in this zone.

## keep-history

### title

Audition, keep and revisit candidates

### summary

Compare original bassline A with suggestion B, edit B if needed and listen to both. KEEP makes a promising idea the new starting point; history helps you revisit earlier versions of A.

### steps

1. Use A/B or Tab in Pattern Lab to select B. If A is playing the switch occurs at the loop boundary.
2. Choose KEEP or Enter only when B sounds right to you. B becomes the new A, appears in history and is the starting point for the next MUTATE suggestion.
3. Alternatively choose Verwerfen or press Esc to discard B. If B was selected, KEEP or discard returns the source to A.
4. Use Undo/Redo or a history node for A. B has its own manual stack. Export useful A versions and record generator settings for repeatable song sections.

## play-pattern

### title

Audition A or B on the TB-3

### summary

Listen to your bassline with the actual TB-3 sound before choosing a variation. The common transport (Start/Stop) is available on every tab. Pattern Lab sends MIDI notes, accents through velocity and slides through a brief overlap for gliding transitions.

### steps

1. Connect the TB-3, confirm identity and set the tempo in Pattern Lab.
2. Choose Pattern Lab · Quelle A or Pattern Lab · Kandidat B in the global source field. B must exist.
3. Press global Start, or Space when Pattern Lab has focus. When auditioning A and B, the new version starts at the next loop boundary rather than jumping mid-pattern.
4. Press global Stop to finish. Use Panic for stuck notes. Stop before Receive or Read all readable.

### notes

- In normal mode, Start authorizes the playback session. With --diagnostics, playback also needs hardware release. Changing tabs does not stop playback.

## clock

### title

Start the internal TB-3 sequencer with MIDI Clock

### summary

Let the TB-3 play its own stored patterns at the editor’s tempo. MIDI Clock provides the shared beat; the editor sends tempo timing and Start/Stop, but you select the pattern on the instrument.

### steps

1. Set MIDI Clock Source on the device to AUTO and select the desired hardware slot.
2. Choose global TB-3 · interner Sequencer. Switching between Pattern Lab and TB-3 stops the old source.
3. Deliberately press Start again. Clock gives the TB-3 the Pattern Lab tempo (24 MIDI timing pulses per quarter note, 24 PPQN). Status reports the sent start as unconfirmed: check whether the device actually plays.
4. Press Stop to end transport and clock. Panic also sends All Sound Off.

### notes

- The editor does not follow incoming DAW clock. There is no automatic playback on startup or reconnect.

## smf-export

### title

Export A as a MIDI file for your DAW

### summary

Take a bassline you like into your DAW as a MIDI clip to arrange it. SMF (Standard MIDI File) stores notes and performance data rather than audio; export uses the TB-03/TB-3 file profile for source A.

### steps

1. Check A and BPM. Use KEEP first if you want to export B.
2. Choose SMF exportieren… above the embedded view.
3. Save a .mid file and confirm overwrite only when intended.
4. Import the .mid file into a MIDI track in your DAW and set its output to MIDI channel 2 for the TB-3. Now you can edit the notes in the arrangement and play the sound on the instrument.

### notes

- The file holds one loop, format 0, 96 PPQ, channel 1, velocity 64/127, 50% gate, 10% slide overlap and CC#102 at slide targets. Live A/B playback uses channel 2 without that slide CC.

## step-guide

### title

Create a step guide for manual entry

### summary

If you prefer programming on the instrument, use Step-Anleitung… in version 0.3.0 to create a readable list of notes, rests and articulations to enter from A or B. You need no backup to create the file; it does not change the TB-3.

### steps

1. Select native A or B and the bank/place target. This selection is independent of playback. B must exist.
2. Click Step-Anleitung… and save STEP-GUIDE.md or your own .md filename.
3. Open the file in a text editor. Check A/B, bank/place and the order of steps to enter. First wait for pending Pattern Lab changes to finish synchronizing with the main editor.
4. Enter the steps on the TB-3 in its usual STEP REC mode and check the result on the instrument.

### notes

- Supported patterns use 1–32 steps, a normal or triplet grid and applicable MIDI pitches 12–96 (C0–C6). Invalid ties, pitch, grids or lengths are rejected without output. This sends no MIDI.

## prm-export

### title

Create a PRM comparison file from a complete backup

### summary

After manual entry, check whether the stored hardware pattern matches your design. PRM is the TB-3 pattern file format; PRM exportieren… creates an expected target file and a verification manifest locally, not a file for direct restore to the instrument.

### steps

1. Make a full USB backup with 64 PRM files. Choose native A/B and check the bank/place. The default is slot 34, bank 5 / place 2.
2. Click PRM exportieren…, choose the backup folder and then a new empty output folder.
3. Check manifest.json (verification record) and the single target file TB3_PTN<n>.PRM. Digital fingerprints (SHA-256) cover the entire backup. The template preserves GATE_WIDTH, BANK, PATCH, inactive steps and internally stored rest pitches.
4. After manual entry, make a fresh full backup for the expected/actual comparison. The single export is not a restore file.

### notes

- The manual guide’s step limits apply. Source-side F2 is Slide/Tie, F3 Rest and F4 Accent. The original backup stays intact. The export performs no restore and sends no MIDI.

## prm-import

### title

Import a PRM file into A or B

### summary

Bring a TB-3 pattern saved in a PRM file into the generator, for example to make variations of a favorite. You preview its step sequence before A or B changes.

### steps

1. Select native target A or B and open one PRM file with PRM importieren….
2. Read the preview of notes and articulations such as accent and slide. Confirm the displayed A/B target only if this is the sequence you want to apply there.
3. Check the imported pattern in the grid. The other pattern and playback source are preserved. Cancelling or opening invalid input changes nothing.

## sysex-transfer

### title

Transfer a pattern directly and save it on the device

### summary

Transfer a pattern directly to the TB-3 instead of entering steps by hand. SysEx carries device-specific data over MIDI. The confirmed route changes the TB-3’s currently selected editing buffer; the editor cannot verify or change the device selection. Saving safely requires all the following steps.

### steps

1. Back up important patterns. Choose A/B and the target in the editor and select that exact slot on the TB-3. Set Pattern Lock to OFF and stop its sequencer.
2. Choose Aktuellen Slot lesen… and verify the target and five read blocks. The editor needs the current data as a safe basis before writing. Do not change slots afterward.
3. Confirm DT1-Schreiben bestätigen… and its warning. This writes the five DT1 data blocks (196 bytes each) into the pattern buffer. Wait for the editor to reread and compare all five (live read-back). Never resend after a mismatch or error.
4. At STOP, press REALTIME REC exactly once. The display shows rEC. Play no notes, avoid PLAY/STOP and do not press a second time.
5. Disconnect USB/MIDI directly from rEC and perform a regular power-off and power-on (cold start). Select a different slot, then the target. Read the target again via RQ1 and create a full USB backup to verify that the pattern was stored permanently.

### notes

- Persistence and 63 unchanged non-target slots were verified for test slot 34. Other slots were not individually accepted. The editor performs no automatic retry or restore.

## midi-help

### title

Resolve port, read and trust issues

### summary

If control values are missing or connection fails, start with the cable and MIDI ports. Then use Trust to see how reliable a displayed value is: read from the device, only sent, or assumed locally.

### steps

1. Check power, direct USB, drivers and competing MIDI apps. Use Refresh ports and select the matching pair.
2. If identity remains pending, check the ports again. For Not a TB-3, disconnect and choose the correct pair. For reconnect loops, try with Auto reconnect off.
3. Stop playback. Wait for the initial read and any operation to finish. Try Read all readable again once stable. Some CC-only values remain a dash.
4. For WRITTEN (sent), Pending (not yet completed) or a conflict, check in Inspector whether the value read from the device matches your intended setting. Resend a single value only deliberately with Live-Edit and confirmed identity.

## runtime-help

### title

Fix startup errors or a blank Pattern Lab

### summary

If the program fails to start or the bassline grid is blank, first check the supplied files and the Windows component that displays Pattern Lab. This avoids unnecessary changes to your sounds or patterns.

### steps

1. For a missing DLL, extract the complete release again and check for the supplied runtime files beside the EXE.
2. Install Microsoft Edge WebView2 Runtime if missing: this Windows component displays Pattern Lab inside the editor. If the Pattern Lab files are missing, check PatternLab/index.html and its assets within the release folder.
3. If the view stays blank, wait for initialization, check diagnostics and the bundle, and try the reload control available with --diagnostics. Back up data before manual repairs.

## play-help

### title

Check silence, stuck notes or a disabled Start

### summary

A silent setup does not necessarily mean the bassline is wrong: MIDI carries playing instructions, not audible sound. Check editor playback, instrument settings and the audio output separately.

### steps

1. If Start is disabled, verify TB-3 identity and data for the selected source. In --diagnostics also check hardware release.
2. If there is no sound, check channel 2, the audio output, volume and MIDI Clock Source = AUTO for the internal sequencer. For B, verify it exists and wait for the loop boundary.
3. If a note does not stop, press Stop then Panic to silence stuck notes. Restart deliberately once the device is stable and you have selected the correct playback mode.
4. For DAW MIDI, check routing and channel 2. Capture diagnostics if the fault persists.

## pattern-help

### title

Diagnose import and generator failures

### summary

If import fails or the generator barely changes anything, start with a simple valid pattern A. Too many locked properties or too few editable steps may prevent the requested change.

### steps

1. If import fails, check the file format and MIDI notes. For SMF importieren…, prepare a monophonic 16- or 32-step clip in your DAW. With LOAD, use the offered options to resolve detected polyphony or trim excess steps.
2. If MUTATE makes no change, check A, distance, Seed and locks. If Pitch, Rhythm, Accent and Slide are all locked, for example, the generator has no room to make changes. Relax a lock or widen the step range if the target distance is unreachable.
3. Reusing a seed also requires the same source, distance, rhythm semantics, swap mode, masks and engine version. Start with an existing pattern or example.

## diagnostics

### title

Collect diagnostics for a reproducible issue

### summary

If an issue is repeatable, collect information for troubleshooting rather than changing random settings. Inspector shows where values came from, MIDI Monitor shows transmitted messages and the capability report lists available functions.

### steps

1. Start the EXE with --diagnostics and reproduce the issue in as few steps as possible. Hardware playback requires explicit release.
2. Inspect trust, origin, pending values, reference and conflicts in Inspector. Use Raw expert mode in MIDI Monitor if protocol details are needed.
3. Choose Export diagnostics to save capability-report.txt and session-log.txt in the application data folder. The dialog shows the complete folder; Pfad kopieren (copy path) or Ordner öffnen (open folder) takes you straight to the files. This helps support understand available functions and what happened. For repeated timeouts, the diagnostic Read timeout setting may be relevant.
4. Record the app and Windows versions, wiring, steps and status. Review the log for private information before sharing.

## transfer-help

### title

Troubleshoot rejected step guides, PRM or SysEx

### summary

If step-list creation, PRM comparison or direct transfer is rejected, the status line shows which operation stopped. Keep the working state and backup unchanged until you know why.

### steps

1. Check A/B and let pending Pattern Lab changes synchronize. B must exist.
2. For the step guide and PRM export, check length (1–32 steps), regular or triplet grid, valid ties and pitches. A rejected PRM import preserves both patterns.
3. For PRM export use all 64 PRM files and a separate, new empty output folder. For the step list alone, use Step-Anleitung….
4. After a SysEx error, read-back mismatch or uncertain device slot, avoid confirming writes or retrying the transfer. Record the state and follow the direct-transfer verification steps.

### search

validation, missing backup, export blocked, transfer error, target slot
