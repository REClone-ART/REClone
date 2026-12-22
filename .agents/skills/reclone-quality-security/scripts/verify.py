"""Run REClone local verification; never commits or pushes."""
import argparse, subprocess, sys
from pathlib import Path
p=argparse.ArgumentParser(); p.add_argument("--root",type=Path,default=Path.cwd()); p.add_argument("--build",default="build"); a=p.parse_args()
root=a.root.resolve()
if not (root/"CMakeLists.txt").is_file() or not (root/"tests/tools").is_dir(): sys.exit("Not a REClone source root")
commands=[["cmake","-S",".","-B",a.build,"-DCMAKE_BUILD_TYPE=Release","-DRECLONE_BUILD_TESTS=ON"],["cmake","--build",a.build,"--config","Release","--parallel","3"],["ctest","--test-dir",a.build,"-C","Release","--output-on-failure"],[sys.executable,"-m","unittest","discover","-s","tests/tools"]]
for cmd in commands:
 print("RUN",cmd,flush=True)
 result=subprocess.run(cmd,cwd=root)
 if result.returncode: sys.exit(result.returncode)
print("All requested local verification commands passed")
