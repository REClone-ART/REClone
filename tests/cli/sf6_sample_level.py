"""Trace explicit-mip sampling from generated PS 6.6 programs without a GPU."""
from pathlib import Path
import struct
import sys
import unittest

from sf6_dxil import TraceCase, VERSIONS, MASTER, family, field, fixture, master, shader


def bits(value):
    return None if value is None else struct.unpack("<I", struct.pack("<f", value))[0]


class SampleLevel(TraceCase):
    def check_sample(self, op, coordinates, offsets, lod, *, space=0, lower=0, upper=0, register=0, non_uniform=False):
        self.assertEqual(op["kind"], "sampleLevel")
        self.assertEqual(op["coordinates"], coordinates)
        self.assertEqual(op["coordinate_bits"], [bits(v) for v in coordinates])
        self.assertEqual(op["offsets"], offsets)
        self.assertEqual(op["lod"], lod)
        self.assertEqual(op["lod_bits"], bits(lod))
        s = op["sampler"]
        self.assertEqual((s["space"], s["lower"], s["upper"], s["register"]), (space, lower, upper, register))
        self.assertIs(s["non_uniform"], non_uniform)
        self.assertEqual(s["properties"], [14, 0])
        self.assertLess(s["create_bit"], s["annotation_bit"])
        self.assertLess(s["annotation_bit"], op["bit_offset"])
        if register is not None:
            for k in ("word_byte_offset", "extract_bit", "index_add_bit"):
                self.assertNotIn(k, s)

    def test_direct_and_bit_coordinates(self):
        for version in VERSIONS:
            self.member.unlink(missing_ok=True)
            self.member = self.member.with_suffix("." + str(version))
            self.member.write_bytes(master(shader("sample_level"), target=2))
            args = ["mmtr", self.member, *self.options]
            report = self.run_cli(*args, "--trace-ps", 2, 0)
            trace = report["comparison"].pop("pixel_shader")
            self.assertEqual(report, self.run_cli(*args))
            word, = trace["word_reads"]
            self.assertEqual((word["byte_offset"], word["lane"], word["descriptor"]), (20, 1, 0))
            texture, = word["bound_arrays"]
            self.assertEqual((texture["space"], texture["lower"], texture["upper"]), (0, 7, 15))
            self.assertIsNone(texture["element"])
            self.assertTrue(texture["matches_slot"])
            op, = texture["operations"]
            self.check_sample(op, [0, 0], [0, 0], 0)
            self.assertNotIn("material_inputs", op)
            s = op["sampler"]
            positions = [s["create_bit"], word["extract_bit"], texture["create_bit"],
                         texture["annotation_bit"], s["annotation_bit"], op["bit_offset"]]
            self.assertEqual([x - 8 * trace["payload_offset"] for x in positions],
                             [18724, 19195, 19249, 19343, 19431, 19519])

    def test_redirect_is_level_specific(self):
        self.mdf.write_bytes(fixture(last_levels=(((0,), (0,)), ((), (0,)), ((), ())), last_buffer="Mask"))
        for version in VERSIONS:
            self.member = self.member.with_suffix("." + str(version))
            self.family = self.family.with_suffix("." + str(version))
            self.family.write_bytes(family((MASTER, MASTER, MASTER)))
            self.member.write_bytes(master(shader("sample_redirect")))
            for level in range(3):
                args = ["mmtrs", self.family, *self.options, "--level", level, "--member", self.member]
                report = self.run_cli(*args, "--trace-ps", 0, 0)
                members = report["members"]
                self.assertEqual([i for i, m in enumerate(members) if "comparison" in m], [level])
                trace = members[level]["comparison"].pop("pixel_shader")
                self.assertEqual(report, self.run_cli(*args))
                word, = trace["word_reads"]
                self.assertEqual((word["byte_offset"], word.get("descriptor")), (32, None if level == 2 else 0))
                texture, = word["bound_arrays"]
                self.assertIs(texture["matches_slot"], level == 0)
                self.assertIs(texture["non_uniform"], True)
                self.assertEqual((texture["space"], texture["lower"], texture["upper"]), (3, 7, 15))
                op, = texture["operations"]
                self.check_sample(op, [-0.25, 0.5], [-8, 7], 1.5, space=4, lower=2, upper=2, register=2)

    def test_same_register_in_different_spaces(self):
        word, = self.trace(shader("sample_pair"))["word_reads"]
        texture, = word["bound_arrays"]
        # The intervening LOD 2 access uses a different, fixed texture.
        first, last = texture["operations"]
        self.check_sample(first, [0, 0], [0, 0], 1, lower=2, upper=2, register=2)
        self.check_sample(last, [0, 0], [0, 0], 3, space=4, lower=2, upper=2, register=2)
        self.assertLess(first["bit_offset"], last["bit_offset"])
        self.assertNotEqual(first["sampler"]["create_bit"], last["sampler"]["create_bit"])

    def test_coordinate_and_offset_counts(self):
        for name, cases in (
            ("sample_cube", [(4, [0, 1, 0], [], -0.5)]),
            ("sample_linear", [(1, [0.25], [4], 2), (5, [0.5, 2], [-1], 1)]),
            ("sample_spatial", [(6, [0, 1, 2], [2, 3], 0), (3, [1, 2, 3], [3, 2, 1], 0)]),
        ):
            word, = self.trace(shader(name))["word_reads"]
            self.assertEqual(len(word["bound_arrays"]), len(cases))
            for texture, (kind, coords, offsets, lod) in zip(word["bound_arrays"], cases):
                self.assertEqual(texture["srv_type"], kind)
                op, = texture["operations"]
                self.check_sample(op, coords, offsets, lod)

    def test_static_sampler_array_and_heap_texture(self):
        word, = self.trace(shader("sample_heap"))["word_reads"]
        texture, = word["handles"]
        size, load, sample = texture["operations"]
        self.assertEqual((size["kind"], load["kind"]), ("getDimensions", "textureLoad"))
        self.assertEqual(set(size), {"kind", "bit_offset"})
        self.assertEqual(set(load), set(size))
        self.check_sample(sample, [0, 0], [0, 0], 4, space=5, lower=4, upper=7, register=6)
        # Change the absolute index from 6 to 1, outside s4..s7.
        other, = self.trace(field(shader("sample_heap"), 19683, 6, 32, 33))["word_reads"]
        self.assertEqual(other["handles"][0]["operations"], [size, load])

    def test_independent_sampler_word(self):
        trace = self.trace(shader("sample_dynamic"))
        x, image, index, mip = trace["word_reads"]
        self.assertEqual([w["byte_offset"] for w in (x, image, index, mip)], [16, 20, 24, 28])
        texture, = image["bound_arrays"]
        self.assertFalse(texture["non_uniform"])
        op, = texture["operations"]
        self.check_sample(op, [None, 0.5], [0, 0], None, space=5, lower=4, upper=7, register=None, non_uniform=True)
        s = op["sampler"]
        self.assertEqual((s["word_byte_offset"], s["extract_bit"]), (24, index["extract_bit"]))
        self.assertLess(s["extract_bit"], s["index_add_bit"])
        self.assertLess(s["index_add_bit"], s["create_bit"])
        base = trace["payload_offset"] * 8
        self.assertEqual(op["material_inputs"], [
            dict(operand="coordinate", component=0, word_byte_offset=16,
                 extract_bit=x["extract_bit"], bitcast_bit=base + 19527),
            dict(operand="lod", word_byte_offset=28, extract_bit=mip["extract_bit"], bitcast_bit=base + 19507),
        ])
        for word in (x, index, mip):
            self.assertEqual(word["handles"], [])
            self.assertNotIn("bound_arrays", word)

    def test_indirect_values_and_absent_offsets(self):
        # Point the X bitcast at the row calculation instead of the extracted
        # word. Only the LOD can still be attributed to an arena word.
        code = field(shader("sample_dynamic"), 19531, 6, 5, 8)
        code = field(field(code, 20105, 6, 59, 36), 20117, 6, 59, 36)
        words = self.trace(code)["word_reads"]
        op, = words[1]["bound_arrays"][0]["operations"]
        self.check_sample(op, [None, 0.5], [], None, space=5, lower=4, upper=7, register=None, non_uniform=True)
        source, = op["material_inputs"]
        self.assertEqual((source["operand"], source["word_byte_offset"]), ("lod", 28))

    def test_nonfinite_constants_keep_raw_bits(self):
        # All four binary32 constants use seven VBR6 groups, preserving the
        # layout while replacing one coordinate and one explicit mip.
        def vbr6(value):
            if value < 32:
                return value
            return (value & 31) | 32 | (vbr6(value >> 5) << 6)

        nan, negative_inf = 0xffc00042, 0xff800000
        code = field(shader("sample_redirect"), 18900, 42, vbr6(bits(-0.25)), vbr6(nan))
        word, = self.trace(code)["word_reads"]
        op, = word["bound_arrays"][0]["operations"]
        self.assertEqual(op["coordinates"], [None, 0.5])
        self.assertEqual(op["coordinate_bits"], [nan, bits(0.5)])
        code = field(shader("sample_cube"), 17844, 42, vbr6(bits(-0.5)), vbr6(negative_inf))
        word, = self.trace(code)["word_reads"]
        op, = word["bound_arrays"][0]["operations"]
        self.assertIsNone(op["lod"])
        self.assertEqual(op["lod_bits"], negative_inf)

    def test_incomplete_evidence_retains_texture_without_sampling(self):
        # Each substitution changes one operand in a pinned generated program.
        for label, pos, old, new in (
            ("comparison sampler", 12361, 10, 3), ("metadata space", 12343, 10, 3),
            ("binding class", 18530, 38, 40), ("binding space", 18524, 10, 7),
            ("annotation kind", 18452, 36, 35), ("annotation flags", 18464, 10, 7),
            ("wrong binding", 19507, 10, 11), ("sampler as texture", 19595, 2, 1),
            ("texture as sampler", 19601, 1, 2), ("unannotated sampler", 19601, 1, 11),
            ("missing y", 19613, 13, 20), ("extra z", 19619, 20, 13),
            ("extra w", 19625, 20, 13), ("extra offset", 19655, 29, 31), ("missing mip", 19661, 13, 20),
        ):
            with self.subTest(field=label):
                word, = self.trace(field(shader("sample_level"), pos, 6, old, new))["word_reads"]
                self.assertEqual(word["bound_arrays"][0]["operations"], [])
        dynamic = shader("sample_dynamic")
        partial = field(dynamic, 20105, 6, 59, 36)
        for label, code in (
            ("heap sampler", shader("sample_heap_sampler")),
            ("wrong sampler base add", field(dynamic, 19777, 6, 49, 53)),
            ("missing x offset", partial), ("missing y offset", field(dynamic, 20117, 6, 59, 36)),
            ("offset -9", field(shader("sample_redirect"), 18450, 8, 17, 19)),
            ("offset +8", field(shader("sample_redirect"), 18450, 8, 17, 16)),
        ):
            with self.subTest(field=label):
                words = self.trace(code)["word_reads"]
                texture, = [h for w in words for h in w.get("bound_arrays", [])]
                self.assertEqual(texture["operations"], [])

    def test_malformed_trace_preserves_ordinary_inspection(self):
        code = shader("sample_level")
        for label, data in (
            ("bad sampler id", field(code, 12325, 6, 10, 3)),
            ("zero sampler count", field(code, 12355, 6, 3, 10)),
            ("overlap at s2", field(shader("sample_pair"), 13212, 6, 29, 10)),
            ("opcode 60", field(code, 18258, 8, 124, 120)),
        ):
            with self.subTest(field=label):
                self.member.write_bytes(master(data))
                self.assertNotIn("pixel_shader", self.run_cli("mmtr", *self.options)["comparison"])
                self.run_cli("mmtr", *self.options, "--trace-ps", 0, 0, status=1)


if __name__ == "__main__":
    SampleLevel.cli = Path(sys.argv.pop(1)).resolve()
    unittest.main()
