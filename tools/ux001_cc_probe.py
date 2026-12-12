"""UX-001 hardware check: do the editor's performance CCs change the official sound blocks?

Load in build 5c8f4f0 wrote the four official blocks and then nine controller values (CC 12, 13, 16,
17, 68, 69, 71, 74, 104). The read-back showed PATCH offset 16 (Decay) equal to the CC 13 value
instead of the block value. This probe isolates that with readable effects only:

1. prepare: read-only backup of the active sound (all blocks of the UX-009 probe, read twice).
2. run --allow-write: for CC 13 (Env Mod Y) and CC 17 (Effect, acts on the assigned EFFECT target)
   send one value that differs from the backup, read every block, record each changed byte, then
   write the four official backup blocks back and read everything again. The official blocks must
   match the backup exactly. Bytes that only the Dope Robot recall views contain are reported
   separately (exit code 2), as in ux001_probe.py.

3. panel --allow-write: the same for CC 74, 71, 12 and 16. A changed Dope Robot recall view is
   written back from the backup as well, and every block must then match the backup exactly.

4. transfer --allow-write: the editor's Receive -> Load round trip with controller values. It reads
   sound A like Receive (official blocks, EFFECT target, Cutoff/Resonance/Env depth from the VCF view,
   Accent from the assign view), turns the buffer into a different sound B (CC 13, the four controllers,
   another EFFECT target), then loads A in the editor's order: four DT1 blocks, CC 16/74/12/71, block
   read-back, EFFECT target restore. Everything must match A; then the backup is written back.

Scatter and Tuning are never sent: no readable block is known to carry them, so a write could not be
undone with evidence.
"""

import argparse
import ctypes
import json
import time
from pathlib import Path

from bug001_probe import Journal, Probe, ProbeError, choose, frame, ports
import ux009_probe
from ux009_probe import BLOCKS, IdleMidi, identify, load_baseline, prepare, require_idle, snapshot

OFFICIAL = ("patch_roland", "distortion_roland", "efx1_roland", "efx2_roland")
CONTROLLERS = {"env-mod-y": 13, "effect": 17}
# Second run: controllers whose target, if any, is only visible in the Dope Robot recall views.
PANEL_CONTROLLERS = {"cutoff": 74, "resonance": 71, "env-mod-x": 12, "accent": 16}
RECALL_VIEWS = ("lfo", "cv_offset", "cross_mod", "ring_mod", "vco", "vcf", "vca", "distortion")
CHANNEL = 1  # MIDI channel 2


def differences(before, after):
    result = {}
    for name in before:
        changed = [{"offset": i, "before": a, "after": b}
                   for i, (a, b) in enumerate(zip(before[name], after[name])) if a != b]
        if changed:
            result[name] = changed
    return result


def probe_value(original):
    # Far from the backup value, inside 0..127, and never the same.
    return 20 if original >= 64 else 110


ACCENT = slice(14, 16)  # Accent nibbles in the assign view; measured raw = 2 x CC 16


