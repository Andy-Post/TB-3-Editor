# Complete feature reference

**English** | [Deutsch](FEATURES.de.md)

Scope: **Roland TB-3 Standalone Editor 0.3.0** with embedded Pattern Lab source `bfa4897`, including the U1/U2 direct editor, global transport and safe preset management. The 0.1.0 hardware acceptance on `3de45ba` remains historical and is not reissued. Only the standalone application is part of this public source tree.

## Status terminology

- **Implemented:** a code path and, where relevant, a user control exist.
- **Software-tested:** covered by recorded automated tests or a documented software self-test.
- **Hardware-confirmed:** observed on a real TB-3 on the specifically named build. Earlier results are not automatically evidence for the current U2 candidate.
- **Unavailable/untested:** not exposed as a working capability, even if a control or protocol entry is visible.

Current acceptance evidence: final U2-FIX2 on 26 November 2026, **FIX2.01–FIX2.04 PASS and FIX2.05 PASS within the logged scope**, on `3de45ba`. The accepted ZIP and all 23 internal checksums passed. Outgoing Clock ticks are not individually logged; clock acceptance is based on the manual hardware test and software tests. The historical result is summarized here and in [RELEASE_CHECKLIST.md](RELEASE_CHECKLIST.md); raw hardware reports are not part of the public source tree.

## 1. Application and device connection

### Standalone shell

- Native JUCE 9 desktop application, version 0.3.0, resizable from 720×480 to 2200×1400.
- Views: **Performance, Sound, Effects, Library, Device, Pattern Lab**.
- Full, Compact and Mini layouts; the Mini navigation uses `P/S/E/L/D/PL` and `ST/PN`.
- Top-level actions: patch name, `Live-Edit`, `Save`, `Send`, `Receive`, `Settings` (Full layout), dirty indicator and connection status.
- A second global transport row offers Start/Stop, playback status and exactly one source: `TB-3 · interner Sequencer`, `Pattern Lab · Quelle A` or `Pattern Lab · Kandidat B` (B only when present).
- Normal mode hides development diagnostics. `--diagnostics` enables them for one process only; it is not persisted as a user preference.
- Multiple application instances are technically allowed. Users should nevertheless run only one instance to avoid competing access to the same device and data files.

### MIDI discovery and identity

- Separate MIDI input and output port selection, `Refresh ports`, `Connect`/`Disconnect`.
- No automatic connection at application startup.
- Universal Identity Request/Reply validation distinguishes `No device`, `Ports open · identity pending`, `TB-3`, and `Not a TB-3`.
- Writes require open ports **and** a TB-3 identity confirmed in the current connection generation.
- Initial read covers the four official RQ1-readable blocks: Patch, Distortion, EFX1 and EFX2. It does not write defaults.
- Optional `Auto reconnect` targets only the previous, still-selected port pair. A reconnect reads again; it never resends pending values or restarts pattern playback.
- A read-only reconnect comparison reports previous working value, previous device observation, newly read value and retained local intent where applicable.
- Direct USB is the tested topology. No support is claimed for MX-1 AIRA Link, a split MIDI/audio connection or other drivers/topologies.

### Global transport and MIDI Clock

- The global source selector and Start/Stop are available on every editor tab; Panic remains separate in the navigation.
- Pattern Lab A and B switch at the next loop boundary without a second player. Crossing from TB-3 to A/B or back stops the old source and requires a new conscious Start.
- With clock source **Intern** (default), Pattern Lab A/B uses the PatternPlayer's own tempo and Note On/Off only, without MIDI Clock.
- With clock source **Extern** (Device view, own input-only clock port) the editor receives `F8`/`FA`/`FB`/`FC` itself and shows signal, tempo and transport. Play only arms: A/B starts on the next external Start (step 1 on the first `F8` after `FA`), or joins a running transport at the next loop boundary; 6 clocks per step (8 for triplet grids), so tempo changes and the A/B swap stay in phase. Song Position Pointer is honoured while stopped. `FC`, 500 ms without clock, Stop or a lost connection end the notes; nothing restarts by itself. A/B may follow any input, including the TB-3's own clock where the OS lets the port be opened.
- With clock source **Extern** and source `TB-3 · interner Sequencer`, Play relays the external `FA`/`FB`/`FC`/`F8` unchanged to the TB-3 (AUTO), which starts with the next external Start. One master only: the editor generates no clock, and either the TB-3 sequencer or A/B plays, never both. Clock loss sends one `FC`. A TB-3 port is refused as source here (the clock would loop back).
- Clock source and clock port are stored (`clock-source.json` in the data folder) and restored at startup; restoring never arms or starts playback. A missing port is named and picked up again with **Refresh ports**.
- For `TB-3 · interner Sequencer`, Start sends `FA`, then a dedicated clock thread sends `F8` at 24 PPQN using the global Pattern Lab tempo. Stop sends `FC` and ends the clock plus All Notes Off; Panic additionally sends All Sound Off.
- The TB-3 must be set to `MIDI Clock Source = AUTO`. `INTERNAL` does not follow this external tempo. Start the pattern already selected on the instrument; no pattern memory is written.
- A sent TB-3 Start is displayed as `START GESENDET · UNBESTÄTIGT`, because the device provides no playback-state acknowledgement.
- Incoming MIDI Clock (`F8`) is counted and logged without flooding the bounded log and does not change parameter state. It is not looped back.
- Disconnect, connection-generation changes and shutdown stop clock/playback without automatic restart or replay.

