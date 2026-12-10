"""Hardware-free checks of the BUG-001 diagnostic transaction."""

from array import array
from collections import deque
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import bug001_probe as probe


class Journal:
    def __init__(self):
        self.events = []

    def record(self, event, **data):
        self.events.append((event, data))


class FakeDevice:
    def __init__(self, *, reference_available=True, lose_reply=False, reject_restore=False,
                 settings_available=True):
        self.values = {"pan": 1, "level": 0, "depth": 100, "switch": 1}
        self.responses = deque()
        self.sent = []
        self.reference_available = reference_available
        self.lose_reply = lose_reply
        self.reject_restore = reject_restore
        self.settings_available = settings_available
        self.drop_roland = False

    def receive(self, _timeout):
        return self.responses.popleft() if self.responses else None

    def send(self, data):
        self.sent.append(data)
        if data == probe.IDENTITY:
            self.responses.append(bytes.fromhex("F0 7E 10 06 02 41 7B 02 00 00 00 03 01 00 F7"))
            return
        if data[0] != 0xF0:
            return
        address = data[7:11]
        if data[6] == 0x12:
            offset = address[-1]
            assert address[:3] == probe.OFFICIAL[:3]
            name, = [name for name, spec in probe.SLOTS.items() if spec[0] == offset]
            value = data[11] * 16 + data[12]
            if self.reject_restore and name == "level" and value == 0:
                return
            self.values[name] = value
            if self.lose_reply and name == "level" and value == 64:
                self.drop_roland = True
            return
        assert data[6] == 0x11
        if address == probe.SETTINGS:
            if not self.settings_available:
                return
            payload = bytes((0, 1, 0))
        elif address == probe.OFFICIAL:
            if self.drop_roland:
                self.drop_roland = False
                return
            payload = bytearray(26)
            payload[0] = 4
            for name, (offset, _, _) in probe.SLOTS.items():
                # The official view fails to report PAN Level updates.
                value = 0 if name == "level" and self.values["pan"] == 1 else self.values[name]
                payload[offset:offset + 2] = bytes(divmod(value, 16))
        else:
            assert address == probe.REFERENCE
            if not self.reference_available:
                return
            payload = bytearray(95)
            payload[0] = 4
            for name, (_, offset, _) in probe.SLOTS.items():
                payload[offset] = self.values[name]
        self.responses.append(probe.frame(0x12, address, payload))


class Bug001ProbeTest(unittest.TestCase):
    def run_probe(self, hardware, allow_write=True):
        journal = Journal()
        result = probe.Probe(hardware, journal, audio=None, wait=lambda _: None).run(allow_write)
        return result, journal

    def test_winmm_port_name_stops_before_driver_padding(self):
        raw = "IN (TB-3)".encode("utf-16-le") + b"\0\0\x00\xd8\xff\xff"
        self.assertEqual(probe.port_name(raw), "IN (TB-3)")

    def test_wire_and_validation(self):
        raw_level_49 = bytes.fromhex("F0 41 10 00 00 7B 12 00 20 20 12 03 01 2A F7")
        self.assertEqual(probe.frame(0x12, bytes.fromhex("00 20 20 12"), bytes((3, 1))), raw_level_49)
        self.assertEqual(probe.frame(0x11, probe.REFERENCE, bytes((0, 0, 0, 95))),
                         bytes.fromhex("F0 41 10 00 00 7B 11 10 00 10 00 00 00 00 5F 01 F7"))
        self.assertEqual(probe.decode(raw_level_49, bytes.fromhex("00 20 20 12"), 2), bytes((3, 1)))
        self.assertIsNone(probe.decode(raw_level_49[:-2] + b"\x00\xF7", probe.OFFICIAL, 2))
        self.assertIsNone(probe.decode(raw_level_49[:-2] + b"\x00\xF7", bytes.fromhex("00 20 20 12"), 2))

    def test_bundled_probe_distinguishes_banks_and_restores(self):
        hardware = FakeDevice()
        original = dict(hardware.values)
        result, journal = self.run_probe(hardware)
        self.assertTrue(result["restored"])
        self.assertEqual(result["writes"], {
            "PAN-level": {"requested": 64, "roland": 0, "doperobot": 64},
            "TRE-level": {"requested": 64, "roland": 64, "doperobot": 64},
            "TRE-depth": {"requested": 0, "roland": 0, "doperobot": 0},
        })
        self.assertEqual(hardware.values, original)
        writes = [item["raw"] for event, item in journal.events
                  if event == "send_attempt" and " 7B 12 " in item["raw"]]
        self.assertTrue(all(item.startswith("F0 41 10 00 00 7B 12 00 20 20 ") for item in writes))
        self.assertEqual(len([msg for msg in hardware.sent if msg[0] == 0x91]),
                         len([msg for msg in hardware.sent if msg[0] == 0x81]))

    def test_read_only_and_missing_baseline_are_write_free(self):
        hardware = FakeDevice(reference_available=False)
        result, _ = self.run_probe(hardware, allow_write=False)
        self.assertEqual(result["status"], "read-only")
        self.assertEqual(len(hardware.sent), 3)
        hardware = FakeDevice(reference_available=False)
        with self.assertRaises(probe.ProbeError):
            self.run_probe(hardware)
        self.assertTrue(all(msg == probe.IDENTITY or msg[6] == 0x11 for msg in hardware.sent))

    def test_timeout_after_write_still_restores_and_sends_note_off(self):
        hardware = FakeDevice(lose_reply=True)
        original = dict(hardware.values)
        result, _ = self.run_probe(hardware)
        self.assertEqual(result["status"], "interrupted")
        self.assertTrue(result["restored"])
        self.assertEqual(hardware.values, original)
        self.assertIn(bytes((0x81, 48, 0)), hardware.sent)

    def test_conflicting_level_baselines_stop_before_any_parameter_write(self):
        hardware = FakeDevice()
        hardware.values["level"] = 100
        with self.assertRaisesRegex(probe.ProbeError, r"level \(Roland 0, Dope Robot 100\)"):
            self.run_probe(hardware)
        self.assertTrue(all(msg == probe.IDENTITY or msg[6] == 0x11 for msg in hardware.sent))

    def test_missing_channel_runs_midi_comparison_without_notes(self):
        hardware = FakeDevice(settings_available=False)
        result, _ = self.run_probe(hardware)
        self.assertTrue(result["restored"])
        self.assertEqual(len(result["writes"]), 3)
        self.assertTrue(all(msg[0] == 0xF0 for msg in hardware.sent))

    def test_restore_failure_is_explicit(self):
        result, _ = self.run_probe(FakeDevice(reject_restore=True))
        self.assertEqual(result["status"], "restore-unverified")
        self.assertFalse(result["restored"])

    def test_stereo_channels_are_evaluated_independently(self):
        audio = array("h", [200, 400] * 100).tobytes()
        self.assertEqual(probe.audio_metrics(audio, 100, 0, 1), [[200, 400]] * 10)


if __name__ == "__main__":
    unittest.main()
