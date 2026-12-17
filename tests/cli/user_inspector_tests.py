"""Generate USER.2 controls independently of the C++ structural reader."""

import argparse
import hashlib
import json
from pathlib import Path
import struct
import subprocess
import tempfile
import unittest


def make_user(rows, payload=b"", *, base=58, offset=52, roots=(1,)):
    """Rows exclude the null record. Put inert bytes in all gaps."""
    outer = struct.pack("<4s3I4Q", b"USR\0", 0, 0, 0, 48, 48, base, 0xabcdef)
    table = b"".join(struct.pack("<II", *pair) for pair in [(0, 0), *rows])
    start = offset + len(table) + 4
    header = struct.pack(
        "<4s5I3Q", b"RSZ\0", 16, len(roots), len(rows) + 1, 0, 7, offset, start, 0
    )
    objects = b"".join(struct.pack("<I", index) for index in roots)
    inner = (header + objects).ljust(offset, b"\x91") + table + b"\x92" * 4
    return outer.ljust(base, b"\x93") + inner + payload


def verify_trace(data, report):
    """Check all structural rows against the actual bytes using Python struct."""
    def check(condition, label):
        if not condition:
            raise ValueError(f"Trace disagrees with input at {label}")

    check(report["file_size"] == len(data), "file size")
    check(report["sha256"] == hashlib.sha256(data).hexdigest(), "digest")
    magic, nr, nu, info, rp, up, base, reserved = struct.unpack_from("<4s3I4Q", data)
    user = report["user"]
    check(magic == b"USR\0" and user["selected_version"] == 2, "envelope")
    check(user["resources"] == {"offset": rp, "count": nr}, "resources")
    check(user["userdata"] == {"offset": up, "count": nu}, "UserData")
    check(user["info_count"] == info and int(user["reserved"], 16) == reserved, "header")
    tag, version, roots, count, external, flags, table, payload, ud = struct.unpack_from(
        "<4s5I3Q", data, base
    )
    inner = report["rsz"]
    check(tag == b"RSZ\0" and inner["version"] == version == 16, "RSZ version")
    check(inner["file_offset"] == base and inner["size"] == len(data) - base, "extent")
    check(inner["userdata_count"] == external and int(inner["flags"], 16) == flags, "flags")
    check(inner["payload_size"] == len(data) - base - payload, "payload")
    check(inner["object_count"] == roots == len(inner["objects"]), "root count")
    for i, index in enumerate(inner["objects"]):
        check(struct.unpack_from("<I", data, base + 48 + 4 * i)[0] == index, f"root {i}")

    def position(offset):
        return {"absolute": base + offset, "relative": offset}

    check(inner["sections"] == {
        "objects": position(48), "instances": position(table),
        "userdata": position(ud) if ud else None, "payload": position(payload),
    }, "sections")
    check(inner["instance_count"] == count == len(inner["instances"]), "instance count")
    for i, row in enumerate(inner["instances"]):
        offset = table + 8 * i
        pair = struct.unpack_from("<II", data, base + offset)
        check(row["index"] == i and row["offset"] == position(offset), f"record {i}")
        check(pair == (int(row["type_id"], 16), int(row["crc"], 16)), f"identity {i}")


def check_local_sample(path):
    # This path only reads the supplied file. Synthetic tests use a separate
    # temporary directory and never receive the private input path.
    if path.stat().st_size > 64 * 1024 * 1024:
        raise ValueError("Sample exceeds the inspector budget")
    original = path.read_bytes()
    options = ["--catalog", catalog] if catalog else []
    run = subprocess.run(
        [cli, "user", "inspect", path, "--profile", "re3-legacy", "--json", *options],
        text=True, capture_output=True, timeout=100, check=False,
    )
    if run.returncode != 0:
        raise ValueError(run.stderr or "Sample did not pass the selected catalog check")
    report = json.loads(run.stdout)
    verify_trace(original, report)
    if path.read_bytes() != original:
        raise ValueError("The file changed during inspection")
    print("All structural ranges, counts, roots, instance rows and the input digest agree.")
    print("Metadata result", report["catalog"]["status"])


