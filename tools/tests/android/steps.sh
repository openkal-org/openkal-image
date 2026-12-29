#!/usr/bin/env bash
# steps.sh <directory> <suite.oke> <names.oke> <starts.oke> <exits.oke>: what the application of openkal-linux's tests/android runs with
# okrun, on Android: an image, images and a program of the system started by an image, what a C library reads of the network, where the
# system keeps no such files, and the specification's suite. check.sh reads what they say.
set -euo pipefail
to="$1"; mkdir -p "$to/etc/ssl"
cp "$2" "$to/suite.oke"; cp "$3" "$to/names.oke"; cp "$4" "$to/starts.oke"; cp "$5" "$to/exits.oke"
echo 'nameserver 192.0.2.53' > "$to/etc/resolv.conf"; echo '127.0.0.1 localhost' > "$to/etc/hosts"
printf '%s\n' '-----BEGIN CERTIFICATE-----' '-----END CERTIFICATE-----' > "$to/etc/ssl/cert.pem"
step() { local IFS=$'\t'; echo "$*"; }
{
    step okrun @/starts.oke /system/bin/sh -c 'exit 5'
    step KAL_ETC=@/etc okrun @/names.oke
    step okrun @/suite.oke
} > "$to/steps"
