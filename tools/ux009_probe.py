"""Read and reversibly test only the TB-3 EFFECT assignment in the active sound buffer."""

import argparse
import ctypes
import hashlib
import json
import os
from pathlib import Path
import time

from bug001_probe import IDENTITY, TB3_REPLY, Journal, Probe, ProbeError, WinMidi, choose, frame, ports


# Dope Robot Parameter Recall and the four official Roland sound blocks.
BLOCKS = {
    "lfo": ("10 00 00 00", 0x0D), "cv_offset": ("10 00 02 00", 0x06),
    "cross_mod": ("10 00 04 00", 0x0A), "ring_mod": ("10 00 06 00", 0x0E),
    "vco": ("10 00 08 00", 0x0E), "vcf": ("10 00 0A 00", 0x0B),
    "vca": ("10 00 0C 00", 0x05), "distortion": ("10 00 0E 00", 0x09),
    "efx1": ("10 00 10 00", 0x5F), "efx2": ("10 00 12 00", 0x54),
    "assign": ("10 00 14 00", 0x12), "patch_roland": ("00 20 00 00", 0x21),
    "distortion_roland": ("00 20 10 00", 0x07), "efx1_roland": ("00 20 20 00", 0x1A),
    "efx2_roland": ("00 20 30 00", 0x16), "midi_settings": ("01 00 00 00", 0x03),
}
ASSIGNMENT = bytes.fromhex("10 00 14 06")
ASSIGNMENT_SLICE = slice(6, 8)
CUTOFF = bytes.fromhex("03 06")
DISTORTION_DRIVE = bytes.fromhex("04 05")
SOURCE_IDS = (0x00, 0x36, 0x37, 0x45, 0x46, 0x47, 0x48, 0x6A, 0x6C,
              0x71, 0x79, 0x84, 0x91, 0xC9, 0xCB, 0xD8, 0xF0, 0xF9)


def identify(probe):
    def match(data):
        return data if (len(data) == 15 and data.startswith(TB3_REPLY) and data[-1] == 0xF7
                        and all(x < 128 for x in data[1:-1])) else None

    return probe.exchange(IDENTITY, match, "identity")


class IdleMidi(WinMidi):
    def receive(self, timeout):
        data = super().receive(timeout)
        # WinMidi forwards Start, Continue and nonzero Note On as one-byte events.
        if data and len(data) == 1:
            raise ProbeError("Unexpected playback or note while checking the active sound")
        return data


def require_idle(probe):
    deadline = time.monotonic() + 0.6
    while (remaining := deadline - time.monotonic()) > 0:
        data = probe.io.receive(remaining)
        if data is None:
            return
        if len(data) == 1:
            raise ProbeError("Unexpected playback or note while checking the active sound")


def assignment_of(blocks):
    value = blocks["assign"][ASSIGNMENT_SLICE]
    if len(value) != 2 or max(value) > 15:
        raise ProbeError("Invalid EFFECT assignment nibbles")
    return value


def snapshot(probe, stage):
    blocks = {name: probe.read(bytes.fromhex(address), size, f"{stage}/{name}")
              for name, (address, size) in BLOCKS.items()}
    if probe.read(ASSIGNMENT, 2, f"{stage}/assignment-slice") != assignment_of(blocks):
        raise ProbeError("Targeted RQ1 disagrees with the full assignment block")
    return blocks


def require_equal(actual, expected, stage):
    changed = [name for name in expected if actual[name] != expected[name]]
    if changed:
        raise ProbeError(f"{stage}: unexpected bytes in {', '.join(changed)}")


def candidate_for(original):
    return CUTOFF if original != CUTOFF else DISTORTION_DRIVE


def save_baseline(path, identity, blocks):
    data = {"device_identity": identity.hex(), "blocks": {key: value.hex() for key, value in blocks.items()}}
    with path.open("x", encoding="utf-8") as file:
        json.dump(data, file, indent=2)
        file.write("\n")
        file.flush()
        os.fsync(file.fileno())
    return hashlib.sha256(path.read_bytes()).hexdigest()


