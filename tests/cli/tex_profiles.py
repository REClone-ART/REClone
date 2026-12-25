"""Independent little-endian fixtures for the native TEX document commands."""
import hashlib
import json
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import unittest


CLI = sys.argv.pop(1)
SHARED = 251111100
LEGACY = (8, 10, 11, 190820018)
INLINE = (28, 30, 34, 35, 143221013, 143230113, 231106777, 240606151,
          240701001, 241101895, SHARED, 251211553, 760230703)
STORED = (241106027, 250813143, SHARED)
ALIGNED = {143221013, 143230113, 231106777, 240701001, 241101895,
           241106027, 250813143, SHARED, 251211553}
ROUTES = ([(v, "legacy") for v in LEGACY] + [(v, "inline") for v in INLINE]
          + [(v, "stored") for v in STORED])
RED = struct.pack("<HHI", 0xf800, 0, 0)
GREEN = struct.pack("<HHI", 0x07e0, 0, 0)


def document(version, storage, width, height, fmt, levels):
    """Each input pair is (physical pitch, physical bytes including row padding)."""
    legacy = storage == "legacy"
    counts = (len(levels), 1) if legacy else (1, len(levels) * 16)
    header = struct.pack("<4sI3HBBIiII", b"TEX\0", version, width, height, 1, *counts,
                         fmt, -1, 0, 0)
    if not legacy:
        header += bytes(8)
    base = len(header) + 16 * len(levels)
    directory, stored, payload = bytearray(), bytearray(), bytearray()
    for pitch, data in levels:
        directory.extend(struct.pack("<QII", base + len(payload), pitch, len(data)))
        if storage == "stored":
            stored.extend(struct.pack("<II", len(data), len(payload)))
        payload.extend(data)
    return header + directory + stored + payload


def bc1(version, storage, first=RED, second=GREEN):
    # One padded and one tight mip on alignment-capable routes. Padding is opaque.
    pitch = 256 if version in ALIGNED else 16
    top = (first * 2).ljust(pitch, b"\x7d") + (second * 2).ljust(pitch, b"\xb3")
    return document(version, storage, 7, 5, 71, [(pitch, top), (8, GREEN)])


