"""Audit every offline game table and the pass indices used by the C++ reader."""

from collections import Counter
import hashlib
import json
from pathlib import Path
import unittest


ROOT = Path(__file__).resolve().parents[2] / "resources/metadata"


def read(path):
    return json.loads((ROOT / path).read_bytes())


class GameResources(unittest.TestCase):
    def test_pins(self):
        catalog = read("game_resources.json")
        pins = catalog["files"]
        self.assertEqual(catalog["revision"], "d0618418a05c03bb94f766570e4a5d73adf67c2a")
        self.assertEqual(Counter(k.split("/")[0] for k in pins), {
            "enums": 21, "engine_inputs": 20, "draw_rules": 14, "draw_order": 6,
            "effect_meshes": 1, "clip": 6, "bhvt": 5})
        for path, pin in pins.items():
            raw = (ROOT / path).read_bytes()
            self.assertEqual(len(raw), pin["bytes"], path)
            self.assertEqual(hashlib.sha256(raw).hexdigest(), pin["sha256"], path)
        prior = read("manifest.json")["files"]
        self.assertEqual(prior.keys() & pins.keys(), {"enums/re3_enums.json"})
        self.assertEqual(prior["enums/re3_enums.json"], pins["enums/re3_enums.json"])
        inventory = read("inventory.json")["files"]
        self.assertEqual({k for k in pins if pins[k] != inventory[k]}, {
            "bhvt/constructors.json", "bhvt/layouts.json", "clip/layouts.json",
            "enums/oniwots_enums.json", "enums/re4_enums.json", "enums/sf6_enums.json"})

    def test_game_bindings(self):
        catalog = read("game_resources.json")
        self.assertEqual(len(catalog["games"]), 21)
        used = set()
        enums = 0
        for game, profile in catalog["games"].items():
            for kind, path in profile.items():
                if kind in ("label", "resource_version"):
                    continue
                self.assertIn(path, catalog["files"])
                self.assertTrue(path.startswith(kind + "/"))
                self.assertNotIn(path, used)
                used.add(path)
                data = read(path)
                if kind == "enums":
                    enums += len(data)
                    continue
                self.assertEqual((data["game"], data["resource_version"]),
                                 (game, profile["resource_version"]))
                if kind == "engine_inputs":
                    self.check_indices(data, "passes", "pass_sets", "layouts")
                    self.check_indices(data, "resource_passes", "resource_pass_sets", "resources")
        self.assertEqual(enums, 106714)
        self.assertEqual(used, {p for p in catalog["files"] if not p.startswith(("bhvt/", "clip/"))})

    def check_indices(self, data, passes, sets, records):
        for backend, names in data[passes].items():
            for stages in names.values():
                for index in stages.values():
                    self.assertTrue(0 <= index < len(data[sets]))
                    for item in data[sets][index]:
                        self.assertTrue(0 <= item < len(data[records]))
                        self.assertEqual(data[records][item]["backend"], backend)