def load_baseline(path):
    raw = path.read_bytes()
    data = json.loads(raw)
    identity = bytes.fromhex(data["device_identity"])
    blocks = {key: bytes.fromhex(value) for key, value in data["blocks"].items()}
    if (set(blocks) != BLOCKS.keys() or any(len(blocks[key]) != size or max(blocks[key]) > 127
                                          for key, (_, size) in BLOCKS.items())):
        raise ProbeError("Backup does not contain canonical payloads of all expected blocks")
    assignment_of(blocks)
    return identity, blocks, hashlib.sha256(raw).hexdigest()


def with_assignment(blocks, value):
    return {**blocks, "assign": blocks["assign"][:6] + value + blocks["assign"][8:]}


def write_assignment(probe, value, stage, restore=False):
    probe.send(frame(0x12, ASSIGNMENT, value), stage, restore=restore)


def prepare(probe, baseline_path):
    identity = identify(probe)
    require_idle(probe)
    original = snapshot(probe, "original")
    require_equal(snapshot(probe, "original-repeat"), original, "baseline is unstable")
    checksum = save_baseline(baseline_path, identity, original)
    return {"status": "read-only", "original": assignment_of(original).hex(" "), "sha256": checksum}


def run(probe, identity, original):
    if identify(probe) != identity:
        raise ProbeError("Identity differs from the backup")
    require_idle(probe)
    require_equal(snapshot(probe, "before-write"), original, "active sound changed since backup")
    value = assignment_of(original)
    candidate = candidate_for(value)
    # From this point any write may have reached the device even if the API reports an error.
    try:
        write_assignment(probe, value, "restore-preflight")
        require_equal(snapshot(probe, "restore-preflight-check"), original, "same-value restore preflight")
        require_idle(probe)
        write_assignment(probe, candidate, "test-assignment")
        require_equal(snapshot(probe, "test-readback"), with_assignment(original, candidate), "test readback")
    finally:
        write_assignment(probe, value, "restore", restore=True)
        require_equal(snapshot(probe, "restore-check"), original, "final restore")
        probe.log.record("restore_verified", all_blocks=len(original), assignment=value.hex(" "))
    return {"status": "round-trip verified", "original": value.hex(" "), "candidate": candidate.hex(" ")}


def matrix(probe, identity, original):
    if identify(probe) != identity:
        raise ProbeError("Identity differs from the backup")
    require_idle(probe)
    require_equal(snapshot(probe, "matrix-baseline"), original, "active sound changed since backup")
    value = assignment_of(original)
    verified = []
    try:
        for target in SOURCE_IDS:
            data = bytes((target >> 4, target & 15))
            stage = f"matrix-{target:02X}"
            write_assignment(probe, data, stage)
            # A full-block response cannot be an echo of the two-byte write.
            reply = probe.read(bytes.fromhex(BLOCKS["assign"][0]), BLOCKS["assign"][1], stage + "/block")
            require_equal({"assign": reply}, {"assign": with_assignment(original, data)["assign"]}, stage)
            verified.append(f"{target:02X}")
            probe.log.record("id_verified", id=stage[-2:])
    finally:
        write_assignment(probe, value, "matrix-restore", restore=True)
        require_equal(snapshot(probe, "matrix-restore-check"), original, "matrix restore")
        probe.log.record("restore_verified", all_blocks=len(original), assignment=value.hex(" "))
    return {"status": "matrix verified", "ids": verified, "restored": value.hex(" ")}


def stage(probe, identity, original):
    if identify(probe) != identity:
        raise ProbeError("Identity differs from the backup")
    require_idle(probe)
    require_equal(snapshot(probe, "stage-baseline"), original, "active sound changed since backup")
    value = assignment_of(original)
    candidate = candidate_for(value)
    try:
        write_assignment(probe, candidate, "stage-assignment")
        require_equal(snapshot(probe, "stage-check"), with_assignment(original, candidate), "stage readback")
    except BaseException:
        write_assignment(probe, value, "stage-restore-on-failure", restore=True)
        require_equal(snapshot(probe, "stage-restore-check"), original, "stage restore")
        raise
    return {"status": "candidate ready for panel save", "candidate": candidate.hex(" ")}


