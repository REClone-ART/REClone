"""Generated, image-major TEX.34 arrays for the read-only RE3 RT comparison."""
import json
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import unittest

CLI = sys.argv.pop(1)
PROFILE = ("--profile", "re3-rt")


def solid(r=0, g=0, b=0, a=0):
    # BC7 mode 6 with identical endpoints, zero p-bits and zero indices.
    bits = 1 << 6
    for i, value in enumerate((r, g, b, a)):
        bits |= (value // 2) * 129 << (7 + 14 * i)
    return bits.to_bytes(16, "little")


def chain(images, extra, kind=12, fmt=98):
    mips = 2 + extra
    width, height = 5 << extra, 3 << extra
    flags = (kind << 7) | int(not extra)
    data = bytearray(struct.pack("<4sI3H2B4IQ", b"TEX\0", 34, width, height, 1, images, mips * 16,
                                 fmt, 0xffffffff, 0, flags, 0))
    data += bytes(images * mips * 16)
    levels = []
    for image in range(images):
        for mip in range(mips):
            w, h = max(1, width >> mip), max(1, height >> mip)
            pitch = ((w + 3) // 4) * 16
            size = pitch * ((h + 3) // 4)
            offset = len(data)
            struct.pack_into("<QII", data, 40 + 16 * len(levels), offset, pitch, size)
            levels.append(dict(image=image, mip=mip, width=w, height=h, pitch=pitch, offset=offset, size=size))
            data += solid(2 * image, 2 * max(0, mip - extra)) * (size // 16)
    return data, dict(flags=flags, mips=mips, levels=levels)


class Arrays(unittest.TestCase):
    def invoke(self, a, b, *, args=PROFILE, action="compare-array", fail=False, suffixes=(34, 34)):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            low = root / f"a.tex.{suffixes[0]}"
            high = root / f"b.tex.{suffixes[1]}"
            low.write_bytes(a)
            high.write_bytes(b)
            run = subprocess.run([CLI, "tex", action, low, high, *args], capture_output=True, timeout=30)
            self.assertEqual(run.returncode, int(fail), run.stderr)
            self.assertEqual(set(root.iterdir()), {low, high})
            self.assertEqual((low.read_bytes(), high.read_bytes()), (a, b))
            if fail:
                self.assertFalse(run.stdout)
                self.assertTrue(run.stderr)
                return None
            self.assertFalse(run.stderr)
            return json.loads(run.stdout)

    def test_image_order(self):
        for n in (32, 64):
            with self.subTest(images=n):
                a, low = chain(n, 0)
                b, high = chain(n, 2)
                # Change one leading block, one encoded-only index and the last column of a 5x3 mip.
                b[high["levels"][-4]["offset"] + 1] ^= 2
                b[high["levels"][3]["offset"] + 15] ^= 1
                pos = high["levels"][-2]["offset"] + 16
                b[pos:pos+16] = solid(2 * (n - 1), 0, 40, 80)
                x = self.invoke(a, b)
                self.assertEqual((x["profile"], x["version"], x["format"], x["images"], x["leading_mips"]),
                                 ("re3-rt", 34, 98, n, 2))
                self.assertEqual((x["stored_type"], x["type_value"], x["type_name"]), (12, 12, "NormalRoughness"))
                self.assertEqual((x["resident"], x["companion"]), (low, high))
                self.assertFalse(x["encoded_equal"])
                self.assertFalse(x["decoded_equal"])
                self.assertEqual(x["totals"], dict(blocks=3*n, pixels=17*n, changed_blocks=2, changed_pixels=3,
                                                   changed_channels=[0, 0, 3, 3], max_delta=[0, 0, 40, 80]))
                self.assertEqual(len(x["image_results"]), n)
                for i, image in enumerate(x["image_results"]):
                    self.assertEqual(image["image"], i)
                    self.assertEqual(image["encoded_equal"], i not in (0, n-1))
                    self.assertEqual(image["decoded_equal"], i != n-1)
                    self.assertEqual(image["totals"]["changed_pixels"], 3 if i == n-1 else 0)
                    self.assertEqual([(m["mip"], m["companion_mip"], m["changed_blocks"]) for m in image["levels"]],
                                     [(0, 2, int(i == n-1)), (1, 3, int(i == 0))])
                self.invoke(a, b, action="pair", args=(), fail=True)

    def test_same_payload_and_dispatch(self):
        a, _ = chain(32, 0, 31)
        b, _ = chain(32, 2, 31)
        x = self.invoke(a, b)
        self.assertTrue(x["encoded_equal"] and x["decoded_equal"])
        self.assertEqual((x["stored_type"], x["type_value"], x["type_name"]), (31, None, None))
        self.assertEqual(self.invoke(a, b, action="pair", args=())["shared_levels"], 64)
        self.invoke(a, b, action="pair", args=("--layout",), fail=True)
        self.invoke(a, b, action="compare", fail=True)
        for args in ((), ("--profile",), ("--profile", "re3-legacy"), ("--profile", "re2-rt"),
                     PROFILE + ("--layout",), PROFILE + ("--storage", "inline")):
            self.invoke(a, b, args=args, fail=True)
        for suffixes in ((10, 34), (34, 190820018), (190820018, 190820018)):
            self.invoke(a, b, suffixes=suffixes, fail=True)

    def test_reject_invalid_later_images(self):
        a, low = chain(32, 0)
        b, high = chain(32, 2)
        b[high["levels"][2]["offset"] + 1] ^= 2  # A real difference before the invalid row.
        for data, layout in ((a, low), (b, high)):
            for row in layout["levels"][-layout["mips"]:]:
                offset = row["offset"] + row["size"] - 16
                mode = data[offset]
                data[offset] = 0
                self.invoke(a, b, fail=True)
                data[offset] = mode
            last = 40 + (len(layout["levels"]) - 1) * 16
            for offset in (4, 12, 14, 15, 20, 24, 28, 39, last, last+7, last+8, last+12):
                data[offset] ^= 1
                self.invoke(a, b, fail=True)
                data[offset] ^= 1
        for other in (b[:-1], b + b"\0", chain(64, 2)[0], chain(32, 1)[0], chain(32, 3)[0],
                      chain(32, 2, 11)[0]):
            self.invoke(a, other, fail=True)
        # Widths 5 and 6 have identical BC7 footprints at both resident levels.
        wrong_size = a.copy()
        wrong_size[8] = 6
        self.invoke(wrong_size, b, fail=True)
        for mask in (0x10, 0x20):  # Matching unsupported flag bits 12 and 13.
            bad_low, bad_high = a.copy(), b.copy()
            bad_low[29] |= mask
            bad_high[29] |= mask
            self.invoke(bad_low, bad_high, fail=True)
        for n, fmt in ((1, 98), (9, 98), (33, 98), (32, 99)):
            self.invoke(chain(n, 0, fmt=fmt)[0], chain(n, 2, fmt=fmt)[0], fail=True)


if __name__ == "__main__":
    unittest.main()
