"""Generated, single-image TEX.34 chains with equal counts and a one-level shift."""
import json
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import unittest

CLI = sys.argv.pop(1)
PROFILE = ("--profile", "re3-rt")


def solid(red=0, alpha=0):
    # BC7 mode 6. Equal endpoints with zero p-bits produce even channel values.
    bits = 64 | ((red // 2 * 129) << 7) | ((alpha // 2 * 129) << 49)
    return bits.to_bytes(16, "little")


def chain(resident, n=3, kind=12, fmt=98, dims=(5, 3)):
    scale = 1 if resident else 2
    w, h = (d * scale for d in dims)
    flags = (kind << 7) | int(resident)
    data = bytearray(struct.pack("<4sI3H2B4IQ", b"TEX\0", 34, w, h, 1, 1, n * 16,
                                 fmt, 0xffffffff, 0, flags, 0))
    data += bytes(16 * n)
    levels = []
    for m in range(n):
        pitch = ((w + 3) // 4) * 16
        size = pitch * ((h + 3) // 4)
        offset = len(data)
        struct.pack_into("<QII", data, 40 + m * 16, offset, pitch, size)
        levels.append(dict(width=w, height=h, pitch=pitch, size=size, offset=offset))
        data += solid(2 * (m + int(resident))) * (size // 16)
        w, h = max(1, w // 2), max(1, h // 2)
    return data, dict(flags=flags, mips=n, levels=levels, unmatched_mip=n - 1 if resident else 0)


class Overlap(unittest.TestCase):
    def invoke(self, a, b, *, action="compare-overlap", args=PROFILE, suffixes=(34, 34), fail=False):
        with tempfile.TemporaryDirectory() as tmp:
            low = Path(tmp) / f"a.tex.{suffixes[0]}"
            high = Path(tmp) / f"b.tex.{suffixes[1]}"
            low.write_bytes(a)
            high.write_bytes(b)
            r = subprocess.run([CLI, "tex", action, low, high, *args], capture_output=True, timeout=30)
            self.assertEqual(r.returncode, int(fail), r.stderr)
            self.assertEqual((low.read_bytes(), high.read_bytes()), (a, b))
            if fail:
                self.assertEqual(r.stdout, b"")
                self.assertTrue(r.stderr)
                return
            self.assertEqual(r.stderr, b"")
            return json.loads(r.stdout)

    def test_overlap(self):
        for n in (2, 4, 8, 12):
            with self.subTest(mips=n):
                width = 2048 if n == 12 else 129
                a, low = chain(True, n, dims=(width, 1))
                b, high = chain(False, n, dims=(width, 1))
                x = self.invoke(a, b)
                self.assertEqual((x["profile"], x["version"], x["format"]), ("re3-rt", 34, 98))
                self.assertEqual((x["stored_type"], x["type_value"], x["type_name"]), (12, 12, "NormalRoughness"))
                self.assertEqual((x["leading_mips"], x["resident"], x["companion"]), (1, low, high))
                self.assertNotIn("encoded_equal", x)
                self.assertNotIn("decoded_equal", x)
                report = x["overlap"]
                self.assertTrue(report["encoded_equal"] and report["decoded_equal"])
                self.assertEqual([(t["mip"], t["companion_mip"]) for t in report["levels"]],
                                 [(i, i + 1) for i in range(n - 1)])
                self.assertEqual(report["totals"]["pixels"], sum(width >> i for i in range(n - 1)))
                self.assertEqual(report["totals"]["blocks"], sum(r["size"] // 16 for r in low["levels"][:-1]))

    def test_clipped_differences(self):
        a, low = chain(True, kind=31)
        b, high = chain(False, kind=31)
        # A different selector encoding at 2x1, then three logical pixels at the right edge of 5x3.
        a[low["levels"][1]["offset"] + 15] ^= 128
        x = self.invoke(a, b)
        self.assertEqual((x["stored_type"], x["type_value"], x["type_name"]), (31, None, None))
        self.assertFalse(x["overlap"]["encoded_equal"])
        self.assertTrue(x["overlap"]["decoded_equal"])
        off = high["levels"][1]["offset"] + 16
        b[off:off + 16] = solid(42, 80)
        report = self.invoke(a, b)["overlap"]
        self.assertFalse(report["decoded_equal"])
        self.assertEqual(report["totals"], dict(blocks=3, changed_blocks=2, pixels=17, changed_pixels=3,
                                                changed_channels=[3, 0, 0, 3], max_delta=[40, 0, 0, 80]))
        self.assertEqual([row["changed_pixels"] for row in report["levels"]], [3, 0])

    def test_dispatch(self):
        a, _ = chain(True)
        b, _ = chain(False)
        for action, args in (("compare", PROFILE), ("compare-array", PROFILE), ("pair", ()), ("pair", ("--layout",))):
            self.invoke(a, b, action=action, args=args, fail=True)
        for args in ((), ("--profile",), ("--profile", "re3-legacy"), ("--profile", "re2-rt"),
                     PROFILE + ("--layout",), PROFILE + ("--storage", "inline")):
            self.invoke(a, b, args=args, fail=True)
        for suffixes in ((10, 34), (34, 190820018), ("034", 34), (34, "34.stm")):
            self.invoke(a, b, suffixes=suffixes, fail=True)
        self.invoke(b, a, fail=True)
        same_shape = a.copy()
        same_shape[28] &= 0xfe
        self.invoke(a, same_shape, fail=True)
        self.invoke(a, chain(False, kind=11)[0], fail=True)
        for options in (dict(n=1), dict(fmt=99), dict(dims=(1, 1))):
            self.invoke(chain(True, **options)[0], chain(False, **options)[0], fail=True)
        # A conventional one-extra-level pair continues to use the previous comparison.
        shorter, _ = chain(True, n=2)
        self.assertTrue(self.invoke(shorter, b, action="compare")["encoded_equal"])
        self.invoke(shorter, b, fail=True)

    def test_validate_both_endpoints(self):
        a, low = chain(True)
        b, high = chain(False)
        for data, layout in ((a, low), (b, high)):
            for i, row in enumerate(layout["levels"]):
                offset = row["offset"] + row["size"] - 16
                saved = data[offset]
                data[offset] = 0
                self.invoke(a, b, fail=True)
                data[offset] = saved
                for field in (7, 8, 12):
                    pos = 40 + 16 * i + field
                    data[pos] ^= 1
                    self.invoke(a, b, fail=True)
                    data[pos] ^= 1
            for pos in (4, 12, 14, 15, 20, 24, 28, 39):
                data[pos] ^= 1
                self.invoke(a, b, fail=True)
                data[pos] ^= 1
        for other in (b[:-1], b + b"\0", chain(False, n=2)[0]):
            self.invoke(a, other, fail=True)
        for pos in (8, 10):  # Rounding down after a shift would hide the extra texel.
            altered = b.copy()
            altered[pos] += 1
            self.invoke(a, altered, fail=True)
        a[29] |= 0x20
        b[29] |= 0x20
        self.invoke(a, b, fail=True)


if __name__ == "__main__":
    unittest.main()
