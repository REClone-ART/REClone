"""Generated Wwise v132 envelope and reference tests. No encoded audio."""
from pathlib import Path
import struct
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools"))
from check_sound_bank import inspect


def chunk(tag, data):
    return struct.pack("<4sI", tag, len(data)) + data


def obj(kind, ident, data):
    return struct.pack("<BII", kind, len(data) + 4, ident) + data


def bank(version=132, offset=16, size=12, opcode=0x0403, source=8, storage=0, extra=b"",
         target=3, actions=1, sound_size=12):
    envelope = chunk(b"RIFF", b"WAVE")
    data = envelope + bytes(4) + envelope
    index = struct.pack("<6I", 7, 0, 12, 8, offset, size)
    # Forward references and an unrelated object.
    event = obj(4, 1, struct.pack("<BI", actions, 2))
    action = obj(3, 2, struct.pack("<HI", opcode, target))
    sound = obj(2, 3, struct.pack("<IBIIB", 1, storage, source, sound_size, 0))
    hirc = struct.pack("<I", 4) + event + action + sound + obj(9, 4, b"") + extra
    return (chunk(b"BKHD", struct.pack("<I28x", version)) + chunk(b"DIDX", index)
            + chunk(b"DATA", data) + chunk(b"HIRC", hirc))


class SoundBank(unittest.TestCase):
    def test_direct_events(self):
        self.assertEqual(inspect(bank()), {
            "version": 132, "media": 2, "media_bytes": 24, "objects": 4,
            "direct_events": [{"event": 1, "action": 2, "sound": 3, "source": 8}]})

    def test_ranges(self):
        data = bank()
        for end in range(len(data)):
            with self.assertRaises(ValueError):
                inspect(data[:end])
        for bad in (bank(version=135), bank(offset=0), bank(offset=17), bank(size=11),
                    data + b"x", bank(extra=b"x"), data.replace(b"WAVE", b"xxxx"),
                    data.replace(b"DATA", b"DIDX")):
            with self.assertRaises(ValueError):
                inspect(bad)

    def test_references(self):
        for bad in (bank(source=9), bank(storage=1), bank(opcode=0), bank(actions=2),
                    bank(target=4), bank(sound_size=14)):
            with self.assertRaises(ValueError):
                inspect(bad)
