# compiler-2: baz

Experimental compiler for a minimalistic, specialized language targeting x86_64
(Linux) via NASM and RV32I via the LLVM assembler running in QEMU (Linux). For
bare-metal RV32I (QEMU `virt` machine and an FPGA soft core) the compiler writes
the binary image itself.

## Intention

* minimalistic language
* gain experience writing compilers
* generate handwritten-like assembler
* super-loop program with non-reentrant inlined functions
* support for reentrant noinline functions
* ub-free with `--checks=noub`
* basic support for generics

## Supports

* built-in integer types `i64`, `i32`, `i16` and `i8` (`i64` only on x86_64)
  and `bool`; a type left out is the default type `int`, `i64` on x86_64 and
  32 bits on rv32i, where it still needs `i32(...)` to become an `i32`; a
  `bool` is not an integer, `int(b)` converts it to 1 or 0; the integers are
  signed, 'bits and unsigned values' in the tutorial shows the logical shift,
  the byte from 0 to 255, the rotation and the unsigned comparison
* user defined types with methods and constructors
* data, constants, arrays and array iteration
* variables with the type deduced from the initializer
* string, character, user type and array initializers
* numbers in decimal, `0x` hex and `0b` binary; a leading zero is decimal,
  `010` is 10, not octal as in C
* functions inlined at every call (the default) and `noinline` functions,
  emitted once and called, which allows recursion whose depth is known only
  at run time, bounded by `--vars` (and `--stack` on bare metal)
* checks against undefined behavior, selected with `--checks=LIST`
  * `noub` turns on all of them, `line` adds the line number to the report of
    a failed bounds, division, shift, overlap or overflow check, `-NAME` turns
    a check off after the others are applied, e.g. `--checks=noub,-division`
  * `upper`, `lower`: array bounds at runtime; a constant index outside the
    array or a constant count that is negative or passes the end of the array
    is a compile error also without the checks, on an unsized array parameter
    when it is negative or passes the longest array the target addresses
  * `frame`: noinline function frame capacity at runtime
  * `division`: division by zero and `MIN / -1`, also of `%`, at runtime; a
    constant `MIN / -1` is a compile error, of `i64` also without the check; a
    constant zero divisor is a compile error also without the check
  * `shift`: shift count outside the type width at runtime, bits shifted out
    by `<<` are discarded; a constant count outside the width is a compile
    error also without the check
  * `overlap`: `array_copy` whose destination starts inside the source at
    runtime, a copy down the array is allowed
  * `stack`: stack capacity at `noinline` calls on `rv32i-qemu` and
    `rv32i-fpga` (`--stack` sets its size, `--memory` the memory of
    `rv32i-fpga`), the other targets run in an operating system that stops a
    program that overflows the stack
  * `overflow`: signed overflow of `+`, `-`, `*` and unary `-` at the width of
    the destination, or of the first operand where there is none (`a + a > 0`),
    at runtime, a constant expression that overflows is rejected at compile
    time, the arithmetic of an explicit conversion such as `i8(a + b)` still
    wraps
  * a failed check prints `panic: NAME` on a line of its own on standard error
    (the uart on the bare-metal targets), with `line` `panic: NAME at FILE:LINE`
    but for `frame overflow` and `stack overflow`, where FILE is the path of
    the file relative to the directory of the main file, e.g. `lib/util.baz`,
    and exits with the code of the check: `bounds`
    255, `frame overflow` 254, `division` 253, `shift` 252, `overlap` 251,
    `stack overflow` 250, `overflow` 249; a failed `sector_read` or
    `sector_write` prints `panic: sd card` and exits with 248; a constant
    `exit` code outside 0 to 255 is rejected, a run-time one is taken modulo
    256, so `exit(-1)` of a variable ends with 255 as a `bounds` panic does
* rejected at compile time with or without `--checks`, since each would give
  undefined behavior or a result that depends on the target or on the order
  of evaluation (all cases: chapter 8 of
  [`etc/docs/README.md`](etc/docs/README.md))
  * a read of a variable or of a result before it is set, e.g. a result
    that is not set on every path
  * an assignment that narrows without a conversion, e.g. `b = w` with `b`
    an `i8` and `w` an `i16`, or a constant that does not fit its
    destination; `b = i8(w)` wraps on purpose
  * a comparison whose right side is wider than its left, e.g. `b < w`, which
    is written `w > b`
  * a `bool` used as an integer or an integer used as a condition
  * a constant index or count outside the array, a constant zero divisor, a
    constant shift count outside the type width and a constant `exit` code
    outside 0 to 255
  * calls and assignments where the value may read the destination under
    another name (aliasing), arguments that may share storage when a
    parameter is `mut`, and an argument or a side of a comparison that a
    call in a later one may write, e.g. `f(a[i], h(i))` or `i == h(i)` with
    `h` writing `i`; evaluation is left to right, an arithmetic operand is
    read at its place: `i + h(i)` adds the `i` from before the call
  * a statement that is never reached, e.g. one after `break`
