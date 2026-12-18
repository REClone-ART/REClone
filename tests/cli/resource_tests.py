"""Synthetic RE3 mounts with independent binary packing and known hashes."""

import argparse
import hashlib
import json
from pathlib import Path
import struct
import subprocess
import tempfile
import unittest
import zlib


# mmh3_x86_32 on the upper and lower UTF-16LE names with seed 0xffffffff.
FILE = 0x25419873149E38BA  # natives/stm/sub/file.bin
CHILD = 0x62AD02B2B970E441  # natives/stm/child.user.2
EMPTY = 0xF578D80001A39CFE  # natives/stm/empty.bin
DATA = b"REClone test resource " + b"x" * 180000
# One standard frame from zstandard 0.26.0, ZstdCompressor().compress(DATA).
ZSTD = bytes.fromhex("28b52ffda036bf0200fc0000b85245436c6f6e652074657374207265736f75"
                     "72636520780100cdff73d004b3f90578")


def sha(data):
    return hashlib.sha256(data).hexdigest()


def deflate(data):
    stream = zlib.compressobj(wbits=-15)
    return stream.compress(data) + stream.flush()


def pak(*entries):
    header = struct.pack("<4sBBHII", b"KPKA", 4, 0, 0, len(entries), 0xDEC0ADDE)
    data = bytearray()
    index = bytearray()
    for key, codec, payload, size in entries:
        start = 16 + 48 * len(entries) + len(data)
        index += struct.pack("<6Q", key, start, len(payload), size, codec, 0)
        data += payload
    return header + index + data


def user(resources=(), outside=(), inside=()):
    """Two independent string pools. Outer pointers are file-relative."""
    def put(pool, start, text):
        if text is None:
            return 0
        pos = start + len(pool)
        pool.extend(text.encode("utf-16le") + b"\0\0")
        return pos

    outer_strings = bytearray()
    ud = 48 + 8 * len(resources)
    strings = ud + 16 * len(outside)
    tables = b"".join(struct.pack("<Q", put(outer_strings, strings, s)) for s in resources)
    tables += b"".join(struct.pack("<IIQ", 5, 6, put(outer_strings, strings, s)) for s in outside)
    base = strings + len(outer_strings)
    prefix = struct.pack("<4s3I4Q", b"USR\0", len(resources), len(outside), 0, 48, ud, base, 0)
    pool = bytearray()
    start = 68 + 16 * len(inside)
    inner_rows = b"".join(struct.pack("<IIQ", 1, 7, put(pool, start, s)) for s in inside)
    inner = struct.pack("<4s5I3Q5I", b"RSZ\0", 16, 1, 2, len(inside), 0, 52,
                        start + len(pool), 68, 1, 0, 0, 123, 456)
    return prefix + tables + outer_strings + inner + inner_rows + pool


