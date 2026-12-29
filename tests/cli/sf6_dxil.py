"""Static SF6 pixel-shader evidence. The fixtures are data and are never executed."""
import json
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import unittest

from mdf31_reasy import fixture
from mmtr import member
from mmtrs import family, VERSIONS
from mmtr_direct import MASTER, direct


PROGRAMS = Path(__file__).resolve().parents[1] / "fixtures" / "sf6_dxil"


def shader(name):
    return (PROGRAMS / (name + ".dxil")).read_bytes()


def master(code, *, target=0, arena="BindlessBuffer", slot=0, extra=()):
    data = member((("X", 0, 4), ("Y", 4, 16)), 20, resources=((arena, 128), *extra), opaque=False)
    table, = struct.unpack_from("<Q", data, 16 + 136)
    data[table + 4] = slot
    # Only the selected target has a PS. Keep the opaque runtime key separate.
    row = 16 + 264 * target
    struct.pack_into("<Q", data, row + 48, len(data))
    struct.pack_into("<I", data, row + 204, len(code))
    return data + code + b"cachekey"


def field(data, bit, width, before, after):
    """Replace one fixed-width field in the pinned generated bitstream."""
    word = int.from_bytes(data, "little")
    mask = (1 << width) - 1
    if (word >> bit) & mask != before or not 0 <= after <= mask:
        raise ValueError("Unexpected generated fixture encoding")
    return (word ^ ((before ^ after) << bit)).to_bytes(len(data), "little")


