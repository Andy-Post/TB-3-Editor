# Troubleshooting

**English** | [Deutsch](TROUBLESHOOTING.de.md)

This guide covers the standalone editor 0.3.0. If hardware behaves unexpectedly, use **Panic → disconnect USB → close the app**, keep the application data folder and record exactly which executable/commit was used. Do not repeatedly retry writes in the hope that a different result appears.

## 1. Startup and Pattern Lab runtime

### The executable does not start or reports a missing MSVC runtime DLL

Use the complete release folder. `MSVCP140.dll`, `VCRUNTIME140.dll` and `VCRUNTIME140_1.dll` must be the Release x64 files supplied beside the executable. Do not replace them with Debug DLLs or random downloads.

A machine without preinstalled runtime components has not been fully acceptance-tested. If the package DLLs are present but startup still fails, record the exact Windows version and error text and compare the package hashes.

### Pattern Lab says WebView2 Runtime is unavailable

Install/repair the **Microsoft Edge WebView2 Runtime** from Microsoft's official page:

<https://developer.microsoft.com/microsoft-edge/webview2/>

Restart the editor afterwards. The other editor views remain usable without Pattern Lab.

### Pattern Lab says its bundle is missing

Keep this structure:

```text
TB-3 Standalone Editor.exe
PatternLab/
  index.html
  assets/
```

The message `PatternLab/index.html` missing means the executable was separated from its bundle or the package was copied incompletely. Extract the whole release again rather than creating an empty folder.

### Pattern Lab is blank or does not become ready

- Confirm WebView2 Runtime and bundle are present.
- Wait for the embedded page to initialize before using SMF import/export.
- In diagnostics mode, **Ansicht neu laden** recreates the WebView; native pattern state is retained.
- Do not open the bundled HTML by double-clicking it. It is designed for the editor's local resource provider, not general `file://` use or internet navigation.
- Preserve the Pattern Lab data folder and any diagnostic output if the problem persists.

## 2. MIDI ports and identity

### No TB-3 ports appear

1. Check that the TB-3 is switched on and connected directly by USB.
2. Choose **Refresh ports**.
3. Check Windows Device Manager/driver status and try a known-good cable/port without changing several variables at once.
4. Close other MIDI applications and additional editor instances.
5. Use the main TB-3 data port used by the recorded setup. The separate `… CTRL` port was not covered by the ownership test and is not a substitute recommendation.

### Ports open, but the chip stays `Ports open · identity pending`

The editor has not confirmed a TB-3 in this session. Writes and playback remain intentionally blocked.

- Verify that input and output belong to the same TB-3.
- Wait for the identity/read cycle to finish.
- Check that no other application is consuming the reply.
- Disconnect, reconnect the correct pair once and inspect diagnostics if needed.

Do not treat a green-looking port list or successful port opening as identity confirmation.

### The chip says `Not a TB-3`

The identity reply did not validate as the supported Roland AIRA TB-3. TB-03, TB-303, software variants and unrelated devices are not supported. Select the actual TB-3 port pair; do not bypass the write gate.

### The connection keeps dropping or reconnecting

- Use direct USB and a stable cable/port.
- Close other MIDI clients; multi-client behavior is platform/driver-specific and not universally guaranteed.
- Keep the originally selected input/output pair. `Auto reconnect` only targets that pair.
- Disable `Auto reconnect` temporarily if you need to change the selection deliberately.
- After reconnect, wait for identity and the new read. Old notes and pending writes are not replayed.

## 3. Reading and synchronization

### `Receive` or `Read all readable` is disabled

The usual reasons are:

- no open connection or a read already running;
- Pattern Lab playback is active;
- connection/identity/read state is not ready.

Stop playback and wait for the current connection/read cycle. `Receive` additionally requires the Connected state.

### Receive is incomplete

This is deliberate. Receive never saves a file; it reports success only after all official blocks answer validly in the same read cycle. Values already read stay in the editor as with `Read all readable`.