## 2. Editing model and safety

### View versus Live-Edit

- `Live-Edit` is off at every startup.
- With Live-Edit off, selecting a control only selects it; no value or MIDI message changes.
- With Live-Edit on, drag continuous knobs vertically, click toggles, use the left/right thirds of segmented type selectors, or drag the Envelope X/Y pad.
- A knob requires a four-pixel drag threshold; a shaky click does not write. Dragging uses integer steps without jumps at the threshold or when Shift changes. Holding Shift enables fine adjustment with at least six times the normal pointer travel per step.
- The mouse wheel scrolls the containing view and never changes parameter values.
- Unsupported output directions and read-only Extended parameters remain disabled.
- Loading a library patch is atomic; it writes MIDI only after the transfer confirmation.
- Whole-patch `Send` transfers the working state into the active sound buffer with read-back verification (released after the UX-001 user acceptance of 12 Dec 2026). The engine keeps a lock that the app releases; while locked, button and tooltip say so. Individual supported values can still be written through Live-Edit.

### Value state and trust indicators

Every parameter has a working value and separate provenance/confidence information:

| State | Meaning |
|---|---|
| `UNKNOWN` | No numeric value is known; the UI shows `–`. |
| `ASSUMED` | Local, preset, recovered or otherwise unconfirmed value. The trust line is dashed. |
| `WRITTEN` | A value was handed to the MIDI transport, but no confirming device observation has been applied. |
| `OBSERVED` | A value was obtained from a valid device CC/DT1 message. |
| Conflict | A later device value replaced the working value while a different local intention is retained. The trust line blinks amber once and remains amber. |

Additional state includes source, pending intent, preset reference, dirty flag, outside-reference flag and timestamped history. The normal UI exposes this through trust lines, tooltips and the dirty dot; the diagnostics Inspector exposes the detailed fields.

Official DT1 single-value writes schedule a verify RQ1 of the containing block after a quiet window. CC values without a confirmed echo are not promoted artificially to `OBSERVED`. Controller RQ1 replies are known not to provide usable live state and are not treated as such.

### Transfer and playback locks

- `Receive`, `Read all readable` and general block reads are disabled during pattern playback.
- Deliberate single-value writes and their verify reads remain possible during playback.
- Whole-patch transfer (`Load` with transfer, `Send`) is locked during pattern playback.
- Disconnect, connection-generation changes and shutdown stop playback and discard unsent events. There is no Note On replay after reconnect.
- `Stop` sends pending Note Off messages and All Notes Off (CC123); `Panic` additionally sends All Sound Off (CC120).

## 3. Performance parameters

All live endpoints use MIDI channel 2 and UI values 0–127. The corresponding internal controller entries use 0–255, but the editor does not invent a CC-to-internal scaling formula.

| Control | MIDI | Device → editor | Editor → device | Notes |
|---|---:|---|---|---|
| Cutoff | CC74 | Confirmed | Confirmed | No confirmed echo; written state remains until a real observation. |
| Resonance | CC71 | Confirmed | Confirmed | No confirmed echo. |
| Accent | CC16 | Confirmed | Confirmed | No confirmed echo. |
| Effect | CC17 | Confirmed | Confirmed | No confirmed echo. |
| Env Mod X | CC12 | Confirmed | Confirmed | Shared X/Y pad, independent state per axis. |
| Env Mod Y | CC13 | Confirmed | Confirmed | Shared X/Y pad, independent state per axis. |
| Tuning | CC104 | Untested | Confirmed | Outbound audible result was recorded; inbound is not claimed. |
| Scatter Type | CC68 | Not derivable from hardware gesture | Confirmed | Segmented selector; no meaningful inbound mapping. |
| Scatter Depth | CC69 | Not derivable from hardware gesture | Confirmed | No meaningful inbound mapping. |
| Modulation | CC1 | Untested | **Disabled** | Visible but not writable. |
| Expression | CC11 | Untested | **Disabled** | Visible but not writable. |
| Pattern Slide | CC102 | Confirmed | **Disabled** | Inbound observation only. |
| Pattern Accent | CC103 | Confirmed | **Disabled** | Inbound observation only. |

The seven controller addresses can respond to RQ1, but their replies do not track physical control changes reliably enough to serve as live state. The editor therefore relies on actual incoming CC for these live values.

