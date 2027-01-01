"""Generated materials for the explicit packed MDF2 profiles outside SF6."""
from collections import namedtuple
from pathlib import Path
import struct
import sys
import unittest

from mdf21_read import Mdf21Case


# Independent expected suffixes. The multi-version profiles retain both
# MMTR candidates even when a dictionary happens to list just one of them.
Route = namedtuple("Route", "suffix width game mmtr tex rtex dictionary", defaults=[None])
ROUTES = {
    "re7": Route(6, 72, "re7", 69, 8, 4, "re7-legacy"),
    "resistance": Route(13, 64, "reresistance", 1905100741, 190820018, 4, "reresistance"),
    "ggr": Route(16, 64, "ggr", 2003272996, 25, 5),
    "cas": Route(19, 80, "cas", 2101120001, 30, 5),
    "mhrise-demo": Route(19, 80, "mhrise", 2109301553, 28, 5),
    "reverse-beta": Route(19, 80, "reverse", 2011178797, 30, 5),
    "reverse": Route(20, 80, "reverse", 2108110001, 31, 5, "reverse"),
    "mhrise-sunbreak-demo": Route(23, 80, "mhrise", 220222100, 34, 5),
    "cas2": Route(24, 80, "cas2", 220128076, 34, 5),
    "exoprimal-beta": Route(30, 80, "exoprimal", 220325879, 35, 5),
    "exoprimal": Route(31, 100, "exoprimal", 221007878, 40, 5),
    "ghost-trick": Route(31, 100, "gtpd", 220624984, 35, 5),
    "re4": Route(32, 100, "re4", 221007879, 143221013, 5, "re4"),
    "aj-aat": Route(37, 100, "ajaat", 230612127, 719230324, 5),
    "dd2-ccs": Route(40, 100, "dd2ccs", 230815080, 760230703, 5),
    "dd2-old": Route(40, 100, "dd2old", (240112003, 240423143), 760230703, 5),
    "kunitsugami": Route(40, 100, "kunitsugami", 240312225, 231106777, 6, "kunitsugami"),
    "drdr": Route(40, 100, "drdr", 240405143, 240606151, 6, "drdr"),
    "mhws-beta": Route(45, 100, "mhws", 240718143, 240701001, 6),
    "mhws": Route(45, 100, "mhws", (240906211, 250206176), 241106027, 6, "mhws"),
    "o2": Route(46, 100, "o2", 240909130, 240701001, 6, "o2"),
    "mhst3": Route(49, 100, "mhst3", 250905804, 251111100, 6),
    "onimushawots-50": Route(50, 100, "onimushawots", (251112814, 260213795), 251111100, 6),
    "onimushawots": Route(51, 104, "onimushawots", 260605155, 251111100, 6, "onimushawots"),
    "dd2": Route(51, 108, "dd2", 260511270, 251211553, 6, "dd2"),
    "pragmata-demo": Route(51, 108, "pragmata", 251112995, 250813143, 6),
    "pragmata": Route(51, 108, "pragmata", 251112995, 251111100, 6, "pragmata"),
    "re9": Route(51, 108, "re9", 251112994, 250813143, 6, "re9"),
}
MASTER = r"Ch8\MasterMaterial\Master\Emissive.mmtr"
TEXTURES = {"Albedo": "Ch8/Props/Textures/C03_Mold01_Albm.tex",
            "Movie": "Ch8/Movie/RTex/Movie_320_240.rtex", "Absent": "Generated/Absent.tex"}
OPAQUE = 0xfedcba9876543210


