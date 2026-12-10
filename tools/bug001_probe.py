"""Reversible BUG-001 diagnostic on Windows using the standard-library WinMM bindings."""

import argparse
from array import array
import ctypes as c
from datetime import datetime
import json
import math
import os
from pathlib import Path
from queue import Empty, Queue
import re
import sys
import time
import wave


IDENTITY = bytes.fromhex("F0 7E 7F 06 01 F7")
TB3_REPLY = bytes.fromhex("F0 7E 10 06 02 41 7B 02 00 00")
PREFIX = bytes.fromhex("F0 41 10 00 00 7B")
OFFICIAL = bytes.fromhex("00 20 20 00")
REFERENCE = bytes.fromhex("10 00 10 00")
SETTINGS = bytes.fromhex("01 00 00 00")
SLOTS = {
    "switch": (0x02, 0x18, 1),
    "depth": (0x0E, 0x1E, 100),
    "pan": (0x10, 0x1F, 1),
    "level": (0x12, 0x20, 100),
}


def frame(command, address, payload):
    body = address + payload
    return PREFIX + bytes([command]) + body + bytes([-sum(body) % 128, 0xF7])


def decode(frame_bytes, address, size):
    if (len(frame_bytes) == 13 + size and frame_bytes.startswith(PREFIX + b"\x12" + address)
            and frame_bytes[-1] == 0xF7 and all(x < 128 for x in frame_bytes[7:-1])
            and sum(frame_bytes[7:-1]) % 128 == 0):
        return frame_bytes[11:-2]
    return None


class ProbeError(RuntimeError):
    pass


class Journal:
    def __init__(self, path):
        self.file = path.open("x", encoding="utf-8")

    def __enter__(self):
        return self

    def __exit__(self, *_):
        self.file.close()

    def record(self, event, **data):
        self.file.write(json.dumps({"at": datetime.now().astimezone().isoformat(),
                                    "event": event, **data}) + "\n")
        self.file.flush()
        os.fsync(self.file.fileno())


class MidiHeader(c.Structure):
    _fields_ = [("data", c.c_void_p), ("length", c.c_uint), ("used", c.c_uint),
                ("user", c.c_size_t), ("flags", c.c_uint), ("next", c.c_void_p),
                ("reserved", c.c_size_t), ("offset", c.c_uint), ("padding", c.c_size_t * 8)]


class WaveHeader(c.Structure):
    _fields_ = [("data", c.c_void_p), ("length", c.c_uint), ("used", c.c_uint),
                ("user", c.c_size_t), ("flags", c.c_uint), ("loops", c.c_uint),
                ("next", c.c_void_p), ("reserved", c.c_size_t)]


class WaveFormat(c.Structure):
    _pack_ = 1
    _fields_ = [("format", c.c_ushort), ("channels", c.c_ushort), ("rate", c.c_uint),
                ("bytes_per_second", c.c_uint), ("block", c.c_ushort), ("bits", c.c_ushort),
                ("extra", c.c_ushort)]


def mm(result, action):
    if result:
        raise ProbeError(f"{action} failed (WinMM {result})")


def port_name(raw):
    end = next((index for index in range(0, len(raw), 2)
                if raw[index:index + 2] == b"\0\0"), len(raw))
    return raw[:end].decode("utf-16-le", errors="replace")


def ports(dll, family):
    devices = {}
    for index in range(getattr(dll, family + "GetNumDevs")()):
        # MIDIINCAPSW, MIDIOUTCAPSW and WAVEINCAPSW start with the same fields.
        caps = c.create_string_buffer({"midiIn": 76, "midiOut": 84, "waveIn": 80}[family])
        mm(getattr(dll, family + "GetDevCapsW")(c.c_size_t(index), caps, c.sizeof(caps)),
           f"{family}GetDevCapsW")
        devices[index] = port_name(caps.raw[8:72])
    return devices