- Check the status/detail text for the failed block.
- Keep the connection stable and retry after the previous attempt has ended.
- In diagnostics mode, `Read timeout` can be increased from the default 750 ms up to 5000 ms if support recommends it.
- Do not copy values from an older recovery file into the new result and call it a complete receive.

### Values show `–` after reading

`–` means unknown. Some live CC values cannot be obtained through official RQ1 block reads. Move the physical control to generate a real incoming CC observation where supported, or edit deliberately through Live-Edit. Unknown is not zero.

### A value stays `WRITTEN`

Many live controls have no confirmed echo. `WRITTEN` means the message was handed to the transport, not that the editor fabricated confirmation. For DT1 block values, wait for the verify read. For CC values, a later real device CC observation is required.

### An amber conflict or reconnect difference appears

The device reported a value different from your retained intention. The editor keeps the difference visible and does not auto-resolve it by sending your old value.

Compare the patch/working/trust information, reread if necessary and change only the specific parameter you intend. A whole-patch transfer writes only the active sound buffer and verifies the official blocks by read-back. The previously recorded `distortion-drive 0 → 109` reconnect difference remains unexplained and should be preserved in diagnostics if reproduced.

## 4. Editing parameters

### A knob does not change anything

Check all of these:

- `Live-Edit` must be on.
- Drag vertically beyond the small threshold; a click only selects.
- The device must be confirmed as `TB-3`.
- The output direction must be released. Modulation, Expression and outbound Pattern Slide/Accent are disabled; most Extended values are read-only.
- The value must be within the current range and an EFX slot must be used by the selected effect type.

The mouse wheel intentionally never edits.

### An EFX slot says `Unused for selected type`

The selected effect does not use that slot. This is not a missing parameter. Choose the intended effect type or a used slot.

### An EFX slot says the type is unknown

Read the device first. Slot labels/ranges cannot be chosen safely until the type is known.

### Live-Edit changed only one value, not the whole patch

That is correct. Live-Edit writes individual parameters. `Load` transfers the whole patch only after its confirmation, and whole-patch `Send` only when you press it.

### A sound appears twice with the same name in Library

Before UX-002, `Receive` stored the device sound under the name of the preset that had only been loaded locally. The second entry therefore shows the actual hardware state (e.g. EFX1 Bypass instead of Tremolo). Both files are intact. Compare them in Library, rename the hardware entry or move it to Trash. Receive now only takes the sound into the editor (proposed name `TB-3 Receive <date time>`); only `Save`/`Save As` creates a new preset, never over the preset loaded before.

### Receive created no Library entry

That is correct. Receive takes the hardware sound into the editor only. Click **Save** or **Save As** to store it as a new preset. Until then the dirty dot is shown, and Load or another Receive asks before replacing it.

### Save asks whether to replace an existing preset

`Save` replaces the preset that was last loaded or saved; the dialog names it. After Receive there is no such target until `Save` creates a new preset. A confirmed Load afterwards makes the loaded preset the target again. In diagnostics mode the session log shows `Workflow:` lines for Receive, Load and Save. For a new preset, choose **Save As**.

### Load transfer reports `Transfer incomplete` or `EFFECT-Ziel NICHT übertragen`

Part of the preset was not sent; read-back and the EFFECT target are then skipped. Until the fix of 12 Dec 2026, presets saved while the TB-3 sequencer ran (Pattern Slide/Accent) stopped the transfer. These values are now skipped. If the message persists, export diagnostics; the session log names the rejected value.

### Extended values cannot be edited

Only **LFO Retrigger** has a verified write path. All other Extended controls are read-only. `Extended lesen` requires the layer enabled, an active connection and no pattern playback.

## 5. Library and recovery

### An older patch version is needed

Open the Trash selector in **Library** and choose **Restore**. Confirmed replacements and `Trash` retain original bytes and filenames there. If the original filename exists again, choose **Keep both** to preserve every version, or **Abort**. Trash is never purged automatically. Use **Save As** or **Duplicate** for independent variants; both allocate new name-independent IDs.