class TexProfiles(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        self.raw = self.root / "level"

    def invoke(self, *args, bad=False):
        result = subprocess.run([CLI, "tex", *map(str, args)], capture_output=True, timeout=15)
        self.assertEqual(result.returncode, int(bad), (args, result.stderr))
        self.assertFalse(list(self.root.glob(".reclone-*.tmp")))
        if bad:
            self.assertIn(b"Fatal error:", result.stderr)
            self.assertFalse(result.stdout)
            return
        return json.loads(result.stdout)

    def test_roundtrip_edit_and_create_per_route(self):
        for version, storage in ROUTES:
            with self.subTest(version=version, storage=storage):
                options = ("--storage", storage) if version == SHARED else ()
                src, copy, edit, new = (self.root / f"{storage}-{name}.tex.{version}"
                                        for name in ("source", "copy", "edit", "new"))
                original = bc1(version, storage)
                src.write_bytes(original)
                info = self.invoke("inspect", src, *options)
                self.assertEqual((info["version"], info["mips"], info["format"]), (version, 2, 71))
                rgba = bytes.fromhex("ff0000ff") * 28 + bytes.fromhex("00ff00ff") * 7
                self.assertEqual(info["rgba8_sha256"], hashlib.sha256(rgba).hexdigest())
                self.assertTrue(self.invoke("copy", src, copy, *options)["reopened"])
                self.assertEqual(copy.read_bytes(), original)
                self.raw.write_bytes(GREEN * 2 + RED * 2)
                self.assertTrue(self.invoke("replace", copy, 0, self.raw, edit, *options)["reopened"])
                self.assertEqual(edit.read_bytes(), bc1(version, storage, GREEN, RED))
                self.assertEqual(copy.read_bytes(), original)
                self.assertEqual(src.read_bytes(), original)
                self.raw.write_bytes(RED)
                made = self.invoke("create-level", self.raw, 3, 2, 71, new, *options)
                self.assertTrue(made["reopened"])
                pitch = 256 if version in ALIGNED else 8
                expected = document(version, storage, 3, 2, 71, [(pitch, RED.ljust(pitch, b"\0"))])
                self.assertEqual(new.read_bytes(), expected)

    def test_rgba8_pitch_above_256(self):
        pixels = bytes(range(256)) * 2 + b"abcdefgh"
        self.raw.write_bytes(pixels)
        for v, storage in ROUTES:
            if v in (8, 10, 11):
                continue
            with self.subTest(version=v, storage=storage):
                options = ("--storage", storage) if v == SHARED else ()
                dst = self.root / f"rgba-{storage}.tex.{v}"
                self.assertTrue(self.invoke("create-rgba8", self.raw, 65, 2, dst, *options)["reopened"])
                pitch = 512 if v in ALIGNED else 260
                rows = pixels[:260].ljust(pitch, b"\0") + pixels[260:].ljust(pitch, b"\0")
                self.assertEqual(dst.read_bytes(), document(v, storage, 65, 2, 28, [(pitch, rows)]))
                decoded = self.invoke("inspect", dst, *options)
                self.assertEqual(decoded["rgba8_sha256"], hashlib.sha256(pixels).hexdigest())

    def test_channels_and_block_modes(self):
        # A BC7 mode 6 block with zero endpoints decodes to transparent black.
        cases = ((29, b"abcd", b"abcd"), (49, b"ab", b"ab\0\xff"), (61, b"a", b"a\0\0\xff"),
                 (72, RED, b"\xff\0\0\xff"), (80, b"a" + bytes(7), b"a\0\0\xff"),
                 (83, b"a" + bytes(7) + b"b" + bytes(7), b"ab\0\xff"),
                 (98, b"\x40" + bytes(15), bytes(4)), (99, b"\x40" + bytes(15), bytes(4)))
        for version, storage in ((8, "legacy"), (30, "inline"), (241106027, "stored")):
            for fmt, data, rgba in cases:
                if version == 8 and fmt not in (72, 80, 98, 99):
                    continue
                with self.subTest(version=version, fmt=fmt):
                    src = self.root / f"block.tex.{version}"
                    src.write_bytes(document(version, storage, 1, 1, fmt, [(len(data), data)]))
                    info = self.invoke("inspect", src)
                    self.assertEqual(info["rgba8_sha256"], hashlib.sha256(rgba).hexdigest())

    def test_storage_and_version_must_match(self):
        src, dst = self.root / f"in.tex.{SHARED}", self.root / f"out.tex.{SHARED}"
        self.raw.write_bytes(RED)
        for storage, wrong in (("inline", "stored"), ("stored", "inline")):
            src.write_bytes(bc1(SHARED, storage))
            self.invoke("inspect", src, bad=True)
            self.invoke("copy", src, dst, "--storage", wrong, bad=True)
            self.invoke("replace", src, 1, self.raw, dst, bad=True)
            self.invoke("inspect", src, "--storage", "auto", bad=True)
            self.assertFalse(dst.exists())
        self.invoke("create-level", self.raw, 3, 2, 71, dst, bad=True)
        self.assertFalse(dst.exists())
        plain = self.root / "input.tex.28"
        plain.write_bytes(bc1(28, "inline"))
        self.invoke("inspect", plain, "--storage", "inline", bad=True)
        wrong = self.root / "wrong.tex.35"
        self.invoke("copy", plain, wrong, bad=True)
        self.assertFalse(wrong.exists())
        for suffix in ("30", "028", "28.tmp"):
            renamed = self.root / f"wrong.tex.{suffix}"
            renamed.write_bytes(plain.read_bytes())
            self.invoke("inspect", renamed, bad=True)
        for v in (6, 25, 31, 36, 40, 143221104, 691230823, 719230324):
            unknown = self.root / f"unknown.tex.{v}"
            unknown.write_bytes(bc1(v, "legacy" if v == 6 else "inline"))
            self.invoke("inspect", unknown, bad=True)

    def test_reject_invalid_stored_records(self):
        src, dst = self.root / "a.tex.241106027", self.root / "b.tex.241106027"
        original = bc1(241106027, "stored")
        # Two descriptors start at 40, stored pairs at 72 and actual data at 88.
        for offset, fmt, value in ((0, "I", 0), (12, "H", 2), (14, "B", 2), (15, "B", 33),
                                   (16, "I", 0), (20, "I", 0), (24, "I", 4), (28, "I", 1),
                                   (32, "Q", 1), (40, "Q", 88), (48, "I", 255), (52, "I", 32),
                                   (56, "Q", 72), (64, "I", 0), (72, "I", 511), (76, "I", 1),
                                   (80, "I", 0xffffffff), (84, "I", 511), (84, "I", 513),
                                   (88, "H", 0xfb04), (600, "H", 0xfb04)):
            with self.subTest(offset=offset, value=value):
                changed = bytearray(original)
                struct.pack_into("<" + fmt, changed, offset, value)
                src.write_bytes(changed)
                self.invoke("copy", src, dst, bad=True)
                self.assertFalse(dst.exists())
        for bad in (original[:39], original[:71], original[:87], original[:-1], original + b"x",
                    bc1(241106027, "inline")):
            src.write_bytes(bad)
            self.invoke("inspect", src, bad=True)

    def test_pitch_and_level_count(self):
        # All sizes, offsets and file extents agree. The pitch or mip count alone is invalid.
        for version, storage, pitch in ((8, "legacy", 256), (28, "inline", 256),
                                        (143221013, "inline", 32), (241106027, "stored", 512)):
            with self.subTest(version=version, pitch=pitch):
                src = self.root / f"bad.tex.{version}"
                for levels in ([(pitch, RED.ljust(pitch, b"\0"))], [(8, RED), (8, GREEN)]):
                    src.write_bytes(document(version, storage, 1, 1, 71, levels))
                    self.invoke("inspect", src, bad=True)

    def test_coverage_matches_exercised_routes(self):
        registry = Path(__file__).resolve().parents[2] / "docs/research/format_registry.json"
        records = json.loads(registry.read_text(encoding="utf-8"))["candidates"]
        rows = [r for r in records if r["kind"] == "tex" and r["flags"]["reading"]]
        self.assertCountEqual([(r["suffix"], layout) for r in rows for layout in r["native_storage"]], ROUTES)
        for row in rows:
            v = row["suffix"]
            self.assertEqual(row["row_alignment"], 256 if v in ALIGNED else 1)
            self.assertEqual(row["header_bytes"], 32 if v in LEGACY else 40)
            for name in ("inspection", "editing", "writing", "creation", "lossless"):
                self.assertTrue(row["flags"][name], (v, name))
            self.assertIn("E4", row["evidence"])
            self.assertEqual("E3" in row["evidence"], bool(row["flags"]["original"]))

    def test_header_routes(self):
        for v, storage in ROUTES:
            with self.subTest(version=v, storage=storage):
                src = self.root / f"header.tex.{v}"
                src.write_bytes(bc1(v, storage))
                run = subprocess.run([CLI, "metadata", "identify", str(src)], capture_output=True, timeout=15)
                self.assertEqual(run.returncode, 0, run.stderr)
                result = json.loads(run.stdout)
                self.assertEqual(result["evidence"], "header-only")
                self.assertEqual(result["version"], v)
                self.assertTrue(result["candidates"])
                self.assertEqual(result["header_size"], 32 if v in LEGACY else 40)
                self.assertEqual(result["layout"], {SHARED: "tex-shared", 34: "tex-34"}.get(v, "tex-" + storage))

    def test_hdr_authoring(self):
        for version in (34, 190820018):
            src = self.root / f"finite.tex.{version}"
            dst = self.root / f"invalid.tex.{version}"
            finite = struct.pack("<4H", 0x7bff, 0x8000, 0xfbff, 1)
            self.raw.write_bytes(finite)
            self.invoke("create-level", self.raw, 1, 1, 10, src)
            self.assertIn("rgba32f_sha256", self.invoke("inspect", src))
            original = src.read_bytes()
            for word in (0x7c00, 0xfc00, 0x7e01):
                self.raw.write_bytes(finite[:6] + struct.pack("<H", word))
                self.invoke("create-level", self.raw, 1, 1, 10, dst, bad=True)
                self.invoke("replace", src, 0, self.raw, dst, bad=True)
                self.assertFalse(dst.exists())
                self.assertEqual(src.read_bytes(), original)

    def test_reject_invalid_writes(self):
        src, dst = self.root / "a.tex.250813143", self.root / "b.tex.250813143"
        original = bc1(250813143, "stored")
        src.write_bytes(original)
        for data in (RED[:-1], RED + b"\0", b"\x04\xfb" + bytes(6)):
            self.raw.write_bytes(data)
            self.invoke("replace", src, 1, self.raw, dst, bad=True)
            self.invoke("create-level", self.raw, 3, 2, 71, dst, bad=True)
            self.assertFalse(dst.exists())
        self.assertEqual(src.read_bytes(), original)
        # A narrowing conversion before checking dimensions would turn 65537 into 1.
        self.raw.write_bytes(RED)
        for w, h in ((0, 1), (65537, 1), (1, 65537)):
            self.invoke("create-level", self.raw, w, h, 71, dst, bad=True)
            self.assertFalse(dst.exists())
        self.raw.write_bytes(bytes(16))
        for fmt in (99, 999):
            self.invoke("create-level", self.raw, 4, 4, fmt, dst, bad=True)
            self.assertFalse(dst.exists())
        for v in (8, 10, 11):
            out = self.root / f"rgba.tex.{v}"
            self.invoke("create-rgba8", self.raw, 2, 2, out, bad=True)
            self.assertFalse(out.exists())


if __name__ == "__main__":
    unittest.main()
