#!/usr/bin/env bash
# inspect.sh <okld> <plugins of one architecture>: okld states what a plugin provides from the file alone.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
for variant in v1 grown; do
  "$1" inspect "$2/$variant.okso" | grep '^provides' | sort | diff - "$here/expected/provides-$variant.txt"
done
echo "inspect: ok"
