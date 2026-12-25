#!/usr/bin/env bash
# replace.sh <plugins of one architecture> <command of the host...>: a plugin's file replaced and opened again a
# thousand times while what came from earlier versions is held and let go, against expected/replace.txt, with the
# images counted by what each says when it starts and ends: every version is an image of its own, ten are still there
# while something of them is held, and none when all is let go. Where the plugins lie beside libokrt.okso (a run-time
# the images share), it is found there.
set -euo pipefail
command -v timeout > /dev/null || timeout() { perl -e 'alarm shift; exec @ARGV' "$@"; }   # macOS has none
here=$(cd "$(dirname "$0")" && pwd)
plugins=$1
shift
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
mkdir -p "$work/run" && cp "$plugins"/*.okso "$work/run/"
[ ! -e "$work/run/libokrt.okso" ] || export OKRUN_PATH=$work/run
timeout 900 "$@" "$work/run" replace > "$work/out" 2> "$work/err" || { cat "$work/out" "$work/err"; exit 1; }
tr -d '\r' < "$work/out" > "$work/said"
grep -v '^plugin: ' "$work/said" | diff - "$here/expected/replace.txt" || { cat "$work/err"; echo "replace: differs" >&2; exit 1; }
images=$(awk '/^replaced 1000 times$/ { held = s - e }
              /^plugin: started/ { s++ }
              /^plugin: ended/ { e++ }
              END { printf "%d started, %d held at the report, %d left", s, held, s - e }' "$work/said")
[ "$images" = "1000 started, 10 held at the report, 0 left" ] || { cat "$work/err"; echo "replace: $images" >&2; exit 1; }
echo "replace: as expected ($images)"
grep '^resident' "$work/err" || true
