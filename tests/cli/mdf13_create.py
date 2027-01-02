"""RE3 legacy MDF2.13 creation, independent bytes and CLI rejection cases."""
import json
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import unittest

CLI = Path(sys.argv.pop(1)).resolve()
PROFILE = "re3-legacy"
BITS = [0x80000000, 1, 0x7f7fffff, 0x80000001]


def specification():
    return {"materials": [
        dict(name="B", master_path="M.mmtr", shader_type=7, flags=0xffffffff,
             textures=[dict(name="Tint", path=r"Env\Sky.rtex"), dict(name="Color", path="Map.tex")],
             properties=[dict(name="Tint", component_bits=BITS), dict(name="Gain", values=[2.5, -1, 0.5])]),
        dict(name="A", master_path="M.mmtr", shader_type=0x80000000, flags=0, textures=[],
             properties=[dict(name="Gain", values=[-0.0])])]}


def expected():
    # The second row has no textures. Its texture cursor is the start of
    # the property directory. Each property stores offset, count, zero.
    data = bytearray(458)
    struct.pack_into("<4sHHQ", data, 0, b"MDF\0", 1, 2, 0)
    struct.pack_into("<Q6I4Q", data, 16, 280, 0x7d679265, 32, 2, 2, 7, 0xffffffff, 208, 144, 410, 284)
    struct.pack_into("<Q6I4Q", data, 80, 298, 0x7cce0caa, 16, 1, 0, 0x80000000, 0, 256, 208, 442, 284)
    struct.pack_into("<QIIQQ", data, 144, 316, 0x0097ed3d, 0xe35adaa2, 326, 0)
    struct.pack_into("<QIIQQ", data, 176, 352, 0x9774a64a, 0x430bc704, 364, 0)
    struct.pack_into("<QIIIHH", data, 208, 316, 0x0097ed3d, 0xe35adaa2, 0, 4, 0)
    struct.pack_into("<QIIIHH", data, 232, 390, 0x28e5f232, 0x479aecdf, 16, 3, 0)
    struct.pack_into("<QIIIHH", data, 256, 390, 0x28e5f232, 0x479aecdf, 0, 1, 0)
    # Duplicate strings occupy space, but even the property named after a
    # texture slot points to the first occurrence. Pad each value block.
    data[280:410] = ("B\0M.mmtr\0A\0M.mmtr\0Tint\0Env\\Sky.rtex\0Color\0Map.tex\0"
                     "Tint\0Gain\0Gain\0").encode("utf-16le")
    struct.pack_into("<4I3f", data, 410, *BITS, 2.5, -1, 0.5)
    struct.pack_into("<I", data, 442, 0x80000000)
    return data


