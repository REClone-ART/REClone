"""Keep optional dictionaries out of tests that need a standalone CLI."""
from pathlib import Path
import shutil
import sys
import tempfile
import time


def _remove_copy(path):
    # Windows can briefly retain the image after the process has exited.
    # Retry only this copy. Directory cleanup and all other errors stay strict.
    for delay in (0.02, 0.05, 0.1, 0.25, 0.5):
        try:
            path.unlink()
            return
        except PermissionError as error:
            if getattr(error, "winerror", None) not in (5, 32, 33):
                raise
            time.sleep(delay)
    path.unlink()


def isolated_cli(test, source):
    temp = tempfile.TemporaryDirectory()
    test.addCleanup(temp.cleanup)
    path = Path(shutil.copy2(source, temp.name))
    if sys.platform == "win32":
        # unittest runs these in reverse order, before directory removal.
        test.addCleanup(_remove_copy, path)
    return path
