"""loaded-same.py <image> <image>: whether what is loaded of two ok images is the same.

What a loader reads: the file bytes of the PT_LOAD segments, which hold the ELF header, the
placement note and the build-id. The place and the number of the section headers, which the ELF
header states too, are of no concern to a loader and are read as zero.
"""
import struct
import sys


def loaded(path):
    data = bytearray(open(path, "rb").read())
    wide = data[4] == 2
    if wide:
        table, (entry, count) = struct.unpack_from("<Q", data, 32)[0], struct.unpack_from("<HH", data, 54)
        data[40:48], data[58:64] = bytes(8), bytes(6)
    else:
        table, (entry, count) = struct.unpack_from("<I", data, 28)[0], struct.unpack_from("<HH", data, 42)
        data[32:36], data[46:52] = bytes(4), bytes(6)
    segments = []
    for at in range(table, table + entry * count, entry):
        if wide:
            kind, _, offset, _, _, size, _, _ = struct.unpack_from("<IIQQQQQQ", data, at)
        else:
            kind, offset, _, _, size, _, _, _ = struct.unpack_from("<IIIIIIII", data, at)
        if kind == 1:
            segments.append(bytes(data[offset:offset + size]))
    return segments


one, other = map(loaded, sys.argv[1:3])
if not one or one != other:
    sys.exit(f"loaded-same: what is loaded of {sys.argv[1]} and {sys.argv[2]} differs")
