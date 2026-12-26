#!/usr/bin/env bash
# build.sh <out>: the libraries of this example as images for each architecture, into <out>/<arch>/interface/, and the
# interface a program of each system uses them by, into <out>/interface/<library>/. A library of C++ has a side of its
# own at the boundary, and its image is built once more with that. OPENKAL_INTERFACE names the program that makes the
# interfaces.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
mkdir -p "$1"
out=$(cd "$1" && pwd)
named() { sed -n 's/^name *= *"\(.*\)"/\1/p' "$here/$1/mcpp.toml" | head -1; }
# built <library> <arch> <name in out> [arguments of mcpp build]
built() {
  local library=$1 arch=$2 name=$3
  shift 3
  ( cd "$here/$library" && "${MCPP:-mcpp}" build --release --target "$arch-openkal" "$@" )
  local made
  made=$(ls -t "$here/$library/target/$arch-openkal"/*/bin/lib"$(named "$library")".okso | head -1)
  cp "$made" "$out/$arch/interface/$name"
  # Its run-time (openkal-platform 0.34): a library's image needs the one beside it, as in a package.
  cp "$(dirname "$made")/libokrt.okso" "$out/$arch/interface/"
}
for library in rows zlib sqlite3 atlas verse saying sqlitecpp; do
  name=$(named "$library")
  for arch in x86_64 aarch64; do
    mkdir -p "$out/$arch/interface"
    built "$library" "$arch" "lib$name.okso"
  done
  python3 "$here/generate.py" "$here/$library" "$out" "$out/interface/$library" ${2:-}
  [ -d "$here/$library/library" ] || continue
  for arch in x86_64 aarch64; do
    built "$library" "$arch" "lib$name-c.okso" --features interface
    rm "$out/$arch/interface/lib$name.okso"
  done
done