def check(probe, identity, original, candidate):
    if identify(probe) != identity:
        raise ProbeError("Identity differs from the backup")
    require_idle(probe)
    expected = with_assignment(original, candidate_for(assignment_of(original))) if candidate else original
    require_equal(snapshot(probe, "recall-check"), expected, "recalled sound")
    return {"status": "recall verified", "blocks": len(expected), "assignment": assignment_of(expected).hex(" ")}


CUTOFF_ADDRESS = bytes.fromhex("10 00 0A 00")


def restore(probe, identity, original):
    """Restore only the EFFECT assignment and the two VCF cutoff nibbles, then verify all blocks."""
    if identify(probe) != identity:
        raise ProbeError("Identity differs from the backup")
    require_idle(probe)
    current = snapshot(probe, "recovery-context")
    value = assignment_of(original)
    observed = assignment_of(current)
    cutoff = original["vcf"][:2]
    observed_cutoff = current["vcf"][:2]
    expected_context = {**with_assignment(original, observed),
                        "vcf": observed_cutoff + original["vcf"][2:]}
    require_equal(current, expected_context, "recovery context differs from backup")
    if observed == value and observed_cutoff == cutoff:
        return {"status": "already restored", "assignment": value.hex(" "), "cutoff": cutoff.hex(" ")}
    if observed not in (value, candidate_for(value)) or max(observed_cutoff) > 15:
        raise ProbeError("Current assignment is neither the original nor the test candidate")
    if observed != value:
        write_assignment(probe, value, "recovery-assignment", restore=True)
    if observed_cutoff != cutoff:
        probe.send(frame(0x12, CUTOFF_ADDRESS, cutoff), "recovery-cutoff", restore=True)
    require_equal(snapshot(probe, "recovery-check"), original, "recovery verification")
    return {"status": "restore verified", "assignment": value.hex(" "), "cutoff": cutoff.hex(" ")}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("command", choices=("prepare", "run", "matrix", "stage", "check-candidate", "restore", "check-original"))
    parser.add_argument("--baseline", type=Path, required=True)
    parser.add_argument("--backup-sha256", help="SHA-256 reported by prepare")
    parser.add_argument("--report", type=Path, required=True)
    parser.add_argument("--allow-write", action="store_true", help="Test the current stopped sound buffer only")
    args = parser.parse_args()
    writers = {"run": run, "matrix": matrix, "stage": stage, "restore": restore}
    if (args.command in writers) != args.allow_write:
        parser.error("run, matrix, stage and restore require explicit --allow-write")
    if args.command != "prepare" and not args.backup_sha256:
        parser.error("this command requires the SHA-256 printed by prepare")
    if args.baseline.resolve() == args.report.resolve():
        parser.error("baseline and report must be different files")

    dll = ctypes.WinDLL("winmm")
    midi_ids = tuple(choose(ports(dll, family), r"^TB-3$") for family in ("midiIn", "midiOut"))
    with Journal(args.report) as journal:
        journal.record("ports", selected=midi_ids)
        try:
            if None in midi_ids:
                raise ProbeError("No unambiguous TB-3 USB MIDI pair")
            with IdleMidi(dll, *midi_ids) as io:
                probe = Probe(io, journal, audio=None)
                if args.command == "prepare":
                    result = prepare(probe, args.baseline)
                else:
                    identity, original, checksum = load_baseline(args.baseline)
                    if checksum != args.backup_sha256.lower():
                        raise ProbeError("Backup SHA-256 differs from prepare")
                    journal.record("backup_loaded", sha256=checksum)
                    result = (writers[args.command](probe, identity, original) if args.allow_write
                              else check(probe, identity, original, args.command == "check-candidate"))
        except (ProbeError, OSError, ValueError, KeyError) as error:
            result = {"status": "stopped", "error": str(error)}
        journal.record("result", **result)
    print(json.dumps(result))
    return 1 if result["status"] == "stopped" else 0


if __name__ == "__main__":
    raise SystemExit(main())
