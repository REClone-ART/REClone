"""Independent, synthetic RE3 rank trace. No input fields come from a dump."""

import argparse
import hashlib
import json
from pathlib import Path
import struct
import subprocess
import tempfile
import unittest


def control():
    # The unaligned base plus the relative data offset gives an aligned
    # absolute payload. All other offsets below are payload-relative.
    base, data = 58, 86
    instances = [(0, 0), (0x9BDB0389, 0x115937D0), (0xAB850FE3, 0x50CC7ACE),
                 (0xEA1EF438, 0x2E1D92AF)]
    payload = bytearray()
    expected = []

    def emit(instance, ordinal, name, kind, value, element=None, gap=b""):
        payload.extend(gap)
        start = len(payload)
        raw = struct.pack({"count": "<I", "F32": "<f", "S32": "<i",
                           "Bool": "<?", "Object": "<I"}[kind], value)
        payload.extend(raw)
        expected.append(dict(instance=instance, ordinal=ordinal, name=name, kind=kind,
                             element=element, value=value, payload_offset=start,
                             file_offset=base + data + start, rsz_offset=data + start,
                             size=len(raw), alignment=len(raw), gap_before=gap.hex(),
                             bits="0x" + raw[::-1].hex()))

    emit(1, 0, "DefPoint", "F32", 1.25)
    emit(1, 1, "MinPoint", "F32", -0.0)
    emit(1, 2, "MaxPoint", "F32", 19.5)
    emit(2, 0, "Type", "S32", -3)
    emit(2, 1, "Point", "F32", -1.5)
    emit(2, 2, "IsRate", "Bool", True)
    for i, level in enumerate(("Easy", "Normal", "Hard", "SuperHard", "Unlimited")):
        emit(3, i, "DifficultyParam" + level, "Object", 1, gap=b"\xa5\x00\x7f" if i == 0 else b"")
    emit(3, 5, "RankLimit", "S32", 19)

    def array(ordinal, name, token="F32", values=()):
        emit(3, ordinal, name, "count", len(values))
        for index, value in enumerate(values):
            emit(3, ordinal, name, token, value, index)

    array(6, "RankPlayerDamageRate", values=(0.5, 1.0))
    array(7, "RankEnemyDamageRate", values=(2.0, 3.0))
    array(8, "RankEnemyBreakRate")
    array(9, "RankPointData", "Object", (2, 2))
    array(10, "RankPointDifficultyRateData", "Object")
    array(11, "RankPointGetItemData", "Object")
    array(12, "RankPointPlUseWeaponData", "Object")
    emit(3, 13, "RankPointPlUseWeaponData_Handgun2", "F32", 0.125)
    array(14, "RankPointPlUseDefenceItemData", "Object")
    for ordinal, name in enumerate((
        "RankOnButtonAddResistParasiteRate", "RankDelResistParasite",
        "RankLimmitTimeParasite", "RankDamageGachaSpeedUpDampingRate",
        "RankDamageGachaSpeedUpDampingTime", "RankDamageGachaSpeedDownDampingRate",
        "RankDamageGachaSpeedDownDampingTime", "RankPlEmergencyDodgePoint",
        "RankPlJustTacklePoint",
    ), 15):
        array(ordinal, name)
    emit(3, 24, "InfernoCriticalRate", "F32", 0.625)
    outer = struct.pack("<4s3I3Q", b"USR\0", 0, 0, 0, 48, 48, base)
    inner = struct.pack("<4s5I3QI", b"RSZ\0", 16, 1, 4, 0, 0, 52, data, data, 3)
    inner += b"".join(struct.pack("<II", *pair) for pair in instances)
    return outer.ljust(base, b"\0") + inner.ljust(data, b"\0") + payload, expected


class RankFields(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.file = Path(temp.name) / "rank.user.2"
        self.data, self.expected = control()

    def inspect(self, data, schema, success=True):
        self.file.write_bytes(data)
        run = subprocess.run(
            [cli, "user", "inspect", self.file, "--profile", "re3-legacy",
             "--rank-fields", schema, "--json"],
            text=True, capture_output=True, timeout=90,
        )
        self.assertEqual(self.file.read_bytes(), data)
        self.assertEqual(run.returncode, 0 if success else 1, run.stderr)
        if not success:
            self.assertFalse(run.stdout)
            return run.stderr
        return json.loads(run.stdout)

    def test_trace(self):
        report = self.inspect(self.data, pin)
        self.assertEqual(report["sha256"], hashlib.sha256(self.data).hexdigest())
        self.assertEqual(report["scope"], "re3-rank-fields")
        self.assertTrue(report["rsz"]["fields_decoded"])
        trace = report["trace"]
        self.assertEqual(trace["field_count"], 31)
        self.assertEqual(trace["gap_bytes"], 3)
        self.assertEqual(trace["references"], 7)
        self.assertEqual(trace["arrays"], 17)
        self.assertEqual(len(trace["rows"]), len(self.expected))
        for row, expected in zip(trace["rows"], self.expected):
            self.assertEqual({k: row[k] for k in expected}, expected)
            if row["kind"] == "Object":
                self.assertEqual(row["target_type"], "offline.GameRankSystem." +
                                 ("DifficultyParamClass" if row["value"] == 1 else "RankPointDataClass"))

    def test_one_scalar_at_a_time(self):
        for index, pattern, value in ((0, 0x7FC01234, "NaN"),
                                      (1, 0x7F800000, "+Infinity"),
                                      (2, 0xFF800000, "-Infinity"),
                                      (3, 0x80000000, -2147483648),
                                      (5, 0, False)):
            with self.subTest(index=index):
                expected = self.expected[index]
                data = bytearray(self.data)
                size = expected["size"]
                start = expected["file_offset"]
                data[start:start + size] = pattern.to_bytes(size, "little")
                rows = self.inspect(data, pin)["trace"]["rows"]
                self.assertEqual(len(rows), len(self.expected))
                for i, row in enumerate(rows):
                    want = self.expected[i].copy()
                    if i == index:
                        want.update(value=value, bits=f"0x{pattern:0{2 * size}x}")
                    self.assertEqual({k: row[k] for k in want}, want)

    def test_swapped_labels_fail_before_parsing(self):
        # Same class ID, CRC, offsets, total length and shapes. Only a
        # provenance check can distinguish these two interpretations here.
        raw = pin.read_bytes()
        left, right = b"RankPlayerDamageRate", b"RankEnemyDamageRate"
        self.assertEqual(raw.count(left), 1)
        self.assertEqual(raw.count(right), 1)
        wrong = self.file.parent / "swapped.json"
        wrong.write_bytes(raw.replace(left, b"__TEMP_RANK__").replace(right, left)
                          .replace(b"__TEMP_RANK__", right))
        self.assertEqual(wrong.stat().st_size, len(raw))
        self.assertIn("SHA-256", self.inspect(self.data, wrong, False))

    def test_wrong_target_same_width(self):
        wrong = bytearray(self.data)
        struct.pack_into("<I", wrong, 144 + 24, 2)
        self.assertIn("target", self.inspect(wrong, pin, False))


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--cli", type=Path, required=True)
    parser.add_argument("--schema", type=Path, required=True)
    args = parser.parse_args()
    cli, pin = args.cli.resolve(), args.schema
    unittest.main(argv=["rank_field_tests"], verbosity=2)
