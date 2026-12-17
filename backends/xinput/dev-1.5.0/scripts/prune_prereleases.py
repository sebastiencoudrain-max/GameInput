#!/usr/bin/env python3
"""Conservative retention of published, project-owned pre-releases.

Only release objects (and their binary assets) are deleted. Git refs are
never deleted. This script runs from the trusted default branch.
"""
import argparse
import collections
import json
import os
import re
import subprocess

DEV = re.compile(r"v(\d+)\.(\d+)\.(\d+)-dev-[0-9a-f]{12}")
RC = re.compile(r"v(\d+)\.(\d+)\.(\d+)-rc([1-9]\d*)")
EXP = re.compile(r"(steaminput-exp|hid-research|sdl3-exp)-[0-9a-f]{12}")


def classify(tag):
    m = DEV.fullmatch(tag)
    if m:
        return "dev", tuple(map(int, m.groups())), 0
    m = RC.fullmatch(tag)
    if m:
        return "rc", tuple(map(int, m.groups()[:3])), int(m.group(4))
    m = EXP.fullmatch(tag)
    if m:
        return "exp", m.group(1), 0
    return None


def eligible(release):
    return (release.get("prerelease") is True
            and release.get("draft") is False
            and bool(release.get("published_at"))
            and classify(release["tag_name"]) is not None)


def complete(release):
    kind = classify(release["tag_name"])[0]
    suffixes = ["-x64.zip", "-x86.zip", "-source.zip", "-SHA256.txt"]
    if kind in ("dev", "rc"):
        suffixes += ["-tools-x64.zip", "-tools-x86.zip"]
    names = {a["name"] for a in release.get("assets", [])
             if a.get("state") == "uploaded" and a.get("size", 0) > 0}
    return all(release["tag_name"] + s in names for s in suffixes)


def publication_order(r):
    return r["published_at"], r["id"]


def plan(releases):
    candidates = [r for r in releases if eligible(r)]
    rc_groups = collections.defaultdict(list)
    exp_groups = collections.defaultdict(list)
    development = []
    for r in candidates:
        kind, version, _ = classify(r["tag_name"])
        if kind == "rc":
            rc_groups[version].append(r)
        elif kind == "exp":
            exp_groups[version].append(r)
        else:
            development.append(r)
    actions = []
    frozen = {}
    for version, group in rc_groups.items():
        newest = max(group, key=lambda r: (classify(r["tag_name"])[2], publication_order(r)))
        if complete(newest):
            frozen[version] = newest
            actions.extend((r, newest) for r in group if r["id"] != newest["id"])
    active = []
    for r in development:
        version = classify(r["tag_name"])[1]
        if version in frozen:
            actions.append((r, frozen[version]))
        else:
            active.append(r)
    if active:
        newest = max(active, key=lambda r: (classify(r["tag_name"])[1], publication_order(r)))
        if complete(newest):
            actions.extend((r, newest) for r in active if r["id"] != newest["id"])
    for group in exp_groups.values():
        newest = max(group, key=publication_order)
        if complete(newest):
            actions.extend((r, newest) for r in group if r["id"] != newest["id"])
    return sorted(actions, key=lambda pair: pair[0]["id"])


def gh(*args):
    return subprocess.check_output(["gh", "api", *args], text=True)


def get(repo, release_id):
    return json.loads(gh(f"repos/{repo}/releases/{release_id}"))


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--apply", action="store_true", help="delete obsolete release objects")
    args = parser.parse_args()
    repo = os.environ["GITHUB_REPOSITORY"]
    pages = json.loads(gh("--paginate", "--slurp", f"repos/{repo}/releases?per_page=100"))
    releases = [r for page in pages for r in page]
    actions = plan(releases)
    print(f"{len(actions)} obsolete pre-release(s); apply={args.apply}", flush=True)
    for old, replacement in actions:
        print(f"{old['tag_name']} -> keep {replacement['tag_name']}", flush=True)
        if not args.apply:
            continue
        # Re-read both objects immediately before deleting. Never act on a
        # stable, draft, renamed or incomplete replacement.
        current = get(repo, old["id"])
        keep = get(repo, replacement["id"])
        if (not eligible(current) or not eligible(keep)
                or current["tag_name"] != old["tag_name"]
                or keep["tag_name"] != replacement["tag_name"]
                or not complete(keep)):
            raise RuntimeError("Release state changed; abort cleanup")
        # DELETE the release object only. No --cleanup-tag and no git push.
        subprocess.run(["gh", "api", "--method", "DELETE",
                        f"repos/{repo}/releases/{old['id']}"], check=True)
        print(f"Deleted release {old['tag_name']}; retained Git tag", flush=True)


if __name__ == "__main__":
    main()
