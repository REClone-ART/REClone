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
