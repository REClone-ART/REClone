"""Audit upstream objects and version evidence without following mutable URLs."""

from collections import Counter
import hashlib
import json
from pathlib import Path
import unittest


ROOT = Path(__file__).resolve().parents[2] / "resources/format_profiles"


def unique(pairs):
    result = dict(pairs)
    if len(result) != len(pairs):
        raise ValueError("Repeated key in format table")
    return result


def read(name):
    return json.loads((ROOT / name).read_bytes(), object_pairs_hook=unique)


class FormatCatalog(unittest.TestCase):
    def test_upstream_snapshot(self):
        catalog = read("catalog.json")
        pins = catalog["files"] | catalog["support"]
        self.assertEqual(len(pins), 78)
        self.assertEqual(set(catalog["support"]), {".gitignore", "setup-local-repository.bat", "README.md"})
        self.assertEqual(set(pins), {p.relative_to(ROOT).as_posix() for p in ROOT.rglob("*")
                         if p.is_file()} - {".gitattributes", "manifest.json", "re2/manifest.json",
                                            "catalog.json", "local-resource-info.json"})
        self.assertEqual(len({pin["git_blob_sha1"] for pin in pins.values()}), len(pins))
        for name, pin in pins.items():
            raw = (ROOT / name).read_bytes()
            self.assertEqual(len(raw), pin["bytes"], name)
            self.assertEqual(hashlib.sha256(raw).hexdigest(), pin["sha256"], name)
            blob = hashlib.sha1(f"blob {len(raw)}\0".encode())
            blob.update(raw)
            self.assertEqual(blob.hexdigest(), pin["git_blob_sha1"], name)
        for game, name in (("re2", "re2/manifest.json"), ("re3", "manifest.json")):
            old = read(name)
            self.assertEqual(old["revision"], catalog["revision"])
            self.assertEqual(old["repository"], catalog["repository"])
            for path, pin in old["files"].items():
                row = pins[f"{game}/{path}"]
                self.assertEqual((row["bytes"], row["sha256"]), (pin["size"], pin["sha256"]))

    def test_evidence(self):
        games = read("global/file_extensions.json")
        self.assertEqual(set(games), set(read("resource-info.json")["resources"]))
        self.assertEqual(len(games), 18)
        local_games = {p.parent.name for p in ROOT.glob("*/file_extensions.json")} - {"global"}
        self.assertEqual(len(local_games), 13)
        self.assertLessEqual(local_games, games.keys())
        observations = Counter()
        for game, table in games.items():
            local = read(f"{game}/file_extensions.json") if game in local_games else {}
            self.assertEqual(table["Versions"].keys(), table["Info"].keys())
            self.assertLessEqual(local.get("Versions", {}).keys(), table["Versions"].keys())
            self.assertEqual(local.get("Versions", {}).keys(), local.get("Info", {}).keys())
            for key, v in table["Versions"].items():
                peer = local.get("Versions", {}).get(key)
                self.assertEqual(peer or None, local.get("Info", {}).get(key, {}).get("Version"))
                if peer is not None and peer != v:
                    observations["conflict"] += 1
                elif v == 0:
                    observations["zero"] += 1
                elif table["Info"][key].get("Version") != v:
                    observations["info"] += 1
                else:
                    self.assertGreater(v, 0)
                    observations["global" if peer is None else "agreed"] += 1
        self.assertEqual(observations, {"agreed": 1043, "global": 444, "zero": 16,
                                        "conflict": 88, "info": 1})
        self.assertEqual(games["re3"]["Versions"], read("manifest.json")["versions"])

    def test_dictionary_versions(self):
        # Ekey's Z releases have distinct names. Compare them separately against
        # the closest RT table without treating those profiles as interchangeable.
        mapping = {"re2-legacy": "re2", "re3-legacy": "re3", "re7-legacy": "re7",
                   "re2-rt": "re2rt", "re3-rt": "re3rt", "re7-rt": "re7rt",
                   "re2z-rt": "re2rt", "re3z-rt": "re3rt"}
        root = ROOT.parent / "metadata"
        ekey = json.loads((root / "ekey.json").read_bytes())
        tables = read("global/file_extensions.json")
        deviations = Counter()
        total = 0
        for profile, game in mapping.items():
            entry = ekey["profiles"][profile]
            names = (root / entry["list"]).read_text(encoding="utf-8-sig").splitlines()
            self.assertEqual(len(names), entry["count"])
            versions = tables[game]["Versions"]
            for name in names:
                # Language and platform qualifiers follow the numeric version.
                kind, version = name.rsplit("/", 1)[-1].split(".")[1:3]
                if int(version) != versions[kind]:
                    deviations[profile, kind, version] += 1
            total += len(names)
        self.assertEqual(total, 359722)
        self.assertEqual(deviations, {
            ("re2-rt", "msg", "17"): 227, ("re3-rt", "msg", "17"): 1,
            ("re2z-rt", "msg", "17"): 218, ("re3z-rt", "msg", "17"): 134,
            ("re2z-rt", "gcf", "24"): 1, ("re3z-rt", "gcf", "24"): 1,
        })
