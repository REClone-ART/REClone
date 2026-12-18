import hashlib
import json
from pathlib import Path
import sys
import tempfile
import unittest

TOOLS = Path(__file__).resolve().parents[2] / "tools/rsz"
sys.path.insert(0, str(TOOLS))
import audit_reasy_data as offline


class OfflineData(unittest.TestCase):
    def setUp(self):
        self.inventory = json.loads((offline.ROOT / "inventory.json").read_bytes())
        self.manifest = json.loads((offline.ROOT / "manifest.json").read_bytes())

    def test_inventory(self):
        files = self.inventory["files"]
        self.assertEqual(len(files), 348)
        self.assertEqual(sum(f["bytes"] for f in files.values()), 1832889594)
        self.assertEqual(self.manifest["revision"], self.inventory["revision"])
        dumps = {}
        for path in ("reasy_manifest.json", "reasy_research_manifest.json"):
            catalog = json.loads((TOOLS / path).read_bytes())
            for item in catalog["schemas"]:
                source = catalog["sources"][item["source"]]
                self.assertEqual(source["revision"], self.inventory["revision"])
                name = item["filename"]
                dumps[name] = item["sha256"]
                entry = files["dumps/" + name]
                self.assertEqual(entry.get("lfs_object", entry)["sha256"], item["sha256"])
                if "lfs_size" in item:
                    self.assertEqual(entry["lfs_object"]["bytes"], item["lfs_size"])
                    pointer = (f"version https://git-lfs.github.com/spec/v1\n"
                               f"oid sha256:{item['sha256']}\nsize {item['lfs_size']}\n").encode()
                    self.assertEqual(hashlib.sha256(pointer).hexdigest(), entry["sha256"])
        self.assertEqual(len(dumps), 22)
        exact = []
        for game, profile in self.manifest["games"].items():
            key = profile["schema"]
            self.assertEqual(profile["upstream_sha256"], dumps[Path(key).name])
            if self.manifest["files"][key]["sha256"] == profile["upstream_sha256"]:
                exact.append(game)
        self.assertEqual(exact, ["RE3"])
        raw = (offline.ROOT / "schemas/rszre7.json").read_bytes()
        self.assertEqual(hashlib.sha256(raw.replace(b"\r\n", b"\n")).hexdigest(), dumps["rszre7.json"])

    def test_resource_bytes_and_scope(self):
        files = self.manifest["files"]
        self.assertEqual(len(files), 16)
        for name, pin in files.items():
            path = offline.ROOT / name
            self.assertEqual(offline.digest(path), pin["sha256"], name)
            self.assertEqual(path.stat().st_size, pin["bytes"], name)
            if not name.startswith("schemas/"):
                self.assertEqual(pin, self.inventory["files"][name])
        self.assertNotIn("scene_folder_options.json", files)  # RE4 only at this revision

    def test_ekey_lists(self):
        catalog = json.loads((offline.ROOT / "ekey.json").read_bytes())
        self.assertEqual(len(catalog["profiles"]), 25)
        self.assertEqual(sum(row["count"] for row in catalog["profiles"].values()), 2508090)
        self.assertEqual(len(catalog["files"]), 25)
        self.assertEqual(sum(p.get("optional", False) for p in catalog["files"].values()), 17)
        games = [row["game"] for row in catalog["profiles"].values() if "game" in row]
        self.assertEqual(len(games), len(set(games)))
        self.assertEqual(catalog["profiles"]["reresistance"]["list"], "path_lists/RER_STM_Release.list")
        self.assertNotIn("game", catalog["profiles"]["reverse"])
        self.assertEqual({row["list"] for row in catalog["profiles"].values()}, set(catalog["files"]))
        self.assertNotIn("path_lists/RE3_STM.list", self.manifest["files"])
        total = 0
        for row in catalog["profiles"].values():
            path = row["list"]
            pin = catalog["files"][path]
            self.assertRegex(path, r"^path_lists/[a-zA-Z0-9_]+_STM_Release\.list$")
            self.assertIn(row["root"], ("x64", "stm"))
            if pin.get("optional"):
                self.assertRegex(pin["sha256"], r"^[a-f0-9]{64}$")
                self.assertRegex(pin["git_blob"], r"^[a-f0-9]{40}$")
                self.assertLessEqual(pin["bytes"], 32 << 20)
                self.assertLessEqual(row["count"], 500000)
                continue
            data = (offline.ROOT / path).read_bytes()
            self.assertEqual(hashlib.sha256(data).hexdigest(), pin["sha256"])
            self.assertEqual(len(data), pin["bytes"])
            oid = hashlib.sha1(f"blob {len(data)}\0".encode() + data).hexdigest()
            self.assertEqual(oid, pin["git_blob"])
            names = data.decode("utf-8-sig").splitlines()
            self.assertEqual(len(names), row["count"])
            self.assertEqual(len(set(n.lower() for n in names)), len(names))
            self.assertTrue(all(n.startswith("natives/" + row["root"] + "/") for n in names))
            total += len(names)
        self.assertEqual(total, 359722)

    def test_local_differences(self):
        pin = {"bytes": 1, "sha256": hashlib.sha256(b"a").hexdigest()}
        with tempfile.TemporaryDirectory() as work:
            root = Path(work)
            (root / "nested").mkdir()
            (root / "nested/data").write_bytes(b"a")
            (root / "variant").write_bytes(b"b")
            (root / "extra").write_bytes(b"c")
            result = offline.audit(root, dict.fromkeys(["nested/data", "missing", "variant"], pin))
            self.assertEqual(result, {"matched": 1, "pointers": [], "missing": ["missing"],
                                      "different": ["variant"], "extra": ["extra"]})
            self.assertEqual((root / "variant").read_bytes(), b"b")

    def test_lfs_pointer_does_not_count_as_schema(self):
        def pin(data):
            return {"bytes": len(data), "sha256": hashlib.sha256(data).hexdigest()}

        with tempfile.TemporaryDirectory() as work:
            root = Path(work)
            expected = {"dump": {**pin(b"pointer"), "lfs_object": pin(b"content")}}
            (root / "dump").write_bytes(b"pointer")
            report = offline.audit(root, expected)
            self.assertEqual((report["matched"], report["pointers"]), (0, ["dump"]))
            (root / "dump").write_bytes(b"content")
            self.assertEqual(offline.audit(root, expected)["matched"], 1)
