#!/usr/bin/env python3
"""Verify the imported SDL3 snapshot. No network, writes or release operations."""
import json
from pathlib import Path
import subprocess

root = Path(__file__).resolve().parents[1]
manifest = json.loads((root / "UPSTREAM_SOURCES.json").read_text(encoding="utf-8"))
assert manifest["branch"] == "Gameinput" and manifest["schema"] == 1
entry = manifest["sources"]["sdl3"]
assert entry["location"] == "backends/sdl3"
actual = subprocess.check_output(
    ["git", "-C", str(root), "rev-parse", "HEAD:backends/sdl3"], text=True
).strip()
if actual != entry["tree"]:
    raise SystemExit(f"SDL3 snapshot drift: pinned={entry['tree']} actual={actual}")
print(f"Verified SDL3 source tree: {actual} (upstream {entry['commit']})")
print(f"XInput baseline: {manifest['sources']['xinput']['commit']}")
assert manifest["unifiedVersion"] == (root / "unified" / "VERSION").read_text(encoding="utf-8").strip()
print(f"Unified {manifest['unifiedVersion']}: correlation/adaptive release candidate; specialized engines still built independently.")
