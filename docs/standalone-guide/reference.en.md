# Roland TB-3 Standalone Editor — User Guide

**English** | [Deutsch](USER_GUIDE.de.md)

This guide is for TB-3 owners who want to edit sounds, manage patches and develop basslines without reading source code. It describes only the **standalone application** distributed by this repository.

Version covered: **0.3.0** with embedded Pattern Lab source `bfa4897`. The new library functions have software test coverage; this does not reissue the historical 0.1.0 hardware acceptance. Read [Current limitations](#18-current-limitations) before relying on it in a performance or production setup.

## 1. What you need

- A **Roland AIRA TB-3 (2014)** for device editing and playback.
- A direct USB connection between the TB-3 and your computer. This is the tested setup.
- **Windows 10 or 11, 64-bit**, as the package's target platform. Recorded real-hardware evidence names Windows 10 Pro 22H2; Windows 11 is not separately confirmed.
- The **Microsoft Edge WebView2 Runtime** for Pattern Lab. The rest of the editor works without it.
- The complete release folder, including the executable, `PatternLab/`, runtime DLLs, licenses and corresponding-source archive.

The TB-3's MIDI channel must match the editor's fixed **channel 2**. Set this on the instrument as described in Roland's Owner's Manual; the standalone UI has no channel selector.

No compiler, Node.js, Java, DAW or internet account is required to use a packaged build.

## 2. Installation and first start

1. Extract the entire ZIP/folder to a writable location of your choice.
2. Do not move `TB-3 Standalone Editor.exe` away from `PatternLab/` and the supplied DLLs.
3. Connect and switch on the TB-3. Stop its internal sequencer and lower the monitoring volume.
4. Close other MIDI applications and other editor instances for the first setup.
5. Double-click `TB-3 Standalone Editor.exe`.
6. The editor opens in **Performance** with `Live-Edit` off and no automatic device connection. Starting the app does not send a patch, default value or note.

The following Performance images are historical S2 captures. The accepted U2 interface adds a global transport row below the top bar and refines the controls:

![Historical S2 Performance view](screenshots/performance-normal-e756039.png)

On narrower windows the section navigation abbreviates to `P/S/E/L/D/PL`; global Start/Stop uses `GO/ST` and Panic uses `PN`:

![Historical S2 Mini layout](screenshots/performance-mini-e756039.png)

## 3. Connect the TB-3

1. Open **Device** in the left navigation.
2. Under the input selector, choose the TB-3 MIDI input. Under the output selector, choose the corresponding TB-3 MIDI output.
3. If the ports are missing, choose **Refresh ports** after checking USB and the driver.
4. Choose **Connect**.
5. Wait for two separate things:
   - the device chip changes from `Ports open · identity pending` to **`TB-3`**;
   - the initial read of Patch, Distortion, EFX1 and EFX2 finishes.
6. Read the status line at the bottom if any block remains unread.

Open ports alone are not a confirmed device. If the chip says `Not a TB-3` or identity remains pending, writes and pattern playback stay blocked.

`Auto reconnect` is enabled initially. It reconnects only to the same selected port pair after a lost connection. It reads the device again but never resends your old changes or restarts a pattern.

## 4. The screen and its controls

### Top bar

| Control | What it does |
|---|---|
| `TB-3 EDITOR` | Product label. |
| Device chip | `No device`, `Ports open · identity pending`, `TB-3` or `Not a TB-3`. Only confirmed `TB-3` authorizes writes. |
| `Live-Edit` (`Live` in Mini) | Switches between view-only selection and deliberate individual parameter writes. Off at every startup. |
| Patch name | Name used by `Save`. `Receive` proposes its own name (`TB-3 Receive <date time>`). |
| Dirty dot | At least one value differs from the current saved reference. Hover for an explanation. |
| `Save` | Saves the working state to its confirmed working reference; without a valid reference it behaves like `Save As`. Sends nothing. |
| `Save As` (`As` in Mini) | Always creates a new file from the working state with a free, name-independent ID. |
| `Send` | Transfers the whole working state into the TB-3's active sound buffer and verifies the blocks by reading them back. Stored sounds change only when you save on the device. |
| `Receive` | Takes the hardware sound into the editor: reads all official readable blocks and sets them as the working state. No file is created; only `Save`/`Save As` creates a new preset. |
| `Settings` | Opens Device; available in the Full layout. Device is always available in the navigation. |
| Status pill | Synchronization/connection summary; a dot with tooltip in Mini. |
| Global transport row | Start/Stop, playback status and source selection: `TB-3 · interner Sequencer`, `Pattern Lab · Quelle A` or `Pattern Lab · Kandidat B`. B is enabled only when it exists. |
| Bottom status strip | Save, receive, read, autosave and rejection details. Hover for longer text. |

### Left navigation

- **Performance:** live controllers, Envelope X/Y and Scatter.
- **Sound:** oscillators, mixer, Decay, Volume and optional Extended values.
- **Effects:** Distortion, EFX 1 and EFX 2.
- **Library:** saved patches, search, tags, favorites and comparison.
- **Device:** ports, connection, reconnect, official reads and Extended Layer.
- **Pattern Lab:** pattern import, variation, playback and SMF export.
- **Panic:** stops notes and sends All Notes Off plus All Sound Off where the connection permits it. Use it for hanging notes. Global Start/Stop is in the transport row, not the section navigation.

### Editing safely

With **Live-Edit off**, clicking a parameter only selects it. This is the recommended way to inspect a patch.

With **Live-Edit on**:

- drag a knob vertically to change its value;
- click a switch to toggle it;
- click the left or right third of a segmented selector to step down/up;
- drag on `ENVELOPE X / Y` to change both axes.

A knob needs a small drag before it writes. Hold **Shift** for fine adjustment; changing Shift during a drag does not create a value jump. The mouse wheel only scrolls and never edits. Values outside a permitted range, unused effect slots and unsupported output directions are rejected without a write.

Switch Live-Edit off again immediately after a deliberate change, especially while a pattern is playing.

### Trust lines and unknown values

A dash (`–`) means **unknown**, not zero. The line below a control and its tooltip explain the value's state:

- **OBSERVED:** read from the TB-3;
- **WRITTEN:** sent by the editor but not confirmed by a later device observation;
- **ASSUMED:** local, loaded or restored, not confirmed;
- **amber conflict:** the device reported a different value while your earlier intention is retained.

Not every control sends an echo. `WRITTEN` is therefore not automatically an error. Conversely, a sent MIDI message alone does not prove an audible device change.

## 5. Performance view

The writable live controls are **Cutoff, Resonance, Accent, Effect, Tuning, Env Mod X, Env Mod Y, Scatter Type and Scatter Depth**. They use channel 2 and values 0–127.

`ENVELOPE X / Y` edits two independent values with one pad. Each axis has its own trust state.

**Modulation, Expression, Pattern Slide and Pattern Accent** are visible but not enabled for Live-Edit output. Pattern Slide/Accent can be observed from incoming CC. This distinction is intentional; a visible control does not imply a released write path. The former experimental MIDI recording test is disabled in the UI after the failed articulation proof; R2 uses guided step entry instead.

Live CC values are not all recoverable through the official block read. A `Receive` can therefore leave some Performance values unknown.

## 6. Sound view

The official sound section contains:

- **Saw Switch, Square Switch, White Noise Switch, Pink Noise Switch**;
- **Saw Level, Square Level, White Noise Level, Pink Noise Level** (0–127);
- **Decay** and **Volume** (0–127).

A source switch and its level are independent. Each pair appears as one sound control with separate switch/level areas and two trust lines. Read the current device patch before editing so that you do not overwrite an intended setting with an assumed local value.

The optional Extended section is described in [Extended Layer](#10-extended-layer).

## 7. Effects view

### Distortion

The controls are **Distortion Switch, Type, Drive, Bottom, Tone, Effect Level and Dry Level**. Type is selected numerically from 0–24. The other ranges are listed in [FEATURES.md](FEATURES.md#distortion).

### EFX 1 and EFX 2

Each block has a numeric type selector and parameter slots. The slots change their names and allowed ranges when you change the effect type.

- Type 0 is **Bypass**. EFX 1 also supports Compressor, Ring Modulator, Bit Crusher, Tremolo, Chorus, Flanger, Phaser, Delay, Pitch Shifter and EQ.
- EFX 2 supports the first eight plus Reverb.
- Distortion, EFX 1 and EFX 2 start in separate group rows. Genuinely unused slots are hidden without placeholders and cannot be edited.
- If the effect type is unknown, perform a read before editing its slots; unknown raw values are not replaced with defaults.

For every mode, parameter and raw range, use the complete tables in [FEATURES.md](FEATURES.md#dynamic-efx-behavior). The UI works in raw integer steps; do not interpret every raw step as one physical millisecond, decibel or degree unless the table explicitly gives that mapping.

## 8. Library: save, receive, load and compare

### Save the current working state

1. Enter a meaningful patch name in the top bar.
2. Choose **Save As** to create an independent version of the current working state. You can then edit tags, favorite, category and notes in the Library details and commit them with **Metadata**.
3. Choose **Save** to update the last loaded or saved working reference. The dialog names the concrete target. The file is replaced only after you choose **Replace**; its previous version is retained in Trash.
4. Check the bottom status and, where needed, its tooltip for the ID and actual file path.

Saving is local only and sends nothing to the TB-3. New IDs are random and independent of the name: `Acid 1`, `Acid1` and duplicate names do not collide. Changing the patch name makes **Save** behave like **Save As** rather than renaming the old file. If the reference was deleted or externally changed, the foreign file remains untouched and **Save** also creates a new file.

**Selection and save target are separate:** after loading X, you can select or filter Y. **Save** still names and replaces only X; Y is unchanged. **Save As** always uses the current working state, while **Duplicate** uses only the selected saved patch.

### Rename, duplicate and metadata

- **Rename** changes the selected saved patch's display name under its stable ID, not the working state.
- **Duplicate** copies the selected saved patch under a new ID. Compatible unknown JSON fields, raw blocks, Performance/Extended data, Complete/Partial, origin and old timestamps are preserved.
- **Metadata** commits the selected patch's name, tags, favorite, category and notes. Other fields and the working state remain unchanged.

### Trash and restore

- **Trash** moves the selected patch into `Library\Trash` after confirmation. The working state remains available; if the file was the working reference, the next **Save** behaves like **Save As**.
- The Trash selector retains original filenames across restarts. **Restore** recreates the original bytes and filename.
- If the original filename already exists, the dialog offers **Keep both** under a new filename or **Abort**. Neither choice loses an existing version. Replaces also keep their previous version here.
- Trash is **never purged automatically**. Inspect and back up its entries before removing any yourself in Explorer.

### Receive a patch from the TB-3

1. Stop Pattern Lab playback.
2. With local edits not yet saved the editor asks first, because Receive replaces the working state. Knobs turned on the device and the Pattern Slide/Accent messages of the running sequencer do not trigger the question.
3. Choose **Receive** and wait for the completion dialog.
4. After a complete read the hardware sound is in the editor, with the proposed name `TB-3 Receive <date time>` and the dirty dot. Receive creates no file; an incomplete read or disconnect reports an error.
5. Choose **Save** or **Save As** to store it as a new preset. A preset loaded before is not replaced.

Because some live CC values cannot be read through RQ1, the saved patch may be marked `Partial`. This is an information-completeness label, not a failed audio transfer.

### Load and compare

- Select a patch to see its `Complete`/`Partial` status and a read-only comparison: `patch / working / trust`.
- **Load** validates the patch and makes it the working state (target). With unsaved changes Load asks first; Cancel changes nothing. Without a confirmed TB-3 Load sends nothing; the status line reports `TB-3 unverändert`.
- With a confirmed TB-3 Load asks once and then transfers into the active sound buffer with read-back verification ([Tests](testing.md#ux-001--ux-002--presetverwaltung)). As controllers the transfer sends only Cutoff, Resonance, Env Mod X and Accent. The result names verified blocks and the EFFECT target state. Older presets without an EFFECT target leave the device assignment unchanged.
- A received and saved patch is named `TB-3 Receive <date time>` unless you change the proposal. Equally named presets are listed with origin, date and ID tail; `Save As` under an existing name asks first.
- Values not present in the loaded patch remain as they are but have no patch reference. They are not replaced with invented defaults.
- After loading, edit individual values through Live-Edit. Send transfers the whole working state.

Search covers name, category, notes and tags. `Favorites only` narrows the list. Unreadable patch files are reported by name rather than silently skipped.

### Copy patch files manually

The library is normally at:

```text
%APPDATA%\TB3Editor\Library
```

Each patch is a `.tb3patch` JSON file. You can back up or copy these files with Windows Explorer. There is no general patch import/export button. After copying files while the app is running, change the search/filter to refresh or restart the app. Manually renamed files and two files with the same legacy internal ID remain separate because actions check the actual source path and its SHA-256 version. Invalid files, symlink/reparse targets and paths outside the Library are rejected. Avoid editing the same files concurrently in other programs; immediately before an atomic replace, the expected version is checked again.

## 9. Recovery and where your data lives

Default data root:

```text
%APPDATA%\TB3Editor
```

- `Library\`: patches, `Trash\` with recoverable original versions, and `working-state.tb3recovery` containing the working reference's filename and digest.
- `PatternLab\`: `current.tb3pattern`, `previous.tb3pattern`, possible `.bad` quarantine files and WebView2 data.
- `session-log.txt` and `capability-report.txt`: diagnostics mode only.

The working state is saved every five seconds and on regular shutdown. At startup, restored values are unconfirmed and nothing is sent automatically. A crash can lose changes made since the last autosave. Defective recovery files are moved aside instead of deleted.

Advanced/portable setups can set `TB3EDITOR_DATA_DIR` before launch to use another data root. Use a separate folder for tests; do not point multiple running instances at the same data folder.

For a completely hardware-free run, `--offline-data-dir "<absolute isolated folder>"` is also available. It uses this data folder and blocks real MIDI enumeration, port opening and every MIDI send. Relative paths, file paths, drive roots and the productive default data folder are rejected. Without the switch, existing behaviour is unchanged.

Without a connected TB-3, the editor is silent. You can manage, edit and create presets and patterns offline. To hear them from the editor, you need the TB-3. You can also play an exported MIDI pattern in a DAW with a software instrument.

## 10. Extended Layer

**Use caution:** these functions are reverse engineered, not documented by Roland. Back up your device and know how to restore it before experimenting.

1. Open **Sound** and scroll below the official controls to the Extended safety panel.
2. Enable **Enable Extended Layer**. This alone sends nothing.
3. Choose **Extended lesen** while connected and not playing a pattern.
4. Violet `EXT` panels show stored VCF and LFO values.
5. Only **LFO Retrigger** is writable, through the normal Live-Edit/identity safeguards. Every other Extended control is read-only.

Extended VCF Cutoff and Resonance are stored sound values, not the live Performance Cutoff/Resonance knobs. Enabling the layer does not start automatic Extended reads. Disabling it leaves Extended patch data inert.

## 11. Pattern Lab: first pattern

1. Open **Pattern Lab** and wait for the embedded view to load.
2. Use **Beispiele …** to choose a supplied pattern, **LOAD** for a MIDI/JSON file, or the native **SMF importieren…** button.
3. For MIDI import, leave **Accent ≥** at 100 initially or choose the velocity threshold used by your clip.
4. Read **Importannahmen**. They explain quantization, length, root estimation, Accent, Slide, repetition folding and discarded/resolved material.
5. Set **BPM** (40–300).
6. With a confirmed TB-3 connection, choose `Pattern Lab · Quelle A` in the global transport row and press **Start**, or press Space while focus is in Pattern Lab.
7. Press global **Stop** before `Receive` or `Read all readable`.

Normal-mode Start is itself the conscious playback request. No extra release checkbox is shown. In diagnostics mode, hardware playback additionally requires the explicit release control.

For Pattern Lab A/B, the editor sends notes on channel 2. Accent becomes higher velocity; Slide becomes a short legato overlap without CC#102. This playback path does not write into the TB-3's pattern memory.

To use the **TB-3 internal sequencer** instead:

1. Set `MIDI Clock Source = AUTO` on the TB-3, as described in the Owner's Manual. `INTERNAL` does not follow the editor's clock.
2. Select the desired pattern on the instrument itself. The editor cannot select internal patterns; this transport path itself does not write pattern-memory data.
3. Choose `TB-3 · interner Sequencer` in the global transport row and press **Start**.
4. The editor sends `FA`, then `F8` at 24 PPQN using the Pattern Lab BPM. The status remains `START GESENDET · UNBESTÄTIGT` because the TB-3 does not acknowledge playback state.
5. Global Stop sends `FC` and ends the clock. Panic additionally sends All Sound Off.

A↔B changes at the next loop boundary. Switching between TB-3 and Pattern Lab stops the old source first and requires another conscious Start. No source starts automatically after startup or reconnect.

## 11.1 Step guide, PRM export and PRM re-import

These local routes do **not** transfer automatically to the TB-3. The step guide and PRM export are separate functions. The failed P2 single-file USB restore remains a failure and is not used.

Choose **A or B** in the native Pattern Lab toolbar. This source is independent of the currently audible A/B/TB-3 source. B can be used without KEEP; a missing B is rejected. Choose the **target slot** by bank/place; the default is the approved test slot 34 = bank 5, place 2.

### Step guide without a backup

1. Choose **Step-Anleitung…**, then directly choose the destination for the Markdown file. No backup is required.
2. The editor creates the guide immediately from the selected current pattern A or B and writes only `STEP-GUIDE.md` or the chosen `.md` file. It creates neither a PRM file nor `manifest.json`; no backup is read and no MIDI message is sent.
3. Follow the step list in the TB-3's normal STEP REC mode.

### PRM export with backup validation

1. Continue to create a complete backup containing all 64 PRM files when you need a PRM comparison file.
2. Choose **PRM exportieren…**, then the complete backup directory followed by a **new empty local output directory**.
3. The editor validates all 64 files, computes their SHA-256 values and writes only `manifest.json` and exactly one target `TB3_PTN<n>.PRM`. The original backup and counterpart pattern remain unchanged. No step guide and no MIDI message is produced.
4. The PRM file is **not a restore file**. After manual entry, create a fresh full backup for the expected/actual comparison.

Supported are 1–32 steps, normal and triplet grids (`stepsPerBeat` 4/3), notes, rests, reattacks, ties, accent and slide including the loop edge. The documented sequencer pitch range is MIDI 12–96 (C0–C6). Length 33–64, other grids, invalid ties or pitches are rejected without output. The guide uses only the current values of the selected pattern. Only the PRM export uses the validated target template from the backup and preserves its `GATE_WIDTH`, `BANK`, `PATCH`, inactive steps and latent rest pitches. F2 is source-side Slide/Tie, F3 Rest and F4 Accent.

**PRM importieren…** parses one PRM file strictly and shows its steps first. Only after confirmation is it imported into the selected target A or B. The counterpart pattern and playback source remain unchanged; cancel, corrupt files and unknown content change nothing. This action also sends no MIDI messages.

## 11.2 Direct SysEx pattern transfer with guided saving

Dope Robot Editor 2.21 documents five blocks on the **pattern buffer currently selected on the instrument**: Settings `30 00 00 00`, Pitch `30 00 02 00`, Slide `30 00 04 00`, Gate `30 00 06 00` and Accent `30 00 08 00`. Their five DT1 frames total 196 bytes. The addresses contain no slot number; software cannot verify the physical slot selection itself.

SYSEX-P6 confirmed the complete transfer on slot 34: exact 196 bytes, all five live and cold blocks, final PRM and 63/63 unchanged non-target slots. The productive workflow therefore includes the panel-save sequence accepted in P5/P6:

1. Back up important patterns. Choose source **A/B** and the target slot in the native toolbar. Select the same slot on the TB-3, set Pattern Lock **OFF** and stop the sequencer.
2. **Aktuellen Slot lesen…** first reads all five blocks. Check the confirmed target; do not change slots between read and write.
3. **DT1-Schreiben bestätigen…** and its warning send exactly one five-DT1, 196-byte transfer. Wait for complete live read-back. Do not retry after an error or mismatch.
4. To save permanently, press **REALTIME REC exactly once** at STOP on the TB-3. Observed state: REALTIME REC ON, PLAY/STOP blinking, display `rEC`. No notes, no START/STOP and no second press.
5. Directly from `rEC`, disconnect USB/MIDI and perform a regular cold start. Select another slot and then the target again. Verify persistence with another RQ1 and full backup.

There is no automatic retry or restore. The P4/P5/P6 evidence is summarized in [QUELLENLAGE.md](../QUELLENLAGE.md) and [SYSEX-MAP.md](../SYSEX-MAP.md); temporary controller working files are not part of the integrated source tree. P6 verified F2/F3/F4 and inactive steps at wire and PRM level; musical F2 Slide/Tie and F4 Accent semantics still follow the existing R2 mapping and were not independently re-proven acoustically by byte comparison. Other slots use the same current edit buffer but were not individually hardware-tested.

## 12. MIDI and JSON import details

### MIDI

The editor and the TB-3 are monophonic. Polyphony can occur in the imported MIDI file. A monophonic bassline of 16 or 32 sixteenth-note steps works best as a source.

- Onsets are quantized to 16ths.
- Durations become notes and ties.
- Velocity at or above the Accent threshold becomes Accent; the original exact velocity is not retained.
- Overlap with the next note becomes Slide; microtiming, swing and per-note gate are approximated or lost.
- Repeated 16/32-step periods can be folded into one period.
- **LOAD** in the embedded view offers a choice of highest or lowest note per step when it detects polyphony. With C, E and G on the same step, that leaves G or C. If the clip still exceeds 32 steps after any repetition folding, you can explicitly keep just the first 32.
- The native **SMF importieren…** button above the embedded view accepts MIDI formats 0 and 1 up to 128 KiB. Import stops if it detects polyphony or if more than 32 steps remain. Prepare the file in your DAW or use **LOAD** for the reduction options.

### JSON

`LOAD` accepts `.apl.json` pattern files and project JSON. A loaded project can provide history for the current session. Native project format version 2 stores A, B, selected slot/source, BPM and selected generator settings; version 1 files remain readable. Generation history, masks and manual Undo/Redo stacks are not restored. Browser download buttons for Pattern JSON/Project are not available in the embedded app.

## 13. Pattern Generator V5 in detail

### The musical idea

A useful variation often changes some details while preserving the notes that make a bassline recognizable. Generator V5 treats Rhythm, Pitch, Accent and Slide separately and gives you controls for that balance.

It does not imitate the TB-3's own random pattern generation. Instead of simply producing a new sequence, it starts from **your** source, measures a distance between source and candidate, protects important steps to an adjustable degree, and lets you accept or reject every result.

The distance number is a guide, not a listening test. Always judge the result musically.

### Source and candidate

- **A — Quelle:** the current baseline for generation and one of two native playback choices.
- **B — Kandidat:** a proposed mutation or an independently editable copy. Changed cells are highlighted and source pitches appear as shadows. B can play without becoming A.
- **D:** total weighted distance. Separate bars show Rhythm (`r`), Pitch (`p`), Accent (`a`) and Slide (`s`). Material-D also considers rotations and a limited transposition alignment.
- **Salienz:** visual indication of structurally prominent notes. It is information, not a direct per-step strength editor.

### Edit A and B directly

You do not have to use the generator to change a pattern:

1. Load A, then either edit it directly or choose **B aus A anlegen** to create an editable copy.
2. Select a step in the side's **Step** selector or work directly in its pattern view.
3. Click Gate, Accent or Slide cells. Gate cycles Rest → Note → Tie where legal → Rest. Click in the pitch area to create a note at that pitch.
4. Use **Pitch −/+**, **Oktave −/+**, **Rotate ← links / rechts →**, **Transpose −/+** and **Last Step** as needed.
5. Last Step accepts 1–64. Extending adds rests with the last latent pitch; shortening is visible and undoable. Invalid values are rejected rather than silently clamped.
6. Use **Undo A/Redo A** for generation history and **Undo B/Redo B** for B's independent manual edits. Keyboard Undo/Redo follows the selected side.

A edits become new generation-source/history nodes, so the next MUTATE starts from your edited A. B remains a candidate with its own manual edit stack. Distances and Material-D update after either side changes.

Layer locks and step ranges constrain automatic mutation and neighbors only; they do not prevent deliberate manual editing. Current A/B values and manual B edits persist across restart and WebView recreation. Generation history, masks and the Undo/Redo stacks do not persist.

### Choose the amount of change

The **Abstand** slider runs from 5% to 120% of a source-specific random baseline. The baseline is the median distance of 300 deterministic random patterns with the same length/scale. 100% does not literally mean “random”; it is a reference distance.

| Zone | Use it for |
|---|---|
| **Nuance** (10–15%) | A few subtle changes; good for fills and articulation variations. |
| **Variante** (25–35%) | A recognizably related alternative for the next 1–2 bars. |
| **Geschwister** (45–60%) | A more independent pattern from the same musical family. |
| **Neuinterpretation** (70–85%, experimental) | Replace pitch or rhythm while deliberately retaining other material. |
| **Fremd** (95–120%, experimental) | A substantially new pattern that still follows broad density/accent/slide/pitch-set constraints from the source. |

The slider can select positions between the named ranges; the nearest zone determines the method.

### Seed and reproducibility

**Seed** controls the deterministic random stream. Use `−`/`+` or `[`/`]` to explore alternatives with the same settings.

To reproduce a result, keep the same source, seed, distance, rhythm semantics, swap mode, masks and engine version. A seed by itself is not a complete preset. Results do not use the old Python prototype's random stream.

### Rhythm semantics

- **step-fest:** pitch, accent and slide stay attached to their step when rhythm changes. Use this when a particular note belongs at a particular position.
- **303-Liste:** the ordered list of note pitches/accent/slide is preserved and placed over a new time list. Use this when the melodic sequence matters more than its original onset positions.

### Locks and step ranges

For Nuance, Variante, Geschwister and Nuance Explorer:

- Click **[L]** beside Rhythm, Pitch, Accent or Slide to prevent changes in that layer.
- Drag over the step numbers to restrict changes to a range, for example steps 13–16 for a fill.
- Use **Maske zurücksetzen** to clear locks/range.
- If your target is impossible under those constraints, the app reports the achieved/estimated maximum instead of searching indefinitely.

**Neuinterpretation and Fremd ignore these masks.** The UI marks them experimental for a reason.

### Create, audition and keep a variation

1. Start with **Variante**, default seed and no locks.
2. Press **MUTATE** or `M`.
3. Inspect B, its changed cells, distance components and the optional operator log.
4. Use **A/B** or `Tab` to select B for native playback. The change takes effect at the next loop boundary; B does not have to be kept first.
5. Edit B directly if desired. Its manual changes persist independently of A.
6. Press **KEEP** or `Enter` only if you want B to become the new generation source A and enter generation history.
7. Continue from the new source, use Undo/Redo/history nodes for A or B, or select TB-3 internal if you want to stop Pattern Lab and restart that source deliberately.
8. Use **Verwerfen** or `Esc` to discard B. If B was selected, native/global/WebView selection consistently returns to A.

### Nuance Explorer

The **Nuance Explorer** lists every valid distinct variation requiring exactly one typed edit, sorted by distance. Filter by layer and use `←`/`→` to move through it. This is often more controlled than repeated random mutation when you want one specific kind of small change.

### Neuinterpretation: replace a layer

Select one of three modes under **Schichttausch**:

- **Rhythmus behalten / Pitch ersetzen:** keep the timing and replace the melodic line. Useful when the groove already works.
- **Pitch behalten / Rhythmus ersetzen:** keep the ordered pitch material and create a new rhythm. Useful for re-phrasing a motif.
- **Rhythmus + Accent behalten / Pitch ersetzen:** retain the groove and its emphasis while changing notes.

The generator creates 48 candidates and scores them against the requested distance. Locks/ranges do not apply.

### Fremd: generate something substantially new

**Fremd** regenerates rhythm, pitch, accent and slide using the source's broad profile. It needs an existing source; there is no “generate from blank” button.

Choose a source whose density, note vocabulary and articulation resemble the desired result. The generator uses those constraints but does not understand genre, harmony in your DAW or your arrangement. Try several seeds and keep only results that work musically.

## 14. Practical recipes

### Subtle last-beat fill

1. Load a working 16-step bassline.
2. Lock Pitch if the notes must remain unchanged.
3. Select steps 13–16.
4. Choose **Nuance**, mutate a few seeds, and inspect Accent/Slide/Rhythm changes.
5. Keep the best candidate and play it as the new source.

### Same groove, new notes

1. Choose **Neuinterpretation**.
2. Select **Rhythmus + Accent behalten / Pitch ersetzen**.
3. Try several seeds. Compare whether strong notes still fit your track's harmony.
4. Keep and export only after listening.

### Re-phrase a motif

1. Choose **Neuinterpretation → Pitch behalten / Rhythmus ersetzen**.
2. Compare the result with the source's phrasing.
3. If the result is too far away, return to **Variante** with Pitch locked instead.

### Reproducible A-section/B-section pair

1. Develop and keep A.
2. Export A as `song_A.mid`.
3. Record the source name, seed, distance, semantics and engine version in your project notes.
4. Use **Variante** or **Geschwister**, keep B and export `song_B.mid`.
5. Keep the native Pattern Lab file as an additional working backup, not as the only archival format.

## 15. SMF export and DAW use

1. Make sure the desired pattern is the current **source A**; KEEP a candidate first if necessary.
2. Choose native **SMF exportieren…** above the embedded view.
3. Select a `.mid` destination and confirm overwrite if intended.
4. Import the file into your DAW or another MIDI application.

The embedded export uses the **TB-03/TB-3 profile**: one loop, 96 PPQ, velocities 64/127, 50% gate, 10% slide overlap, current BPM and CC#102 around slide targets. The file uses MIDI channel 1 in the SMF profile; when routing it back to the TB-3, configure the DAW track for the instrument's actual **channel 2** or transpose/reassign the channel in the DAW.

Stop native Pattern Lab playback before letting a DAW play the same notes, otherwise notes can be doubled. Pattern Lab A/B does not follow incoming DAW MIDI Clock. The separate TB-3 internal-sequencer source can instead send `FA`/`F8`/`FC` at the Pattern Lab BPM with the TB-3 set to AUTO. Use exactly one clock master and avoid competing note/clock paths.

## 16. Diagnostics

For normal music work, start without arguments. If support asks for diagnostics:

```powershell
& ".\TB-3 Standalone Editor.exe" --diagnostics
```

This reveals Inspector, MIDI Monitor, Raw expert mode, Read timeout, Export diagnostics, capability details, Test Host and Pattern Lab release/reload controls for that process.

`Export diagnostics` writes `capability-report.txt` and `session-log.txt` to the data root; the dialog shows the complete path with `Pfad kopieren` (copy path) and `Ordner öffnen` (open folder). Receive, Load and Save appear as `Workflow:` lines in the session log. Diagnostics mode also writes the session log automatically while idle and at shutdown. Before sharing logs, check port names, file paths and other local information you may not want to publish.

Do not use `Test Host: Cutoff` as a music feature. It is a development automation test.

## 17. Safety checklist

Before editing or playing through hardware:

- Back up important patches/patterns using methods you trust; the editor does not provide a full-device backup.
- Stop the TB-3 sequencer and start quietly.
- Use one editor instance and, for initial setup, no other MIDI application.
- Wait for confirmed `TB-3` identity.
- Keep Live-Edit off except for deliberate changes.
- Treat Extended Layer as experimental.
- Remember that Save never sends and Load transfers only after confirmation, while Live-Edit writes individual values immediately.
- Load transfers and Send change only the active sound buffer; save on the device to keep the sound.
- Stop playback before Receive/Read all.
- For TB-3 internal-sequencer transport, set the instrument to `MIDI Clock Source = AUTO` and make the editor the only clock master. Do not simultaneously drive the same notes/clock from a DAW.
- For hanging notes or unexpected behavior: **Panic → disconnect USB → close the app**. Preserve the data folder and diagnostics for analysis.

## 18. Current limitations

- U2 functional acceptance passed on `3de45ba`; the documented title-bar delay remains a non-acceptance-blocking UI issue. Earlier hardware passes belong only to their recorded commits.
- Clean-machine behavior without preinstalled WebView2/VC++ runtime is untested.
- There is no full-device backup/restore function.
- The five-block pattern transfer is released after SYSEX-P6 with guided REALTIME REC/cold-start saving; hardware evidence is specifically for slot 34, other slots were not individually tested. No pattern/tone selection, Program Change, firmware or reset control. TB-3 transport starts the pattern already selected on the instrument without a memory write.
- Pattern Lab A/B does not follow incoming MIDI Clock. Outgoing `FA`/`F8`/`FC` exists only for the TB-3 internal-sequencer source and requires AUTO.
- A and B current values persist, but generation history, masks and manual Undo/Redo stacks do not.
- Direct per-cell editing and `B aus A anlegen` exist; one-click blank-pattern generation does not. Neuinterpretation/Fremd are experimental and ignore masks.
- Embedded SMF export always writes source A, not selected playback B.
- Pattern distance is not proof of musical quality; the generator's broad listening validation remains limited.
- Only the recorded Windows/direct-USB environment is supported by the current evidence. Other devices, operating systems and topologies need separate verification.

For solutions to common problems, continue with [TROUBLESHOOTING.md](TROUBLESHOOTING.md). For exhaustive parameters and algorithms, see [FEATURES.md](FEATURES.md).
