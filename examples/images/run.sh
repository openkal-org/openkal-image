#!/usr/bin/env bash
# run.sh <okrun> <okld> <directory>: the images build.sh made, run by a runner of
# this system, and what each says compared with what holds.
set -euo pipefail
whole() { echo "$(cd "$(dirname "$1")" && pwd)/$(basename "$1")"; }
okrun="$(whole "$1")"; okld="$(whole "$2")"; dir="$(cd "$3" && pwd)"
work=$(mktemp -d); trap 'rm -rf "$work"' EXIT
fail() { echo "::error::$1"; uniq -c "$work/said" | head -40; exit 1; }
says() { "$okrun" "$@" 2>&1 | tr -d '\r' > "$work/said" || true; }
# has <what it shows> <line>...: those lines, among what was said, in that order.
has() {
  local shows="$1" want at=0 n; shift
  for want in "$@"; do
    n=$(awk -v from="$at" -v want="$want" 'NR > from && index($0, want) { print NR; exit }' "$work/said")
    [ -n "$n" ] || fail "$shows: \`$want' is not said there"
    at=$n
  done
  echo "  ok  $shows"
}

# One process and its images: opened, shared, held, walked, at once.
for program in images images-next; do
  says "$dir/$program.oke" "$dir"
  has "$program: every image holds what it states" "closing b" "letting b go" "plug b: ended" "closing b in a walk" \
    "plug b: ended" "many tasks are done" "images: all hold" "plug a: ended, the store is there" "store: ended"
  ! grep -q "AFTER THE STORE\|does not hold" "$work/said" || fail "$program: an image ended after what it needs"
done

# The versions of names: what was linked with the next store is refused by the
# first, before any of it runs; what was linked with the first runs with both.
mkdir "$work/first"
cp "$dir/images-next.oke" "$dir/opens.oke" "$work/first/"
cp "$dir/old/libstore-1.okso" "$work/first/"
says "$work/first/images-next.oke" "$dir"
has "an image that needs a later version is refused" "needs STORE_1.1 of libstore-1.okso, and the one found provides up to STORE_1.0"
[ "$(wc -l < "$work/said")" -eq 1 ] || fail "it ran before it was refused"
says "$work/first/opens.oke" "$dir/a/libplug.okso" plug_calls_own
has "and what was linked with the first runs with it" "answers 2"

# One opening at a time.
plug="$dir/a/libplug.okso"
says "$dir/opens.oke" "$plug" plug_calls_own end
has "every image ends before the program does, the last started first" "ending" "plug a: ended, the store is there" "store: ended"
! grep -q "GOES ON" "$work/said" || fail "the program went on after its end"
"$okrun" "$dir/opens.oke" "$plug" plug_calls_own end > /dev/null && r=0 || r=$?
[ "$r" -eq 4 ] || fail "the program ended with $r"
says "$dir/opens.oke" "$plug" plug_policies
has "and what a library defines weakly is its own where the program has none" "answers 11"
says "$dir/opens.oke" "$plug" plug_calls_own twice
has "a file opened twice is one image" "the same image" "still answers 2"
says "$dir/opens.oke" "$plug" plug_calls_own often
has "an image opened and closed a thousand times leaves nothing" "a thousand openings kept nothing"
says "$dir/opens.oke" "$plug" plug_closes_itself left
has "an image that closes the one it runs in is returned to, and is gone with the next opening" \
  "plug a: returned to" "answers 3" "plug a: ended, the store is there" "and is gone"
says "$dir/opens.oke" "$dir/both/libfirst.okso" first
has "images that need each other are refused" "needs itself, through what it needs"
says "$dir/opens.oke" "$dir/libown.okso" own_use task
has "a run-time of an image is told that a task of another has ended" \
  "own: what it kept for the task ended" "answers 5" "own: ended" "and is gone"
says "$dir/later.oke"
has "an image of a later loader is refused, and how it is had said" "needs a later okrun than this one" "xlings install okrun"
! grep -q RAN "$work/said" || fail "it ran before it was refused"

# From archives: an image inside an okb, one the program carries in its own, and
# what an image needs found in the program's.
"$okld" bundle "$work/program.okb" --entry opens.oke "$dir/opens.oke" "$plug" "$dir/libstore-1.okso" > /dev/null
"$okld" bundle "$work/small.okb" --compress --entry opens.oke "$dir/opens.oke" "$plug" "$dir/libstore-1.okso" > /dev/null
"$okld" bundle "$work/plug.okb" --entry libplug.okso "$plug" "$dir/libstore-1.okso" > /dev/null
"$okld" bundle "$work/store.okb" --entry opens.oke "$dir/opens.oke" "$dir/libstore-1.okso" > /dev/null
mkdir "$work/alone"; cp "$dir/opens.oke" "$work/alone/"
for okb in program small; do
  says "$work/$okb.okb" libplug.okso plug_calls_own twice
  has "an image the program carries ($okb.okb) is opened by its name" "answers 2" "the same image" "store: ended"
done
says "$work/alone/opens.oke" "$work/plug.okb" plug_calls_own
has "an okb is opened as the image it names" "answers 2" "store: ended"
says "$work/store.okb" "$plug" plug_calls_own
has "what an image needs is found in the program's archive" "answers 2" "store: ended"
cp "$plug" "$work/alone/libplug.okso"
says "$work/alone/opens.oke" libplug.okso plug_calls_own
has "and is named where it is not found" "the image needs 'libstore-1.okso', which is not found"
OKRUN_PATH="$dir" says "$work/alone/opens.oke" libplug.okso plug_calls_own
has "and found along OKRUN_PATH" "answers 2"
rm "$work/alone/libplug.okso"
says "$work/alone/opens.oke" libplug.okso plug_calls_own
has "a name found nowhere says where it was looked for" "libplug.okso is not beside the program"

# A file is replaced while the program runs, which has what was there: what its own
# file carried when it was started, and the names of the addresses of each image.
mkdir "$work/files"; cd "$work/files"
cp "$work/program.okb" program.okb; cp "$work/store.okb" next.okb
says program.okb libplug.okso plug_calls_own after program.okb next.okb
has "a program carries what its file held when it was started" "answers 2" "store: ended"
mkdir there
for how in named renamed; do
  cp "$dir/called-first.okso" there/called.okso; cp "$dir/called-second.okso" there/next.okso
  says "$dir/opens.oke" there/called.okso first $how there/next.okso second
  case $how in
    named) has "each of two images of one file name has its own names" "the first: first" "the second: second" "the first, replaced: first" ;;
    *)     # Its file is not under the name any more: none, or its own where the system still knows the file it is mapped from.
           has "and not the other's, where nobody asked before its file was replaced" "the second: second" "the first, replaced: "
           ! grep -q "the first, replaced: second" "$work/said" || fail "an address was named from the file of another image" ;;
  esac
  rm there/*
done
cp "$dir/called-first.okso" there/called.okso
says "$dir/opens.oke" there/called.okso first given
has "bytes that were given are not read after they were given back" "the image given: has no name" "answers 7"
