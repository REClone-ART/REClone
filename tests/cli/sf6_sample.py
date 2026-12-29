"""Static implicit sampling for generated SF6 pixel programs. No GPU execution."""
from pathlib import Path
import struct
import sys
import unittest

from sf6_dxil import TraceCase, VERSIONS, MASTER, family, field, fixture, master, shader


def bits(value):
    return None if value is None else struct.unpack("<I", struct.pack("<f", value))[0]


class Sample(TraceCase):
    def check_sample(self, op, coords, offsets, clamp=None, *, dynamic=False, space=0, register=0):
        self.assertEqual(op["kind"], "sample")
        self.assertNotIn("lod", op)
        self.assertNotIn("lod_bits", op)
        self.assertEqual(op["coordinates"], coords)
        self.assertEqual(op["coordinate_bits"], [bits(v) for v in coords])
        self.assertEqual(op["offsets"], offsets)
        self.assertIs(op["clamp_present"], dynamic or clamp is not None)
        self.assertEqual(op["clamp"], clamp)
        self.assertEqual(op["clamp_bits"], bits(clamp))
        sampler = op["sampler"]
        self.assertEqual((sampler["space"], sampler["register"]), (space, register))
        self.assertEqual(sampler["properties"], [14, 0])
        self.assertLess(sampler["create_bit"], sampler["annotation_bit"])
        self.assertLess(sampler["annotation_bit"], op["bit_offset"])

    def test_direct_and_unused_clamp(self):
        for version in VERSIONS:
            self.member.unlink(missing_ok=True)
            self.member = self.member.with_suffix("." + str(version))
            self.member.write_bytes(master(shader("implicit_direct"), target=2))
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
            self.check_sample(op, [0, 0], [0, 0])
            self.assertNotIn("material_inputs", op)
            positions = [op["sampler"]["create_bit"], word["extract_bit"], texture["create_bit"],
                         texture["annotation_bit"], op["sampler"]["annotation_bit"], op["bit_offset"]]
            self.assertEqual([x - 8 * trace["payload_offset"] for x in positions],
                             [18692, 19163, 19217, 19311, 19399, 19487])

    def test_explicit_zero_clamp(self):
        word, = self.trace(shader("implicit_zero"))["word_reads"]
        op, = word["bound_arrays"][0]["operations"]
        self.check_sample(op, [0, 0], [0, 0], 0)
        self.assertNotIn("material_inputs", op)

    def test_redirect_is_level_specific(self):
        levels = (((0,), (0,)), ((), (0,)), ((), ()))
        self.mdf.write_bytes(fixture(last_levels=levels, last_buffer="Mask"))
        for version in VERSIONS:
            self.member = self.member.with_suffix("." + str(version))
            self.family = self.family.with_suffix("." + str(version))
            self.family.write_bytes(family((MASTER, MASTER, MASTER)))
            self.member.write_bytes(master(shader("implicit_redirect")))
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
                self.check_sample(op, [-0.25, 0.5], [-8, 7], 1.5, space=4, register=2)

    def test_dynamic_clamp_and_independent_sampler(self):
        trace = self.trace(shader("implicit_dynamic"))
        x, image, index, clamp = trace["word_reads"]
        self.assertEqual([w["byte_offset"] for w in (x, image, index, clamp)], [16, 20, 24, 28])
        texture, = image["bound_arrays"]
        self.assertFalse(texture["non_uniform"])
        op, = texture["operations"]
        self.check_sample(op, [None, 0.5], [-1, 2], dynamic=True, space=5, register=None)
        s = op["sampler"]
        self.assertEqual((s["lower"], s["upper"], s["non_uniform"]), (4, 7, True))
        self.assertEqual((s["word_byte_offset"], s["extract_bit"]), (24, index["extract_bit"]))
        self.assertLess(s["extract_bit"], s["index_add_bit"])
        self.assertLess(s["index_add_bit"], s["create_bit"])
        base = trace["payload_offset"] * 8
        self.assertEqual(op["material_inputs"], [
            dict(operand="coordinate", component=0, word_byte_offset=16,
                 extract_bit=x["extract_bit"], bitcast_bit=base + 19501),
            dict(operand="clamp", word_byte_offset=28, extract_bit=clamp["extract_bit"], bitcast_bit=base + 19481),
        ])

    def test_dynamic_clamp_without_material_source(self):
        # Repoint the final bitcast to the row calculation. Only X still
        # comes from a word. Replace both active offsets with undef.
        code = field(shader("implicit_dynamic"), 19485, 6, 1, 7)
        code = field(field(code, 20079, 6, 32, 37), 20091, 6, 55, 37)
        words = self.trace(code)["word_reads"]
        op, = words[1]["bound_arrays"][0]["operations"]
        self.check_sample(op, [None, 0.5], [], dynamic=True, space=5, register=None)
        source, = op["material_inputs"]
        self.assertEqual((source["operand"], source["component"], source["word_byte_offset"]), ("coordinate", 0, 16))

    def test_interleaved_calls_follow_both_handles(self):
        word, = self.trace(shader("implicit_pair"))["word_reads"]
        texture, = word["bound_arrays"]
        # The second implicit call is on a different fixed texture.
        first, level, last = texture["operations"]
        self.check_sample(first, [0, 0], [0, 0], register=2)
        self.assertEqual((level["kind"], level["lod"], level["lod_bits"]), ("sampleLevel", 3, bits(3)))
        self.assertTrue({"clamp", "clamp_bits", "clamp_present"}.isdisjoint(level))
        self.check_sample(last, [1, 0], [1, -2], 2, space=4, register=2)
        self.assertEqual(level["sampler"], last["sampler"])
        self.assertLess(first["bit_offset"], level["bit_offset"])
        self.assertLess(level["bit_offset"], last["bit_offset"])

    def test_heap_texture_and_fixed_sampler_array(self):
        word, = self.trace(shader("implicit_heap"))["word_reads"]
        size, load, sample = word["handles"][0]["operations"]
        self.assertEqual((size["kind"], load["kind"]), ("getDimensions", "textureLoad"))
        self.assertEqual(set(size), {"kind", "bit_offset"})
        self.assertEqual(set(load), set(size))
        self.check_sample(sample, [0, 0], [0, 0], space=5, register=6)
        self.assertEqual((sample["sampler"]["lower"], sample["sampler"]["upper"]), (4, 7))

    def test_array_slices_spatial_offsets_and_cube(self):
        for name, cases in (
            ("implicit_cube", [(4, [0, 1, 0], [], None)]),
            ("implicit_linear", [(1, [0.25], [4], 0.5), (5, [0.5, 2], [-1], None)]),
            ("implicit_spatial", [(6, [0, 1, 2], [2, 3], None), (3, [1, 2, 3], [3, 2, 1], 2)]),
        ):
            word, = self.trace(shader(name))["word_reads"]
            self.assertEqual(len(word["bound_arrays"]), len(cases))
            for texture, (kind, coords, offsets, clamp) in zip(word["bound_arrays"], cases):
                self.assertEqual(texture["srv_type"], kind)
                op, = texture["operations"]
                self.check_sample(op, coords, offsets, clamp)

    def test_nonfinite_clamp_preserves_binary32(self):
        def vbr6(value):
            if value < 32:
                return value
            return (value & 31) | 32 | (vbr6(value >> 5) << 6)

        for raw in (0xffc00042, 0xff800000, 0x80000000):
            code = field(shader("implicit_pair"), 19718, 42, vbr6(bits(2)), vbr6(raw))
            word, = self.trace(code)["word_reads"]
            op = word["bound_arrays"][0]["operations"][-1]
            self.assertTrue(op["clamp_present"])
            self.assertEqual(op["clamp_bits"], raw)
            if raw == 0x80000000:
                self.assertEqual(bits(op["clamp"]), raw)
            else:
                self.assertIsNone(op["clamp"])

    def test_incomplete_evidence_leaves_texture_without_sample(self):
        direct = shader("implicit_direct")
        for label, pos, old, new in (
            ("comparison sampler", 12361, 10, 3), ("metadata space", 12343, 10, 3),
            ("binding class", 18498, 38, 40), ("binding space", 18492, 10, 7),
            ("annotation kind", 18420, 36, 35), ("annotation flags", 18432, 10, 7),
            ("wrong binding", 19475, 10, 11), ("sampler as texture", 19563, 2, 1),
            ("texture as sampler", 19569, 1, 2), ("unannotated sampler", 19569, 1, 11),
            ("missing y", 19581, 20, 13), ("extra z", 19587, 13, 20),
            ("extra w", 19593, 13, 20), ("extra offset", 19623, 29, 31),
        ):
            with self.subTest(field=label):
                word, = self.trace(field(direct, pos, 6, old, new))["word_reads"]
                self.assertEqual(word["bound_arrays"][0]["operations"], [])
        dynamic = shader("implicit_dynamic")
        for label, code in (
            ("heap sampler", shader("implicit_heap_sampler")),
            ("wrong sampler base", field(dynamic, 19751, 6, 50, 51)),
            ("missing x offset", field(dynamic, 20079, 6, 32, 37)),
            ("missing y offset", field(dynamic, 20091, 6, 55, 37)),
            ("offset -9", field(shader("implicit_redirect"), 18450, 8, 17, 19)),
            ("offset +8", field(shader("implicit_redirect"), 18450, 8, 17, 16)),
        ):
            with self.subTest(field=label):
                words = self.trace(code)["word_reads"]
                texture, = [h for w in words for h in w.get("bound_arrays", [])]
                self.assertEqual(texture["operations"], [])

    def test_bad_intrinsic_and_sampler_keep_ordinary_inspection(self):
        direct = shader("implicit_direct")
        for label, code in (
            ("opcode 62", field(direct, 18226, 8, 120, 124)),
            ("opcode 61", field(direct, 18226, 8, 120, 122)),
            ("clamp type", field(direct, 19629, 6, 13, 29)),
            ("zero sampler count", field(direct, 12355, 6, 3, 10)),
            ("bad sampler ID", field(direct, 12325, 6, 10, 3)),
        ):
            with self.subTest(field=label):
                self.member.write_bytes(master(code))
                self.assertNotIn("pixel_shader", self.run_cli("mmtr", *self.options)["comparison"])
                self.run_cli("mmtr", *self.options, "--trace-ps", 0, 0, status=1)


if __name__ == "__main__":
    Sample.cli = Path(sys.argv.pop(1)).resolve()
    unittest.main()