def fixture(route, master=MASTER, pairs=None, slots=4, size=16, populated=1):
    """One material has descriptors. Empty pointer rules change at .40."""
    version, width = route.suffix, route.width
    if pairs is None:
        pairs = 2 if version >= 31 else int(version >= 19)
    stride = 24 if version == 6 else 32
    texture = 16 + width * 3
    prop = texture + 3 * stride
    gpbf = prop + 24
    data = bytearray(gpbf + 32 * pairs)
    struct.pack_into("<4sHHQ", data, 0, b"MDF\0", 1, 3, 0)
    first = {}

    def label(text):
        offset = first.setdefault(text, len(data))
        data.extend((text + "\0").encode("utf-16le"))
        return offset

    names = [(label(n), label(master)) for n in ("A", "B", "C")]
    for i, (name, path) in enumerate(TEXTURES.items()):
        offset = texture + stride * i
        struct.pack_into("<QIIQ", data, offset, label(name), 0x80000000 + i, 70, label(path))
        if version >= 13:
            struct.pack_into("<iI", data, offset + 24, -23, 0)
    relative = 65536 if version == 6 else 4
    if version == 6:
        size = relative + 12
        struct.pack_into("<QIIii", data, prop, label("Tint"), 3, 4, 2, relative)
    else:
        struct.pack_into("<QIIIHH", data, prop, label("Tint"), 3, 4, relative, 2, 0xfffe)
    for i in range(pairs):
        struct.pack_into("<QIIQII", data, gpbf + 32*i, label(f"Slot{i}"), 5, 6, label("Buffer"), 0, 1)
    base = len(data)
    data.extend(bytes(size))
    struct.pack_into("<ff", data, base + relative, -0.0, -2.5)
    if version >= 31:
        directory = len(data)
        data.extend(struct.pack("<4Q8i", directory+32, directory+44, directory+56, directory+60,
                                2, 2, 0, 2, 1, 0, 0, 0))

    for i, (name, path) in enumerate(names):
        row = 16 + width * i
        full = int(i == populated)
        head = (name, 0x80000010 + i)
        counts = (size * full, full)
        shader = (0x80000007, 0xa5a5a5a5)
        # If the first row is empty, the final empty row can point back
        # across the populated row. Otherwise its cursor stays at the end.
        advanced = i > populated and (version < 40 or populated == 0)
        tables = (prop + 24*advanced, texture + 3*stride*advanced)
        values = (base + size*(i > populated), path)
        if version == 6:
            struct.pack_into("<QIQ5I4Q", data, row, *head, OPAQUE, *counts, 3*full, *shader, *tables, *values)
        elif version < 19:
            struct.pack_into("<Q6I4Q", data, row, *head, *counts, 3*full, *shader, *tables, *values)
        else:
            n = (3*full, pairs*full, pairs*full)
            pointers = (*tables, gpbf + 32*pairs*advanced, *values)
            if version < 31:
                struct.pack_into("<Q8I5Q", data, row, *head, *counts, *n, *shader, *pointers)
            else:
                extra = (slots*full,) if width == 104 else ()
                flags = (0x89abcdef, OPAQUE) if width == 108 else (0x89abcdef,)
                fmt = {100: "<Q11I6Q", 104: "<Q12I6Q", 108: "<Q10IQI6Q"}[width]
                struct.pack_into(fmt, data, row, *head, *counts, *extra, *n, 9, *shader, *flags,
                                 2*full, *pointers, directory*full)
    return data