class Resources(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        self.stm = self.root / "loose files"
        (self.stm / "sub").mkdir(parents=True)
        self.file = self.stm / "sub" / "File.bin"
        self.file.write_bytes(b"loose")
        self.pak = self.root / "archive.pak"
        self.pak.write_bytes(pak((FILE, 0, b"pak", 3)))
        self.output = self.root / "output.bin"

    def run_cli(self, *args, code=0):
        result = subprocess.run([cli, "resource", *args, "--profile", "re3-legacy"],
                                text=True, capture_output=True, timeout=30)
        self.assertEqual(result.returncode, code, result.stderr)
        if code in (1, 2):
            self.assertTrue(result.stderr)
            self.assertFalse(result.stdout)
            return
        return json.loads(result.stdout)

    def test_inventory_and_names(self):
        names = self.root / "input.list"
        names.write_bytes(b"\xef\xbb\xbfSub/File.bin\r\nnatives/stm/SUB/File.bin\nabsent.tex.2\n")
        args = ["--stm", self.stm, "--pak", self.pak, "--names", names, "--limit", "1"]
        first = self.run_cli("list", *args)
        self.assertEqual((first["entry_count"], first["next_offset"]), (2, 1))
        self.assertEqual(first["entries"][0]["spelling"], "sub/File.bin")
        self.assertEqual((first["duplicate_names"], first["unmatched_names"]), (1, 1))
        second = self.run_cli("list", *args, "--offset", "1")
        self.assertIsNone(second["next_offset"])
        row = second["entries"][0]
        self.assertEqual(row["name_evidence"], "list-candidate")
        self.assertEqual(row["name_candidates"], ["Sub/File.bin"])
        self.assertEqual((row["hash"], row["offset"]), (f"0x{FILE:016x}", 64))
        self.assertNotIn(str(self.root), json.dumps(second))
        names.write_text("../escape\n")
        self.run_cli("list", *args, code=1)

    def test_conflicts_and_overlay_order(self):
        mounts = ["--stm", self.stm, "--pak", self.pak]
        req = ["inspect", "SUB\\file.bin"]
        both = self.run_cli(*req, *mounts, code=3)
        self.assertEqual(both["match"]["candidates"], [0, 1])
        self.assertIsNone(both["match"]["selected"])
        self.assertEqual(self.run_cli(*req, *mounts, "--prefer-last")["sha256"], sha(b"pak"))
        reverse = self.run_cli(*req, *mounts[2:], *mounts[:2], "--prefer-last")
        self.assertEqual(reverse["sha256"], sha(b"loose"))
        self.pak.write_bytes(pak((FILE, 0, b"a", 1), (FILE, 0, b"b", 1)))
        duplicate = self.run_cli(*req, *mounts, "--prefer-last", code=3)
        self.assertEqual(duplicate["match"]["status"], "ambiguous")
        miss = self.run_cli("inspect", "no", *mounts, code=3)
        self.assertEqual(miss["match"]["status"], "missing")

    def test_codec_round_trips(self):
        for codec, stored, raw in ((0, DATA, DATA), (1, deflate(DATA), DATA), (2, ZSTD, DATA),
                                   (0, b"", b""), (1, deflate(b""), b""),
                                   (2, bytes.fromhex("28b52ffd2000010000"), b"")):
            with self.subTest(codec=codec, size=len(raw)):
                original = pak((FILE, codec, stored, len(raw)))
                self.pak.write_bytes(original)
                report = self.run_cli("extract", "sub/file.bin", "--pak", self.pak,
                                      "--expect-sha256", sha(raw), "--output", self.output)
                self.assertEqual(report["entry"]["name_evidence"], "hash-only")
                self.assertEqual(report["sha256"], sha(raw))
                self.assertEqual(self.output.read_bytes(), raw)
                self.assertEqual(self.pak.read_bytes(), original)
                self.output.unlink()

    def test_reject_bad_streams_and_limits(self):
        for codec, stored in ((1, deflate(DATA)), (2, ZSTD)):
            for payload, size in ((stored[:-1], len(DATA)), (stored + b"x", len(DATA)),
                                  (stored + stored, 2 * len(DATA)), (b"bad", 10),
                                  (stored, len(DATA) - 1), (stored, len(DATA) + 1),
                                  (stored, 1 << 60)):
                self.pak.write_bytes(pak((FILE, codec, payload, size)))
                self.run_cli("extract", "sub/file.bin", "--pak", self.pak,
                             "--output", self.output, code=1)
                self.assertFalse(self.output.exists())
            self.pak.write_bytes(pak((FILE, codec, stored, len(DATA))))
            self.run_cli("inspect", "sub/file.bin", "--pak", self.pak, "--max-bytes", "1024", code=1)

    def test_invalid_archive_layouts(self):
        original = self.pak.read_bytes()
        for pos, fmt, value in ((0, "I", 0), (4, "B", 2), (5, "B", 1), (6, "H", 8),
                                (8, "I", 500001), (24, "Q", 63), (24, "Q", 2**64 - 1),
                                (32, "Q", 8), (40, "Q", 2), (48, "Q", 3), (48, "Q", 0x10001)):
            raw = bytearray(original)
            struct.pack_into("<" + fmt, raw, pos, value)
            self.pak.write_bytes(raw)
            self.run_cli("list", "--pak", self.pak, code=1)
        overlap = bytearray(pak((FILE, 0, b"ab", 2), (EMPTY, 0, b"cd", 2)))
        struct.pack_into("<Q", overlap, 72, 113)
        footer = struct.pack("<II24x", 0x555DE17A, 1)
        for raw in (b"", original[:15], original[:63], original[:-1], overlap, original + footer):
            self.pak.write_bytes(raw)
            self.run_cli("list", "--pak", self.pak, code=1)

    def test_safe_destination(self):
        args = ["extract", "sub/file.bin", "--stm", self.stm, "--output"]
        self.run_cli(*args, self.output, "--expect-sha256", "0" * 64, code=1)
        self.assertFalse(self.output.exists())
        self.run_cli(*args, self.stm / "copy", code=1)
        self.assertFalse((self.stm / "copy").exists())
        self.run_cli(*args, self.pak, code=1)
        self.assertEqual(self.pak.read_bytes(), pak((FILE, 0, b"pak", 3)))
        self.run_cli(*args, self.output)
        self.assertEqual(self.output.read_bytes(), b"loose")

    def test_links(self):
        try:
            (self.stm / "redirect").symlink_to(self.pak)
        except OSError:
            self.skipTest("No symlink privilege")
        self.run_cli("list", "--stm", self.stm, code=1)

    def test_dependencies(self):
        (self.stm / "B.tex.190820018").write_bytes(b"leaf")
        root = user(["B.tex", "missing.pfb", None], ["Child.user"], ["child.user.2"])
        (self.stm / "Root.user.2").write_bytes(root)
        child = user(["ROOT.USER"])
        self.pak.write_bytes(pak((CHILD, 1, deflate(child), len(child))))
        args = ["deps", "root.user.2", "--stm", self.stm, "--pak", self.pak]
        report = self.run_cli(*args, code=3)
        self.assertEqual((len(report["users"]), report["unresolved"]), (2, 1))
        self.assertEqual(report["decoded_bytes"], len(root) + len(child))
        edges = report["edges"]
        self.assertEqual([e["traversal"] for e in edges],
                         ["leaf", "skipped", "skipped", "followed", "shared", "cycle"])
        self.assertEqual(edges[0]["target"]["key"], "natives/stm/b.tex.190820018")
        self.assertEqual(edges[1]["target"]["key"], "natives/stm/missing.pfb.17")
        self.assertEqual(edges[2]["target"]["status"], "absent")
        self.assertEqual(edges[3]["table"], "user.userdata")
        self.assertEqual((edges[4]["table"], edges[4]["instance"]), ("rsz.userdata", 1))
        for edge in edges:
            if edge["string_offset"] is not None:
                blob = root if edge["source"] == report["users"][0] else child
                text = edge["path"].encode("utf-16le") + b"\0\0"
                self.assertTrue(blob.startswith(text, edge["string_offset"]))
        (self.stm / "missing.pfb.17").write_bytes(b"resolved")
        self.assertEqual(self.run_cli(*args)["unresolved"], 0)

    def test_reference_versions(self):
        names = ["run.mot", "sound.bnk", "rope.cdef", "effects.efx", "menu.msg"]
        files = ["run.mot.78", "sound.bnk.2", "rope.cdef.3", "effects.efx.2228526", "menu.msg.15"]
        for name in files:
            (self.stm / name).write_bytes(b"leaf")
        (self.stm / "root.user.2").write_bytes(user(names + ["run.mot.79"]))
        report = self.run_cli("deps", "root.user.2", "--stm", self.stm, code=3)
        self.assertEqual(report["unresolved"], 1)
        self.assertEqual([edge["target"]["key"] for edge in report["edges"]],
                         ["natives/stm/" + name for name in files + ["run.mot.79"]])
        self.assertEqual([edge["traversal"] for edge in report["edges"]], ["leaf"] * 5 + ["skipped"])

    def test_dependency_bounds(self):
        args = ["deps", "0.user.2", "--stm", self.stm]
        (self.stm / "0.user.2").write_bytes(user(["../file", "caf\u00e9.tex"]))
        bad = self.run_cli(*args, code=3)["edges"]
        self.assertEqual(bad[0]["target"]["status"], "invalid-path")
        self.assertEqual(bad[1]["utf16_units"][3], 233)
        for i in range(33):
            (self.stm / f"{i}.user.2").write_bytes(user([f"{i+1}.user"]))
        self.run_cli(*args, code=1)
        (self.stm / "0.user.2").write_bytes(user(["x" * 1025]))
        self.run_cli(*args, code=1)

    def test_dispatch_and_options(self):
        (self.stm / "test.user.2").write_bytes(user())
        (self.stm / "test.user.3").write_bytes(user())
        args = ["--stm", self.stm]
        result = self.run_cli("inspect", "TEST.user.2", *args)
        self.assertEqual(result["match"]["profile_suffix"], "user.2")
        self.assertEqual(result["entry"]["name_evidence"], "loose-file")
        self.assertEqual(result["inspection"]["rsz"]["version"], 16)
        self.assertNotIn("inspection", self.run_cli("inspect", "test.user.3", *args))
        for options in (["list", "--limit", "0"], ["list", "--limit", "1001"],
                        ["inspect", "../x"], ["extract", "file"], ["inspect", "a", "--output", "x"],
                        ["deps", "a", "--profile", "re3-legacy"], ["list", "--max-bytes", "-1"]):
            self.run_cli(*options, *args, code=2)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--cli", type=Path, required=True)
    cli = parser.parse_args().cli.resolve()
    unittest.main(argv=["resource_tests"], verbosity=2)
