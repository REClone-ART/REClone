"""Compare a local REasy data directory with the project's pinned snapshot offline."""
import argparse
import hashlib
import json
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2] / "resources" / "metadata"


def digest(path):
    value = hashlib.sha256()
    with path.open("rb") as stream:
        for chunk in iter(lambda: stream.read(1024 * 1024), b""):
            value.update(chunk)
    return value.hexdigest()


def audit(root, expected):
    if not root.is_dir():
        raise ValueError(f"Missing directory {root}")
    result = {"matched": 0, "pointers": [], "missing": [], "different": [], "extra": []}
    seen = set()
    for path in sorted(root.rglob("*")):
        name = path.relative_to(root).as_posix()
        if path.is_symlink():
            raise ValueError(f"Refusing symlink {name}")
        if not path.is_file():
            continue
        if name not in expected:
            result["extra"].append(name)
            continue
        seen.add(name)
        pin = expected[name]
        content = pin.get("lfs_object", pin)
        size = path.stat().st_size
        if size == content["bytes"] and digest(path) == content["sha256"]:
            result["matched"] += 1
        elif "lfs_object" in pin and size == pin["bytes"] and digest(path) == pin["sha256"]:
            result["pointers"].append(name)
        else:
            result["different"].append(name)
    result["missing"] = sorted(set(expected) - seen)
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("data", type=Path, help="Local REasy resources/data directory")
    args = parser.parse_args()
    inventory = json.loads((ROOT / "inventory.json").read_bytes())
    try:
        report = audit(args.data, inventory["files"])
    except (ValueError, OSError) as exc:
        parser.error(str(exc))
    print(json.dumps({"revision": inventory["revision"], **report}, indent=2))
    return 0 if report["matched"] == len(inventory["files"]) and not report["extra"] else 3


if __name__ == "__main__":
    raise SystemExit(main())
