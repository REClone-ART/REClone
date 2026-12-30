"""Static DXIL status checks refer to their exact resource results, never a residency value."""
from pathlib import Path
import sys
import unittest

from sf6_dxil import TraceCase, VERSIONS, MASTER, family, field, fixture, master, shader


class AccessStatus(TraceCase):
    def check_operation(self, trace, op, kind, call, *checks):
        # Record coordinates below are relative to the generated DXBC payload.
        base = 8 * trace["payload_offset"]
        self.assertEqual((op["kind"], op["bit_offset"]), (kind, base + call))
        if checks:
            self.assertEqual(op["access_checks"], [
                {"extract_bit": base + extract, "check_bit": base + check} for extract, check in checks
            ])
        else:
            self.assertNotIn("access_checks", op)
        if kind in ("textureLoad", "rawBufferLoad", "getDimensions"):
            self.assertEqual(set(op), {"kind", "bit_offset"} | ({"access_checks"} if checks else set()))

    def bound(self, code):
        trace = self.trace(code)
        word, = trace["word_reads"]
        texture, = word["bound_arrays"]
        return trace, texture["operations"]

    def test_direct_and_bit_coordinates(self):
        for version in VERSIONS:
            self.member.unlink(missing_ok=True)
            self.member = self.member.with_suffix("." + str(version))
            self.member.write_bytes(master(shader("status_direct"), target=2))
            args = ["mmtr", self.member, *self.options]
            report = self.run_cli(*args, "--trace-ps", 2, 0)
            trace = report["comparison"].pop("pixel_shader")
            self.assertEqual(report, self.run_cli(*args))
            word, = trace["word_reads"]
            self.assertEqual((word["byte_offset"], word["lane"], word["descriptor"]), (20, 1, 0))
            texture, = word["bound_arrays"]
            self.assertTrue(texture["matches_slot"])
            op, = texture["operations"]
            self.check_operation(trace, op, "sample", 19871, (20131, 20159))
            self.assertEqual((op["coordinates"], op["offsets"], op["clamp"]), ([0, 0], [0, 0], 0))

    def test_redirected_comparison_gather_and_raw_load(self):
        levels = (((0,), (0,)), ((), (0,)), ((), ()))
        self.mdf.write_bytes(fixture(last_levels=levels, last_buffer="Mask"))
        for version in VERSIONS:
            self.member = self.member.with_suffix("." + str(version))
            self.family = self.family.with_suffix("." + str(version))
            self.family.write_bytes(family((MASTER, MASTER, MASTER)))
            self.member.write_bytes(master(shader("status_redirect")))
            for level in range(3):
                args = ["mmtrs", self.family, *self.options, "--level", level, "--member", self.member]
                report = self.run_cli(*args, "--trace-ps", 0, 0)
                members = report["members"]
                self.assertEqual([i for i, m in enumerate(members) if "comparison" in m], [level])
                trace = members[level]["comparison"].pop("pixel_shader")
                self.assertEqual(report, self.run_cli(*args))
                a, b = trace["word_reads"]
                self.assertEqual((a["byte_offset"], b["byte_offset"]), (32, 36))
                image, = a["bound_arrays"]
                data, = b["bound_arrays"]
                self.assertEqual((image["matches_slot"], data["matches_slot"]), (level == 0, level == 0))
                gather, = image["operations"]
                load, = data["operations"]
                self.check_operation(trace, gather, "textureGatherCmp", 21087, (21353, 21381))
                self.assertEqual((gather["channel"], gather["compare_value"]), (1, 0.25))
                self.check_operation(trace, load, "rawBufferLoad", 21695, (21859, 21887))

    def test_sampling_modes(self):
        trace, (level, bias, grad) = self.bound(shader("status_samples"))
        self.check_operation(trace, level, "sampleLevel", 21021, (21293, 21321))
        self.check_operation(trace, bias, "sampleBias", 21409, (21705, 21733))
        self.check_operation(trace, grad, "sampleGrad", 21821, (22195, 22223))
        trace, (cmp, zero) = self.bound(shader("status_comparison"))
        self.check_operation(trace, cmp, "sampleCmp", 20203, (20391, 20419))
        self.check_operation(trace, zero, "sampleCmpLevelZero", 20507, (20689, 20717))

    def test_four_offsets_use_first_result(self):
        code = shader("status_multi")
        # DXC extracts status after all four gathers. Redirect only the
        # extract to the third producer to distinguish identity from order.
        for data, index in ((code, 0), (field(code, 20761, 6, 8, 4), 2)):
            trace, ops = self.bound(data)
            self.assertEqual([op["offsets"] for op in ops], [[-1, 2], [3, 4], [-5, 6], [7, 8]])
            for i, bit in enumerate((20023, 20199, 20381, 20563)):
                pairs = [(20745, 20773)] if i == index else []
                self.check_operation(trace, ops[i], "textureGather", bit, *pairs)

    def test_heap_dimensions_and_loads(self):
        trace = self.trace(shader("status_heap"))
        a, b = trace["word_reads"]
        size, load = a["handles"][0]["operations"]
        raw, = b["handles"][0]["operations"]
        self.check_operation(trace, size, "getDimensions", 18485)
        self.check_operation(trace, load, "textureLoad", 18607, (18885, 18913))
        self.check_operation(trace, raw, "rawBufferLoad", 19001, (19165, 19193))

    def test_integer_results(self):
        trace, (load, gather) = self.bound(shader("status_integer"))
        self.check_operation(trace, load, "textureLoad", 20479, (20757, 20785))
        self.check_operation(trace, gather, "textureGatherCmp", 20967, (21239, 21267))
        self.assertEqual(gather["channel"], 2)

    def test_status_only_and_select(self):
        # ZExt survives without any color extraction. Four select users of
        # the same i1 check still give just one check on the sample.
        trace, (load,) = self.bound(shader("status_zext"))
        self.check_operation(trace, load, "textureLoad", 19101, (19255, 19283))
        trace, (op,) = self.bound(shader("status_select"))
        self.check_operation(trace, op, "sample", 19871, (20131, 20159))

    def test_unrelated_arena_status(self):
        trace, (load,) = self.bound(shader("status_arena"))
        self.assertEqual(trace["word_reads"][0]["lane"], 1)
        self.check_operation(trace, load, "textureLoad", 19211)

    def test_mixed_and_repeated_checks(self):
        code = shader("status_mixed")
        # A fixed texture has its own check between the first and second
        # material loads. The second material load has none.
        trace, (first, middle, last) = self.bound(code)
        self.check_operation(trace, first, "textureLoad", 19585, (19851, 19879))
        self.check_operation(trace, middle, "textureLoad", 20449)
        self.check_operation(trace, last, "textureLoad", 20733, (21017, 21045))
        # The last check now reads the first extract. Its original extract
        # remains in the stream but has no check.
        trace, (first, middle, last) = self.bound(field(code, 21127, 6, 1, 21))
        self.check_operation(trace, first, "textureLoad", 19585, (19851, 19879), (19851, 21045))
        self.check_operation(trace, middle, "textureLoad", 20449)
        self.check_operation(trace, last, "textureLoad", 20733)
        # A second extraction from the same producer is distinct too.
        trace, (first, middle, last) = self.bound(field(code, 21033, 6, 5, 25))
        self.check_operation(trace, first, "textureLoad", 19585, (19851, 19879), (21017, 21045))
        self.check_operation(trace, middle, "textureLoad", 20449)
        self.check_operation(trace, last, "textureLoad", 20733)

    def test_malformed_checks_and_consumers(self):
        direct = shader("status_direct")
        integer = shader("status_integer")
        select = shader("status_select")
        zext = shader("status_zext")
        for label, code in (
            ("wrong opcode", field(direct, 18622, 8, 142, 144)),
            ("declared result", field(direct, 6427, 6, 18, 3)),
            ("declared status", field(direct, 6439, 6, 3, 7)),
            ("invalid lane", field(direct, 20153, 6, 4, 5)),
            ("float color", field(direct, 20235, 6, 1, 2)),
            *((f"integer data lane {i}", field(integer, 20779, 6, 4, i)) for i in range(4)),
            ("unrelated material word", field(direct, 20235, 6, 1, 11)),
            ("arithmetic result", field(direct, 20235, 6, 1, 10)),
            ("integer constant", field(direct, 20235, 6, 1, 31)),
            ("forward reference", field(direct, 20235, 6, 1, 0)),
            ("dimensions result", field(shader("status_heap"), 18995, 6, 1, 7)),
            ("uitofp source", field(direct, 20245, 6, 1, 2)),
            ("uitofp destination", field(direct, 20251, 6, 7, 3)),
            ("signed conversion", field(direct, 20257, 4, 5, 6)),
            ("zext source", field(zext, 19369, 6, 1, 2)),
            ("zext destination", field(zext, 19375, 6, 3, 7)),
            ("sign extension", field(zext, 19381, 4, 1, 2)),
            ("select condition", field(select, 20269, 6, 1, 2)),
            ("self-referencing select", field(select, 20269, 6, 1, 0)),
            ("select arm", field(select, 20263, 6, 26, 2)),
            ("select boolean arm", field(select, 20257, 6, 6, 1)),
        ):
            with self.subTest(field=label):
                self.member.write_bytes(master(code))
                self.assertNotIn("pixel_shader", self.run_cli("mmtr", *self.options)["comparison"])
                self.run_cli("mmtr", *self.options, "--trace-ps", 0, 0, status=1)


if __name__ == "__main__":
    AccessStatus.cli = Path(sys.argv.pop(1)).resolve()
    unittest.main()
