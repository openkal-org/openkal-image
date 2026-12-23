#!/usr/bin/env bash
# family.sh <branch> [<directory of working trees>] -- builds the tools against the branches of the same
# name of the specification and of its implementations, where they have one.
#
# A version of openkal and the runner that binds it are written together and released one after the
# other, so before the first is released the second finds it in no index. In a pull request the working
# trees are what is examined; the manifests name versions, and are changed here for one checkout only.
set -euo pipefail
branch="$1"; from="${2:-}"
here="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
native() { if command -v cygpath > /dev/null 2>&1; then cygpath -m "$1"; else printf '%s\n' "$1"; fi; }
mkdir -p "$here/.family"

# Where the package's tree of that branch is, or nothing.
tree() {
    if [ -n "$from" ]; then
        if [ -d "$from/$1" ]; then native "$(cd "$from/$1" && pwd)"; fi
        return
    fi
    local url="https://github.com/openkal-org/$1.git"
    if [ -z "$(git ls-remote --heads "$url" "$branch")" ]; then echo "$1 has no $branch: its released version is used" >&2; return; fi
    [ -d "$here/.family/$1" ] || git clone --quiet --depth 1 --branch "$branch" "$url" "$here/.family/$1"
    echo "$1 is at $(git -C "$here/.family/$1" log -1 --format='%h %s')" >&2
    native "$here/.family/$1"
}

# The runner reaches each by a path, and the tools, the root of a release's programs, override what a
# platform names by the same path.
for name in openkal openkal-linux openkal-macos openkal-windows; do
    at="$(tree "$name")"
    [ -n "$at" ] || continue
    sed -i.was -E "s|^$name( *)= \{ version = \"[^\"]*\", override = true \}|$name\1= { path = \"$at\", override = true }|" "$here/tools/mcpp.toml"
    if [ "$name" = openkal ]; then
        sed -i.was -E "s|^openkal( *)= \"[^\"]*\"|openkal\1= { path = \"$at\" }|" "$here/run/mcpp.toml"
    else
        system="${name#openkal-}"
        sed -i.was "/^$system *= \"$name@/d" "$here/run/mcpp.toml"
        printf "\n[target.'cfg(os = \"%s\")'.dependencies]\n%s = { path = \"%s\" }\n" "$system" "$name" "$at" >> "$here/run/mcpp.toml"
    fi
done
rm -f "$here"/{run,tools}/mcpp.toml.was
