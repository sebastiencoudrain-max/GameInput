#!/usr/bin/env python3
"""Check active Markdown relative links; pinned snapshots and historical reviews are immutable."""
from pathlib import Path
import re
from urllib.parse import unquote

root = Path(__file__).resolve().parents[1]
paths = [*root.glob("*.md")]
for folder in ("docs", "unified", "tools", "tests"):
    paths.extend((root / folder).rglob("*.md"))
paths.extend([root / "backends" / "README.md", root / "backends" / "xinput" / "integration" / "README.md",
              root / "reviews" / "README.md"])
missing = []
for path in paths:
    for match in re.finditer(r"\]\(([^\s)]+)\)", path.read_text(encoding="utf-8-sig")):
        target = unquote(match[1].split("#", 1)[0])
        if not target or target.startswith(("https:", "http:", "mailto:", "/")):
            continue
        if not (path.parent / target).exists():
            missing.append(f"{path.relative_to(root)}: {target}")
if missing:
    raise SystemExit("\n".join(missing))
print(f"Verified relative Markdown links in {len(paths)} active documents.")