**EFFECT-Ziel lesen** in Performance reads the target ID assigned to the physical EFFECT knob for the active sound. Selected IDs show a name from the Dope Robot reference. Other IDs appear as unknown with their raw value. This is a snapshot, so read again after changing sounds. With Live-Edit and a known original target, **Assign target** changes the target in the active sound buffer. The editor first re-reads the current target, writes only the two assignment bytes and confirms with a full-block read. The assignment only becomes permanent when saved on the device. Unknown original targets stay locked. The target is part of local presets (optional field): Receive reads it once, and Save and Load carry it. After a complete whole-patch transfer the editor reads the active target again and restores the preset's target through the same verified path ([Issue #5](https://github.com/Andy-Post/TB-3-Editor/issues/5), user acceptance passed on 12 Dec 2026). Older presets without a target never change the device assignment. CC17 still controls the EFFECT knob value. [Protocol and evidence](protocol.md#effect-regler-zuordnung-ux-009)

## 4. Sound parameters

These official stored parameters are edited with DT1 when Live-Edit and confirmed identity permit writes. Ranges shown here are raw UI values.

| Group | Control | Range |
|---|---|---:|
| Oscillator | Saw Switch | 0–1 |
| Oscillator | Square Switch | 0–1 |
| Oscillator | White Noise Switch | 0–1 |
| Oscillator | Pink Noise Switch | 0–1 |
| Mixer | Saw Level | 0–127 |
| Mixer | Square Level | 0–127 |
| Mixer | White Noise Level | 0–127 |
| Mixer | Pink Noise Level | 0–127 |
| Envelope | Decay | 0–127 |
| Output | Volume | 0–127 |

A switch and its mixer level are independent values. The UI combines each pair into one sound control with separate switch/level areas and two trust lines. The code does not force a level to zero when a switch is off or change a switch when its level is edited.

## 5. Effects

### Distortion

| Control | Range |
|---|---:|
| Distortion Switch | 0–1 |
| Distortion Type | 0–24 |
| Distortion Drive | 0–120 |
| Distortion Bottom | 0–100 |
| Distortion Tone | 0–100 |
| Distortion Effect Level | 0–100 |
| Distortion Dry Level | 0–100 |

The type selector displays the numeric value. No unimplemented distortion-type name list is invented. A reversible Distortion Drive DT1 round trip and read-back verify were confirmed on earlier hardware evidence.

### Dynamic EFX behavior

- **EFX 1 Type:** 0–10, with twelve physical parameter slots.
- **EFX 2 Type:** 0–9, with ten physical parameter slots.
- Type 0 is named **Bypass**. The other displayed type names are Compressor, Ring Modulator, Bit Crusher, Tremolo, Chorus, Flanger, Phaser, Delay, plus Pitch Shifter/EQ for EFX 1 and Reverb for EFX 2.
- Slot names and allowed ranges change with the selected type. Distortion, EFX 1 and EFX 2 each start in a new group row.
- Genuinely unused slots are hidden without placeholders and cannot be edited. Unknown types and raw values are not replaced with defaults; an unknown type keeps slots disabled.
- If the type is unknown, slot controls ask the user to read the device first and remain disabled.
- Values are checked before both state mutation and MIDI output. Patch preflight also validates values and raw blocks.
- Bypass has no slot mapping in the registry. Types 1–8 share the following parameter meanings in both blocks.

### Shared EFX modes 1–8

Each entry gives the actual dynamic label, raw maximum (minimum is 0), and the display meaning recorded in the registry.

