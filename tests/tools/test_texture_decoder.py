"""Verify the bundled decoder and upstream license without network access."""
import hashlib
import json
from pathlib import Path
import unittest


class TextureDecoderSource(unittest.TestCase):
    def test_upstream_files(self):
        folder = Path(__file__).resolve().parents[2] / "third_party/texture_decoding"
        pin = json.loads((folder / "manifest.json").read_bytes())
        self.assertEqual(pin["repository"], "iOrange/bcdec")
        self.assertRegex(pin["revision"], r"^[0-9a-f]{40}$")
        self.assertEqual(set(pin["files"]), {"bcdec.h", "LICENSE"})
        for name, blob in pin["files"].items():
            data = (folder / name).read_bytes()
            self.assertEqual(hashlib.sha1(f"blob {len(data)}\0".encode() + data).hexdigest(), blob, name)
