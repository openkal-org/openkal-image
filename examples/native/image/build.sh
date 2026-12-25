#!/usr/bin/env bash
# build.sh <arch> <directory>: the two images of this example, for one architecture. The openkal
# declarations are found through CPATH, as the other examples find them.
set -euo pipefail
arch="$1"; out="$2"; here="$(cd "$(dirname "$0")" && pwd)"
export CPATH="$here:$here/../../../ld/include:${CPATH:-}"
mkdir -p "$out"
bash "$here/../../build-image.sh" "$arch" "$out/libruntime.okso" "$here/runtime.c"
bash "$here/../../build-image.sh" "$arch" "$out/libsums.okso" "$here/sums.c" -- "$out/libruntime.okso"