### A copied patch does not appear

- Confirm it has the `.tb3patch` extension and is directly in the Library folder, not a nested folder.
- Change the search text or `Favorites only` to refresh, or restart the app.
- If it is named as unreadable, its JSON/schema/raw values are invalid. Do not rename a random JSON file to `.tb3patch` and expect it to load.

### `Complete` became `Partial` or Receive is Partial

The label concerns known values, not sound quality. Unreadable live CC values can make a received patch Partial. It does not imply that every readable sound block failed.

### Recovery did not restore a value as device-confirmed

Recovered values are deliberately `ASSUMED`, never claimed as current device truth. Nothing is automatically replayed. Read the device and compare before editing.

### A `.bad` file appeared

The app quarantined defective recovery/pattern data instead of deleting it. Keep the file for diagnosis. If `previous.tb3pattern` was valid, Pattern Lab may have recovered it automatically. Restore from your separate backup if the content is not the expected one.

### Autosave or Save reports an error

Check free disk space, write permission and whether the data folder is available. The previous valid file is intended to remain unchanged. Do not keep working for hours without resolving the error; make a separate copy of the data folder once it is accessible.

## 6. Pattern import and generation

### MIDI import says the file has no notes or is not MIDI

Use a valid Standard MIDI File (`.mid`/`.midi`) containing notes. Native import checks the `MThd` header and accepts at most 128 KiB. An audio file renamed to `.mid` is not MIDI.

### The clip is polyphonic

Generator V5 works on monophonic basslines. Native **SMF importieren…** stops when it detects polyphony. Clean up the clip in your DAW or open it with **LOAD** to explicitly choose the highest or lowest note per step. Read the warnings, because this changes the musical content.

### The clip is too long

Repeated 16/32-step periods may be folded automatically. If more than 32 steps remain, **SMF importieren…** stops. Shorten the clip in your DAW or use **LOAD** to explicitly keep just the first 32 steps.

### Accent or Slide looks different after import/export

The model stores a boolean Accent, not exact velocity, and a step-based Slide, not arbitrary microtiming. Native import uses the selected velocity threshold and overlap rules. Same-pitch slides can become ties after a round trip. These are documented lossy conversions, not random errors.

### MUTATE produces no change or cannot reach the target

- A completely locked mask permits no operator.
- A narrow step range/layer lock can make the target impossible.
- A source with little available pitch/rhythm material limits useful operators.
- Read the achieved and maximum-reachable distance, relax locks/range or choose a smaller target.

Neuinterpretation and Fremd ignore masks; do not use them when strict preservation is required.

### The same Seed gives a different result

Reproduction needs the same source, engine version, fraction, semantics, swap mode and mask state. `KEEP` changes the source, so repeating the old seed afterwards operates on a new baseline. The TypeScript generator does not share the old Python random stream.

### There is no blank-pattern button

One-click blank-pattern generation is not implemented. Load a source and use Fremd for constrained generation, choose **B aus A anlegen** and clear/edit steps manually, or create the source in a DAW and import it. Direct per-cell editing and Last Step 1–64 are available.

## 7. Playback and export

### Start is disabled

Check for a loaded valid pattern when using A/B and confirmed `TB-3` identity for every source. B is enabled only when a candidate exists. In diagnostics mode, explicit hardware release is also required. Normal mode uses global Start itself as the session-specific conscious request.

### Start runs but there is no sound

- Confirm the TB-3 actually monitors its own synth audio and volume is up safely.
- Use MIDI channel 2 on the instrument.
- Ensure the source contains notes, not only rests/ties.
- Stop the TB-3's internal sequencer if it competes with the editor.
- If using a DAW simultaneously, avoid doubled or conflicting note paths.

The editor sends MIDI notes; it does not produce audio.

### Candidate B does not play

