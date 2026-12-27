"""Exercise installed files from a different working directory, without network access."""
import argparse
import hashlib
import json
from pathlib import Path
import struct
import subprocess
import tempfile
import unittest


class AssetTables(unittest.TestCase):
    def setUp(self):
        work = tempfile.TemporaryDirectory()
        self.addCleanup(work.cleanup)
        self.root = Path(work.name)

    def invoke(self, *args, code=0):
        run = subprocess.run([cli, "metadata", *args], cwd=self.root, capture_output=True, timeout=90)
        self.assertEqual(run.returncode, code, (args, run.stderr[:400]))
        if code:
            self.assertFalse(run.stdout)
            self.assertTrue(run.stderr)
            return run.stderr
        self.assertFalse(run.stderr)
        return json.loads(run.stdout)

    def test_package(self):
        manifest = json.loads((tables / "asset_tables.json").read_bytes())
        self.assertEqual(len(manifest["files"]), 198)
        for name, pin in manifest["files"].items():
            data = (tables / name).read_bytes()
            self.assertEqual(len(data), pin["bytes"], name)
            self.assertEqual(hashlib.sha256(data).hexdigest(), pin["sha256"], name)
        self.assertEqual(self.invoke("tables")["tables"], manifest["shared"])
        self.assertEqual(self.invoke("tables", "--game", "RE3")["tables"], manifest["games"]["RE3"])

    def test_explicit_revision_comparison(self):
        manifest = json.loads((tables / "variants.json").read_bytes())
        old, new = "d061841", "51336e7"
        baseline = self.invoke("tables", "--revision", old)
        current = self.invoke("tables", "--revision", new)
        self.assertEqual(current, {"revision": manifest["revision"], "tables": manifest["shared"]})
        self.assertEqual(baseline["tables"].keys(), current["tables"].keys())
        for key, path in current["tables"].items():
            pin = manifest["files"][path]
            self.assertEqual(baseline["tables"][key], pin["source"])
            for rev, rel in ((baseline["revision"], pin["source"]), (current["revision"], path)):
                data = (tables / rel).read_bytes()
                row = self.invoke("table", "--revision", rev, "--name", key)
                self.assertEqual(row["revision"], rev)
                self.assertEqual(row["sha256"], hashlib.sha256(data).hexdigest())
                self.assertEqual(row["value"], json.loads(data))

        args = ("table", "--name", "motion.versions", "--pointer", "/mot/492")
        original = self.invoke(*args)
        self.assertEqual(self.invoke(*args, "--revision", old), original)
        self.assertNotIn("clip", original["value"])
        self.assertEqual(self.invoke(*args, "--revision", new)["value"]["clip"], 43)
        self.invoke(*args, "--revision", "51336", code=1)
        self.invoke(*args, "--revision", new, "--game", "RE3", code=2)
        self.invoke("table", "--revision", new, "--name", "motion.tracks", code=1)
        self.invoke("motion", "--revision", new, "--game", "RE3", code=2)
        # An alternative root cannot redirect the compiled pins or fall back to the default.
        path = current["tables"]["motion.versions"]
        (self.root / path).parent.mkdir(parents=True)
        altered = bytearray((tables / path).read_bytes())
        altered[0] ^= 1
        (self.root / path).write_bytes(altered)
        (self.root / "variants.json").write_bytes(b"{}")
        self.assertIn(b"SHA-256", self.invoke(*args, "--revision", new, "--root", self.root, code=1))

    def test_game_revision_comparison(self):
        manifest = json.loads((tables / "variants.json").read_bytes())
        for game, group in manifest["games"].items():
            for revision in ("d061841", "51336e7"):
                args = ("--game", game, "--revision", revision)
                listed = self.invoke("tables", *args)
                self.assertEqual(listed["game"], game)
                self.assertTrue(listed["revision"].startswith(revision))
                self.assertEqual(listed["tables"].keys(), group.keys())
                for key, path in group.items():
                    rel = path if revision == "51336e7" else manifest["files"][path]["source"]
                    self.assertEqual(listed["tables"][key], rel)
                    data = (tables / rel).read_bytes()
                    field = "via.wwiselib.CurveInterpolationType" if key == "enums" else "format"
                    row = self.invoke("table", *args, "--name", key, "--pointer", "/" + field)
                    self.assertEqual(row["revision"], listed["revision"])
                    self.assertEqual(row["sha256"], hashlib.sha256(data).hexdigest())
                    self.assertEqual(row["value"], json.loads(data)[field])

        args = ("table", "--game", "DMC5", "--name", "gui_passes", "--pointer", "/format")
        self.assertEqual(self.invoke(*args)["value"], 1)
        self.assertEqual(self.invoke(*args, "--revision", "d061841"), self.invoke(*args))
        self.assertEqual(self.invoke(*args, "--revision", "51336e7")["value"], 2)
        self.invoke("table", "--game", "DD2", "--name", "gui_passes", "--revision", "51336e7", code=1)
        self.invoke("tables", "--game", "RE3", "--revision", "51336e7", code=2)

    def test_configuration_scope(self):
        def config(game):
            return self.invoke("config", "--game", game)

        report = config("RE3")
        self.assertEqual(len(report["candidates"]), 8)
        self.assertTrue(all(c["listed"] for c in report["candidates"]))
        self.assertTrue(all(c["key"].startswith("natives/stm/") for c in report["candidates"]))
        self.assertEqual(report["effects"]["2228526"]["playback"], "re3")
        self.assertNotIn("gpu_motion", report["effects"]["2228526"])
        self.assertIn("via.render.Mesh", report["settings"]["joint_setters"])
        self.assertNotIn("startup_draw_requests", report["settings"])
        self.assertIn("startup_draw_requests", config("RE4")["settings"])
        self.assertIn("model_conditions", config("MHWS")["settings"])
        self.assertIn("material_variations", config("SF6")["settings"])
        self.assertEqual(config("RE3RT")["effects"]["2818689"]["playback"], "rt")
        self.assertEqual(config("DD2")["effects"]["5965310"]["gpu_motion"], "dd2")
        self.assertNotIn("candidates", config("RE7RT"))
        self.assertEqual(config("RE7")["settings"], {})
        self.invoke("config", "--game", "RE3", "--root", self.root, code=1)

    def test_table_scope(self):
        result = self.invoke("table", "--name", "sampler_states", "--game", "RE3",
                             "--pointer", "/states/AutomaticWrap/anisotropy")
        self.assertEqual(result["value"], 16)
        self.assertEqual(self.invoke("table", "--name", "skeletons.roles",
                                     "--pointer", "/anchors/neck")["value"], "spine")
        self.assertEqual(self.invoke("table", "--name", "rcol_names", "--game", "MHWS",
                                     "--pointer", "/001F85A5")["value"], "左肩2")
        self.invoke("table", "--name", "sampler_states", "--game", "RERESISTANCE", code=1)
        self.invoke("table", "--name", "motion.layouts", "--game", "RE3", code=1)
        self.invoke("table", "--name", "../manifest.json", code=1)
        self.invoke("table", "--name", "motion.layouts", "--pointer", "/absent", code=1)
        self.invoke("table", "--name", "motion.layouts", "--name", "gui.layouts", code=2)

    def test_motion(self):
        motion = self.invoke("motion", "--game", "RE3")
        self.assertEqual(motion["motlist"]["99"]["mot"], 78)
        self.assertEqual(motion["mot"]["78"]["games"], ["RE3", "RE Resistance"])
        self.assertIn("offline.track.MeshPartsControlTrack", motion["sequence"]["classes"])
        self.assertIsNone(self.invoke("motion", "--game", "RERESISTANCE")["sequence"])
        self.assertIn("492", self.invoke("motion", "--game", "RE3RT")["mot"])
        wilds = self.invoke("motion", "--game", "MHWS")
        keys = wilds["mot"]["932"]["encoding"]["keys"]["float"]
        self.assertEqual(keys["0"]["decode"], "full")
        self.assertEqual(keys["48"]["bits"], 24)
        self.assertIsNotNone(wilds["sequence"])
        self.invoke("motion", "--game", "RE7", code=1)

    def test_sound(self):
        report = self.invoke("sound", "--game", "RE3", "--source", "100006688")
        self.assertEqual((report["source_count"], report["event_record_count"]), (18899, 3304))
        self.assertTrue(report["found"])
        self.assertEqual(report["events"], [{"bank": "pl2000_se", "event": 493600929}])
        self.assertFalse(self.invoke("sound", "--game", "RE3", "--source", "0")["found"])
        self.invoke("sound", "--game", "RE3", "--source", "4294967296", code=1)
        self.invoke("sound", "--game", "RE3", "--source", "-1", code=1)
        self.invoke("sound", "--game", "RE7", code=1)
        self.invoke("sound", "--game", "RE3", "--game", "RE3RT", code=2)

    def test_integrity(self):
        (self.root / "asset_tables.json").write_bytes(b"{}")
        for path, args in (
            ("sound/re3.json.gz", ("sound", "--game", "RE3")),
            ("motion/tracks.json", ("motion", "--game", "RE3")),
            ("sampler_states/re3.1905100741.json", ("table", "--name", "sampler_states", "--game", "RE3")),
        ):
            target = self.root / path
            target.parent.mkdir()
            data = bytearray((tables / path).read_bytes())
            data[-1] ^= 1
            target.write_bytes(data)
            if args[0] == "motion":
                (target.parent / "versions.json").write_bytes((tables / "motion/versions.json").read_bytes())
            self.assertIn(b"SHA-256", self.invoke(*args, "--root", self.root, code=1))

    def test_render(self):
        result = self.invoke("render", "--game", "RE3", "--pass", "ADeferredSkinning")
        pixel = result["stages"]["dxbc-container"]["pixel"]["resources"]
        state, = [r["sampler_state"] for r in pixel if r["resource"]["name"] == "AutomaticWrap"]
        self.assertEqual(state["anisotropy"], 16)
        self.assertEqual(result["sampler_state_count"], 12)
        light = self.invoke("render", "--game", "RE3", "--pass", "DeferredLight")
        self.assertEqual(light["light_passes"][0]["role"], "deferred_light")
        self.assertNotIn("stages", light)

    def test_re3_render_profile(self):
        args = ["render", "--game", "RE3"]
        report = self.invoke(*args, "--pass", "DeferredLight", "--texture", "NRMR", "--rgb", "3,20,127")
        self.assertEqual(report["texture_kind_count"], 28)
        self.assertEqual(report["texture"], {"code": "NRMR", "type": "NormalRoughness",
                                             "lanes": "rgb:normal a:roughness"})
        self.assertEqual(report["surface_target_count"], 6)
        self.assertEqual(report["display_response"]["levels"], [0.001630178, 0.012214785, 0.384178705])
        self.assertEqual(report["sss_profile"]["bake_slots"], 16)
        self.assertEqual(report["sss_profile"]["record_count"], 0)
        reads = report["light_passes"][0]["reads"]
        surfaces = {r["name"]: r["surface"] for r in reads if "surface" in r}
        self.assertEqual(len(surfaces), 3)
        self.assertEqual(surfaces["BaseColorMetallicSRV"]["unblended_format"], 29)
        self.assertEqual(surfaces["NormalXNormalYRoughnessMiscSRV"]["blended_format"], 24)
        self.assertIsNone(surfaces["OcclusionVelocityXVelocityYSubSurfaceSRV"]["blended_format"])
        edge = self.invoke(*args, "--rgb", "0,128,255", "--texture", "IAM")
        self.assertEqual(edge["display_response"]["levels"], [0, 0.389646867, 21.116784486])
        self.assertIsNone(edge["texture"]["lanes"])
        for value in ("256,0,0", "-1,1,1", "1,2", "1,2,3,4", "0,,2", "0,1,2x"):
            self.invoke(*args, "--rgb", value, code=1)
        self.invoke(*args, "--texture", "unknown", code=1)
        self.invoke("render", "--game", "RE3RT", "--rgb", "0,0,0", code=2)
        self.invoke("render", "--game", "RERESISTANCE", "--texture", "NRMR", code=2)

    def test_render_table_sources(self):
        for name in ("texture_kinds", "surface_outputs", "display_response", "sss_profiles"):
            args = ["table", "--game", "RE3", "--name", name]
            result = self.invoke(*args)
            self.assertEqual(result["revision"], "51336e71740970d350af1a2827ce82d8bdfaf2da")
            path = result["path"]
            data = (tables / path).read_bytes()
            self.assertEqual(result["value"], json.loads(data))
            target = self.root / path
            target.parent.mkdir()
            target.write_bytes(data[:-1] + b"!")
            self.assertIn(b"SHA-256", self.invoke(*args, "--root", self.root, code=1))
            rt = self.invoke("table", "--game", "RE3RT", "--name", name)
            self.assertNotEqual(rt["path"], path)
            self.assertEqual(rt["value"]["resource_version"], 2109101635)
            self.invoke("table", "--game", "RE3RT", "--name", name, "--root", self.root, code=1)

    def test_additional_profile_boundaries(self):
        def value(game, name, key):
            return self.invoke("table", "--game", game, "--name", name, "--pointer", key)["value"]
        self.assertEqual(value("RE4", "strands", "/generation"), "spring")
        self.assertEqual(value("SF6", "fchar", "/action_names"), "nBattle.ACT_ID")
        self.assertEqual(value("MHWA", "enums", "/BigIntegerLibrary.Sign/0/name"), "Positive")
        self.assertEqual(self.invoke("tables", "--game", "MHWA")["tables"],
                         {"enums": "enums/mhwa_enums.json"})
        self.invoke("config", "--game", "MHWA", code=2)
        self.invoke("table", "--game", "RE3", "--name", "fchar", code=1)
        self.invoke("table", "--game", "MHWS", "--name", "enums", code=1)

    def test_headers(self):
        # Expected sizes are explicit, independent of the installed manifests.
        rules = [
            ("mot", b"mot ", 116, [65, 78]),
            ("mot", b"mot ", 126, [458, 492, 495, 603, 613, 932, 973, 983, 993]),
            ("motlist", b"mlst", 52, [85, 99, 486, 524, 528]),
            ("motlist", b"mlst", 54, [653, 663, 992]),
            ("motlist", b"mlst", 62, [1036, 1047, 1057]),
            ("motpack", b"mpck", 48, [1001, 1012, 1022]),
            ("mottree", b"mtre", 80, [4, 5, 10, 13, 14]),
            ("mottree", b"mtre", 88, [19, 21, 22, 28]),
            ("gui", b"GUIR", 48, [270020]),
            ("jcns", b"jcns", 48, [11, 12, 16, 19, 22, 35, 36, 102]),
            ("jntexprgraph", b"jexg", 16, [6]),
            ("rtex", b"RTEX", 64, [4, 5, 6]),
        ]
        self.assertEqual(sum(len(row[3]) for row in rules), 47)
        for kind, magic, size, versions in rules:
            for version in versions:
                with self.subTest(kind=kind, version=version):
                    path = self.root / f"sample.{kind}.{version}"
                    word = struct.pack("<I", version)
                    prefix = magic + word if kind == "rtex" else word + magic
                    path.write_bytes(prefix.ljust(size, b"\0"))
                    report = self.invoke("identify", path)
                    self.assertEqual((report["header_size"], report["version"]), (size, version))
                    self.assertEqual(bool(report["candidates"]),
                                     kind not in ("mottree", "rtex", "jntexprgraph"))
                    if kind == "motlist" and version == 99:
                        self.assertEqual(report["candidates"], ["RE3", "RE Resistance"])
                    path.write_bytes(prefix.ljust(size - 1, b"\0"))
                    self.invoke("identify", path, code=1)

    def test_legacy_mesh_headers(self):
        for suffix, candidates in ((1808282334, ["DMC5"]), (1808312334, ["RE2"]),
                                   (1902042334, ["RE3", "RE Resistance"])):
            path = self.root / f"model.mesh.{suffix}"
            data = bytearray(320)
            struct.pack_into("<4sIIIHHI", data, 0, b"MESH", 386270720, len(data), 87, 5, 2, 0)
            struct.pack_into("<Q", data, 24, 144)
            struct.pack_into("<Q", data, 120, len(data) - 16)
            path.write_bytes(data)
            report = self.invoke("identify", path)
            self.assertEqual(report["candidates"], candidates)
            self.assertEqual(report["header_size"], 136)
            self.assertFalse(report["version_in_header"])
            self.assertEqual(report["fields"]["internal_version"]["value"], 386270720)
            self.assertEqual(report["fields"]["lods_offset"]["value"], 144)
            self.assertEqual(report["fields"]["name_offsets_offset"]["offset"], 120)
            self.assertEqual(path.read_bytes(), data)
        for offset, fmt, value in ((0, "4s", b"MPLY"), (4, "I", 21011200), (4, "I", 0), (8, "I", 1),
                                   (24, "Q", 135), (80, "Q", 320), (120, "Q", 305),
                                   (120, "Q", 2**64 - 1), (120, "Q", 0)):
            bad = data.copy()
            struct.pack_into("<" + fmt, bad, offset, value)
            path.write_bytes(bad)
            self.invoke("identify", path, code=1)
        path.write_bytes(data[:135])
        self.invoke("identify", path, code=1)
        other = self.root / "rt.mesh.2109108288"
        other.write_bytes(data)
        self.invoke("identify", other, code=1)

    def test_rt_mesh_header(self):
        data = bytearray(256)
        struct.pack_into("<4sIIIHHI", data, 0, b"MESH", 21041600, len(data), 0, 3, 2, 0)
        struct.pack_into("<Q", data, 24, 128)
        struct.pack_into("<Q", data, 120, 240)
        path = self.root / "character.mesh.2109108288"
        path.write_bytes(data)
        report = self.invoke("identify", path)
        self.assertEqual(report["candidates"], ["RE2RT", "RE3RT"])
        self.assertEqual(report["header_size"], 128)
        self.assertEqual(report["fields"]["internal_version"]["value"], 21041600)
        self.assertNotIn("trailing_raw", report["fields"])
        for offset, fmt, value in ((4, "I", 386270720), (8, "I", 255), (24, "Q", 127), (120, "Q", 241)):
            bad = bytearray(data)
            struct.pack_into("<" + fmt, bad, offset, value)
            path.write_bytes(bad)
            self.invoke("identify", path, code=1)

    def test_legacy_texture_headers(self):
        for suffix, candidates in ((10, ["RE2"]), (11, ["DMC5"]), (190820018, ["RE3", "RE Resistance"])):
            path = self.root / f"image.TEX.{suffix}"
            data = bytearray(32 + 3 * 2 * 16)
            struct.pack_into("<4sIhhhBBIiII", data, 0, b"TEX\0", suffix, 64, 32, 1, 3, 2, 71, -1, 0, 0)
            path.write_bytes(data)
            report = self.invoke("identify", path)
            self.assertEqual(report["candidates"], candidates)
            self.assertTrue(report["version_in_header"])
            self.assertEqual(report["header_size"], 32)
            fields = report["fields"]
            self.assertEqual(fields["mip_count"]["value"], 3)
            self.assertEqual(fields["image_count"]["value"], 2)
            self.assertEqual(fields["dxgi_format"]["value"], 71)
            self.assertEqual(fields["swizzle_raw"]["bits"], 0xffffffff)
        for offset, fmt, value in ((0, "4s", b"RTEX"), (4, "I", 10), (8, "H", 0), (10, "h", -1),
                                   (12, "H", 0), (14, "B", 0), (15, "B", 255)):
            bad = data.copy()
            struct.pack_into("<" + fmt, bad, offset, value)
            path.write_bytes(bad)
            self.invoke("identify", path, code=1)
        for size in (31, len(data) - 1):
            path.write_bytes(data[:size])
            self.invoke("identify", path, code=1)
        other = self.root / "rt.tex.34"
        struct.pack_into("<I", data, 4, 34)
        other.write_bytes(data)
        self.invoke("identify", other, code=1)

    def test_rt_texture_header(self):
        path = self.root / "array.tex.34"
        header = struct.pack("<4sI3HBBIiII8x", b"TEX\0", 34, 32, 32, 1, 32, 48, 98, -1, 0, 1536)
        path.write_bytes(header + bytes(32*48))
        report = self.invoke("identify", path)
        self.assertEqual(report["header_size"], 40)
        self.assertEqual(report["candidates"], ["RE2RT", "RE3RT"])
        self.assertEqual(report["fields"]["image_count"]["value"], 32)
        self.assertEqual(report["fields"]["mip_header_bytes"]["value"], 48)
        for data in (header[:39], header + bytes(32*48-1), header[:15]+bytes([49])+header[16:]+bytes(2000)):
            path.write_bytes(data)
            self.invoke("identify", path, code=1)

    def test_material_headers(self):
        for suffix, candidates in ((10, ["RE2", "DMC5"]), (13, ["RE3", "RE Resistance"]),
                                   (19, ["RE8"]), (21, ["RE2RT", "RE3RT", "RE7RT"]),
                                   (23, ["MHRise"]), (31, ["SF6"])):
            path = self.root / f"sample.mdf2.{suffix}"
            stride = {10: 64, 13: 64, 31: 100}.get(suffix, 80)
            data = struct.pack("<4shhQ", b"MDF\0", 1, 2, 1) + bytes(2 * stride)
            path.write_bytes(data)
            report = self.invoke("identify", path)
            self.assertFalse(report["version_in_header"])
            self.assertEqual(report["candidates"], candidates)
            self.assertEqual(report["header_size"], 16)
            self.assertEqual(report["fields"]["material_count"]["value"], 2)
            self.assertEqual(report["fields"]["revision_raw"]["value"], 1)
            for invalid in (data[:15], data[:-1], b"X" + data[1:], data[:6] + b"\xff\xff" + data[8:]):
                path.write_bytes(invalid)
                self.invoke("identify", path, code=1)
        other = self.root / "other.mdf2.20"
        other.write_bytes(data)
        self.invoke("identify", other, code=1)

    def test_header_values_and_failures(self):
        path = self.root / "sample.MOT.78"
        data = bytearray(116)
        struct.pack_into("<I4s", data, 0, 78, b"mot ")
        struct.pack_into("<f", data, 88, 123.5)
        struct.pack_into("<H", data, 110, 60)
        path.write_bytes(data)
        report = self.invoke("identify", path)
        self.assertEqual(report["fields"]["end_frame"]["value"], 123.5)
        self.assertEqual(report["fields"]["fps"]["value"], 60)
        self.assertEqual(path.read_bytes(), data)
        for pos in (0, 4, 40):
            wrong = data.copy()
            wrong[pos] ^= 1
            path.write_bytes(wrong)
            self.invoke("identify", path, code=1)
        path = self.root / "texture.rtex.6"
        data = bytearray(64)
        struct.pack_into("<4sI8xII", data, 0, b"RTEX", 6, 1920, 1080)
        struct.pack_into("<I", data, 56, 0x7FC00001)
        path.write_bytes(data)
        fields = self.invoke("identify", path)["fields"]
        self.assertEqual(fields["Width"]["value"], 1920)
        self.assertEqual(fields["WidthRate"]["bits"], 0x7FC00001)
        self.assertIsNone(fields["WidthRate"]["value"])


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--cli", type=Path, required=True)
    cli = parser.parse_args().cli.resolve()
    tables = cli.parent / "resources/metadata"
    unittest.main(argv=[__file__], verbosity=2)
