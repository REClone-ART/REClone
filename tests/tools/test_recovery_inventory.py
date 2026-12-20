"""Cross-check the reconstructed differential against the offline pins."""
import json
from pathlib import Path
import unittest


class Recovery(unittest.TestCase):
    def test_inventory(self):
        root = Path(__file__).resolve().parents[2]
        inventory = json.loads((root / "docs/research/upstream_inventory.json").read_bytes())
        sources = json.loads((root / "third_party/references/manifest.json").read_bytes())
        repos = inventory["repositories"]
        self.assertEqual(len(repos), 48)
        self.assertEqual(sum(r["paths"] for r in repos.values()), 10325)
        for repo in repos.values():
            self.assertRegex(repo["revision"], "^[0-9a-f]{40}$")
            self.assertRegex(repo["tree_index_sha256"], "^[0-9a-f]{64}$")
            self.assertLessEqual(repo["present_by_blob_at_base"], repo["paths"])
        seen = set()
        for name, group in inventory["differential"].items():
            self.assertIn(name, repos)
            self.assertIn(group["mode"], ("link", "offline"))
            for path, oid in group["files"].items():
                self.assertRegex(oid, "^[0-9a-f]{40}$")
                self.assertNotIn(oid, seen)
                seen.add(oid)
                if group["mode"] == "offline":
                    self.assertEqual(sources[name]["revision"], repos[name]["revision"])
                    self.assertEqual(sources[name]["files"][path], oid)
        self.assertEqual(len(seen), 260)
        self.assertIn("LICENSE.GPL", repos["NSACloud/RE-Chain-Editor"]["license_files"])

    def test_supplement_and_schema_identity(self):
        root = Path(__file__).resolve().parents[2]
        inventory = json.loads((root / "docs/research/upstream_inventory.json").read_bytes())
        supplement = inventory["supplement"]
        self.assertEqual(supplement["mode"], "link")
        extra = supplement["repositories"]
        self.assertTrue(extra.keys().isdisjoint(inventory["repositories"]))
        self.assertEqual(len(extra), 14)
        self.assertEqual(sum(r["paths"] for r in extra.values()), 886)
        for repo, item in extra.items():
            with self.subTest(repo=repo):
                self.assertRegex(item["tree_index_sha256"], "^[0-9a-f]{64}$")
                for oid in (item["revision"], item["git_blob_sha1"], *item["license_files"].values()):
                    self.assertRegex(oid, "^[0-9a-f]{40}$")
                self.assertTrue(item["entry"] and item["scope"] and item["license_hint"])

        # Compare identities without downloading or installing third-party dumps.
        manifest = json.loads((root / "tools/rsz/schema_manifest.json").read_bytes())
        by_blob = {s["git_blob_sha1"]: s["id"] for s in manifest["schemas"]}
        source = "kvasszn/ree-save-editor"
        self.assertIn(source, extra)
        aliases = supplement["schema_blob_matches"][source]
        self.assertEqual({name: by_blob[oid] for name, oid in aliases.items()}, {
            "assets/re2/rszre2.json": "re2-legacy",
            "assets/re3/rszre3.json": "re3-rt",
            "assets/re7/rszre7.json": "re7-rt",
            "assets/re8/rszre8.json": "re8",
        })
