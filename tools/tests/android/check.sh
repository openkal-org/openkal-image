#!/usr/bin/env bash
# check.sh <said>: whether what the steps of steps.sh said is right.
set -euo pipefail
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"; said=$(tr -d '\r' < "$1")
fail() { echo "::error::on Android: $1"; exit 1; }
grep -qx 'starts: itself 7' <<<"$said" && [ "$(grep -cx 'starts: ok' <<<"$said")" = 2 ] || fail "an image's start of images, of a program of the system or of a file"
grep -Eqx 'names: name servers 1, roots /etc/ssl/cert.pem' <<<"$said" || fail "the files of the network, where the application keeps them"
bash "$here/../shown.sh" - "$1" names
grep -E '^observations: ' <<<"$said" || fail "the suite did not come to its end"
# `not-held': an image that is given directories which do not hold it is not found by its loader (shown.sh). The first is the suite's own
# version, which a branch has before the platform it is built over.
diff <(grep 'DID NOT HOLD' <<<"$said" | grep -v 'at least as new as these declarations' | sed 's/^ *//; s/ --- .*//') "$here/not-held" \
    || fail "what of the suite did not hold is not what is known"