class WinMidi:
    def __init__(self, dll, input_id, output_id):
        self.dll = dll
        self.input, self.output = c.c_void_p(), c.c_void_p()
        self.incoming = Queue()
        self.buffers = []
        self.callback = c.WINFUNCTYPE(None, c.c_void_p, c.c_uint, c.c_size_t,
                                     c.c_size_t, c.c_size_t)(self.on_input)
        self.input_id, self.output_id = input_id, output_id

    def __enter__(self):
        try:
            mm(self.dll.midiInOpen(c.byref(self.input), self.input_id, self.callback,
                                   c.c_size_t(0), 0x30000), "midiInOpen")
            for _ in range(4):
                data = c.create_string_buffer(1024)
                header = MidiHeader(c.addressof(data), len(data))
                mm(self.dll.midiInPrepareHeader(self.input, c.byref(header), c.sizeof(header)),
                   "midiInPrepareHeader")
                self.buffers.append((data, header))
                mm(self.dll.midiInAddBuffer(self.input, c.byref(header), c.sizeof(header)), "midiInAddBuffer")
            mm(self.dll.midiInStart(self.input), "midiInStart")
            mm(self.dll.midiOutOpen(c.byref(self.output), self.output_id, c.c_size_t(0),
                                    c.c_size_t(0), 0), "midiOutOpen")
            return self
        except BaseException:
            self.__exit__()
            raise

    def __exit__(self, *_):
        if self.output:
            self.dll.midiOutClose(self.output)
        if self.input:
            self.dll.midiInReset(self.input)
            for _, header in self.buffers:
                self.dll.midiInUnprepareHeader(self.input, c.byref(header), c.sizeof(header))
            self.dll.midiInClose(self.input)

    def on_input(self, _channel, message, _instance, param, _time):
        if message in (0x3C4, 0x3C6):  # MIM_LONGDATA / MIM_LONGERROR
            header = MidiHeader.from_address(param)
            data = c.string_at(header.data, header.used) if message == 0x3C4 else b""
            self.incoming.put((data, param))
        elif message == 0x3C3:
            status = param & 0xFF
            if status in (0xFA, 0xFB) or (status & 0xF0 == 0x90 and param >> 16 & 0x7F):
                self.incoming.put((bytes([status]), None))

    def receive(self, timeout):
        try:
            data, header = self.incoming.get(timeout=timeout)
        except Empty:
            return None
        if header is not None:
            mm(self.dll.midiInAddBuffer(self.input, c.c_void_p(header), c.sizeof(MidiHeader)),
               "midiInAddBuffer")
        return data

    def send(self, data):
        if data[0] != 0xF0:
            mm(self.dll.midiOutShortMsg(self.output, int.from_bytes(data, "little")), "midiOutShortMsg")
            return
        buffer = c.create_string_buffer(data)
        header = MidiHeader(c.addressof(buffer), len(data))
        mm(self.dll.midiOutPrepareHeader(self.output, c.byref(header), c.sizeof(header)),
           "midiOutPrepareHeader")
        try:
            mm(self.dll.midiOutLongMsg(self.output, c.byref(header), c.sizeof(header)), "midiOutLongMsg")
            deadline = time.monotonic() + 2
            while not header.flags & 1:
                if time.monotonic() >= deadline:
                    raise ProbeError("SysEx output did not complete")
                time.sleep(0.005)
        except BaseException:
            self.dll.midiOutReset(self.output)
            raise
        finally:
            mm(self.dll.midiOutUnprepareHeader(self.output, c.byref(header), c.sizeof(header)),
               "midiOutUnprepareHeader")


class Audio:
    def __init__(self, dll, device):
        self.dll = dll
        self.handle = c.c_void_p()
        self.rate = 44100
        self.buffer = c.create_string_buffer(90 * self.rate * 4)
        self.header = WaveHeader(c.addressof(self.buffer), len(self.buffer))
        self.format = WaveFormat(1, 2, self.rate, self.rate * 4, 4, 16, 0)
        self.device = device
        self.started = None
        self.prepared = False

    def start(self):
        mm(self.dll.waveInOpen(c.byref(self.handle), self.device, c.byref(self.format),
                               c.c_size_t(0), c.c_size_t(0), 0), "waveInOpen (stereo PCM)")
        mm(self.dll.waveInPrepareHeader(self.handle, c.byref(self.header), c.sizeof(self.header)),
           "waveInPrepareHeader")
        self.prepared = True
        mm(self.dll.waveInAddBuffer(self.handle, c.byref(self.header), c.sizeof(self.header)),
           "waveInAddBuffer")
        mm(self.dll.waveInStart(self.handle), "waveInStart")
        self.started = time.monotonic()

    def finish(self, path, windows):
        if not self.handle:
            return {}
        reset = self.dll.waveInReset(self.handle)
        unprepare = 0
        if self.prepared:
            unprepare = self.dll.waveInUnprepareHeader(self.handle, c.byref(self.header), c.sizeof(self.header))
        closed = self.dll.waveInClose(self.handle)
        self.handle = c.c_void_p()
        mm(reset, "waveInReset")
        mm(unprepare, "waveInUnprepareHeader")
        mm(closed, "waveInClose")
        if self.started is None:
            return {}
        data = self.buffer.raw[:self.header.used]
        with path.open("xb") as file, wave.open(file, "wb") as wav:
            wav.setparams((2, 2, self.rate, 0, "NONE", "not compressed"))
            wav.writeframes(data)
        return {name: audio_metrics(data, self.rate, start - self.started, end - self.started)
                for name, (start, end) in windows.items()}


