#!/usr/bin/env bash
# lay.sh <out> <arch>: what build.sh made, laid where the two programs of this example take it from: the images each
# carries, and the interfaces it compiles.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
out=$(cd "$1" && pwd)
for program in program own-tests; do
  rm -rf "$here/$program/images" "$here/$program/generated"
  mkdir -p "$here/$program/images" "$here/$program/generated"
done
for library in rows zlib sqlite3 atlas verse saying; do cp -R "$out/interface/$library" "$here/program/generated/"; done
cp "$out/$2/interface"/lib{rows,z,sqlite3,atlas-c,verse-c,saying-c,okrt}.okso "$here/program/images/"
cp -R "$out/interface"/{sqlite3,sqlitecpp} "$here/own-tests/generated/"
# Its image and the run-time that needs are carried as mcpp carries them (mcpp SPEC-014 §6.1): one block, with names and
# bytes at offsets from its start.
python3 - "$here/own-tests/images/carried.bin" "$out/$2/interface"/lib{sqlitecpp-c,okrt}.okso <<'BLOCK'
import pathlib, struct, sys
block, *images = map(pathlib.Path, sys.argv[1:])
names, held, rows = b"", b"", []
head = 8 + 24 * len(images)
data = (head + sum(len(i.name) + 1 for i in images) + 15) // 16 * 16
for image in images:
    held = held.ljust((len(held) + 15) // 16 * 16, b"\0")
    rows.append((head + len(names), data + len(held), image.stat().st_size))
    names += image.name.encode() + b"\0"
    held += image.read_bytes()
table = b"".join(struct.pack("<QQQ", *row) for row in rows)
block.write_bytes((struct.pack("<II", 1, len(images)) + table + names).ljust(data, b"\0") + held)
BLOCK
# SQLiteCpp's tests call SQLite too, upon what SQLiteCpp opened: the SQLite in its image.
sed 's/libsqlite3\.okso/libsqlitecpp-c.okso/' "$out/interface/sqlite3/src/sqlite3.c" > "$here/own-tests/generated/sqlite3/src/sqlite3.c"
