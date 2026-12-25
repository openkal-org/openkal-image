#!/usr/bin/env bash
# test.sh <plugins of one architecture> <command of the host...>: the host of this example in every place, against
# expected/. <command of the host> is what runs it, a loader before the image included.
set -euo pipefail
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
# The host ends while a plugin of its is in a call: the pipe it wrote to closes only when no program it started is left.
rm -rf "$work/run" && mkdir -p "$work/run" && cp "$plugins"/*.okso "$work/run/"
timeout 120 "$@" "$work/run" abandon 2>&1 | cat > "$work/abandon.txt"
grep -q '^ending' "$work/abandon.txt"
echo "abandon: no program is left"
