#!/usr/bin/env bash
# shown.sh <okrun> <the suite as an image> names|confined: what a program is shown (openkal, clauses 7.27 to 7.29), examined by an image;
# or shown.sh - <what the suite said> names|confined.
# `names': the environment gives a program names of its own, and claims no boundary. `confined': both.
#
# The suite's other observations are not looked at here. Some cannot hold for an image: one that is given directories which do not hold it
# is not found by its loader.
set -euo pipefail
okrun="$1"; suite="$(cd "$(dirname "$2")" && pwd)/$(basename "$2")"; want="$3"
work=$(mktemp -d); trap 'rm -rf "$work"' EXIT
runs() { if [ "$okrun" = - ]; then cat "$suite"; else "$okrun" "$suite" 2>&1; fi; }
said=$(cd "$work" && { runs || true; } | tr -d '\r' | sed -n '/^openkal.process: what a program is shown/,/^$/p')
echo "$said"
fail() { echo "::error::what a program is shown ($want): $1"; exit 1; }
held() { grep -Eq "^ *held .*$1" <<<"$said"; }
! grep -q 'DID NOT HOLD' <<<"$said" || fail "an observation did not hold"
held 'each grant is found at its name' || fail "names were not observed"
held 'under a top of its own a program finds its grants' || fail "a top of its own was not observed"
held 'a program is started able to start images' || fail "the start of images was not observed"
case "$want" in
  confined) held 'a confined program finds its grants' || fail "confinement was not observed" ;;
  names) grep -Eq '^ *not observed .*a confined program finds its grants' <<<"$said" || fail "confinement is claimed" ;;
esac
