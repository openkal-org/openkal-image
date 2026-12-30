#!/usr/bin/env bash
# test.sh <plugins of one architecture> <command of the host...>: the host of this example in every place, against
# expected/. <command of the host> is what runs it, a loader before the image included.
set -euo pipefail
command -v timeout > /dev/null || timeout() { perl -e 'alarm shift; exec @ARGV' "$@"; }   # macOS has none
here=$(cd "$(dirname "$0")" && pwd)
plugins=$1
shift
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT

# UNDER WINE two cases of Windows are not wine's to show, and are left to a Windows of its own:
#  - a fault in an image's code on a thread other than the first never ends the program: the loader gives this system
#    no unwind data for an image's frames, wine's RtlVirtualUnwind faults on them, that fault is dispatched in turn,
#    and the stack overflow ends the thread alone. A crashing plugin is therefore not asked of the host;
#  - wine holds no job to a limit of memory, so the limit is refused.
wine=
case $(basename "$1") in wine*) wine=1; export PLUGIN_UNDER_WINE=1 ;; esac

run() {   # <place>
    rm -rf "$work/run" && mkdir -p "$work/run" && cp "$plugins"/*.okso "$work/run/"
    timeout 600 "$@" "$work/run" "$place" > "$work/out" 2> "$work/err" || { cat "$work/out" "$work/err"; return 1; }
    tr -d '\r' < "$work/out" > "$work/$place.txt"
}
for place in here apart confined; do
    run "$@"
    expected=$here/expected/$([ $place = here ] && echo host || echo $place).txt
    if [ $place = confined ] && grep -q '^confined: ' "$work/$place.txt"; then expected=$here/expected/confined-refused.txt; fi
    if [ -n "$wine" ]; then
        sed -e '/^a crash: /d' -e '/^and after: .*crashed$/d' -e '/^and after: .*bytes$/d' \
            -e "s/^\(memory: [^:]*: \).*/\1this system holds no program to a limit of memory (\`memory')/" "$expected" \
            > "$work/expected.txt"
        expected=$work/expected.txt
    fi
    diff "$work/$place.txt" "$expected" || { cat "$work/err"; echo "$place: differs" >&2; exit 1; }
    echo "$place: as expected ($(basename "$expected"))"
    grep -E '^(one call|opening|private memory)' "$work/err" || true
    if [ $place = apart ]; then grep -q '^plugin: started v1' "$work/err"; fi   # what the plugin printed
done
"$here/replace.sh" "$plugins" "$@"
# Installed plugins: beside the host's file (the last word of its command) and in an environment's directory.
bin=$(cd "$(dirname "${@: -1}")" && pwd)
rm -rf "$work/run" && mkdir -p "$work/run" && cp "$plugins"/*.okso "$work/run/"
find_mode() {
    (export XLINGS_SUBOS_LIB=$work/env; timeout 120 "$@" "$work/run" find 2> "$work/err") | tr -d '\r' > "$work/found" || { cat "$work/err"; exit 1; }
}
find_mode "$@"
diff "$work/found" "$here/expected/find-none.txt" || { echo "find of nothing: differs" >&2; exit 1; }
beside="$bin/plugins/acme.Filter"
[ ! -e "$beside" ] || { echo "$beside is there already" >&2; exit 1; }
trap 'rm -rf "$work" "$beside"' EXIT
environment="$work/env/openkal/plugins/acme.Filter"
mkdir -p "$beside" "$environment/blur"
cp "$plugins/grown.okso" "$beside/beside.okso"
cp "$plugins/v1.okso" "$environment/blur/blur.okso"
cp "$plugins/v1.okso" "$plugins/parameter.okso" "$environment/"
# The run-time of a plugin's directory, where an installed package has it.
for d in "$beside" "$environment" "$environment/blur"; do
  mkdir -p "$d/lib/$(basename "$plugins")" && cp "$plugins/libokrt.okso" "$d/lib/$(basename "$plugins")/"
done
find_mode "$@"
rm -rf "$beside"
diff "$work/found" "$here/expected/find.txt" || { cat "$work/err"; echo "find: differs" >&2; exit 1; }
echo "find: as expected"
# AS A PACKAGE MANAGER INSTALLS ONE (0.10.2): its directory is reached by a link, and so is the image it needs, which
# lies apart so that one release of it serves every plugin. A confined plugin has that directory as well. A directory
# that holds anything but images is given to none: who made the plugin chose where its links lead.
rm -rf "$work/env" && mkdir -p "$environment" "$work/package/lib" "$work/runtime" "$work/mixed/lib" "$work/person"
cp "$plugins/apart/needing.okso" "$work/package/" && cp "$plugins/apart/needing.okso" "$work/mixed/"
cp "$plugins/apart/liboktwice.okso" "$work/runtime/" && cp "$plugins/apart/liboktwice.okso" "$work/person/"
cp "$plugins/libokrt.okso" "$work/runtime/" && cp "$plugins/libokrt.okso" "$work/mixed/"
echo "a secret" > "$work/person/secret.txt"
arch=$(basename "$plugins")
export MSYS=winsymlinks:nativestrict    # Git Bash makes a copy of a directory instead of a link to it otherwise
ln -s "$work/runtime" "$work/package/lib/$arch" && ln -s "$work/person" "$work/mixed/lib/$arch"
ln -s "$work/package" "$environment/blur" && ln -s "$work/mixed" "$environment/mixed"
(export XLINGS_SUBOS_LIB=$work/env; timeout 120 "$@" "$work/run" installed 2> "$work/err") | tr -d '\r' > "$work/installed" || { cat "$work/err"; exit 1; }
expected=$here/expected/installed.txt
# Where no program is confined, that place says so of both.
if grep -q '^blur confined: .*does not hold a program' "$work/installed"; then expected=$here/expected/installed-unconfined.txt; fi
diff "$work/installed" "$expected" || { cat "$work/err"; echo "installed: differs" >&2; exit 1; }
echo "installed: as expected ($(basename "$expected"))"
# The host ends while a plugin of its is in a call: the pipe it wrote to closes only when no program it started is left.
rm -rf "$work/run" && mkdir -p "$work/run" && cp "$plugins"/*.okso "$work/run/"
timeout 120 "$@" "$work/run" abandon 2>&1 | cat > "$work/abandon.txt"
grep -q '^ending' "$work/abandon.txt"
echo "abandon: no program is left"
