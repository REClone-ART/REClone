"""Restore relative upstream project paths for offline source review only."""

import argparse
import hashlib
import json
from pathlib import Path
import tempfile


ROOT = Path(__file__).resolve().parents[1] / "third_party/references"


def relative(value):
    path = Path(value)
    if path.anchor or ".." in path.parts or "\\" in value or ":" in value or not path.parts:
        raise ValueError(f"Invalid source path {value}")
    return path


def source_path(source, name):
    """Reuse an identical packaged notice while keeping the original name in review copies."""
    path = relative(name)
    if "shared_license" in source and name == "LICENSE.txt":
        notice = relative(source["shared_license"])
        if notice != Path("resources/metadata/LICENSE.txt"):
            raise ValueError(f"Unknown shared notice {notice}")
        return ROOT.parents[1] / notice
    return ROOT / relative(source["root"]) / path


def stage(destination):
    sources = json.loads((ROOT / "manifest.json").read_bytes())
    if destination.exists() or destination.is_symlink():
        raise FileExistsError(f"Choose a new directory: {destination}")
    destination.parent.mkdir(exist_ok=True, parents=True)
    count = 0
    with tempfile.TemporaryDirectory(dir=destination.parent) as temp:
        tree = Path(temp) / "sources"
        for source in sources.values():
            mounted = tree / relative(source["review_path"])
            for name, blob_id in source["files"].items():
                original = source_path(source, name)
                data = original.read_bytes()
                if hashlib.sha1(f"blob {len(data)}\0".encode() + data).hexdigest() != blob_id:
                    raise ValueError(f"Source digest mismatch for {original}")
                target = mounted / relative(name)
                target.parent.mkdir(parents=True, exist_ok=True)
                with target.open("xb") as output:
                    output.write(data)
                count += 1
        tree.rename(destination)
    return count


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("destination", type=Path, help="New folder, e.g. validation/references")
    args = parser.parse_args()
    try:
        print(f"Staged {stage(args.destination)} verified files in {args.destination}")
    except (ValueError, OSError) as error:
        parser.error(str(error))
