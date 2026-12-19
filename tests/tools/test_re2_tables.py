"""Generated legacy headers and records only. No original game samples."""

from collections import Counter
import hashlib
import json
from pathlib import Path
import struct
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools/rsz"))

import check_re2_tables as check


def rsz(child=b"", *, type_id=9, crc=10):
    start = 68 + (24 + len(child) if child else 0)
    header = struct.pack("<4s5I3Q", b"RSZ\0", 8, 1, 2, int(bool(child)), 0, 52, start, 68)
    owner = struct.pack("<4IQ", 1, type_id, 0, len(child), 92) if child else b""
    return header + struct.pack("<5I", 1, 0, 0, type_id, crc) + owner + child + bytes(8)


def uvar(child=b""):
    hashes = 128 + (8 + len(child) if child else 0)
    header = struct.pack("<I4s5QIHH", 2, b"uvar", 112, 64, 128 if child else 0,
                         hashes, 0, 0, 1, int(bool(child)))
    row = struct.pack("<16s3Q2I", b"G" * 16, 112, 120, 0, 0, 42)
    offsets = struct.pack("<4Q", hashes + 32, hashes + 48, hashes + 52, hashes + 56)
    entries = struct.pack("<16s3I", b"G" * 16, 0, 42, 0)
    return (header + bytes(8) + row + bytes(16) +
            (struct.pack("<Q", 136) + child if child else b"") + offsets + entries)