class Create(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        self.src = self.root / "fields.json"
        self.dst = self.root / "new material.mdf2.13"

    def invoke(self, *args, status=0):
        def contents():
            return {p.name: p.read_bytes() for p in self.root.iterdir()}

        before = contents()
        result = subprocess.run([CLI, "asset", *args], cwd=self.root, capture_output=True, timeout=20)
        self.assertEqual(result.returncode, status, (args, result.stderr[:300]))
        if status:
            self.assertTrue(result.stderr)
            self.assertFalse(result.stdout)
            self.assertEqual(contents(), before)
            return
        self.assertFalse(result.stderr)
        if "--output" in args:
            output = args[-1]
            self.assertNotIn(output.name, before)
            before[output.name] = output.read_bytes()
        self.assertEqual(contents(), before)
        return json.loads(result.stdout)

    def create(self, spec, profile=PROFILE, status=0):
        self.src.write_bytes(spec if isinstance(spec, bytes) else json.dumps(spec).encode())
        return self.invoke("create-materials", self.src, "--profile", profile, "--output", self.dst, status=status)

    def test_exact_bytes_reopen_and_edit(self):
        self.assertEqual(self.create(specification()), dict(profile=PROFILE, materials=2, bytes=458, reopened=True))
        data = expected()
        self.assertEqual(self.dst.read_bytes(), data)
        args = ("materials", self.dst, "--profile", PROFILE)
        first, second = self.invoke(*args)["materials"]
        self.assertEqual([first["name"], second["name"]], ["B", "A"])
        self.assertEqual(first["master"], "natives/stm/m.mmtr.1905100741")
        self.assertEqual(first["textures"], {"Tint": "natives/stm/env/sky.rtex.4",
                                             "Color": "natives/stm/map.tex.190820018"})
        self.assertEqual(second["textures"], {})
        layout = self.invoke(*args, "--layout")["layout"]
        self.assertEqual(layout["suffix"], 13)
        self.assertEqual(layout["rows"][0]["properties"][0]["component_bits"], BITS)
        self.assertEqual(layout["rows"][1]["properties"][0]["component_bits"], [0x80000000])
        edited = self.root / "edit.mdf2.13"
        self.invoke("set-parameter", self.dst, "--profile", PROFILE, "--material", "B",
                    "--property", "Gain", "--component", "1", "--value", "0.375", "--output", edited)
        struct.pack_into("<f", data, 430, 0.375)
        self.assertEqual(edited.read_bytes(), data)

    def test_textureless_with_values(self):
        row = specification()["materials"][1]
        row["properties"][0]["values"] = [0.25, -2]
        self.create({"materials": [row]})
        data = self.dst.read_bytes()
        self.assertEqual(struct.unpack_from("<4Q", data, 48), (80, 80, 132, 108))
        self.assertEqual(struct.unpack_from("<IHH", data, 96), (0, 2, 0))
        self.assertEqual(data[132:], struct.pack("<2f8x", 0.25, -2))

    def test_propertyless_exact_eof(self):
        for name, name_hash, end in (("A", 0x7cce0caa, 98), ("Tint", 0x0097ed3d, 104)):
            with self.subTest(name=name):
                row = dict(name=name, master_path="M.mmtr", shader_type=7, flags=9, textures=[], properties=[])
                self.assertEqual(self.create({"materials": [row]}),
                                 dict(profile=PROFILE, materials=1, bytes=end, reopened=True))
                header = struct.pack("<4sHHQQ6I4Q", b"MDF\0", 1, 1, 0, 80, name_hash, 0, 0, 0,
                                     7, 9, 80, 80, end, end - 14)
                self.assertEqual(self.dst.read_bytes(), header + (name + "\0M.mmtr\0").encode("utf-16le"))
                self.invoke("set-parameter", self.dst, "--profile", PROFILE, "--material", name,
                            "--property", "Gain", "--component", "0", "--value", "1",
                            "--output", self.root / "edit.mdf2.13", status=1)
                self.dst.unlink()

    def test_reject_invalid_empty_tables(self):
        full, bare = specification()["materials"]
        bare["properties"] = []
        for rows in ([bare, full], [full, bare], [dict(full, properties=[])], [dict(bare, name="")],
                     [dict(bare, master_path="M.tex")], [dict(bare, properties=None)]):
            with self.subTest(rows=rows):
                self.create({"materials": rows}, status=1)

    def test_strict_schema(self):
        spec = specification()
        raw = json.dumps(spec).encode()
        for bad in (raw[:-1], raw + b"\0", raw.replace(b'"flags": 0', b'"flags": 1, "flags": 0'),
                    b'{"materials":[]}', b'{"materials":null}'):
            self.create(bad, status=1)
        row = spec["materials"][0]
        slot = row["textures"][0]
        prop = row["properties"][0]
        for key, value in (("name", "A"), ("name", ""), ("flags", -1), ("shader_type", 2**32),
                           ("name_hash", 0), ("master_path", "../M.mmtr"), ("textures", [slot, slot]),
                           ("textures", [dict(slot, locked=0)]), ("textures", [dict(slot, path="a.tex.190820018")]),
                           ("properties", [dict(prop, component_locked=0)]), ("properties", [dict(prop, values=[1])]),
                           ("properties", [dict(prop, relative_offset=0)]), ("properties", [prop, prop]),
                           ("properties", [dict(prop, component_bits=[0x7f800000])]),
                           ("properties", [dict(name="Gain", values=[1e50])])):
            with self.subTest(key=key, value=value):
                self.create({"materials": [dict(row, **{key: value}), spec["materials"][1]]}, status=1)

    def test_dispatch_and_no_clobber(self):
        for profile in ("resistance", "re3-rt", "re2-legacy", "dmc5", "unknown"):
            with self.subTest(profile=profile):
                self.create(specification(), profile, status=1)
        args = ("create-materials", self.src, "--profile", PROFILE, "--output")
        for suffix in (".10", ".013", ".21", ".13.tmp"):
            self.invoke(*args, self.dst.with_suffix(suffix), status=1)
        wrong_input = self.src.with_suffix(".txt")
        wrong_input.write_bytes(self.src.read_bytes())
        self.invoke("create-materials", wrong_input, "--profile", PROFILE, "--output", self.dst, status=1)
        self.invoke("create-materials", self.src, "--output", self.dst, status=2)
        self.invoke(*args, self.dst, "--layout", status=2)
        self.dst.write_bytes(b"untouched")
        self.create(specification(), status=1)


if __name__ == "__main__":
    unittest.main()
