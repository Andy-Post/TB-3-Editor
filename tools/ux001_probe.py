"""UX-001 hardware check of the whole-patch transfer, reversible and limited to the active sound buffer.

The editor's Load transfer writes the four official Roland blocks of a preset, reads each one back
and then restores the preset's EFFECT knob target through the verified assignment path. This probe
repeats exactly those device operations against the connected TB-3:

1. prepare: read-only backup of the active sound (all blocks of the UX-009 probe, read twice).
2. run --allow-write: start from an EFFECT target that differs from the preset's target, write the
   four preset blocks, read them back, restore the preset's target (read, two-byte write, full-block
   verify), then write the backup blocks and the original target back. The official blocks and the
   target must then match the backup exactly. Bytes that only the Dope Robot recall views contain
   (no official block carries them) are reported separately (exit code 2); switching the sound on
   the TB-3 discards them together with the active buffer.

Controller values (Cutoff, Accent, ...) cannot be read back from the TB-3 and are never sent, so
nothing outside the backup changes. Nothing is stored on the device: switching the sound on the
TB-3 discards the active buffer in any case.
"""

import argparse
import ctypes
import json
from pathlib import Path

from bug001_probe import Journal, Probe, ProbeError, choose, frame, ports
from ux009_probe import (ASSIGNMENT, BLOCKS, CUTOFF, DISTORTION_DRIVE, IdleMidi, assignment_of, identify,
                         load_baseline, prepare, require_equal, require_idle, snapshot, with_assignment,
                         write_assignment)

# Roland block name in the preset file -> probe block name (address and size come from BLOCKS).
PRESET_BLOCKS = {"PATCH": "patch_roland", "DISTORTION": "distortion_roland",
                 "EFX1": "efx1_roland", "EFX2": "efx2_roland"}


def load_preset(path):
    data = json.loads(path.read_text(encoding="utf-8"))
    blocks = {}
    for key, name in PRESET_BLOCKS.items():
        raw = bytes.fromhex(data.get("blocks", {}).get(key, ""))
        if len(raw) != BLOCKS[name][1] or max(raw, default=0) > 127:
            raise ProbeError(f"Preset block {key} is missing or not canonical")
        blocks[name] = raw
    target = data.get("effectAssignment")
    if not isinstance(target, int) or not 0 <= target <= 0xFF:
        raise ProbeError("Preset carries no EFFECT target; use a preset saved with UX-009 or later")
    return data.get("metadata", {}).get("name", path.name), blocks, bytes((target >> 4, target & 15))


def write_block(probe, name, data, stage, restore=False):
    probe.send(frame(0x12, bytes.fromhex(BLOCKS[name][0]), data), stage, restore=restore)


def restore_target(probe, target):
    """The editor's restore: read the active target; on a difference write two bytes, verify the full block."""
    current = probe.read(ASSIGNMENT, 2, "restore-read")
    if current == target:
        return "already assigned (fresh read)"
    write_assignment(probe, target, "restore-write")
    reply = probe.read(bytes.fromhex(BLOCKS["assign"][0]), BLOCKS["assign"][1], "restore-verify")
    if reply[6:8] != target:
        raise ProbeError("EFFECT target verify read differs after the restore write")
    return "restored and verified"


