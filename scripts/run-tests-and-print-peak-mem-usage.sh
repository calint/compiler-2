#!/bin/sh
# prints the peak heap of the compiler for each test source, measured with
# valgrind massif: 'NNNN.baz: BYTES mem_heap_B'
# usage: scripts/run-tests-and-print-peak-mem-usage.sh
set -eu
cd "$(dirname "$0")"

cd ../qa/coverage/tests/

# the output of valgrind is not shown, so a missing tool would not be
if [ ! -x ../../../baz ]; then
    echo "'baz' is missing, build it with './make.sh -O3 build'" >&2
    exit 1
fi
if ! command -v valgrind >/dev/null; then
    echo "required tool not found: valgrind" >&2
    exit 1
fi

OUT="$(mktemp)"
trap 'rm -f "$OUT"' EXIT
# note: a shell such as dash runs no EXIT trap on a signal without this
trap 'exit 1' INT TERM

for file in *.baz; do
    # a run that measures nothing would show the peak of the file before it
    : >"$OUT"
    # baz may exit non-zero for tests that expect an error
    valgrind --tool=massif --massif-out-file="$OUT" ../../../baz "$file" >/dev/null 2>/dev/null || true
    # the largest snapshot, compared as a number
    peak=$(sed -n 's/^mem_heap_B=//p' "$OUT" | sort -n | tail -n 1)
    if [ -z "$peak" ]; then
        echo "valgrind measured nothing for '$file', it does not run a sanitizer build of baz" >&2
        exit 1
    fi
    echo "$file: $peak mem_heap_B"
done
