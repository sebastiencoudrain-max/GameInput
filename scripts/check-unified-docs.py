#!/usr/bin/env python3
"""Validate current integration version headers without rejecting historical sections."""
import json
from pathlib import Path
import re

ROOT = Path(__file__).resolve().parents[1]
VERSION_PATTERN = re.compile(r"\d+\.\d+\.\d+(?:-rc\.\d+)?")
CURRENT_HEADER = re.compile(r"GameInput (?:unified|unifié)(?: —)? (" + VERSION_PATTERN.pattern + r")\b")
CURRENT_DOCS = ("README.md", "INTEGRATION.md", "unified/README.md", "unified/TEST_FR.md")


def check(root: Path) -> str:
    version = (root / "unified/VERSION").read_text(encoding="utf-8").strip()
    if not VERSION_PATTERN.fullmatch(version):
        raise ValueError(f"Invalid unified version: {version!r}")
    manifest = json.loads((root / "UPSTREAM_SOURCES.json").read_text(encoding="utf-8"))
    if manifest.get("unifiedVersion") != version:
        raise ValueError("UPSTREAM_SOURCES.json version mismatch")
    for relative in CURRENT_DOCS:
        lines = (root / relative).read_text(encoding="utf-8").splitlines()
        found = set(CURRENT_HEADER.findall("\n".join(lines[:5])))
        if found != {version}:
            raise ValueError(f"{relative}: expected {version} in current header, got {sorted(found)}")
    return version


if __name__ == "__main__":
    try:
        print(f"Current documentation and manifest agree: {check(ROOT)}")
    except (OSError, ValueError) as error:
        raise SystemExit(str(error)) from error
