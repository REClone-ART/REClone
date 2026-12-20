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

from directory_tests import motion


# mmh3_x86_32 on the upper and lower UTF-16LE names with seed 0xffffffff.
BANK = 0x164350EDEDC8B3EC  # natives/stm/root.motbank.3
LIST = 0xC00160E76577EBBB  # natives/stm/dir/run.motlist.99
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


def shared_pak(*rows):
    """Write all rows against a single nonempty raw DEFLATE payload."""
    header = struct.pack("<4sBBHII", b"KPKA", 4, 0, 0, len(rows), 0)
    start = len(header) + 48 * len(rows)
    payload = deflate(DATA)
    table = b"".join(struct.pack("<6Q", key, start, len(payload), len(DATA), attributes, 123)
                     for key, attributes in rows)
    return header + table + payload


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


def motion_bank(names, uvar=None, jmap=None):
    pool = bytearray()

    def put(text):
        if text is None:
            return 0
        pos = 48 + 24 * len(names) + len(pool)
        pool.extend((text + "\0").encode("utf-16le"))
        return pos

    header = struct.pack("<I4s8xQQQI4x", 3, b"mbnk", 48, put(uvar), put(jmap), len(names))
    rows = b"".join(struct.pack("<QiIQ", put(name), i - 1, i, 0x8000000000000001)
                    for i, name in enumerate(names))
    return header + rows + pool