class LegacyTables(unittest.TestCase):
    def test_pins(self):
        folder = check.RESOURCES / "format_profiles"
        pins = json.loads((folder / "re2/manifest.json").read_bytes())
        baseline = json.loads((folder / "manifest.json").read_bytes())
        for key in ("repository", "revision"):
            self.assertEqual(pins[key], baseline[key])
        raw = (folder / "re2/file_extensions.json").read_bytes()
        oid = hashlib.sha1(f"blob {len(raw)}\0".encode() + raw).hexdigest()
        self.assertEqual(pins["files"]["file_extensions.json"]["git_blob_sha1"], oid)
        versions, schema = check.load_profile()
        self.assertEqual(len(versions), 82)
        self.assertEqual([versions[k] for k in ("mesh", "tex", "mdf2")], [1808312334, 10, 10])
        self.assertGreater(len(schema), 1)
        self.assertEqual(check.UVAR.size, 56)
        self.assertEqual(check.RSZ.size, 48)

    def test_manager_variants(self):
        versions, schema, managers = check.load_profile(include_manager_crcs=True)
        self.assertEqual(managers, {
            (0xc83f6649, 0xbb2027aa, 0xfc07363c),
            (0x39bbec11, 0x1259cec7, 0xe4bdf62c),
            (0x98d3e472, 0x9e3e1c74, 0xef1d6667),
        })
        scene = struct.pack("<4s5I5Q", b"SCN\0", 0, 0, 0, 0, 0, 0, 0, 0, 0, 64)
        prefab = struct.pack("<4s3I3Q", b"PFB\0", 0, 0, 0, 0, 0, 40)
        for kind, prefix in (("scn", scene), ("pfb", prefab)):
            for type_id, baseline, alternate in managers:
                self.assertEqual(schema[type_id], baseline)
                for crc in (baseline, alternate):
                    with self.subTest(kind=kind, type_id=type_id, crc=crc):
                        totals = Counter()
                        data = prefix + rsz(type_id=type_id, crc=crc)
                        check.inspect(kind, memoryview(data), schema, totals, versions, set(),
                                      manager_crcs=managers)
                        self.assertEqual(totals["compatible_manager_records"], int(crc == alternate))

    def test_manager_scope(self):
        versions, schema, managers = check.load_profile(include_manager_crcs=True)
        prefix = struct.pack("<4s3I3Q", b"PFB\0", 0, 0, 0, 0, 0, 40)

        def reject(block, kind="pfb"):
            data = prefix + block if kind == "pfb" else block
            with self.assertRaisesRegex(ValueError, "RE2 type or CRC mismatch"):
                check.inspect(kind, memoryview(data), schema, Counter(), versions, set(),
                              manager_crcs=managers)

        for type_id, baseline, alternate in managers:
            variant = rsz(type_id=type_id, crc=alternate)
            reject(variant, "wcc")
            reject(rsz(variant, type_id=type_id, crc=baseline))
            reject(rsz(type_id=type_id, crc=alternate ^ 1))
            reject(rsz(type_id=type_id, crc=next(c for t, _, c in managers if t != type_id)))
            schema[type_id] = baseline ^ 1
            reject(variant)
            schema[type_id] = baseline
        reject(rsz(type_id=0xffd9eaab, crc=0x72a59ec7))  # ContextSteam

    def test_manager_audit(self):
        prefix = struct.pack("<4s3I3Q", b"PFB\0", 0, 0, 0, 0, 0, 40)
        with tempfile.TemporaryDirectory() as work:
            path = Path(work) / "local.pfb.16"
            path.write_bytes(prefix + rsz(type_id=0xc83f6649, crc=0xfc07363c))
            self.assertEqual(check.audit([path])["compatible_manager_records"], 1)

    def test_containers(self):
        block = rsz(rsz())
        scene = struct.pack("<4s5I5Q", b"SCN\0", 0, 0, 0, 0, 0, 0, 0, 0, 0, 64)
        prefab = struct.pack("<4s3I3Q", b"PFB\0", 0, 0, 0, 0, 0, 40)
        for kind, prefix in (("scn", scene), ("pfb", prefab), ("wcc", b"")):
            totals = Counter()
            check.inspect(kind, memoryview(prefix + block), {9: 10}, totals, {}, set())
            self.assertEqual(totals, {"rsz_blocks": 2, "embedded_rsz": 1, "instance_records": 2})
            for bad in (prefix[:-1] + block if prefix else b"X" + block, prefix + block[:67]):
                with self.assertRaises(ValueError):
                    check.inspect(kind, memoryview(bad), {9: 10}, Counter(), {}, set())

    def test_resource_paths(self):
        path = "Things\\File.Mesh\0".encode("utf-16le")
        other = "unknown.tex\0".encode("utf-16le")
        scene = struct.pack("<4s5I6Q", b"SCN\0", 0, 1, 0, 0, 0, 0, 64, 0, 0, 72 + len(path), 72)
        prefab = struct.pack("<4s3I3Q", b"PFB\0", 0, 2, 0, 0, 40, 40 + len(path + other))
        names = {"natives/x64/things/file.mesh.1808312334"}
        versions = {"mesh": 1808312334, "tex": 10}
        totals = Counter()
        for kind, prefix in (("scn", scene + path), ("pfb", prefab + path + other)):
            check.inspect(kind, memoryview(prefix + rsz()), {9: 10}, totals, versions, names)
            with self.assertRaises(ValueError):
                bad = prefix[:-2] + b"ab" + rsz()
                check.inspect(kind, memoryview(bad), {9: 10}, Counter(), versions, names)
        self.assertEqual(totals["listed_resources"], 2)
        self.assertEqual(totals["unlisted_resources"], 1)
        with self.assertRaises(ValueError):
            bad = scene[:-8] + bytes(8) + path + rsz()
            check.inspect("scn", memoryview(bad), {9: 10}, Counter(), versions, names)

    def test_rsz_rejections(self):
        for offset in (0, 4, 12, 24, 32, 40, 48, 52, 60, 64, 68, 72, 80, 84, 92 + 64):
            data = bytearray(rsz(rsz()))
            struct.pack_into("<I", data, offset, 0xffffffff)
            with self.subTest(offset=offset), self.assertRaises(ValueError):
                check.read_rsz(memoryview(data), {9: 10}, Counter())
        with self.assertRaises(ValueError):
            check.read_rsz(memoryview(rsz()), {9: 11}, Counter())

    def test_uvar_maps_and_children(self):
        data = uvar(uvar())
        totals = Counter()
        check.read_uvar(memoryview(data), totals)
        self.assertEqual(totals, {"uvar_blocks": 2, "embedded_uvar": 1, "variable_records": 2})
        for offset in (0, 4, 16, 24, 32, 52, 64, 80, 108, 128, 136 + 64, len(data) - 4):
            bad = bytearray(data)
            struct.pack_into("<I", bad, offset, 0xffffffff)
            with self.subTest(offset=offset), self.assertRaises(ValueError):
                check.read_uvar(memoryview(bad), Counter())
        for length in (0, 55, 134, len(data) - 1):
            with self.assertRaises(ValueError):
                check.read_uvar(memoryview(data[:length]), Counter())

    def test_private_summary(self):
        with tempfile.TemporaryDirectory() as work:
            paths = [Path(work) / name for name in ("local.uvar.2", "local.uvar (1).2")]
            for path in paths:
                path.write_bytes(uvar())
            report = check.audit(paths)
            self.assertEqual(report["unique_files"], 1)
            self.assertEqual(report["duplicates"], 1)
            self.assertNotIn("local", json.dumps(report))
            self.assertEqual(paths[0].read_bytes(), uvar())
            with self.assertRaisesRegex(ValueError, "Unsupported RE2 suffix"):
                check.audit([paths[0].with_suffix(".3")])
