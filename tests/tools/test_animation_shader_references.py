"""Offline checks for the pinned REasy source selection and revision pairs."""
import hashlib
import json
from pathlib import Path
import unittest

ROOT = Path(__file__).resolve().parents[2]
DATA = ROOT / "resources/metadata"
REF = ROOT / "third_party/references"


def load(path):
    return json.loads(path.read_bytes())


class AnimationShaderReferences(unittest.TestCase):
    def test_source_pins_and_imports(self):
        report = load(ROOT / "docs/research/animation_shader_sources.json")
        source = load(REF / "manifest.json")[report["repository"]]
        self.assertEqual(source["shared_license"], report["license"])
        self.assertEqual(source["revision"], report["revision"])
        self.assertEqual(len(report["files"]), 15)
        self.assertFalse(set(source["files"]) & set(report["external"]))
        modules = {path[:-3].replace("/", ".").removesuffix(".__init__")
                   for path in (*source["files"], *report["external"]) if path.endswith(".py")}
        for path, pin in report["files"].items():
            self.assertIn(path, source["files"])
            data = (REF / source["root"] / path).read_bytes()
            self.assertEqual(hashlib.sha256(data).hexdigest(), pin["sha256"], path)
            self.assertFalse(set(pin["imports"]) - modules - {"numpy"}, path)

    def test_metadata_pins(self):
        variants = load(DATA / "variants.json")
        inventory = load(DATA / "inventory.json")
        for field in ("repository", "revision", "directory"):
            self.assertEqual(variants[field], inventory[field])
        assets = load(DATA / "asset_tables.json")
        games = load(DATA / "game_resources.json")
        rows = [("", key, path) for key, path in variants["shared"].items()]
        rows.extend((game, key, path) for game, group in variants["games"].items()
                    for key, path in group.items())
        self.assertEqual(len(rows), 16)
        self.assertEqual({path for _, _, path in rows}, set(variants["files"]))
        for game, key, path in rows:
            pin = variants["files"][path]
            self.assertEqual(game, pin.get("game", ""))
            catalog = games if key == "enums" else assets
            source = catalog["games"][game][key] if game else key.replace(".", "/") + ".json"
            self.assertEqual(pin["source"], source)
            data = (DATA / path).read_bytes()
            digest = {"sha256": hashlib.sha256(data).hexdigest(), "bytes": len(data)}
            self.assertEqual(digest, inventory["files"][pin["source"]])
            self.assertEqual(digest, {k: pin[k] for k in digest})
            blob = hashlib.sha1(f"blob {len(data)}\0".encode() + data).hexdigest()
            self.assertEqual(blob, pin["blob"])
            self.assertNotEqual(json.loads(data), load(DATA / pin["source"]))

    def test_revision_differences(self):
        old = {}
        new = {}
        catalog = load(DATA / "variants.json")
        for key, path in catalog["shared"].items():
            old[key] = load(DATA / catalog["files"][path]["source"])
            new[key] = load(DATA / path)
        self.assertEqual(new["motion.versions"]["mot"]["492"]["clip"], 43)
        self.assertEqual(len(new["motion.versions"]["helpers"]["492"]), 23)
        for tables, sign, node in ((old, "u32", [16, "u32", "unique_id"]), (new, "i32", [16, "c16", "name"])):
            for layout in ("mot458", "mot65"):
                track = tables["motion.layouts"]["mot"][layout]["records"]["sequence_track"]
                self.assertEqual(track["fields"][0], [0, sign, "id"])
            self.assertEqual(tables["clip.layouts"]["families"]["mot43"]["records"]["node"]["fields"][4], node)
        self.assertEqual(set(new["skeletons.roles"]) - set(old["skeletons.roles"]), {"bind_relative", "reach"})
        self.assertEqual(old["rtex.layouts"]["versions"], new["rtex.layouts"]["versions"])
        games = new["rtex.layouts"]["games"]
        self.assertEqual((games["RE3"], games["RE3RT"]), (4, 5))
