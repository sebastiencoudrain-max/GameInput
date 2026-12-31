#!/usr/bin/env python3
"""Check relative links, anchors and the FR/EN structure of the documentation."""
from pathlib import Path
import re
import sys

root = Path(__file__).resolve().parents[1]
errors = []


def anchors(path):
    found = set()
    for title in re.findall(r"^#+ (.+)$", path.read_text(encoding="utf-8"), re.M):
        text = re.sub(r"[`*]", "", title).strip().lower()
        found.add(re.sub(r"[^\w\- ]", "", text).replace(" ", "-"))
    return found


for page in sorted(root.rglob("*.md")):
    if "dist" in page.relative_to(root).parts:
        continue
    for target in re.findall(r"\]\(([^)\s]+)\)", page.read_text(encoding="utf-8")):
        if re.match(r"https?:", target):
            continue
        name, _, anchor = target.partition("#")
        path = (page.parent / name).resolve() if name else page
        if not path.exists():
            errors.append(f"{page.relative_to(root)}: missing {target}")
        elif anchor and anchor not in anchors(path):
            errors.append(f"{page.relative_to(root)}: no anchor {target}")
for fr, en in (("INSTALLATION", "INSTALLATION"), ("CONFIGURATION", "CONFIGURATION"), ("FONCTIONNEMENT", "HOW_IT_WORKS"), ("DEPANNAGE", "TROUBLESHOOTING")):
    shape = [re.findall(r"^#+", (root / "docs" / lang / f"{n}.md").read_text(encoding="utf-8"), re.M) for lang, n in (("fr", fr), ("en", en))]
    if shape[0] != shape[1]:
        errors.append(f"{fr} and {en} have different sections")
version = (root / "VERSION").read_text().strip()
for page in ("README.md", "CHANGELOG.md", "docs/fr/DEPANNAGE.md", "docs/en/TROUBLESHOOTING.md", "docs/fr/INSTALLATION.md", "docs/en/INSTALLATION.md", "examples/oxygen-not-included/README.md"):
    if version not in (root / page).read_text(encoding="utf-8"):
        errors.append(f"{page}: version {version} not mentioned")
print("\n".join(errors) or "documentation OK")
sys.exit(bool(errors))