* keywords: `func`, `noinline`, `mut`, `type`, `dat`, `var`, `let`, `foo`,
  `loop`, `if`, `else`, `continue`, `break`, `return`, `self`, `and`, `or`,
  `not`, `true`, `false`, `include`; the built-in types `i8`, `i16`, `i32`,
  `i64`, `int`, `bool` and `void` and the built-in functions (below) name no
  variable, function or type of the program, a field may have such a name
* operator precedence from lowest to highest: `+ -`, `* / %`, `|`, `&`, `^`,
  `<< >>`; unlike C, bitwise operators and shifts bind tighter than
  arithmetic and `^` binds tighter than `&`: `a * b >> 16` is
  `a * (b >> 16)` and `a & b ^ c` is `a & (b ^ c)`
* `include "lib.baz"` at the top of a file adds the definitions of another file
  where it is, relative to the directory of the including file as the file
  system resolves it (a `..` after a link to a directory is the parent of its
  target), each file once, also when reached through another path or a link
* a source file has `\n` or `\r\n` line ends, a carriage return without a
  line feed and a byte order mark are rejected; strings and comments take
  any other byte, a message shows a control byte, a byte outside a UTF-8
  character or the bytes of a character that is invisible or looks like a
  space (the spaces other than ` `, the braille blank, soft hyphen, zero
  width, variation selector, filler, tag and bidi characters) as `\xNN`; a
  message starts with `FILE:LINE:COLUMN`, the column counts bytes from 1
* built-in functions: `array_copy`, `array_length`, `arrays_equal`, `read`,
  `write`, `sector_read`, `sector_write`, `exit`, `int`, `i8`, `i16`, `i32`,
  `i64`; `array_length`, `read` and `write` give an `int`; `read` serves the
  descriptor 0 and `write` 1 and 2, any other returns -9
* read and write sectors from and to file on `x86_64` and `rv32i`, the file
  (`--sdcard`) must exist, be writable and hold the sector, e.g. made with
  `truncate -s 8M sdcard.img`; a sector is its value modulo 2^32 on every
  target, e.g. -2 is 2^32 - 2, and x86_64 panics on one outside -2^31 to
  2^32 - 1, which a 32 bit register cannot hold
* read and write sectors from and to sd card on fpga hardware using
  `rv32i-fpga`; `rv32i-qemu` has no card and panics; the sectors are those of
  the card itself, not of a file on it, so writing sector 0 of a formatted card
  overwrites its partition table
* on `rv32i-qemu` and `rv32i-fpga` the built-in functions are the only way to a
  device: a program cannot read or write an address, e.g. that of a led, and
  has no interrupts; a `read` waits until a line end, ctrl-d or the count

## Howto

* requirements: `clang++` 23 or later (tested with 23.1), `nasm`, `ld`,
  `llvm-mc`, `ld.lld`, `qemu-riscv32`, `qemu-system-riscv32`, `g++` (C++23)
  for the fpga emulator of `rv32i-fpga`; the tests need `python3`,
  `llvm-objcopy` and `llvm-objdump`, the coverage report `llvm-profdata` and
  `llvm-cov`, the tests of the emulator (`fpga-emulator/qa/test.sh`)
  `script` and `riscv64-elf-g++` with its `objcopy` and `objdump`, the linters
  (`qa/lint/`) `clang-tidy`, `clang-format`, `cppcheck`, `shfmt` and the
  python libclang bindings, the writer of this file (`etc/readme/make.sh`)
  `cloc`; the versions last used are in [`etc/tools.txt`](etc/tools.txt)
* [`./make.sh`](make.sh) compiles the compiler then compiles and runs
  [`prog.baz`](prog.baz), `./make.sh build` only compiles the compiler
* [`./run.sh`](run.sh) `[options] [NAME.baz]` compiles, assembles and runs
  `NAME.baz` (default: `prog.baz`) with
  `--checks=noub,line --report=registers`, the options are passed to `baz`
  after them, a `--checks` replaces the default one; `NAME.baz` is relative
  to the repository root (`run.sh` changes to it first)
  * compiles to `NAME.s` and writes `NAME-without-comments.s`
  * builds and runs depending on `--target`
    * `x86_64` (default): assembles `NAME.o`, links `NAME` with
      [`baz.ld`](baz.ld), which places the variables right after the
      data as the code addresses them (a plain `ld` need not), runs
      natively
    * `rv32i`: assembles `NAME.o`, links `NAME`, runs in qemu user mode;
      `baz` also writes the image `NAME-TARGET.bin`, which
      `run-rv32i-bin-as-elf.sh` runs in qemu user mode
    * `rv32i-qemu`: `baz` writes the image `NAME-TARGET.bin` (`NAME.s` is not
      assembled or linked), runs on the qemu `virt` machine
    * `rv32i-fpga`: `baz` writes the image `NAME-TARGET.bin` (`NAME.s` is not
      assembled or linked), runs on the fpga soft core emulator with a
      temporary sd card of zeros; `./run-rv32i-fpga.sh NAME-rv32i-fpga.bin
      sdcard.img` runs the image with a card that keeps what is written; the
      file must exist, a sector past its end is no panic but ends the emulator
      with `CPU error: N` (see [its readme](fpga-emulator/README.md))
  * ends with `returned: CODE`, the exit code of the program; `run.sh` itself
    exits with 0 when the program was run
  * on `rv32i-qemu` and `rv32i-fpga` the terminal is the uart: what is typed
    is not echoed and ctrl-d ends the input; the end of a pipe or a file does
    not, the program waits for more, so scripted input ends with the byte 4,
    e.g. `printf 'n\nq\n\004' | ./run.sh NAME.baz --target=rv32i-fpga`
  * `./run.sh myprogram.baz --checks=upper,line`
  * `./run.sh myprogram.baz --target=rv32i-qemu --stack=0x20000`
