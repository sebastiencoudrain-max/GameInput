"""Report declaration-order slots for the three supported GameInput interface families.

This is a header inventory, not a binary vtable validation. Fail visibly on a
header layout the parser cannot recognize rather than inventing slot numbers.
"""
import argparse
import re
from pathlib import Path

INTERFACES = ("IGameInput", "IGameInputReading", "IGameInputDevice")
# Match the Win32 interface macros used by the legacy header and newer SDK.
METHOD = re.compile(
    r"(?:IFACEMETHOD|STDMETHOD)(?:_\s*\([^,\n]+,\s*(\w+)\)|\s*\((\w+)\))"
)


def inventory(path):
    raw = Path(path).read_text(encoding="utf-8-sig")
    raw = re.sub(r"/\*.*?\*/|//[^\n]*", "", raw, flags=re.S)
    for name in INTERFACES:
        # Either '#define INTERFACE IGameInput' then DECLARE_INTERFACE,
        # or a direct DECLARE_INTERFACE_IID_(IGameInput, IUnknown, ...).
        pattern = (r"(?:#define\s+INTERFACE\s+" + name + r"\b[^\n]*\n\s*"
                   r"DECLARE_INTERFACE_IID_\s*\(\s*INTERFACE\b|"
                   r"DECLARE_INTERFACE_IID_\s*\(\s*" + name + r"\b)"
                   r"[^{]*\{(?P<body>.*?)\};")
        match = re.search(pattern, raw, flags=re.S)
        if not match:
            # Also accept an explicitly declared abstract C++ interface.
            pattern = (r"(?:MIDL_INTERFACE\s*\([^)]*\)\s*" + name +
                       r"\b|\bstruct\s+(?:__declspec\s*\(\s*uuid\s*\([^)]*\)\s*\)\s*)?"
                       + name + r"\b)\s*:\s*(?:public\s+)?IUnknown\b[^{]*\{(?P<body>.*?)\};")
            match = re.search(pattern, raw, flags=re.S)
        if not match:
            raise ValueError(f"{path}: cannot locate declaration for {name}")
        body = match.group("body")
        methods = [m.group(1) or m.group(2) for m in METHOD.finditer(body)]
        if not methods:
            methods = re.findall(r"\bvirtual\b[^;{}]*?\b(\w+)\s*\([^;{}]*?\)\s*(?:const\s*)?(?:noexcept\s*)?=\s*0\s*;", body, re.S)
        if not methods:
            raise ValueError(f"{path}: no methods parsed for {name}")
        # Some C++ headers inherit IUnknown without redeclaring its methods.
        if not any(n in methods for n in ("QueryInterface", "AddRef", "Release")):
            methods = ["QueryInterface", "AddRef", "Release"] + methods
        if methods[:3] != ["QueryInterface", "AddRef", "Release"] or len(set(methods)) != len(methods):
            raise ValueError(f"{path}: invalid IUnknown prefix or duplicate methods for {name}")
        print(f"{name}: {len(methods)} slots")
        for index, method in enumerate(methods):
            print(f"  {index:02d} {method}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("header", type=Path)
    inventory(parser.parse_args().header)