| Type / slots | Parameters |
|---|---|
| **1 — Compressor** (8) | Compressor Switch 1 (Off/On); Compressor Attack 124 (0–800 ms); Compressor Release 124 (0–8000 ms); Compressor Threshold 40 (−40–0 dB); Compressor Ratio 13 (1:1.0–1:INF); Compressor Knee 9 (Hard, Soft1–Soft9); Compressor Gain 80 (−40–40 dB); Compressor Balance 100 (−50–50) |
| **2 — Ring Mod** (8) | Ring Mod Switch 1; Ring Mod Frequency 127; Ring Mod Sensitivity 127; Ring Mod Polarity 1 (Up/Down); Ring Mod EQ Low 30 (−15–15 dB); Ring Mod EQ High 30 (−15–15 dB); Ring Mod Balance 100 (−50–50); Ring Mod Level 127 |
| **3 — Bit Crusher** (6) | Bit Crusher Switch 1; Bit Crusher Filter 127; Bit Crusher Sample Rate 127; Bit Crusher EQ Low 30 (−15–15 dB); Bit Crusher EQ High 30 (−15–15 dB); Bit Crusher Level 127 |
| **4 — Tremolo** (9) | Tremolo Switch 1; Tremolo Type 5 (Tri–Random); Tremolo Phase 100 (0–360 degrees); Tremolo Rate 100 (8000–20 ms); Tremolo BPM Sync 20 (Off–3/128); Tremolo Shape 100; Tremolo Depth 100; Tremolo Pan Select 1 (Tremolo/Pan); Tremolo Level 100 |
| **5 — Chorus** (9) | Chorus Switch 1; Chorus Mode 2 (Mono, Stereo1, Stereo2); Chorus Rate 100 (8000–20 ms); Chorus BPM Sync 20; Chorus Depth 100; Chorus Pre Delay 80 (0–80 ms); Chorus HPF 17 (Flat–800 Hz); Chorus LPF 14 (630 Hz–Flat); Chorus Level 100 |
| **6 — Flanger** (10) | Flanger Switch 1; Flanger Rate 100 (8000–20 ms); Flanger BPM Sync 20; Flanger Depth 100; Flanger Manual 100 (−50–50); Flanger Resonance 100; Flanger Separation 100; Flanger HPF 10 (Flat–800 Hz); Flanger Effect Level 100; Flanger Direct Level 100 |
| **7 — Phaser** (10) | Phaser Switch 1; Phaser Type 3 (4/8/12 Stage, Bi-Phase); Phaser Rate 100 (8000–20 ms); Phaser BPM Sync 20; Phaser Depth 100; Phaser Manual 100 (−50–50); Phaser Resonance 127; Phaser Step Rate 20 (Off–3/128); Phaser Effect Level 100; Phaser Direct Level 100 |
| **8 — Delay** (10) | Delay Switch 1; Delay Type 2 (Single, Pan, Stereo); Delay Time 100 (0–100 ms); Delay Tap Time 100 (0–100%); Delay BPM Sync 13 (Off–3/128); Delay Feedback 100; Delay LPF 14 (630 Hz–Flat); Delay HF Damp 30 (−30–0 dB); Delay Effect Level 100; Delay Direct Level 100 |

Raw values are not arbitrary floating-point physical values. For example, a Delay Time raw value of 50 is not asserted to mean 50 ms; the registry's endpoint text describes the mapping only at the documented level.

### EFX 1-only modes

| Type / slots | Parameters |
|---|---|
| **9 — Pitch Shifter** (12) | Pitch Shifter Switch 1; Pitch Shifter Voice 2 (1Mono, 2Mono, 2Stereo); Pitch 1 48 (−2400–2400 cent); Pitch 1 Pre Delay 100 (0–100 ms); Pitch Feedback 100; Pitch 1 Effect Level 100; Pitch 2 48 (−2400–2400 cent); Pitch 2 Pre Delay 100; Pitch 2 Effect Level 100; Pitch Direct Level 100 |
| **10 — EQ** (12) | EQ Switch 1; EQ Low Cut 17 (Flat–800 Hz); EQ Low Gain 40 (−20–20 dB); EQ Low Mid Frequency 27 (20 Hz–10 kHz); EQ Low Mid Q 5 (0.5–16); EQ Low Mid Gain 40; EQ High Mid Frequency 27; EQ High Mid Q 5; EQ High Mid Gain 40; EQ High Cut 14 (630 Hz–Flat); EQ High Gain 40; EQ Level 40 (all gains/level −20–20 dB) |

### EFX 2-only mode

| Type / slots | Parameters |
|---|---|
| **9 — Reverb** (10) | Reverb Switch 1; Reverb Type 6 (Ambient–Modulation); Reverb Time 99; Reverb Pre Delay 100 (0–100 ms); Reverb HPF 17 (Flat–800 Hz); Reverb LPF 14 (630 Hz–Flat); Reverb Density 10; Reverb Effect Level 100; Reverb Direct Level 100; Reverb Spring Sensitivity 100 |

## 6. Extended Layer (opt-in, reverse engineered)

The Extended Layer is based on DopeRobot's *Unofficial TB-3 MIDI Sysex Implementation v1.4.1* (23 August 2024), not on Roland's official MIDI implementation.

- Disabled at startup; `Enable Extended Layer` and its safety panel are in **Sound**, below the official sound controls.
- Enabling/disabling alone sends no MIDI and performs no automatic Extended reads.
- `Extended lesen` manually reads the LFO and VCF blocks. It is unavailable while disconnected or during pattern playback.
- Extended values appear in **Sound**, below official sound parameters, with violet `EXT` markers.
- Extended patch data has a separate optional `extended` object with `protocolVersion: 1`. It is inert while the layer is disabled.
- Only **LFO Retrigger** is writable. Its reversible 0→1→0 round trip and byte-identical block restore were confirmed on earlier hardware.
- All other Extended parameters are read-only. No audible effect is claimed merely from a successful read or write.

