"""Verify game candidates, lookup isolation and the installed table set."""

import argparse
import hashlib
import json
from pathlib import Path
import struct
import subprocess
import tempfile
import unittest


class GameResources(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)

    def invoke(self, *args, code=0):
        result = subprocess.run([cli, "metadata", *args], cwd=self.root, timeout=90,
                                capture_output=True)
        self.assertEqual(result.returncode, code, result.stderr[:300])
        if code:
            self.assertFalse(result.stdout)
            self.assertTrue(result.stderr)
            return result.stderr
        self.assertFalse(result.stderr)
        return json.loads(result.stdout)

    def test_package(self):
        folder = cli.parent / "resources/metadata"
        catalog = json.loads((folder / "game_resources.json").read_bytes())
        self.assertEqual(self.invoke("games")["games"], catalog["games"])
        for name, pin in catalog["files"].items():
            self.assertEqual(hashlib.sha256((folder / name).read_bytes()).hexdigest(),
                             pin["sha256"], name)
        report = self.invoke("inspect", "--game", "RE7", "--enum", "System.AttributeTargets")
        self.assertEqual(report["schema"]["class_count"], 48451)
        self.assertEqual(report["name_profile"], "re7-legacy")
        self.assertEqual(report["enum"]["values"][0], {"name": "Assembly", "value": 1})
        self.assertEqual(report["enum_count"], 2520)
        self.assertEqual(self.invoke("inspect", "--game", "RE7", "--class", "via.Transform")["class"]["name"],
                         "via.Transform")

    def test_header_candidates(self):
        self.assertEqual(self.invoke("identify", "--resource-version", "1905100741")["candidates"],
                         ["RE3", "RE Resistance"])
        self.invoke("identify", "--resource-version", "1905100741x", code=1)
        self.invoke("identify", "--resource-version", "1", code=1)
        # BHVT has an arbitrary tree ID where CLIP stores its version.
        for suffix, prefix, size, layout, games in [
            ("bhvt.34", b"BHVT\x42\x23\x10\x3f", 152, "tree34", ["RE3"]),
            ("fsmv2.40", b"BHVT1234", 152, "tree34", ["RE2 RT", "RE3 RT", "RE8"]),
            ("CLIP.34", struct.pack("<4sI", b"CLIP", 34), 152, "v34", ["RE3", "RE Resistance"]),
            ("clip.91", struct.pack("<4sI", b"CLIP", 91), 208, "v91", ["DD2", "PRAGMATA"]),
            ("motfsm2.36", struct.pack("<I4s", 36, b"mfs2"), 64, "mfs36", ["RE3"]),
            ("tmlfsm2.41054003", struct.pack("<4sI", b"tfs2", 41054003), 88, "tfs", ["RE4"]),
        ]:
            with self.subTest(suffix=suffix):
                sample = self.root / ("test." + suffix)
                data = prefix.ljust(size, b"\0")
                sample.write_bytes(data)
                result = self.invoke("identify", sample)
                self.assertEqual(sample.read_bytes(), data)
                self.assertEqual((result["layout"], result["header_size"]), (layout, size))
                self.assertEqual(result["candidates"], games)
                self.assertEqual(result["version_in_header"], prefix[:4] != b"BHVT")
                sample.write_bytes(data[:-1])
                self.invoke("identify", sample, code=1)
                sample.write_bytes(bytes(size))
                self.invoke("identify", sample, code=1)
        sample = self.root / "wrong.clip.34"
        sample.write_bytes(struct.pack("<4sI", b"CLIP", 43) + bytes(200))
        self.invoke("identify", sample, code=1)

    def test_every_header_rule(self):
        tables = cli.parent / "resources/metadata"
        behavior = json.loads((tables / "bhvt/versions.json").read_bytes())
        timeline = json.loads((tables / "clip/versions.json").read_bytes())
        rules = {**behavior["files"], "clip": timeline["versions"]}
        self.assertEqual(sum(map(len, rules.values())), 36)
        magic = {"clip": b"CLIP", "bhvt": b"BHVT", "fsmv2": b"BHVT", "fsm": b"HFSM",
                 "motfsm": b"mfsm", "motfsm2": b"mfs2", "tmlfsm2": b"tfs2"}
        for kind, versions in rules.items():
            for version in versions:
                with self.subTest(kind=kind, version=version):
                    sample = self.root / f"demo.{kind}.{version}"
                    word = struct.pack("<I", int(version))
                    prefix = word + magic[kind] if kind.startswith("mot") else magic[kind] + word
                    sample.write_bytes(prefix + bytes(256))
                    report = self.invoke("identify", sample)
                    self.assertTrue(report["candidates"])
                    self.assertEqual(report["version"], int(version))

    def test_shader_inputs(self):
        report = self.invoke("render", "--game", "RE3", "--pass", "ADeferredSkinning")
        self.assertEqual(report["pass_counts"], {"dxbc-container": 728})
        self.assertEqual(report["layout_count"], 22)
        stages = report["stages"]["dxbc-container"]
        self.assertEqual([x["buffer"] for x in stages["vertex"]["layouts"]],
                         ["SceneInfo", "RootConstant", "EnvironmentInfo", "World"])
        self.assertEqual(stages["pixel"]["layouts"][0]["variables"][0]["name"], "viewProjMat")
        self.assertEqual(len(stages["pixel"]["resources"]), 26)
        self.assertEqual(len(stages["vertex"]["resources"]), 6)
        self.assertNotIn("draw_order", report)
        re4 = self.invoke("render", "--game", "RE4")
        self.assertEqual(re4["effect_meshes"]["program"], "EmissiveOnly")
        self.assertEqual(re4["draw_order"]["game"], "RE4")
        self.invoke("render", "--game", "RE7", code=1)
        self.invoke("render", "--game", "RE3", "--pass", "unknown", code=1)

    def test_authoring_and_timeline(self):
        args = ["behavior", "--game", "RE3", "--class"]
        example = self.invoke(*args, "offline.FigureMotionChangeAction")
        self.assertTrue(example["constructor_defaults"]["UseLightChangeEnable"])
        self.assertTrue(self.invoke(*args, "offline.behaviortree.action.RopewayAutoRoundBehaviorRoot")
                        ["listed_refused"])
        self.assertIsNone(self.invoke(*args, "missing")["constructor_defaults"])
        # Resistance shares a render version with RE3 and has no constructor rows.
        resistance = self.invoke("behavior", "--game", "RERESISTANCE", "--class",
                                 "offline.FigureMotionChangeAction")
        self.assertIsNone(resistance["constructor_defaults"])
        clip = self.invoke("clip", "--game", "RE3", "--class", "via.motion.CppSampleTracks")
        self.assertEqual(clip["attributes"]["BoolEvent"]["diff"], ["PrevDiffFrame", None])
        self.assertEqual(clip["versions"]["34"]["layout"], "v34")
        self.assertIn("Quaternion", clip["property_types"]["types"])
        self.assertEqual(clip["interpolations"]["types"]["Hermite"]["control"], "hermite")
        self.assertIn("dialogue_tracks", self.invoke("clip", "--game", "MHWS"))
        self.invoke("clip", "--game", "RE3", "--game", "RE3RT", code=2)

    def test_wrong_profile(self):
        folder = self.root / "schemas"
        folder.mkdir()
        (folder / "rszre7.json").write_bytes(b"{}")
        (self.root / "game_resources.json").write_bytes(b"{}")
        error = self.invoke("inspect", "--game", "RE7", "--root", self.root, code=1)
        self.assertIn(b"SHA-256", error)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--cli", type=Path, required=True)
    cli = parser.parse_args().cli.resolve()
    unittest.main(argv=[__file__], verbosity=2)