def audio_metrics(data, rate, start, end):
    samples = array("h")
    samples.frombytes(data[max(0, round(start * rate)) * 4:round(end * rate) * 4])
    window = rate // 10
    rms = []
    for i in range(0, len(samples) - 2 * window + 1, 2 * window):
        rms.append([round(math.sqrt(sum(x * x for x in samples[i + ch:i + 2 * window:2]) / window))
                    for ch in range(2)])
    return rms  # Stereo RMS per 100 ms in 16-bit PCM units.


def compare_audio(rms):
    results = {}
    for stage in ("TRE-level", "PAN-level", "TRE-depth"):
        levels = [rms.get(stage + "/" + phase, []) for phase in ("before", "after-read", "restored")]
        if not all(len(phase) >= 5 and max(map(max, phase)) >= 32 for phase in (levels[0], levels[2])):
            results[stage] = "baseline or restored tone unavailable"
            continue
        # Compare average channel energy and stereo balance across a full window.
        # Retain the time series and raw WAV for modulation that averages out.
        if not levels[1]:
            results[stage] = "no post-read audio"
            continue
        mean = [[math.sqrt(sum(pair[ch] ** 2 for pair in phase) / len(phase))
                 for ch in range(2)] for phase in levels]
        results[stage] = dict(zip(("baseline", "post_read", "restored"), mean))
    if "final-restored" in rms:
        results["final-restored"] = rms["final-restored"]
    return results


def require_only_changes(before, after, fields, stage):
    for source, a, b, slot_index, width in zip(
            ("Roland", "Dope Robot"), before, after, (0, 1), (2, 1)):
        if b is None:
            raise ProbeError(f"{source} response missing at {stage}")
        allowed = {SLOTS[key][slot_index] + byte for key in fields for byte in range(width)}
        if any(x != y and index not in allowed for index, (x, y) in enumerate(zip(a, b))):
            raise ProbeError(f"{source} changed outside the test fields at {stage}")


