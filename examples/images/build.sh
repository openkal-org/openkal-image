#!/usr/bin/env bash
# build.sh <arch> <directory>: the images of this example, for one architecture.
# The openkal declarations are found through CPATH, as the other examples find
# them; `oki.h' is this repository's.
set -euo pipefail
arch="$1"; out="$2"; here="$(cd "$(dirname "$0")" && pwd)"
export CPATH="$here/../../ld/include:${CPATH:-}"
image() { bash "$here/../build-image.sh" "$arch" "$@"; }
# A build of a source with its own macros: `-D' reaches the compiler by a file.
defined() { local name="$1"; shift; for d in "$@"; do printf '#define %s %s\n' "${d%%=*}" "${d#*=}"; done > "$work/$name.c"; printf '#include "%s"\n' "$here/$name.c" >> "$work/$name.c"; echo "$work/$name.c"; }
work=$(mktemp -d); trap 'rm -rf "$work"' EXIT
export CPATH="$here:$CPATH"
mkdir -p "$out"/{old,a,b,copy}
# The store: its first version, and the next one, which everything runs with.
image "$out/old/libstore-1.okso" "$(defined store STORE=1)" -- --version-script="$here/store-1.map"
image "$out/libstore-1.okso" "$(defined store STORE=2)" -- --version-script="$here/store-2.map"
cp "$out/libstore-1.okso" "$out/copy/libstore-1.okso"
# Two builds of the plug, linked with the first store; a copy of one of them.
for b in a b; do
  WITH="$out/old/libstore-1.okso" CHECK=0 image "$out/$b/libplug.okso" "$(defined plug PLUG="\"$b\"")" -- "$out/old/libstore-1.okso"
done
cp "$out/a/libplug.okso" "$out/copy/other-name.okso"
image "$out/liboffers.okso" "$(defined offers OFFERS=1)"
image "$out/libown.okso" "$here/own.c"
image "$out/libasks.okso" "$(defined offers ASKS=1)"
for name in first second; do image "$out/called-$name.okso" "$(defined called CALLED=$name)"; done
# The program, linked with the first store and with the next.
image "$out/images.oke" "$(defined app APP_MEANING=1)" -- "$out/old/libstore-1.okso"
image "$out/images-next.oke" "$(defined app APP_MEANING=2)" -- "$out/libstore-1.okso"
# One opening at a time; two images that need each other, linked with a stand-in
# for the one that is not there yet; and an image of a later loader.
image "$out/opens.oke" "$here/opens.c"
mkdir -p "$out/both" "$work/stand-in"
CHECK=0 image "$work/stand-in/libsecond.okso" "$(defined needs SECOND=1)"
CHECK=0 image "$out/both/libfirst.okso" "$(defined needs FIRST=1)" -- "$work/stand-in/libsecond.okso"
CHECK=0 image "$out/both/libsecond.okso" "$(defined needs SECOND=1)" -- "$out/both/libfirst.okso"
CHECK=0 image "$out/later.oke" "$here/later.c"
