#!/bin/bash
# checks the command line of the compiler: option values that are accepted or
# rejected (the exit code is the expectation), the target selection, the
# binary name, and the '--nopt', '--reproduce-source' and '--versions' behavior;
# also what a case of 'cases.sh' cannot express, e.g. a comment, a report line
# or an instruction that a listing must have, and programs that are compiled
# but not run; needs 'nasm', 'ld' and 'llvm-mc'
#
# usage: test-cli.sh
set -eE
# names the failed command; one in a command substitution, where '-e' is off,
# may fail on purpose, e.g. a 'grep -c' that counts 0
trap '[[ $- != *e* ]] || echo "FAILED. line $LINENO: $BASH_COMMAND" >&2' ERR

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
cd "$SCRIPT_DIR/tests"

BIN="$SCRIPT_DIR/../../baz"
export LLVM_PROFILE_FILE="$SCRIPT_DIR/cli-%p.profraw"

# a missing compiler or tool would fail the first check with an exit code only
if [[ ! -x $BIN ]]; then
    echo "'$BIN' is missing, build it with './make.sh -O3 build'" >&2
    exit 1
fi
for tool in nasm ld llvm-mc; do
    command -v "$tool" >/dev/null || {
        echo "required tool not found: $tool" >&2
        exit 1
    }
done

# the programs that a case links and runs, also removed when a case fails
WORK=$(mktemp -d)
trap 'rm -rf -- "$WORK"' EXIT

# runs the compiler for target '$1' with the other arguments, an rv32i target
# writes its image to 'gen-rv32i.bin', x86_64 takes no '--bin'
baz_at() {
    local target=$1
    shift
    if [[ $target == x86_64 ]]; then
        "$BIN" --target="$target" "$@"
    else
        "$BIN" --target="$target" --bin=gen-rv32i.bin "$@"
    fi
}

# runs a command that must exit with 1, e.g. a rejected compile
expect_exit_1() {
    local exit_code=0
    "$@" || exit_code=$?
    # note: a failure returned names the line of the caller, not this one
    [[ $exit_code -eq 1 ]] || return 1
}

