#!/usr/bin/env python3
"""Verify complete CI archives, exact provenance and PE architecture, then zip."""
import hashlib
from pathlib import Path
import re
import struct
import sys
import zipfile


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def validate_pe(path, arch, dll=True):
    data = path.read_bytes()
    if len(data) < 64 or data[:2] != b"MZ":
        raise ValueError(f"{path}: invalid DOS header")
    pe = struct.unpack_from("<I", data, 0x3c)[0]
    if pe + 26 > len(data) or data[pe:pe + 4] != b"PE\0\0":
        raise ValueError(f"{path}: invalid PE header")
    machine = struct.unpack_from("<H", data, pe + 4)[0]
    magic = struct.unpack_from("<H", data, pe + 24)[0]
    expected = (0x14c, 0x10b) if arch == "x86" else (0x8664, 0x20b)
    if (machine, magic) != expected:
        raise ValueError(f"{path}: architecture mismatch")
    if bool(struct.unpack_from("<H", data, pe + 22)[0] & 0x2000) != dll:
        raise ValueError(f"{path}: wrong PE image type")


def verify(directory, version, source, arch):
    files = {f.name: f for f in directory.iterdir()}
    if not all(f.is_file() and not f.is_symlink() for f in files.values()):
        raise ValueError(f"{directory}: unexpected nested directory or symlink")
    required = {"gameinput.dll", "SDL3.dll", "gameinput.ini", "README.md", "TEST_FR.md",
                "VERSION", "BUILD_INFO.txt", "SHA256SUMS.txt"}
    if int(version.split(".",1)[0])>=1:
        required |= {"INSTALL.md", "API_COVERAGE.md", "unified-log-report.exe", "STRESS_TESTS.txt"}
    major_minor = tuple(int(x) for x in version.split("-", 1)[0].split(".")[:2])
    if major_minor >= (1, 6):
        required |= {"gamecontrollerdb.txt", "SDL_GameControllerDB-LICENSE.txt"}
    if not required <= files.keys():
        raise ValueError(f"{directory}: incomplete artifact")
    if files["VERSION"].read_text().strip() != version:
        raise ValueError("VERSION mismatch")
    lines = files["BUILD_INFO.txt"].read_text(encoding="utf-8-sig").splitlines()
    for field in (f"Source: {source}", f"Version: {version}", f"Architecture: {arch}"):
        if lines.count(field) != 1:
            raise ValueError(f"Incorrect provenance: {field}")
    expected = {}
    for line in files["SHA256SUMS.txt"].read_text(encoding="utf-8-sig").splitlines():
        match = re.fullmatch(r"([0-9a-f]{64})  ([A-Za-z0-9_.-]+)", line)
        if not match or match[2] in expected or match[2] in {".", "..", "SHA256SUMS.txt"}:
            raise ValueError("Unsafe or malformed manifest")
        expected[match[2]] = match[1]
    if set(expected) != set(files) - {"SHA256SUMS.txt"}:
        raise ValueError("Incomplete manifest")
    for name, value in expected.items():
        if digest(files[name]) != value:
            raise ValueError(f"Checksum mismatch: {name}")
    for name in ("gameinput.dll", "SDL3.dll"):
        validate_pe(files[name], arch)
    if "unified-log-report.exe" in files:
        validate_pe(files["unified-log-report.exe"], arch, dll=False)
    return sorted(files.values())


def package(root, version, source):
    if not re.fullmatch(r"\d+\.\d+\.\d+(?:-rc\.\d+)?", version) or not re.fullmatch(r"[0-9a-f]{40}", source):
        raise ValueError("Invalid version/source")
    output = []
    for arch in ("x86", "x64"):
        name = f"gameinput-unified-{version}-{arch}"
        directory = root / name
        if directory.is_symlink():
            raise ValueError("Artifact directory is a link")
        files = verify(directory, version, source, arch)
        archive = root / f"{name}.zip"
        with zipfile.ZipFile(archive, "x", compression=zipfile.ZIP_DEFLATED) as z:
            for file in files:
                z.write(file, file.name)
        with zipfile.ZipFile(archive) as z:
            if z.testzip() is not None:
                raise ValueError("ZIP checksum failure")
        output.append(f"{digest(archive)}  {archive.name}")
    (root / "SHA256SUMS.txt").write_text("\n".join(output) + "\n", encoding="ascii")


if __name__ == "__main__":
    if len(sys.argv) != 4:
        raise SystemExit("Usage: verify-unified-release.py DIST VERSION SOURCE_SHA")
    try:
        package(Path(sys.argv[1]), sys.argv[2], sys.argv[3])
    except (OSError, ValueError, struct.error) as error:
        raise SystemExit(str(error)) from error
