"""Static SF6 texture gathers, channel selection and comparison operands."""
from pathlib import Path
import sys
import unittest

from sf6_dxil import TraceCase, VERSIONS, MASTER, family, field, fixture, master, shader
from sf6_sample import bits
from sf6_sample_bias import vbr6


class Gather(TraceCase):
    def check_gather(self, op, channel, coords, offsets, reference=..., *, space=0, register=0,
                     material_inputs=(), offset_inputs=()):
        # A dynamic comparison reference (None) is distinct from no reference.
        compare = reference is not ...
        keys = {"kind", "bit_offset", "sampler", "coordinates", "coordinate_bits", "offsets", "channel"}
        if compare:
            keys.update(("compare_value", "compare_value_bits"))
            self.assertEqual((op["compare_value"], op["compare_value_bits"]), (reference, bits(reference)))
        for key, sources in (("material_inputs", material_inputs), ("offset_inputs", offset_inputs)):
            if sources:
                keys.add(key)
                self.assertEqual(op[key], list(sources))
        self.assertEqual(set(op), keys)
        self.assertEqual(op["kind"], "textureGatherCmp" if compare else "textureGather")
        self.assertIs(type(op["channel"]), int)
        self.assertEqual(op["channel"], channel)
        self.assertEqual(op["coordinates"], coords)
        self.assertEqual(op["coordinate_bits"], [bits(v) for v in coords])
        self.assertEqual(op["offsets"], offsets)
        self.assertTrue(all(v is None or type(v) is int for v in op["offsets"]))
        sampler = op["sampler"]
        self.assertEqual((sampler["space"], sampler["register"]), (space, register))
        self.assertEqual(sampler["properties"], [32782 if compare else 14, 0])
        self.assertLess(sampler["create_bit"], sampler["annotation_bit"])
        self.assertLess(sampler["annotation_bit"], op["bit_offset"])

    def operations(self, code):
        texture, = [t for w in self.trace(code)["word_reads"] for t in w.get("bound_arrays", [])]
        return texture["operations"]

    def test_direct_and_bit_coordinates(self):
        for version in VERSIONS:
            self.member.unlink(missing_ok=True)
            self.member = self.member.with_suffix("." + str(version))
            self.member.write_bytes(master(shader("gather_direct"), target=2))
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
            self.check_gather(op, 0, [0, 0], [0, 0])
            positions = [op["sampler"]["create_bit"], word["extract_bit"], texture["create_bit"],
                         texture["annotation_bit"], op["sampler"]["annotation_bit"], op["bit_offset"]]
            self.assertEqual([x - 8 * trace["payload_offset"] for x in positions],
                             [18724, 19195, 19249, 19343, 19431, 19519])

    def test_redirect_with_texture_buffer_or_no_slot(self):
        levels = (((0,), (0,)), ((), (0,)), ((), ()))
        self.mdf.write_bytes(fixture(last_levels=levels, last_buffer="Mask"))
        for version in VERSIONS:
            self.member = self.member.with_suffix("." + str(version))
            self.family = self.family.with_suffix("." + str(version))
            self.family.write_bytes(family((MASTER, MASTER, MASTER)))
            self.member.write_bytes(master(shader("gather_redirect")))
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
                self.check_gather(op, 1, [-0.25, 0.5], [-20, 63], 0.25, space=4, register=2)

    def test_distinct_float_and_integer_material_inputs(self):
        code = shader("gather_dynamic")
        trace = self.trace(code)
        x, image, index, w = trace["word_reads"]
        self.assertEqual([v["byte_offset"] for v in (x, image, index, w)], [16, 20, 24, 28])
        texture, = image["bound_arrays"]
        first, second = texture["operations"]
        s = first["sampler"]
        self.assertEqual(s, second["sampler"])
        self.assertEqual((s["lower"], s["upper"], s["non_uniform"]), (4, 7, True))
        self.assertEqual((s["word_byte_offset"], s["extract_bit"]), (24, index["extract_bit"]))
        self.assertLess(s["extract_bit"], s["index_add_bit"])
        self.assertLess(s["index_add_bit"], s["create_bit"])
        base = 8 * trace["payload_offset"]
        a = dict(word_byte_offset=16, extract_bit=x["extract_bit"])
        b = dict(word_byte_offset=28, extract_bit=w["extract_bit"])
        ref = dict(operand="compare_value", bitcast_bit=base + 19725, **b)
        self.check_gather(first, 2, [None, 0.5], [None, None], None, space=5, register=None,
                          material_inputs=[dict(operand="coordinate", component=0, bitcast_bit=base + 19705, **a), ref],
                          offset_inputs=[dict(component=0, **a), dict(component=1, **b)])
        # The second offset pair starts with r.x + 1. Only a bare word has a direct source.
        self.check_gather(second, 3, [None, None], [None, -9], None, space=5, register=None,
                          material_inputs=[dict(ref, operand="coordinate", component=0), ref])
        # Making the first reference undef removes just the first gather.
        self.assertEqual(self.operations(field(code, 20327, 6, 7, 19)), [second])
        changed = self.operations(field(code, 20652, 6, 14, 1))
        self.assertEqual(changed, [first, dict(second, material_inputs=second["material_inputs"][:1])])

    def test_numeric_conversions_are_dynamic_offsets(self):
        x, image, w = self.trace(shader("gather_converted"))["word_reads"]
        self.assertEqual([v["byte_offset"] for v in (x, image, w)], [16, 20, 28])
        texture, = image["bound_arrays"]
        op, = texture["operations"]
        self.check_gather(op, 1, [0, 1], [None, None])

    def test_four_offset_lowering_and_signed_limits(self):
        word, = self.trace(shader("gather_multi"))["word_reads"]
        texture, = word["bound_arrays"]
        ops = texture["operations"]
        self.assertEqual(len(ops), 4)
        self.assertTrue(all(a["bit_offset"] < b["bit_offset"] for a, b in zip(ops, ops[1:])))
        for op, offsets in zip(ops, ([-1, 2], [-2147483648, 2147483647], [-5, 6])):
            self.check_gather(op, 0, [0.5, 0.25], offsets)
        self.check_gather(ops[-1], 0, [0.5, 0.25], [7, None],
                          offset_inputs=[dict(component=1, word_byte_offset=20, extract_bit=word["extract_bit"])])

    def test_integer_overloads_and_channel_selection(self):
        word, = self.trace(shader("gather_integer"))["word_reads"]
        signed, unsigned = word["bound_arrays"]
        # Both signed scalar and unsigned vector textures use ResRet.i32.
        # A channel literal is independent of the declared component count.
        self.assertEqual(signed["properties"], [2, 260])
        self.assertEqual(unsigned["properties"], [2, 517])
        for texture, channel, reference in ((signed, 3, 0.5), (unsigned, 1, -0.25)):
            ordinary, cmp = texture["operations"]
            self.check_gather(ordinary, channel, [1, 0], [0, 0])
            self.check_gather(cmp, channel - 1, [0, 1], [0, 0], reference, space=4)

    def test_slice_and_cube(self):
        code = shader("gather_shapes")
        word, = self.trace(code)["word_reads"]
        slices, cube = word["bound_arrays"]
        self.assertEqual((slices["srv_type"], cube["srv_type"]), (6, 4))
        ordinary, cmp = slices["operations"]
        self.check_gather(ordinary, 1, [0, 1, 2], [3, 4])
        self.check_gather(cmp, 2, [1, 0, 2], [5, -6], 1, space=4)
        ordinary, cmp = cube["operations"]
        self.check_gather(ordinary, 3, [0, 1, 0], [])
        self.check_gather(cmp, 0, [1, 0, 0], [], -1, space=4)
        # Give the ordinary cube call a comparison sampler or an explicit (0, 0) offset.
        pair = field(field(code, 23267, 12, vbr6(60), vbr6(85)), 23279, 12, vbr6(60), vbr6(85))
        for bad in (field(code, 23213, 6, 1, 14), pair):
            modified, = self.trace(bad)["word_reads"]
            self.assertEqual(modified["bound_arrays"], [slices, dict(cube, operations=[cmp])])

    def test_heap_component_and_shape_checks(self):
        code = shader("gather_heap")
        handle, = self.trace(code)["word_reads"][0]["handles"]
        size, load, op = handle["operations"]
        self.assertEqual((size["kind"], load["kind"]), ("getDimensions", "textureLoad"))
        self.assertEqual(set(size), {"kind", "bit_offset"})
        self.assertEqual(set(load), set(size))
        self.check_gather(op, 3, [0, 0], [0, 0], -0.5, space=5, register=6)
        self.assertEqual((op["sampler"]["lower"], op["sampler"]["upper"]), (4, 7))
        # Change only the heap texture annotation from float4 to uint4.
        integer, = self.trace(field(code, 17978, 8, 146, 138))["word_reads"][0]["handles"]
        self.assertEqual(integer["properties"], [2, 1029])
        self.assertEqual(integer["operations"], [size])
        # A 1D array can use these same two coordinates and omitted offsets.
        # It supports the load and size query but has no gather in this profile.
        absent = field(field(code, 20009, 12, vbr6(64), vbr6(47)), 20021, 12, vbr6(64), vbr6(47))
        image, = self.trace(absent)["word_reads"][0]["handles"]
        self.assertEqual(image["operations"], [size, load, dict(op, offsets=[])])
        lines, = self.trace(field(absent, 17966, 8, 4, 12))["word_reads"][0]["handles"]
        self.assertEqual(lines["srv_type"], 5)
        self.assertEqual(lines["operations"], [size, load])

    def test_mixed_calls_and_shared_register(self):
        code = shader("gather_pair")
        ops = self.operations(code)
        # Ignore the fixed texture. The sampler types occupy s0 in different spaces.
        first, cmp, zero, last, ref = ops
        self.assertTrue(all(a["bit_offset"] < b["bit_offset"] for a, b in zip(ops, ops[1:])))
        self.check_gather(first, 2, [0, 0], [-1, 2])
        self.check_gather(cmp, 1, [0, 0], [0, 0], 0, space=4)
        self.check_gather(last, 3, [1, 0], [0, 0])
        self.check_gather(ref, 0, [1, 0], [0, 0], 32, space=4)
        self.assertEqual(first["sampler"], last["sampler"])
        self.assertEqual(cmp["sampler"], ref["sampler"])
        expected = dict(cmp, kind="sampleCmpLevelZero", bit_offset=zero["bit_offset"])
        del expected["channel"]
        self.assertEqual(zero, expected)
        # A comparison gather given the ordinary sampler loses just its own attribution.
        self.assertEqual(self.operations(field(code, 22653, 6, 1, 17)), ops[:1] + ops[2:])

    def test_missing_and_partial_offsets(self):
        code = shader("gather_pair")
        ops = self.operations(code)
        # Relative ID 39 is i32 undef at the first gather.
        x = field(code, 21837, 6, 34, 39)
        y = field(code, 21849, 6, 60, 39)
        for bad in (x, y):
            self.assertEqual(self.operations(bad), ops[1:])
        absent = field(x, 21849, 6, 60, 39)
        self.assertEqual(self.operations(absent), [dict(ops[0], offsets=[]), *ops[1:]])

    def test_channel_is_required_and_constant(self):
        code = shader("gather_pair")
        ops = self.operations(code)
        # Replace the channel with -1, 4, undef or the material word itself.
        for index, bit, before, replacements in (
            (0, 21861, 60, (34, 59, 39)),
            (1, 22719, 84, (50, 75, 55)),
            (3, 23461, 89, (36,)),
            (4, 23865, 105, (45,)),
        ):
            for after in replacements:
                with self.subTest(call=index, relative_id=after):
                    bad = field(code, bit, 12, vbr6(before), vbr6(after))
                    self.assertEqual(self.operations(bad), ops[:index] + ops[index + 1:])

    def test_sampler_type_mode_and_properties(self):
        code = shader("gather_pair")
        ops = self.operations(code)
        ordinary = [ops[0], ops[3]]
        comparison = ops[1:3] + ops[-1:]
        # Change the comparison sampler's undef constant and metadata to SamplerState*.
        wrong_type = field(field(code, 12083, 6, 40, 38), 13462, 6, 40, 38)
        self.assertEqual(self.operations(wrong_type), ordinary)
        for label, pos, before, after, kept in (
            ("ordinary mode", 13435, 10, 3, comparison),
            ("comparison mode", 13558, 3, 10, ordinary),
            ("ordinary annotation", 20270, 42, 44, comparison),
            ("comparison annotation", 20304, 44, 42, ordinary),
            ("nonzero second property", 20316, 12, 17, ordinary),
        ):
            with self.subTest(field=label):
                self.assertEqual(self.operations(field(code, pos, 6, before, after)), kept)

    def test_binary32_reference_bits(self):
        code = shader("gather_pair")
        for raw in (0x80000000, 0xff800000, 0xffc00042):
            op = self.operations(field(code, 20140, 42, vbr6(bits(32)), vbr6(raw)))[-1]
            self.assertEqual(op["kind"], "textureGatherCmp")
            self.assertEqual(op["compare_value_bits"], raw)
            if raw == 0x80000000:
                self.assertEqual(bits(op["compare_value"]), raw)
            else:
                self.assertIsNone(op["compare_value"])

    def test_unsupported_shape_or_incomplete_binding(self):
        word, = self.trace(shader("gather_cube_array"))["word_reads"]
        self.assertEqual(word["byte_offset"], 20)
        self.assertFalse(word.get("bound_arrays"))
        self.assertFalse(word["handles"])
        direct = shader("gather_direct")
        for label, code in (
            ("heap samplers", shader("gather_heap_sampler")),
            ("sampler metadata space", field(direct, 12311, 6, 10, 3)),
            ("sampler binding space", field(direct, 18532, 6, 10, 7)),
            ("sampler as texture", field(direct, 19595, 6, 2, 1)),
            ("texture as sampler", field(direct, 19601, 6, 1, 2)),
            ("missing y", field(direct, 19613, 6, 13, 20)),
            ("extra z", field(direct, 19619, 6, 20, 13)),
        ):
            with self.subTest(field=label):
                self.assertEqual(self.operations(code), [])

    def test_invalid_trace_preserves_ordinary_inspection(self):
        direct = shader("gather_direct")
        pair = shader("gather_pair")
        integer = shader("gather_integer")
        cast = shader("gather_converted")
        # Opcodes 65 and 74 share a function type. The name and opcode must agree.
        for label, code in (
            ("Gather uses 74", field(direct, 18258, 8, 146, 148)),
            ("GatherCmp uses 65", field(pair, 19846, 8, 148, 130)),
            ("SampleCmpLevelZero uses 74", field(pair, 19958, 8, 130, 148)),
            ("integer GatherCmp uses 73", field(integer, 20234, 8, 148, 146)),
            ("declared channel type", field(direct, 6372, 6, 3, 7)),
            ("declared reference type", field(integer, 6684, 6, 7, 3)),
            ("declared return type", field(direct, 6312, 6, 15, 10)),
            ("float channel", field(pair, 22719, 12, vbr6(84), vbr6(42))),
            ("integer reference", field(pair, 23877, 12, vbr6(65), vbr6(105))),
            ("forward reference", field(direct, 19607, 6, 13, 0)),
            ("integer source for fptosi", field(cast, 19367, 6, 1, 4)),
            ("float destination for fptoui", field(cast, 19413, 6, 3, 7)),
            ("unsupported conversion", field(cast, 19379, 4, 4, 5)),
        ):
            with self.subTest(field=label):
                self.member.write_bytes(master(code))
                self.assertNotIn("pixel_shader", self.run_cli("mmtr", *self.options)["comparison"])
                self.run_cli("mmtr", *self.options, "--trace-ps", 0, 0, status=1)


if __name__ == "__main__":
    Gather.cli = Path(sys.argv.pop(1)).resolve()
    unittest.main()
