#!/bin/sh
# prints the last lines of the footer of the listing of each test source: the
# scratch registers and scopes in use, the sizes of data and variables and the
# instruction count
# usage: scripts/run-tests-and-print-usage.sh
set -eu
cd "$(dirname "$0")"

cd ..

# the errors of the tests are not shown, so a missing compiler would not be
if [ ! -x ./baz ]; then
    echo "'./baz' is missing, build it with './make.sh -O3 build'" >&2
    exit 1
fi

for file in qa/coverage/tests/*.baz; do
    echo "File: $file"
    ./baz "$file" 2>/dev/null | tail -n 6
done
