#!/usr/bin/env python3
# as-bfd.py <image>: the GNU hash of an image that exports nothing, as GNU ld writes it: the
# first hashed name stated as the one after the null symbol. lld states the number of the
# names there; which linker a build has is not the question this image asks.
import struct, sys

path = sys.argv[1]
data = bytearray(open(path, "rb").read())
assert data[:5] == b"\x7fELF\x02", "a 64-bit image"
phoff, = struct.unpack_from("<Q", data, 32)
phnum, = struct.unpack_from("<H", data, 56)
loads, dynamic = [], None
for i in range(phnum):
    kind, _, offset, address, _, size = struct.unpack_from("<IIQQQQ", data, phoff + 56 * i)
    if kind == 1:
        loads.append((address, offset, size))
    elif kind == 2:
        dynamic = (offset, size)

def at(address):
    return next(o + address - a for a, o, n in loads if a <= address < a + n)

for k in range(dynamic[1] // 16):
    tag, value = struct.unpack_from("<qQ", data, dynamic[0] + 16 * k)
    if tag == 0x6FFFFEF5:
        table = at(value)
        buckets, first, words, _ = struct.unpack_from("<4I", data, table)
        assert not any(struct.unpack_from("<%dI" % buckets, data, table + 16 + 8 * words)), "it exports a name"
        assert first > 1, "it is as GNU ld writes it already"
        struct.pack_into("<I", data, table + 4, 1)
        open(path, "wb").write(data)
        sys.exit(0)
sys.exit("no GNU hash")
