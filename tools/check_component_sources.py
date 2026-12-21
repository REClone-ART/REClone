"""Check the component inventory offline, report upstream changes or verify source pins."""
import argparse
import json
from pathlib import Path
import re
import subprocess
import sys

from verify_upstream import INVENTORY, checked_bytes, checked_tree, github, github_blob, pins

REPORT = Path(__file__).resolve().parents[1] / "docs/research/component_inventory.json"
AREAS = set("serialization animation skeletons rendering textures physics effects audio scenes gameplay archives editor".split())


def catalog(report, original):
    rows = report["repositories"]
    if not original.keys() <= rows.keys() or len({name.lower() for name in rows}) != len(rows):
        raise ValueError("Missing or repeated source repository")
    resolved = {}
    files = {}
    areas = set()
    for repo, item in rows.items():
        pin = item.get("snapshot", original.get(repo))
        if (not re.fullmatch(r"[\w.-]+/[\w.-]+", repo) or not pin or
                not re.fullmatch("[0-9a-f]{40}", pin["revision"]) or pin["paths"] < 1 or
                not re.fullmatch("[0-9a-f]{64}", pin["tree_index_sha256"]) or
                item["area"] not in AREAS | {"context"} or "license_hint" not in item):
            raise ValueError(f"Invalid source record for {repo}")
        if "fork_of" in item and (item["fork_of"] not in rows or item["fork_of"] == repo or
                                  not 0 <= item["distinct_blobs_outside_parent"] <= pin["paths"]):
            raise ValueError(f"Invalid parent comparison for {repo}")
        for path, entry in item.get("files", {}).items():
            oid, digest = entry["blob"], entry["sha256"]
            if (not re.fullmatch("[0-9a-f]{40}", oid) or not re.fullmatch("[0-9a-f]{64}", digest)
                    or files.setdefault(oid, digest) != digest):
                raise ValueError(f"Invalid or inconsistent fingerprint for {repo}/{path}")
            areas.add(entry["area"])
        resolved[repo] = pin
    counts = report["counts"]
    if (areas != AREAS or len(rows) != counts["repositories"] or
            sum(pin["paths"] for pin in resolved.values()) != counts["paths"] or
            sum(len(item.get("files", {})) for item in rows.values()) != counts["selected_paths"]
            or len(files) != counts["selected_blobs"]):
        raise ValueError("Component coverage or counts changed")
    return resolved


def select(rows, area):
    return [name for name, row in rows.items() if not area or row["area"] == area or
            any(f["area"] == area for f in row.get("files", {}).values())]


def changes(repo, pin, request):
    head = request(f"{repo}/commits?per_page=1")[0]["sha"]
    if head == pin["revision"]:
        return None
    old = checked_tree(repo, pin, request(f"{repo}/git/trees/{pin['revision']}?recursive=1"))
    response = request(f"{repo}/git/trees/{head}?recursive=1")
    if response["truncated"]:
        raise ValueError("Incomplete new tree")
    new = {i["path"]: i["sha"] for i in response["tree"] if i["type"] == "blob"}
    return {"from": pin["revision"], "to": head,
            "removed": sorted(old.keys() - new.keys()),
            "added_or_changed": {p: new[p] for p in sorted(new) if old.get(p) != new[p]},
            "new_blob_count": len(set(new.values()) - set(old.values()))}


def verify(report, resolved, request, fetch):
    checked = set()
    contents = {}
    for repo, pin in resolved.items():
        response = request(f"{repo}/git/trees/{pin['revision']}?recursive=1")
        tree = checked_tree(repo, pin, response)
        contents[repo] = set(tree.values())
        for path, entry in report["repositories"][repo].get("files", {}).items():
            oid = entry["blob"]
            if tree.get(path) != oid:
                raise ValueError(f"Unexpected source identity at {repo}/{path}")
            if oid not in checked:
                if checked_bytes(fetch(repo, oid), oid) != entry["sha256"]:
                    raise ValueError(f"Unexpected SHA-256 at {repo}/{path}")
                checked.add(oid)
    if len(set().union(*contents.values())) != report["counts"]["distinct_blobs"]:
        raise ValueError("Distinct blob count changed")
    for repo, row in report["repositories"].items():
        if "fork_of" in row:
            extra = contents[repo] - contents[row["fork_of"]]
            if len(extra) != row["distinct_blobs_outside_parent"]:
                raise ValueError(f"Fork comparison changed for {repo}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--changes", action="store_true", help="Use gh to compare default branches with the pins")
    mode.add_argument("--verify", action="store_true", help="Use gh to verify all pinned trees and selected files")
    scope = parser.add_mutually_exclusive_group()
    scope.add_argument("--repo", help="Restrict --changes to a single owner/name")
    scope.add_argument("--area", choices=sorted(AREAS), help="Restrict --changes by repository or file area")
    args = parser.parse_args()
    report = json.loads(REPORT.read_bytes())
    resolved = catalog(report, pins(json.loads(INVENTORY.read_bytes())))
    if (args.repo or args.area) and not args.changes:
        parser.error("--area and --repo require --changes")
    if args.repo and args.repo not in resolved:
        parser.error("Unknown owner/name")
    if args.changes:
        failures = []
        changed = {}
        selected = [args.repo] if args.repo else select(report["repositories"], args.area)
        for repo in selected:
            try:
                result = changes(repo, resolved[repo], github)
                if result is not None:
                    changed[repo] = result
            except (OSError, ValueError, subprocess.SubprocessError, KeyError, IndexError) as error:
                print(f"{repo}: {error}", file=sys.stderr)
                failures.append(repo)
        print(json.dumps({"requested": len(selected), "changed": changed, "unverified": failures}, indent=2))
        return 1 if failures else 0
    if args.verify:
        verify(report, resolved, github, github_blob)
    print(json.dumps({"verified": "pinned sources" if args.verify else "catalog consistency",
                      "inventory": report["counts"]}, indent=2))
    return 0


if __name__ == "__main__":
    sys.exit(main())
