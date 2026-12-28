"""Generated, read-only SF6 master declarations and per-level comparisons."""
import json
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import unittest

from mdf31_reasy import fixture
from mmtrs import family, VERSIONS


# ASCII Murmur3 x86_32 test vectors with seed 0xffffffff.
HASH = {"UserMaterial": 0xcc71ed34, "usermaterial": 0x25d0e8ce, "Other": 0x8a509791,
        "X": 0x82e06e10, "Y": 0x804ac47a, "y": 0x26dc17ff, "Z": 0xe982c04d,
        "albedo": 0xb1c1198f, "ALBEDO": 0xb34457c4, "Albedo": 0xb1e87ff5,
        "Mask": 0xb1ce8851, "V": 0x335d344e, "W": 0x024b888a,
        "BindlessBuffer": 0xea588b27, "UserMaterialInstances": 0x33173334,
        "CAPCOM_MATERIAL_RESERVE0": 0x0e5ed29d, "VAR_CAPCOM_MATERIAL_RESERVE1": 0x470f8bb8}


def member(fields=(("X", 0, 4), ("y", 8, 4), ("Z", 12, 4)), size=16, buffer="UserMaterial",
           resources=(("Mask", 2), ("albedo", 1), ("V", 128)), opaque=True):
    # Three targets share whole tables. PS activates each declaration.
    data = bytearray(16 + 264 * 3)

    def put(blob, align=8):
        data.extend(bytes(-len(data) % align))
        start = len(data)
        data.extend(blob)
        return start

    binding = put(bytes([0, 0, 0, 0, 7, 0, 16, 255]))
    metadata = put(bytes(32))
    variables = put(bytes(16 * len(fields))) if fields else 0
    slots = put(b"".join(bytes([0, 0, 0, 0, i, 0, 16, t])
                         for i, (_, t) in enumerate(resources))) if resources else 0
    names = put(bytes(16 * len(resources))) if resources else 0
    state = put(struct.pack("<II8sQ", 1, 0, bytes(8), 0x1234)) if opaque else 0
    compact = put(struct.pack("<I", 7), 4) if opaque else 0
    program = put(b"Main\0", 1)

    def label(offset, name):
        at = put(name.encode("ascii") + b"\0", 1)
        struct.pack_into("<QI", data, offset, at, HASH[name])

    label(metadata, buffer)
    struct.pack_into("<IIQ", data, metadata + 16, size, len(fields), variables)
    for i, (name, offset, width) in enumerate(fields):
        label(variables + i*16, name)
        struct.pack_into("<HH", data, variables + i*16 + 12, offset, width)
    for i, (name, _) in enumerate(resources):
        label(names + i*16, name)

    boundary = len(data)
    if opaque:
        put(struct.pack("<3sQ", b"xyz", 0x123456789abcdef0), 1)
    struct.pack_into("<4sHHQ", data, 0, b"SDF\0", 3, 1, boundary)
    for i in range(3):
        at = 16 + 264*i
        struct.pack_into("<Q", data, at, program)
        struct.pack_into("<Q", data, at + 64, state)
        struct.pack_into("<3Q", data, at + 96, compact, binding, metadata)
        struct.pack_into("<QQ", data, at + 136, slots, names)
        if opaque:
            struct.pack_into("<Q", data, at + 48, boundary)
            struct.pack_into("<I", data, at + 204, 3)
            struct.pack_into("<I", data, at + 248, 1)
        struct.pack_into("<I", data, at + 212, 1 + len(resources))
        data[at + 220] = data[at + 246] = 1
        data[at + 232] = data[at + 252] = len(resources)
    return data


