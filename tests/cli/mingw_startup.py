"""Verify that the MinGW Release CLI runs without the toolchain or its DLLs."""
import ctypes
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile


def main():
    # Keep a regression in the child process from opening a Windows dialog.
    kernel = ctypes.WinDLL("kernel32")
    previous = kernel.SetErrorMode(0x0001 | 0x0002)
    try:
        with tempfile.TemporaryDirectory() as directory:
            exe = shutil.copy2(Path(sys.argv[1]).resolve(), directory)
            system = Path(os.environ["SystemRoot"])
            env = dict(os.environ, PATH=os.pathsep.join(map(str, (system / "System32", system))))
            run = subprocess.run([exe, "--version"], cwd=directory, env=env,
                                 capture_output=True, timeout=15)
            if run.returncode or b"REClone" not in run.stdout:
                raise RuntimeError(f"Isolated startup failed ({run.returncode:#x}): {run.stderr[:300]!r}")
    finally:
        kernel.SetErrorMode(previous)


if __name__ == "__main__":
    main()