class Probe:
    def __init__(self, io, journal, audio, wait=time.sleep):
        self.io, self.log, self.audio, self.wait = io, journal, audio, wait
        self.touched = []
        self.wrote_parameter = False
        self.windows = {}
        self.measurements = {}

    def send(self, data, stage, restore=False):
        try:
            self.log.record("send_attempt", stage=stage, raw=data.hex(" ").upper())
        except OSError:
            if not restore:
                raise
            self.io.send(data)
            raise
        self.io.send(data)
        self.log.record("sent", stage=stage)

    def exchange(self, outgoing, match, stage, allow_missing=False):
        # Consume queued replies before sending the next request.
        for _ in range(32):
            stale = self.io.receive(0)
            if stale is None:
                break
            self.log.record("discarded_input", stage=stage, raw=stale.hex(" ").upper())
        else:
            raise ProbeError("Input queue could not be drained")
        self.send(outgoing, stage)
        deadline = time.monotonic() + 1.5
        while (remaining := deadline - time.monotonic()) > 0:
            data = self.io.receive(remaining)
            if data is None:
                break
            self.log.record("receive", stage=stage, raw=data.hex(" ").upper())
            result = match(data)
            if result is not None:
                return result
        self.log.record("timeout", stage=stage)
        if not allow_missing:
            raise ProbeError(f"No valid reply for {stage}")
        return None

    def read(self, address, size, stage, allow_missing=False):
        return self.exchange(frame(0x11, address, size.to_bytes(4, "big")),
                             lambda data: decode(data, address, size), stage, allow_missing)

    def snapshot(self, stage):
        official = self.read(OFFICIAL, 26, stage + "/roland")
        reference = self.read(REFERENCE, 95, stage + "/doperobot", allow_missing=True)
        views = {"roland": {"type": official[0]}}
        if reference is not None:
            views["doperobot"] = {"type": reference[0]}
        for name, (off, ref, _) in SLOTS.items():
            views["roland"][name] = 16 * official[off] + official[off + 1]
            if reference is not None:
                views["doperobot"][name] = reference[ref]
        self.log.record("snapshot", stage=stage, values=views)
        self.measurements[stage] = views
        return (official, reference), views

    def write(self, name, value, stage, restore=False):
        offset, _, maximum = SLOTS[name]
        if name == "switch" or not 0 <= value <= maximum:
            raise ProbeError(f"Value outside BUG-001 write scope: {name}={value}")
        if name not in self.touched:
            self.touched.append(name)  # A failed send can still require restoration.
        self.wrote_parameter = True
        self.send(frame(0x12, OFFICIAL[:3] + bytes([offset]), bytes(divmod(value, 16))), stage, restore)

    def verify_baseline(self, baseline, views):
        official, reference = baseline
        roland = views["roland"]
        if reference is None:
            raise ProbeError("Write test requires a confirmed Dope Robot backup")
        doperobot = views["doperobot"]
        differences = [f"{key} (Roland {value}, Dope Robot {doperobot[key]})"
                       for key, value in roland.items() if value != doperobot[key]]
        if differences:
            raise ProbeError("Restore baseline differs: " + ", ".join(differences))
        if roland["type"] != 4 or roland["switch"] != 1:
            raise ProbeError("Write test requires EFX1 Tremolo and Switch On")
        if any(roland[key] > maximum or official[offset] > 15 or official[offset + 1] > 15
               for key, (offset, _, maximum) in SLOTS.items()):
            raise ProbeError("Write test requires valid baseline slot values")
        return roland

    def hear(self, stage, seconds):
        print(stage, flush=True)
        start = time.monotonic()
        self.wait(seconds)
        self.windows[stage] = (start, time.monotonic())

    def run(self, allow_write):
        def identity(data):
            return data if (len(data) == 15 and data.startswith(TB3_REPLY) and data[-1] == 0xF7
                            and all(x < 128 for x in data[1:-1])) else None
        self.exchange(IDENTITY, identity, "identity")
        baseline, views = self.snapshot("baseline")
        if not allow_write:
            return {"status": "read-only", "snapshots": self.measurements}
        again, _ = self.snapshot("baseline-check")
        if baseline != again:
            raise ProbeError("Baseline changed between reads")
        original = self.verify_baseline(baseline, views)
        self.log.record("backup", roland=baseline[0].hex(), doperobot=baseline[1].hex())
        settings = self.read(SETTINGS, 3, "midi-settings", allow_missing=True)
        tone = None
        if settings is None or settings[1] > 15:
            self.log.record("test_tone_unavailable", detail="No verified MIDI input channel")
            print("No verified MIDI input channel; continuing with the MIDI measurements.", flush=True)
        else:
            tone = (bytes([0x90 | settings[1], 48, 80]), bytes([0x80 | settings[1], 48, 0]))
        if self.audio:
            try:
                self.audio.start()
            except ProbeError as error:
                self.log.record("audio_unavailable", detail=str(error))
                print("USB audio unavailable. Listen to the named phases on the TB-3.", flush=True)
        # A TB-3 can emit clocks while stopped. Watch for playing/held notes or
        # explicit starts before any test tone or parameter write.
        idle_until = time.monotonic() + 0.6
        while (remaining := idle_until - time.monotonic()) > 0:
            incoming = self.io.receive(remaining)
            if incoming is None:
                break
            if len(incoming) == 1:
                raise ProbeError("Incoming notes or Start/Continue: stop playback before the probe")

        result = {"status": "measured", "snapshots": self.measurements, "writes": {}}
        level = 64 if original["level"] != 64 else 0
        depth = 0 if original["depth"] >= 32 else 100
        try:
            for mode in (original["pan"], 1 - original["pan"]):
                stage = "TRE-level" if mode == 0 else "PAN-level"
                result["writes"][stage] = self.measure(
                    mode, "level", level, stage, original, baseline, tone)
            result["writes"]["TRE-depth"] = self.measure(
                0, "depth", depth, "TRE-depth", original, baseline, tone)
        except (ProbeError, OSError, KeyboardInterrupt) as error:
            probe_error = str(error) or type(error).__name__
            result.update(status="interrupted", error=probe_error)
        finally:
            if self.wrote_parameter:
                errors = []
                for name in reversed(self.touched):
                    try:
                        self.write(name, original[name], "restore/" + name, restore=True)
                    except (ProbeError, OSError, KeyboardInterrupt) as error:
                        errors.append(str(error) or type(error).__name__)
                try:
                    self.wait(0.3)
                    restored, _ = self.snapshot("restored")
                    result["restored"] = not errors and restored == baseline
                except (ProbeError, OSError, KeyboardInterrupt) as error:
                    errors.append(str(error) or type(error).__name__)
                    result["restored"] = False
                if not result["restored"]:
                    result.update(status="restore-unverified", restore_errors=errors)
        if result.get("restored") and result["status"] == "measured":
            try:
                try:
                    if tone:
                        self.send(tone[0], "final-restored/tone")
                    self.hear("final-restored", 1.4)
                finally:
                    if tone:
                        self.send(tone[1], "final-restored/note-off", restore=True)
            except (ProbeError, OSError, KeyboardInterrupt) as error:
                result.update(status="interrupted", error=str(error) or type(error).__name__)
        return result

    def measure(self, mode, target, value, stage, original, baseline, tone):
        _, before = self.snapshot(stage + "/before-mode")
        if before["roland"]["pan"] != mode:
            self.write("pan", mode, stage + "/pan")
            self.wait(0.3)
        raw_before, before = self.snapshot(stage + "/before")
        require_only_changes(baseline, raw_before, {"pan"}, stage)
        for view in before.values():
            if view != {**original, "pan": mode}:
                raise ProbeError(f"Baseline or Pan Select not confirmed for {stage}")
        if raw_before == baseline and "pan" in self.touched:
            self.touched.remove("pan")
        try:
            if tone:
                self.send(tone[0], stage + "/tone")
            self.hear(stage + "/before", 1.4)
            self.write(target, value, stage + "/write")
            self.hear(stage + "/before-read", 0.35)
            raw_after, after = self.snapshot(stage + "/after")
            require_only_changes(raw_before, raw_after, {target}, stage)
            self.hear(stage + "/after-read", 1.4)
            self.write(target, original[target], stage + "/restore", restore=True)
            self.wait(0.3)
            restored, _ = self.snapshot(stage + "/restored")
            if restored != raw_before:
                raise ProbeError(f"Readback differs after restoring {stage}")
            self.touched.remove(target)
            self.hear(stage + "/restored", 1.4)
            return {"requested": value, **{name: slots[target] for name, slots in after.items()}}
        finally:
            if tone:
                self.send(tone[1], stage + "/note-off", restore=True)