# the last argument names a file that exists and in which 'grep' with the
# other arguments finds nothing, e.g. 'lacks -F "global initializers" out';
# 'grep -q ... && fail' would pass a missing file, where grep exits 2
lacks() {
    local file=${!#}
    [[ -f $file ]] || return 1
    ! grep -q "$@"
}

# runs the compiler with the argument '$1' and those after '$2', the expected
# exit code; the messages go to 'err', e.g. 'CLI --vars=0 1 --help'
CLI() {
    echo -n "cli $1: "
    local exit_code=0
    # note: '%p' since cases share their first argument, e.g. '--checks=noub'
    # note: a compiler that loops on an option fails the case
    LLVM_PROFILE_FILE="$SCRIPT_DIR/cli-$1-%p.profraw" timeout --foreground 60 "$BIN" "$1" "${@:3}" >/dev/null 2>err ||
        exit_code=$?
    if [[ $exit_code -eq "$2" ]]; then
        echo ok
    else
        echo "FAILED. expected $2 got $exit_code"
        exit 1
    fi
}

CLI_REPRODUCE_SOURCE() {
    echo -n "cli --reproduce-source: "
    rm -f diff.baz
    LLVM_PROFILE_FILE="$SCRIPT_DIR/cli-default.profraw" "$BIN" 0015.baz >gen.s 2>err
    [[ ! -e diff.baz ]]
    cp 0001.baz diff.baz
    LLVM_PROFILE_FILE="$SCRIPT_DIR/cli-default-nopt.profraw" "$BIN" 0015.baz --nopt >out 2>err
    cmp -s diff.baz 0001.baz
    # 'diff.baz' is written only when the reproduced source differs
    LLVM_PROFILE_FILE="$SCRIPT_DIR/cli-reproduce.profraw" "$BIN" 0015.baz --reproduce-source >out 2>err
    cmp -s diff.baz 0001.baz
    cmp -s gen.s out
    rm -f diff.baz
    LLVM_PROFILE_FILE="$SCRIPT_DIR/cli-reproduce-nopt.profraw" "$BIN" --reproduce-source 0015.baz --nopt >out 2>err
    [[ ! -e diff.baz ]]
    # a matching reproduction writes no 'diff.baz', so a source of that name
    # stays
    cp 0015.baz diff.baz
    "$BIN" --reproduce-source diff.baz >out 2>err
    [[ ! -s err ]]
    cmp -s diff.baz 0015.baz
    rm -f diff.baz
    echo ok
}

CLI_TARGETS() {
    echo -n "cli target selection: "
    "$BIN" 0015.baz >gen.s 2>err
    "$BIN" --target=x86_64 0015.baz >out 2>err
    cmp -s gen.s out
    "$BIN" --nopt 0015.baz >gen.s 2>err
    "$BIN" --target=x86_64 --nopt 0015.baz >out 2>err
    cmp -s gen.s out
    "$BIN" --target=rv32i 0418.baz >gen.s 2>err
    [[ ! -s err ]]
    grep -Fxq ".option norvc" gen.s
    grep -Eq '^[[:space:]]*ecall$' gen.s
    "$BIN" --target=rv32i --nopt 0418.baz >out 2>err
    [[ ! -s err ]]
    [[ $(wc -l <gen.s) -le $(wc -l <out) ]]
    # without an operating system the uart routines replace system calls
    "$BIN" --target=rv32i-qemu --stack=4096 0418.baz >gen.s 2>err
    [[ ! -s err ]]
    [[ $(grep -Ec '^[[:space:]]*ecall$' gen.s) -eq 0 ]]
    grep -Fxq '# load stack pointer to 0x87e0:0000' gen.s
    rm -f 0418-rv32i.bin 0418-rv32i-qemu.bin
    echo ok
}

CLI_BINARY_NAME() {
    echo -n "cli binary name: "
    rm -f 0418-rv32i-qemu.bin gen-rv32i.bin
    # the default is the source without extension followed by the target
    "$BIN" --target=rv32i-qemu 0418.baz >gen.s 2>err
    [[ ! -s err ]]
    [[ -s 0418-rv32i-qemu.bin ]]
    baz_at rv32i-qemu 0418.baz >out 2>err
    [[ ! -s err ]]
    cmp -s 0418-rv32i-qemu.bin gen-rv32i.bin
    cmp -s gen.s out
    rm -f 0418-rv32i-qemu.bin gen-rv32i.bin
    # x86_64 writes no binary, so '--bin' is rejected like the other options
    # a target does not read
    expect_exit_1 "$BIN" --bin=gen-rv32i.bin 0418.baz >gen.s 2>err
    grep -Fq "error: invalid --bin: target 'x86_64' does not use it, the targets that do are: rv32i, rv32i-qemu, rv32i-fpga" err
    [[ ! -e gen-rv32i.bin ]]
    # the image does not replace the source, also named another way
    cp 0418.baz gen-source.baz
    expect_exit_1 "$BIN" --target=rv32i --bin=./gen-source.baz gen-source.baz >gen.s 2>err
    grep -Fq "the binary image './gen-source.baz' is a source file" err
    cmp -s 0418.baz gen-source.baz
    rm -f gen-source.baz
    # nor an included file
    printf 'func three() res {\n    res = 3\n}\n' >gen-include.baz
    printf 'include "gen-include.baz"\n\nfunc main() {\n    exit(three())\n}\n' >gen-main.baz
    expect_exit_1 "$BIN" --target=rv32i --bin=gen-include.baz gen-main.baz >gen.s 2>err
    grep -Fq "the binary image 'gen-include.baz' is a source file" err
    grep -Fq "res = 3" gen-include.baz
    rm -f gen-include.baz gen-main.baz
    # the sd card that the program writes is no source file either
    cp 0418.baz gen-source.baz
    expect_exit_1 "$BIN" --target=x86_64 --sdcard=./gen-source.baz gen-source.baz >gen.s 2>err
    grep -Fq "the sd card image './gen-source.baz' is a source file" err
    printf 'func three() res {\n    res = 3\n}\n' >gen-include.baz
    printf 'include "gen-include.baz"\n\nfunc main() {\n    exit(three())\n}\n' >gen-main.baz
    expect_exit_1 "$BIN" --target=rv32i --sdcard=gen-include.baz gen-main.baz >gen.s 2>err
    grep -Fq "the sd card image 'gen-include.baz' is a source file" err
    rm -f gen-source.baz gen-include.baz gen-main.baz
    # nor the sd card that the program reads
    head -c 4096 /dev/zero >gen-sdcard.img
    expect_exit_1 "$BIN" --target=rv32i --bin=./gen-sdcard.img --sdcard=gen-sdcard.img 0418.baz >gen.s 2>err
    grep -Fq "the binary image './gen-sdcard.img' is the sd card image" err
    [[ $(stat -c %s gen-sdcard.img) -eq 4096 ]]
    # also through a hard link, which has a path of its own
    ln -f gen-sdcard.img gen-sdcard-link.img
    expect_exit_1 "$BIN" --target=rv32i --bin=gen-sdcard-link.img --sdcard=gen-sdcard.img 0418.baz >gen.s 2>err
    grep -Fq "the binary image 'gen-sdcard-link.img' is the sd card image" err
    [[ $(stat -c %s gen-sdcard.img) -eq 4096 ]]
    rm -f gen-sdcard.img gen-sdcard-link.img
    # also when the card does not exist yet
    expect_exit_1 "$BIN" --target=rv32i --bin=gen-sdcard.img --sdcard=./gen-sdcard.img 0418.baz >gen.s 2>err
    grep -Fq "the binary image 'gen-sdcard.img' is the sd card image" err
    [[ ! -e gen-sdcard.img ]]
    echo ok
}

CLI_RELOADS() {
    echo -n "cli rv32i reload after a jump to the next line: "
    # the 'j' to the end of a folded 'if' falls through, removed by the jump
    # optimizations, so its label no longer keeps the load after the store
    baz_at rv32i --nopt 1639.baz >gen.s 2>err
    [[ ! -s err ]]
    baz_at rv32i 1639.baz >out 2>err
    [[ ! -s err ]]
    grep -Fq '# removed reloads after stores: 0' gen.s
    grep -Fq '# removed reloads after stores: 1' out
    # 8386.baz: the reload is removed before the copies are folded, so the
    # copy of the helper result folds into the add that read the reload
    baz_at rv32i 8386.baz >out 2>err
    [[ ! -s err ]]
    grep -Fq '# removed reloads after stores: 1' out
    grep -Fq '#      removed register copies: 1' out
    # 7540.baz: a helper argument already in its register is not copied
    baz_at rv32i 7540.baz >out 2>err
    [[ ! -s err ]]
    lacks -E '^ +mv ([a-z0-9]+), \1$' out
    rm -f gen-rv32i.bin
    echo ok
}

CLI_RETESTS() {
    echo -n "cli x86 test after setcc to memory: "
    # the byte that 'setl' wrote is not compared with zero again, the branch
    # takes the flags of the comparison
    "$BIN" --target=x86_64 3134.baz >gen.s 2>err
    [[ ! -s err ]]
    local listing
    listing=$(sed 's/^[[:space:]]*//' gen.s)
    [[ "$listing" == *$'\nsetl byte ['* ]]
    [[ "$listing" != *'cmp byte ['* ]]
    [[ "$listing" == *$'\njge if.9.5.end\n'* ]]
    [[ "$listing" == *';    removed tests after setcc: 1'* ]]
    nasm -w+error -f elf64 gen.s -o "$WORK/test.o"
    ld -s -T "$SCRIPT_DIR/../../baz.ld" -o "$WORK/test" "$WORK/test.o"
    expect_exit_1 "$WORK/test" </dev/null
    echo ok
}

CLI_SHARED_BASE_COPY() {
    echo -n "cli rv32i copy between far variables through one base: "
    baz_at rv32i --vars=0x40000 3135.baz >gen.s 2>err
    [[ ! -s err ]]
    local listing
    listing=$(sed 's/^[[:space:]]*//' gen.s)
    # one 'lui' and 'add' for both addresses, then the copy is done
    [[ "$listing" == *$'source and destination share base t0\nlui t0, 24\nadd t0, t0, s0\nlw t1, -336(t0)\nsw t1, -332(t0)\n# [3135.baz:10:9] free scratch register t1\n# [3135.baz:10:9] free scratch register t0\n# [3135.baz:11:5] exit(b)'* ]]
    rm -f gen-rv32i.bin
    echo ok
}

# every instruction from 'main' on, the run-time routines included, is
# indented one level; labels, comments and directives are not instructions
CLI_ROUTINE_INDENT() {
    echo -n "cli rv32i routines indented like main: "
    local target
    for target in rv32i rv32i-qemu rv32i-fpga; do
        baz_at "$target" --checks=noub,line 3136.baz >gen.s 2>err
        [[ ! -s err ]]
        grep -q '^baz_multiply_checked:$' gen.s
        awk '/^main:$/ { in_main = 1; next }
            in_main && !/^ *#/ && !/^ *[A-Za-z_.$0-9]+:$/ && !/^\./ && !/^$/ && !/^    [^ ]/ { bad = 1 }
            END { exit !in_main || bad }' gen.s
    done
    rm -f gen-rv32i.bin
    echo ok
}

CLI_JUMP_OPTIMIZATIONS() {
    echo -n "cli x86 jump optimizations: "
    "$BIN" --target=x86_64 --nopt 0429.baz >gen.s 2>err
    [[ ! -s err ]]
    "$BIN" --target=x86_64 0429.baz >out 2>err
    [[ ! -s err ]]
    local raw optimized
    raw=$(sed 's/^[[:space:]]*//' gen.s)
    optimized=$(sed 's/^[[:space:]]*//' out)
    # counts alone cannot prove the intended branches were transformed
    [[ "$raw" == *$'jmp if.10.5.code\nif.10.5.code:'* ]]
    [[ "$optimized" != *'jmp if.10.5.code'* ]]
    [[ "$optimized" == *$'je if.10.5.end\nif.10.5.code:'* ]]
    [[ "$raw" == *$'jne cmp.5.31\njmp if.5.5.code\ncmp.5.31:'* ]]
    [[ "$optimized" == *$'je if.5.5.code\ncmp.5.31:'* ]]
    [[ "$optimized" == *';   removed jumps to next code: 3'* ]]
    [[ "$optimized" == *'; inverted branches over jumps: 1'* ]]
    [[ "$raw" == *';   removed jumps to next code: 0'* ]]
    local raw_count optimized_count
    raw_count=$(grep -Ec '^[[:space:]]*j[a-z]+ ' gen.s)
    optimized_count=$(grep -Ec '^[[:space:]]*j[a-z]+ ' out)
    [[ $((raw_count - optimized_count)) -eq 4 ]]
    # identical exit status checks that branch removal preserves the result
    local assembly
    for assembly in gen.s out; do
        nasm -w+error -f elf64 "$assembly" -o "$WORK/test.o"
        ld -s -T "$SCRIPT_DIR/../../baz.ld" -o "$WORK/test" "$WORK/test.o"
        "$WORK/test"
    done
    echo "ok (jumps to next: 3, inverted: 1; jumps $raw_count -> $optimized_count; both exit 0)"
}

CLI_CHECKS_NOUB() {
    echo -n "cli --checks=noub expansion: "
    # each check alone changes the code of 2145.baz on rv32i-fpga, the one
    # target with all of them, so a check missing from a list is seen
    local fpga=(--target=rv32i-fpga --bin=gen-rv32i.bin)
    "$BIN" "${fpga[@]}" 2145.baz >out 2>err
    local check
    for check in upper lower frame division shift overlap stack overflow; do
        "$BIN" "${fpga[@]}" --checks="$check" 2145.baz >gen.s 2>err
        if cmp -s gen.s out; then
            echo "FAILED. --checks=$check changed nothing"
            exit 1
        fi
    done
    "$BIN" "${fpga[@]}" --checks=noub 2145.baz >gen.s 2>err
    "$BIN" "${fpga[@]}" --checks=upper,lower,frame,division,shift,overlap,stack,overflow 2145.baz >out 2>err
    cmp -s gen.s out
    "$BIN" "${fpga[@]}" --checks=line,noub 2145.baz >gen.s 2>err
    "$BIN" "${fpga[@]}" --checks=upper,lower,line,frame,division,shift,overlap,stack,overflow 2145.baz >out 2>err
    cmp -s gen.s out
    "$BIN" "${fpga[@]}" --checks=noub,-division,-shift,-overlap,-stack,-overflow 2145.baz >gen.s 2>err
    "$BIN" "${fpga[@]}" --checks=upper,lower,frame 2145.baz >out 2>err
    cmp -s gen.s out
    "$BIN" "${fpga[@]}" --checks=-division,-shift,-overlap,-stack,-overflow,noub 2145.baz >gen.s 2>err
    cmp -s gen.s out
    "$BIN" "${fpga[@]}" --checks=+division 2145.baz >gen.s 2>err
    "$BIN" "${fpga[@]}" --checks=division 2145.baz >out 2>err
    cmp -s gen.s out
    # '-noub' turns off what 'noub' turns on
    "$BIN" "${fpga[@]}" --checks=noub,line,-noub 2145.baz >gen.s 2>err
    "$BIN" "${fpga[@]}" --checks=line 2145.baz >out 2>err
    cmp -s gen.s out
    echo ok
}

CLI_CHECKS_LIST() {
    echo -n "cli --checks list: "
    # 1534.baz indexes at run time, a bounds check changes the code
    "$BIN" 1534.baz >gen.s 2>err
    "$BIN" --checks=upper,lower 1534.baz >out 2>err
    if cmp -s gen.s out; then
        echo "FAILED. --checks=upper,lower changed nothing"
        exit 1
    fi
    "$BIN" --checks=upper,,lower, 1534.baz >gen.s 2>err
    "$BIN" --checks=upper,lower 1534.baz >out 2>err
    cmp -s gen.s out
    # a later option replaces the earlier ones, empty ones included
    "$BIN" --checks=upper,lower --checks= 1534.baz >gen.s 2>err
    "$BIN" 1534.baz >out 2>err
    cmp -s gen.s out
    "$BIN" --checks=upper --checks=lower 1534.baz >gen.s 2>err
    "$BIN" --checks=lower 1534.baz >out 2>err
    cmp -s gen.s out
    echo ok
}

CLI_CHECKS_UNFAILING() {
    echo -n "cli checks that cannot fail: "
    # the checked operations of 6580.baz cannot fail, so the checks leave its
    # code as it is without them; its run-time count is bounds checked
    local target
    for target in x86_64 rv32i rv32i-fpga; do
        baz_at "$target" 6580.baz >out 2>err
        baz_at "$target" --checks=noub,line,-upper,-lower 6580.baz >gen.s 2>err
        cmp -s gen.s out
    done
    echo ok
}

CLI_FILE_ERRORS() {
    echo -n "cli unreadable source and unwritable image: "
    expect_exit_1 "$BIN" missing-source.baz >gen.s 2>err
    # an error without a place in the source starts with 'error: ' like an
    # option error
    grep -Fq "error: cannot open file 'missing-source.baz'" err
    # a directory opens but cannot be read
    expect_exit_1 "$BIN" . >gen.s 2>err
    grep -Fxq "error: cannot read file '.'" err
    expect_exit_1 "$BIN" --target=rv32i --bin=missing-directory/gen-rv32i.bin 0015.baz >gen.s 2>err
    [[ ! -s gen.s ]]
    grep -Fq "cannot write file 'missing-directory/gen-rv32i.bin'" err
    # a full disk is an error, for the listing and for the image
    expect_exit_1 "$BIN" 0015.baz >/dev/full 2>err
    grep -Fq "error: cannot write the assembly to stdout" err
    # and leaves no image
    rm -f gen-full.bin
    expect_exit_1 "$BIN" --target=rv32i --bin=gen-full.bin 0015.baz >/dev/full 2>err
    [[ ! -e gen-full.bin ]]
    # through a symbolic link the file it names is removed, the link stays
    : >gen-full.bin
    ln -sf gen-full.bin gen-link.bin
    expect_exit_1 "$BIN" --target=rv32i --bin=gen-link.bin 0015.baz >/dev/full 2>err
    [[ -L gen-link.bin ]]
    [[ ! -e gen-full.bin ]]
    rm -f gen-link.bin
    # a pipe is not removed, nor is a device, e.g. '/dev/null'; the pipe is
    # open for reading too, so the compiler does not wait for a reader
    rm -f gen-pipe.bin
    mkfifo gen-pipe.bin
    exec 3<>gen-pipe.bin
    expect_exit_1 "$BIN" --target=rv32i --bin=gen-pipe.bin 0015.baz >/dev/full 2>err
    exec 3<&-
    [[ -p gen-pipe.bin ]]
    rm -f gen-pipe.bin
    # an image that cannot be written whole is removed too; the file size
    # limit stands for the full disk, its signal ignored so the write fails,
    # and the message is read from a pipe, which has no limit
    rm -f gen-full.bin
    local message
    local exit_code=0
    message=$(
        trap '' XFSZ
        ulimit -f 0
        "$BIN" --target=rv32i --bin=gen-full.bin 0015.baz 2>&1 >/dev/null
    ) || exit_code=$?
    [[ $exit_code -eq 1 ]]
    [[ $message == *"error: cannot write file 'gen-full.bin'"* ]]
    [[ ! -e gen-full.bin ]]
    # an image that cannot be opened is not the compiler's to remove
    : >gen-full.bin
    chmod a-w gen-full.bin
    expect_exit_1 "$BIN" --target=rv32i --bin=gen-full.bin 0015.baz >gen.s 2>err
    grep -Fq "cannot write file 'gen-full.bin'" err
    [[ -e gen-full.bin ]]
    rm -f gen-full.bin
    expect_exit_1 "$BIN" --target=rv32i --bin=/dev/full 0015.baz >gen.s 2>err
    [[ ! -s gen.s ]]
    grep -Fq "cannot write file '/dev/full'" err
    # the image is not the file of the listing, also named through stdout
    expect_exit_1 "$BIN" --target=rv32i --bin=./gen.s 0015.baz >gen.s 2>err
    grep -Fq "the binary image './gen.s' is stdout" err
    [[ ! -s gen.s ]]
    expect_exit_1 "$BIN" --target=rv32i-qemu --bin=/dev/stdout 0015.baz >gen.s 2>err
    grep -Fq "the binary image '/dev/stdout' is stdout" err
    # a reader that stops early cuts the listing short like a full disk, the
    # image is removed; 0064.baz has a listing larger than the pipe buffer, so
    # the compiler writes after the reader is gone
    rm -f gen-full.bin
    "$BIN" --target=rv32i --bin=gen-full.bin 0064.baz 2>err | head -c 1 >/dev/null
    [[ ${PIPESTATUS[0]} -eq 1 ]]
    grep -Fq "error: cannot write the assembly to stdout" err
    [[ ! -e gen-full.bin ]]
    # a help that cannot be written says so, also when larger than a block
    expect_exit_1 "$BIN" --help >/dev/full 2>err
    grep -Fq "cannot write the help to stdout" err
    # the version is the tag and commit of the build, written like the help
    "$BIN" --version >gen.s 2>err
    grep -Eq '^baz [^ ]+$' gen.s
    expect_exit_1 "$BIN" --version >/dev/full 2>err
    grep -Fq "cannot write the version to stdout" err
    # a help shorter than a block is still checked, e.g. a closed stdout
    expect_exit_1 "$BIN" --help 1>&- 2>err
    grep -Fq "cannot write the help to stdout" err
    # the help names the binary, every option, report and check; '-h' is the
    # same
    "$BIN" --help >gen.s 2>err
    [[ ! -s err ]]
    [[ $(head -1 gen.s) == "usage: $BIN [options] [file]" ]]
    local word
    for word in --target= --vars= --stack= --memory= --checks= --report= \
        --bin= --sdcard= --nopt --versions= --reproduce-source --version \
        "--help, -h" "reports:" "  registers " "checks:" "  upper " \
        "  lower " "  line " "  frame " "  division " "  shift " "  overlap " \
        "  stack " "  overflow " "  noub " "  -NAME " "examples:"; do
        grep -Fq -- "$word" gen.s
    done
    "$BIN" -h | cmp -s - gen.s
    expect_exit_1 "$BIN" missing-source.baz >gen.s 2>/dev/full
    # a source is read up to its size limit
    expect_exit_1 "$BIN" /dev/zero >gen.s 2>err
    grep -Fq "file '/dev/zero' is larger than 268435456 B" err
    # a source from a pipe has no canonical path
    cat 0015.baz | "$BIN" /dev/stdin >gen.s 2>err
    [[ ! -s err ]]
    # nor has an included one, it is known by its own path like the main file
    printf 'include "/proc/self/fd/0"\n\nfunc main() {\n    exit(k())\n}\n' \
        >gen-pipe-include.baz
    printf 'func k() res {\n    res = 3\n}\n' |
        "$BIN" gen-pipe-include.baz >gen.s 2>err
    [[ ! -s err ]]
    rm -f gen-pipe-include.baz
    # in a working directory that was removed '../0015.baz' still opens, but
    # has no path: an error of the user, not an internal one
    mkdir gen-removed
    (
        cd gen-removed
        rmdir ../gen-removed
        expect_exit_1 "$BIN" ../0015.baz >../gen.s 2>../err
    )
    [[ ! -s gen.s ]]
    grep -Fxq "error: cannot resolve file '../0015.baz', the working directory is not found" err
    echo ok
}

CLI_REGISTER_REPORT() {
    echo -n "cli --report=registers: "
    expect_exit_1 "$BIN" 0829.baz >/dev/null 2>err
    grep -Fq "register use at the failure" err
    "$BIN" 0825.baz >gen.s 2>err
    "$BIN" --report=registers 0825.baz >out 2>err
    [[ ! -s err ]]
    # the report only follows the code and the usual report
    cmp -s -n "$(stat -c %s gen.s)" gen.s out
    grep -Fq "register use at the peak" out
    grep -Fq "per callee, the most registers one call holds itself" out
    lacks -F "register use at the peak" gen.s
    # a later '--report' replaces the earlier ones, an empty one turns them off
    "$BIN" --report=registers --report= 0825.baz >out 2>err
    cmp -s gen.s out
    # 0753.baz: the peak is in a function with a body of its own
    "$BIN" --report=registers 0753.baz >out 2>err
    grep -Fq "calls of functions with a body of their own save the registers" out
    grep -Fq "the peak is in a function with a body of its own" out
    # 2800.baz: also where the peak is in a call inlined in that body
    "$BIN" --report=registers 2800.baz >out 2>err
    grep -Fq "add3 called at 9:11" out
    grep -Fq "the peak is in a function with a body of its own" out
    # 2106.baz: the peak is in a global initializer, outside every function
    "$BIN" --report=registers 2106.baz >out 2>err
    grep -Fq "register use at the peak: 2 of" out
    grep -Fq "global initializers" out
    # 0136.baz: no register is held on x86_64, the peak is in 'main'
    "$BIN" --report=registers 0136.baz >out 2>err
    grep -Fq "register use at the peak: 0 of" out
    grep -Eq '^; +0  main$' out
    lacks -F "global initializers" out
    # no function has a body of its own, so the table of their calls is left
    # out
    lacks -F "calls of functions with a body of their own" out
    # the total leaves out the scratch registers the backend holds itself:
    # 0426.baz peaks in a noinline body, whose frame base takes 1 of the 14
    # on x86_64; in 'main' none is left out, the variables base is not a
    # scratch register, 29 of 29 on rv32i
    "$BIN" --report=registers 0426.baz >out 2>err
    grep -Fq "register use at the peak: 3 of 13 registers live" out
    baz_at rv32i --report=registers 0001.baz >out 2>err
    grep -Fq "register use at the peak: 4 of 29 registers live" out
    # also when no other register is held
    baz_at rv32i --report=registers 0136.baz >out 2>err
    grep -Fq "register use at the peak: 0 of 29 registers live" out
    echo ok
}

CLI_SOURCE_LINE_ENDS() {
    echo -n "cli crlf and tab sources: "
    # 0624.baz continues strings over line ends
    sed 's/$/\r/' 0624.baz >gen-crlf.baz
    "$BIN" gen-crlf.baz >gen.s 2>err
    [[ ! -s err ]]
    # the source line of an error does not show the carriage return
    sed 's/$/\r/' 0830.baz >gen-crlf.baz
    expect_exit_1 "$BIN" gen-crlf.baz >gen.s 2>err
    grep -Fq "is not a number" err
    lacks $'\r' err
    lacks -F '\x0d' err
    # a tab stays a tab in front of the mark
    sed 's/^    /\t/' 0830.baz >gen-tab.baz
    expect_exit_1 "$BIN" gen-tab.baz >gen.s 2>err
    grep -q $'^\t   ^$' err
    # a carriage return without a line feed is rejected, also in a
    # character literal, and shown escaped
    printf "func main() {\r\n    var c = '\r'\r\n    exit(c)\r\n}\r\n" \
        >gen-crlf.baz
    expect_exit_1 "$BIN" gen-crlf.baz >gen.s 2>err
    grep -Fq "a carriage return is not followed by a line feed" err
    grep -Fq "var c = '\\x0d'" err
    rm -f gen-crlf.baz gen-tab.baz
    echo ok
}

# invalid UTF-8 and DEL in the error mark: a lead byte without its
# continuation, an invalid lead byte and DEL are escaped and take the four
# columns of their '\xNN'
CLI_ERROR_LINE_BYTES() {
    echo -n "cli error line with invalid UTF-8 and DEL: "
    printf 'func main() {\n    var s = "\xc3A\xc3\xc3\xf8\x7f\xc3\xa9" + y\n}\n' \
        >gen-bytes.baz
    expect_exit_1 "$BIN" gen-bytes.baz >gen.s 2>err
    grep -Fq '\x7f' err
    grep -Fq '"\xc3A\xc3\xc3\xf8\x7f' err
    grep -Fxq '            ^~~~~~~~~~~~~~~~~~~~~~~~' err
    # a DEL in a name is neither a letter nor a digit
    printf 'func main() {\n    var a\x7f = 1\n}\n' >gen-bytes.baz
    expect_exit_1 "$BIN" gen-bytes.baz >gen.s 2>err
    grep -Fq "'a\\x7f' is not a valid name" err
    rm -f gen-bytes.baz
    echo ok
}

CLI_UNINSTANTIATED_GENERICS() {
    echo -n "cli uninstantiated generics: "
    # 0840.baz: two generic functions and a method of a generic type without
    # an instance
    "$BIN" 0840.baz >gen.s 2>err
    [[ ! -s err ]]
    grep -Fq "uninstantiated generics:" gen.s
    grep -Eq '^; +untyped$' gen.s
    grep -Eq '^; +unknown_result$' gen.s
    grep -Eq '^; +list.find$' gen.s
    # 2481.baz: a called method, a method without type parameters and a
    # called function are not listed, the others once in definition order
    "$BIN" 2481.baz >gen.s 2>err
    [[ ! -s err ]]
    local listed
    listed=$(sed -n '/uninstantiated generics:/,/^;$/p' gen.s | sed 's/^; *//')
    [[ "$listed" == $'uninstantiated generics:\nbox.other\nlater' ]]
    echo ok
}

CLI_TYPE_LAYOUT_COMMENT() {
    echo -n "cli layout comment of a type: "
    # 2482.baz: 'b i32[3]' at offset 4 is an array of length 3
    "$BIN" 2482.baz >gen.s 2>err
    [[ ! -s err ]]
    grep -Eq '^; \[2482.baz:4:1\] +a : +0 : +1 : +no : +$' gen.s
    grep -Eq '^; \[2482.baz:4:1\] +b : +4 : +12 : +yes : +3$' gen.s
    echo ok
}

CLI_ZERO_COMMENTS() {
    echo -n "cli comments of the zeroed parts of an instance: "
    # 2484.baz: 'rec{1, 2, 3}' has padding only, 'rec{4}' and 'rec{5}' have
    # fields that are not listed
    "$BIN" 2484.baz >gen.s 2>err
    [[ ! -s err ]]
    grep -Fq '[2484.baz:11:12] zero padding: 3 B' gen.s
    grep -Fq '[2484.baz:13:12] zero remaining fields and padding: 11 B' gen.s
    grep -Fq '[2484.baz:16:13] zero remaining fields and padding: 11 B' gen.s
    echo ok
}

CLI_INSTANCE_COMMENT() {
    echo -n "cli comment of a generic instance: "
    # the signature declares the type parameter, the comment adds the instance
    printf 'type pt {\n    x,\n}\n\n' >gen-instance.baz
    printf 'func noinline pt.put<U type>(u U) res U {\n' >>gen-instance.baz
    printf '    res = u\n}\n\nfunc main() {\n' >>gen-instance.baz
    printf '    var p = pt{1}\n' >>gen-instance.baz
    printf '    exit(int(p.put(i16(5))))\n}\n' >>gen-instance.baz
    "$BIN" gen-instance.baz >gen.s 2>err
    grep -Fq "noinline pt.put<U type>(u U) res U, instance 'pt.put<i16>'" gen.s
    rm -f gen-instance.baz
    echo ok
}

CLI_COMMENT_LOCATIONS() {
    echo -n "cli comment locations: "
    # 0895.baz includes 'include/cycle.baz'
    local target
    for target in x86_64 rv32i; do
        baz_at "$target" 0895.baz >gen.s 2>err
        # files are named relative to the directory of the main file
        grep -Fq '[0895.baz:4:5] exit(three())' gen.s
        grep -Fq '[include/cycle.baz:4:5] res = 3' gen.s
    done
    # a file included by its absolute path and a main file named with a
    # directory or an absolute path give the same names
    printf 'func three() res {\n    res = 3\n}\n' >gen-abs-lib.baz
    printf 'include "%s/gen-abs-lib.baz"\n\nfunc main() {\n    exit(three())\n}\n' \
        "$PWD" >gen-abs-main.baz
    local main
    for main in gen-abs-main.baz ../tests/gen-abs-main.baz \
        "$PWD/gen-abs-main.baz"; do
        "$BIN" "$main" >gen.s 2>err
        grep -Fq "[gen-abs-lib.baz:2:5] res = 3" gen.s
        grep -Fq "[gen-abs-main.baz:4:5] exit(three())" gen.s
        # the register report names the files the same way
        "$BIN" --report=registers "$main" >gen.s 2>err
        grep -Fq "rdi gen-abs-main.baz:4:5 (named)" gen.s
    done
    # the panic message names the file the same way
    printf 'func main() {\n    var a = i8[2]\n    var i = 3\n    a[i] = 1\n}\n' \
        >gen-abs-panic.baz
    "$BIN" --checks=upper,line "$PWD/gen-abs-panic.baz" >gen.s 2>err
    grep -Fq 'panic: bounds at gen-abs-panic.baz:' gen.s
    # an error in a file included by an absolute path with a '..' names the
    # file without it
    printf 'func three() res {\n    res = nope\n}\n' >gen-abs-lib.baz
    printf 'include "%s/include/../gen-abs-lib.baz"\n\nfunc main() {\n    exit(three())\n}\n' \
        "$PWD" >gen-abs-main.baz
    expect_exit_1 "$BIN" gen-abs-main.baz >gen.s 2>err
    grep -Fq "$PWD/gen-abs-lib.baz:2:11:" err
    # a place named in a message has the file name as given, as the place of
    # the error has, not the name relative to the main file
    (cd include && expect_exit_1 "$BIN" ../0897.baz >../gen.s 2>../err)
    grep -Fq "dup.baz:3:6: function 'add' already defined at base.baz:1:6" err
    rm -f gen-abs-lib.baz gen-abs-main.baz gen-abs-panic.baz
    echo ok
}

CLI_CONTROL_BYTE_FILE_NAME() {
    echo -n "cli control byte in a file name: "
    local name=$'gen\nname.baz'
    # a message escapes the line end of the name
    cp 1517.baz "$name"
    expect_exit_1 "$BIN" "$name" >gen.s 2>err
    grep -Fq 'gen\x0aname.baz:4:15:' err
    # the comments and the panic message of the listing stay on their lines
    printf 'func main() {\n    var a = i8[2]\n    var i = 3\n    a[i] = 1\n}\n' >"$name"
    "$BIN" --checks=upper,line "$name" >gen.s 2>err
    nasm -w+error -f elf64 gen.s -o gen.o
    # the panic message escapes the line end like the messages do
    ld -s -T "$SCRIPT_DIR/../../baz.ld" -o gen gen.o
    local exit_code=0
    ./gen >out 2>&1 || exit_code=$?
    [[ $exit_code -eq 255 ]]
    grep -Fq 'panic: bounds at gen\x0aname.baz:4' out
    baz_at rv32i --checks=upper,line "$name" >gen.s 2>err
    llvm-mc -triple=riscv32 -mattr=-m,-a,-f,-d,-c -filetype=obj gen.s -o gen.o
    # the locations of the register report name the file, also escaped
    printf 'func g(x i64) res i64 {\n    res = x * 2 + 1\n}\n' >gen-lib.baz
    printf 'include "gen-lib.baz"\n\nfunc main() {\n    var a = 1\n' >"$name"
    printf '    exit(g(a) + g(a + 1) * (a + 2))\n}\n' >>"$name"
    "$BIN" --report=registers "$name" >gen.s 2>err
    grep -Fq 'gen\x0aname.baz:' gen.s
    lacks '^; name.baz' gen.s
    rm -f "$name" gen-lib.baz gen.o gen
    echo ok
}

CLI_INCLUDE_THROUGH_LINK() {
    echo -n "cli include through a symbolic link: "
    # a '..' after a link to a directory is the parent of the link's target,
    # as the file system resolves it
    rm -rf gen-link-dir gen-link gen-e.baz
    mkdir -p gen-link-dir/sub
    printf 'func three() res {\n    res = 3\n}\n' >gen-link-dir/gen-lib.baz
    printf 'include "../gen-lib.baz"\n\nfunc main() {\n    exit(three())\n}\n' \
        >gen-link-dir/sub/gen-main.baz
    ln -s gen-link-dir/sub gen-link
    "$BIN" gen-link/gen-main.baz >gen.s 2>err
    grep -Fq '[../gen-lib.baz:2:5] res = 3' gen.s
    # the listing and the panic name the file opened, not the one that the
    # path names without the link
    printf 'func three() res {\n    res = 4\n}\n' >gen-lib.baz
    printf 'func three() res {\n    var a = i8[2]\n    var i = 3\n    a[i] = 1\n    res = 3\n}\n' \
        >gen-link-dir/gen-lib.baz
    printf 'include "gen-link/../gen-lib.baz"\n\nfunc main() {\n    exit(three())\n}\n' \
        >gen-main.baz
    "$BIN" --checks=upper,line gen-main.baz >gen.s 2>err
    grep -Fq '[gen-link-dir/gen-lib.baz:5:5] res = 3' gen.s
    grep -Fq 'panic: bounds at gen-link-dir/gen-lib.baz:' gen.s
    # a chain of includes across directories keeps its paths short: the
    # error names 'gen-link-dir/gen-c.baz', not 'gen-link-dir/sub/../gen-c.baz'
    printf 'include "sub/gen-b.baz"\n' >gen-link-dir/gen-a.baz
    printf 'include "../gen-c.baz"\n' >gen-link-dir/sub/gen-b.baz
    printf 'func f() res {\n    res = nope\n}\n' >gen-link-dir/gen-c.baz
    printf 'include "gen-link-dir/gen-a.baz"\n\nfunc main() {\n    exit(f())\n}\n' \
        >gen-main.baz
    expect_exit_1 "$BIN" gen-main.baz >gen.s 2>err
    grep -Fq 'gen-link-dir/gen-c.baz:2:11:' err
    # also after a link: the error names 'gen-link-dir/sub/gen-d.baz', not
    # 'gen-link/../sub/gen-d.baz'
    printf 'include "sub/gen-d.baz"\n' >gen-link-dir/gen-c.baz
    printf 'func f() res {\n    res = nope\n}\n' >gen-link-dir/sub/gen-d.baz
    printf 'include "gen-link/gen-b.baz"\n\nfunc main() {\n    exit(f())\n}\n' \
        >gen-main.baz
    expect_exit_1 "$BIN" gen-main.baz >gen.s 2>err
    grep -Fq 'gen-link-dir/sub/gen-d.baz:2:11:' err
    # the includes of a file reached by a '..' after a link are relative to
    # the directory it was opened from, also where a file of that name next
    # to the link is the same file: 'gen-link/../gen-e.baz' is
    # 'gen-link-dir/gen-e.baz', its 'gen-lib.baz' 'gen-link-dir/gen-lib.baz'
    printf 'include "gen-lib.baz"\n' >gen-link-dir/gen-e.baz
    printf 'include "gen-link/../gen-e.baz"\n\nfunc main() {\n    exit(three())\n}\n' \
        >gen-main.baz
    ln gen-link-dir/gen-e.baz gen-e.baz
    "$BIN" gen-main.baz >gen.s 2>err
    grep -Fq '[gen-link-dir/gen-lib.baz:5:5] res = 3' gen.s
    rm gen-e.baz
    ln -s gen-link-dir/gen-e.baz gen-e.baz
    "$BIN" gen-main.baz >gen.s 2>err
    grep -Fq '[gen-link-dir/gen-lib.baz:5:5] res = 3' gen.s
    rm gen-e.baz
    # a link to its own directory does not grow the paths of a chain past
    # the limit of links in one path
    ln -s . gen-link-dir/self
    local i
    for i in {1..41}; do
        printf 'include "self/gen-s%d.baz"\n' $((i + 1)) >gen-link-dir/gen-s$i.baz
    done
    # note: 41 links, Linux follows at most 40 in one path
    printf 'func f() res {\n    res = 3\n}\n' >gen-link-dir/gen-s42.baz
    printf 'include "gen-link-dir/gen-s1.baz"\n\nfunc main() {\n    exit(f())\n}\n' \
        >gen-main.baz
    "$BIN" gen-main.baz >gen.s 2>err
    # a path through a file names no file, as the file system says
    printf 'include "gen-lib.baz/../gen-lib.baz"\n' >gen-main.baz
    expect_exit_1 "$BIN" gen-main.baz >gen.s 2>err
    grep -Fq "cannot open file 'gen-lib.baz/../gen-lib.baz'" err
    # the file system resolves the link also where a directory above the
    # working directory cannot be searched
    mkdir -p gen-perm/dir/sub/x
    ln -s sub/x gen-perm/dir/link
    printf 'include "link/../lib.baz"\ninclude "lib.baz"\n\nfunc main() {\n    exit(three() + four())\n}\n' \
        >gen-perm/dir/main.baz
    printf 'func four() res {\n    res = 4\n}\n' >gen-perm/dir/lib.baz
    printf 'func three() res {\n    res = 3\n}\n' >gen-perm/dir/sub/lib.baz
    local exit_code=0
    (cd gen-perm/dir && chmod a-x .. && "$BIN" main.baz >gen.s 2>err) || exit_code=$?
    chmod a+x gen-perm
    [[ $exit_code -eq 0 ]]
    # the listing names the file opened, not 'lib.baz' as a lexical '..' does
    grep -Fq '[link/../lib.baz:2:5] res = 3' gen-perm/dir/gen.s
    rm -rf gen-perm
    rm -rf gen-link-dir gen-link gen-e.baz gen-lib.baz gen-main.baz
    echo ok
}

CLI_ADDRESS_RANGE() {
    echo -n "cli rv32i address range: "
    local target
    for target in rv32i rv32i-qemu rv32i-fpga; do
        printf 'dat big = i8[3000000000]\nfunc main(){\n    exit(0)\n}\n' >gen-range.baz
        local exit_code=0
        baz_at "$target" gen-range.baz >gen.s 2>err || exit_code=$?
        # the bare-metal targets reject it for their device memory, linux
        # accepts it
        if [[ $target != rv32i ]]; then
            [[ $exit_code -eq 1 ]]
            grep -Fq "of device memory" err
        else
            [[ $exit_code -eq 0 ]]
        fi
        # the dats and the default 64 KiB of variables fit, the code does not
        printf 'dat big = i8[0xfffefff0]\nfunc main(){\n    exit(0)\n}\n' >gen-range.baz
        rm -f gen-rv32i.bin
        expect_exit_1 baz_at "$target" gen-range.baz >gen.s 2>err
        [[ ! -s gen.s && ! -e gen-rv32i.bin ]]
        grep -Fq "code, data and variables use" err
        # data of the whole range leaves no room, it is rejected where it is
        # declared, before its address from the variables base would wrap
        printf 'dat d = i8[0x100000000]\nfunc main() {\n    d[1] = 1\n}\n' \
            >gen-range.baz
        expect_exit_1 baz_at "$target" gen-range.baz >gen.s 2>err
        grep -Fq "data and variables use 4294967296 B, which reaches the 4294967296 B" err
        # the variables take the whole '--vars' capacity after the dats
        printf 'dat big = i8[4294967000]\nfunc main(){\n    exit(0)\n}\n' >gen-range.baz
        expect_exit_1 baz_at "$target" gen-range.baz >gen.s 2>err
        grep -Fq "gen-range.baz:1:5: data and variables use 4295032544 B, which reaches" err
    done
    # x86_64 too: each is below 2^47, their sum is not
    printf 'dat d = i8[0x7fff00000000]\nfunc main() {\n    exit(0)\n}\n' \
        >gen-range.baz
    expect_exit_1 "$BIN" --vars=0x7ffffffffff0 gen-range.baz >gen.s 2>err
    grep -Fq "gen-range.baz:1:5: data and variables use 281470681743344 B, which reaches" err
    rm -f gen-range.baz gen-rv32i.bin
    echo ok
}

# compiled only, the program would zero 3 GB
CLI_FAR_INDEXED_ELEMENT() {
    echo -n "cli x86_64 indexed element past the displacement range: "
    printf 'func main() {\n    var big = i8[3000000000]\n    var a = i64[4]\n' >gen-far.baz
    printf '    var i = 2\n    a[i] = 7\n    exit(a[i])\n}\n' >>gen-far.baz
    "$BIN" --vars=0x100000000 gen-far.baz >gen.s 2>err
    [[ ! -s err ]]
    # a register sums the base and the offset of 'a', the element adds the
    # index to it
    grep -Eq '^ +lea r[0-9]+, \[rbp \+ r[0-9]+\]$' gen.s
    grep -Eq '^ +mov qword \[r[0-9]+ \+ r[0-9]+ \* 8\], 7$' gen.s
    rm -f gen-far.baz
    echo ok
}

# compiled only, the program would zero 2.2 GB; an array longer than the
# signed range of the default type tests the sign of its index, which the
# unsigned upper compare does not cover (rv32i)
CLI_LONG_ARRAY_LOWER_BOUND() {
    echo -n "cli rv32i lower bound of an array past 2^31 elements: "
    printf 'func main() {\n    var big = i8[2200000000]\n    var i = 2\n' >gen-long.baz
    printf '    big[i] = 1\n    exit(big[i])\n}\n' >>gen-long.baz
    baz_at rv32i --vars=0x90000000 \
        --checks=upper,lower gen-long.baz >gen.s 2>err
    [[ ! -s err ]]
    grep -Eq '^ +blt t0, zero, baz_bounds_panic$' gen.s
    # the bound is exact: every negative index fails the unsigned compare of
    # an array of 2^31 - 1 elements, the index -2^31 passes that of 2^31 + 1
    sed -i 's/2200000000/2147483647/' gen-long.baz
    baz_at rv32i --vars=0x90000000 \
        --checks=upper,lower gen-long.baz >gen.s 2>err
    [[ ! -s err ]]
    grep -Fq 't0 lower bound covered by the unsigned upper bound' gen.s
    lacks -E '^ +blt t0, zero, baz_bounds_panic$' gen.s
    sed -i 's/2147483647/2147483649/' gen-long.baz
    baz_at rv32i --vars=0x90000000 \
        --checks=upper,lower gen-long.baz >gen.s 2>err
    [[ ! -s err ]]
    grep -Eq '^ +blt t0, zero, baz_bounds_panic$' gen.s
    rm -f gen-long.baz
    echo ok
}

# compiled only, the fpga cannot hold the arrays; under '--checks=upper' alone
# an index of 32 bits is not compared with a count of 2^31 or more, and the
# end of a range is compared unsigned after a negative high word passed
CLI_LONG_ARRAY_UPPER_BOUND() {
    echo -n "cli rv32i upper bound of an array past 2^31 elements: "
    local fpga=(--target=rv32i-fpga --bin=gen-rv32i.bin --memory=0xfffff000
        --stack=48 --vars=0x80000040 --checks=upper)
    "$BIN" "${fpga[@]}" 2202.baz >gen.s 2>err
    [[ ! -s err ]]
    [[ $(grep -c 'upper bound: a 32-bit index is below the count$' gen.s) -eq 4 ]]
    lacks -E '^ +li t[0-9], 2147483664$' gen.s
    "$BIN" "${fpga[@]}" 2203.baz >gen.s 2>err
    [[ ! -s err ]]
    [[ $(grep -Ec '^ +bltz t[0-9], 2f$' gen.s) -eq 3 ]]
    [[ $(grep -Ec '^ +blt t[0-9], zero, baz_bounds_panic$' gen.s) -eq 3 ]]
    [[ $(grep -Ec '^ +bltu t[0-9], t[0-9], baz_bounds_panic$' gen.s) -eq 3 ]]
    rm -f gen-rv32i.bin
    echo ok
}

# compiled only, the program never ends; a 'main' that neither ends nor
# exits has no exit routine
CLI_NO_EXIT_ROUTINE() {
    echo -n "cli no exit routine: "
    printf 'func main() {\n    loop {\n    }\n}\n' >gen-loop.baz
    local target
    for target in x86_64 rv32i; do
        baz_at "$target" gen-loop.baz >gen.s 2>err
        [[ ! -s err ]]
        lacks -F baz_exit gen.s
    done
    rm -f gen-loop.baz
    echo ok
}

# 2117 only writes sectors, 1048 also reads them: a routine is written for
# the sector functions that are called
CLI_NO_OVERLAP_CHECK() {
    echo -n "cli no overlap check for a copy of no elements: "
    # 7420.baz: the count is a constant 0 at a run-time start
    local target
    for target in x86_64 rv32i-fpga; do
        baz_at "$target" --checks=overlap 7420.baz >gen.s 2>err
        [[ ! -s err ]]
        lacks -F "overlap" gen.s
    done
    rm -f gen-rv32i.bin
    echo ok
}

CLI_NO_SECTOR_READ_ROUTINE() {
    echo -n "cli no sector read routine: "
    local target
    for target in x86_64 rv32i rv32i-fpga; do
        baz_at "$target" 2117.baz >gen.s 2>err
        [[ ! -s err ]]
        grep -q "baz_sector_write:$" gen.s
        lacks "baz_sector_read:$" gen.s
        baz_at "$target" 1048.baz >gen.s 2>err
        [[ ! -s err ]]
        grep -q "baz_sector_read:$" gen.s
    done
    rm -f gen-rv32i.bin
    echo ok
}

CLI_FPGA_MEMORY() {
    echo -n "cli rv32i-fpga memory size: "
    local memory_size=$((0x800000)) stack_size=$((0x10000))
    baz_at rv32i-fpga 0418.baz >gen.s 2>err
    [[ ! -s err ]]
    # the variables follow the image at the next 16 byte boundary
    local image_size vars_fit
    image_size=$(stat -c %s gen-rv32i.bin)
    vars_fit=$((memory_size - stack_size - (image_size + 15) / 16 * 16))
    baz_at rv32i-fpga --vars=$vars_fit 0418.baz >gen.s 2>err
    [[ ! -s err ]]
    rm -f gen-rv32i.bin
    expect_exit_1 baz_at rv32i-fpga --vars=$((vars_fit + 16)) 0418.baz >gen.s 2>err
    [[ ! -s gen.s && ! -e gen-rv32i.bin ]]
    grep -Fq "exceeds the $memory_size B of device memory" err
    expect_exit_1 baz_at rv32i-fpga --stack=$((memory_size + 16)) 0418.baz >gen.s 2>err
    grep -Fq "error: invalid --stack: $((memory_size + 16)) B exceeds the $memory_size B of device memory" err
    grep -Fq "use --help for usage information" err
    # a memory smaller than the default stack names '--memory', the stack was
    # not given
    expect_exit_1 baz_at rv32i-fpga --memory=0x1000 0418.baz >gen.s 2>err
    grep -Fq "error: invalid --memory: 4096 B is smaller than the default stack of 65536 B, give a smaller --stack" err
    # it is an option error, reported before the source is read
    expect_exit_1 "$BIN" --target=rv32i-fpga --memory=0x1000 missing.baz >gen.s 2>err
    grep -Fq "error: invalid --memory: 4096 B is smaller than the default stack" err
    # an option the backend rejects also comes before reading the source
    expect_exit_1 "$BIN" --target=rv32i-fpga --stack=16 missing.baz >gen.s 2>err
    grep -Fq "invalid --stack" err
    lacks -F "cannot" err
    # a stack larger than the memory is rejected before a stack check of a
    # 'noinline' call is generated with it
    expect_exit_1 baz_at rv32i-fpga --checks=stack --stack=$((memory_size + 16)) 0981.baz >gen.s 2>err
    grep -Fq "error: invalid --stack: $((memory_size + 16)) B exceeds the $memory_size B of device memory" err
    # the options are checked before the source, so an error in the source
    # does not hide a stack below what 'main' may use
    expect_exit_1 baz_at rv32i-fpga --stack=16 0212.baz >gen.s 2>err
    grep -Fq "error: invalid --stack: 16 B is smaller than the 48 B" err
    lacks -F "'nope' not found" err
    # a size beyond the range of a number is out of range, not a non-number
    expect_exit_1 "$BIN" --target=rv32i-fpga --stack=99999999999999999999999 0418.baz >gen.s 2>err
    grep -Fq "error: invalid --stack: '99999999999999999999999' is out of range" err
    # a smaller memory moves the end of the stack and the limit of the vars
    local small_size=$((0x40000))
    baz_at rv32i-fpga --memory=$small_size 0418.baz >gen.s 2>err
    [[ ! -s err ]]
    grep -Fq "load stack pointer to 0x4:0000" gen.s
    expect_exit_1 baz_at rv32i-fpga --memory=$small_size --vars=$((small_size)) 0418.baz >gen.s 2>err
    grep -Fq "exceeds the $small_size B of device memory" err
    local bad
    for bad in 0 100 0x100000000 0xfffff800 abc; do
        expect_exit_1 "$BIN" --target=rv32i-fpga --memory=$bad 0418.baz >gen.s 2>err
        [[ ! -s gen.s ]]
    done
    # the target rejects a memory that reaches its devices
    expect_exit_1 "$BIN" --target=rv32i-fpga --memory=0x100000000 0418.baz >gen.s 2>err
    grep -Fq "error: invalid --memory: 4294967296 B exceeds the 4294963200 B below the device addresses" err
    # a stack larger than such a memory does not hide it
    expect_exit_1 "$BIN" --target=rv32i-fpga --memory=0x100000000 --stack=0x100001000 0418.baz >gen.s 2>err
    grep -Fq "error: invalid --memory: 4294967296 B exceeds the 4294963200 B below the device addresses" err
    # the largest memory below the devices is accepted
    baz_at rv32i-fpga --memory=0xfffff000 0418.baz >gen.s 2>err
    [[ ! -s err ]]
    # the stack and frame checks compare addresses unsigned, a stack limit at
    # 2 GiB or more is not negative; the emulator has too little memory to
    # run it
    baz_at rv32i-fpga --memory=0xfffff000 --stack=0x80000000 --checks=stack,frame 0974.baz >gen.s 2>err
    [[ ! -s err ]]
    grep -Eq "^ +bltu [a-z0-9]+, [a-z0-9]+, baz_stack_overflow$" gen.s
    grep -Eq "^ +bltu [a-z0-9]+, [a-z0-9]+, baz_frame_overflow$" gen.s
    echo "ok (image $image_size B, vars up to $vars_fit B)"
}

CLI_NOINLINE_REPORT() {
    echo -n "cli noinline report: "
    local target
    for target in x86_64 rv32i; do
        # 0751.baz: 'sum' has an instance per array length, 'length_of' a body
        # for each of its two calls
        baz_at "$target" 0751.baz >gen.s 2>err
        [[ ! -s err ]]
        grep -Eq '^[;#] +sum: 2 bodies, 3 calls, [0-9]+ instructions$' gen.s
        grep -Eq '^[;#] +length_of: 2 bodies, 2 calls, [0-9]+ instructions, no reuse$' gen.s
        [[ $(grep -Ec '^[[:space:]]*call func\.sum\.\.' gen.s) -eq 3 ]]
        # the report comes before the optimization counts
        [[ $(grep -n 'noinline functions:' gen.s | cut -d: -f1) -lt $(grep -n 'removed jumps to next code' gen.s | cut -d: -f1) ]]
    done
    # the instructions of 'sum' are those of both its bodies; on x86_64 a
    # line of code is one instruction
    "$BIN" 0751.baz >gen.s 2>err
    local counted reported
    counted=$(awk '/^func\.sum\.\./ { in_body = 1; next }
        /^size\.func\.sum\.\./ { in_body = 0 }
        in_body && /^ +[a-z]/ && !/:$/' gen.s | wc -l)
    reported=$(sed -nE 's/^; +sum: 2 bodies, 3 calls, ([0-9]+) instructions$/\1/p' gen.s)
    [[ $counted -eq $reported ]]
    # 0753.baz: one call of 'box.total'
    "$BIN" 0753.baz >gen.s 2>err
    grep -Eq '^; +box.total: 1 body, 1 call, [0-9]+ instructions, no reuse$' gen.s
    rm -f gen-rv32i.bin
    echo ok
}

CLI_STACK_HANDLER() {
    echo -n "cli --checks=stack handler: "
    # an operating system stops a stack overflow, no handler is written
    local target
    for target in x86_64 rv32i; do
        baz_at "$target" --checks=stack 0981.baz >gen.s 2>err
        [[ ! -s err ]]
        lacks -F "stack overflow handler" gen.s
    done
    baz_at rv32i-fpga --checks=stack 0981.baz >gen.s 2>err
    [[ ! -s err ]]
    grep -Fq "stack overflow handler (--checks=stack)" gen.s
    rm -f gen-rv32i.bin
    echo ok
}

CLI_VARS_RANGE() {
    echo -n "cli --vars past the target addresses: "
    expect_exit_1 "$BIN" --vars=0x100000010 --target=rv32i 0418.baz >gen.s 2>err
    grep -Fq "invalid --vars: 4294967312 B reaches the 4294967296 B that the target addresses" err
    grep -Fq "use --help for usage information" err
    # the variables stay below the end, so the whole address space is too
    # large too
    expect_exit_1 "$BIN" --vars=0x100000000 --target=rv32i 0418.baz >gen.s 2>err
    grep -Fq "invalid --vars: 4294967296 B reaches the 4294967296 B that the target addresses" err
    # like the options the backend checks, before the source is read
    expect_exit_1 "$BIN" --vars=0x100000000 --target=rv32i missing.baz >gen.s 2>err
    grep -Fq "invalid --vars" err
    lacks -F "cannot" err
    echo ok
}

CLI_QEMU_STACK() {
    echo -n "cli rv32i-qemu stack size: "
    expect_exit_1 baz_at rv32i-qemu --stack=0x100000010 0418.baz >gen.s 2>err
    grep -Fq "error: invalid --stack: 4294967312 B exceeds the 132120576 B of device memory" err
    grep -Fq "use --help for usage information" err
    # the address space, one more than the largest 32-bit immediate
    expect_exit_1 baz_at rv32i-qemu --stack=0x100000000 0418.baz >gen.s 2>err
    grep -Fq "error: invalid --stack: 4294967296 B exceeds the 132120576 B of device memory" err
    grep -Fq "use --help for usage information" err
    # the 'virt' machine has 128 MiB, 126 MiB of it for the image
    baz_at rv32i-qemu --stack=0x7d00000 0418.baz >gen.s 2>err
    [[ ! -s err ]]
    expect_exit_1 baz_at rv32i-qemu --stack=0x7e00000 0418.baz >gen.s 2>err
    grep -Fq "the stack 132120576 B, which exceeds the 132120576 B of device memory" err
    rm -f gen-rv32i.bin
    echo ok
}

CLI_SMALL_STACK() {
    echo -n "cli bare-metal stack below what 'main' may use: "
    # 'main' has no stack check, a helper call and a failure use 48 B
    local target
    for target in rv32i-qemu rv32i-fpga; do
        expect_exit_1 baz_at "$target" --stack=32 0418.baz >gen.s 2>err
        grep -Fq "error: invalid --stack: 32 B is smaller than the 48 B that 'main' may use without a stack check" err
        grep -Fq "use --help for usage information" err
        baz_at "$target" --stack=48 0418.baz >gen.s 2>err
        [[ ! -s err ]]
    done
    rm -f gen-rv32i.bin
    echo ok
}

# the footer counts the scratch registers of the kept version: 1213.baz keeps
# the version that holds fewer by default and the other one with 'last'
CLI_VERSIONS() {
    echo -n "cli --versions: "
    baz_at rv32i-fpga 1213.baz >gen.s 2>err
    grep -Fxq "# max scratch registers in use: 15" gen.s
    baz_at rv32i-fpga --versions=last 1213.baz >gen.s 2>err
    grep -Fxq "# max scratch registers in use: 29" gen.s
    # 1661.baz: a call in a value stored to memory compiles in place without a
    # temporary, the version through a scratch register holds one across the
    # call in a scope of its own; the footer has the peaks of the kept one
    "$BIN" --versions=first 1661.baz >gen.s 2>err
    grep -Fxq ";           max body vars size: 16 B" gen.s
    grep -Fxq ";            max scopes in use: 3" gen.s
    "$BIN" --versions=last 1661.baz >gen.s 2>err
    grep -Fxq ";           max body vars size: 24 B" gen.s
    grep -Fxq ";            max scopes in use: 4" gen.s
    "$BIN" --vars=16 1661.baz >gen.s 2>err
    [[ ! -s err ]]
    # 0106.baz: choices nested in a version take the first unless 'nested'
    baz_at rv32i-fpga 0106.baz >gen.s 2>err
    grep -Fq "kept the first of two versions, inside a version" gen.s
    baz_at rv32i-fpga --versions=nested 0106.baz >gen.s 2>err
    [[ ! -s err ]]
    lacks -F "inside a version" gen.s
    echo ok
}

CLI_PADDING_ZERO() {
    echo -n "cli padding in array elements zeroed as one instance: "
    local target
    for target in x86_64 rv32i-fpga; do
        # 1269.baz: 4000 elements with 3 B of padding each, one zero of the
        # instance instead of a store per gap
        baz_at "$target" 1269.baz >gen.s 2>err
        [[ ! -s err ]]
        [[ $(grep -c "zero instance for its padding: 32000 B" gen.s) -eq 1 ]]
        [[ $(grep -c "zero padding" gen.s) -eq 0 ]]
        [[ $(wc -l <gen.s) -lt 1000 ]]
    done
    echo ok
}

CLI_PADDING_ZERO_BY_TARGET() {
    echo -n "cli padding of six gaps zeroed as the target emits it smaller: "
    # 1275.baz: x86_64 zeroes the 48 B instance, rv32i each of its 6 gaps
    "$BIN" --target=x86_64 1275.baz >gen.s 2>err
    [[ ! -s err ]]
    [[ $(grep -c "zero instance for its padding: 48 B" gen.s) -eq 1 ]]
    [[ $(grep -c "zero padding" gen.s) -eq 0 ]]
    baz_at rv32i-fpga 1275.baz >gen.s 2>err
    [[ ! -s err ]]
    [[ $(grep -c "zero instance for its padding" gen.s) -eq 0 ]]
    [[ $(grep -c "zero padding: 3 B" gen.s) -eq 6 ]]
    echo ok
}

CLI_SHARED_STRING_CONSTANT() {
    echo -n "cli strings with the same bytes share one constant: "
    # 1636.baz: '"hello..."' and '"\x68ello..."' are one label on each target
    "$BIN" --target=x86_64 1636.baz >gen.s 2>err
    [[ ! -s err ]]
    [[ $(grep -c '^str\.' gen.s) -eq 1 ]]
    baz_at rv32i-fpga 1636.baz >gen.s 2>err
    [[ ! -s err ]]
    [[ $(grep -c '^str\.' gen.s) -eq 1 ]]
    echo ok
}

CLI_OPTION_MESSAGES() {
    echo -n "cli option errors name their option: "
    local arg
    for arg in --vars=0 --stack=x --memory=100 --target=x --checks=x --report=x --versions=x; do
        expect_exit_1 "$BIN" "$arg" 0015.baz >/dev/null 2>err
        grep -Fq "error: invalid ${arg%%=*}: " err
    done
    # each names what it lists
    expect_exit_1 "$BIN" --checks=x 0015.baz >/dev/null 2>err
    grep -Fq "supported checks are: " err
    grep -Fq ", noub, each optionally with a '+' or '-' prefix" err
    expect_exit_1 "$BIN" --target=x 0015.baz >/dev/null 2>err
    grep -Fq "', supported targets are: x86_64, rv32i" err
    expect_exit_1 "$BIN" --report=x 0015.baz >/dev/null 2>err
    grep -Fq "', supported reports are: registers" err
    expect_exit_1 "$BIN" --versions=x 0015.baz >/dev/null 2>err
    grep -Fq "', supported values are: smaller, nested, first, last" err
    expect_exit_1 "$BIN" --vars=17 0015.baz >/dev/null 2>err
    grep -Fq "error: invalid --vars: '17' is not a multiple of 16" err
    # a memory that is no multiple of what a 'lui' loads is rejected by name
    expect_exit_1 "$BIN" --target=rv32i-fpga --memory=0x100800 0418.baz >/dev/null 2>err
    grep -Fq "error: invalid --memory: '0x100800' is not a multiple of 4096" err
    # the help names the alignment and the default of each size
    "$BIN" --help >out 2>err
    grep -Fq "nonzero multiple of 16 below the address space" out
    grep -Fq "most the memory of the target (default: 65536)" out
    grep -Fq "nonzero multiple of 4096 at most 4294963200, below the" out
    grep -Fq "device addresses (default: 8388608)" out
    # without a file the source is 'prog.baz' in the working directory
    cp 0015.baz "$WORK/prog.baz"
    (cd "$WORK" && "$BIN" >prog.s 2>prog.err)
    [[ ! -s "$WORK/prog.err" ]]
    grep -Fq "[prog.baz:" "$WORK/prog.s"
    expect_exit_1 "$BIN" --bin= 0015.baz >/dev/null 2>err
    grep -Fq "error: invalid --bin: empty file name" err
    expect_exit_1 "$BIN" --sdcard= 0015.baz >/dev/null 2>err
    grep -Fq "error: invalid --sdcard: empty file name" err
    # a size that is no number says so, also an empty one and a lone '0x'
    expect_exit_1 "$BIN" --stack=x 0015.baz >/dev/null 2>err
    grep -Fq "error: invalid --stack: 'x' is not a number" err
    expect_exit_1 "$BIN" --vars= 0015.baz >/dev/null 2>err
    grep -Fq "error: invalid --vars: '' is not a number" err
    expect_exit_1 "$BIN" --memory=0x 0015.baz >/dev/null 2>err
    grep -Fq "error: invalid --memory: '0x' is not a number" err
    # a size of zero is named as zero, not as a non-multiple
    expect_exit_1 "$BIN" --vars=0 0015.baz >/dev/null 2>err
    grep -Fq "error: invalid --vars: '0' is zero" err
    expect_exit_1 "$BIN" -x 0015.baz >/dev/null 2>err
    grep -Fq "error: unknown option: '-x'" err
    expect_exit_1 "$BIN" 0015.baz 0418.baz >/dev/null 2>err
    grep -Fq "error: more than one source file: '0015.baz' and '0418.baz'" err
    echo ok
}

# an option given again replaces its earlier value
CLI_REPEATED_OPTIONS() {
    echo -n "cli repeated options: "
    # the stack check shows the stack size in the listing
    local fpga=(--target=rv32i-fpga --bin=gen-rv32i.bin --checks=stack)
    "$BIN" --target=rv32i-fpga --target=x86_64 0418.baz >gen.s 2>err
    "$BIN" 0418.baz >out 2>err
    cmp -s gen.s out
    "$BIN" --vars=0x20000 --vars=0x10000 0418.baz >gen.s 2>err
    cmp -s gen.s out
    "$BIN" "${fpga[@]}" --stack=0x2000 --memory=0x100000 2145.baz >out 2>err
    "$BIN" "${fpga[@]}" --stack=0x1000 --stack=0x2000 --memory=0x200000 --memory=0x100000 2145.baz >gen.s 2>err
    cmp -s gen.s out
    rm -f gen-rv32i.bin gen-other.bin
    "$BIN" --target=rv32i --bin=gen-other.bin --bin=gen-rv32i.bin 0418.baz >gen.s 2>err
    [[ -s gen-rv32i.bin && ! -e gen-other.bin ]]
    "$BIN" --sdcard=other.img --sdcard=last.img 1048.baz >gen.s 2>err
    grep -Fq "last.img" gen.s
    lacks -F "other.img" gen.s
    rm -f gen-rv32i.bin
    echo ok
}

# the options only some targets read are rejected by the others, also when
# '--target' comes after them
CLI_TARGET_OPTIONS() {
    echo -n "cli options a target does not read: "
    local -a rejected=(
        "--stack=0x10000 0418.baz"
        "--target=rv32i --stack=0x10000 0418.baz"
        "--memory=0x100000 --target=rv32i-qemu 0418.baz"
        "--target=x86_64 --memory=0x100000 0418.baz"
        "--target=rv32i-fpga --sdcard=other.img 0418.baz"
        "--sdcard=other.img --target=rv32i-qemu 0418.baz"
    )
    local args
    for args in "${rejected[@]}"; do
        # shellcheck disable=SC2086
        expect_exit_1 "$BIN" --bin=gen-rv32i.bin $args >gen.s 2>err
        grep -Eq "^error: invalid --(stack|memory|sdcard): target '[^']+' does not use it, the targets that do are: " err
    done
    grep -Fq "error: invalid --sdcard: target 'rv32i-qemu' does not use it, the targets that do are: x86_64, rv32i" err
    expect_exit_1 "$BIN" --stack=0x10000 0418.baz 2>err >/dev/null
    grep -Fq "the targets that do are: rv32i-qemu, rv32i-fpga" err
    expect_exit_1 "$BIN" --memory=0x100000 0418.baz 2>err >/dev/null
    grep -Fq "the targets that do are: rv32i-fpga" err
    # the targets that read them accept them, 1048 calls the sector functions
    "$BIN" --sdcard=other.img 1048.baz >gen.s 2>err
    grep -Fq "other.img" gen.s
    baz_at rv32i --sdcard=other.img 1048.baz >gen.s 2>err
    grep -Fq "other.img" gen.s
    "$BIN" --stack=0x10000 --target=rv32i-qemu --bin=gen-rv32i.bin 0418.baz >gen.s 2>err
    baz_at rv32i-fpga --stack=0x10000 --memory=0x100000 0418.baz >gen.s 2>err
    [[ ! -s err ]]
    echo ok
}

CLI_KEYWORD_NAMES() {
    echo -n "cli keywords as names: "
    # every keyword of 'token.hpp' is rejected as the name of a variable
    local keyword
    for keyword in func noinline mut type dat var let foo loop if else \
        continue break return self and or not true false include; do
        printf 'func main() {\n    var %s = 1\n}\n' "$keyword" >gen-keyword.baz
        expect_exit_1 "$BIN" gen-keyword.baz >out 2>&1
        grep -Fq "gen-keyword.baz:2:9: '$keyword' is a keyword" out
    done
    rm -f gen-keyword.baz
    echo ok
}

CLI_REGISTER_REPORT_COUNTS() {
    echo -n "cli --report=registers counts: "
    "$BIN" --report=registers 2474.baz >out 2>err
    [[ ! -s err ]]
    # the first of the equal peaks of lines 15 and 16
    grep -Fxq ";           r15 15:17" out
    grep -Fxq ";           r14 15:22" out
    # a noinline body counts what it holds, not the frame base; an inlined
    # callee counts its calls
    grep -Fxq ";     2      3  g (noinline body)" out
    grep -Fxq ";     1      2  f" out
    # the first of the calls that save one register
    grep -Fxq ";       1      3  g 17:17" out
    # 8167.baz: skipped code and a function nothing calls add no scope
    "$BIN" 8167.baz >out 2>err
    grep -Fq "max scopes in use: 3" out
    # 2476.baz: the footer has the most scratch registers, not the last count
    "$BIN" 2476.baz >out 2>err
    grep -Fxq "; max scratch registers in use: 2" out
    # 2475.baz: the peak of 0 registers is in 'main' alone
    "$BIN" --report=registers 2475.baz >out 2>err
    grep -Eq '^; +0  main$' out
    lacks -F "h called at" out
    # 0753.baz: the callees and the saved registers in descending order, equal
    # counts by name
    "$BIN" --report=registers 0753.baz >out 2>err
    grep -A1 -Fx ";   own  calls  callee" out | grep -Fxq ";     5      1  box.total (noinline body)"
    grep -A2 -Fx ";   saved  calls  callee, most saved at" out | tail -1 |
        grep -Fxq ";       0      2  box.take 63:12"
    echo ok
}

# a memory of the default stack has the error of what exceeds it, a smaller
# memory with a smaller stack given is accepted
CLI_MEMORY_DEFAULT_STACK() {
    echo -n "cli rv32i-fpga memory and the default stack: "
    expect_exit_1 baz_at rv32i-fpga --memory=0x10000 0418.baz >gen.s 2>err
    grep -Fq "and the stack 65536 B, which exceeds the 65536 B of device memory" err
    baz_at rv32i-fpga --vars=0x1000 --memory=0x8000 --stack=0x1000 0418.baz >gen.s 2>err
    [[ ! -s err ]]
    rm -f gen-rv32i.bin
    echo ok
}

# a chain of nested types as long as the source: the padding of a result is
# found without walking the chain, a walk overflowed the stack of the compiler
# at 45000 types
CLI_NESTED_TYPE_CHAIN() {
    echo -n "cli chain of nested types: "
    local i
    {
        printf 'type t0 {a i8, b i32}\n'
        for ((i = 1; i <= 6000; i++)); do
            printf 'type t%d {c i8, a t%d}\n' "$i" "$((i - 1))"
        done
        printf 'func t6000.at(o t5999) self {\n    self.c = 1\n    self.a = o\n}\n\n'
        printf 'func main() {\n    var o = t5999\n    var v = t6000.at(o)\n'
        printf '    exit(v.c)\n}\n'
    } >gen-chain.baz
    (
        # note: 1 MiB, the walk took about 190 B per type
        ulimit -s 1024
        "$BIN" gen-chain.baz >gen.s 2>err
    )
    [[ ! -s err ]]
    # every type adds a gap, so the instance is zeroed
    grep -Fq 'zero instance for its padding: 24008 B' gen.s
    rm -f gen-chain.baz
    echo ok
}

# a source without a definition has no 'main': the message names the file,
# it has no line to point at, and neither a listing nor an image is written
CLI_EMPTY_SOURCE() {
    echo -n "cli source without content: "
    local content
    for content in '' ' ' '\n' '\t\n\n' '# c' '# c\n'; do
        # shellcheck disable=SC2059
        printf "$content" >gen-empty.baz
        expect_exit_1 "$BIN" gen-empty.baz >gen.s 2>err
        [[ ! -s gen.s ]]
        grep -Fxq "gen-empty.baz: function 'main' not found" err
        rm -f gen-rv32i.bin
        expect_exit_1 baz_at rv32i gen-empty.baz >gen.s 2>err
        [[ ! -s gen.s && ! -e gen-rv32i.bin ]]
    done
    rm -f gen-empty.baz
    echo ok
}

# a source cut off at any byte is compiled or rejected with a message at a
# place inside it, and a rejected one writes neither a listing nor an image;
# 0624.baz has strings continued over line ends, character literals and
# escapes
CLI_CUT_SOURCE() {
    echo -n "cli source cut off at every byte: "
    local size
    size=$(stat -c %s 0624.baz)
    local length
    for ((length = 0; length < size; length++)); do
        head -c "$length" 0624.baz >gen-cut.baz
        rm -f gen-rv32i.bin
        local exit_code=0
        baz_at rv32i gen-cut.baz >gen.s 2>err || exit_code=$?
        if [[ $exit_code -eq 0 ]]; then
            [[ ! -s err && -s gen.s && -s gen-rv32i.bin ]]
            continue
        fi
        [[ $exit_code -eq 1 ]]
        [[ ! -s gen.s && ! -e gen-rv32i.bin ]]
        # the message follows an empty line
        local message
        message=$(sed -n 2p err)
        if [[ $message == "gen-cut.baz: function 'main' not found" ]]; then
            continue
        fi
        [[ $message =~ ^gen-cut\.baz:([0-9]+):([0-9]+):\ . ]]
        local line=${BASH_REMATCH[1]}
        local column=${BASH_REMATCH[2]}
        # note: +1 because a missing token is marked right after the last one
        [[ $line -ge 1 && $line -le $(($(wc -l <gen-cut.baz) + 1)) ]]
        local text
        text=$(sed -n "${line}p" gen-cut.baz)
        [[ $column -ge 1 && $column -le $((${#text} + 1)) ]]
    done
    rm -f gen-cut.baz gen-rv32i.bin
    echo ok
}

# the default image is named after the source: a '.' in a directory of the
# path ends no name, and a name that is only an extension is kept; a source
# that starts with '-' is given with its directory
CLI_SOURCE_NAMES() {
    echo -n "cli source names: "
    rm -rf gen-dir.d
    mkdir gen-dir.d
    cp 0418.baz gen-dir.d/gen-plain
    cp 0418.baz gen-dir.d/.baz
    cp 0418.baz gen-dir.d/gen.a.baz
    local name
    for name in gen-plain .baz gen.a.baz; do
        "$BIN" --target=rv32i "gen-dir.d/$name" >gen.s 2>err
        [[ ! -s err ]]
    done
    [[ -s gen-dir.d/gen-plain-rv32i.bin ]]
    [[ -s gen-dir.d/.baz-rv32i.bin ]]
    [[ -s gen-dir.d/gen.a-rv32i.bin ]]
    [[ $(find gen-dir.d -type f | wc -l) -eq 6 ]]
    rm -rf gen-dir.d
    cp 0015.baz ./-gen.baz
    expect_exit_1 "$BIN" -gen.baz >gen.s 2>err
    grep -Fq "error: unknown option: '-gen.baz'" err
    "$BIN" ./-gen.baz >gen.s 2>err
    [[ ! -s err && -s gen.s ]]
    rm -f ./-gen.baz
    echo ok
}

# 'run.sh' links the program to the name without '.baz': a source of another
# name is rejected, the program would replace it
CLI_RUN_SOURCE_NAMES() {
    echo -n "cli source names of 'run.sh': "
    rm -rf gen-dir.d
    mkdir gen-dir.d
    local name
    for name in gen-plain gen.txt .baz; do
        cp 0418.baz "gen-dir.d/$name"
        expect_exit_1 ../../../run.sh "qa/coverage/tests/gen-dir.d/$name" >out 2>err
        grep -Fxq "source is not named NAME.baz: qa/coverage/tests/gen-dir.d/$name" err
        cmp -s 0418.baz "gen-dir.d/$name"
    done
    [[ $(find gen-dir.d -type f | wc -l) -eq 3 ]]
    rm -rf gen-dir.d
    echo ok
}

# 'run.sh' without the compiler says so and keeps the listing of an earlier run
CLI_RUN_WITHOUT_COMPILER() {
    echo -n "cli 'run.sh' without the compiler: "
    rm -rf gen-dir.d
    mkdir gen-dir.d
    cp ../../../run.sh 0418.baz gen-dir.d
    echo listing >gen-dir.d/0418.s
    expect_exit_1 gen-dir.d/run.sh 0418.baz >out 2>err
    grep -Fq "'./baz' is missing" err
    grep -Fxq listing gen-dir.d/0418.s
    rm -rf gen-dir.d
    echo ok
}

# the peak memory script stops when valgrind measures nothing, as it does on a
# sanitizer build
CLI_PEAK_MEM_WITHOUT_MEASUREMENT() {
    echo -n "cli peak memory script without a measurement: "
    rm -rf gen-dir.d
    mkdir -p gen-dir.d/bin gen-dir.d/scripts gen-dir.d/qa/coverage/tests
    cp ../../../scripts/run-tests-and-print-peak-mem-usage.sh gen-dir.d/scripts
    cp 0418.baz gen-dir.d/qa/coverage/tests
    printf '#!/bin/sh\nexit 1\n' >gen-dir.d/bin/valgrind
    cp gen-dir.d/bin/valgrind gen-dir.d/baz
    chmod +x gen-dir.d/bin/valgrind gen-dir.d/baz
    PATH="$PWD/gen-dir.d/bin:$PATH" \
        expect_exit_1 gen-dir.d/scripts/run-tests-and-print-peak-mem-usage.sh >out 2>err
    grep -Fq "measured nothing for '0418.baz'" err
    rm -rf gen-dir.d
    echo ok
}

CLI -h 0
# a flag takes no value
CLI --nopt=1 1 --help
CLI --reproduce-source= 1 --help
CLI --vars=65536 0 --help
CLI --vars=0x10000 0 --help
CLI --vars=0X10000 0 --help
CLI --vars= 1 --help
CLI --vars=0 1 --help
CLI --vars=-16 1 --help
CLI --vars=17 1 --help
CLI --vars=16junk 1 --help
CLI --vars=18446744073709551616 1 --help
# more than the target addresses
CLI --vars=0x8000000000000000 1 0418.baz
CLI --vars=0x800000000000 1 0418.baz
CLI --vars=0x7ffffffffff0 0 0418.baz
CLI --stack=65536 0 --help
CLI --stack=0x10000 0 --help
CLI --stack= 1 --help
CLI --stack=0 1 --help
CLI --stack=17 1 --help
CLI --stack=16junk 1 --help
CLI --no-reproduce 1 --help
CLI --checks=frame 0 0015.baz
CLI --checks=upper,lower,line,frame 0 0015.baz
CLI --checks=noub 0 0015.baz
CLI --checks=+division 0 0015.baz
CLI --checks=noub,-division 0 0015.baz
CLI --checks=-noub 0 0015.baz
CLI --checks=+ 1 0015.baz
# the option is accepted, the compile is rejected by the source
CLI --checks=upper 1 0930.baz
grep -Fq "may share storage with the result destination" err
CLI --checks=noub 1 0930.baz
grep -Fq "may share storage with the result destination" err
CLI --checks=unknown 1 --help
CLI --target=x86_64 0 --help
CLI --target=rv32i 0 --help
CLI --target=rv32i-qemu 0 --help
CLI --target= 1 --help
CLI --target=unknown 1 --help
CLI --bin= 1 --help
CLI --bin=gen-rv32i.bin 0 --help
CLI --sdcard= 1 --help
CLI --sdcard=other.img 0 --help
CLI --report=registers 0 0015.baz
CLI --report=unknown 1 --help
CLI --report=registers,unknown 1 --help
CLI --report= 0 0015.baz
CLI --report=registers, 0 0015.baz
CLI --report=registers,registers 0 0015.baz
CLI --versions=smaller 0 0015.baz
CLI --versions=first 0 0015.baz
CLI --versions=last 0 0015.baz
CLI --versions= 1 --help
CLI --versions=unknown 1 --help
CLI -x 1 --help
# '--' ends no options and '-' names no file
CLI -- 1 0015.baz
CLI - 1 0015.baz
# a value follows its option after '=', the next argument is not read as one
CLI --vars 1 65536 0015.baz
grep -Fq "error: option '--vars' needs a value: '--vars=...'" err
CLI --target 1 x86_64 0015.baz
grep -Fq "error: option '--target' needs a value: '--target=...'" err
# a flag takes no value
CLI --nopt=1 1 0015.baz
grep -Fq "error: option '--nopt' takes no value" err
CLI --reproduce-source= 1 0015.baz
grep -Fq "error: option '--reproduce-source' takes no value" err
# also one that stops the parse
CLI --help=1 1 0015.baz
grep -Fq "error: option '--help' takes no value" err
CLI -h= 1 0015.baz
grep -Fq "error: option '-h' takes no value" err
CLI --version=1 1 0015.baz
grep -Fq "error: option '--version' takes no value" err
CLI 0015.baz 1 0418.baz
CLI 0015.baz 0 --nopt
CLI_TARGETS
CLI_BINARY_NAME
CLI_REPRODUCE_SOURCE
CLI_JUMP_OPTIMIZATIONS
CLI_RELOADS
CLI_RETESTS
CLI_SHARED_BASE_COPY
CLI_ROUTINE_INDENT
CLI_CHECKS_NOUB
CLI_CHECKS_LIST
CLI_CHECKS_UNFAILING
CLI_FILE_ERRORS
CLI_FPGA_MEMORY
CLI_QEMU_STACK
CLI_SMALL_STACK
CLI_OPTION_MESSAGES
CLI_TARGET_OPTIONS
CLI_REPEATED_OPTIONS
CLI_VARS_RANGE
CLI_STACK_HANDLER
CLI_NOINLINE_REPORT
CLI_REGISTER_REPORT
CLI_REGISTER_REPORT_COUNTS
CLI_MEMORY_DEFAULT_STACK
CLI_ADDRESS_RANGE
CLI_FAR_INDEXED_ELEMENT
CLI_LONG_ARRAY_LOWER_BOUND
CLI_LONG_ARRAY_UPPER_BOUND
CLI_NO_EXIT_ROUTINE
CLI_NO_OVERLAP_CHECK
CLI_NO_SECTOR_READ_ROUTINE
CLI_SOURCE_LINE_ENDS
CLI_ERROR_LINE_BYTES
CLI_UNINSTANTIATED_GENERICS
CLI_TYPE_LAYOUT_COMMENT
CLI_ZERO_COMMENTS
CLI_COMMENT_LOCATIONS
CLI_INSTANCE_COMMENT
CLI_CONTROL_BYTE_FILE_NAME
CLI_INCLUDE_THROUGH_LINK
CLI_VERSIONS
CLI_PADDING_ZERO
CLI_PADDING_ZERO_BY_TARGET
CLI_SHARED_STRING_CONSTANT
CLI_KEYWORD_NAMES
CLI_NESTED_TYPE_CHAIN
CLI_EMPTY_SOURCE
CLI_CUT_SOURCE
CLI_SOURCE_NAMES
CLI_RUN_SOURCE_NAMES
CLI_RUN_WITHOUT_COMPILER
CLI_PEAK_MEM_WITHOUT_MEASUREMENT

rm -f gen.s diff.baz out err gen-rv32i.bin

# a run that ends early has no such line
echo "passed: every cli check"
