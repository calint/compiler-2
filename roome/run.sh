#!/bin/sh
# compiles roome and runs it on the fpga emulator, the uart is the terminal
# the emulator exits with the program's exit code
# usage: roome/run.sh [options of baz]
# '--target' and '--bin' are those of the script
set -eu
cd "$(dirname "$0")"

SEP="--------------------------------------------------------------------------------"

# the image that is run and that the board runs
IMAGE=roome-rv32i-fpga.bin

for arg in "$@"; do
    case "$arg" in
    # these print to the terminal, there is nothing to run
    -h | --help | --version) exec ../baz "$arg" ;;
    esac
done

# an option in the arguments replaces the default before it, the target and
# the image after it are always those that are run
../baz --vars=0x20000 --checks=noub,line --report=registers "$@" \
    --target=rv32i-fpga --bin="$IMAGE" src/main.baz >roome.s
echo "$SEP"

# the report follows the last blank line
awk 'NF == 0 { report = ""; next } { report = report $0 "\n" } END { printf "%s", report }' \
    roome.s
echo "$SEP"

ls -l "$IMAGE"
echo "$SEP"

# the sd card of the sector commands keeps what is written between runs
SDCARD=sdcard.img
if [ ! -e "$SDCARD" ]; then
    truncate -s 8M "$SDCARD"
fi

../run-rv32i-fpga.sh "$IMAGE" "$SDCARD"