class UserInspector(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.file = Path(folder.name) / "control without extension"
        self.data = make_user([(0x11123344, 0x0102ABCD)], b"\x00\x01\xff\x02")
        self.file.write_bytes(self.data)

    def invoke(self, *args, exit_code=0):
        before = self.file.read_bytes() if self.file.exists() else None
        run = subprocess.run(
            [cli, "user", "inspect", self.file, *args],
            text=True, capture_output=True, timeout=100, check=False,
        )
        self.assertEqual(run.returncode, exit_code, run.stderr or run.stdout[:500])
        self.assertEqual(before, self.file.read_bytes() if self.file.exists() else None)
        if exit_code in (1, 2):
            self.assertTrue(run.stderr)
            self.assertFalse(run.stdout)
        return run

    def inspect(self, *options, exit_code=0):
        run = self.invoke("--profile", "re3-legacy", "--json", *options, exit_code=exit_code)
        return json.loads(run.stdout)

    def test_trace(self):
        report = self.inspect()
        verify_trace(self.data, report)
        self.assertEqual(report["report_version"], 1)
        self.assertEqual(report["profile"], "re3-legacy")
        self.assertEqual(report["scope"], "structure-only")
        self.assertEqual(report["user"]["selected_version"], 2)
        self.assertEqual(report["file_size"], 134)
        self.assertEqual(report["sha256"], hashlib.sha256(self.data).hexdigest())
        self.assertEqual(report["catalog"], {"status": "unchecked", "snapshots": []})
        rsz = report["rsz"]
        self.assertEqual((rsz["version"], rsz["file_offset"], rsz["size"]), (16, 58, 76))
        self.assertFalse(rsz["fields_decoded"])
        self.assertEqual(rsz["payload_size"], 4)
        self.assertEqual(rsz["objects"], [1])
        self.assertEqual(rsz["sections"], {
            "objects": {"absolute": 106, "relative": 48},
            "instances": {"absolute": 110, "relative": 52},
            "userdata": None,
            "payload": {"absolute": 130, "relative": 72},
        })
        self.assertEqual(rsz["instances"], [
            {"index": 0, "offset": {"absolute": 110, "relative": 52},
             "type_id": "0x00000000", "crc": "0x00000000"},
            {"index": 1, "offset": {"absolute": 118, "relative": 60},
             "type_id": "0x11123344", "crc": "0x0102abcd"},
        ])
        self.assertNotIn(str(self.file), json.dumps(report))

    def test_text(self):
        output = self.invoke("--profile", "re3-legacy").stdout
        for line in ("RSZ v16", "RSZ+0x34  file 0x6e", "0x11123344  0x0102abcd",
                     "Opaque payload: 4 bytes", hashlib.sha256(self.data).hexdigest()):
            self.assertIn(line, output)

    def test_profile_required_and_options(self):
        for args in ([], ["--json"], ["--profile", "re3-rt"], ["--profile", "auto"],
                     ["--profile", "re3-legacy", "--json", "--json"],
                     ["--profile", "re3-legacy", "--profile", "re3-legacy"],
                     ["--profile", "re3-legacy", "--catalog"],
                     ["--profile", "re3-legacy", "--write"]):
            with self.subTest(args=args):
                self.invoke(*args, exit_code=2)

    def test_root_order_and_empty_payload(self):
        self.file.write_bytes(make_user([(1, 2), (3, 4)], offset=64, roots=(2, 1, 2)))
        result = self.inspect()["rsz"]
        self.assertEqual(result["objects"], [2, 1, 2])
        self.assertEqual(result["payload_size"], 0)

    def test_invalid_inputs(self):
        for data in (b"", self.data[:100], self.data[:129], b"PAK\0" + self.data[4:]):
            self.file.write_bytes(data)
            self.invoke("--profile", "re3-legacy", "--json", exit_code=1)
        self.file.unlink()
        self.invoke("--profile", "re3-legacy", "--json", exit_code=1)

    def test_budget(self):
        with self.file.open("wb") as stream:
            stream.truncate(64 * 1024 * 1024 + 1)
        run = subprocess.run([cli, "user", "inspect", self.file, "--profile", "re3-legacy"],
                             text=True, capture_output=True, timeout=10)
        self.assertEqual(run.returncode, 1)
        self.assertIn("budget", run.stderr)
        self.assertEqual(self.file.stat().st_size, 64 * 1024 * 1024 + 1)

    def test_reject_modified_schema_before_parsing(self):
        cache = self.file.parent / "schemas"
        cache.mkdir()
        (cache / "rszre3.json").write_bytes(b"{}")
        run = self.invoke("--catalog", self.file.parent, "--profile", "re3-legacy",
                          "--json", exit_code=1)
        self.assertIn("SHA-256 mismatch", run.stderr)

    def test_verified_candidates(self):
        if not catalog:
            self.skipTest("Pass --catalog after acquiring the four RE3 pins")
        # Public class identities, chosen for their behavior across the two
        # variants. These synthetic tables say nothing about instance fields.
        legacy = (0x1008C517, 0x93DEEABD)
        rt = (0x1008C517, 0x0324294F)
        shared = (0x1000A459, 0x037E3FCB)
        other_rt = (0x100246C5, 0x4B398E11)
        legacy_only = (0x10273475, 0x037E3FCB)
        reasy_only = (0x2568BD29, 0x037E3FCB)
        for rows, expected in (
            ([legacy, shared], "non-rt-candidate"),
            ([rt], "rt-only"),
            ([shared], "ambiguous"),
            ([], "no-evidence"),
            ([legacy, other_rt], "unmatched-or-mixed"),
            ([legacy_only, reasy_only], "unmatched-or-mixed"),
        ):
            with self.subTest(status=expected, rows=rows):
                self.file.write_bytes(make_user(rows, roots=(1,) if rows else ()))
                result = self.inspect("--catalog", catalog,
                                      exit_code=0 if expected == "non-rt-candidate" else 3)
                verify_trace(self.file.read_bytes(), result)
                match = result["catalog"]
                self.assertEqual(match["status"], expected)
                self.assertEqual(len(match["snapshots"]), 4)
                for pin in match["snapshots"]:
                    self.assertEqual(len(pin["sha256"]), 64)
                    self.assertEqual(len(pin["revision"]), 40)
                    self.assertEqual(pin["matched"] + pin["missing_types"]
                                     + pin["crc_mismatches"], len(rows))
                    if expected == "non-rt-candidate":
                        self.assertEqual(pin["candidate"], pin["variant"] == "re3-legacy")
                    if expected == "unmatched-or-mixed":
                        self.assertIsNotNone(pin["first_conflict"])


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--cli", type=Path, required=True)
    parser.add_argument("--catalog", type=Path)
    parser.add_argument("--sample", type=Path, help="Only cross-check one local USER.2 file")
    args = parser.parse_args()
    cli = args.cli.resolve()
    catalog = args.catalog
    if args.sample:
        check_local_sample(args.sample)
    else:
        unittest.main(argv=["user_inspector_tests"], verbosity=2)
