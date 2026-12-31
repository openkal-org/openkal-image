#!/usr/bin/env bash
# names-library.sh <okrun's package, a zip>: puts `lib/libopenkal-names.dylib' in it, built from the release of openkal-macos that okrun's
# manifest names, and sees that a program finds a directory by it. macOS alone; run in tools/, after okrun was packed.
set -euo pipefail
package="$(cd "$(dirname "$1")" && pwd)/$(basename "$1")"
version=$(sed -n 's/^openkal-macos = { version = "\([^"]*\)".*/\1/p' mcpp.toml)
store=$(mcpp self env | sed -n 's/^ *MCPP_HOME *= *//p')
from=$(find "$store" -type d -path "*openkal-macos*$version*" -name names 2>/dev/null | head -1)
[ -n "$from" ] || { echo "::error::openkal-macos $version is not in the store, or has no names/"; exit 1; }
work=$(mktemp -d); trap 'rm -rf "$work"' EXIT
cp -R "$(dirname "$from")" "$work/openkal-macos"
( cd "$work/openkal-macos/names" && mcpp build --release )
library=$(find "$work/openkal-macos/names/target" -name libopenkal-names.dylib | head -1)
python3 - "$package" "$library" <<'PY'
import os, sys, zipfile
package, library = sys.argv[1:]
with zipfile.ZipFile(package, "a", zipfile.ZIP_DEFLATED) as z:
    top = os.path.commonpath(z.namelist()).split("/")[0]
    info = zipfile.ZipInfo(top + "/lib/libopenkal-names.dylib", (1980, 1, 1, 0, 0, 0))
    info.external_attr = 0o100755 << 16
    info.compress_type = zipfile.ZIP_DEFLATED
    z.writestr(info, open(library, "rb").read())
    print("put", info.filename, "in", os.path.basename(package))
PY
