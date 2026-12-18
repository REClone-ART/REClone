import hashlib
import json
import sys
import tempfile
import unittest
import zipfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools/rsz"))

import ree_resources as ree


class ReferenceTests(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.directory = Path(temp.name)
        self.archive = self.directory / "renamed.zip"
        self.root = self.directory / "cache"
        self.pins = ree.load_pins()
        self.data = {name: b"{}" for name in ree.FILES}
        versions = self.pins["versions"]
        self.pins["qualified_suffixes"] = ["bnk.2.stm", "bnk.2.stm.en"]
        info = {k: {"Version": v, "Locales": []} for k, v in versions.items()}
        info["bnk"]["Locales"] = ["en", "stm"]
        self.data["file_extensions.json"] = json.dumps({
            "Versions": versions, "Info": info
        }).encode()
        self.pins["files"] = {
            k: {"size": len(v), "sha256": hashlib.sha256(v).hexdigest()} for k, v in self.data.items()
        }

    def pack(self, root="REE-Lib-Resources-master"):
        with zipfile.ZipFile(self.archive, "w", zipfile.ZIP_DEFLATED) as archive:
            for name, raw in self.data.items():
                archive.writestr(root + "/re3/" + name, raw)
            archive.writestr(root + "/re3rt/rsz_patch.json", b"unrelated")
            archive.writestr(root + "/resource-info.json", b"ignored")
            archive.writestr("../outside", b"ignored")

    def install(self):
        return ree.import_references(self.root, self.pins, self.archive)

    def test_pinned_profile(self):
        pins = ree.load_pins()
        self.assertEqual(len(pins["versions"]), 81)
        for key, version in dict(user=2, pfb=17, scn=20, mesh=1902042334, tex=190820018,
                                 mdf2=13, rtex=4).items():
            self.assertEqual(pins["versions"][key], version)
        self.assertEqual(sum(pin["size"] for pin in pins["files"].values()), 4058775)

    def test_allowlist_and_reuse(self):
        self.pack()
        self.assertEqual(self.install(), {})
        self.assertEqual(self.install(), {})
        self.archive.unlink()
        self.assertEqual(ree.import_references(self.root, self.pins), {})
        self.assertFalse((self.directory / "outside").exists())
        self.assertEqual({p.name for p in self.root.iterdir()}, {"LICENSE", "re3"})
        self.assertEqual({p.name for p in (self.root / "re3").iterdir()}, set(ree.FILES))

    def test_bad_digest_writes_nothing(self):
        self.data["rsz_patch.json"] = b"[]"
        self.pack()
        with self.assertRaisesRegex(ValueError, "SHA-256"):
            self.install()
        self.assertFalse(self.root.exists())

    def test_missing_legacy_file_never_uses_rt(self):
        del self.data["rsz_patch.json"]
        self.pack()
        with self.assertRaisesRegex(ValueError, "missing"):
            self.install()
        self.assertFalse(self.root.exists())

    def test_duplicate_rejected(self):
        self.pack()
        with zipfile.ZipFile(self.archive, "a") as archive, self.assertWarns(UserWarning):
            archive.writestr("REE-Lib-Resources-master/re3/rsz_patch.json", b"{}")
        with self.assertRaisesRegex(ValueError, "duplicate"):
            self.install()

    def test_local_changes_survive(self):
        self.pack("REE-Lib-Resources-" + self.pins["revision"])
        self.install()
        path = self.root / "re3/efx_structs.json"
        path.write_bytes(b"edited")
        with self.assertRaisesRegex(ValueError, "size"):
            self.install()
        self.assertEqual(path.read_bytes(), b"edited")

    def test_disagreeing_versions_rejected(self):
        self.pack()
        self.pins["versions"]["scn"] = 99
        with self.assertRaisesRegex(ValueError, "version map"):
            self.install()
        self.assertFalse(self.root.exists())

    def test_unknown_qualifier_rejected(self):
        self.pack()
        self.pins["qualified_suffixes"].append("user.2.stm")
        with self.assertRaisesRegex(ValueError, "qualified suffixes"):
            self.install()
        self.assertFalse(self.root.exists())

    def test_patch_ordinals_and_replacements(self):
        patches = {"A": {"FieldPatches": [
            {"Name": "v0", "ReplaceName": "Name"}, {"Name": "x"},
            {"Name": "Name"}, {"Name": "missing"},
        ]}}
        records = {"10": {"name": "A", "fields": [{"name": n} for n in ("x", "Name", "x")]}}
        report = ree.compare_names(patches, records, True)
        self.assertEqual(report["counts"], dict(unique_name=1, repeated_name=1,
                                                replacement_only=1, missing_name=1))
        self.assertEqual(report["fields"][0]["replacement_ordinals"], [1])
        self.assertEqual(report["fields"][1]["original_ordinals"], [0, 2])
        self.assertEqual(records["10"]["fields"][1], {"name": "Name"})

    def test_class_identity_is_required(self):
        patches = {x: {"FieldPatches": [{"Name": "x"}]} for x in ("A", "B")}
        records = {x: {"name": "A", "fields": [{"name": "x"}]} for x in ("1", "2")}
        report = ree.compare_names(patches, records, True)
        self.assertEqual(report["counts"], dict(missing_class=1, ambiguous_class=1))
        self.assertEqual(report["fields"][0]["original_ordinals"], [])
