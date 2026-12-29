"""Static SF6 SampleGrad operands from generated PS 6.6 programs."""
from pathlib import Path
import sys
import unittest

from sf6_dxil import TraceCase, VERSIONS, MASTER, family, field, fixture, master, shader
from sf6_sample import bits
from sf6_sample_bias import vbr6


class SampleGrad(TraceCase):
    def check_grad(self, op, coords, offsets, ddx=None, ddy=None, *, clamp=None, dynamic_clamp=False,
                   space=0, register=0):
        self.assertEqual(op["kind"], "sampleGrad")
        self.assertTrue({"lod", "lod_bits", "bias", "bias_bits"}.isdisjoint(op))
        self.assertEqual(op["coordinates"], coords)
        self.assertEqual(op["coordinate_bits"], [bits(v) for v in coords])
        self.assertEqual(op["offsets"], offsets)
        for axis, vector in (("ddx", ddx if ddx is not None else [0.25, -0.5]),
                             ("ddy", ddy if ddy is not None else [0.75, 1])):
            self.assertEqual(op[axis], vector)
            self.assertEqual(op[axis + "_bits"], [bits(v) for v in vector])
        self.assertIs(op["clamp_present"], dynamic_clamp or clamp is not None)
        self.assertEqual((op["clamp"], op["clamp_bits"]), (clamp, bits(clamp)))
        sampler = op["sampler"]
        self.assertEqual((sampler["space"], sampler["register"]), (space, register))
        self.assertEqual(sampler["properties"], [14, 0])
        self.assertLess(sampler["create_bit"], sampler["annotation_bit"])
        self.assertLess(sampler["annotation_bit"], op["bit_offset"])

    def test_direct_and_omitted_clamp(self):
        for version in VERSIONS:
            self.member.unlink(missing_ok=True)
            self.member = self.member.with_suffix("." + str(version))
            self.member.write_bytes(master(shader("grad_direct"), target=2))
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
            self.check_grad(op, [0, 0], [0, 0])
            self.assertNotIn("material_inputs", op)
            positions = [op["sampler"]["create_bit"], word["extract_bit"], texture["create_bit"],
                         texture["annotation_bit"], op["sampler"]["annotation_bit"], op["bit_offset"]]
            self.assertEqual([x - 8 * trace["payload_offset"] for x in positions],
                             [18980, 19451, 19505, 19605, 19699, 19793])

    def test_redirect_keeps_gradients_across_slot_choices(self):
        levels = (((0,), (0,)), ((), (0,)), ((), ()))
        self.mdf.write_bytes(fixture(last_levels=levels, last_buffer="Mask"))
        for version in VERSIONS:
            self.member = self.member.with_suffix("." + str(version))
            self.family = self.family.with_suffix("." + str(version))
            self.family.write_bytes(family((MASTER, MASTER, MASTER)))
            self.member.write_bytes(master(shader("grad_redirect")))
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
                self.check_grad(op, [-0.25, 0.5], [-8, 7], clamp=1.5, space=4, register=2)

    def test_dynamic_components_and_indexed_sampler(self):
        trace = self.trace(shader("grad_dynamic"))
        x, image, index, w = trace["word_reads"]
        self.assertEqual([a["byte_offset"] for a in (x, image, index, w)], [16, 20, 24, 28])
        texture, = image["bound_arrays"]
        self.assertFalse(texture["non_uniform"])
        op, = texture["operations"]
        self.check_grad(op, [None, 0.5], [-1, 2], [None, None], [None, None],
                        dynamic_clamp=True, space=5, register=None)
        s = op["sampler"]
        self.assertEqual((s["lower"], s["upper"], s["non_uniform"]), (4, 7, True))
        self.assertEqual((s["word_byte_offset"], s["extract_bit"]), (24, index["extract_bit"]))
        self.assertLess(s["extract_bit"], s["index_add_bit"])
        self.assertLess(s["index_add_bit"], s["create_bit"])
        base = trace["payload_offset"] * 8
        a = dict(word_byte_offset=16, extract_bit=x["extract_bit"], bitcast_bit=base + 19609)
        b = dict(word_byte_offset=28, extract_bit=w["extract_bit"], bitcast_bit=base + 19629)
        # ddy[1] is x + 1, so it has no direct source.
        self.assertEqual(op["material_inputs"], [
            dict(operand="coordinate", component=0, **a),
            dict(operand="ddx", component=0, **a), dict(operand="ddx", component=1, **b),
            dict(operand="ddy", component=0, **b), dict(operand="clamp", **a),
        ])

    def test_material_links_follow_each_component(self):
        # The two dynamic axes can share a source or mix direct and literal components.
        code = field(shader("grad_dynamic"), 20270, 6, 9, 28)
        code = field(code, 20294, 6, 7, 8)
        code = field(code, 20306, 6, 9, 20)
        # Both integer offsets are optional together.
        code = field(field(code, 20234, 6, 34, 39), 20246, 6, 57, 39)
        op, = self.trace(code)["word_reads"][1]["bound_arrays"][0]["operations"]
        self.check_grad(op, [None, 0.5], [], [0.5, None], [None, None], space=5, register=None)
        self.assertEqual([(i["operand"], i["component"], i["word_byte_offset"]) for i in op["material_inputs"]],
                         [("coordinate", 0, 16), ("ddx", 1, 28), ("ddy", 0, 28), ("ddy", 1, 28)])

    def test_slices_volume_and_cube(self):
        word, = self.trace(shader("grad_shapes"))["word_reads"]
        cases = [(1, [0.25], [4], [1], [-2], 0.5), (5, [0.5, 2], [-1], [3], [4], None),
                 (6, [0, 1, 2], [2, 3], [0.25, -0.5], [0.75, 1], None),
                 (3, [1, 2, 3], [3, 2, 1], [1, 2, 3], [4, 5, 6], 2),
                 (4, [0, 1, 0], [], [-1, 0, 1], [0, -2, 3], None)]
        self.assertEqual(len(word["bound_arrays"]), len(cases))
        for texture, (kind, coords, offsets, ddx, ddy, clamp) in zip(word["bound_arrays"], cases):
            self.assertEqual(texture["srv_type"], kind)
            op, = texture["operations"]
            self.check_grad(op, coords, offsets, ddx, ddy, clamp=clamp)

    def test_heap_texture_fixed_sampler_array(self):
        word, = self.trace(shader("grad_heap"))["word_reads"]
        size, load, op = word["handles"][0]["operations"]
        self.assertEqual((size["kind"], load["kind"]), ("getDimensions", "textureLoad"))
        self.assertEqual(set(size), {"kind", "bit_offset"})
        self.assertEqual(set(load), set(size))
        self.check_grad(op, [0, 0], [0, 0], space=5, register=6)
        self.assertEqual((op["sampler"]["lower"], op["sampler"]["upper"]), (4, 7))

    def test_mixed_calls_zero_clamp_and_zero_gradients(self):
        word, = self.trace(shader("grad_pair"))["word_reads"]
        # The fixed texture also has a gradient call but does not use this material word.
        ops = word["bound_arrays"][0]["operations"]
        first, sample, bias, level, last = ops
        self.check_grad(first, [0, 0], [0, 0], clamp=0, register=2)
        self.assertEqual((sample["kind"], bias["kind"], level["kind"]), ("sample", "sampleBias", "sampleLevel"))
        for op in (sample, bias, level):
            self.assertTrue({"ddx", "ddx_bits", "ddy", "ddy_bits"}.isdisjoint(op))
        self.check_grad(last, [1, 0], [0, 0], [0, 0], [0, 0], space=4, register=2)
        self.assertEqual(first["sampler"], level["sampler"])
        self.assertEqual(last["sampler"], sample["sampler"])
        self.assertTrue(all(a["bit_offset"] < b["bit_offset"] for a, b in zip(ops, ops[1:])))
        # A missing X component invalidates just the first gradient call.
        word, = self.trace(field(shader("grad_pair"), 22399, 6, 30, 16))["word_reads"]
        self.assertEqual(word["bound_arrays"][0]["operations"], ops[1:])

    def test_binary32_gradient_bits(self):
        for raw in (0x80000000, 0xff800000, 0xffc00042):
            code = field(shader("grad_direct"), 18464, 42, vbr6(bits(-0.5)), vbr6(raw))
            op, = self.trace(code)["word_reads"][0]["bound_arrays"][0]["operations"]
            self.assertEqual(op["ddx_bits"], [bits(0.25), raw])
            self.assertEqual(op["ddy_bits"], [bits(0.75), bits(1)])
            if raw == 0x80000000:
                self.assertEqual(bits(op["ddx"][1]), raw)
            else:
                self.assertIsNone(op["ddx"][1])

    def test_both_gradient_vectors_require_exactly_the_spatial_components(self):
        direct = shader("grad_direct")
        for label, pos, before, after in (
            ("missing ddx.x", 19941, 23, 13), ("missing ddx.y", 19947, 22, 13),
            ("extra ddx.z", 19953, 13, 24), ("missing ddy.x", 19959, 21, 13),
            ("missing ddy.y", 19965, 20, 13), ("extra ddy.z", 19971, 13, 24),
        ):
            with self.subTest(field=label):
                word, = self.trace(field(direct, pos, 6, before, after))["word_reads"]
                self.assertEqual(word["bound_arrays"][0]["operations"], [])
        shapes = shader("grad_shapes")
        word, = self.trace(shapes)["word_reads"]
        for index, pos, before, after in (
            (2, 27737, 35, 61),  # A 2D array slice has no gradient.
            (3, 28569, 72, 48),  # A 3D texture needs ddx.z.
            (4, 29437, 85, 61),  # A cube needs ddy.z even without offsets.
        ):
            with self.subTest(index=index):
                expected = list(word["bound_arrays"])
                expected[index] = dict(expected[index], operations=[])
                changed, = self.trace(field(shapes, pos, 12, vbr6(before), vbr6(after)))["word_reads"]
                self.assertEqual(changed["bound_arrays"], expected)

    def test_incomplete_binding_or_shape_keeps_the_texture(self):
        direct = shader("grad_direct")
        for label, code in (
            ("heap sampler", shader("grad_heap_sampler")),
            ("comparison sampler", field(direct, 12393, 6, 10, 3)),
            ("sampler as texture", field(direct, 19869, 6, 2, 1)),
            ("texture as sampler", field(direct, 19875, 6, 1, 2)),
            ("missing y", field(direct, 19887, 6, 24, 13)),
            ("extra z", field(direct, 19893, 6, 13, 24)),
            ("missing x offset", field(direct, 19905, 12, vbr6(56), vbr6(33))),
            ("missing y offset", field(direct, 19917, 12, vbr6(56), vbr6(33))),
            ("extra z offset", field(direct, 19929, 12, vbr6(33), vbr6(56))),
            ("offset -9", field(shader("grad_redirect"), 18514, 8, 17, 19)),
            ("offset +8", field(shader("grad_redirect"), 18514, 8, 17, 16)),
        ):
            with self.subTest(field=label):
                texture, = [h for w in self.trace(code)["word_reads"] for h in w.get("bound_arrays", [])]
                self.assertEqual(texture["operations"], [])

    def test_bad_intrinsic_preserves_ordinary_inspection(self):
        direct = shader("grad_direct")
        for label, pos, width, before, after in (
            ("opcode 60", 18290, 8, 126, 120), ("opcode 61", 18290, 8, 126, 122),
            ("opcode 62", 18290, 8, 126, 124), ("wrong call type", 19845, 6, 16, 19),
            ("ddx type", 19941, 6, 23, 29), ("ddy type", 19959, 6, 21, 29),
            ("clamp type", 19977, 6, 13, 29),
        ):
            with self.subTest(field=label):
                self.member.write_bytes(master(field(direct, pos, width, before, after)))
                self.assertNotIn("pixel_shader", self.run_cli("mmtr", *self.options)["comparison"])
                self.run_cli("mmtr", *self.options, "--trace-ps", 0, 0, status=1)


if __name__ == "__main__":
    SampleGrad.cli = Path(sys.argv.pop(1)).resolve()
    unittest.main()
