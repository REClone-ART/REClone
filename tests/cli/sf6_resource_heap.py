"""Verify resource heap index flags in generated PS 6.6 programs."""
from copy import deepcopy
from pathlib import Path
import sys
import unittest

from sf6_dxil import TraceCase, MASTER, VERSIONS, family, field, fixture, master, shader
from sf6_sample_bias import vbr6


RESOURCE = "--trace-resource-heap"
SAMPLER = "--trace-sampler-heap"


class ResourceHeap(TraceCase):
    def compare(self, code, *, target=0, level=None, sampler=False):
        self.member.write_bytes(master(code, target=target))
        if level is None:
            args = ["mmtr", self.member, *self.options]
        else:
            args = ["mmtrs", self.family, *self.options, "--level", level, "--member", self.member]
        args.extend(("--trace-ps", target, 0))
        extra = [SAMPLER] if sampler else []
        previous = self.run_cli(*args, *extra)
        report = self.run_cli(*args, RESOURCE, *extra)
        if sampler:
            self.assertEqual(self.run_cli(*args, SAMPLER, RESOURCE), report)
        row = report if level is None else report["members"][level]
        trace = deepcopy(row["comparison"]["pixel_shader"])
        for word in row["comparison"]["pixel_shader"]["word_reads"]:
            for handle in word["handles"]:
                if "non_uniform" in handle:
                    self.assertIs(type(handle.pop("non_uniform")), bool)
        self.assertEqual(report, previous)
        return trace

    def test_independent_flags_and_positions(self):
        for version in VERSIONS:
            self.member = self.member.with_suffix("." + str(version))
            trace = self.compare(shader("resource_pair"), target=2)
            base = trace["payload_offset"] * 8
            image, data = trace["word_reads"]
            for word, offset, flag, create, annotation, call, kind in (
                (image, 20, True, 17481, 17575, 17845, "textureLoad"),
                (data, 24, False, 17663, 17757, 18123, "rawBufferLoad"),
            ):
                self.assertEqual(word["byte_offset"], offset)
                handle, = word["handles"]
                self.assertIs(handle["non_uniform"], flag)
                self.assertTrue(handle["matches_slot"])
                self.assertEqual((handle["create_bit"], handle["annotation_bit"]), (base + create, base + annotation))
                self.assertEqual(handle["operations"], [dict(kind=kind, bit_offset=base + call)])

    def test_redirected_slots_do_not_supply_the_flag(self):
        levels = (((0,), (0,)), ((), (0,)), ((), ()))
        self.mdf.write_bytes(fixture(last_levels=levels, last_buffer="Mask"))
        for version in VERSIONS:
            self.family = self.family.with_suffix("." + str(version))
            self.member = self.member.with_suffix("." + str(version))
            self.family.write_bytes(family((MASTER,) * 3))
            for level in range(3):
                words = self.compare(shader("resource_redirect"), level=level)["word_reads"]
                self.assertEqual([w["byte_offset"] for w in words], [32, 36])
                for word, flag in zip(words, (False, True)):
                    handle, = word["handles"]
                    self.assertIs(handle["non_uniform"], flag)
                    self.assertIs(handle["matches_slot"], level == 0)

    def test_shared_create_and_shared_index_are_distinct(self):
        # DXC emits one creation and two annotations for this source.
        word, = self.compare(shader("resource_shared"))["word_reads"]
        image, data = word["handles"]
        self.assertEqual(image["create_bit"], data["create_bit"])
        self.assertNotEqual(image["annotation_bit"], data["annotation_bit"])
        self.assertEqual([image["non_uniform"], data["non_uniform"]], [True, True])
        self.assertEqual([image["matches_slot"], data["matches_slot"]], [True, False])
        # Feed two separate creations the same index. Their flags still differ.
        changed = field(shader("resource_pair"), 17557, 6, 2, 1)
        first, second = self.compare(changed)["word_reads"]
        self.assertEqual(first["handles"], [])
        image, data = second["handles"]
        self.assertNotEqual(image["create_bit"], data["create_bit"])
        self.assertEqual([image["non_uniform"], data["non_uniform"]], [True, False])

    def test_sampler_and_resource_options_are_independent(self):
        for name, flag in (("resource_dual", True), ("heap_samp_dual", False)):
            code = shader(name)
            image, index = self.compare(code)["word_reads"]
            handle, = image["handles"]
            self.assertIs(handle["non_uniform"], flag)
            self.assertEqual(handle["operations"], [])
            self.assertEqual(index["handles"], [])
            image, index = self.compare(code, sampler=True)["word_reads"]
            handle, = image["handles"]
            self.assertIs(handle["non_uniform"], flag)
            query, level = handle["operations"]
            self.assertEqual(level["lod_query_bit"], query["bit_offset"])
            self.assertEqual(len(level["access_checks"]), 1)
            for op in (query, level):
                self.assertIs(op["sampler"]["non_uniform"], not flag)
                self.assertEqual(op["sampler"]["extract_bit"], index["extract_bit"])

    def test_declarations_gate_only_their_own_evidence(self):
        code = shader("heap_samp_dual")
        # SFI0 and the VBR8 entry flags each carry two adjacent bits.
        for pos in (64 * 8 + 25, 11341 + 35):
            for mask in range(4):
                with self.subTest(pos=pos, mask=mask):
                    changed = field(code, pos, 2, 3, mask)
                    word = self.compare(changed, sampler=True)["word_reads"][0]
                    handle, = word["handles"]
                    bound, = word["bound_arrays"]
                    self.assertEqual("non_uniform" in handle, bool(mask & 1))
                    self.assertEqual(len(handle["operations"]), 2 if mask == 3 else 0)
                    self.assertEqual(len(bound["operations"]), 1 if mask & 2 else 0)
                    self.assertIs(bound["non_uniform"], False)
        # A plain texture load and raw load still have their original handles.
        pair = shader("resource_pair")
        previous = self.trace(pair)
        for label, changed in (
            ("SFI0 flag", field(pair, 64 * 8 + 25, 1, 1, 0)),
            ("entry flag", field(pair, 9577 + 35, 1, 1, 0)),
            ("no SFI0", field(pair, 56 * 8, 32, int.from_bytes(b"SFI0", "little"), 0)),
            ("different property tag", field(pair, 11506, 6, 10, 3)),
            ("i32 instead of i64", field(pair, 11512, 12, vbr6(41), vbr6(36))),
            ("no entry properties", field(pair, 11569, 12, vbr6(42), 0x20)),
        ):
            with self.subTest(field=label):
                self.assertEqual(self.compare(changed), previous)

    def test_unproven_operands(self):
        code = shader("resource_pair")
        # Replace the i1 zero/true pair with undef/zero and redirect all
        # selectors and flags to the new zero before testing each undef.
        zeros = field(code, 16762, 28, 0x350023, 0x50033)
        for pos, old in ((17054, 6), (17563, 14), (17745, 16), (17751, 16)):
            zeros = field(zeros, pos, 6, old, old - 1)
        words = self.compare(zeros)["word_reads"]
        self.assertEqual([w["handles"][0]["non_uniform"] for w in words], [False, False])
        for changed in (field(zeros, 17569, 6, 13, 14), field(zeros, 17563, 6, 13, 14),
                        field(code, 17563, 6, 14, 13), field(code, 17557, 6, 2, 28)):
            image, raw = self.compare(changed)["word_reads"]
            self.assertEqual(image["handles"], [])
            self.assertEqual(raw, words[1])
        modified = shader("modified_index")
        for changed in (modified, field(modified, 17233, 12, vbr6(41), vbr6(38))):
            self.assertEqual(self.compare(changed)["word_reads"][0]["handles"], [])

    def test_malformed_calls_leave_ordinary_inspection_available(self):
        code = shader("resource_pair")
        for pos, width, old, new in (
            (16606, 16, 0x3b4, 0x3b2),  # wrong opcode
            (16782, 8, 3, 4),           # invalid i1
            (17557, 6, 2, 0),           # forward reference
            (17557, 6, 2, 13),          # boolean index
            (17563, 6, 14, 1),          # integer selector
            (17569, 6, 13, 1),          # integer flag
        ):
            with self.subTest(pos=pos, value=new):
                self.member.write_bytes(master(field(code, pos, width, old, new)))
                self.assertNotIn("pixel_shader", self.run_cli("mmtr", *self.options)["comparison"])
                self.run_cli("mmtr", *self.options, "--trace-ps", 0, 0, RESOURCE, status=1)

    def test_require_exact_suffix_on_one_selected_member(self):
        self.member.write_bytes(master(shader("resource_pair")))
        trace = ("--trace-ps", 0, 0)
        for args in ((RESOURCE,), (RESOURCE, *trace), (*trace, RESOURCE, RESOURCE),
                     (*trace, RESOURCE, SAMPLER, RESOURCE), (*trace, SAMPLER, RESOURCE, SAMPLER),
                     (*trace, RESOURCE + "=1"), (*trace, RESOURCE, 0), ("--trace-ps", 0, RESOURCE)):
            self.run_cli("mmtr", *self.options, *args, status=2)
        self.run_cli("mmtr", self.member, "--profile", "sf6-reasy", *trace, RESOURCE, status=2)
        self.run_cli("mmtrs", self.family, *self.options, *trace, RESOURCE, status=2)
        self.run_cli("mmtrs", self.family, *self.options, "--inspect-members", *trace, RESOURCE, status=2)


if __name__ == "__main__":
    ResourceHeap.cli = Path(sys.argv.pop(1)).resolve()
    unittest.main()
