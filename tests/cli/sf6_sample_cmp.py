"""Static SF6 SampleCmp operands and comparison sampler identity."""
from pathlib import Path
import sys
import unittest

from sf6_dxil import TraceCase, VERSIONS, MASTER, family, field, fixture, master, shader
from sf6_sample import bits
from sf6_sample_bias import vbr6


class SampleCmp(TraceCase):
    def check_cmp(self, op, coords, offsets, reference, clamp=None, *, dynamic_clamp=False, space=0, register=0):
        self.assertEqual(op["kind"], "sampleCmp")
        self.assertTrue({"lod", "lod_bits", "bias", "bias_bits", "ddx", "ddy", "ddx_bits", "ddy_bits"}.isdisjoint(op))
        self.assertEqual(op["coordinates"], coords)
        self.assertEqual(op["coordinate_bits"], [bits(v) for v in coords])
        self.assertEqual(op["offsets"], offsets)
        self.assertEqual((op["compare_value"], op["compare_value_bits"]), (reference, bits(reference)))
        self.assertIs(op["clamp_present"], dynamic_clamp or clamp is not None)
        self.assertEqual((op["clamp"], op["clamp_bits"]), (clamp, bits(clamp)))
        sampler = op["sampler"]
        self.assertEqual((sampler["space"], sampler["register"]), (space, register))
        self.assertEqual(sampler["properties"], [32782, 0])
        self.assertLess(sampler["create_bit"], sampler["annotation_bit"])
        self.assertLess(sampler["annotation_bit"], op["bit_offset"])

    def test_direct_and_omitted_clamp(self):
        for version in VERSIONS:
            self.member.unlink(missing_ok=True)
            self.member = self.member.with_suffix("." + str(version))
            self.member.write_bytes(master(shader("cmp_direct"), target=2))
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
            self.check_cmp(op, [0, 0], [0, 0], 0.375)
            self.assertNotIn("material_inputs", op)
            positions = [op["sampler"]["create_bit"], word["extract_bit"], texture["create_bit"],
                         texture["annotation_bit"], op["sampler"]["annotation_bit"], op["bit_offset"]]
            self.assertEqual([x - 8 * trace["payload_offset"] for x in positions],
                             [18532, 19003, 19057, 19151, 19239, 19327])

    def test_redirect_keeps_comparison_across_slot_choices(self):
        levels = (((0,), (0,)), ((), (0,)), ((), ()))
        self.mdf.write_bytes(fixture(last_levels=levels, last_buffer="Mask"))
        for version in VERSIONS:
            self.member = self.member.with_suffix("." + str(version))
            self.family = self.family.with_suffix("." + str(version))
            self.family.write_bytes(family((MASTER, MASTER, MASTER)))
            self.member.write_bytes(master(shader("cmp_redirect")))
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
                self.check_cmp(op, [-0.25, 0.5], [-8, 7], 0.25, clamp=1.5, space=4, register=2)

    def test_dynamic_reference_and_indexed_sampler(self):
        trace = self.trace(shader("cmp_dynamic"))
        x, image, index, w = trace["word_reads"]
        self.assertEqual([a["byte_offset"] for a in (x, image, index, w)], [16, 20, 24, 28])
        texture, = image["bound_arrays"]
        self.assertFalse(texture["non_uniform"])
        op, = texture["operations"]
        self.check_cmp(op, [None, 0.5], [-1, 2], None, dynamic_clamp=True, space=5, register=None)
        s = op["sampler"]
        self.assertEqual((s["lower"], s["upper"], s["non_uniform"]), (4, 7, True))
        self.assertEqual((s["word_byte_offset"], s["extract_bit"]), (24, index["extract_bit"]))
        self.assertLess(s["extract_bit"], s["index_add_bit"])
        self.assertLess(s["index_add_bit"], s["create_bit"])
        base = trace["payload_offset"] * 8
        a = dict(word_byte_offset=16, extract_bit=x["extract_bit"], bitcast_bit=base + 19289)
        b = dict(word_byte_offset=28, extract_bit=w["extract_bit"], bitcast_bit=base + 19309)
        self.assertEqual(op["material_inputs"], [
            dict(operand="coordinate", component=0, **a),
            dict(operand="compare_value", **b), dict(operand="clamp", **a),
        ])
        # All three operands can come from the same material word.
        code = field(shader("cmp_dynamic"), 19923, 6, 7, 8)
        updated, = self.trace(code)["word_reads"][1]["bound_arrays"][0]["operations"]
        expected = list(op["material_inputs"])
        expected[1] = dict(operand="compare_value", **a)
        self.assertEqual(updated, dict(op, material_inputs=expected))

    def test_slices_and_cube(self):
        word, = self.trace(shader("cmp_shapes"))["word_reads"]
        cases = [(1, [0.25], [4], 0.5, 0.75), (5, [0.5, 2], [-1], 1, None),
                 (6, [0, 1, 2], [2, 3], -1, None), (4, [0, 1, 0], [], 2, None)]
        self.assertEqual(len(word["bound_arrays"]), len(cases))
        for texture, (kind, coords, offsets, ref, clamp) in zip(word["bound_arrays"], cases):
            self.assertEqual(texture["srv_type"], kind)
            op, = texture["operations"]
            self.check_cmp(op, coords, offsets, ref, clamp)

    def test_heap_texture_fixed_sampler_array(self):
        word, = self.trace(shader("cmp_heap"))["word_reads"]
        size, load, op = word["handles"][0]["operations"]
        self.assertEqual((size["kind"], load["kind"]), ("getDimensions", "textureLoad"))
        self.assertEqual(set(size), {"kind", "bit_offset"})
        self.assertEqual(set(load), set(size))
        self.check_cmp(op, [0, 0], [0, 0], -0.5, space=5, register=6)
        self.assertEqual((op["sampler"]["lower"], op["sampler"]["upper"]), (4, 7))

    def test_three_coordinates_do_not_allow_volume_comparison(self):
        code = shader("cmp_cube_heap")
        cube, = self.trace(code)["word_reads"][0]["handles"]
        self.assertEqual(cube["srv_type"], 4)
        op, = cube["operations"]
        self.check_cmp(op, [0, 1, 0], [], 0.25)
        # Replacing the annotated TextureCube kind with Texture3D keeps all three coordinates.
        volume, = self.trace(field(code, 17366, 6, 26, 28))["word_reads"][0]["handles"]
        self.assertEqual(volume["srv_type"], 3)
        self.assertEqual(volume["operations"], [])

    def pair(self, code):
        word, = self.trace(code)["word_reads"]
        return word["bound_arrays"][0]["operations"]

    def test_mixed_calls_and_shared_register_number(self):
        code = shader("cmp_pair")
        ops = self.pair(code)
        # The unrelated fixed texture also has a comparison call.
        self.assertEqual([op["kind"] for op in ops],
                         ["sampleCmp", "sample", "sampleBias", "sampleLevel", "sampleGrad", "sampleCmp"])
        self.assertTrue(all(a["bit_offset"] < b["bit_offset"] for a, b in zip(ops, ops[1:])))
        self.check_cmp(ops[0], [0, 0], [0, 0], 0, clamp=0)
        self.check_cmp(ops[-1], [1, 0], [0, 0], 32)
        self.assertEqual(ops[0]["sampler"], ops[-1]["sampler"])
        for op in ops[1:-1]:
            self.assertTrue({"compare_value", "compare_value_bits"}.isdisjoint(op))
            sampler = op["sampler"]
            self.assertEqual((sampler["space"], sampler["register"], sampler["properties"]), (4, 0, [14, 0]))
        # Invalidate just one call by removing its reference or selecting the wrong sampler SSA value.
        self.assertEqual(self.pair(field(code, 22351, 6, 31, 15)), ops[1:])
        self.assertEqual(self.pair(field(code, 23133, 6, 4, 11)), ops[:2] + ops[3:])
        self.assertEqual(self.pair(field(code, 23892, 6, 20, 13)), ops[:-1])

    def test_sampler_type_mode_and_properties_must_agree(self):
        code = shader("cmp_pair")
        ops = self.pair(code)
        # Select the ordinary type and its matching undef in the first metadata value.
        ordinary = field(field(code, 13436, 6, 39, 41), 13448, 6, 32, 33)
        self.assertEqual(self.pair(ordinary), ops[1:-1])
        for label, pos, before, after, kept in (
            ("ordinary type", 13610, 28, 26, [ops[0], ops[-1]]),
            ("missing comparison bit", 20742, 43, 44, ops[1:-1]),
            ("unexpected comparison bit", 20776, 44, 43, [ops[0], ops[-1]]),
        ):
            with self.subTest(field=label):
                self.assertEqual(self.pair(field(code, pos, 6, before, after)), kept)

    def test_binary32_reference_bits(self):
        for raw in (0x80000000, 0xff800000, 0xffc00042):
            op = self.pair(field(shader("cmp_pair"), 20612, 42, vbr6(bits(32)), vbr6(raw)))[-1]
            self.assertEqual(op["compare_value_bits"], raw)
            if raw == 0x80000000:
                self.assertEqual(bits(op["compare_value"]), raw)
            else:
                self.assertIsNone(op["compare_value"])

    def test_optional_offsets_must_be_complete(self):
        code = shader("cmp_dynamic")
        x = field(code, 19887, 6, 32, 37)
        y = field(code, 19899, 6, 55, 37)
        for partial in (x, y):
            texture, = self.trace(partial)["word_reads"][1]["bound_arrays"]
            self.assertEqual(texture["operations"], [])
        omitted = field(x, 19899, 6, 55, 37)
        op, = self.trace(omitted)["word_reads"][1]["bound_arrays"][0]["operations"]
        self.check_cmp(op, [None, 0.5], [], None, dynamic_clamp=True, space=5, register=None)

    def test_incomplete_binding_or_shape_keeps_the_texture(self):
        direct = shader("cmp_direct")
        for label, code in (
            ("heap sampler", shader("cmp_heap_sampler")),
            ("ordinary metadata mode", field(direct, 12105, 6, 3, 10)),
            ("sampler metadata space", field(direct, 12087, 6, 10, 3)),
            ("sampler binding space", field(direct, 18344, 6, 10, 7)),
            ("sampler second property", field(direct, 18284, 6, 10, 7)),
            ("sampler as texture", field(direct, 19403, 6, 2, 1)),
            ("texture as sampler", field(direct, 19409, 6, 1, 2)),
            ("missing y", field(direct, 19421, 6, 21, 13)),
            ("extra z", field(direct, 19427, 6, 13, 21)),
            ("missing comparison", field(direct, 19469, 6, 20, 13)),
        ):
            with self.subTest(field=label):
                texture, = [h for w in self.trace(code)["word_reads"] for h in w.get("bound_arrays", [])]
                self.assertEqual(texture["operations"], [])

    def test_invalid_trace_preserves_ordinary_inspection(self):
        direct = shader("cmp_direct")
        for label, code in (
            ("opcode 65", field(direct, 18018, 8, 128, 130)),
            ("forward sampler metadata reference", field(shader("cmp_pair"), 13481, 6, 26, 28)),
            ("bias opcode with matching signature", field(shader("cmp_pair"), 23874, 6, 63, 57)),
            ("comparison type", field(direct, 19469, 6, 20, 30)),
            ("clamp type", field(direct, 19475, 6, 13, 30)),
        ):
            with self.subTest(field=label):
                self.member.write_bytes(master(code))
                self.assertNotIn("pixel_shader", self.run_cli("mmtr", *self.options)["comparison"])
                self.run_cli("mmtr", *self.options, "--trace-ps", 0, 0, status=1)


if __name__ == "__main__":
    SampleCmp.cli = Path(sys.argv.pop(1)).resolve()
    unittest.main()
