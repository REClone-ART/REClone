"""Static binding evidence from generated SF6 MMTR programs. No GPU is required."""
from pathlib import Path
import sys
import unittest

from sf6_dxil import TraceCase, VERSIONS, MASTER, family, field, fixture, master, shader


class BoundArrays(TraceCase):
    def test_direct_ranges_and_coordinates(self):
        for version in VERSIONS:
            self.member.unlink(missing_ok=True)
            self.member = self.member.with_suffix("." + str(version))
            trace = self.trace(shader("bound_pair"), target=2)
            plain = self.run_cli("mmtr", self.member, *self.options)
            explicit = self.run_cli("mmtr", self.member, *self.options, "--trace-ps", 2, 0)
            self.assertEqual(explicit["comparison"].pop("pixel_shader"), trace)
            self.assertEqual(explicit, plain)
            first, second = trace["word_reads"]
            for word, offset, lane, slot, space, upper, flag, props, typ, op, bits in (
                (first, 20, 1, 0, 0, 15, False, [2, 1033], 2, "textureLoad",
                 [19213, 19331, 19387, 19413, 19507, 19595]),
                (second, 24, 2, 1, 3, 10, True, [11, 0], 128, "rawBufferLoad",
                 [19213, 19359, 19849, 19875, 19975, 20069]),
            ):
                self.assertEqual((word["byte_offset"], word["lane"], word["descriptor"]), (offset, lane, slot))
                self.assertEqual(word["handles"], [])
                h, = word["bound_arrays"]
                self.assertEqual((h["space"], h["lower"], h["upper"]), (space, 7, upper))
                self.assertIs(h["non_uniform"], flag)
                self.assertIsNone(h["element"])
                self.assertIs(h["matches_slot"], True)
                self.assertEqual((h["properties"], h["srv_type"]), (props, typ))
                action, = h["operations"]
                self.assertEqual(action["kind"], op)
                positions = [word["load_bit"], word["extract_bit"], h["index_add_bit"], h["create_bit"],
                             h["annotation_bit"], action["bit_offset"]]
                self.assertEqual([x - 8 * trace["payload_offset"] for x in positions], bits)

    def test_redirected_slots_and_size_only(self):
        self.family.write_bytes(family((MASTER, MASTER, MASTER)))
        self.mdf.write_bytes(fixture(last_levels=(((0,), (0,)), ((), (0,)), ((), ())), last_buffer="Mask"))

        def selected(name, level):
            self.member.write_bytes(master(shader(name)))
            args = ["mmtrs", self.family, *self.options, "--level", level, "--member", self.member]
            report = self.run_cli(*args, "--trace-ps", 0, 0)
            trace = report["members"][level]["comparison"].pop("pixel_shader")
            self.assertEqual(report, self.run_cli(*args))
            return trace["word_reads"]

        for level, matches in enumerate(((True, True), (False, False), (False, False))):
            a, b = selected("bound_redirect", level)
            self.assertEqual((a["byte_offset"], b["byte_offset"]), (32, 36))
            images, = a["bound_arrays"]
            bins, = b["bound_arrays"]
            self.assertEqual((images["space"], images["upper"], bins["space"], bins["lower"]), (0, 15, 0, 16))
            self.assertEqual((images["matches_slot"], bins["matches_slot"]), matches)
            self.assertEqual((a.get("descriptor"), b.get("descriptor")), ((0, 1), (0, None), (None, None))[level])
        word, = selected("bound_dimensions", 1)
        h, = word["bound_arrays"]
        self.assertEqual((word["byte_offset"], word["descriptor"], h["srv_type"]), (32, 0, 128))
        self.assertTrue(h["matches_slot"])
        self.assertEqual([op["kind"] for op in h["operations"]], ["getDimensions"])

    def test_zero_base_and_integer_width(self):
        code = shader("bound_zero")
        # This compiler emits add(word, 0). Refer directly to the extraction
        # instead and verify that no synthetic addition position appears.
        for data, has_add in ((code, True), (field(code, 18553, 6, 1, 2), False)):
            word, = self.trace(data, slot=11)["word_reads"]
            h, = word["bound_arrays"]
            self.assertEqual((h["lower"], h["upper"], h["space"]), (0, 8, 0))
            self.assertEqual("index_add_bit" in h, has_add)
            self.assertEqual([op["kind"] for op in h["operations"]], ["getDimensions"])
        word, = self.trace(shader("bound_uint"))["word_reads"]
        h, = word["bound_arrays"]
        self.assertEqual(h["properties"], [2, 517])
        self.assertEqual([op["kind"] for op in h["operations"]], ["textureLoad"])

    def test_same_word_distinct_handles(self):
        word, = self.trace(shader("bound_hybrid"))["word_reads"]
        heap, = word["handles"]
        bound, = word["bound_arrays"]
        self.assertNotIn("lower", heap)
        self.assertNotEqual(heap["create_bit"], bound["create_bit"])
        for handle in (heap, bound):
            self.assertEqual([op["kind"] for op in handle["operations"]], ["textureLoad"])
        word, = self.trace(shader("bound_shared"))["word_reads"]
        self.assertEqual([(h["space"], h["matches_slot"]) for h in word["bound_arrays"]], [(0, True), (3, False)])
        word, = self.trace(shader("bound_tail"))["word_reads"]
        self.assertEqual(word["byte_offset"], 28)
        self.assertNotIn("descriptor", word)
        self.assertFalse(word["bound_arrays"][0]["matches_slot"])
        word, = self.trace(shader("bound_raw"))["word_reads"]
        self.assertEqual(word["bound_arrays"][0]["properties"], [11, 0])
        word, = self.trace(shader("bound_texture"), extra=(("Mask", 3),))["word_reads"]
        self.assertFalse(word["bound_arrays"][0]["matches_slot"])

    def test_cube_query_from_record_field(self):
        # A nonzero field offset is independent of the extracted lane.
        word, = self.trace(shader("bound_cube"))["word_reads"]
        self.assertEqual((word["byte_offset"], word["lane"], word["descriptor"]), (20, 0, 0))
        h, = word["bound_arrays"]
        self.assertEqual((h["space"], h["lower"], h["upper"]), (5, 33, 39))
        self.assertIs(h["non_uniform"], True)
        self.assertEqual((h["properties"], h["srv_type"]), ([5, 260], 4))
        self.assertEqual([op["kind"] for op in h["operations"]], ["getDimensions"])

    def test_arena_pointee_must_agree_with_stride(self):
        code = shader("bound_texture")
        for label, pos, old in (("pointer", 7307, 27), ("scalar", 7297, 26), ("width", 6676, 4)):
            with self.subTest(field=label):
                trace = self.trace(field(code, pos, 6, old, 3))
                self.assertNotIn("arena_register", trace)
                self.assertEqual(trace["word_reads"], [])

    def test_unconfirmed_bindings_retain_only_word_read(self):
        code = shader("bound_texture")
        # The LLVM array has 128 elements. Alter the low bit of its extent
        # without touching the metadata count or the binding constant.
        word, = self.trace(field(code, 8377, 1, 0, 1))["word_reads"]
        self.assertNotIn("bound_arrays", word)
        # Each substitution changes one operand in the generated metadata,
        # constant binding, index expression or annotation.
        for label, pos, old, new in (
            ("space", 11862, 10, 3), ("base", 11868, 3, 19), ("count", 11874, 18, 19),
            ("kind", 11880, 19, 14), ("samples", 11886, 10, 3), ("stride", 11892, 21, 15),
            ("component", 11823, 20, 19), ("binding lower", 17940, 7, 14),
            ("binding upper", 17946, 13, 12), ("binding space", 17952, 10, 7),
            ("class", 17958, 19, 20), ("shape", 17880, 14, 16),
            ("vector width", 7329, 4, 3), ("scalar type", 7335, 7, 3), ("mips", 8367, 30, 3),
            ("different add", 18519, 44, 43), ("bare index at t1", 18617, 1, 2),
        ):
            with self.subTest(field=label):
                word, = self.trace(field(code, pos, 6, old, new))["word_reads"]
                self.assertEqual((word["byte_offset"], word["descriptor"], word["handles"]), (20, 0, []))
                self.assertNotIn("bound_arrays", word)
        for name in ("bound_changed", "bound_unlimited", "direct"):
            for word in self.trace(shader(name))["word_reads"]:
                self.assertNotIn("bound_arrays", word)

    def test_invalid_ranges_fail_only_when_tracing(self):
        unlimited = shader("bound_unlimited")
        # Reuse the metadata constants for UINT32_MAX and 2 as lower and
        # count. Their inclusive upper register would wrap to zero.
        overflow = field(field(unlimited, 11836, 6, 3, 18), 11842, 6, 18, 19)
        for label, code in (
            ("overlap at t7 in space 0", field(shader("bound_pair"), 12461, 6, 24, 10)),
            ("zero count", field(shader("bound_texture"), 11874, 6, 18, 10)),
            ("unbounded with nonzero extent", field(unlimited, 8377, 1, 0, 1)),
            ("range overflow", overflow),
        ):
            with self.subTest(field=label):
                self.member.write_bytes(master(code))
                self.assertNotIn("pixel_shader", self.run_cli("mmtr", *self.options)["comparison"])
                self.run_cli("mmtr", *self.options, "--trace-ps", 0, 0, status=1)


if __name__ == "__main__":
    BoundArrays.cli = Path(sys.argv.pop(1)).resolve()
    unittest.main()
