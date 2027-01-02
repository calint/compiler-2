#!/bin/sh
# compiles, assembles and runs a baz program
# usage: run.sh [options] [NAME.baz]
# NAME.baz is relative to the repository root since the script changes to it
# first, the options are passed to 'baz'
set -eu
cd "$(dirname "$0")"

TARGET=x86_64
# same default source as the compiler
SRC=prog.baz
IMAGE=
for arg in "$@"; do
    case "$arg" in
    # these print to the terminal, there is nothing to run
    -h | --help | --version) exec ./baz "$arg" ;;
    --target=*) TARGET="${arg#--target=}" ;;
    --bin=*) IMAGE="${arg#--bin=}" ;;
    -*) ;;
    *) SRC="$arg" ;;
    esac
done
# keeps a directory part so the binary can be run as a path
BIN="$(dirname "$SRC")/$(basename "$SRC" .baz)"
# same default image name as the compiler
IMAGE="${IMAGE:-$BIN-$TARGET.bin}"
ASM="$BIN.s"
ASM_NO_COMMENTS="$BIN-without-comments.s"
OBJ="$BIN.o"
case "$TARGET" in
x86_64 | rv32i | rv32i-qemu | rv32i-fpga) ;;
*)
    printf 'Unsupported target: %s (use --target=x86_64, --target=rv32i, --target=rv32i-qemu or --target=rv32i-fpga)\n' "$TARGET" >&2
    exit 1
    ;;
esac

# the program is linked to the name without '.baz', which for another name is
# the source itself
case "$(basename "$SRC")" in
?*.baz) ;;
*)
    printf 'source is not named NAME.baz: %s\n' "$SRC" >&2
    exit 1
    ;;
esac

# a missing compiler or source would leave an empty listing behind
if [ ! -x ./baz ]; then
    echo "'./baz' is missing, build it with './make.sh -O3 build'" >&2
    exit 1
fi
if [ ! -f "$SRC" ]; then
    printf 'source not found: %s\n' "$SRC" >&2
    exit 1
fi

# rv32i-qemu and rv32i-fpga emit rv32i assembly
RV32I=
case "$TARGET" in
rv32i*) RV32I=1 ;;
esac

SEP="--------------------------------------------------------------------------------"
echo "$SEP"
printf './baz --checks=noub,line --report=registers'
# quoted so the shown command can be copied; without arguments 'printf'
# would still write one space
if [ $# -gt 0 ]; then
    printf " '%s'" "$@"
fi
printf '\n'
# a '--checks' in the arguments replaces the default one
./baz --checks=noub,line --report=registers "$@" >"$ASM"
echo "$SEP"
COMMENT=';'
if [ -n "$RV32I" ]; then
    COMMENT='#'
fi
awk -v comment="$COMMENT" '$0 !~ "^[[:space:]]*" comment && $0 !~ /^[[:space:]]*$/ { print }' "$ASM" >"$ASM_NO_COMMENTS"
# the count of the footer of the listing: machine instructions, a pseudo
# instruction as those it expands to, no directive or data
awk -v comment="$COMMENT" '$1 == comment && $2 == "instructions:" { print "instructions: " $3 }' "$ASM"
if [ -n "$RV32I" ]; then
    awk '
		/^[[:space:]]*[[:alpha:]][[:alnum:]]*[[:space:]]/ {
			if ($1 == "j") jumps++
			if ($1 ~ /^b/) branches++
		}
		END { print "jmp: " jumps+0; print "jcc: " branches+0 }
	' "$ASM_NO_COMMENTS"
else
    grep -E '^\s*jmp\s.*.*$' "$ASM" | wc | awk '{print "jmp: " $1}'
    grep -E '^\s*j[a-z]{1,2}\s' "$ASM" | grep -v '^\s*jmp\s' | wc | awk '{print "jcc: " $1}'
fi
echo "$SEP"
if [ "$TARGET" = rv32i-qemu ] || [ "$TARGET" = rv32i-fpga ]; then
    # the compiler writes the image, no linking needed
    ls --color -la "$ASM" "$ASM_NO_COMMENTS" "$IMAGE"
elif [ "$TARGET" = rv32i ]; then
    llvm-mc -triple=riscv32 -mattr=-m,-a,-f,-d,-c -filetype=obj "$ASM" -o "$OBJ"
    ld.lld -m elf32lriscv -e _start -o "$BIN" "$OBJ"
    ls --color -la "$ASM" "$ASM_NO_COMMENTS" "$BIN"
else
    nasm -w+error -f elf64 "$ASM"
    ld -s -T baz.ld -o "$BIN" "$OBJ"
    ls --color -la "$ASM" "$ASM_NO_COMMENTS" "$BIN"
fi
echo "$SEP"

set +e # don't stop at errors
if [ "$TARGET" = rv32i-qemu ]; then
    ./run-rv32i-qemu.sh "$IMAGE"
elif [ "$TARGET" = rv32i ]; then
    qemu-riscv32 "$BIN"
elif [ "$TARGET" = rv32i-fpga ]; then
    ./run-rv32i-fpga.sh "$IMAGE"
else
    "$BIN"
fi
RET=$?
echo "$SEP"
echo "returned: $RET"
