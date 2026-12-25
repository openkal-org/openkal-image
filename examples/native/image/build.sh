#!/usr/bin/env bash
# build.sh <arch> <directory>: the two images of this example, for one architecture. The openkal
# declarations are found through CPATH, as the other examples find them. A debugger reads what it needs
# of the library in the library, and of the run-time beside it, in <directory>/debug.
set -euo pipefail
arch="$1"; out="$2"; here="$(cd "$(dirname "$0")" && pwd)"
export CPATH="$here:$here/../../../ld/include:${CPATH:-}"
mkdir -p "$out"
DEBUG="$out/debug" bash "$here/../../build-image.sh" "$arch" "$out/libruntime.okso" "$here/runtime.c"
DEBUG=1 bash "$here/../../build-image.sh" "$arch" "$out/libsums.okso" "$here/sums.c" -- "$out/libruntime.okso"
