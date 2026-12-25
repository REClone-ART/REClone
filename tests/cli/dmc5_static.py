"""Generate independent inputs for the C++ static model regression."""
import struct
import subprocess
import sys
import tempfile
from pathlib import Path

from static_model_tests import material_fixture, mesh_fixture, single_uv_fixture
from texture_tests import texture


def main():
    with tempfile.TemporaryDirectory() as tmp:
        folder = Path(tmp)
        for name, data in [('mesh', mesh_fixture()), ('single', single_uv_fixture()),
                           ('mdf', material_fixture()), ('re3', material_fixture(version=13))]:
            (folder / name).write_bytes(data)
        for fmt in (71, 72, 80, 98, 99):
            data = texture(fmt=fmt)
            struct.pack_into('<I', data, 4, 11)
            (folder / str(fmt)).write_bytes(data)
        subprocess.run([sys.argv[1], str(folder)], check=True)


if __name__ == '__main__':
    main()
