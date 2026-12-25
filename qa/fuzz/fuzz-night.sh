#!/bin/sh
# runs all fuzzers again and again with new seeds until a stop time, then
# lists the findings that are new
# usage: fuzz-night.sh [hours] [first seed]
# 'hours' defaults to 8, a round starts only before the stop time and takes
# the time 'fuzz-all.sh' states, times its scale of 1 to 3. the log is
# 'night.log' in the findings directory, 'findings' or 'FUZZ_FINDINGS'
set -eu
cd "$(dirname "$0")"

hours=${1:-8}
seed=${2:-$(date +%s)}
stop=$(($(date +%s) + hours * 3600))

dir=${FUZZ_FINDINGS:-findings}
mkdir -p "$dir"
log=$dir/night.log
stamp=$dir/.night-start
: >"$stamp"

echo "night run: $hours hours from $(date), first seed $seed" | tee -a "$log"
round=0
while [ "$(date +%s)" -lt "$stop" ]; do
    scale=$((1 + round % 3))
    echo "=== round $round scale $scale seed $((seed + round)) $(date)" | tee -a "$log"
    ./fuzz-all.sh "$scale" $((seed + round)) >>"$log" 2>&1 || true
    # a round that did not reach its end, e.g. without a tool or with a build
    # that fails, would fail again at once
    if ! tail -n 2 "$log" | grep -q '^=== findings are in '; then
        echo "fuzz-night.sh: round $round did not reach its end, see '$log'" >&2
        tail -n 3 "$log" >&2
        exit 1
    fi
    round=$((round + 1))
done

echo "=== done after $round rounds, $(date)" | tee -a "$log"
echo "=== new findings" | tee -a "$log"
find "$dir" -name '*.txt' -newer "$stamp" | sort | while read -r f; do
    echo "$f: $(sed -n 2p "$f" | cut -c1-120)" | tee -a "$log"
done