class PackedMaterials(Mdf21Case):
    def inspect(self, profile, data, status=0):
        source = self.src.with_suffix(f".{ROUTES[profile].suffix}")
        source.write_bytes(data)
        return self.invoke("materials", source, "--profile", profile, "--layout", status=status)

    def test_explicit_profiles(self):
        profiles = self.invoke("materials", "--profiles")["layout_profiles"]
        rows = {r["profile"]: r for r in profiles}
        existing = {"re2-legacy", "dmc5", "re3-legacy", "re8", "re2-rt", "re3-rt", "re7-rt",
                    "mhrise", "sf6-reasy", "sf6-viewer"}
        self.assertEqual(len(profiles), len(rows))
        self.assertEqual(set(rows), existing | ROUTES.keys())
        for name, route in ROUTES.items():
            with self.subTest(profile=name):
                row = rows[name]
                self.assertEqual((row["suffix"], row["row_size"], row["game"], row["dictionary"]),
                                 (route.suffix, route.width, route.game, route.dictionary))
                self.assertIs(row["inspection_only"], True)
        self.invoke("materials", "--profiles", "--layout", status=2)

    def test_material_keys_and_dictionaries(self):
        for name, route in ROUTES.items():
            with self.subTest(profile=name):
                doc = self.inspect(name, fixture(route))
                self.assertEqual(doc["profile"], name)
                root = "natives/x64/" if name == "re7" else "natives/stm/"
                master = root + "ch8/mastermaterial/master/emissive.mmtr"
                textures = {key: root + path.lower() for key, path in TEXTURES.items()}
                versions = route.mmtr if isinstance(route.mmtr, tuple) else (route.mmtr,)
                keys = {master: [f"{master}.{v}" for v in versions]}
                for key in textures.values():
                    keys[key] = [f"{key}.{route.rtex if key.endswith('.rtex') else route.tex}"]
                self.assertEqual(doc["key_candidates"], keys)
                self.assertEqual(doc["materials"], [
                    {"mdf_index": i, "name": label, "name_hash": 0x80000010 + i,
                     "master": master, "flags": 0xa5a5a5a5, "shader_type": 0x80000007,
                     "textures": textures if i == 1 else {},
                     "properties": {"Tint": [-0.0, -2.5]} if i == 1 else {}}
                    for i, label in enumerate("ABC")])
                if route.dictionary is None:
                    self.assertIsNone(doc["listed"])
                if name == "re7":
                    self.assertEqual(doc["listed"], {k: "generated/" not in k for v in keys.values() for k in v})
                elif doc["listed"] is not None:
                    self.assertEqual(set(doc["listed"]), {k for v in keys.values() for k in v})
                    self.assertTrue(all(isinstance(value, bool) for value in doc["listed"].values()))

    def test_packed_rows_and_raw_fields(self):
        for name, route in ROUTES.items():
            with self.subTest(profile=name):
                data = fixture(route)
                layout = self.inspect(name, data)["layout"]
                self.assertEqual((layout["suffix"], layout["revision"], layout["size"]),
                                 (route.suffix, 1, len(data)))
                a, b, c = rows = layout["rows"]
                self.assertEqual([r["offset"] for r in rows], [16, 16+route.width, 16+2*route.width])
                self.assertEqual(a["master_offset"], b["master_offset"])
                self.assertEqual(c["master_offset"], b["master_offset"])
                self.assertEqual(b["master_path"], MASTER)
                stride = 24 if route.suffix == 6 else 32
                end = 16 + 3*route.width
                prop = end + 3*stride
                pairs = 2 if route.suffix >= 31 else int(route.suffix >= 19)
                self.assertEqual([r["texture_table"] for r in rows], [end, end, end if route.suffix >= 40 else prop])
                self.assertEqual([r["property_table"] for r in rows],
                                 [prop, prop, prop if route.suffix >= 40 else prop+24])
                self.assertEqual(a["name_offset"], prop + 24 + pairs*32)
                self.assertEqual([t["offset"] for t in b["textures"]], [end, end+stride, end+2*stride])
                self.assertEqual([t["name"] for t in b["textures"]], list(TEXTURES))
                field, = b["properties"]
                self.assertEqual(field["component_bits"], [0x80000000, 0xc0200000])
                self.assertEqual(field["relative_offset"], 65536 if route.suffix == 6 else 4)
                self.assertEqual(field["value_offset"], b["value_offset"] + field["relative_offset"])
                self.assertEqual([r["value_offset"] for r in rows],
                                 [b["value_offset"], b["value_offset"], len(data) - (64 if pairs == 2 else 0)])
                if route.suffix == 6:
                    self.assertEqual(b["re7_unknown"], OPAQUE)
                    self.assertNotIn("component_locked", field)
                    self.assertNotIn("locked", b["textures"][0])
                else:
                    self.assertNotIn("re7_unknown", b)
                    self.assertEqual(field["component_locked"], 0xfffe)
                    self.assertEqual(b["textures"][0]["locked"], -23)
                if pairs:
                    self.assertEqual([r["gpbf_counts"] for r in rows], [[0, 0], [pairs, pairs], [0, 0]])
                    self.assertEqual([x["name"] for x in b["gpbf"]], [f"Slot{i}" for i in range(pairs)])
                    self.assertEqual(c["gpbf_offset"], prop+24 if route.suffix >= 40 else a["name_offset"])
                else:
                    self.assertFalse({"gpbf", "gpbf_counts", "gpbf_offset"} & b.keys())
                if route.suffix >= 31:
                    self.assertEqual((b["bake_count"], b["flags_b"]), (9, 0x89abcdef))
                    self.assertEqual((a["shader_lods"], a["lod_redirect"], a["lod_redirects"]), (0, 0, []))
                    self.assertEqual((b["shader_lods"], b["lod_redirect"]), (2, len(data)-64))
                    first, second = b["lod_redirects"]
                    self.assertEqual((first["texture_indices"], first["gpbf_indices"]), ([2, 0], [1, 0]))
                    self.assertEqual((second["texture_indices"], second["gpbf_indices"]), ([], []))
                    self.assertEqual(second["gpbf_indices_offset"], len(data)-4)
                else:
                    self.assertFalse({"flags_b", "bake_count", "shader_lods", "lod_redirects"} & b.keys())
                self.assertEqual(b.get("flags2"), OPAQUE if route.width == 108 else None)
                self.assertEqual(b.get("parameter_value_count"), 4 if route.width == 104 else None)

    def test_inspection_only(self):
        for profile, route in ROUTES.items():
            with self.subTest(profile=profile):
                path = self.src.with_suffix(f".{route.suffix}")
                path.write_bytes(fixture(route))
                self.src.write_bytes(path.read_bytes())  # Valid bytes with the wrong .21 suffix.
                self.invoke("materials", path, "--profile", profile, status=2)
                self.invoke("materials", self.src, "--profile", profile, "--layout", status=1)
                self.invoke("set-parameter", path, "--profile", profile, "--material", "B",
                            "--property", "Tint", "--component", 1, "--value", "3",
                            "--output", self.root / f"edited.mdf2.{route.suffix}", status=2)
                self.inspect(profile, fixture(route, master="Library/Family.mmtrs"), status=1)

    def test_incompatible_rows_and_reserved_float_count(self):
        onimusha = ROUTES["onimushawots"]
        for source, target in (("onimushawots-50", "onimushawots"), ("re9", "onimushawots"),
                               ("onimushawots", "re9"), ("onimushawots", "onimushawots-50")):
            with self.subTest(source=source, target=target):
                self.inspect(target, fixture(ROUTES[source]), status=1)
        # A leading gap and two components consume three float slots. The
        # allocation must fit the declared slots rounded up to 16 bytes.
        self.inspect("onimushawots", fixture(onimusha, slots=3))
        for slots, size in ((2, 16), (3, 12), (5, 16), (0x40000003, 16), (0xffffffff, 16)):
            with self.subTest(slots=slots, size=size):
                self.inspect("onimushawots", fixture(onimusha, slots=slots, size=size), status=1)

    def test_empty_table_cursors(self):
        # Both profiles use 100-byte rows. Mutate the last empty row's
        # pointers independently, retaining the other two valid cursors.
        for name in ("aj-aat", "dd2-old"):
            for field, start, end in ((52, 412, 436), (60, 316, 412), (68, 436, 500)):
                with self.subTest(profile=name, field=field):
                    data = fixture(ROUTES[name])
                    struct.pack_into("<Q", data, 216+field, start if name == "aj-aat" else end)
                    self.inspect(name, data, status=1)

    def test_first_empty_follows_nonempty(self):
        data = fixture(ROUTES["dd2-old"], populated=0)
        rows = self.inspect("dd2-old", data)["layout"]["rows"]
        for field, key, start, end in ((52, "property_table", 412, 436),
                                       (60, "texture_table", 316, 412),
                                       (68, "gpbf_offset", 436, 500)):
            self.assertEqual([r[key] for r in rows], [start, end, end])
            # Reusing the table start for both empty rows is still invalid.
            wrong = data.copy()
            for row in (116, 216):
                struct.pack_into("<Q", wrong, row + field, start)
            self.inspect("dd2-old", wrong, status=1)

    def test_malformed_descriptors_and_redirects(self):
        for name in ("cas", "mhrise-sunbreak-demo", "exoprimal-beta"):
            self.inspect(name, fixture(ROUTES[name], pairs=2), status=1)
        for name, changes in (
            # .6 has a 32-bit component count, an independent offset and no locks.
            ("re7", ((304+16, 0x10002), (304+20, 0xfffffffc))),
            ("resistance", ((208+28, 1), (304+20, 0xfffe0000), (304+16, 2))),
            ("cas", ((96+28, 0), (96+24, 0xffffffff), (96+56, 376+8))),
            # Relative to EOF, the final 64 bytes are the two-level directory and lists.
            ("re4", ((116+48, 0), (116+92, 0), (16+92, 1), (-32, 0xffffffff),
                     (-28, 3), (-24, 2), (-16, 2), (-4, 1), (-72, 0x7f800000))),
        ):
            for offset, word in changes:
                with self.subTest(profile=name, offset=offset):
                    data = fixture(ROUTES[name])
                    struct.pack_into("<I", data, offset, word)
                    self.inspect(name, data, status=1)
        for name in ("re7", "ggr", "cas", "re4", "onimushawots", "re9"):
            with self.subTest(profile=name):
                data = fixture(ROUTES[name])
                self.inspect(name, data + bytes(4), status=1)
                self.inspect(name, data[:-1], status=1)
                self.inspect(name, fixture(ROUTES[name], master="../Bad.mmtr"), status=1)
                # The second copy of the shared master is still part of the pool.
                pool, = struct.unpack_from("<Q", data, 16)
                data[pool + 8 + 2*(len(MASTER)+1)] ^= 1
                self.inspect(name, data, status=1)


if __name__ == "__main__":
    PackedMaterials.cli = Path(sys.argv.pop(1)).resolve()
    unittest.main()
