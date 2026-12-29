"""Static SF6 SampleCmpLevelZero operands and comparison sampler identity."""
from pathlib import Path
import sys
import unittest

from sf6_dxil import TraceCase, VERSIONS, MASTER, family, field, fixture, master, shader
from sf6_sample import bits
from sf6_sample_bias import vbr6


class SampleCmpLevelZero(TraceCase):
    def check_zero(self, op, coords, offsets, reference, *, space=0, register=0):
        # Mip zero is implicit. There is no separate LOD or clamp operand.
        self.assertEqual(set(op) - {"material_inputs"}, {
            "kind", "bit_offset", "sampler", "coordinates", "coordinate_bits", "offsets",
            "compare_value", "compare_value_bits",
        })
        self.assertEqual(op["kind"], "sampleCmpLevelZero")
        self.assertEqual(op["coordinates"], coords)
        self.assertEqual(op["coordinate_bits"], [bits(v) for v in coords])
        self.assertEqual(op["offsets"], offsets)
        self.assertEqual((op["compare_value"], op["compare_value_bits"]), (reference, bits(reference)))
        sampler = op["sampler"]
        self.assertEqual((sampler["space"], sampler["register"]), (space, register))
        self.assertEqual(sampler["properties"], [32782, 0])
        self.assertLess(sampler["create_bit"], sampler["annotation_bit"])
        self.assertLess(sampler["annotation_bit"], op["bit_offset"])

    def operations(self, code):
        texture, = [t for w in self.trace(code)["word_reads"] for t in w.get("bound_arrays", [])]
        return texture["operations"]

    def test_direct_and_bit_coordinates(self):
        for version in VERSIONS:
            self.member.unlink(missing_ok=True)
            self.member = self.member.with_suffix("." + str(version))
            self.member.write_bytes(master(shader("cmp_zero_direct"), target=2))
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
            self.check_zero(op, [0, 0], [0, 0], 0.375)
            self.assertNotIn("material_inputs", op)
            positions = [op["sampler"]["create_bit"], word["extract_bit"], texture["create_bit"],
                         texture["annotation_bit"], op["sampler"]["annotation_bit"], op["bit_offset"]]
            self.assertEqual([x - 8 * trace["payload_offset"] for x in positions],
                             [18564, 19035, 19089, 19183, 19271, 19359])

    def test_redirect_with_texture_buffer_or_no_slot(self):
        levels = (((0,), (0,)), ((), (0,)), ((), ()))
        self.mdf.write_bytes(fixture(last_levels=levels, last_buffer="Mask"))
        for version in VERSIONS:
            self.member = self.member.with_suffix("." + str(version))
            self.family = self.family.with_suffix("." + str(version))
            self.family.write_bytes(family((MASTER, MASTER, MASTER)))
            self.member.write_bytes(master(shader("cmp_zero_redirect")))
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
                self.check_zero(op, [-0.25, 0.5], [-8, 7], 0.25, space=4, register=2)

    def test_repeated_material_reference_and_indexed_sampler(self):
        code = shader("cmp_zero_dynamic")
        trace = self.trace(code)
        x, image, index, w = trace["word_reads"]
        self.assertEqual([v["byte_offset"] for v in (x, image, index, w)], [16, 20, 24, 28])
        texture, = image["bound_arrays"]
        self.assertFalse(texture["non_uniform"])
        first, second = texture["operations"]
        self.check_zero(first, [None, 0.5], [-1, 2], None, space=5, register=None)
        self.check_zero(second, [None, None], [0, 0], None, space=5, register=None)
        s = first["sampler"]
        self.assertEqual(s, second["sampler"])
        self.assertEqual((s["lower"], s["upper"], s["non_uniform"]), (4, 7, True))
        self.assertEqual((s["word_byte_offset"], s["extract_bit"]), (24, index["extract_bit"]))
        self.assertLess(s["extract_bit"], s["index_add_bit"])
        self.assertLess(s["index_add_bit"], s["create_bit"])
        base = 8 * trace["payload_offset"]
        a = dict(word_byte_offset=16, extract_bit=x["extract_bit"], bitcast_bit=base + 19417)
        b = dict(word_byte_offset=28, extract_bit=w["extract_bit"], bitcast_bit=base + 19437)
        for op, source in ((first, a), (second, b)):
            self.assertEqual(op["material_inputs"], [
                dict(operand="coordinate", component=0, **source), dict(operand="compare_value", **b),
            ])
        # Reuse the arithmetic result x+1 as the second reference. It has no direct word source.
        changed = self.operations(field(code, 20266, 6, 10, 1))
        self.assertEqual(changed, [first, dict(second, material_inputs=second["material_inputs"][:1])])

    def test_offsets_must_be_complete_or_absent(self):
        code = shader("cmp_zero_dynamic")
        first, second = self.operations(code)
        # Relative ID 39 is i32 undef. ID 37 is the out-of-range constant 65.
        x = field(code, 20015, 6, 33, 39)
        y = field(code, 20027, 6, 56, 39)
        for invalid in (x, y, field(code, 20015, 6, 33, 37)):
            self.assertEqual(self.operations(invalid), [second])
        omitted = field(x, 20027, 6, 56, 39)
        self.assertEqual(self.operations(omitted), [dict(first, offsets=[]), second])

    def test_slices_and_cube(self):
        word, = self.trace(shader("cmp_zero_shapes"))["word_reads"]
        cases = [(1, [0.25], [4], 0.5), (5, [0.5, 2], [-1], 1),
                 (6, [0, 1, 2], [2, 3], -1), (4, [0, 1, 0], [], 2)]
        self.assertEqual(len(word["bound_arrays"]), len(cases))
        for texture, (kind, coords, offsets, reference) in zip(word["bound_arrays"], cases):
            self.assertEqual(texture["srv_type"], kind)
            op, = texture["operations"]
            self.check_zero(op, coords, offsets, reference)

    def test_heap_texture_and_fixed_sampler_array(self):
        word, = self.trace(shader("cmp_zero_heap"))["word_reads"]
        handle, = word["handles"]
        size, load, op = handle["operations"]
        self.assertEqual((size["kind"], load["kind"]), ("getDimensions", "textureLoad"))
        self.assertEqual(set(size), {"kind", "bit_offset"})
        self.assertEqual(set(load), set(size))
        self.check_zero(op, [0, 0], [0, 0], -0.5, space=5, register=6)
        self.assertEqual((op["sampler"]["lower"], op["sampler"]["upper"]), (4, 7))

    def test_volume_is_not_a_cube(self):
        code = shader("cmp_zero_cube_heap")
        cube, = self.trace(code)["word_reads"][0]["handles"]
        self.assertEqual(cube["srv_type"], 4)
        op, = cube["operations"]
        self.check_zero(op, [0, 1, 0], [], 0.25)
        # Keep all three coordinates and change the annotation to Texture3D.
        volume, = self.trace(field(code, 17430, 6, 26, 28))["word_reads"][0]["handles"]
        self.assertEqual(volume["srv_type"], 3)
        self.assertEqual(volume["operations"], [])

    def test_mixed_calls_and_shared_register(self):
        code = shader("cmp_zero_pair")
        ops = self.operations(code)
        # Ignore the extra fixedDepth call. The two sampler kinds occupy s0 in different spaces.
        first, cmp, sample, level, last = ops
        self.assertTrue(all(a["bit_offset"] < b["bit_offset"] for a, b in zip(ops, ops[1:])))
        self.check_zero(first, [0, 0], [0, 0], 0)
        self.check_zero(last, [1, 0], [0, 0], 32)
        self.assertEqual(first["sampler"], last["sampler"])
        self.assertEqual(cmp, dict(first, kind="sampleCmp", bit_offset=cmp["bit_offset"],
                                   clamp_present=True, clamp=0, clamp_bits=0))
        self.assertEqual((sample["kind"], sample["clamp_present"]), ("sample", False))
        self.assertEqual((level["kind"], level["lod"], level["lod_bits"]), ("sampleLevel", 0, 0))
        for op in (sample, level):
            self.assertTrue({"compare_value", "compare_value_bits"}.isdisjoint(op))
            s = op["sampler"]
            self.assertEqual((s["space"], s["register"], s["properties"]), (4, 0, [14, 0]))
        # An undefined reference or a swapped sampler invalidates only its own call.
        self.assertEqual(self.operations(field(code, 21719, 6, 15, 27)), ops[1:])
        self.assertEqual(self.operations(field(code, 22477, 6, 1, 11)), ops[:2] + ops[3:])
        self.assertEqual(self.operations(field(code, 22937, 6, 17, 7)), ops[:-1])

    def test_sampler_type_mode_and_properties(self):
        code = shader("cmp_zero_pair")
        ops = self.operations(code)
        # Change the comparison sampler's undef constant and metadata to SamplerState*.
        ordinary = field(field(code, 11865, 6, 37, 39), 13174, 6, 37, 39)
        self.assertEqual(self.operations(ordinary), ops[2:4])
        for label, pos, before, after in (
            ("ordinary mode", 13243, 3, 10),
            ("ordinary annotation", 20134, 42, 44),
            ("nonzero second property", 20146, 13, 10),
        ):
            with self.subTest(field=label):
                self.assertEqual(self.operations(field(code, pos, 6, before, after)), ops[2:4])

    def test_binary32_reference_bits(self):
        code = shader("cmp_zero_pair")
        for raw in (0x80000000, 0xff800000, 0xffc00042):
            op = self.operations(field(code, 20004, 42, vbr6(bits(32)), vbr6(raw)))[-1]
            self.assertEqual(op["kind"], "sampleCmpLevelZero")
            self.assertEqual(op["compare_value_bits"], raw)
            if raw == 0x80000000:
                self.assertEqual(bits(op["compare_value"]), raw)
            else:
                self.assertIsNone(op["compare_value"])

    def test_incomplete_binding_or_shape_keeps_the_texture(self):
        direct = shader("cmp_zero_direct")
        for label, code in (
            ("heap sampler", shader("cmp_zero_heap_sampler")),
            ("sampler metadata space", field(direct, 12055, 6, 10, 3)),
            ("sampler binding space", field(direct, 18376, 6, 10, 7)),
            ("sampler as texture", field(direct, 19435, 6, 2, 1)),
            ("texture as sampler", field(direct, 19441, 6, 1, 2)),
            ("missing y", field(direct, 19453, 6, 13, 21)),
            ("extra z", field(direct, 19459, 6, 21, 13)),
            ("undefined comparison", field(direct, 19501, 6, 20, 21)),
        ):
            with self.subTest(field=label):
                self.assertEqual(self.operations(code), [])

    def test_invalid_trace_preserves_ordinary_inspection(self):
        direct = shader("cmp_zero_direct")
        pair = shader("cmp_zero_pair")
        # The mixed program contains distinct opcode constants for identically typed calls.
        for label, code in (
            ("opcode 60", field(pair, 22919, 6, 55, 49)),
            ("opcode 62", field(pair, 22919, 6, 55, 48)),
            ("opcode 64", field(pair, 22919, 6, 55, 51)),
            ("opcode 74", field(direct, 18050, 8, 130, 148)),
            ("Sample uses 65", field(pair, 22459, 6, 43, 49)),
            ("SampleLevel uses 65", field(pair, 22692, 6, 45, 52)),
            ("declared reference type", field(direct, 6378, 6, 7, 3)),
            ("integer reference", field(direct, 19501, 6, 20, 30)),
            ("forward reference", field(direct, 19501, 6, 20, 0)),
        ):
            with self.subTest(field=label):
                self.member.write_bytes(master(code))
                self.assertNotIn("pixel_shader", self.run_cli("mmtr", *self.options)["comparison"])
                self.run_cli("mmtr", *self.options, "--trace-ps", 0, 0, status=1)


if __name__ == "__main__":
    SampleCmpLevelZero.cli = Path(sys.argv.pop(1)).resolve()
    unittest.main()
