"""Check the upstream data independently of compiler options and CLI parsing."""

import gzip
import hashlib
import json
from pathlib import Path
import unittest


ROOT = Path(__file__).resolve().parents[2] / "resources/metadata"


def read(path):
    return json.loads((ROOT / path).read_bytes())


class AssetTables(unittest.TestCase):
    def test_scopes_and_profiles(self):
        manifest = read("asset_tables.json")
        known = read("game_resources.json")
        self.assertEqual(manifest["revision"], known["revision"])
        self.assertEqual(manifest["repository"], known["repository"])
        self.assertEqual(len(manifest["files"]), 198)
        self.assertEqual(len({p.split("/")[0] for p in manifest["files"]}), 49)
        self.assertFalse(manifest["files"].keys() & (known["files"].keys() | read("manifest.json")["files"].keys()))
        paths = []
        for key, path in manifest["shared"].items():
            self.assertEqual(key, path[:-5].replace("/", "."))
            self.assertNotIn("game", read(path))
            paths.append(path)
        for game, tables in manifest["games"].items():
            if game == "MHWA":
                self.assertEqual(tables, {"enums": "enums/mhwa_enums.json"})
            else:
                self.assertIn(game, known["games"])
            for kind, path in tables.items():
                paths.append(path)
                self.assertEqual(kind, path.split("/")[0])
                if kind in ("enums", "fchar"):
                    self.assertEqual(manifest["files"][path]["game"], game)
                    continue
                if kind in ("sound", "rcol_names"):
                    continue
                data = read(path)
                self.assertEqual(data["game"].upper(), game)
                self.assertEqual(data["resource_version"], known["games"][game]["resource_version"])
                self.assertEqual(data["format"], manifest["files"][path]["format"])
        self.assertCountEqual(paths, manifest["files"].keys())

    def test_re3_render_pins(self):
        manifest = read("asset_tables.json")
        inventory = read("inventory.json")
        names = {"texture_kinds", "surface_outputs", "display_response", "sss_profiles"}
        paths = {f"{name}/re3.1905100741.json" for name in names}
        for path in paths:
            self.assertEqual(manifest["games"]["RE3"][path.split("/")[0]], path)
        overrides = {p for p, pin in manifest["files"].items() if "revision" in pin}
        scoped = overrides - set(manifest["shared"].values())
        self.assertEqual(len(scoped), 73)
        for path in scoped:
            pin = manifest["files"][path]
            self.assertEqual(pin["revision"], inventory["revision"])
            self.assertEqual({k: pin[k] for k in ("bytes", "sha256")}, inventory["files"][path])

    def test_inventory_coverage(self):
        # Filename coverage across independently pinned revisions. Dumps and
        # path lists have their own catalogs and selection rules.
        required = {p for p in read("inventory.json")["files"]
                    if p.endswith(".json") and not p.startswith(("lists/", "dumps/"))}
        bundled = set().union(*(read(f)["files"] for f in
                               ("manifest.json", "game_resources.json", "asset_tables.json")))
        self.assertFalse(required - bundled)

    def test_shared_pins(self):
        manifest = read("asset_tables.json")
        inventory = read("inventory.json")
        count = 0
        for path in manifest["shared"].values():
            pin = manifest["files"][path]
            if "revision" not in pin:
                continue
            count += 1
            self.assertEqual(pin["revision"], inventory["revision"])
            raw = (ROOT / path).read_bytes().replace(b"\r\n", b"\n")
            self.assertEqual(hashlib.sha256(raw).hexdigest(), inventory["files"][path]["sha256"])
        self.assertEqual(count, 25)

    def test_all_pins_and_gzip_lengths(self):
        sound = 0
        for path, pin in read("asset_tables.json")["files"].items():
            file = ROOT / path
            self.assertEqual(file.stat().st_size, pin["bytes"], path)
            self.assertEqual(hashlib.sha256(file.read_bytes()).hexdigest(), pin["sha256"], path)
            if path.endswith(".gz"):
                sound += 1
                self.assertEqual(pin["schema"], 11)
                self.assertLessEqual(pin["bytes"], 32 << 20)
                self.assertLessEqual(pin["uncompressed_bytes"], 160 << 20)
                size = 0
                with gzip.open(file) as stream:
                    while chunk := stream.read(1 << 20):
                        size += len(chunk)
                        self.assertLessEqual(size, pin["uncompressed_bytes"])
                self.assertEqual(size, pin["uncompressed_bytes"], path)
        self.assertEqual(sound, 15)

    def test_game_names_and_motion_links(self):
        versions = read("motion/versions.json")
        tracks = read("motion/tracks.json")["families"]
        games = read("game_resources.json")["games"]
        candidates = set()
        for row in versions["mot"].values():
            candidates.update(row["games"])
            self.assertIn(row["keys"], tracks)
            self.assertIn(row["layout"], read("motion/layouts.json")["mot"])
        self.assertTrue(candidates <= {row["label"] for row in games.values()})
        self.assertEqual(len(candidates), 16)
        for kind in ("motlist", "motpack"):
            for row in versions[kind].values():
                self.assertIn(str(row["mot"]), versions["mot"])

    def test_schema_provenance(self):
        # Git blob IDs from the data snapshot d061841. This comparison alone
        # normalizes line endings. Binary readers still require exact SHA-256.
        upstream = {
            "rszdmc5.json": "dd50bad97d5cc18150daa142cd6a7b942ef6154d",
            "rszre2.json": "48495aaeb71f5fc2a28a9cbee903fdce7f1f383b",
            "rszre2rt.json": "bd9c594c84df5921373a468e1ba4d8f90d6af55b",
            "rszre3.json": "f159ce4f3ff87692250a97e95a0efdcbfbbaabc1",
            "rszre7rt.json": "23dea47110fcfe7e82a37d53056c68efe51ca6ff",
            "rszre3rt.json": "300593ea7e320e52b23f7fdf5aad6a5e0a61c4d5",
        }
        for name, blob in upstream.items():
            raw = (ROOT / "schemas" / name).read_bytes().replace(b"\r\n", b"\n")
            oid = hashlib.sha1(f"blob {len(raw)}\0".encode() + raw).hexdigest()
            self.assertEqual(oid == blob, name != "rszre3.json", name)
