"""Repeat the pinned asset source review. No checkouts or source files are written."""

import argparse
import base64
from concurrent.futures import ThreadPoolExecutor
from fnmatch import fnmatchcase
import hashlib
import json
from pathlib import Path
import subprocess

from stage_references import source_path


ROOT = Path(__file__).resolve().parents[1]
INVENTORY = ROOT / "docs/research/upstream_inventory.json"
MANIFEST = ROOT / "third_party/references/manifest.json"


def index_digest(entries):
    lines = (f"{key}\t{value}\n" for key, value in sorted(entries.items()))
    return hashlib.sha256("".join(lines).encode()).hexdigest()


def checked_tree(repo, pin, response):
    if response["truncated"]:
        raise ValueError(f"Incomplete tree for {repo}")
    rows = [item for item in response["tree"] if item["type"] == "blob"]
    tree = {item["path"]: item["sha"] for item in rows}
    if (len(tree) != len(rows) or len(tree) != pin["paths"]
            or index_digest(tree) != pin["tree_index_sha256"]):
        raise ValueError(f"Tree mismatch for {repo}")
    return tree


def checked_bytes(data, oid):
    if hashlib.sha1(f"blob {len(data)}\0".encode() + data).hexdigest() != oid:
        raise ValueError(f"Unexpected bytes for {oid}")
    return hashlib.sha256(data).hexdigest()


def select(trees, patterns):
    # Match the entire repository-relative name, including nested directories.
    paths = {}
    for repo, globs in patterns.items():
        for pattern in globs:
            hits = {p: oid for p, oid in trees[repo].items() if fnmatchcase(p, pattern)}
            if not hits:
                raise ValueError(f"Empty selection in {repo} for {pattern}")
            for path, oid in hits.items():
                paths[repo, path] = oid
    return paths


def pins(inventory):
    review = inventory["asset_review"]
    sources = {**inventory["repositories"], **inventory["supplement"]["repositories"]}
    if sources.keys() & review["repositories"].keys() or review["updates"].keys() - sources.keys():
        raise ValueError("Duplicate project or unknown update in asset review")
    return {**sources, **review["repositories"], **review["updates"]}


def verify(trees, patterns, sources, get_blob):
    local = {}
    entries = 0
    for repo, source in sources.items():
        for path, oid in source["files"].items():
            if trees[repo].get(path) != oid:
                raise ValueError(f"Upstream reference changed at {repo}/{path}")
            local[oid] = checked_bytes(source_path(source, path).read_bytes(), oid)
            entries += 1

    paths = select(trees, patterns)
    owners = {oid: repo for (repo, _), oid in paths.items()}

    def download(oid):
        data = get_blob(owners[oid], oid)
        digest = checked_bytes(data, oid)
        if oid in local and local[oid] != digest:
            raise ValueError(f"Local bytes differ for {oid}")
        return oid, digest, len(data)

    with ThreadPoolExecutor(max_workers=4) as pool:
        results = list(pool.map(download, sorted(owners)))
    return {
        "repositories": len(trees),
        "paths": sum(map(len, trees.values())),
        "unique_blobs": len({oid for tree in trees.values() for oid in tree.values()}),
        "reference_paths": entries,
        "reference_blobs": len(local),
        "selected_repositories": len(patterns),
        "selected_paths": len(paths),
        "selected_blobs": len(owners),
        "selected_bytes": sum(size for _, _, size in results),
        "selected_local_blobs": len(owners.keys() & local.keys()),
        "content_index_sha256": index_digest({oid: sha for oid, sha, _ in results}),
    }


def github(path):
    return json.loads(subprocess.check_output(["gh", "api", f"repos/{path}"], timeout=90))


def github_blob(repo, oid):
    response = github(f"{repo}/git/blobs/{oid}")
    if response["encoding"] != "base64":
        raise ValueError(f"Unsupported response for {oid}")
    return base64.b64decode(response["content"])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--github", action="store_true", required=True,
                        help="Use gh for one request per tree and per distinct selected blob")
    parser.parse_args()
    inventory = json.loads(INVENTORY.read_bytes())
    review = inventory["asset_review"]
    trees = {}
    for repo, pin in pins(inventory).items():
        response = github(f"{repo}/git/trees/{pin['revision']}?recursive=1")
        trees[repo] = checked_tree(repo, pin, response)
    result = verify(trees, review["source_patterns"], json.loads(MANIFEST.read_bytes()), github_blob)
    print(json.dumps(result, indent=2))
    if result != review["verified"]:
        raise SystemExit("Asset source review differs from the recorded results.")


if __name__ == "__main__":
    main()
