#!/usr/bin/env bash
# build.sh <out>: the libraries of this example as images for each architecture, into <out>/<arch>/interface/, and the
# interface a program of each system uses them by, into <out>/interface/<library>/. OPENKAL_INTERFACE names the program
# that makes it.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
mkdir -p "$1"
out=$(cd "$1" && pwd)
for library in rows zlib sqlite3; do
  for arch in x86_64 aarch64; do
    ( cd "$here/$library" && "${MCPP:-mcpp}" build --release --target "$arch-openkal" )
    mkdir -p "$out/$arch/interface"
    cp "$(ls -t "$here/$library/target/$arch-openkal"/*/bin/lib*.okso | head -1)" "$out/$arch/interface/"
  done
  python3 "$here/generate.py" "$here/$library" "$out" "$out/interface/$library" ${2:-}
done
