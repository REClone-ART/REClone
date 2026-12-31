"""Opt-in sampler heap inspection for generated SF6 PS 6.6 programs."""
from copy import deepcopy
from pathlib import Path
import struct
import sys
import unittest

from sf6_dxil import TraceCase, VERSIONS, MASTER, family, field, fixture, master, shader
from sf6_sample import bits
from sf6_sample_bias import vbr6


OPTION = "--trace-sampler-heap"


class SamplerHeap(TraceCase):
    def compare(self, *args, target=0, level=None):
        selection = (*args, "--trace-ps", target, 0)
        default = self.run_cli(*selection)
        report = self.run_cli(*selection, OPTION)
        if level is None:
            row = report
        else:
            self.assertEqual([i for i, m in enumerate(report["members"]) if "comparison" in m], [level])
            row = report["members"][level]
        trace = deepcopy(row["comparison"]["pixel_shader"])
        # Removing the newly attributed operations must restore the whole default report.
        for word in row["comparison"]["pixel_shader"]["word_reads"]:
            for texture in word["handles"] + word.get("bound_arrays", []):
                ops = texture["operations"]
                ops[:] = [op for op in ops if op.get("sampler", {}).get("source") != "sampler_heap"]
        self.assertEqual(report, default)
        return trace

    def enabled(self, code):
        self.member.write_bytes(master(code))
        report = self.run_cli("mmtr", *self.options, "--trace-ps", 0, 0, OPTION)
        return report["comparison"]["pixel_shader"]

    def bound(self, code):
        texture, = [t for w in self.enabled(code)["word_reads"] for t in w.get("bound_arrays", [])]
        return texture["operations"]

    def check_op(self, trace, op, kind, create, annotation, call, *, index=None, word=None,
                 non_uniform=False, coords=(0, 0), **operands):
        base = 8 * trace["payload_offset"]
        comparison = kind in ("sampleCmp", "sampleCmpLevelZero", "textureGatherCmp")
        sampler = dict(source="sampler_heap", heap_index=index, comparison=comparison,
                       non_uniform=non_uniform, create_bit=base + create, annotation_bit=base + annotation,
                       properties=[32782 if comparison else 14, 0])
        if word is not None:
            sampler.update(word_byte_offset=word["byte_offset"], extract_bit=word["extract_bit"])
        self.assertIs(op["sampler"]["comparison"], comparison)
        self.assertIs(op["sampler"]["non_uniform"], non_uniform)
        self.assertIs(type(op["sampler"]["heap_index"]), type(index))
        if kind != "calculateLOD":
            operands.setdefault("offsets", [0, 0])
        if kind in ("sample", "sampleBias", "sampleGrad", "sampleCmp"):
            operands.update(clamp_present=False, clamp=None, clamp_bits=None)
        if comparison:
            operands["compare_value_bits"] = bits(operands["compare_value"])
        self.assertEqual(op, dict(kind=kind, bit_offset=base + call, sampler=sampler,
                                  coordinates=list(coords), coordinate_bits=[bits(x) for x in coords], **operands))

    def test_direct_words_for_each_consumer(self):
        cases = (
            ("sample", "sampleLevel", 19023, 19117, 19419, dict(lod=0, lod_bits=0)),
            ("implicit", "sample", 18991, 19085, 19387, {}),
            ("bias", "sampleBias", 19055, 19149, 19451, dict(bias=-1, bias_bits=bits(-1))),
            ("grad", "sampleGrad", 19247, 19341, 19655,
             dict(ddx=[0.25, -0.5], ddx_bits=[bits(0.25), bits(-0.5)], ddy=[0.75, 1], ddy_bits=[bits(0.75), bits(1)])),
            ("cmp", "sampleCmp", 18767, 18861, 19163, dict(compare_value=0.5)),
            ("cmp_zero", "sampleCmpLevelZero", 18799, 18893, 19195, dict(compare_value=0.5)),
            ("gather", "textureGather", 19531, 19625, 20133, dict(channel=0)),
            ("lod", "calculateLOD", 18895, 18989, 19291, dict(coords=(0, 1), clamped=True)),
        )
        for version in VERSIONS:
            self.member = self.member.with_suffix("." + str(version))
            for name, kind, create, annotation, call, operands in cases:
                with self.subTest(version=version, shader=name):
                    self.member.write_bytes(master(shader(name + "_heap_sampler"), target=2))
                    trace = self.compare("mmtr", self.member, *self.options, target=2)
                    image, index, *rest = trace["word_reads"]
                    self.assertEqual((image["byte_offset"], index["byte_offset"]), (20, 24))
                    self.assertEqual(index["handles"], [])
                    texture, = image["bound_arrays"]
                    self.assertTrue(texture["matches_slot"])
                    first, *others = texture["operations"]
                    self.check_op(trace, first, kind, create, annotation, call, word=index, **operands)
                    if name == "gather":
                        second, = others
                        reference, = rest
                        self.assertEqual(reference["byte_offset"], 28)
                        self.check_op(trace, second, "textureGatherCmp", 19719, 19819, 20399,
                                      word=reference, channel=0, compare_value=0.5)
                    else:
                        self.assertEqual((others, rest), ([], []))

    def test_literal_endpoints_and_finite_register_zero(self):
        self.member.write_bytes(master(shader("heap_samp_mixed")))
        args = ["mmtr", *self.options]
        trace = self.compare(*args)
        image, = trace["word_reads"]
        texture, = image["bound_arrays"]
        finite, first, last = texture["operations"]
        base = 8 * trace["payload_offset"]
        self.assertEqual(finite["sampler"], dict(register=0, space=0, lower=0, upper=0, non_uniform=False,
                                                 create_bit=base + 19556, annotation_bit=base + 20681,
                                                 properties=[14, 0]))
        self.check_op(trace, first, "sample", 20067, 20173, 21047, index=0, coords=(1, 0))
        self.check_op(trace, last, "textureGatherCmp", 20267, 20367, 21433, index=0xffffffff,
                      coords=(0, 1), channel=1, compare_value=0.25)
        ordinary = self.run_cli(*args)
        default = self.run_cli(*args, "--trace-ps", 0, 0)
        default["comparison"].pop("pixel_shader")
        self.assertEqual(default, ordinary)

    def test_both_heaps_and_bound_texture_share_sampler(self):
        code = shader("heap_samp_dual")
        self.member.write_bytes(master(code))
        trace = self.compare("mmtr", *self.options)
        base = 8 * trace["payload_offset"]
        image, index = trace["word_reads"]
        self.assertEqual([w["byte_offset"] for w in (image, index)], [20, 24])
        self.assertEqual(index["extract_bit"], base + 20179)
        texture, = image["handles"]
        bound, = image["bound_arrays"]
        self.assertEqual((texture["create_bit"], texture["annotation_bit"]), (base + 20207, base + 20301))
        query, level = texture["operations"]
        sample, = bound["operations"]
        self.check_op(trace, query, "calculateLOD", 20395, 20495, 20589, word=index,
                      non_uniform=True, coords=(1, 0), clamped=False)
        self.check_op(trace, level, "sampleLevel", 20395, 20495, 20701, word=index,
                      non_uniform=True, coords=(1, 0), offsets=[-1, 2], lod=None, lod_bits=None,
                      lod_query_bit=query["bit_offset"], access_checks=[dict(extract_bit=base + 20961,
                                                                           check_bit=base + 20989)])
        self.check_op(trace, sample, "sample", 20395, 20495, 21437, word=index, non_uniform=True, coords=(0, 1))
        # Remove the resource heap bit in SFI0 or in the VBR8 entry flags.
        # The bound texture uses only the sampler heap.
        texture["operations"] = []
        for pos in (64 * 8 + 25, 11341 + 35):
            self.assertEqual(self.enabled(field(code, pos, 1, 1, 0)), trace)
        bound["operations"] = []
        for pos in (64 * 8 + 26, 11341 + 36):
            self.assertEqual(self.enabled(field(code, pos, 1, 1, 0)), trace)

    def test_redirect_shares_byte_32_without_register_addition(self):
        levels = (((0,), (0,)), ((), (0,)), ((), ()))
        self.mdf.write_bytes(fixture(last_levels=levels, last_buffer="Mask"))
        for version in VERSIONS:
            self.family = self.family.with_suffix("." + str(version))
            self.member = self.member.with_suffix("." + str(version))
            self.family.write_bytes(family((MASTER, MASTER, MASTER)))
            self.member.write_bytes(master(shader("heap_samp_redirect")))
            for level in range(3):
                args = ["mmtrs", self.family, *self.options, "--level", level, "--member", self.member]
                trace = self.compare(*args, level=level)
                word, = trace["word_reads"]
                self.assertEqual((word["byte_offset"], word.get("descriptor")), (32, None if level == 2 else 0))
                texture, = word["bound_arrays"]
                self.assertIs(texture["matches_slot"], level == 0)
                self.assertIs(texture["non_uniform"], False)
                self.assertIn("index_add_bit", texture)
                op, = texture["operations"]
                self.check_op(trace, op, "sampleCmpLevelZero", 19315, 19409, 19711, word=word,
                              non_uniform=True, coords=(1, 0), compare_value=0.5)

    def test_modified_and_unrelated_indices(self):
        code = shader("heap_samp_changed")
        self.assertEqual(self.bound(code), [])
        # An explicit +0 is still arithmetic on a heap index.
        self.assertEqual(self.bound(field(code, 19887, 12, vbr6(53), vbr6(50))), [])
        # Replace the sum or the unrelated TEXCOORD with the direct extract.
        for pos, old, new, create, annotation, call, coords in (
            (19979, 1, 2, 19903, 19997, 20499, (0, 1)),
            (20167, 11, 4, 20091, 20185, 20771, (1, 0)),
        ):
            trace = self.enabled(field(code, pos, 6, old, new))
            image, index = trace["word_reads"]
            self.assertEqual(index["byte_offset"], 24)
            op, = image["bound_arrays"][0]["operations"]
            self.check_op(trace, op, "sample", create, annotation, call, word=index, coords=coords)

    def test_feature_record_count_and_size(self):
        code = shader("heap_samp_mixed")
        # Rebuild the part directory to vary SFI0 without breaking DXBC framing.
        starts = struct.unpack_from("<6I", code, 32)
        parts = [code[a:b] for a, b in zip(starts, (*starts[1:], len(code)))]
        self.assertEqual(parts[0], struct.pack("<4sIQ", b"SFI0", 8, 1 << 26))
        for sizes in ((), (4,), (12,), (8, 8), (4, 8), (8, 12)):
            with self.subTest(sizes=sizes):
                features = [struct.pack("<4sI", b"SFI0", n) + parts[0][8:].ljust(n, b"\0")[:n] for n in sizes]
                chunks = features + parts[1:]
                data = bytearray(code[:24]) + bytearray(8 + 4 * len(chunks))
                for i, chunk in enumerate(chunks):
                    struct.pack_into("<I", data, 32 + 4 * i, len(data))
                    data.extend(chunk)
                struct.pack_into("<II", data, 24, len(data), len(chunks))
                finite, = self.bound(data)
                self.assertEqual(finite["sampler"]["register"], 0)

    def test_entry_flags_must_belong_to_selected_entry(self):
        code = shader("heap_samp_mixed")
        default = self.trace(code)
        for label, changed in (
            ("SFI0 flag", field(code, 64 * 8 + 26, 1, 1, 0)),
            ("entry flag", field(code, 11341 + 36, 1, 1, 0)),
            ("absent entry properties", field(code, 13822, 12, vbr6(51), 0x20)),
            ("different property tag", field(code, 13759, 6, 10, 3)),
            ("i32 instead of i64", field(code, 13765, 12, vbr6(50), vbr6(45))),
        ):
            with self.subTest(field=label):
                self.assertEqual(self.enabled(changed), default)

    def test_sampler_mode_and_properties_are_per_operation(self):
        code = shader("gather_heap_sampler")
        ordinary, comparison = self.bound(code)
        for label, pos, old, new, remaining in (
            ("comparison sampler on Gather", 20221, 6, 4, comparison),
            ("ordinary sampler on GatherCmp", 20487, 9, 11, ordinary),
            ("ordinary heap selector", 19613, 20, 19, comparison),
            ("comparison heap selector", 19807, 22, 21, ordinary),
            ("ordinary first property", 19713, 15, 14, comparison),
            ("comparison first property", 19907, 16, 17, ordinary),
            ("ordinary second property", 18810, 12, 13, comparison),
            ("comparison second property", 18844, 12, 13, ordinary),
        ):
            with self.subTest(field=label):
                self.assertEqual(self.bound(field(code, pos, 6, old, new)), [remaining])

    def test_unproven_handles_and_operands(self):
        code = shader("sample_heap_sampler")
        for label, pos, old, new in (
            ("undefined index", 19099, 1, 26),
            ("resource heap", 19105, 17, 16),
            ("unannotated sampler", 19501, 4, 5),
            ("texture as sampler", 19501, 4, 1),
            ("sampler as texture", 19495, 1, 4),
        ):
            with self.subTest(field=label):
                self.assertEqual(self.bound(field(code, pos, 6, old, new)), [])
        # Replace i1 true and null with undef and integer zero.
        undefined = field(code, 18246, 28, 0x23035, 0x50033)
        self.assertEqual(self.bound(undefined), [])
        # Keep the arena's false flag intact. Reuse output column 2 in
        # storeOutput and repurpose the i8 3 constant as i1 true for the
        # selector. Only the last change gives nonUniformIndex an undef.
        changed = field(undefined, 20151, 6, 28, 29)
        changed = field(changed, 18224, 22, 0xc4065, 0xd4c4)
        changed = field(changed, 19105, 6, 17, 18)
        self.assertEqual(self.bound(changed), self.bound(code))
        self.assertEqual(self.bound(field(changed, 19111, 6, 16, 17)), [])

    def test_malformed_heap_calls_keep_ordinary_inspection(self):
        code = shader("sample_heap_sampler")
        for label, pos, width, old, new in (
            ("declared index", 5761, 6, 3, 7),
            ("declared selector", 5767, 6, 12, 3),
            ("declared non-uniform", 5773, 6, 12, 3),
            ("opcode 217", 18130, 8, 180, 178),
            ("out of range i1", 18250, 8, 3, 4),
            ("boolean index", 19099, 6, 1, 17),
            ("integer selector", 19105, 6, 17, 1),
            ("integer non-uniform", 19111, 6, 16, 1),
            ("forward reference", 19099, 6, 1, 0),
        ):
            with self.subTest(field=label):
                self.member.write_bytes(master(field(code, pos, width, old, new)))
                self.assertNotIn("pixel_shader", self.run_cli("mmtr", *self.options)["comparison"])
                self.run_cli("mmtr", *self.options, "--trace-ps", 0, 0, OPTION, status=1)

    def test_exact_suffix_and_single_member_required(self):
        self.member.write_bytes(master(shader("sample_heap_sampler")))
        trace = ("--trace-ps", 0, 0)
        for args in ((OPTION,), (OPTION, *trace), (*trace, OPTION, OPTION), (*trace, OPTION, 0),
                     (*trace, OPTION + "=1"), ("--trace-ps", 0, OPTION)):
            with self.subTest(args=args):
                self.run_cli("mmtr", *self.options, *args, status=2)
        for target, program in ((0, 1), (-1, 0), (0, "0x0")):
            self.run_cli("mmtr", *self.options, "--trace-ps", target, program, OPTION, status=1)
        self.run_cli("mmtr", self.member, "--profile", "sf6-reasy", *trace, OPTION, status=2)
        args = ["mmtrs", self.family, *self.options]
        self.run_cli(*args, *trace, OPTION, status=2)
        self.run_cli(*args, "--inspect-members", *trace, OPTION, status=2)


if __name__ == "__main__":
    SamplerHeap.cli = Path(sys.argv.pop(1)).resolve()
    unittest.main()
