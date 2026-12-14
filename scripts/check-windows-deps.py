"""Fail if the portable Windows build needs a DLL it does not ship.

Walks the import and delay-import tables of every .exe and .dll in the
given folder. A DLL counts as provided when it is in that folder or is a
Windows system DLL. The MSVC runtime is never accepted from the system:
it is missing on a fresh Windows install, so the ZIP has to carry it.
This is what let a build without libz.dll pass unnoticed: the build
machine had every DLL, the user's PC did not.
"""

import os
import re
import struct
import sys

MUST_SHIP = re.compile(r"^(msvcp|vcruntime|concrt)\d", re.IGNORECASE)


def imports(path: str) -> list[str]:
    data = open(path, "rb").read()
    pe = struct.unpack_from("<I", data, 0x3C)[0]
    nsec = struct.unpack_from("<H", data, pe + 6)[0]
    optsz = struct.unpack_from("<H", data, pe + 20)[0]
    opt = pe + 24
    magic = struct.unpack_from("<H", data, opt)[0]
    dirs = opt + (112 if magic == 0x20B else 96)
    secs = [struct.unpack_from("<8sIIII", data, opt + optsz + i * 40) for i in range(nsec)]

    def offset(rva: int) -> int:
        for _, vsize, va, rsize, raw in secs:
            if va <= rva < va + max(vsize, rsize):
                return rva - va + raw
        raise ValueError(f"{path}: RVA {rva:#x} outside all sections")

    names = []
    for index, step, name_at in ((1, 20, 12), (13, 32, 4)):
        rva = struct.unpack_from("<I", data, dirs + index * 8)[0]
        if not rva:
            continue
        pos = offset(rva)
        while name_rva := struct.unpack_from("<I", data, pos + name_at)[0]:
            start = offset(name_rva)
            names.append(data[start : data.index(b"\0", start)].decode())
            pos += step
    return names


def main() -> int:
    base = sys.argv[1]
    system = os.path.join(os.environ.get("SystemRoot", "C:/Windows"), "System32")
    shipped = {f.lower() for _, _, files in os.walk(base) for f in files}
    missing: dict[str, set[str]] = {}
    for root, _, files in os.walk(base):
        for name in files:
            if not name.lower().endswith((".exe", ".dll")):
                continue
            for dll in imports(os.path.join(root, name)):
                low = dll.lower()
                if low in shipped or low.startswith(("api-ms-", "ext-ms-")):
                    continue
                if not MUST_SHIP.match(low) and os.path.exists(os.path.join(system, dll)):
                    continue
                missing.setdefault(dll, set()).add(name)
    for dll, users in sorted(missing.items()):
        print(f"missing {dll} (needed by {', '.join(sorted(users))})")
    if missing:
        return 1
    print(f"all DLLs present ({len(shipped)} files checked)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
