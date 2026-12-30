#!/usr/bin/env bash
# suite-image.sh <arch> <a checkout of openkal> <out.oke>: the specification's conformance suite as an ok image. The checkout is changed:
# its suite names the declarations beside it.
set -euo pipefail
arch="$1"; spec="$(cd "$2" && pwd)"; mkdir -p "$(dirname "$3")"; out="$(cd "$(dirname "$3")" && pwd)/$(basename "$3")"
: "${IMAGE_PLATFORM:?names the platform an image is built over, openkal-platform@<version>}"
cd "$spec/tests/cts"
sed "s|^openkal = .*$|openkal = { path = \"$spec\" }|" mcpp.toml > mcpp.toml.next && mv mcpp.toml.next mcpp.toml
mcpp build --target "$arch-openkal" --platform "$IMAGE_PLATFORM" --features full,optional,foreground,event,unit,apart,send,whole
cp "$(find target/"$arch-openkal" -name openkal-conformance.oke -type f | head -1)" "$out"