* a first program: `hello.baz` in the repository root with

  ```text
  dat hello = "hello\n"

  func main() {
      write(1, hello)
  }
  ```

  runs with `./run.sh hello.baz`, `./run.sh hello.baz --target=rv32i` and so
  on for each target; the program ends with exit code 0 at the end of `main`
* finding a mistake
  * without `--checks` a wrong index or an overflow goes on silently, `run.sh`
    turns the checks on; `frame overflow` asks for a larger `--vars`, `stack
    overflow` for a larger `--stack`
  * a panic names the line of the failed check, in an inlined function not
    which call failed; `write` does not buffer, so values written before that
    line, e.g. with `print_num` of [`prog.baz`](prog.baz), appear before the
    panic
  * on x86_64 `gdb` steps through the listing, whose comments have the source
    locations and the addresses of the variables; for `panic: bounds at
    NAME.baz:14`:

    ```text
    ./baz --checks=noub,line NAME.baz > NAME.s
    nasm -g -F dwarf -f elf64 NAME.s
    ld -T baz.ld -o NAME NAME.o
    gdb -ex 'break baz_bounds_line_14' -ex run -ex bt NAME
    ```

    `bt` shows the lines of `NAME.s` that the `noinline` calls return to, so
    a function made `noinline` shows which call failed
* a `--vars` and `--stack` that are enough for a program with `noinline`
  functions, along its deepest chain of calls:
  * `--vars`: the variables of `main`, at most the `max body vars size` at the
    end of the listing, then for each call the frame of the function,
    `size.func.NAME` in the listing, rounded up to 4 bytes (8 on x86_64)
  * `--stack` (bare metal): 48 bytes, then for each call 16 bytes and the
    registers it saves, 4 bytes each, rounded up to 16 together;
    `--report=registers` lists the most registers a call of each function
    saves
  * with `--checks=frame,stack` a call that does not fit panics with `frame
    overflow` or `stack overflow`
  * with `--checks=stack` a `--stack` that is no multiple of 4096 costs one
    more instruction per call
* on a tang nano board that has the soft core (see Related),
  [`scripts/fpga-flash.sh`](scripts/fpga-flash.sh) `20k|9k NAME.baz` compiles
  with `--vars=0x20000 --checks=noub,line` and flashes the image, and
  [`scripts/fpga-connect-serial.sh`](scripts/fpga-connect-serial.sh) opens the
  terminal; they need `openFPGALoader` and `picocom`
* `baz` exits with 0 on success and 1 on an error
* [`etc/tutorial.baz`](etc/tutorial.baz) is a tour of the language from the
  easiest to the most difficult concepts
  * generics, type aliases, the zero value `{}`, `let` and `foo arr, count`
    are explained there; inside `foo` the names `e`, `i` and `n` hide outer
    names and cannot be declared at the top of its body, a nested block may
    hide them
* tests: after `./make.sh -O3 build`,
  `qa/coverage/test-coverage.sh --target=x86_64 run` runs the cases of
  [`qa/coverage/cases.sh`](qa/coverage/cases.sh) on one target (also `rv32i`,
  `rv32i-qemu`, `rv32i-fpga`; one run at a time, they share files) and
  `qa/coverage/test-cli.sh` the command line;
  [`qa/coverage/test-all.sh`](qa/coverage/test-all.sh) runs the cases on
  every target and the other suites, except the long far jumps (see its
  header), with a coverage and sanitizer build that replaces `./baz` and
  is many times slower, coverage report in `qa/coverage/report/`
* neovim (lazyvim, see [`etc/nvim/tree-sitter-baz/`](etc/nvim/tree-sitter-baz/))
  with syntax highlighting and lsp (symbols, go to definition, hover,
  references, rename)
* example application [`roome/src/main.baz`](roome/src/main.baz), a text
  adventure that `roome/run.sh` runs on the fpga soft core emulator; type
  `help` for the commands and `go home` to end it
  * after a change `roome/qa/test.sh` runs it on `rv32i-fpga` and `x86_64` with
    the lines of `roome/qa/roome.in` and compares the output with
    `roome/qa/roome.out`, `roome/qa/test.sh update` rewrites the latter
* how the compiler works in [`etc/docs/README.md`](etc/docs/README.md), which
  starts with a guide for a maintainer; the order to read the sources of
  `src/` is in its section 1.1.1
* todo list of planned fixes and features in [`etc/todo.txt`](etc/todo.txt)

## Usage

```text
