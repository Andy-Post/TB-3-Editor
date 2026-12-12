"""Hardware-free checks of the UX-001 controller probe against a TB-3 that applies CCs as measured."""

from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import ux001_cc_probe as probe
import ux009_probe

ADDRESS = {bytes.fromhex(address): name for name, (address, _) in ux009_probe.BLOCKS.items()}


class Journal:
    def __init__(self):
        self.events = []

    def record(self, event, **data):
        self.events.append((event, data))


class MeasuredTb3:
    """Block memory plus the controller effects read back on 12.12.2026 (cc-run/cc-panel reports)."""

    def __init__(self):
        self.blocks = {name: bytearray(size) for name, (_, size) in ux009_probe.BLOCKS.items()}
        self.blocks["patch_roland"][16] = 127
        self.blocks["vcf"][7] = 127
        self.blocks["distortion_roland"][2] = self.blocks["distortion"][2] = 3
        self.blocks["vcf"][0:2] = b"\x03\x00"
        self.blocks["assign"][6:8] = b"\x04\x05"
        self.blocks["assign"][14:16] = b"\x04\x08"  # Accent raw 72
        self.log = Journal()
        self.sent = []

    class io:  # require_idle: nothing playing
        @staticmethod
        def receive(_timeout):
            return None

    def send(self, data, stage, restore=False):
        self.sent.append((stage, bytes(data)))
        if data[0] == 0xB1:
            cc, value = data[1], data[2]
            nibbles = bytes((value * 2 >> 4, value * 2 & 15))
            if cc == 13:
                self.blocks["patch_roland"][16] = self.blocks["vcf"][7] = value
            elif cc == 17:
                self.blocks["distortion_roland"][2] = self.blocks["distortion"][2] = value * 120 // 127
            elif cc == 74:
                self.blocks["vcf"][0:2] = nibbles
            elif cc == 16:
                self.blocks["assign"][14:16] = nibbles
        elif data[0] == 0xF0:
            address, payload = bytes(data[7:11]), data[11:-2]
            if address == ux009_probe.ASSIGNMENT:
                self.blocks["assign"][6:8] = payload
                return
            name = ADDRESS[address]
            self.blocks[name][:] = payload
            # The official block and its recall view hold the same Decay and Drive bytes.
            if name == "patch_roland":
                self.blocks["vcf"][7] = data[11 + 16]
            if name == "distortion_roland":
                self.blocks["distortion"][2] = data[11 + 2]

    def read(self, address, size, stage, allow_missing=False):
        if address == ux009_probe.ASSIGNMENT:
            return bytes(self.blocks["assign"][6:8])
        return bytes(self.blocks[ADDRESS[address]])


class ControllerProbeTests(unittest.TestCase):
    def setUp(self):
        probe.identify = lambda _probe: b"id"
        self.device = MeasuredTb3()
        self.original = {name: bytes(data) for name, data in self.device.blocks.items()}

    def test_cc13_and_cc17_change_official_block_bytes_and_are_restored(self):
        result = probe.run(self.device, b"id", self.original)
        self.assertEqual(result["tests"]["env-mod-y"]["changed"]["patch_roland"],
                         [{"offset": 16, "before": 127, "after": 20}])
        self.assertEqual(result["tests"]["effect"]["changed"]["distortion_roland"],
                         [{"offset": 2, "before": 3, "after": 103}])
        self.assertEqual({name: bytes(data) for name, data in self.device.blocks.items()}, self.original)

    def test_panel_controllers_restore_recall_views_and_accent_exactly(self):
        result = probe.run(self.device, b"id", self.original, {"cutoff": 74, "accent": 16}, exact=True)
        self.assertIn("vcf", result["tests"]["cutoff"]["changed"])
        self.assertEqual(result["tests"]["accent"]["changed"], {"assign": [{"offset": 14, "before": 4, "after": 2}]})
        self.assertIn(("cc16-restore/accent", bytes((0xB1, 16, 36))), self.device.sent)
        self.assertEqual({name: bytes(data) for name, data in self.device.blocks.items()}, self.original)

    def test_odd_accent_raw_is_not_guessed(self):
        self.device.blocks["assign"][14:16] = b"\x04\x09"
        self.original = {name: bytes(data) for name, data in self.device.blocks.items()}
        with self.assertRaisesRegex(probe.ProbeError, "odd"):
            probe.run(self.device, b"id", self.original, {"accent": 16}, exact=True)

    def test_transfer_round_trip_restores_sound_a_and_the_backup(self):
        result = probe.transfer(self.device, b"id", self.original)
        self.assertEqual(result["status"], "transfer verified, original restored")
        self.assertEqual(result["controllers_after_load"], {"accent": 36, "cutoff": 24, "env-mod-x": 0, "resonance": 0})
        self.assertEqual({name: bytes(data) for name, data in self.device.blocks.items()}, self.original)
        load = [data[1] for stage, data in self.device.sent if stage.startswith("load/") and data[0] == 0xB1]
        self.assertEqual(load, [16, 74, 12, 71])

    def test_transfer_reports_a_controller_the_load_did_not_restore(self):
        send = self.device.send

        def drop_cutoff(data, stage, restore=False):
            if stage == "load/cutoff":
                return
            send(data, stage, restore)

        self.device.send = drop_cutoff
        result = probe.transfer(self.device, b"id", self.original)
        self.assertEqual(result["status"], "transfer differs from sound A")
        self.assertEqual({name: bytes(data) for name, data in self.device.blocks.items()}, self.original)

    def test_scatter_and_tuning_are_never_sent(self):
        probe.run(self.device, b"id", self.original)
        probe.run(self.device, b"id", self.original, probe.PANEL_CONTROLLERS, exact=True)
        controllers = {data[1] for _, data in self.device.sent if data[0] == 0xB1}
        self.assertFalse(controllers & {68, 69, 104})


if __name__ == "__main__":
    unittest.main()
