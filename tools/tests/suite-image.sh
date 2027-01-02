#!/usr/bin/env bash
# suite-image.sh <arch> <a checkout of openkal> <out.oke>: the specification's conformance suite as an ok image. The checkout is changed:
# its suite names the declarations beside it.
set -euo pipefail
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"; arch="$1"; spec="$(cd "$2" && pwd)"; mkdir -p "$(dirname "$3")"; out="$(cd "$(dirname "$3")" && pwd)/$(basename "$3")"
: "${IMAGE_PLATFORM:?names the platform an image is built over, openkal-platform@<version>}"
cd "$spec/tests/cts"
sed "s|^openkal = .*$|openkal = { path = \"$spec\" }|" mcpp.toml > mcpp.toml.next && mv mcpp.toml.next mcpp.toml
# Sealed by this tree's own tools: the suite asks what the specification beside it has, and a released okld knows no name of a later one.
tools="$(cd "$here/.." && pwd)"
printf '\n[target.%scfg(os = "openkal")%s.tools]\n' "'" "'" >> mcpp.toml
for tool in okld okrun okprof; do printf '%s = { name = "openkal-tools", path = "%s" }\n' "$tool" "$tools" >> mcpp.toml; done
mcpp build --target "$arch-openkal" --platform "$IMAGE_PLATFORM" --features full,optional,foreground,event,unit,apart,send,whole
cp "$(find target/"$arch-openkal" -name openkal-conformance.oke -type f | head -1)" "$out"
