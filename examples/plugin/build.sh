#!/usr/bin/env bash
# build.sh <out> <arch>...: the plugins of this example, one for each variant, into <out>/<arch>/.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
mkdir -p "$1"
out=$(cd "$1" && pwd)
shift
for arch in "$@"; do
  mkdir -p "$out/$arch"
  for variant in v1 grown parameter order field result two; do
    ( cd "$here/plugin" && PLUGIN_VARIANT=$variant "${MCPP:-mcpp}" build --release --target "$arch-openkal" )
    built=$(ls -t "$here/plugin/target/$arch-openkal"/*/bin/libblur.okso | head -1)
    cp "$built" "$out/$arch/$variant.okso"
  done
  cp "$(dirname "$built")/libokrt.okso" "$out/$arch/"   # the run-time, which lies beside a plugin
  # One that needs another image, which lies apart from the plugins (test.sh, "installed").
  mkdir -p "$out/$arch/apart"
  bash "$here/../build-image.sh" "$arch" "$out/$arch/apart/liboktwice.okso" "$here/../needed/lib.c"
  ( cd "$here/plugin" && PLUGIN_VARIANT= PLUGIN_NEEDS="$out/$arch/apart/liboktwice.okso" \
      "${MCPP:-mcpp}" build --release --target "$arch-openkal" )
  cp "$(ls -t "$here/plugin/target/$arch-openkal"/*/bin/libblur.okso | head -1)" "$out/$arch/apart/needing.okso"
done