def run(probe, identity, original, preset_path):
    name, preset, target = load_preset(preset_path)
    if identify(probe) != identity:
        raise ProbeError("Identity differs from the backup")
    require_idle(probe)
    require_equal(snapshot(probe, "before-write"), original, "active sound changed since backup")
    value = assignment_of(original)
    start = next(c for c in (CUTOFF, DISTORTION_DRIVE) if c != target)
    result = {"preset": name, "target": target.hex(" "), "original": value.hex(" "), "start": start.hex(" ")}
    try:
        if value != start:
            write_assignment(probe, start, "differing-start")
            require_equal(snapshot(probe, "differing-start-check"), with_assignment(original, start),
                          "differing start target")
        require_idle(probe)
        for block_name, data in preset.items():
            write_block(probe, block_name, data, "transfer/" + block_name)
        readback = {block_name: probe.read(bytes.fromhex(BLOCKS[block_name][0]), BLOCKS[block_name][1],
                                           "verify/" + block_name) for block_name in preset}
        different = [block_name for block_name in preset if readback[block_name] != preset[block_name]]
        result["blocks_verified_identical"] = len(preset) - len(different)
        result["blocks_different"] = different
        result["effect_target"] = restore_target(probe, target)
        final = probe.read(ASSIGNMENT, 2, "target-after-restore")
        result["effect_target_after"] = final.hex(" ")
        if different or final != target:
            raise ProbeError(f"Transfer check failed: different={different}, target={final.hex(' ')}")
    finally:
        for block_name in PRESET_BLOCKS.values():
            write_block(probe, block_name, original[block_name], "restore/" + block_name, restore=True)
        write_assignment(probe, value, "restore/assignment", restore=True)
        restored = snapshot(probe, "restore-check")
        # What the editor writes (official blocks, EFFECT target) must be back exactly.
        require_equal({name: restored[name] for name in OFFICIAL_VIEW},
                      {name: original[name] for name in OFFICIAL_VIEW}, "final restore")
        hidden = hidden_differences(original, restored)
        probe.log.record("restore_verified", official_blocks=len(OFFICIAL_VIEW), assignment=value.hex(" "),
                         hidden_differences=hidden)
    result["hidden_differences"] = hidden
    result["status"] = ("transfer verified, original restored" if not hidden else
                        "transfer verified, official view restored; hidden bytes differ: switch the TB-3 sound to discard the buffer")
    return result


# Blocks the editor's transfer writes or the probe restores; the other views (Dope Robot recall
# blocks) also hold bytes that no official block contains, e.g. slots the current effect type does not use.
OFFICIAL_VIEW = tuple(PRESET_BLOCKS.values()) + ("assign", "midi_settings")


def hidden_differences(original, restored):
    differences = {}
    for name in original:
        if name in OFFICIAL_VIEW or restored[name] == original[name]:
            continue
        differences[name] = [{"offset": offset, "before": f"{a:02X}", "after": f"{b:02X}"}
                             for offset, (a, b) in enumerate(zip(original[name], restored[name])) if a != b]
    return differences


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("command", choices=("prepare", "run"))
    parser.add_argument("--baseline", type=Path, required=True)
    parser.add_argument("--backup-sha256", help="SHA-256 reported by prepare")
    parser.add_argument("--preset", type=Path, help="Preset file (.tb3patch) whose blocks are transferred")
    parser.add_argument("--report", type=Path, required=True)
    parser.add_argument("--allow-write", action="store_true", help="Test the current stopped sound buffer only")
    args = parser.parse_args()
    if (args.command == "run") != args.allow_write:
        parser.error("run requires explicit --allow-write; prepare never writes")
    if args.command == "run" and (not args.backup_sha256 or not args.preset):
        parser.error("run requires --backup-sha256 from prepare and --preset")
    if args.baseline.resolve() == args.report.resolve():
        parser.error("baseline and report must be different files")

    dll = ctypes.WinDLL("winmm")
    midi_ids = tuple(choose(ports(dll, family), r"^TB-3$") for family in ("midiIn", "midiOut"))
    with Journal(args.report) as journal:
        journal.record("ports", selected=midi_ids)
        try:
            if None in midi_ids:
                raise ProbeError("No unambiguous TB-3 USB MIDI pair (is the editor still holding the port?)")
            with IdleMidi(dll, *midi_ids) as io:
                probe = Probe(io, journal, audio=None)
                if args.command == "prepare":
                    result = prepare(probe, args.baseline)
                else:
                    identity, original, checksum = load_baseline(args.baseline)
                    if checksum != args.backup_sha256.lower():
                        raise ProbeError("Backup SHA-256 differs from prepare")
                    journal.record("backup_loaded", sha256=checksum)
                    result = run(probe, identity, original, args.preset)
        except (ProbeError, OSError, ValueError, KeyError) as error:
            result = {"status": "stopped", "error": str(error)}
        journal.record("result", **result)
    print(json.dumps(result))
    return 1 if result["status"] == "stopped" else 2 if result.get("hidden_differences") else 0


if __name__ == "__main__":
    raise SystemExit(main())
