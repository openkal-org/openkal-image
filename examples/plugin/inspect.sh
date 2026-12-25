#!/usr/bin/env bash
# inspect.sh <okld> <plugins of one architecture>: okld states what a plugin provides from the file alone.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
for variant in v1 grown; do
  "$1" inspect "$2/$variant.okso" | grep '^provides' | sort | diff - "$here/expected/provides-$variant.txt"
done
echo "inspect: ok"
# The interface's ledger (openkal-image, docs/abi.md): an addition is taken, another change asks for another major
# version of the package.
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
"$1" abi update "$work/abi" "$2/v1.okso" --version 1.0.0
"$1" abi check "$work/abi" "$2/grown.okso"
for change in parameter two; do
  if "$1" abi check "$work/abi" "$2/$change.okso" > "$work/$change.txt" 2>&1; then
    echo "abi check took $change" >&2; exit 1
  fi
done
grep -q 'acme::Image apply(const acme::Image&, float, acme::Log&)' "$work/parameter.txt"
grep -q 'std::int64_t add(std::int64_t, std::int64_t) const' "$work/two.txt"
if "$1" abi update "$work/abi" "$2/two.okso" --version 1.1.0 > "$work/minor.txt" 2>&1; then
  echo "abi update took an incompatible change within a major version" >&2; exit 1
fi
"$1" abi update "$work/abi" "$2/two.okso" --version 2.0.0
"$1" abi check "$work/abi" "$2/two.okso"
echo "abi: ok"