Create B with MUTATE, Nuance Explorer or **B aus A anlegen**, then select `Pattern Lab · Kandidat B` in the global transport row or press Tab. B need not be kept first. The change takes effect at the next loop boundary. Switching from TB-3 to B stops the old source first; press Start again deliberately.

### Notes hang or playback behaves unexpectedly

Use **Panic**, then Stop, disconnect USB if necessary and close the app. Panic targets Note Off, CC123 and CC120 where a confirmed connection allows output. Preserve diagnostics. There should be no automatic restart after reconnect; do not manually replay the same sequence repeatedly while investigating.

### Playback continues when changing tabs

That is intentional in the current build. Use the global **Stop** or **Panic** in the left navigation. It does not stop merely because Pattern Lab is hidden.

### Playback tempo does not follow the DAW or TB-3 transport does not start

With clock source Intern, Pattern Lab A/B follows its BPM field. To follow a DAW, set clock source Extern (Device view) and choose the input of your clock master; `kein Signal` means no `F8` arrives there, a port that cannot be opened is held by another application. For `TB-3 · interner Sequencer`, set the instrument to `MIDI Clock Source = AUTO`; a sent or relayed Start is intentionally shown as unconfirmed.

### Exported MIDI plays with the wrong channel or Slide behavior

Embedded SMF export uses channel 1 in the file; route/reassign it to the TB-3's channel 2 in the DAW. Export includes slide CC#102, while native playback uses only Note On/Off legato overlap. These are separate output paths.

Export always uses the current source, one loop and the TB-03/TB-3 profile. KEEP the candidate before exporting it.

## 8. DAW timeline and MIDI routing

For a DAW timeline workflow, use the standalone editor's SMF export. Do not route the same notes simultaneously through standalone and DAW. Pattern Lab and its native file workflows belong to the standalone application.

## 9. Collecting useful diagnostics

Start from PowerShell:

```powershell
& ".\TB-3 Standalone Editor.exe" --diagnostics
```

Then:

1. Reproduce the issue once with the minimum necessary actions; avoid unnecessary hardware writes.
2. Use **Export diagnostics** in Device.
3. Keep `capability-report.txt`, `session-log.txt`, the exact executable SHA-256 and the application data folder.
4. Note Windows version, TB-3 connection, selected ports, whether identity was confirmed and the last visible status.
5. Review logs for local paths/port names before sharing them publicly.

Diagnostics mode writes `session-log.txt` automatically while idle and at shutdown. It does not write the log during active pattern playback or in the MIDI send path.

## 10. Build-specific problems

### `JUCE 9 is required`

Supply JUCE 9.0.2 through the pinned FetchContent path or set `JUCE_DIR` to a valid JUCE 9 CMake package. For offline source-package builds, use `FETCHCONTENT_SOURCE_DIR_JUCE` and `FETCHCONTENT_FULLY_DISCONNECTED=ON`.

### Configuration says `TB3 Pattern Lab WebView2: OFF`

Set `TB3_WEBVIEW2_PACKAGE_LOCATION` to the **parent** directory containing `Microsoft.Web.WebView2.1.0.3485.44`, not to the repository root or the package's inner files. Also ensure `TB3_PATTERN_LAB_WEBVIEW=ON` and the target is Windows.

### Packaging inputs are incomplete

The public checkout intentionally contains no internal packaging script. Use the manual package layout in [BUILD.md](BUILD.md) and the accepted U2 package as references. A successful CMake build is not a completed redistributable package: runtime DLLs, `PatternLab/`, licenses, corresponding source and checksums must also be present.

### The built application says source commit `unknown`

Outside a Git checkout, CMake cannot embed the commit. Compare source archive names/hashes and `RELEASE_INFO.txt` instead; `unknown` alone is not proof of a mismatch.

For exact commands and output paths, see [BUILD.md](BUILD.md). For release-blocking checks, see [RELEASE_CHECKLIST.md](RELEASE_CHECKLIST.md).
