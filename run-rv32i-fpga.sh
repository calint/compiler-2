#!/bin/sh
# runs a flat rv32i image on the fpga emulator, the image is loaded at 0 and
# the uart is the terminal
# usage: run-rv32i-fpga.sh [prog-rv32i-fpga.bin] [sdcard.img]
# the emulator exits with the program's exit code, without an sd card image a
# temporary one of 8 MB of zeros is used
set -eu

# resolve before changing directory since the arguments are relative to the
# caller
if [ $# -eq 1 ]; then
    set -- "$(realpath "$1")"
elif [ $# -eq 2 ]; then
    set -- "$(realpath "$1")" "$(realpath "$2")"
fi

cd "$(dirname "$0")"

IMAGE="${1:-prog-rv32i-fpga.bin}"

EMULATOR=fpga-emulator/osqa
# rebuilt when missing or older than a source
if [ ! -x "$EMULATOR" ] || [ -n "$(find fpga-emulator/src -newer "$EMULATOR" -print -quit)" ]; then
    # the standard output is that of the program
    fpga-emulator/make.sh >&2
fi

if [ $# -eq 2 ]; then
    SDCARD="$2"
else
    # removed before the run, so it is gone however the run ends; the emulator
    # opens it through the descriptor
    TEMPORARY="$(mktemp)"
    exec 3<>"$TEMPORARY"
    rm "$TEMPORARY"
    SDCARD=/dev/fd/3
    truncate -s 8M "$SDCARD"
fi

exec "$EMULATOR" "$IMAGE" "$SDCARD"
