#!/usr/bin/env python3
"""Generate the shared C++/PE resource version header from unified/VERSION."""
import os
import re
import sys
from pathlib import Path

PATTERN = re.compile(r"(0|[1-9][0-9]*)\.(0|[1-9][0-9]*)\.(0|[1-9][0-9]*)(?:-rc\.([1-9][0-9]*))?")

def generate(version: str, source: str = "unknown") -> str:
    if source != "unknown" and not re.fullmatch(r"[0-9a-f]{40}", source):
        raise ValueError("Invalid build source SHA")
    match = PATTERN.fullmatch(version)
    if not match:
        raise ValueError(f"Invalid unified release version: {version!r}")
    major, minor, patch = (int(value) for value in match.groups()[:3])
    candidate = match.group(4)
    revision = int(candidate) if candidate is not None else 65535
    if max(major, minor, patch) > 65535 or (candidate and revision > 65534):
        raise ValueError("PE numeric version exceeds 16-bit field or RC range")
    flags = "VS_FF_PRERELEASE" if candidate else "0"
    return (f"#define GAMEINPUT_UNIFIED_VERSION \"{version}\"\n"
            f"#define GAMEINPUT_UNIFIED_FILEVERSION {major},{minor},{patch},{revision}\n"
            f"#define GAMEINPUT_UNIFIED_FILEFLAGS {flags}\n"
            f'#define GAMEINPUT_UNIFIED_BUILD_SHA "{source}"\n')

if __name__ == "__main__":
    if len(sys.argv) != 2:
        raise SystemExit("usage: generate-unified-version.py OUTPUT_HEADER")
    try:
        version = (Path(__file__).resolve().parents[1] / "unified" / "VERSION").read_text(encoding="utf-8").strip()
        output = Path(sys.argv[1])
        output.parent.mkdir(parents=True, exist_ok=True)
        output.write_text(generate(version, os.getenv("GITHUB_SHA", "unknown")), encoding="ascii")
    except (OSError, ValueError) as error:
        raise SystemExit(str(error)) from error