def restore_accent(probe, original, stage):
    """No DT1 to the assign view is verified for Accent; CC 16 = raw / 2 restores an even raw value exactly."""
    high, low = original["assign"][ACCENT]
    raw = high << 4 | low
    if raw % 2:
        raise ProbeError(f"{stage}: Accent raw {raw} is odd; select the sound again on the TB-3 to discard the buffer")
    probe.send(bytes((0xB0 | CHANNEL, 16, raw // 2)), f"{stage}/accent", restore=True)


def restore_official(probe, original, stage, views=()):
    # Recall views first, the official blocks last: the official bytes are what the editor transfers.
    if "assign" in views:
        restore_accent(probe, original, stage)
        views = [view for view in views if view != "assign"]
    for name in tuple(views) + OFFICIAL:
        probe.send(frame(0x12, bytes.fromhex(BLOCKS[name][0]), original[name]), f"{stage}/{name}", restore=True)
    time.sleep(0.05)
    restored = snapshot(probe, f"{stage}-check")
    official = {name: restored[name] for name in OFFICIAL}
    if differences({name: original[name] for name in OFFICIAL}, official):
        raise ProbeError(f"{stage}: official blocks differ from the backup after the restore")
    return differences(original, restored)


TRANSFER_CCS = (("accent", 16), ("cutoff", 74), ("env-mod-x", 12), ("resonance", 71))  # editor: std::map order
CONTROLLER_BYTES = {"cutoff": ("vcf", 0), "resonance": ("vcf", 2), "env-mod-x": ("vcf", 4), "accent": ("assign", 14)}


def controller_values(blocks):
    return {name: (blocks[view][at] << 4 | blocks[view][at + 1]) // 2 for name, (view, at) in CONTROLLER_BYTES.items()}


def transfer(probe, identity, original):
    if identify(probe) != identity:
        raise ProbeError("Identity differs from the backup")
    require_idle(probe)
    if differences(original, snapshot(probe, "before-write")):
        raise ProbeError("active sound changed since backup")
    high, low = original["assign"][ACCENT]
    if (high << 4 | low) % 2:
        raise ProbeError("Accent raw value is odd; CC 16 could not restore it exactly")
    target = original["assign"][6:8]
    sound_a = {"blocks": {name: original[name] for name in OFFICIAL}, "target": target,
               "controllers": controller_values(original)}
    other_target = ux009_probe.CUTOFF if target != ux009_probe.CUTOFF else ux009_probe.DISTORTION_DRIVE
    result = {"sound_a": {"target": target.hex(" "), "decay": original["patch_roland"][16],
                          "controllers": sound_a["controllers"]}}
    try:
        # Sound B: other Decay, other controllers, other EFFECT target.
        probe.send(bytes((0xB0 | CHANNEL, 13, probe_value(original["patch_roland"][16]))), "sound-b/decay")
        for name, cc in TRANSFER_CCS:
            probe.send(bytes((0xB0 | CHANNEL, cc, probe_value(sound_a["controllers"][name]))), f"sound-b/{name}")
        ux009_probe.write_assignment(probe, other_target, "sound-b/target")
        time.sleep(0.05)
        sound_b = snapshot(probe, "sound-b-check")
        if controller_values(sound_b) == sound_a["controllers"] or sound_b["patch_roland"] == original["patch_roland"]:
            raise ProbeError("sound B does not differ from sound A")
        # Load A exactly as the editor sends it.
        for name in OFFICIAL:
            probe.send(frame(0x12, bytes.fromhex(BLOCKS[name][0]), sound_a["blocks"][name]), f"load/{name}")
        for name, cc in TRANSFER_CCS:
            probe.send(bytes((0xB0 | CHANNEL, cc, sound_a["controllers"][name])), f"load/{name}")
        verified = [name for name in OFFICIAL
                    if probe.read(bytes.fromhex(BLOCKS[name][0]), BLOCKS[name][1], f"load-verify/{name}")
                    == sound_a["blocks"][name]]
        current = probe.read(ux009_probe.ASSIGNMENT, 2, "load-target-read")
        if current != target:
            ux009_probe.write_assignment(probe, target, "load-target-write")
            if probe.read(bytes.fromhex(BLOCKS["assign"][0]), BLOCKS["assign"][1], "load-target-verify")[6:8] != target:
                raise ProbeError("EFFECT target verify differs after the restore write")
        time.sleep(0.05)
        loaded = snapshot(probe, "loaded-check")
        result.update({
            "blocks_verified_identical": len(verified),
            "target_after_load": loaded["assign"][6:8].hex(" "),
            "controllers_after_load": controller_values(loaded),
            "official_equal_to_a": all(loaded[name] == original[name] for name in OFFICIAL),
            "controllers_equal_to_a": controller_values(loaded) == sound_a["controllers"],
            "differences_to_a": differences(original, loaded),
        })
    finally:
        restore_accent(probe, original, "restore")
        probe.send(frame(0x12, bytes.fromhex(BLOCKS["vcf"][0]), original["vcf"]), "restore/vcf", restore=True)
        ux009_probe.write_assignment(probe, target, "restore/target", restore=True)
        result["hidden_differences"] = restore_official(probe, original, "final-restore")
    ok = (result.get("blocks_verified_identical") == 4 and result.get("official_equal_to_a")
          and result.get("controllers_equal_to_a") and result.get("target_after_load") == target.hex(" "))
    result["status"] = "transfer verified, original restored" if ok else "transfer differs from sound A"
    return result


def run(probe, identity, original, controllers=CONTROLLERS, exact=False):
    if identify(probe) != identity:
        raise ProbeError("Identity differs from the backup")
    require_idle(probe)
    if differences(original, snapshot(probe, "before-write")):
        raise ProbeError("active sound changed since backup")
    decay = original["patch_roland"][16]
    drive = original["distortion_roland"][2]
    tests = {}
    hidden = {}
    for name, cc in controllers.items():
        value = probe_value(decay if cc == 13 else drive if cc == 17 else 64)
        changed = {}
        stage = f"cc{cc}"
        try:
            require_idle(probe)
            probe.send(bytes((0xB0 | CHANNEL, cc, value)), stage)
            time.sleep(0.05)
            changed = differences(original, snapshot(probe, f"{stage}-after"))
            tests[name] = {"cc": cc, "value": value, "changed": changed}
            probe.log.record("cc_effect", cc=cc, value=value, changed=changed)
        finally:
            views = [view for view in changed if view in RECALL_VIEWS]
            outside = [item for item in changed.get("assign", [])
                       if not ACCENT.start <= item["offset"] < ACCENT.stop]
            if "assign" in changed and not outside:
                views.append("assign")
            hidden[name] = restore_official(probe, original, f"{stage}-restore", views)
            if outside:
                raise ProbeError(f"{stage}: assign view changed outside the Accent bytes; not restored")
            if exact and hidden[name]:
                raise ProbeError(f"{stage}: recall views differ from the backup after the restore")
            probe.log.record("restore_verified", cc=cc, hidden=hidden[name])
    remaining = hidden[list(controllers)[-1]]
    return {"status": "cc effects measured", "decay_before": decay, "drive_before": drive,
            "tests": tests, "hidden_differences": remaining}


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("command", choices=("prepare", "run", "panel", "transfer"))
    parser.add_argument("--baseline", type=Path, required=True)
    parser.add_argument("--backup-sha256", help="SHA-256 reported by prepare")
    parser.add_argument("--report", type=Path, required=True)
    parser.add_argument("--allow-write", action="store_true", help="Test the current stopped sound buffer only")
    args = parser.parse_args()
    if (args.command != "prepare") != args.allow_write:
        parser.error("run requires explicit --allow-write; prepare never writes")
    if args.command != "prepare" and not args.backup_sha256:
        parser.error("run requires --backup-sha256 from prepare")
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
                    if args.command == "transfer":
                        result = transfer(probe, identity, original)
                    elif args.command == "run":
                        result = run(probe, identity, original)
                    else:
                        result = run(probe, identity, original, PANEL_CONTROLLERS, exact=True)
        except (ProbeError, OSError, ValueError, KeyError) as error:
            result = {"status": "stopped", "error": str(error)}
        journal.record("result", **result)
    print(json.dumps(result))
    if result["status"] in ("stopped", "transfer differs from sound A"):
        return 1
    return 2 if result.get("hidden_differences") else 0


if __name__ == "__main__":
    raise SystemExit(main())
