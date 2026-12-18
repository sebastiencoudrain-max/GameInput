#!/usr/bin/env python3
"""Verify all exact backend snapshots and the unified version. No writes or network."""
import json
from pathlib import Path
import subprocess

root = Path(__file__).resolve().parents[1]
manifest = json.loads((root / "UPSTREAM_SOURCES.json").read_text(encoding="utf-8"))
if manifest.get("schema") != 2 or manifest.get("branch") != "main":
    raise SystemExit("Incorrect monorepo manifest")
for branch, entry in manifest["sourceSnapshots"].items():
    actual = subprocess.check_output(
        ["git", "-C", str(root), "rev-parse", "HEAD:" + entry["location"]], text=True
    ).strip()
    if actual != entry["tree"]:
        raise SystemExit(f"{branch} snapshot drift: pinned={entry['tree']} actual={actual}")
    print(f"Verified {branch}: {actual} (upstream {entry['commit']})")
if manifest["sources"]["sdl3"]["tree"] != manifest["sourceSnapshots"]["gameinput2sdl3"]["tree"]:
    raise SystemExit("SDL3 source pin mismatch")
import hashlib
for name, entry in manifest.get("vendoredData", {}).items():
    for key, digest in (("path", "sha256"), ("licensePath", "licenseSha256")):
        actual = hashlib.sha256((root / entry[key]).read_bytes()).hexdigest()
        if actual != entry[digest]:
            raise SystemExit(f"{name} drift: {entry[key]} pinned={entry[digest]} actual={actual}")
    print(f"Verified {name}: {entry['path']} (upstream {entry['commit']})")
if manifest["unifiedVersion"] != (root / "unified" / "VERSION").read_text(encoding="utf-8").strip():
    raise SystemExit("Unified version mismatch")
print(f"Unified {manifest['unifiedVersion']}: source pins verified (physical acceptance is separate)")
