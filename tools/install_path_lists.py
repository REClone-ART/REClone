"""Stage selected Ekey dictionaries beside a built REClone CLI, with no overwrite."""

import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import tempfile
from urllib.request import urlopen


CATALOG = Path(__file__).resolve().parents[1] / "resources/metadata/ekey.json"


def verify(data, pin, name):
    oid = hashlib.sha1(f"blob {len(data)}\0".encode() + data).hexdigest()
    if (len(data) != pin["bytes"] or hashlib.sha256(data).hexdigest() != pin["sha256"]
            or oid != pin["git_blob"]):
        raise ValueError(f"Dictionary size or digest mismatch: {name}")


def install(catalog, profile, root, source):
    key = catalog["profiles"][profile]["list"]
    if not re.fullmatch(r"path_lists/[A-Za-z0-9_]+_STM_Release\.list", key):
        raise ValueError(f"Invalid dictionary path: {key}")
    pin = catalog["files"][key]
    target = root / key
    if target.parent.is_symlink() or target.is_symlink():
        raise ValueError(f"Refusing a symbolic link: {target}")
    limit = pin["bytes"] + 1
    if target.exists():
        with target.open("rb") as stream:
            verify(stream.read(limit), pin, key)
        return "verified"
    if source is not None:
        stream = (source / target.name).open("rb")
    else:
        rev = catalog["revision"]
        url = f"https://raw.githubusercontent.com/Ekey/REE.PAK.Tool/{rev}/Projects/{target.name}"
        stream = urlopen(url, timeout=90)
    with stream:
        data = stream.read(limit)
    verify(data, pin, key)
    # Publish only a complete, verified file. A concurrent writer wins safely.
    with tempfile.TemporaryDirectory(dir=target.parent) as temp:
        staged = Path(temp) / target.name
        staged.write_bytes(data)
        os.link(staged, target)
    return "installed"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cli", type=Path, required=True, help="Built or installed reclone executable")
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--source", type=Path, help="Local Ekey Projects directory")
    mode.add_argument("--download", action="store_true", help="Fetch missing lists at the pinned revision")
    catalog = json.loads(CATALOG.read_bytes())
    selection = parser.add_mutually_exclusive_group(required=True)
    selection.add_argument("--profile", choices=sorted(catalog["profiles"]), action="append")
    selection.add_argument("--all", action="store_true", help="Include every registered dictionary")
    args = parser.parse_args()
    root = args.cli.resolve().parent / "resources/metadata"
    try:
        if not args.cli.is_file() or json.loads((root / CATALOG.name).read_bytes()) != catalog:
            parser.error("Build or install the CLI with the matching dictionary catalog first.")
        for profile in args.profile or sorted(catalog["profiles"]):
            result = install(catalog, profile, root, args.source)
            print(f"{profile} {result}")
    except (OSError, ValueError) as error:
        parser.error(str(error))


if __name__ == "__main__":
    main()