| Group | Controls and ranges |
|---|---|
| VCF | VCF Cutoff 0–255; VCF Resonance 0–255; VCF Key Follow 0–127; VCF Envelope Depth 0–255; VCF Envelope Attack, VCF Envelope Decay, VCF Envelope Sustain and VCF Envelope Release, each 0–127 |
| LFO | LFO Rate 0–127; LFO Delay 0–127; LFO BPM Sync 0–1; **LFO Retrigger 0–1 (writable)** |
| LFO waveform/offset | LFO Wave Saw, LFO Wave Square, LFO Wave Triangle, LFO Wave Sine, LFO Wave S&H and CV Offset LFO, each 0–127 |
| LFO targets | LFO Depth VCO, LFO Depth VCF and LFO Depth VCA, each 0–127 |

The Extended VCF Cutoff/Resonance values are stored patch values and are not the same controls as the live Performance Cutoff/Resonance CC knobs.

## 7. Patch library, comparison and recovery

### Library

- One `.tb3patch` JSON file per patch in `%APPDATA%\TB3Editor\Library` by default; `TB3EDITOR_DATA_DIR` can relocate the application data root.
- `Save` replaces the confirmed working reference after naming its concrete target; `Save As` always creates a new file from the working state. Neither sends MIDI. Selection and filtering do not change the target; deleted or externally changed references lead to Save As.
- New IDs are free and name-independent. Source path and SHA-256 digest are checked for every action; create/duplicate/restore are no-clobber-atomic. Replace backs up the expected previous version in Trash and checks the target again immediately before commit.
- The UI edits name, comma-separated tags, Favorite, category and notes. Rename/Duplicate/Metadata preserve compatible unknown JSON fields, raw blocks, Performance, Extended, Complete/Partial, origin and timestamps.
- `Trash`/`Restore` preserve original bytes and filenames across restarts; restore conflicts offer `Keep both` or `Abort`. There is no automatic purge.
- Search covers name, category, notes and tags. `Favorites only` filters the list. Unreadable files and invalid symlink/reparse/traversal targets are reported or rejected.
- `Complete`/`Partial` indicates whether values required by the patch registry are known, not whether a patch sounds good or all hardware directions are verified.
- `Load` validates the complete patch first, then makes it the working state (target). Without a confirmed TB-3 it writes no MIDI; the status line reports `TB-3 unverändert` and names partial presets. With a confirmed TB-3 it offers, after one confirmation, the verified transfer into the active sound buffer: the four official blocks with read-back, as controllers only Cutoff, Resonance, Env Mod X and Accent (Env Mod Y and Effect would overwrite block bytes), then restore of the stored EFFECT target; older presets without a target never change the assignment. With unsaved changes (dirty dot, including a received sound not yet saved) Load asks first; Cancel changes nothing. No transfer after reconnect. Missing values remain unchanged and unreferenced rather than receiving invented defaults.
- Equally named presets are listed with origin (`Receive`/`Editor`), creation date and ID tail. `Save As` under an existing name needs confirmation. New files get `createdAt`.
- Comparison lists only differences as `patch / working / trust`. It never sends values.
- There is no general patch import/export file dialog. `.tb3patch` files can be copied into/out of the Library folder manually; after copying while the app runs, trigger a library refresh by changing the search/filter or restart the app.

### Receive

