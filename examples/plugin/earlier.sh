#!/usr/bin/env bash
# earlier.sh <plugins of one architecture> <command of the host...>: a host of version 2 of the interface
# (PLUGIN_VARIANT=two) opens a plugin of version 2 and one of version 1, here and apart, against expected/.
set -euo pipefail
command -v timeout > /dev/null || timeout() { perl -e 'alarm shift; exec @ARGV' "$@"; }   # macOS has none
here=$(cd "$(dirname "$0")" && pwd)
plugins=$1
shift
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
mkdir -p "$work/run" && cp "$plugins"/*.okso "$work/run/"
timeout 600 "$@" "$work/run" earlier 2> "$work/err" | tr -d '\r' > "$work/out" || { cat "$work/out" "$work/err"; exit 1; }
diff "$work/out" "$here/expected/earlier.txt" || { cat "$work/err"; echo "earlier: differs" >&2; exit 1; }
echo "earlier: as expected"
