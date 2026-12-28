"""Generated packed SF6 rows pointing directly to a master material."""
import json
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import unittest

from mdf31_reasy import fixture
from mmtr import member, VERSIONS


MASTER = "Mat/High.mmtr"
KEY = "natives/stm/mat/high.mmtr"
CANDIDATES = [f"{KEY}.{version}" for version in VERSIONS]


def direct(bake=0):
    data = fixture(MASTER, levels=(), last_levels=())
    struct.pack_into("<I", data, 216 + 32, bake)
    return data


def high():
    return member((("X", 0, 4), ("Y", 4, 16)), 20, resources=(("V", 128), ("Mask", 2)))


class DirectMaster(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        self.stm = self.root / "Game data"
        self.mdf = self.root / "test.mdf2.31"
        self.mdf.write_bytes(direct())
        self.older, self.newer = (self.stm / "Mat" / f"HIGH.mmtr.{v}" for v in VERSIONS)
        self.older.parent.mkdir(parents=True)

    def invoke(self, file=None, row=2, *, status=0, extra=(), profile="sf6-reasy"):
        def snapshot():
            return {p: p.read_bytes() for p in self.root.rglob("*") if p.is_file()}
        before = snapshot()
        args = [self.cli, "asset", "mmtr"]
        if file is not None:
            args.append(file)
        args.extend(["--profile", profile, "--stm", self.stm, "--material", self.mdf, "--row", str(row)])
        result = subprocess.run([*args, *extra], cwd=self.root, capture_output=True, timeout=30)
        self.assertEqual(snapshot(), before)
        self.assertEqual(result.returncode, status, result.stderr[:400])
        if status:
            self.assertTrue(result.stderr)
            self.assertFalse(result.stdout)
            return
        self.assertFalse(result.stderr)
        return json.loads(result.stdout)

    def test_unrounded_parameter_end_and_bake(self):
        for i, file in enumerate((self.older, self.newer)):
            file.write_bytes(high())
            for count in (0, 1, 7):
                self.mdf.write_bytes(direct(count))
                report = self.invoke(file)
                self.assertEqual(self.invoke(), report)
                self.assertEqual(report["inspection"], "compared")
                self.assertEqual(report["material"], dict(mdf_index=2, name="C", master=KEY,
                                                          value_size=20, bake_count=count))
                self.assertEqual(report["selected"], CANDIDATES[i])
                self.assertEqual(report["suffix"], VERSIONS[i])
                self.assertEqual(report["available"], [CANDIDATES[i]])
                data = report["comparison"]
                self.assertTrue(data["parameter_size_checked"])
                self.assertEqual([(p["name"], p["byte_offset"], p["byte_size"]) for p in data["parameters"]],
                                 [("X", 0, 4), ("Y", 4, 16)])
                self.assertEqual([(d["kind"], d["name"], d["type"], d["byte_offset"])
                                  for d in data["descriptors"]],
                                 [("texture", "Mask", 2, 20), ("gpu_buffer", "V", 128, 24)])
                if count:
                    self.assertEqual(data["baked_offset"], 28)
                else:
                    self.assertNotIn("baked_offset", data)
                self.assertEqual(data["allocation_size"], 32)
                # The declaration offsets still address the MMTR file.
                for target in report["targets"]:
                    variable = target[0]["declarations"][0]["variables"][1]
                    self.assertGreater(variable["offset"], 16 + 264 * 3)
                    self.assertEqual(variable["byte_offset"], 4)
            file.unlink()

    def test_exact_candidates_before_opening(self):
        other = self.stm / self.newer.name
        other.write_bytes(high())
        missing = self.invoke()
        self.assertEqual(missing["inspection"], "missing")
        self.assertEqual(missing["candidates"], CANDIDATES)
        self.assertEqual(missing["available"], [])
        self.assertNotIn("comparison", missing)
        self.invoke(other, status=1)
        self.invoke(self.newer, status=1)
        self.older.write_bytes(b"not a valid member")
        self.newer.write_bytes(high())
        ambiguous = self.invoke()
        self.assertEqual(ambiguous["inspection"], "ambiguous")
        self.assertEqual(ambiguous["available"], CANDIDATES)
        self.assertTrue({"targets", "comparison", "selected"}.isdisjoint(ambiguous))
        self.invoke(self.older, status=1)
        self.assertEqual(self.invoke(self.newer)["selected"], CANDIDATES[1])
        self.newer.unlink()
        self.invoke(status=1)  # A single malformed member must fail.

    def test_directory_order_and_empty_slots(self):
        self.older.write_bytes(member(resources=(("V", 128), ("Mask", 2), ("Albedo", 1))))
        report = self.invoke(row=0)["comparison"]
        self.assertEqual([(d["name"], d["index"], d["byte_offset"], d["match"])
                          for d in report["descriptors"]],
                         [("Albedo", 0, 16, "exact"), ("Mask", 1, 20, "exact"),
                          ("V", 0, 24, "exact"), ("W", 1, 28, "unobserved")])
        self.assertEqual((report["baked_offset"], report["allocation_size"]), (32, 48))
        self.invoke(self.older, row=1, status=1)
        (self.stm / f"B.mmtr.{VERSIONS[0]}").write_bytes(member((("X", 0, 4),), 4, resources=()))
        empty = self.invoke(row=1)["comparison"]
        self.assertEqual(empty["descriptors"], [])
        self.assertEqual((empty["baked_offset"], empty["allocation_size"]), (4, 16))

    def test_selected_row_is_independent_of_other_families(self):
        # Rows 0 and 2 have nonempty LOD directories. Row 1 is direct.
        self.mdf.write_bytes(fixture())
        chosen = self.stm / f"B.mmtr.{VERSIONS[1]}"
        chosen.write_bytes(member((("X", 0, 4),), 4, resources=()))
        report = self.invoke(row=1)
        self.assertEqual(self.invoke(chosen, row=1), report)
        self.assertEqual(report["material"]["master"], "natives/stm/b.mmtr")
        self.assertEqual(report["comparison"]["descriptors"], [])
        self.invoke(chosen, row=0, status=1)
        self.invoke(row=2, status=1)

    def test_unsupported_rows_and_inconsistent_members(self):
        for data in (fixture(), fixture(MASTER, levels=()), direct()[:-1]):
            self.mdf.write_bytes(data)
            self.invoke(status=1)
        self.mdf.write_bytes(direct())
        for data in (member(), member((("X", 4, 4),), 20), member((("X", 0, 4),), 20,
                                                                  resources=(("Mask", 1), ("Mask", 2)))):
            self.newer.write_bytes(data)
            self.invoke(status=1)
        outside = self.root / self.newer.name
        outside.write_bytes(high())
        self.newer.write_bytes(high())
        self.invoke(outside, status=1)
        self.invoke(row=3, status=1)
        self.invoke(row=-1, status=1)
        self.invoke(profile="sf6-viewer", status=2)
        self.invoke(self.newer, extra=("--level", "0"), status=2)
        self.invoke(extra=("--layout",), status=2)

    def test_key_collision(self):
        self.older.write_bytes(high())
        collision = self.older.with_name(self.older.name.lower())
        if collision.exists():
            self.skipTest("case-insensitive filesystem")
        collision.write_bytes(high())
        self.invoke(status=1)
        self.invoke(self.older, status=1)


if __name__ == "__main__":
    DirectMaster.cli = Path(sys.argv.pop(1)).resolve()
    unittest.main()
