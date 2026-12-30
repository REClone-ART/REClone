"""Static SF6 CalculateLOD queries, their input handles and the encoded clamp flag."""
from pathlib import Path
import sys
import unittest

from sf6_dxil import TraceCase, VERSIONS, MASTER, family, field, fixture, master, shader
from sf6_sample import bits
from sf6_sample_bias import vbr6


class CalculateLOD(TraceCase):
    def check_query(self, trace, op, bit, coords, clamped, *, space=0, register=0, inputs=()):
        # A scalar query has no sample offsets, numeric LOD, clamp value or access status.
        keys = {"bit_offset", "kind", "sampler", "coordinates", "coordinate_bits", "clamped"}
        if inputs:
            keys.add("material_inputs")
            self.assertEqual(op["material_inputs"], list(inputs))
        self.assertEqual(set(op), keys)
        self.assertEqual(op["kind"], "calculateLOD")
        self.assertEqual(op["bit_offset"], 8 * trace["payload_offset"] + bit)
        self.assertIs(op["clamped"], clamped)
        self.assertEqual(op["coordinates"], coords)
        self.assertEqual(op["coordinate_bits"], [bits(v) for v in coords])
        s = op["sampler"]
        self.assertEqual((s["space"], s["register"], s["properties"]), (space, register, [14, 0]))
        self.assertLess(s["create_bit"], s["annotation_bit"])
        self.assertLess(s["annotation_bit"], op["bit_offset"])

    def bound(self, code):
        trace = self.trace(code)
        texture, = [t for w in trace["word_reads"] for t in w.get("bound_arrays", [])]
        return trace, texture["operations"]

    def test_direct_and_bit_coordinates(self):
        for version in VERSIONS:
            self.member.unlink(missing_ok=True)
            self.member = self.member.with_suffix("." + str(version))
            self.member.write_bytes(master(shader("lod_direct"), target=2))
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
            self.check_query(trace, op, 19327, [0, 0], True)
            s = op["sampler"]
            positions = [s["create_bit"], word["extract_bit"], texture["create_bit"],
                         texture["annotation_bit"], s["annotation_bit"]]
            self.assertEqual([x - 8 * trace["payload_offset"] for x in positions],
                             [18532, 19003, 19057, 19151, 19239])

    def test_redirect_with_texture_buffer_or_no_slot(self):
        levels = (((0,), (0,)), ((), (0,)), ((), ()))
        self.mdf.write_bytes(fixture(last_levels=levels, last_buffer="Mask"))
        for version in VERSIONS:
            self.member = self.member.with_suffix("." + str(version))
            self.family = self.family.with_suffix("." + str(version))
            self.family.write_bytes(family((MASTER, MASTER, MASTER)))
            self.member.write_bytes(master(shader("lod_redirect")))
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
                self.assertEqual(texture["space"], 3)
                op, = texture["operations"]
                self.check_query(trace, op, 19633, [-0.25, 0.5], False, space=4, register=2)

    def test_spatial_coordinates_exclude_array_slices(self):
        code = shader("lod_shapes")
        trace = self.trace(code)
        word, = trace["word_reads"]
        images = word["bound_arrays"]
        self.assertEqual([t["srv_type"] for t in images], [1, 5, 6, 3, 4])
        cases = [(25517, [0.25], True), (25967, [0.5], False), (26462, [0, 1], True),
                 (26963, [1, 2, 3], False), (27476, [0, 1, -1], True)]
        for texture, case in zip(images, cases):
            op, = texture["operations"]
            self.check_query(trace, op, *case)
        # Supply a slice to an array or remove the last coordinate from a volume or cube.
        for index, bit, old, new in ((1, 26073, 32, 37), (2, 26580, 38, 39),
                                     (3, 27081, 47, 44), (4, 27594, 52, 50)):
            changed, = self.trace(field(code, bit, 12, vbr6(old), vbr6(new)))["word_reads"]
            expected = images.copy()
            expected[index] = dict(images[index], operations=[])
            self.assertEqual(changed["bound_arrays"], expected)

    def test_integer_textures_still_produce_float_queries(self):
        trace = self.trace(shader("lod_integer"))
        signed, unsigned = trace["word_reads"][0]["bound_arrays"]
        self.assertEqual((signed["properties"], unsigned["properties"]), ([2, 260], [2, 517]))
        a, = signed["operations"]
        b, = unsigned["operations"]
        self.check_query(trace, a, 20771, [1, 0], True)
        self.check_query(trace, b, 21203, [0, 1], False)

    def test_indexed_sampler_and_direct_bitcasts(self):
        code = shader("lod_dynamic")
        trace = self.trace(code)
        base = 8 * trace["payload_offset"]
        x, image, index, w = trace["word_reads"]
        self.assertEqual([v["byte_offset"] for v in (x, image, index, w)], [16, 20, 24, 28])
        a, b = image["bound_arrays"]
        self.assertEqual(a["create_bit"], b["create_bit"])
        self.assertEqual([t["annotation_bit"] - base for t in (a, b)], [19607, 19940])
        first, = a["operations"]
        second, = b["operations"]
        for op, annotation in ((first, 19701), (second, 20034)):
            s = op["sampler"]
            self.assertEqual((s["lower"], s["upper"], s["non_uniform"]), (4, 7, True))
            self.assertEqual((s["word_byte_offset"], s["extract_bit"]), (24, index["extract_bit"]))
            self.assertEqual([s[k] - base for k in ("index_add_bit", "create_bit", "annotation_bit")],
                             [19355, 19381, annotation])
        u = dict(operand="coordinate", component=0, word_byte_offset=16,
                 extract_bit=x["extract_bit"], bitcast_bit=base + 19315)
        v = dict(operand="coordinate", component=1, word_byte_offset=28,
                 extract_bit=w["extract_bit"], bitcast_bit=base + 19335)
        self.check_query(trace, first, 19795, [None, None], True, space=5, register=None, inputs=[u, v])
        # w moves to X. The other coordinate is x + 1 and has no direct source.
        self.check_query(trace, second, 20128, [None, None], False, space=5, register=None,
                         inputs=[dict(v, component=0)])
        changed = self.trace(field(code, 19365, 12, vbr6(46), vbr6(50)))
        self.assertEqual(changed["word_reads"][1]["bound_arrays"], [dict(t, operations=[]) for t in (a, b)])

    def test_shared_heap_handle_and_static_sampler(self):
        code = shader("lod_heap")
        trace = self.trace(code)
        image, raw = trace["word_reads"][0]["handles"]
        self.assertEqual(image["create_bit"], raw["create_bit"])
        self.assertEqual((image["srv_type"], raw["srv_type"]), (2, 128))
        size, query = image["operations"]
        load, = raw["operations"]
        self.assertEqual((size["kind"], load["kind"]), ("getDimensions", "rawBufferLoad"))
        self.check_query(trace, query, 19240, [0, 1], True, space=5, register=6)
        self.assertEqual((query["sampler"]["lower"], query["sampler"]["upper"]), (4, 7))
        # Route the query to the raw annotation or select a register outside s4..s7.
        for bad in (field(code, 19322, 6, 11, 10), field(code, 19128, 12, vbr6(62), vbr6(60))):
            word, = self.trace(bad)["word_reads"]
            self.assertEqual(word["handles"], [dict(image, operations=[size]), raw])

    def test_query_feeds_sample_level_with_access_check(self):
        code = shader("lod_mixed")
        trace, (first, sample, last) = self.bound(code)
        base = 8 * trace["payload_offset"]
        # The intervening query on a fixed texture is unrelated to this word.
        self.check_query(trace, first, 21457, [0, 1], True)
        self.check_query(trace, last, 22269, [0, 1], False, space=4)
        self.assertEqual(sample["sampler"], first["sampler"])
        self.assertEqual((sample["kind"], sample["bit_offset"]), ("sampleLevel", base + 21787))
        self.assertEqual((sample["lod"], sample["lod_bits"]), (None, None))
        self.assertEqual(sample["lod_query_bit"], first["bit_offset"])
        self.assertEqual(sample["access_checks"], [dict(extract_bit=base + 22059, check_bit=base + 22087)])
        # Replace the final i1 with the check result (relative ID 2 in two VBR6 groups).
        self.assertEqual(self.bound(field(code, 22399, 12, vbr6(39), 0x22))[1], [first, sample])
        # A query missing Y and one on the fixed image cannot supply a reported link.
        unlinked = sample.copy()
        del unlinked["lod_query_bit"]
        self.assertEqual(self.bound(field(code, 21557, 6, 27, 23))[1], [unlinked, last])
        self.assertEqual(self.bound(field(code, 21941, 6, 3, 1))[1], [first, unlinked, last])
        # Route both queries through the same texture. The mip still comes from
        # the first call until the SampleLevel operand itself changes.
        pair = field(code, 21751, 6, 1, 4)
        _, (a, b, linked, c) = self.bound(pair)
        self.assertEqual((a, linked, c), (first, sample, last))
        self.check_query(trace, b, 21669, [2, 3], True)
        linked = dict(sample, lod_query_bit=b["bit_offset"])
        self.assertEqual(self.bound(field(pair, 21941, 6, 3, 1))[1], [first, b, linked, last])

    def test_flag_and_binary32_literals(self):
        code = shader("lod_direct")
        trace, (op,) = self.bound(field(code, 19433, 6, 22, 21))
        self.check_query(trace, op, 19327, [0, 0], False)
        # Replace the two i1 records (integer true, null) with undef and integer zero.
        self.assertEqual(self.bound(field(code, 18138, 28, 0x23035, 0x50033))[1], [])
        for raw in (0x80000000, 0xff800000, 0xffc00042):
            code = field(shader("lod_redirect"), 18440, 42, vbr6(bits(-0.25)), vbr6(raw))
            _, (op,) = self.bound(code)
            self.assertEqual(op["coordinate_bits"], [raw, bits(0.5)])
            self.assertEqual(bits(op["coordinates"][0]), raw if raw == 0x80000000 else None)

    def test_incomplete_binding_or_coordinates(self):
        word, = self.trace(shader("lod_cube_array"))["word_reads"]
        self.assertEqual(word["byte_offset"], 20)
        self.assertFalse(word.get("bound_arrays"))
        self.assertFalse(word["handles"])
        self.assertEqual(self.bound(shader("lod_heap_sampler"))[1], [])
        code = shader("lod_direct")
        for label, pos, before, after in (
            ("comparison mode", 12169, 10, 3), ("binding space", 18368, 10, 7),
            ("sampler properties", 18308, 10, 7), ("unannotated sampler", 19409, 1, 11),
            ("sampler as texture", 19403, 2, 1), ("texture as sampler", 19409, 1, 2),
            ("missing x", 19415, 19, 20), ("missing y", 19421, 19, 20), ("extra z", 19427, 20, 19),
        ):
            with self.subTest(field=label):
                self.assertEqual(self.bound(field(code, pos, 6, before, after))[1], [])

    def test_invalid_module_preserves_ordinary_inspection(self):
        direct = shader("lod_direct")
        mixed = shader("lod_mixed")
        for label, code in (
            ("wrong name", field(direct, 17070, 6, 5, 8)),
            ("opcode 80", field(direct, 18066, 8, 162, 160)),
            ("declared result", field(direct, 6169, 6, 7, 3)),
            ("declared texture", field(direct, 6181, 6, 12, 3)),
            ("declared coordinate", field(direct, 6193, 6, 7, 3)),
            ("declared flag", field(direct, 6211, 6, 15, 3)),
            ("flag out of range", field(direct, 18142, 8, 3, 4)),
            ("integer coordinate", field(direct, 19415, 6, 19, 5)),
            ("float flag", field(direct, 19433, 6, 22, 19)),
            ("forward reference", field(direct, 19433, 6, 22, 0)),
            ("extract status from scalar", field(mixed, 22075, 6, 5, 8)),
            ("query as status", field(mixed, 22169, 6, 1, 9)),
        ):
            with self.subTest(field=label):
                self.member.write_bytes(master(code))
                self.assertNotIn("pixel_shader", self.run_cli("mmtr", *self.options)["comparison"])
                self.run_cli("mmtr", *self.options, "--trace-ps", 0, 0, status=1)


if __name__ == "__main__":
    CalculateLOD.cli = Path(sys.argv.pop(1)).resolve()
    unittest.main()
