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
cp "$out/$2/interface"/lib{rows,z,sqlite3,atlas-c,verse-c,saying-c}.okso "$here/program/images/"
cp -R "$out/interface"/{sqlite3,sqlitecpp} "$here/own-tests/generated/"
# Its image is carried as mcpp carries one (mcpp SPEC-014 §6.1): one block, with names and bytes at offsets from its start.
python3 - "$out/$2/interface/libsqlitecpp-c.okso" "$here/own-tests/images/carried.bin" <<'BLOCK'
import pathlib, struct, sys
image, block = map(pathlib.Path, sys.argv[1:])
name, bytes_, head = image.name.encode() + b"\0", image.read_bytes(), 8 + 24
at = (head + len(name) + 15) // 16 * 16
block.write_bytes((struct.pack("<IIQQQ", 1, 1, head, at, len(bytes_)) + name).ljust(at, b"\0") + bytes_)
BLOCK
# SQLiteCpp's tests call SQLite too, upon what SQLiteCpp opened: the SQLite in its image.
sed 's/libsqlite3\.okso/libsqlitecpp-c.okso/' "$out/interface/sqlite3/src/sqlite3.c" > "$here/own-tests/generated/sqlite3/src/sqlite3.c"
