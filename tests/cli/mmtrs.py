"""Generated SF6 family inventory and per-material LOD comparisons."""
import json
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import unittest

from mdf31_reasy import fixture

VERSIONS = (221102761, 250109895)
MEMBERS = (r"Mat\High.MMTR", "Mat/Low.mmtr", r"Mat\High.MMTR")


def family(paths=MEMBERS):
    data = bytearray(struct.pack("<II", len(paths), 0)) + bytearray(8*len(paths))
    offsets = {}
    for i, path in enumerate(paths):
        struct.pack_into("<Q", data, 8 + 8*i, offsets.setdefault(path, len(data)))
        data.extend((path + "\0").encode("utf-16le"))
    return data


class FamilyTest(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        self.mount = self.root / "Game data"
        self.path = self.mount / "Library" / "MAIN.mmtrs.221102761"
        self.path.parent.mkdir(parents=True)
        self.path.write_bytes(family())
        self.material = self.root / "sample.mdf2.31"
        self.material.write_bytes(fixture())
        self.stm = ("--stm", self.mount)
        self.compare = self.stm + ("--material", self.material, "--row")

    def invoke(self, *args, status=0, profile="sf6-reasy", path=None):
        def contents():
            return {p.relative_to(self.root): p.read_bytes() for p in self.root.rglob("*") if p.is_file()}
        before = contents()
        proc = subprocess.run([self.cli, "asset", "mmtrs", path or self.path, "--profile", profile,
                               *map(str, args)], cwd=self.root, capture_output=True, timeout=30)
        self.assertEqual(proc.returncode, status, (args, proc.stderr[:350]))
        self.assertEqual(contents(), before)
        if status:
            self.assertTrue(proc.stderr)
            self.assertFalse(proc.stdout)
            return
        self.assertFalse(proc.stderr)
        return json.loads(proc.stdout)

    def test_external_version_and_pool(self):
        for version in VERSIONS:
            path = self.path.with_suffix("." + str(version))
            data = family((*MEMBERS, "mat/high.mmtr"))
            path.write_bytes(data)
            doc = self.invoke(path=path)
            self.assertEqual((doc["profile"], doc["suffix"], doc["size"], doc["count"]),
                             ("sf6-reasy", version, len(data), 4))
            rows = doc["members"]
            self.assertEqual([x["level"] for x in rows], [0, 1, 2, 3])
            self.assertEqual([x["path"] for x in rows], [*MEMBERS, "mat/high.mmtr"])
            self.assertEqual([x["path_offset"] for x in rows], [40, 68, 40, 122])
            self.assertEqual([x["copy_offset"] for x in rows], [40, 68, 94, 122])
            self.assertEqual([x["pointer_offset"] for x in rows], [8, 16, 24, 32])
            self.assertEqual(rows[0]["key"], rows[3]["key"])
            self.assertNotIn("available", rows[0])
            self.assertNotIn("family_key", doc)
            if doc["listed"] is not None:
                self.assertEqual(set(doc["listed"]), {k for x in rows for k in x["candidates"]})

    def test_inventory_and_material_order(self):
        first = self.invoke(*self.compare, 0)
        self.assertEqual(first["missing_levels"], [0, 1, 2])
        self.assertEqual(first["family_key"], "natives/stm/library/main.mmtrs.221102761")
        self.assertEqual(first["material"], dict(mdf_index=0, name="A", master="natives/stm/library/main.mmtrs"))
        self.assertEqual([r["texture_indices"] for r in first["members"]], [[1, 0], [], [0]])
        self.assertEqual([r["gpbf_indices"] for r in first["members"]], [[0, 1], [1], []])
        folder = self.mount / "Mat"
        folder.mkdir()
        (folder / "High.mmtr.250109895").write_bytes(b"presence only")
        (folder / "Low.mmtr.123").write_bytes(b"wrong version")
        (self.mount / "Low.mmtr.221102761").write_bytes(b"wrong folder")
        second = self.invoke(*self.stm)
        self.assertEqual(second["missing_levels"], [1])
        self.assertEqual(second["members"][2]["available"], ["natives/stm/mat/high.mmtr.250109895"])
        self.assertNotIn("material", second)
        self.assertEqual(second["listed"], first["listed"])
        (folder / "high.mmtr.221102761").touch()
        (folder / "low.mmtr.221102761").touch()
        third = self.invoke(*self.compare, 0)
        self.assertEqual(third["ambiguous_levels"], [0, 2])
        self.assertEqual(third["missing_levels"], [])
        self.assertEqual(third["members"][0]["available"], third["members"][0]["candidates"])

    def test_case_collisions(self):
        # Two versions are reportable. Two physical files for one key are not.
        duplicate = self.path.with_name(self.path.name.lower())
        if duplicate.exists():
            self.skipTest("Case-insensitive filesystem")
        duplicate.write_bytes(self.path.read_bytes())
        self.invoke(*self.stm, status=1)
        duplicate.unlink()
        folder = self.mount / "Mat"
        folder.mkdir()
        for name in ("High.mmtr.221102761", "high.mmtr.221102761"):
            (folder / name).touch()
        self.invoke(*self.compare, 0, status=1)

    def test_links(self):
        link = self.root / self.path.name
        try:
            link.symlink_to(self.path)
        except (OSError, NotImplementedError):
            self.skipTest("File symlinks unavailable")
        self.invoke(path=link, status=1)
        (self.mount / "Mat").mkdir()
        (self.mount / "Mat/High.mmtr.221102761").symlink_to(self.material)
        self.invoke(*self.stm, status=1)

    def test_exact_master_and_lod_count(self):
        self.material.write_bytes(fixture(master="NATIVES/STM/Library/MAIN.MMTRS"))
        for version in VERSIONS:
            path = self.path.with_suffix("." + str(version))
            path.write_bytes(family())
            doc = self.invoke(*self.compare, 0, path=path)
            self.assertEqual(doc["family_key"], f"natives/stm/library/main.mmtrs.{version}")
        for data in (fixture(master="Main.mmtrs"), fixture(master="Library/Main.mmtr"), fixture(levels=())):
            self.material.write_bytes(data)
            self.invoke(*self.compare, 0, status=1)

    def test_row_identity(self):
        # Direct .mmtr, same family with the wrong level count, past the end.
        for index in (1, 2, 3, "-1"):
            self.invoke(*self.compare, index, status=1)
        self.path.write_bytes(family(MEMBERS[:1]))
        self.assertEqual(self.invoke(*self.compare, 2)["material"]["name"], "C")
        self.invoke(*self.compare, 0, status=1)
        other = self.mount / "elsewhere" / self.path.name
        other.parent.mkdir()
        other.write_bytes(self.path.read_bytes())
        self.invoke(*self.compare, 2, path=other, status=1)
        self.invoke("--stm", other.parent, status=1)
        self.material.write_bytes(fixture()[:-1])
        self.invoke(*self.compare, 2, status=1)

    def test_closed_routes(self):
        for profile in ("sf6-viewer", "re3-rt", "sf6"):
            self.invoke(profile=profile, status=2)
        self.invoke("--material", self.material, "--row", 0, status=2)
        self.invoke(*self.compare[:-1], status=2)
        for name in ("family.mmtrs.220720447", "a.mmtr.221102761", "a.mmtrs.0221102761",
                     "a.MMTRS.250109895", "a.mmtrs.221102761.stm", ".mmtrs.221102761"):
            path = self.mount / name
            path.write_bytes(family())
            self.invoke(path=path, status=1)
        other = self.root / "other.MDF2.31"
        other.write_bytes(fixture())
        self.invoke(*self.stm, "--material", other, "--row", 0, status=1)
        for data in (family()[:-1], family()+b"\0", family(["../a.mmtr"])):
            self.path.write_bytes(data)
            self.invoke(status=1)


if __name__ == "__main__":
    FamilyTest.cli = Path(sys.argv.pop(1)).resolve()
    unittest.main()
