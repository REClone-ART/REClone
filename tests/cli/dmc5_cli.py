"""Exercise the DMC5 subset without a dictionary or game installation."""
import hashlib
import json
from pathlib import Path
import shutil
import struct
import subprocess
import sys
import tempfile
import time
import unittest

from static_model_tests import material_fixture, mesh_fixture, single_uv_fixture
from texture_tests import texture, RED, BLUE


class Dmc5Cli(unittest.TestCase):
    def remove_cli_copy(self):
        # Windows can briefly retain the image after the process has exited.
        # Retry only this test's copy. Directory cleanup and all other errors
        # remain strict, including a lock that outlasts the retry window.
        for delay in (0.02, 0.05, 0.1, 0.25, 0.5):
            try:
                self.cli.unlink()
                return
            except PermissionError as error:
                if getattr(error, "winerror", None) not in (5, 32, 33):
                    raise
                time.sleep(delay)
        self.cli.unlink()

    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        # Keep tests independent of the user's optional DMC5 dictionary.
        self.cli = self.root / EXE.name
        shutil.copy2(EXE, self.cli)
        if sys.platform == "win32":
            self.addCleanup(self.remove_cli_copy)
        self.mesh = self.root / 'model.mesh.1808282334'
        self.mdf = self.root / 'model.mdf2.10'
        self.out = self.root / 'edited.mesh.1808282334'
        self.mesh.write_bytes(mesh_fixture())
        self.mdf.write_bytes(material_fixture())

    def invoke(self, *args, status=0):
        proc = subprocess.run([self.cli, *map(str, args)], cwd=self.root, timeout=15, capture_output=True)
        self.assertEqual(proc.returncode, status, proc.stderr[:400])
        self.assertFalse(list(self.root.glob('.reclone-*.tmp')))
        if status:
            self.assertTrue(proc.stderr)
            self.assertFalse(proc.stdout)
            return proc.stderr
        self.assertFalse(proc.stderr)
        return json.loads(proc.stdout)

    def inspect(self, *args, mesh=None, mdf=None, profile='dmc5', status=0):
        return self.invoke('asset', 'inspect', mesh or self.mesh, '--material', mdf or self.mdf,
                           '--profile', profile, *args, status=status)

    def edit(self, *indices, triangle=1, output=None, profile='dmc5', status=0):
        return self.invoke('asset', 'set-triangle', self.mesh, '--material', self.mdf,
                           '--profile', profile, '--triangle', triangle, '--indices', *indices,
                           '--output', output or self.out, status=status)

    def test_explicit_pair(self):
        for factory, uv in [(mesh_fixture, 2), (single_uv_fixture, 1)]:
            self.mesh.write_bytes(factory())
            result = self.inspect('--triangle', 1, '--vertex', 3)
            self.assertEqual((result['profile'], result['uv_sets']), ('dmc5', uv))
            self.assertEqual(result['vertex']['position'], [0, 0, 1])
            self.assertEqual(result['triangle'], {'index': 1, 'local_indices': [0, 2, 1]})
            self.assertEqual(result['draws'][1]['base_vertex'], 3)
            self.assertEqual(result['materials'][0]['name'], 'Steel')
            self.assertEqual(result['materials'][0]['master'], 'natives/x64/library/surface.mmtr.1808168797')
            self.assertEqual(result['materials'][0]['textures']['ColorMap'], 'natives/x64/paint/color.tex.11')
            self.assertIsNone(result['listed'])
            self.assertEqual(self.mesh.read_bytes(), factory())
        rows = self.invoke('asset', 'materials', self.mdf, '--profile', 'dmc5')
        self.assertEqual(rows['materials'][1], result['materials'][0])
        self.assertIsNone(rows['listed'])
        self.assertEqual(self.mdf.read_bytes(), material_fixture())

    def test_missing_and_invalid_dictionary_are_distinct(self):
        dictionary = self.root / 'resources/metadata/path_lists/DMC5_STM_Release.list'
        dictionary.parent.mkdir(parents=True)
        dictionary.write_bytes(b'wrong')
        self.assertIn(b'SHA-256', self.inspect(status=1))

    def test_suffix_content_and_usage(self):
        other = self.root / 'other.mesh.1808312334'
        other.write_bytes(self.mesh.read_bytes())
        self.inspect(mesh=other, status=1)
        self.inspect(profile='re2-legacy', status=1)
        other = self.root / 'other.mdf2.13'
        other.write_bytes(self.mdf.read_bytes())
        self.inspect(mdf=other, status=1)
        self.inspect('--x64', self.root, status=2)
        self.invoke('asset', 'materials', self.mdf, '--profile', 'dmc5', '--x64', self.root, status=2)
        self.inspect('--triangle', 0, '--triangle', 0, status=2)
        self.inspect('--triangle', 2, status=1)
        self.inspect('--triangle', 0, profile='re2-legacy', status=2)
        self.inspect('--vertex', 6, status=1)
        bad = mesh_fixture()
        struct.pack_into('<I', bad, 4, 21041600)
        self.mesh.write_bytes(bad)
        self.inspect(status=1)
        self.edit(0, 1, 2, status=1)
        self.assertFalse(self.out.exists())

    def test_edit_preserves_gaps_and_unrelated_bytes(self):
        for factory in (mesh_fixture, single_uv_fixture):
            with self.subTest(factory=factory.__name__):
                original = factory()
                original[12:16] = b'keep'
                self.mesh.write_bytes(original)
                same = self.root / (factory.__name__ + '.mesh.1808282334')
                self.assertTrue(self.edit(0, 2, 1, output=same)['reopened'])
                self.assertEqual(original, same.read_bytes())
                report = self.edit(2, 0, 1)
                self.assertTrue(report['reopened'])
                expected = original.copy()
                struct.pack_into('<3H', expected, len(expected) - 8, 2, 0, 1)
                self.assertEqual(self.out.read_bytes(), expected)
                self.assertEqual(self.inspect('--triangle', 1, mesh=self.out)['triangle']['local_indices'], [2, 0, 1])
                self.edit(1, 2, 0, status=1)
                self.assertEqual(self.out.read_bytes(), expected)
                self.assertEqual(self.mesh.read_bytes(), original)
                self.out.unlink()
        self.assertEqual(self.mdf.read_bytes(), material_fixture())

    def test_reject_invalid_edits_before_publication(self):
        for bad in [3, 65535, 65536, 2**32, -1, '0.5']:
            self.edit(1, bad, 2, status=1)
        for t in (2, 2**32-1, 2**32, -1, 'x'):
            self.edit(1, 0, 2, triangle=t, status=1)
        self.edit(0, 1, status=2)
        self.edit(0, 1, 2, profile='re2-legacy', status=2)
        self.edit(0, 1, 2, output=self.mesh, status=1)
        wrong = self.root / 'other.mesh.1808312334'
        self.edit(0, 1, 2, output=wrong, status=1)
        self.assertFalse(wrong.exists())
        self.assertFalse(self.out.exists())
        self.assertEqual(self.mesh.read_bytes(), mesh_fixture())

    def test_tex11_inspect_copy_and_replace(self):
        src = self.root / 'base.tex.11'
        raw = self.root / 'raw'
        for fmt in (71, 72, 80, 98, 99):
            data = texture(fmt=fmt)
            struct.pack_into('<I', data, 4, 11)
            src.write_bytes(data)
            result = self.invoke('tex', 'inspect', src)
            self.assertEqual((result['version'], result['format'], result['mips']), (11, fmt, 2))
            red = RED if fmt >= 98 else bytes((255, 0, 0, 255))
            self.assertEqual(result['rgba8_sha256'], hashlib.sha256(red * 6).hexdigest())
            copy = self.root / f'copy{fmt}.tex.11'
            self.assertTrue(self.invoke('tex', 'copy', src, copy)['reopened'])
            self.assertEqual(copy.read_bytes(), data)
            self.invoke('tex', 'copy', src, copy, status=1)
            block = 16 if fmt >= 98 else 8
            raw.write_bytes(data[-block:])
            replaced = self.root / f'edit{fmt}.tex.11'
            self.assertTrue(self.invoke('tex', 'replace', src, 0, raw, replaced)['reopened'])
            self.assertEqual(replaced.read_bytes(), data[:64] + data[-block:] * 2)
            if fmt >= 98:
                self.assertEqual(self.invoke('tex', 'inspect', replaced)['rgba8_sha256'],
                                 hashlib.sha256(BLUE * 6).hexdigest())
            self.assertEqual(src.read_bytes(), data)
        bad = self.root / 'wrong.tex.10'
        self.invoke('tex', 'copy', src, bad, status=1)
        self.assertFalse(bad.exists())
        self.invoke('tex', 'pair', src, src, status=1)
        src.write_bytes(texture())
        self.invoke('tex', 'inspect', src, status=1)


if __name__ == '__main__':
    EXE = Path(sys.argv.pop(1)).resolve()
    unittest.main(verbosity=2)