class MasterTest(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        self.mount = self.root / "Game data"
        self.path = self.mount / "Library" / "Main.mmtrs.221102761"
        self.high = self.mount / "Mat" / "HIGH.mmtr.250109895"
        self.low = self.high.with_name("Low.mmtr.221102761")
        self.material = self.root / "example.mdf2.31"
        self.path.parent.mkdir(parents=True)
        self.high.parent.mkdir()
        self.path.write_bytes(family())
        self.material.write_bytes(fixture())
        self.high.write_bytes(member())

    def invoke(self, cmd, path, *args, status=0, profile="sf6-reasy"):
        def contents():
            return {p.relative_to(self.root): p.read_bytes() for p in self.root.rglob("*") if p.is_file()}
        before = contents()
        proc = subprocess.run([self.cli, "asset", cmd, path, "--profile", profile, *map(str, args)],
                              cwd=self.root, capture_output=True, timeout=30)
        self.assertEqual(proc.returncode, status, (args, proc.stderr[:350]))
        self.assertEqual(contents(), before)
        if status:
            self.assertTrue(proc.stderr)
            self.assertFalse(proc.stdout)
            return
        self.assertFalse(proc.stderr)
        return json.loads(proc.stdout)

    def compare(self, *args, row=0, status=0):
        report = self.invoke("mmtrs", self.path, "--stm", self.mount, "--material",
                             self.material, "--row", row, *args, status=status)
        if report:
            return report["members"]

    def test_program_tables(self):
        data = member()
        for version in VERSIONS:
            path = self.high.with_suffix("." + str(version))
            path.write_bytes(data)
            doc = self.invoke("mmtr", path)
            self.assertEqual((doc["profile"], doc["suffix"], doc["size"], doc["shader_offset"]),
                             ("sf6-reasy", version, len(data), len(data) - 11))
            self.assertEqual([len(t) for t in doc["targets"]], [1]*3)
            for i, (p,) in enumerate(doc["targets"]):
                self.assertEqual((p["name"], p["offset"], p["stage_bindings"]), ("Main", 16 + 264*i, 4))
                self.assertEqual(p["states"], [dict(offset=p["compact_offset"]-24, size=16,
                                                   cache_key=0x1234), None, None, None])
                self.assertEqual(p["compact"], [7])
                self.assertEqual(p["payloads"], [None]*5 + [
                    dict(offset=len(data)-11, size=3, cache_key=0x123456789abcdef0), None])
                cb, mask, tex, buf = p["declarations"]
                self.assertEqual([d["kind"] for d in (cb, mask, tex, buf)],
                                 ["constant_buffer"] + ["shader_resource"]*3)
                self.assertEqual((cb["byte_size"], cb["name"], cb["stage_mask"]), (16, "UserMaterial", 16))
                self.assertEqual([v["byte_offset"] for v in cb["variables"]], [0, 8, 12])
                self.assertEqual((tex["name"], buf["type"], buf["slots"][4]), ("albedo", 128, 2))

    def test_old_presence_mode_and_strict_inputs(self):
        for suffix in (".mmtr.0221102761", ".mmtr.22110276", ".mmtrs.221102761", ".mmtr.4294967296"):
            path = self.root / ("bad" + suffix)
            path.write_bytes(member())
            self.invoke("mmtr", path, status=1)
        self.invoke("mmtr", self.high, profile="sf6", status=2)
        self.invoke("mmtr", self.high, "--layout", status=2)
        self.invoke("mmtrs", self.path, "--stm", self.mount, "--inspect-members", status=2)
        self.high.write_bytes(member()[:-1])
        self.invoke("mmtr", self.high, status=1)
        self.assertNotIn("comparison", self.compare()[0])
        self.compare("--inspect-members", status=1)
        self.compare("--level", 0, "--member", self.high, status=1)

    def test_report_write_failure(self):
        destination = self.root / "read-only-output"
        destination.write_bytes(b"untouched")
        for cmd, path in (("mmtr", self.high), ("mmtrs", self.path)):
            with destination.open("rb") as stream:
                proc = subprocess.run([self.cli, "asset", cmd, path, "--profile", "sf6-reasy"],
                                      stdout=stream, stderr=subprocess.PIPE, cwd=self.root, timeout=30)
            self.assertEqual(proc.returncode, 1)
            self.assertIn(b"report", proc.stderr)
            self.assertEqual(destination.read_bytes(), b"untouched")

    def test_redirected_slots_and_extra_parameters(self):
        first, mid, last = self.compare("--inspect-members")
        self.assertEqual(mid["inspection"], "missing")
        self.assertNotIn("comparison", mid)
        self.assertEqual(first["selected"], "natives/stm/mat/high.mmtr.250109895")
        self.assertEqual(first["selected"], last["selected"])
        report = first["comparison"]
        self.assertTrue(report["user_material"])
        self.assertTrue(report["parameter_size_checked"])
        self.assertEqual(report["texture_name_srv_types"], {"mask": 2, "albedo": 1})
        self.assertEqual((report["baked_offset"], report["allocation_size"]), (32, 48))
        slots = report["descriptors"]
        self.assertEqual([(s["name"], s["kind"], s["index"], s["byte_offset"], s["match"], s.get("type"))
                          for s in slots], [
            ("Mask", "texture", 1, 16, "exact", 2), ("Albedo", "texture", 0, 20, "case_folded", 1),
            ("V", "gpu_buffer", 0, 24, "exact", 128), ("W", "gpu_buffer", 1, 28, "unobserved", None)])
        self.assertEqual([p["declared_name"] for p in report["parameters"]], ["X", "y"])
        self.assertEqual(report["extra_parameters"], [dict(name="Z", byte_offset=12, byte_size=4)])
        self.assertEqual([d["name"] for d in last["comparison"]["descriptors"]], ["Albedo"])
        self.assertEqual(last["comparison"]["allocation_size"], 32)
        self.low.write_bytes(member(resources=(("W", 128),), buffer="Other", opaque=False))
        mid = self.compare("--inspect-members")[1]["comparison"]
        self.assertFalse(mid["user_material"])
        self.assertEqual([p["match"] for p in mid["parameters"]], ["unobserved"]*2)
        self.assertEqual((mid["baked_offset"], mid["descriptors"][0]["name"]), (20, "W"))

    def test_version_selection_and_identity(self):
        earlier = self.high.with_suffix(".221102761")
        earlier.write_bytes(b"presence only")
        self.low.write_bytes(member())
        rows = self.compare("--inspect-members")
        self.assertEqual([r["inspection"] for r in rows], ["ambiguous", "compared", "ambiguous"])
        self.assertNotIn("selected", rows[0])
        selected = self.compare("--level", 2, "--member", self.high)
        self.assertEqual(selected[2]["inspection"], "compared")
        self.assertNotIn("comparison", selected[0])
        other = self.mount / self.high.name
        other.write_bytes(member())
        for level, path in ((2, earlier), (2, other), (1, self.high), (3, self.high), (-1, self.low)):
            self.compare("--level", level, "--member", path, status=1)
        self.compare("--inspect-members", row=1, status=1)

    def test_padded_descriptor_offset_and_bake_count(self):
        self.path.write_bytes(family(("Mat/High.mmtr",)))
        self.high.write_bytes(member((("X", 0, 4), ("Y", 4, 16)), 20))
        report = self.compare("--inspect-members", row=2)[0]["comparison"]
        self.assertEqual([d["byte_offset"] for d in report["descriptors"]], [32, 36])
        self.assertEqual((report["baked_offset"], report["allocation_size"]), (40, 48))
        data = fixture()
        struct.pack_into("<I", data, 216 + 32, 0)
        self.material.write_bytes(data)
        self.assertNotIn("baked_offset", self.compare("--inspect-members", row=2)[0]["comparison"])

    def test_parameter_conflicts_and_reserved_words(self):
        for data in (member(size=32), member((("X", 4, 4),)), member((("Y", 8, 8),)),
                     member((("Z", 0, 4),)), member((("Z", 4, 4), ("Z", 12, 4))),
                     member((("Y", 8, 4), ("y", 12, 4)))):
            self.high.write_bytes(data)
            self.invoke("mmtr", self.high)
            self.compare("--inspect-members", status=1)
        self.high.write_bytes(member((("Y", 8, 4), ("y", 8, 4), ("CAPCOM_MATERIAL_RESERVE0", 0, 4),
                                      ("VAR_CAPCOM_MATERIAL_RESERVE1", 8, 4))))
        report = self.compare("--inspect-members")[0]["comparison"]
        self.assertEqual([p["match"] for p in report["parameters"]], ["unobserved", "exact"])
        self.assertEqual(report["extra_parameters"], [])
        self.high.write_bytes(member(fields=(), size=32, buffer="usermaterial"))
        report = self.compare("--inspect-members")[0]["comparison"]
        self.assertTrue(report["user_material"])
        self.assertFalse(report["parameter_size_checked"])

    def test_texture_classes_and_folded_names(self):
        self.high.write_bytes(member(resources=(("albedo", 1), ("ALBEDO", 1), ("V", 2), ("Mask", 0))))
        slots = self.compare("--inspect-members")[0]["comparison"]["descriptors"]
        self.assertEqual([s["match"] for s in slots], ["unobserved", "ambiguous", "unobserved", "unobserved"])
        for resources in ((("Albedo", 1), ("Albedo", 2)), (("Albedo", 1), ("ALBEDO", 2))):
            self.high.write_bytes(member(resources=resources))
            self.compare("--inspect-members", status=1)
        # The middle level redirects only a GPU buffer. Its texture declarations
        # can still contradict declarations in another member.
        self.high.write_bytes(member())
        self.low.write_bytes(member(resources=(("Albedo", 4),)))
        self.compare("--inspect-members", status=1)


if __name__ == "__main__":
    MasterTest.cli = Path(sys.argv.pop(1)).resolve()
    unittest.main()