def choose(devices, name_pattern):
    matches = [index for index, name in devices.items() if re.search(name_pattern, name, re.I)]
    return matches[0] if len(matches) == 1 else None


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("command", choices=["ports", "read", "run"])
    parser.add_argument("--input", type=int)
    parser.add_argument("--output", type=int)
    parser.add_argument("--report", type=Path, help="New JSONL report path")
    parser.add_argument("--allow-write", action="store_true", help="Enable the bounded reversible run")
    args = parser.parse_args()
    dll = c.WinDLL("winmm")
    devices = {kind: ports(dll, kind) for kind in ("midiIn", "midiOut", "waveIn")}
    if args.command == "ports":
        print(json.dumps(devices, ensure_ascii=False))
        return 0
    if not args.report or args.report.suffix.lower() != ".jsonl":
        parser.error("--report requires a new .jsonl path")
    if args.command == "run" and not args.allow_write:
        parser.error("run requires --allow-write; use read for Identity/RQ1 only")
    if args.command == "run" and args.report.with_suffix(".wav").exists():
        parser.error("The WAV path already exists")
    midi_ids = tuple(index if index is not None else choose(devices[kind], r"\bTB-3\s*$")
                     for index, kind in ((args.input, "midiIn"), (args.output, "midiOut")))
    audio_id = choose(devices["waveIn"], r"\bTB-3\b")
    audio = Audio(dll, audio_id) if args.command == "run" and audio_id is not None else None
    with Journal(args.report) as journal:
        journal.record("ports", devices=devices, selected_midi=midi_ids, selected_audio=audio_id)
        if any(not re.search(r"\bTB-3\b", devices[kind].get(index, ""), re.I)
               for index, kind in zip(midi_ids, ("midiIn", "midiOut"))):
            journal.record("result", status="no-unambiguous-midi-pair")
            raise ProbeError("No unambiguous TB-3 MIDI input/output pair")
        probe = None
        try:
            with WinMidi(dll, *midi_ids) as io:
                probe = Probe(io, journal, audio)
                result = probe.run(args.command == "run")
        except (ProbeError, OSError, KeyboardInterrupt) as error:
            result = {"status": "stopped", "error": str(error) or type(error).__name__}
        if audio:
            try:
                result["stereo_rms_100ms"] = audio.finish(args.report.with_suffix(".wav"),
                                                          probe.windows if probe else {})
                result["audio_comparison"] = compare_audio(result["stereo_rms_100ms"])
            except (OSError, ProbeError) as error:
                result["audio_error"] = str(error)
        journal.record("result", **result)
        print(json.dumps({key: value for key, value in result.items()
                          if key not in ("snapshots", "stereo_rms_100ms")}))
        return 0 if result["status"] in ("read-only", "measured") else 1


if __name__ == "__main__":
    try:
        sys.exit(main())
    except (OSError, ProbeError) as error:
        print(error, file=sys.stderr)
        sys.exit(1)