def motion_list():
    # Empty, tree and actual MOT.78 slots followed by three 24-byte index entries.
    clip = motion()
    directory = struct.pack("<I4s8xQQ16xI3QI4s4x", 99, b"mlst", 52, 88 + len(clip),
                            3, 0, 76, 88, 5, b"mtre")
    return directory + clip + bytes(72)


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
                                encoding="utf-8", capture_output=True, timeout=30)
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
                                   (0x1001, deflate(DATA), DATA),
                                   (0, b"", b""), (1, deflate(b""), b""),
                                   (2, bytes.fromhex("28b52ffd2000010000"), b"")):
            with self.subTest(codec=codec, size=len(raw)):
                original = pak((FILE, codec, stored, len(raw)))
                self.pak.write_bytes(original)
                report = self.run_cli("extract", "sub/file.bin", "--pak", self.pak,
                                      "--expect-sha256", sha(raw), "--output", self.output)
                self.assertEqual(report["entry"]["name_evidence"], "hash-only")
                self.assertEqual(report["entry"]["attributes"], f"0x{codec:016x}")
                self.assertEqual(report["sha256"], sha(raw))
                self.assertEqual(self.output.read_bytes(), raw)
                self.assertEqual(self.pak.read_bytes(), original)
                self.output.unlink()

    def test_shared_deflate_preserves_table_and_paths(self):
        original = shared_pak((FILE, 0x801), (BANK, 1), (LIST, 0x801))
        self.pak.write_bytes(original)
        args = ["--pak", self.pak]
        rows = self.run_cli("list", *args)["entries"]
        self.assertEqual([int(row["attributes"], 16) for row in rows], [0x801, 1, 0x801])
        self.assertEqual({row["offset"] for row in rows}, {16 + 3 * 48})
        for i, path in enumerate(("sub/file.bin", "root.motbank.3", "dir/run.motlist.99")):
            report = self.run_cli("inspect", path, *args)
            self.assertEqual(report["entry"]["id"], i)
            self.assertEqual(report["entry"]["codec"], "deflate")
            self.assertEqual(report["sha256"], sha(DATA))
        self.run_cli("extract", "sub/file.bin", *args, "--output", self.output,
                     "--expect-sha256", sha(DATA))
        self.assertEqual(self.output.read_bytes(), DATA)
        self.assertEqual(self.pak.read_bytes(), original)
        self.run_cli("inspect", "sub/file.bin", *args, "--max-bytes", "1024", code=1)
        self.pak.write_bytes(shared_pak((FILE, 1), (FILE, 0x801)))
        duplicate = self.run_cli("inspect", "sub/file.bin", *args, "--prefer-last", code=3)
        self.assertEqual(duplicate["match"]["status"], "ambiguous")

    def test_reject_invalid_payload_sharing(self):
        for attributes in (0x800, 0x802, 0x1000, 0x1801, 0x10801, 2**63 + 1):
            with self.subTest(attributes=attributes):
                self.pak.write_bytes(shared_pak((FILE, attributes)))
                self.run_cli("list", "--pak", self.pak, code=1)
                self.pak.write_bytes(shared_pak((FILE, 1), (BANK, attributes)))
                self.run_cli("list", "--pak", self.pak, code=1)
        for attributes in (1, 2, 0x1001):
            self.pak.write_bytes(shared_pak((FILE, 1), (BANK, attributes), (LIST, 0x801)))
            self.run_cli("list", "--pak", self.pak, code=1)
        for attributes in (2, 0x801, 0x1001):
            self.pak.write_bytes(shared_pak((FILE, attributes), (BANK, 0x801)))
            self.run_cli("list", "--pak", self.pak, code=1)
        for field in (1, 2, 3, 5):  # offset, stored size, decoded size, checksum word
            with self.subTest(field=field):
                raw = bytearray(shared_pak((FILE, 1), (BANK, 0x801)))
                raw.append(0)  # keep the altered span in bounds
                raw[16 + 48 + 8 * field] ^= 1
                self.pak.write_bytes(raw)
                self.run_cli("list", "--pak", self.pak, code=1)
        # A matching range from a different mount cannot supply the owner.
        other = self.root / "other.pak"
        other.write_bytes(shared_pak((BANK, 1)))
        self.pak.write_bytes(shared_pak((FILE, 0x801)))
        self.run_cli("list", "--pak", other, "--pak", self.pak, code=1)

    def test_reject_bad_streams_and_limits(self):
        for codec, stored in ((1, deflate(DATA)), (0x1001, deflate(DATA)), (2, ZSTD)):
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

    def test_motion_bank_mounts(self):
        names = ["Dir\\Run.motlist", "dir/run.motlist.99"]
        bank = motion_bank(names, "data.uvar", "map.jmap")
        payload = motion_list()
        (self.stm / "map.jmap.11").write_bytes(b"indexed")
        (self.stm / "data.uvar.2").write_bytes(b"indexed")
        self.pak.write_bytes(pak((BANK, 1, deflate(bank), len(bank)),
                                 (LIST, 1, deflate(payload), len(payload))))
        args = ["deps", "root.motbank.3", "--stm", self.stm, "--pak", self.pak]
        report = self.run_cli(*args)
        self.assertEqual(report["scope"], "motion-bank")
        self.assertEqual(report["decoded_bytes"], len(bank) + len(payload))
        self.assertEqual(report["unresolved"], 0)
        edges = report["edges"]
        self.assertEqual([e["target"]["key"] for e in edges],
                         ["natives/stm/" + s for s in ("data.uvar.2", "map.jmap.11",
                                                        "dir/run.motlist.99", "dir/run.motlist.99")])
        self.assertEqual([e["traversal"] for e in edges], ["leaf", "leaf", "followed", "shared"])
        self.assertEqual([e["path"] for e in edges[2:]], names)
        self.assertEqual([e["bank_id"] for e in edges[2:]], [-1, 0])
        self.assertEqual(edges[2]["bank_type_mask_bits"], "0x8000000000000001")
        self.assertEqual(report["lists"], [{"entry": edges[2]["target"]["selected"],
                                           "motions": 1, "tree_slots": 1, "empty_slots": 1}])
        (self.stm / "dir").mkdir()
        (self.stm / "dir/run.motlist.99").write_bytes(b"invalid")
        ambiguous = self.run_cli(*args, code=3)
        self.assertEqual(ambiguous["unresolved"], 2)
        self.assertEqual(ambiguous["lists"], [])
        self.assertEqual(ambiguous["edges"][2]["target"]["status"], "ambiguous")
        overlay = self.run_cli(*args, "--prefer-last")
        selected = overlay["edges"][2]["target"]
        self.assertEqual(selected["status"], "overlay")
        self.assertEqual(overlay["lists"], [{"entry": selected["selected"], "motions": 1,
                                             "tree_slots": 1, "empty_slots": 1}])
        self.run_cli("deps", "root.motbank.3", "--pak", self.pak, "--stm", self.stm,
                     "--prefer-last", code=1)

    def test_motion_bank_slot_budget(self):
        def empty_slots(count):
            return struct.pack("<I4s8xQQ16xI", 99, b"mlst", 52, 52 + 8 * count, count) + bytes(32 * count)

        (self.stm / "root.motbank.3").write_bytes(motion_bank(["a.motlist", "b.motlist", "a.motlist"]))
        (self.stm / "a.motlist.99").write_bytes(empty_slots(32768))
        second = self.stm / "b.motlist.99"
        second.write_bytes(empty_slots(32767))
        args = ["deps", "root.motbank.3", "--stm", self.stm]
        report = self.run_cli(*args)
        self.assertEqual([entry["empty_slots"] for entry in report["lists"]], [32768, 32767])
        second.write_bytes(empty_slots(32768))
        self.run_cli(*args, code=1)

    def test_motion_bank_limits_and_variants(self):
        root = self.stm / "root.motbank.3"
        root.write_bytes(motion_bank(["gone.motlist", "x.motlist.524", "../outside.motlist",
                                      "a.user", "走.motlist"]))
        (self.stm / "x.motlist.524").write_bytes(motion_list())
        (self.stm / "a.user.2").write_bytes(b"wrong type")
        args = ["deps", root.name, "--stm", self.stm]
        doc = self.run_cli(*args, code=3)
        self.assertEqual(doc["unresolved"], 5)
        self.assertEqual([e["target"]["status"] for e in doc["edges"]],
                         ["absent", "absent", "missing", "unsupported-target", "invalid-path",
                          "unsupported-target", "unsupported-encoding"])
        self.assertEqual(doc["edges"][-1]["path"], "走.motlist")
        root.write_bytes(motion_list())
        self.run_cli(*args, code=1)
        root.write_bytes(motion_bank(["run.motlist"]))
        target = self.stm / "run.motlist.99"
        target.write_bytes(root.read_bytes())
        self.run_cli(*args, code=1)
        target.write_bytes(motion_list()[:-1])
        self.run_cli(*args, code=1)
        target.write_bytes(motion_list())
        self.assertEqual(self.run_cli(*args)["unresolved"], 0)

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
