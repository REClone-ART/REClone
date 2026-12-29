"""Inspect biased texture sampling in generated SF6 PS 6.6 programs without a GPU."""
from pathlib import Path
import struct
import sys
import unittest

from sf6_dxil import TraceCase, VERSIONS, MASTER, family, field, fixture, master, shader
from sf6_sample import bits


def vbr6(value):
    # Seven groups for each binary32 field changed below.
    return value if value < 32 else (value & 31) | 32 | (vbr6(value >> 5) << 6)


class SampleBias(TraceCase):
    def check_bias(self, op, coords, offsets, bias, clamp=None, *, dynamic_clamp=False, space=0, register=0):
        self.assertEqual(op["kind"], "sampleBias")
        self.assertTrue({"lod", "lod_bits"}.isdisjoint(op))
        self.assertEqual(op["coordinates"], coords)
        self.assertEqual(op["coordinate_bits"], [bits(v) for v in coords])
        self.assertEqual(op["offsets"], offsets)
        self.assertEqual((op["bias"], op["bias_bits"]), (bias, bits(bias)))
        self.assertIs(op["clamp_present"], dynamic_clamp or clamp is not None)
        self.assertEqual((op["clamp"], op["clamp_bits"]), (clamp, bits(clamp)))
        sampler = op["sampler"]
        self.assertEqual((sampler["space"], sampler["register"]), (space, register))
        self.assertEqual(sampler["properties"], [14, 0])
        self.assertLess(sampler["create_bit"], sampler["annotation_bit"])
        self.assertLess(sampler["annotation_bit"], op["bit_offset"])

    def test_direct_negative_bias_and_omitted_clamp(self):
        for version in VERSIONS:
            self.member.unlink(missing_ok=True)
            self.member = self.member.with_suffix("." + str(version))
            self.member.write_bytes(master(shader("bias_direct"), target=2))
            args = ["mmtr", self.member, *self.options]
            report = self.run_cli(*args, "--trace-ps", 2, 0)
            trace = report["comparison"].pop("pixel_shader")
            self.assertEqual(report, self.run_cli(*args))
            word, = trace["word_reads"]
            self.assertEqual((word["byte_offset"], word["lane"], word["descriptor"]), (20, 1, 0))
            texture, = word["bound_arrays"]
            self.assertTrue(texture["matches_slot"])
            self.assertEqual((texture["space"], texture["lower"], texture["upper"]), (0, 7, 15))
            op, = texture["operations"]
            self.check_bias(op, [0, 0], [0, 0], -0.75)
            self.assertNotIn("material_inputs", op)
            positions = [op["sampler"]["create_bit"], word["extract_bit"], texture["create_bit"],
                         texture["annotation_bit"], op["sampler"]["annotation_bit"], op["bit_offset"]]
            self.assertEqual([x - 8 * trace["payload_offset"] for x in positions],
                             [18788, 19259, 19313, 19407, 19495, 19583])

    def test_redirect_keeps_bias_and_clamp_separate(self):
        levels = (((0,), (0,)), ((), (0,)), ((), ()))
        self.mdf.write_bytes(fixture(last_levels=levels, last_buffer="Mask"))
        for version in VERSIONS:
            self.member = self.member.with_suffix("." + str(version))
            self.family = self.family.with_suffix("." + str(version))
            self.family.write_bytes(family((MASTER, MASTER, MASTER)))
            self.member.write_bytes(master(shader("bias_redirect")))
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
                self.assertTrue(texture["non_uniform"])
                self.assertEqual(texture["space"], 3)
                op, = texture["operations"]
                self.check_bias(op, [-0.25, 0.5], [-8, 7], -0.5, 32, space=4, register=2)

    def test_indexed_sampler_and_dynamic_operands(self):
        trace = self.trace(shader("bias_dynamic"))
        x, image, index, clamp = trace["word_reads"]
        self.assertEqual([w["byte_offset"] for w in (x, image, index, clamp)], [16, 20, 24, 28])
        texture, = image["bound_arrays"]
        self.assertFalse(texture["non_uniform"])
        op, = texture["operations"]
        self.check_bias(op, [None, 0.5], [-1, 2], None, dynamic_clamp=True, space=5, register=None)
        s = op["sampler"]
        self.assertEqual((s["lower"], s["upper"], s["non_uniform"]), (4, 7, True))
        self.assertEqual((s["word_byte_offset"], s["extract_bit"]), (24, index["extract_bit"]))
        self.assertLess(s["extract_bit"], s["index_add_bit"])
        self.assertLess(s["index_add_bit"], s["create_bit"])
        base = trace["payload_offset"] * 8
        source = dict(word_byte_offset=16, extract_bit=x["extract_bit"], bitcast_bit=base + 19533)
        self.assertEqual(op["material_inputs"], [
            dict(operand="coordinate", component=0, **source),
            dict(operand="bias", **source),
            dict(operand="clamp", word_byte_offset=28, extract_bit=clamp["extract_bit"], bitcast_bit=base + 19513),
        ])

    def test_bias_and_clamp_sources_are_independent(self):
        # Relative IDs 7 and 8 select two material words, 19 is undef and 20 is 0.5.
        words = {7: 16, 8: 28}
        dynamic = shader("bias_dynamic")
        for bias in (7, 8, 19, 20):
            for clamp in (7, 8, 19, 20):
                with self.subTest(bias=bias, clamp=clamp):
                    code = field(field(dynamic, 20147, 6, 7, bias), 20153, 6, 8, clamp)
                    ops = self.trace(code)["word_reads"][1]["bound_arrays"][0]["operations"]
                    if bias == 19:
                        self.assertEqual(ops, [])
                        continue
                    op, = ops
                    self.check_bias(op, [None, 0.5], [-1, 2], 0.5 if bias == 20 else None,
                                    0.5 if clamp == 20 else None, dynamic_clamp=clamp in words,
                                    space=5, register=None)
                    sources = [(i["operand"], i["word_byte_offset"]) for i in op["material_inputs"]]
                    expected = [("coordinate", 16)]
                    if bias in words:
                        expected.append(("bias", words[bias]))
                    if clamp in words:
                        expected.append(("clamp", words[clamp]))
                    self.assertEqual(sources, expected)

    def test_unattributed_operands(self):
        # Use the row calculation as the source, then omit both spatial offsets.
        code = field(shader("bias_dynamic"), 20153, 6, 8, 7)
        code = field(code, 19537, 6, 5, 8)
        code = field(field(code, 20111, 6, 32, 37), 20123, 6, 55, 37)
        op, = self.trace(code)["word_reads"][1]["bound_arrays"][0]["operations"]
        self.check_bias(op, [None, 0.5], [], None, dynamic_clamp=True, space=5, register=None)
        self.assertNotIn("material_inputs", op)

    def test_mixed_calls_zero_bias_and_explicit_zero_clamp(self):
        word, = self.trace(shader("bias_pair"))["word_reads"]
        # The call on an unrelated fixed texture must be excluded.
        first, sample, level, last = word["bound_arrays"][0]["operations"]
        self.check_bias(first, [0, 0], [0, 0], 0, 0, register=2)
        self.assertEqual((sample["kind"], sample["clamp_present"]), ("sample", False))
        self.assertEqual((level["kind"], level["lod"]), ("sampleLevel", 2))
        for op in (sample, level):
            self.assertTrue({"bias", "bias_bits"}.isdisjoint(op))
        self.check_bias(last, [1, 0], [0, 0], 3, space=4, register=2)
        self.assertEqual(first["sampler"], level["sampler"])
        self.assertEqual(last["sampler"], sample["sampler"])
        self.assertLess(first["bit_offset"], sample["bit_offset"])
        self.assertLess(sample["bit_offset"], level["bit_offset"])
        self.assertLess(level["bit_offset"], last["bit_offset"])
        # An undefined bias invalidates only the first attributed call.
        word, = self.trace(field(shader("bias_pair"), 21857, 6, 29, 16))["word_reads"]
        self.assertEqual(word["bound_arrays"][0]["operations"], [sample, level, last])

    def test_heap_texture_and_upper_endpoint(self):
        word, = self.trace(shader("bias_heap"))["word_reads"]
        size, load, op = word["handles"][0]["operations"]
        self.assertEqual((size["kind"], load["kind"]), ("getDimensions", "textureLoad"))
        self.assertEqual(set(size), {"kind", "bit_offset"})
        self.assertEqual(set(load), set(size))
        maximum, = struct.unpack("<f", struct.pack("<I", 0x417fd70a))
        self.check_bias(op, [0, 0], [0, 0], maximum, space=5, register=6)
        self.assertEqual((op["sampler"]["lower"], op["sampler"]["upper"]), (4, 7))

    def test_spatial_offsets_slices_cube_and_lower_endpoint(self):
        word, = self.trace(shader("bias_shapes"))["word_reads"]
        cases = [(1, [0.25], [4], -16, 0.5), (5, [0.5, 2], [-1], 1, None),
                 (6, [0, 1, 2], [2, 3], 2, None), (3, [1, 2, 3], [3, 2, 1], 3, 2),
                 (4, [0, 1, 0], [], -0.5, None)]
        self.assertEqual(len(word["bound_arrays"]), len(cases))
        for texture, (kind, coords, offsets, bias, clamp) in zip(word["bound_arrays"], cases):
            self.assertEqual(texture["srv_type"], kind)
            op, = texture["operations"]
            self.check_bias(op, coords, offsets, bias, clamp)

    def test_binary32_bias_limits_do_not_apply_to_clamp(self):
        # Include the next representable float outside each endpoint.
        for raw in (0xc1800001, 0x417fd70b, 0xff800000, 0x7f800000, 0xffc00042):
            with self.subTest(raw=hex(raw)):
                code = field(shader("bias_direct"), 18380, 42, vbr6(bits(-0.75)), vbr6(raw))
                word, = self.trace(code)["word_reads"]
                self.assertEqual(word["bound_arrays"][0]["operations"], [])
        code = field(shader("bias_direct"), 18380, 42, vbr6(bits(-0.75)), vbr6(0x80000000))
        op, = self.trace(code)["word_reads"][0]["bound_arrays"][0]["operations"]
        self.assertEqual((bits(op["bias"]), op["bias_bits"]), (0x80000000, 0x80000000))
        code = field(shader("bias_redirect"), 18710, 42, vbr6(bits(32)), vbr6(0xffc00042))
        op, = self.trace(code)["word_reads"][0]["bound_arrays"][0]["operations"]
        self.assertTrue(op["clamp_present"])
        self.assertEqual((op["bias"], op["clamp"], op["clamp_bits"]), (-0.5, None, 0xffc00042))

    def test_incomplete_evidence_retains_texture_without_call(self):
        direct = shader("bias_direct")
        dynamic = shader("bias_dynamic")
        for label, code in (
            ("heap sampler", shader("bias_heap_sampler")),
            ("comparison sampler", field(direct, 12361, 6, 10, 3)),
            ("sampler as texture", field(direct, 19659, 6, 2, 1)),
            ("texture as sampler", field(direct, 19665, 6, 1, 2)),
            ("missing y", field(direct, 19677, 6, 21, 13)),
            ("extra z", field(direct, 19683, 6, 13, 21)),
            ("extra offset", field(direct, 19719, 6, 30, 26)),
            ("missing x offset", field(dynamic, 20111, 6, 32, 37)),
            ("missing y offset", field(dynamic, 20123, 6, 55, 37)),
            ("offset -9", field(shader("bias_redirect"), 18482, 8, 17, 19)),
            ("offset +8", field(shader("bias_redirect"), 18482, 8, 17, 16)),
            ("undefined bias", field(direct, 19725, 6, 20, 13)),
        ):
            with self.subTest(field=label):
                words = self.trace(code)["word_reads"]
                texture, = [h for w in words for h in w.get("bound_arrays", [])]
                self.assertEqual(texture["operations"], [])

    def test_bad_intrinsic_preserves_ordinary_inspection(self):
        direct = shader("bias_direct")
        for label, code in (
            ("opcode 60", field(direct, 18258, 8, 122, 120)),
            ("opcode 62", field(direct, 18258, 8, 122, 124)),
            ("wrong call type", field(direct, 19635, 6, 16, 19)),
            ("bias type", field(direct, 19725, 6, 20, 30)),
            ("clamp type", field(direct, 19731, 6, 13, 30)),
        ):
            with self.subTest(field=label):
                self.member.write_bytes(master(code))
                self.assertNotIn("pixel_shader", self.run_cli("mmtr", *self.options)["comparison"])
                self.run_cli("mmtr", *self.options, "--trace-ps", 0, 0, status=1)


if __name__ == "__main__":
    SampleBias.cli = Path(sys.argv.pop(1)).resolve()
    unittest.main()
