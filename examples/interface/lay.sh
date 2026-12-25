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
for library in rows zlib sqlite3 atlas verse; do cp -R "$out/interface/$library" "$here/program/generated/"; done
cp "$out/$2/interface"/lib{rows,z,sqlite3,atlas-c,verse-c}.okso "$here/program/images/"
cp -R "$out/interface"/{sqlite3,sqlitecpp} "$here/own-tests/generated/"
cp "$out/$2/interface/libsqlitecpp-c.okso" "$here/own-tests/images/"
# SQLiteCpp's tests call SQLite too, upon what SQLiteCpp opened: the SQLite in its image.
sed 's/libsqlite3\.okso/libsqlitecpp-c.okso/' "$out/interface/sqlite3/src/sqlite3.c" > "$here/own-tests/generated/sqlite3/src/sqlite3.c"
