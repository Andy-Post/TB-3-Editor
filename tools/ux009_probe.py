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


def restore(probe, identity, original):
    if identify(probe) != identity:
        raise ProbeError("Identity differs from the backup")
    require_idle(probe)
    current = snapshot(probe, "recovery-context")
    value = assignment_of(original)
    observed = assignment_of(current)
    require_equal(current, with_assignment(original, observed), "recovery context differs from backup")
    if observed == value:
        return {"status": "already restored", "assignment": value.hex(" ")}
    if observed != candidate_for(value):
        raise ProbeError("Current assignment is neither the original nor the test candidate")
    write_assignment(probe, value, "recovery", restore=True)
    require_equal(snapshot(probe, "recovery-check"), original, "recovery verification")
    return {"status": "restore verified", "assignment": value.hex(" ")}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("command", choices=("prepare", "run", "restore"))
    parser.add_argument("--baseline", type=Path, required=True)
    parser.add_argument("--backup-sha256", help="SHA-256 reported by prepare")
    parser.add_argument("--report", type=Path, required=True)
    parser.add_argument("--allow-write", action="store_true", help="Test the current stopped sound buffer only")
    args = parser.parse_args()
    if (args.command != "prepare") != args.allow_write:
        parser.error("run and restore require explicit --allow-write; prepare is read-only")
    if args.allow_write and not args.backup_sha256:
        parser.error("run and restore require the SHA-256 printed by prepare")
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
                    result = (run if args.command == "run" else restore)(probe, identity, original)
        except (ProbeError, OSError, ValueError, KeyError) as error:
            result = {"status": "stopped", "error": str(error)}
        journal.record("result", **result)
    print(json.dumps(result))
    return 1 if result["status"] == "stopped" else 0


if __name__ == "__main__":
    raise SystemExit(main())