class TraceCase(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        self.stm = self.root / "Game data"
        self.mdf = self.root / "example.mdf2.31"
        self.mdf.write_bytes(direct(7))
        self.member = self.stm / "Mat" / f"High.mmtr.{VERSIONS[0]}"
        self.family = self.stm / "Library" / f"Main.mmtrs.{VERSIONS[1]}"
        self.member.parent.mkdir(parents=True)
        self.family.parent.mkdir()
        self.options = ["--profile", "sf6-reasy", "--stm", self.stm, "--material", self.mdf, "--row", 2]

    def run_cli(self, *args, status=0):
        def files():
            return {p: p.read_bytes() for p in self.root.rglob("*") if p.is_file()}
        before = files()
        result = subprocess.run([self.cli, "asset", *map(str, args)], cwd=self.root,
                                capture_output=True, timeout=30)
        self.assertEqual(before, files())
        self.assertEqual(result.returncode, status, result.stderr[:320])
        if status:
            self.assertTrue(result.stderr)
            self.assertFalse(result.stdout)
            return
        self.assertFalse(result.stderr)
        return json.loads(result.stdout)

    def trace(self, code, target=0, **kwargs):
        self.member.write_bytes(master(code, target=target, **kwargs))
        return self.run_cli("mmtr", *self.options, "--trace-ps", target, 0)["comparison"]["pixel_shader"]


class Trace(TraceCase):
    def test_direct_and_bit_coordinates(self):
        for version in VERSIONS:
            self.member.unlink(missing_ok=True)
            self.member = self.member.with_name(f"High.mmtr.{version}")
            trace = self.trace(shader("direct"), target=2)
            plain = self.run_cli("mmtr", self.member, *self.options)
            explicit = self.run_cli("mmtr", self.member, *self.options, "--trace-ps", 2, 0)
            self.assertEqual(explicit["comparison"].pop("pixel_shader"), trace)
            self.assertEqual(explicit, plain)
            self.assertEqual([x["match"] for x in plain["comparison"]["descriptors"]], ["unobserved"] * 2)
            self.assertEqual((trace["target"], trace["program"], trace["program_offset"]), (2, 0, 544))
            self.assertEqual(trace["material_input"], {"id": 0, "row": 0})
            self.assertEqual(trace["arena_register"], 0)
            start = trace["payload_offset"]
            self.assertEqual(trace["bitcode_offset"], start + 448)
            self.assertEqual(self.member.read_bytes()[start:start+4], b"DXBC")
            reads = trace["word_reads"]
            self.assertEqual([(r["byte_offset"], r["lane"], r["descriptor"]) for r in reads],
                             [(20, 1, 0), (24, 2, 1)])
            for r, props, typ, op, bits in (
                (reads[0], [2, 1033], 2, "textureLoad", [17121, 17233, 17289, 17383, 17653]),
                (reads[1], [11, 0], 128, "rawBufferLoad", [17121, 17261, 17471, 17565, 17907]),
            ):
                h, = r["handles"]
                self.assertEqual((h["properties"], h["srv_type"], h["matches_slot"]), (props, typ, True))
                action, = h["operations"]
                self.assertEqual(action["kind"], op)
                offsets = [r["load_bit"], r["extract_bit"], h["create_bit"], h["annotation_bit"], action["bit_offset"]]
                self.assertEqual([x - start * 8 for x in offsets], bits)
            self.run_cli("mmtr", *self.options, "--trace-ps", 0, 0, status=1)

    def test_family_selects_only_one_redirect(self):
        self.family.write_bytes(family((MASTER, MASTER, MASTER)))
        self.mdf.write_bytes(fixture(last_levels=(((0,), (0,)), ((), (0,)), ((), ())), last_buffer="Mask"))
        self.member.write_bytes(master(shader("redirected")))
        args = ["mmtrs", self.family, *self.options]
        for level, matches in enumerate(((True, True), (False, False), (False, False))):
            report = self.run_cli(*args, "--level", level, "--member", self.member, "--trace-ps", 0, 0)
            rows = report["members"]
            self.assertEqual([i for i, row in enumerate(rows) if "comparison" in row], [level])
            data = rows[level]["comparison"]
            reads = data["pixel_shader"]["word_reads"]
            self.assertEqual([r["byte_offset"] for r in reads], [32, 36])
            self.assertEqual(tuple(r["handles"][0]["matches_slot"] for r in reads), matches)
            if level == 0:
                self.assertEqual([(d["name"], d["kind"]) for d in data["descriptors"]],
                                 [("Mask", "texture"), ("Mask", "gpu_buffer")])
                self.assertEqual([r["descriptor"] for r in reads], [0, 1])
            elif level == 1:
                self.assertEqual(reads[0]["descriptor"], 0)
                self.assertEqual(data["descriptors"][0]["kind"], "gpu_buffer")
                self.assertNotIn("descriptor", reads[1])
            else:
                self.assertTrue(all("descriptor" not in r for r in reads))
        self.run_cli(*args, "--inspect-members", "--trace-ps", 0, 0, status=2)
        self.run_cli(*args, "--trace-ps", 0, 0, status=2)

    def test_read_handle_and_operation_are_distinct(self):
        for name in ("word_only", "modified_index"):
            read, = self.trace(shader(name))["word_reads"]
            self.assertEqual((read["byte_offset"], read["handles"]), (20, []))
        for name, ops in (("size_and_load", ["getDimensions", "textureLoad"]), ("raw_dimensions", ["getDimensions"])):
            read, = self.trace(shader(name))["word_reads"]
            self.assertEqual([op["kind"] for op in read["handles"][0]["operations"]], ops)
        shared, = self.trace(shader("shared_lane"))["word_reads"]
        self.assertEqual([(h["srv_type"], h["matches_slot"]) for h in shared["handles"]], [(2, True), (128, False)])
        conflict, = self.trace(shader("wrong_kind"), extra=(("Mask", 2),))["word_reads"]
        self.assertFalse(conflict["handles"][0]["matches_slot"])
        baked, = self.trace(shader("reserved"))["word_reads"]
        self.assertNotIn("descriptor", baked)
        self.assertFalse(baked["handles"][0]["matches_slot"])
        subfield, = self.trace(shader("field4"))["word_reads"]
        self.assertEqual((subfield["byte_offset"], subfield["lane"]), (20, 0))

    def test_logical_inputs_and_registers(self):
        second = self.trace(shader("second_input"))
        self.assertEqual(second["material_input"], {"id": 1, "row": 0})
        self.assertEqual(len(second["word_reads"]), 2)
        for name in ("schema_decoy", "index1", "unused_word", "wrong_stride", "slot3"):
            self.assertEqual(self.trace(shader(name))["word_reads"], [], name)
        self.assertEqual(len(self.trace(shader("slot3"), slot=3)["word_reads"]), 2)
        self.assertFalse(self.trace(shader("direct"), arena="UserMaterialInstances")["word_reads"])
        self.member.write_bytes(master(shader("direct"), slot=1, extra=(("Other", 128),)))
        self.run_cli("mmtr", *self.options, "--trace-ps", 0, 0, status=1)

    def test_invalid_operands_do_not_prove_a_load(self):
        # Alter the texture shape, then the raw index, mask or alignment.
        for bit, width, old, new, which in ((16486, 8, 4, 8, 0), (17995, 6, 50, 36, 1),
                                            (18019, 6, 43, 44, 1), (18031, 6, 35, 50, 1)):
            data = field(shader("direct"), bit, width, old, new)
            reads = self.trace(data)["word_reads"]
            self.assertEqual(reads[which]["handles"][0]["operations"], [])
            self.assertEqual(len(reads[1 - which]["handles"][0]["operations"]), 1)
        for x, y, expected in ((24, 24, 1), (6, 5, 0), (23, 23, 0)):
            data = field(field(shader("direct"), 17777, 6, 31, x), 17783, 6, 31, y)
            self.assertEqual(len(self.trace(data)["word_reads"][0]["handles"][0]["operations"]), expected)
        raw = field(shader("raw_dimensions"), 17379, 6, 23, 8)
        self.assertEqual(self.trace(raw)["word_reads"][0]["handles"][0]["operations"], [])

    def test_invalid_payloads_and_selection(self):
        code = shader("direct")
        for bad in (code[:88], code[1:], field(code, 11020, 6, 10, 0), field(code, 11026, 6, 25, 24),
                    field(code, 10492, 6, 10, 0), field(shader("second_input"), 11724, 6, 27, 25)):
            self.member.write_bytes(master(bad))
            self.assertNotIn("pixel_shader", self.run_cli("mmtr", *self.options)["comparison"])
            self.run_cli("mmtr", *self.options, "--trace-ps", 0, 0, status=1)
        self.member.write_bytes(master(code))
        for args in ((3, 0), (0, 1), ("-1", 0), (0, "1x")):
            self.run_cli("mmtr", *self.options, "--trace-ps", *args, status=1)
        self.run_cli("mmtr", self.member, "--profile", "sf6-reasy", "--trace-ps", 0, 0, status=2)
        self.member.with_suffix("." + str(VERSIONS[1])).write_bytes(master(code))
        self.run_cli("mmtr", *self.options, "--trace-ps", 0, 0, status=1)
        self.run_cli("mmtr", self.member, *self.options, "--trace-ps", 0, 0)

    def test_constants_must_precede_instructions(self):
        # Move the constants after several calls without changing block size
        # or alignment. Relative operand IDs would now refer to other values.
        code = shader("size_and_load")
        start, middle, end = 16726, 17184, 18336
        bits = int.from_bytes(code, "little")
        def part(begin, stop):
            return (bits >> begin) & ((1 << (stop - begin)) - 1)

        reordered = (part(0, start) | (part(middle, end) << start) |
                     (part(start, middle) << (start + end - middle)) | ((bits >> end) << end))
        self.member.write_bytes(master(reordered.to_bytes(len(code), "little")))
        self.run_cli("mmtr", *self.options, "--trace-ps", 0, 0, status=1)


if __name__ == "__main__":
    Trace.cli = Path(sys.argv.pop(1)).resolve()
    unittest.main()
