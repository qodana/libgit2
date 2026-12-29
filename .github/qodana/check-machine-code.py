"""Fails when an MSVC static library holds an object compiled with /GL.

Such an object, an "anonymous object" with link-time code generation's intermediate code instead
of machine code, links only with the exact MSVC version that compiled it (fatal error C1047), so a
prebuilt library must hold none.

Usage: check-machine-code.py <library.lib>
"""
import struct
import sys


def members(data):
    if data[:8] != b"!<arch>\n":
        sys.exit(f"{sys.argv[1]}: not an archive")
    offset = 8
    long_names = b""
    while offset < len(data):
        header = data[offset:offset + 60]
        name = header[0:16].decode().rstrip()
        size = int(header[48:58].decode())
        body = data[offset + 60:offset + 60 + size]
        offset += 60 + size + (size & 1)
        if name == "//":
            long_names = body
        elif name == "/":
            continue  # a symbol index
        else:
            if name[1:].isdigit():
                start = int(name[1:])
                name = long_names[start:long_names.index(b"\0", start)].decode()
            yield name, body


def main():
    with open(sys.argv[1], "rb") as f:
        data = f.read()
    count = 0
    ltcg = []
    for name, body in members(data):
        count += 1
        sig1, sig2, version = struct.unpack_from("<HHH", body, 0)
        # An import object has version 0; every other anonymous object (version 1 or 2) is /GL's.
        if sig1 == 0 and sig2 == 0xFFFF and version >= 1:
            ltcg.append(name)
    if ltcg:
        print(f"{sys.argv[1]}: {len(ltcg)} of {count} objects compiled with /GL, e.g. {ltcg[0]}", file=sys.stderr)
        sys.exit(1)
    print(f"{sys.argv[1]}: {count} objects, all machine code")


main()
