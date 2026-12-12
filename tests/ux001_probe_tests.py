"""Hardware-free checks of the UX-001 transfer probe against a simulated TB-3 memory."""

from collections import deque
import hashlib
import json
from pathlib import Path
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import bug001_probe
import ux001_probe as probe
import ux009_probe

FIXTURE = Path(__file__).resolve().parent / "fixtures" / "ux001-acceptance-20261212.tb3patch"


class Journal:
    def __init__(self):
        self.events = []

    def record(self, event, **data):
        self.events.append((event, data))


class FakeTb3:
    """DT1 writes change the memory, RQ1 reads answer from it; optional faults for the failure paths."""

    def __init__(self, *, drop_efx2_write=False):
        self.memory = {}
        self.responses = deque()
        self.sent = []
        self.drop_efx2_write = drop_efx2_write
        for name, (address, size) in ux009_probe.BLOCKS.items():
            self.store(bytes.fromhex(address), bytes((7 * i + len(name)) % 16 for i in range(size)))
        self.store(ux009_probe.ASSIGNMENT, ux009_probe.CUTOFF)  # 0x36 differs from the fixture's 0x45

    def store(self, address, data):
        base = int.from_bytes(address, "big")
        for i, value in enumerate(data):
            self.memory[base + i] = value

    def load(self, address, size):
        base = int.from_bytes(address, "big")
        return bytes(self.memory.get(base + i, 0) for i in range(size))

    def receive(self, _timeout):
        return self.responses.popleft() if self.responses else None

    def send(self, data):
        self.sent.append(data)
        if data == bug001_probe.IDENTITY:
            self.responses.append(bytes.fromhex("F0 7E 10 06 02 41 7B 02 00 00 00 03 01 00 F7"))
            return
        address = data[7:11]
        if data[6] == 0x12:
            if self.drop_efx2_write and address == bytes.fromhex(ux009_probe.BLOCKS["efx2_roland"][0]):
                self.drop_efx2_write = False
                return
            self.store(address, data[11:-2])
            return
        size = int.from_bytes(data[11:15], "big")
        self.responses.append(bug001_probe.frame(0x12, address, self.load(address, size)))

    def assignment(self):
        return self.load(ux009_probe.ASSIGNMENT, 2)


class Ux001ProbeTests(unittest.TestCase):
    def setUp(self):
        self.folder = tempfile.TemporaryDirectory()
        self.baseline = Path(self.folder.name) / "baseline.json"

    def tearDown(self):
        self.folder.cleanup()

    def prepared(self, device):
        journal = Journal()
        result = ux009_probe.prepare(bug001_probe.Probe(device, journal, audio=None), self.baseline)
        identity, original, checksum = ux009_probe.load_baseline(self.baseline)
        self.assertEqual(checksum, result["sha256"])
        return identity, original, journal

    def test_fixture_is_the_preset_from_the_acceptance_session(self):
        name, blocks, target = probe.load_preset(FIXTURE)
        self.assertEqual(name, "TB-3 Receive 2026-12-12 20:47")
        self.assertEqual(target, bytes((4, 5)))
        self.assertEqual(blocks["efx2_roland"].hex(" ").upper(),
                         "04 00 00 01 00 04 00 00 04 05 00 0A 04 03 03 0B 00 01 06 04 00 00")

    def test_transfer_restores_a_differing_target_and_then_the_original_sound(self):
        device = FakeTb3()
        identity, original, _ = self.prepared(device)
        before = {address: value for address, value in device.memory.items()}
        journal = Journal()
        result = probe.run(bug001_probe.Probe(device, journal, audio=None), identity, original, FIXTURE)
        self.assertEqual(result["blocks_verified_identical"], 4)
        self.assertEqual(result["effect_target"], "restored and verified")
        self.assertEqual(result["effect_target_after"], "04 05")
        self.assertEqual(result["start"], "03 06")
        self.assertEqual(device.memory, before)  # every block and the target are back
        writes = [data for data in device.sent if len(data) > 6 and data[0] == 0xF0 and data[6] == 0x12]
        self.assertFalse(any(data[0] != 0xF0 for data in device.sent), "a controller value was sent")
        self.assertEqual(sum(1 for data in writes if data[7:11] == ux009_probe.ASSIGNMENT), 2)  # restore + original

    def test_hidden_reference_bytes_are_reported_separately(self):
        # Hardware run 12.12.2026: the Dope Robot EFX views kept bytes no official block carries.
        device = FakeTb3()
        identity, original, _ = self.prepared(device)
        efx2 = int.from_bytes(bytes.fromhex(ux009_probe.BLOCKS["efx2"][0]), "big")
        original_send = device.send

        def send(data):
            original_send(data)
            if data[6:7] == b"\x12" and data[7:11] == bytes.fromhex(ux009_probe.BLOCKS["efx2_roland"][0]):
                device.memory[efx2 + 0x24] = 0x45  # a hidden slot follows the transferred effect type
        device.send = send
        result = probe.run(bug001_probe.Probe(device, Journal(), audio=None), identity, original, FIXTURE)
        self.assertEqual(result["blocks_verified_identical"], 4)
        self.assertEqual(list(result["hidden_differences"]), ["efx2"])
        self.assertIn("official view restored", result["status"])

    def test_a_lost_block_write_is_reported_and_the_original_is_still_restored(self):
        device = FakeTb3(drop_efx2_write=True)
        identity, original, _ = self.prepared(device)
        before = dict(device.memory)
        with self.assertRaises(bug001_probe.ProbeError):
            probe.run(bug001_probe.Probe(device, Journal(), audio=None), identity, original, FIXTURE)
        self.assertEqual(device.memory, before)

    def test_a_preset_without_effect_target_is_refused_before_any_write(self):
        device = FakeTb3()
        identity, original, _ = self.prepared(device)
        data = json.loads(FIXTURE.read_text(encoding="utf-8"))
        del data["effectAssignment"]
        older = Path(self.folder.name) / "older.tb3patch"
        older.write_text(json.dumps(data), encoding="utf-8")
        sent = len(device.sent)
        with self.assertRaises(bug001_probe.ProbeError):
            probe.run(bug001_probe.Probe(device, Journal(), audio=None), identity, original, older)
        self.assertEqual(device.sent[sent:], [])

    def test_backup_checksum_is_the_file_checksum(self):
        device = FakeTb3()
        self.prepared(device)
        self.assertEqual(ux009_probe.load_baseline(self.baseline)[2],
                         hashlib.sha256(self.baseline.read_bytes()).hexdigest())


if __name__ == "__main__":
    unittest.main()
