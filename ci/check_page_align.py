#!/usr/bin/env python3
"""Fail if any packaged native library is not 16 KB page aligned.

Android 15 devices can run with 16 KB pages, and a shared object whose
PT_LOAD segments are aligned for 4 KB is refused by the loader there. The
linker default still varies by project and NDK, so this is asserted on the
built APK rather than trusted.
"""
import struct
import sys
import zipfile

MIN = 16384


def loads(path, data):
    if data[:4] != b"\x7fELF":
        raise ValueError(f"{path}: not an ELF file")
    if data[4] != 2:
        raise ValueError(f"{path}: not a 64-bit ELF")
    phoff = struct.unpack_from("<Q", data, 32)[0]
    phentsize, phnum = struct.unpack_from("<HH", data, 54)
    for i in range(phnum):
        off = phoff + i * phentsize
        if struct.unpack_from("<I", data, off)[0] == 1:  # PT_LOAD
            yield struct.unpack_from("<Q", data, off + 48)[0]


def main(apk):
    bad = []
    checked = 0
    with zipfile.ZipFile(apk) as z:
        for name in z.namelist():
            if not name.startswith("lib/") or not name.endswith(".so"):
                continue
            checked += 1
            aligns = list(loads(name, z.read(name)))
            if any(a < MIN for a in aligns):
                bad.append((name, min(aligns)))
            else:
                print(f"  ok {name} p_align={max(aligns):#x}")

    if not checked:
        sys.exit("no native libraries found in the APK")
    for name, align in bad:
        print(f"  BAD {name} p_align={align:#x} < {MIN:#x}", file=sys.stderr)
    if bad:
        sys.exit(f"{len(bad)} library/libraries are not 16 KB aligned")
    print(f"all {checked} packaged libraries are 16 KB aligned")


if __name__ == "__main__":
    main(sys.argv[1])