- `Receive` performs one complete official-block read, then reads the EFFECT target once (RQ1 only, with a confirmed identity) and takes the hardware sound into the editor as the working state. It writes no Library file.
- The received sound is proposed as `TB-3 Receive <date time>` (made unique) instead of the working-state name and has no saved reference; it counts as unsaved (dirty dot). Only `Save` or `Save As` creates a preset with a new independent `patch-…` ID, and that new preset then becomes the target of further `Save`. A preset loaded before is never replaced (UX-002, [root cause](state-model.md#ux-002--doppelte-presetnamen)).
- Receive asks first when local edits or a received sound not yet saved would be lost. Knobs turned on the device and the Pattern Slide/Accent messages of the running sequencer are taken over by Receive anyway and never trigger the question. Pattern Slide/Accent are device output, not sound settings: they never count as unsaved, are not written into new presets and are skipped by a transfer.
- Timeout, invalid data, disconnect or an incomplete read saves nothing; values already read stay in the editor as with `Read all readable`.
- CC-only live values that cannot be read through RQ1 can remain unknown, so a saved received patch may be Partial.

### Recovery and persistence

- Working-state autosave every five seconds and on regular shutdown.
- Recovery stores working values, pending intentions, reference including filename/digest, and dirty state. Restored values are `ASSUMED`, not device truth; nothing is replayed. If the referenced file is missing or its digest differs, the next Save creates a new file.
- Atomic file sequence: new temporary file, checked write/flush/close, read-back comparison, then rename. The previous valid target remains on failure. Directory-entry durability is not claimed beyond the implementation.
- Defective recovery files are moved aside as `.bad` files instead of being deleted. Legacy `working-state.tb3patch` recovery is supported with reduced context.
- After abrupt process loss, changes since the last five-second autosave can be missing.

## 8. Pattern model and playback

### Software pattern model

- Steps contain event `n` (note), `t` (tie) or `r` (rest), MIDI pitch 0–127, Accent and Slide flags.
- Pitch/flags can remain latent on rests/ties; only derived note events determine playback.
- Ties extend a note. A tie at step 1 or after a rest normalizes to a rest.
- Effective Slide requires a slide flag in the source tie chain and a following note, including across the loop boundary.
- Current MIDI import produces 16- or 32-step patterns at four steps per beat (16th-note grid). The native DTO can validate 1–64 steps and 1–16 steps/beat; direct Last Step editing supports 1–64, while steps-per-beat/grid editing is not exposed.
- BPM control in the UI: 40–300. Default: 130.

### Direct A/B editing

- `B aus A anlegen` creates an editable candidate copy without running the generator.
- Gate, Accent and Slide cells respond to clicks. Gate cycles Rest → Note → Tie (when legal) → Rest. Clicking the pitch area creates a note at that pitch.
- Per-side controls select Step, adjust Pitch by semitone or octave, toggle Accent/Slide, Rotate left/right, Transpose ±1 semitone and set Last Step from 1 to 64.
- Extending appends rests with the last latent pitch; shortening is visible and undoable. Out-of-range pitch/length changes are rejected with a message rather than silently clamped.
- A edits create new generation-source/history nodes and become the basis for subsequent mutation. B has independent manual Undo/Redo.
- Undo/Redo follows the selected side: A uses generation history; B uses its manual edit stack. Distances and Material-D are recalculated from the current A/B values.
- Layer locks and step masks constrain automatic mutation and neighbor generation only; deliberate manual edits remain possible.
- A and B current values, manual B edits and selected slot/source persist. Generation history and manual Undo/Redo stacks do not persist.

### Native playback sources

- Every source requires confirmed TB-3 identity and, in diagnostics mode, explicit per-process hardware release. A/B additionally requires the corresponding valid pattern.
- In normal mode, global Start is the conscious release for that playback session only. Stop/Panic revokes it.
- Pattern Lab A/B: MIDI channel 2, normal velocity 64, Accent velocity 127, 50% gate, 10% slide overlap, 96 PPQ internal scheduling. Slide is legato overlap without slide CC#102.
- Tab or the global selector chooses A or B. A↔B takes effect at the next loop boundary; an unkept B can play without becoming A. Pattern changes and A/B source changes are applied at that boundary.
- KEEP and Verwerfen remove B and consistently return native/global/WebView selection to A when B was selected. An already selected TB-3 source remains TB-3.
- TB-3 internal sequencer: Start sends `FA` and 24-PPQN Clock at the current global tempo; Stop sends `FC`. No notes or pattern-memory data are written for this source. See [Global transport and MIDI Clock](#global-transport-and-midi-clock).
- Note On events more than 250 ms late are skipped with their Note Off rather than emitted in a burst.
- Playback continues across editor tabs and WebView recreation. There is no automatic startup playback or replay after reconnect.
- Global Start/Stop and separate Panic are available on every editor tab. Regular shutdown attempts to deliver cleanup messages before closing ports.
- No SysEx, RQ1/DT1, Program Change or internal pattern-memory write is permitted on the pattern-message path.

### Named pattern files

- **Pattern Save**, **Pattern Save As…** and **Pattern Load…** use their own A/B target selector, independent of playback source, KEEP and transfer selection. Save As chooses a file and associates it for the session; Save replaces it only after naming and confirming that target, and opens Save As when no association exists. After any extension normalization, Save As requires separate confirmation naming the complete final path.
- A `.tb3pattern` file has a versioned `format: "tb3-pattern", version: 1` envelope, its source slot and exactly one complete `apl-pattern` DTO. All musical data, tempo/grid and compatible unknown DTO fields survive. Writes are atomic; an existing target requires explicit replacement consent.
- Load validates the complete document before any mutation and confirms replacement of an occupied A/B working pattern. The counterpart, playback source and KEEP context remain unchanged. Named files, sound presets, `current/previous.tb3pattern` recovery, SMF/PRM import/export and hardware SysEx are separate paths; pattern-file actions send no MIDI/SysEx. File associations are session-only and are not recovery references.

### Step guide and local PRM processing

- **Step-Anleitung…** creates a Markdown step list directly from the currently selected A/B for manual STEP REC entry. No backup is required; no PRM/manifest files and no MIDI output are produced.
- **PRM exportieren…** is separate and writes only the target PRM and `manifest.json`. A complete 64-file backup, SHA-256 validation, valid target template, confirmed slot and new empty output directory remain mandatory. The original backup and counterpart pattern stay unchanged; no restore and no MIDI output.
- Both paths support 1–32 steps, normal/triplet grids, notes, rests, reattacks, ties, accent and slide. Only the PRM export preserves metadata, inactive steps and latent rest pitches from the backup target template.
- **PRM importieren…** strictly validates one file, shows a preview and imports into A or B only after confirmation; counterpart pattern and playback source remain unchanged.

### Direct pattern SysEx path (limited acceptance)

- Dope Robot Editor 2.21 documents Settings/Pitch/Slide/Gate/Accent at `30 00 00/02/04/06/08 00`, five DT1 messages totaling 196 bytes, and single-step DT1 using the zero-based step index added to the block address.
- The core encodes those exact frames and original RQ1 messages. Pitch uses request size 50 but is verified as 32 payload bytes. Gate is `0=ON`, `1=OFF`.
- Before every write the engine reads all five blocks of the buffer currently selected on the instrument, requires confirmed identity and separate slot confirmation, then compares all five blocks in a live read-back.
- These addresses do not select a slot or prove cold-start persistence. Live and persistence are evaluated separately; there is no automatic retry or restore.
- SYSEX-P6 confirmed a deterministic 17-step transfer: exact 196 bytes, all five live/cold blocks, final PRM and 63/63 non-target slots. The productive transfer is released with guided saving: one REALTIME REC press at STOP (`rEC`), no notes/running recording, then a direct regular cold start.
- Wire/PRM mapping is confirmed for all five blocks. F2 Slide/Tie and F4 Accent semantics still follow the R2 mapping and were not independently re-accepted acoustically. The existing playback-message path remains free of SysEx and pattern-memory writes.

### SMF import/export in the embedded editor

- Native `SMF importieren…` accepts Standard MIDI File formats 0 and 1 (`.mid`/`.midi`), maximum 128 KiB, and shows import assumptions/warnings. Export writes a format-0, single-track file.
- Quantizes to 16ths, derives ties from duration, Accent from a configurable velocity threshold (default ≥100), and Slide from overlap (default ≥2% of a step).
- Detects repeated 16/32-step periods and folds them to one period.
- Native SMF import stops if it detects polyphony or if more than 32 steps remain after any repetition folding.
- The embedded `LOAD` control offers explicit options to keep the highest or lowest note per step or import just the first 32 steps.
- Exact velocity, microtiming, swing and per-note gate are not retained. Same-pitch slides can re-import as ties.
- Native `SMF exportieren…` writes the current source with the TB-03/TB-3 profile: 96 PPQ, velocities 64/127, 50% gate, 10% overlap, one loop, current BPM, MIDI channel 1 in the file, and CC#102 around slide targets. Route/reassign to channel 2 when playing it back to the TB-3.
- Export is atomic and does not write to the TB-3. Embedded export does not offer the browser version's profile/loop download buttons or candidate export.

The embedded `LOAD` control can additionally read `.mid`, `.apl.json` and `.apl-project.json` through the WebView. Project/history loading is a current-session operation. Native `current.tb3pattern` project version 2 stores A, B, selected slot and playback source, tempo and generator parameters; version 1 files remain readable. It does not store the generation history, masks or manual Undo/Redo stacks. A stored TB-3 source selection does not cause automatic playback at startup.

## 9. Pattern Generator V5

### Generation and distance model

The generator decomposes the source into Rhythm, Pitch, Accent and Slide. A salience-weighted alignment distance `D` combines the four layers:

- Rhythm 0.35, Pitch 0.30, Accent 0.20, Slide 0.15.
- Onset alignment allows small shifts with cost 0.45 per step and salience weighting; insertion/deletion and duration differences also affect Rhythm.
- Pitch cost treats octave equivalence differently from other pitch changes and scales larger intervals.
- `Material-D` additionally searches rotations and a small transposition alignment. The distance knob uses the fixed-position `D`, not Material-D.

`D` is normalized to 0–1 but is not a perceptual similarity guarantee. The baseline is the median distance of 300 deterministic random patterns with the source's length and scale; 100% on the slider means that baseline, not “completely random”.

### Five modes and controls

| Zone | Baseline fraction | Method | Musical intent |
|---|---:|---|---|
| Nuance | 10–15% | Typed operator search | Small articulation/pitch/rhythm edits, strong anchor protection. |
| Variante | 25–35% | Typed operator search | Clearly related variation across unlocked layers. |
| Geschwister | 45–60% | Typed operator search | More independent sibling patterns with weaker anchor protection as distance grows. |
| Neuinterpretation | 70–85% | **Experimental** layer replacement | Replace pitch or rhythm while retaining chosen musical material. |
| Fremd | 95–120% | **Experimental** constrained generation | Generate new layers under source-DNA constraints. |

The continuous slider covers 5–120%. Gaps select the nearest zone. Default is 30% (`Variante`), seed 7.

For **Neuinterpretation**, the `Schichttausch` selector offers:

- `Rhythmus behalten / Pitch ersetzen`
- `Pitch behalten / Rhythmus ersetzen`
- `Rhythmus + Accent behalten / Pitch ersetzen`

For **Fremd**, all layers are regenerated; the selector is not used. Both experimental methods ignore layer locks and step-range masks and say so in the UI.

### Typed operators

- Pitch: nearest scale tone, octave up/down, pitch drawn from the source's note set.
- Accent: toggle.
- Slide: toggle.
- Rhythm: mute, unmute, tie, untie, shift an onset by one step into an adjacent rest (including wraparound where legal).

Search uses up to 400 attempts with at most 24 operators per candidate. Tolerance is `clamp(0.12 × targetD, 0.008, 0.03)`. It keeps the candidate with the lowest target-distance error plus DNA penalty.

Salient steps — downbeats, accents, slides, unique/extreme pitches and syncopation — receive protection that weakens as target distance increases. Default DNA guardrails penalize density below 25%, density change above 20 percentage points, and Accent or Slide share above 60%.

### Seeds, semantics and masks

- The core uses seeded `splitmix32` + `xoshiro128**`; it does not use `Math.random()`.
- The same source, seed, fraction, semantics, swap mode, masks and engine version reproduce a result. The TypeScript seed does not reproduce the old Python prototype's random stream.
- `step-fest` keeps pitch/accent/slide attached to their step when rhythm changes.
- `303-Liste` preserves the ordered note list and requeues it over the new timing list.
- `[L]` locks a layer for operator search and neighbor enumeration.
- Dragging over step headers restricts mutation to that range. Tie chains and shifts are constrained so locks/masks are not silently violated.
- If the requested target cannot be reached, the UI reports the achieved value and, where applicable, an estimate of the maximum reachable distance.

### Nuance Explorer, comparison and history

- Enumerates valid, distinct, normalized one-edit neighbors, deduplicates and sorts them by distance.
- Layer filter: all, Rhythm, Pitch, Accent or Slide. Left/right arrows step through neighbors.
- Candidate view highlights changed cells and shows the source pitch as a shadow.
- Distance bars show total D, r/p/a/s components and Material-D.
- `A/B` changes the displayed and native playback side at the next loop boundary. B does not need to be kept before it can play.
- `KEEP` adds a history node and makes the candidate the new source. `Verwerfen` discards it. If selected B is removed, playback selection consistently returns to A.
- Undo/Redo and clicking a history node support non-linear branches for A; B uses its independent manual edit stack. The operator log lists generated edits and steps.
- Native persistence stores A, B, selected slot/source, BPM, seed, distance fraction, rhythm semantics and swap mode. Generation history, masks and manual Undo/Redo stacks are session-only.
- `current.tb3pattern` is atomically replaced; the preceding valid file becomes `previous.tb3pattern`. A defective current file is quarantined and the previous file is used when possible.

### Embedded exclusions

The embedded editor does not expose the browser version's internal audition synth, Web MIDI picker, Test Mode or browser downloads. Direct per-cell editing is implemented; a one-click blank-pattern generator, internal TB-3 pattern-memory transfer and cloud services are not. The mutation algorithms are unchanged by the U2 direct-editing additions.

## 10. Diagnostics

Available only with `--diagnostics` unless noted:

- Inspector with value, trust, source, pending, dirty, reference, timestamp, history and conflicts.
- `Send my value again` for a retained intention, only with Live-Edit and an allowed output path.
- MIDI Monitor with bounded output; `Raw expert mode` reveals protocol details otherwise redacted.
- `Read timeout` from 100 to 5000 ms in 50 ms steps (default 750 ms).
- `Read all readable` is available in normal mode too, but is locked during playback/read activity.
- `Export diagnostics` writes `capability-report.txt` and `session-log.txt` to the application data root. The completion dialog shows the complete folder path for selecting and copying and offers `Pfad kopieren` (copy path) and `Ordner öffnen` (open folder). Receive, Load and Save appear as `Workflow:` lines in the session log.
- Diagnostics mode writes `session-log.txt` automatically while idle and after shutdown cleanup; logging is avoided during playback and not placed in the MIDI send path. The in-memory log is bounded to 20,000 events and reports dropped older events.
- `Test Host: Cutoff` is a development-only host-automation test, not a DAW integration feature.
- Pattern Lab adds hardware-release and view-reload controls in diagnostics mode.

## Explicitly not implemented or not released

- Pattern selection, Program Change, tone change, factory reset, firmware or bootloader operations. The explicitly confirmed current-buffer pattern transfer is documented separately above.
- Audio processing, a TB-3 sound engine, a DAW, an internal synth in the embedded Pattern Lab.
- MIDI Clock output to other devices or ports (clock thru beyond the TB-3), and MIDI Clock over the same Windows port as the TB-3 connection.
- One-click blank-pattern generation. Direct per-step editing and `B aus A anlegen` are implemented.
- General patch import/export dialogs, cloud accounts, telemetry, pattern marketplace or machine learning.
- Claims for TB-03, TB-303, PLUG-OUT variants, macOS, Linux or untested connection topologies.
