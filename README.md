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
usage: ./baz [options] [file]
compiles file (default: prog.baz) to assembly on stdout, rv32i targets also
write a binary image; exits with 0 when compiled, 1 on any error

options:
  --target=MACHINE    x86_64 (default): linux, nasm
                      rv32i: linux, llvm assembler, qemu user mode
                      rv32i-qemu: bare-metal image for the qemu virt machine,
                        fails when code, data, variables and stack exceed its
                        126 MiB
                      rv32i-fpga: bare-metal image for the fpga soft core,
                        stack grows down from the end of the memory (see
                        --memory), fails when code, data, variables and stack
                        do not fit
  --vars=SIZE         variable storage in bytes, decimal or 0x hex, must be a
                      nonzero multiple of 16 below the address space of the
                      target (default: 65536)
  --stack=SIZE        rv32i-qemu and rv32i-fpga stack in bytes, decimal or 0x
                      hex, must be a multiple of 16, at least 48 and at
                      most the memory of the target (default: 65536)
  --memory=SIZE       rv32i-fpga memory in bytes, decimal or 0x hex, must be a
                      nonzero multiple of 4096 at most 4294963200, below the
                      device addresses (default: 8388608), the emulator is built
                      for the default
  --checks=LIST       comma separated checks, replaces earlier --checks
  --report=LIST       comma separated reports after the code, replaces earlier
                      --report
  --bin=FILE          rv32i targets binary image (default: file without
                      extension followed by -MACHINE.bin)
  --sdcard=FILE       x86_64 and rv32i sd card image that 'sector_read' and
                      'sector_write' open at run time, relative to the working
                      directory of the program, it must exist, be writable
                      and hold the sector (default: sdcard.img)
  --nopt              no jump optimizations
  --versions=KEPT     of two versions of the same code keep the smaller,
                      nested choices taking the first ('smaller', default),
                      the smaller also of nested choices ('nested', compile
                      time doubles per level), or for testing 'first' or
                      'last' ('last' also of nested choices, compile time
                      doubles per level)
  --reproduce-source  check that the source written back from the parse
                      matches the input, else write it to diff.baz
  --version           the version of the compiler
  --help, -h          this help

reports:
  registers  how the scratch registers are used: at the busiest point what
             each call frame holds and what a noinline frame would save, over
             the whole program the most one call of each callee holds and the
             most a call of each noinline function saves

checks:
  upper    runtime upper array bounds only, a negative index passes
  lower    runtime lower array bounds, catches negative indexes
  line     report line number on failed bounds, division, shift, overlap or
           overflow check
  frame    runtime noinline function frame capacity
  division runtime division by zero and 'MIN / -1', also of '%'; a constant
           'MIN / -1' is rejected at compile time
  shift    runtime shift count below zero or not below the width of the type
  overlap  runtime 'array_copy' whose destination starts inside the source
  stack    runtime stack capacity at noinline calls on rv32i-qemu and
           rv32i-fpga, the other targets have an operating system that stops
           a program that overflows the stack
  overflow runtime signed overflow of '+', '-', '*' and unary '-', a constant
           expression that overflows is rejected at compile time
  noub     all checks against undefined behavior: upper, lower, frame,
           division, shift, overlap, stack and overflow; a program accepted
           with 'noub' has no undefined behavior, by default none is on;
           arguments, a result and globals that may share storage are
           rejected at compile time always
  -NAME    turns a check off after the others are applied, e.g.
           noub,-division, +NAME is NAME

examples:
  ./baz prog.baz > prog.s
  ./baz --vars=0x40000 --checks=upper prog.baz > prog.s
  ./baz --checks=upper,lower,line,frame prog.baz > prog.s
  ./baz --target=rv32i-qemu --stack=0x20000 prog.baz > prog.s
  ./baz --target=rv32i-fpga --checks=upper,lower prog.baz > prog.s
  ./baz --target=rv32i-fpga --memory=0x100000 prog.baz > prog.s
  ./baz --target=rv32i-qemu --bin=image.bin prog.baz > prog.s
```

## Related

* rv32i soft core fpga implementation running the binary image compiled with
  option `--target=rv32i-fpga`
  * <https://github.com/calint/tang-nano-9k--riscv--cache-psram>
  * <https://github.com/calint/tang-nano-20k--riscv--cache-sdram>

## Source

```text
Language                     files          blank        comment           code
-------------------------------------------------------------------------------
C/C++ Header                    64           9243           8300          26357
C++                              1            229            141            863
-------------------------------------------------------------------------------
SUM:                            65           9472           8441          27220
-------------------------------------------------------------------------------
```

## Reflection

Some thoughts about the transition to AI-assisted development:
[reflection.md](etc/readme/reflection.md)

## Sample

```text
# user types are defined using keyword `type`

# built-in types are `i64`, `i32`, `i16`, `i8` and `bool`, `i64` only on x86_64

# default type `int` is used if omitted: `i64` on x86_64, on rv32i a 32 bit
# type that `i32(...)` converts to `i32`

type point { x, y }

type object { pos point, color i32 }

type world { locations[8] }
# array of default integer type of target platform

type str {
    len i8,
    data i8[127],
    # trailing comma allowed
}

# initial data, placed before the variables whatever the source order

dat   hello = "hello world from baz\n"
dat prompt1 = "enter name:\n"
dat prompt2 = "that is not a name.\n"
dat prompt3 = "hello "
dat     dot = "."
dat      nl = "\n"
dat   colon = ": "
dat    nums = [4]{ 1 } # remaining elements are zeroed
dat    str1 = str{ 3 } # remaining fields are zeroed
dat    str2 = str{ 3, "baz" } # a string initializes an `i8` array

dat greeted = "names greeted: "
dat   names = 0

# default is to inline functions

func assert(ok bool) { if not ok exit(1) }
# `exit` is a built-in function

func print(str i8[]) {
    write(1, str)
    # `write` is a built-in function that operates on file descriptors
    # it has 2 more optional arguments: count and start index
}

func mut point.fooz() {
    self.x = 0b10    # binary value 2
    self.y = 0xb     # hex value 11
}
# functions can act on user types: `func point.fooz()` is called as `p.fooz()`
# a function that writes to `self` is declared as `mut`

func point.sum() res {
    res = self.x + self.y
}
# methods can have a result

func bar(arg mut) {
    if arg == 0 return
    arg = 0xff
}
# default function argument type is `int`
# function arguments are read-only references, `mut` allows writing them

func baz(arg) res {
    res = arg * 2
}
# the result is a reference to the destination, with an optional type
# it is accessed as a variable, in this case `res`

func inv(i i32) res i32 {
    res = ~i
}
# type of the result and arguments can be defined, use `int` for default integer
# type of target platform

func faz(arg mut i32[]) {
    arg[1] = 0xfe
}
# array arguments are declared with the element type followed by `[]`

func foz(arg mut []) {
    arg[1] = 0xfe
}
# array without type specified defaults to target default integer type

func mut str.input() {
    var nbytes = read(0, self.data)
    # `read` is a built-in function that operates on file descriptors
    # it has 2 more optional arguments: count and start index
    self.len = i8(nbytes - 1)
}

func str.print() {
    write(1, self.data, self.len)
}

func greet(name str) {
    print(prompt3)
    name.print()
    print(dot)
    print(nl)
    names = names + 1
}
# data is global, any function can read and assign it

func point.at(x, y) self {
    self.x = x
    self.y = y
}
# a constructor builds its result `self` and must assign every field

func mut point.x(x) {
    self.x = x
}
# types can have methods with same name as fields

func object.at(x, y, color i32) self {
    self.pos = point.at(x, y)
    self.color = color
}

let yes = 1
let no = 0
let maybe = -1
# constants can be declared in any scope and shadow outer declarations, a
# parameter or the result only in a block inside the body of its function

# non-inlined functions are called with the same type and aliasing rules as
# inlined functions
# arguments and the result are references to memory locations
# an array argument gets a body for each array length

func noinline print_num(num) {
    # 19 digits of an i64 plus the sign
    let buf_count = 20

    var buf = i8[buf_count]
    var n = num
    var is_negative = false

    # digits are taken from the negative value because the most negative i64
    # has no positive counterpart
    if n < 0 {
        is_negative = true
    }
    if n > 0 {
        n = -n
    }

    var i = buf_count
    loop {
        i = i - 1
        buf[i] = i8('0' - n % 10)
        n = n / 10
        if n == 0 break
    }

    if is_negative {
        i = i - 1
        buf[i] = '-'
    }

    var write_pos = 0
    loop {
        buf[write_pos] = buf[i]
        write_pos = write_pos + 1
        i = i + 1
        if i == buf_count break
    }

    write(1, buf, write_pos)
}

func noinline factorial(n) res {
    res = 1
    if n <= 1 return

    var m = n - 1
    var partial = factorial(m)
    res = n * partial
}
# a non-inlined function can call itself
# `return` leaves early, the result must be assigned on every path

func main() {
    var answer = 0
    # variables must have initializer
    assert(answer == 0)

    answer = maybe
    assert(answer == -1)

    {
        # a code block opens a new scope
        # constants and variables shadow outer scope
        let maybe = 33
        assert(maybe == 33)
    }

    assert(maybe == -1)

    assert(nums[0] == 1 and nums[3] == 0)
    assert(str2.len == 3 and str2.data[2] == 'z')

    var a = 7
    assert(a & 3 == 3)
    assert(a | 8 == 15)
    assert(a ^ 1 == 6)
    assert(a << 2 == 28)
    assert(-a >> 1 == -4)
    # bitwise and, or, xor and shifts, `>>` keeps the sign

    assert(a + a << 1 == 21)
    assert((a + a) << 1 == 28)
    # unlike c, bitwise operations and shifts bind tighter than arithmetic
    # precedence from lowest to highest: `+ -`, `* / %`, `|`, `&`, `^`,
    # `<< >>`

    assert(a != 0 and (a >= 7 or a < 0))
    # `and`, `or` and `not` stop evaluating as soon as the result is known

    var small = i8(100)
    small = i8(small + small)
    assert(small == -56)
    # `i8(100)` gives the variable type `i8`, the arithmetic of a conversion
    # wraps at its width

    var wide = int(i16(small))
    assert(wide == -56)
    # `int(x)` converts to the default type

#   small = wide
#   compile time error because the value might not fit, narrowing must be
#   acknowledged with a conversion

    var letter = '\x41'
    assert(letter == 'A')
    # a character literal is a byte value, escapes `\n` and `\x41` are supported

    var arr = i32[4]

    var ix = 1
    arr[ix] = 2
    arr[ix + 1] = arr[ix]
    assert(arr[1] == 2)
    assert(arr[2] == 2)

    array_copy(arr[2], arr, 2)
    assert(arr[0] == 2)
    # `array_copy` is a built-in function: copy from, to, number of elements

    var arr1 = i32[8]
    array_copy(arr, arr1, 4)
    var eq = arrays_equal(arr[1], arr1[1], 3)
    # type `bool` is built-in and deduced from expression type
    # `arrays_equal` is a built-in function comparing source and destination
    assert(eq)

    arr1[2] = -1
    assert(not arrays_equal(arr, arr1, 4))

    var arr4 = arr
    assert(arr == arr4)
    # initializing from an array copies it, `==` compares same size arrays

#   arr[ix] = ~inv(arr[ix - 1])
#   rejected because the result and the argument may share storage

    ix = 3
    var tmp = ~inv(arr[ix - 1])
    arr[ix] = tmp
    assert(arr[ix] == 2)

    faz(arr)
    assert(arr[1] == 0xfe)

    var arr3 = []{ 3, 5 }
    foo arr3 {
        e = e + i + n
    }
    assert(arr3[0] == 3 + 0 + 2)
    assert(arr3[1] == 5 + 1 + 2)
    # `foo` is a language construct that iterates over an array injecting:
    #   `e`: current element
    #   `i`: index starting at 0
    #   `n`: constant array size

    var p = point

    p.fooz()
    # call on user type method

    assert(p.x == 2)
    assert(p.y == 0xb)

    var q = p
    # user type initializer may be an expression

    assert(p == q)
    # `==` and `!=` compare the bytes of user types and of same size arrays,
    # the padding between fields is zero so equal values compare equal

    q.x = 3
    assert(p != q)

    var i = 0
    bar(i)
    assert(i == 0)

    i = 1
    bar(i)
    assert(i == 0xff)

    var j = 1
    var k = baz(j)
    assert(k == 2)

    k = baz(1)
    assert(k == 2)

    var five = 5
    var f = factorial(five)
    assert(f == 120)

    var p0 = point{baz(3), 0}
    assert(p0.x == 6)

    var pt = point.at(-1, -2)
    # a constructor builds its result `self` in the destination
    # `pt` has the type of the constructor

    assert(pt.x == -1)
    assert(pt.y == -2)

    pt.x(2)
    assert(pt.x == 2)
    assert(pt.sum() == 0)

    var x = 1
    var y = 2

    var o1 = object{{x * 10, y}, 0xff0000}
    assert(o1.pos.x == 10)
    assert(o1.pos.y == 2)
    assert(o1.color == 0xff0000)

    var p1 = point{-x, -y}
    o1.pos = p1
    assert(o1.pos.x == -1)
    assert(o1.pos.y == -2)

    var o2 = o1
    assert(o2.pos.x == -1)
    assert(o2.pos.y == -2)
    assert(o2.color == 0xff0000)

    o2.pos = {x, y}
    assert(o2.pos.x == 1)
    o2.pos = {y, x}
    assert(o2.pos.x == 2)
    # an assigned literal takes its type from the destination and names none

#   o2.pos = {o2.pos.y, o2.pos.x}
#   compile time error because `o2.pos.x` is read after the first field
#   overwrote it

    var o3 = object[2]
    o3[0].pos.y = 73

    assert(o3[0].pos.y == 73)
    o3[1] = object.at(2, 74, 0xffffff)
    assert(o3[1].pos.y == 74)

    o3[1].pos.fooz()
    assert(o3[1].pos.sum() == 13)
    # methods can be called on fields and array elements

    var worlds = world[8]
    worlds[1].locations[1] = 0xffee
    assert(worlds[1].locations[1] == 0xffee)

    array_copy(
        worlds[1].locations,
        worlds[0].locations,
        array_length(worlds[0].locations)
    )
    # `array_length` is built-in

    assert(worlds[0].locations[1] == 0xffee)
    assert(arrays_equal(
             worlds[0].locations,
             worlds[1].locations,
             array_length(worlds[0].locations)
          ))

    var arr2 = []{ -1, 2 }
    assert(array_length(arr2) == 2)
    assert(arr2[0] == -1)
    assert(arr2[1] == 2)

    var counter = 0
    var nm = str
    print(hello)
    loop {
        counter = counter + 1
        print_num(counter)
        print(colon)
        print(prompt1)
        nm.input()
        # ctrl-d reads no bytes and gives -1
        if nm.len <= 0 {
            break
        } else if nm.len <= 4 {
            print(prompt2)
            continue
        } else {
            greet(nm)
        }
    }

    print(greeted)
    print_num(names)
    print(nl)

    var bye = "bye from baz\n"
    write(1, bye, 3)
    write(1, bye, 1, array_length(bye) - 1)
    # a string initializes an `i8` array of its size
    # writes 3 elements, then 1 element from the last index
}

```

## Generates

```nasm
default rel
section .text
bits 64
global _start
_start:
mov rbp, strict qword vars
main:
    mov qword [rbp], 0
    cmp.191.12:
    cmp qword [rbp], 0
    sete r15b
    bool.191.12.end:
    func.assert..191.5:
        if.39.24.191.5:
        cmp.39.27.191.5:
        je if.39.24.191.5.end
        if.39.24.191.5.code:
            mov rdi, 1
            jmp baz_exit
        if.39.24.191.5.end:
    func.assert..191.5.end:
    mov qword [rbp], -1
    cmp.194.12:
    cmp qword [rbp], -1
    sete r15b
    bool.194.12.end:
    func.assert..194.5:
        if.39.24.194.5:
        cmp.39.27.194.5:
        je if.39.24.194.5.end
        if.39.24.194.5.code:
            mov rdi, 1
            jmp baz_exit
        if.39.24.194.5.end:
    func.assert..194.5.end:
        func.assert..200.9:
            if.39.24.200.9:
            cmp.39.27.200.9:
            if.39.24.200.9.end:
        func.assert..200.9.end:
    func.assert..203.5:
        if.39.24.203.5:
        cmp.39.27.203.5:
        if.39.24.203.5.end:
    func.assert..203.5.end:
    cmp.205.12:
    cmp qword [rbp - 320], 1
    sete r15b
    jne bool.205.12.end
    cmp.205.29:
    cmp qword [rbp - 296], 0
    sete r15b
    bool.205.12.end:
    func.assert..205.5:
        if.39.24.205.5:
        cmp.39.27.205.5:
        test r15b, r15b
        jne if.39.24.205.5.end
        if.39.24.205.5.code:
            mov rdi, 1
            jmp baz_exit
        if.39.24.205.5.end:
    func.assert..205.5.end:
    cmp.206.12:
    cmp byte [rbp - 160], 3
    sete r15b
    jne bool.206.12.end
    cmp.206.30:
    cmp byte [rbp - 157], 122
    sete r15b
    bool.206.12.end:
    func.assert..206.5:
        if.39.24.206.5:
        cmp.39.27.206.5:
        test r15b, r15b
        jne if.39.24.206.5.end
        if.39.24.206.5.code:
            mov rdi, 1
            jmp baz_exit
        if.39.24.206.5.end:
    func.assert..206.5.end:
    mov qword [rbp + 8], 7
    cmp.209.12:
        mov r14, qword [rbp + 8]
        and r14, 3
    cmp r14, 3
    sete r15b
    bool.209.12.end:
    func.assert..209.5:
        if.39.24.209.5:
        cmp.39.27.209.5:
        je if.39.24.209.5.end
        if.39.24.209.5.code:
            mov rdi, 1
            jmp baz_exit
        if.39.24.209.5.end:
    func.assert..209.5.end:
    cmp.210.12:
        mov r14, qword [rbp + 8]
        or r14, 8
    cmp r14, 15
    sete r15b
    bool.210.12.end:
    func.assert..210.5:
        if.39.24.210.5:
        cmp.39.27.210.5:
        je if.39.24.210.5.end
        if.39.24.210.5.code:
            mov rdi, 1
            jmp baz_exit
        if.39.24.210.5.end:
    func.assert..210.5.end:
    cmp.211.12:
        mov r14, qword [rbp + 8]
        xor r14, 1
    cmp r14, 6
    sete r15b
    bool.211.12.end:
    func.assert..211.5:
        if.39.24.211.5:
        cmp.39.27.211.5:
        je if.39.24.211.5.end
        if.39.24.211.5.code:
            mov rdi, 1
            jmp baz_exit
        if.39.24.211.5.end:
    func.assert..211.5.end:
    cmp.212.12:
        mov r14, qword [rbp + 8]
        sal r14, 2
    cmp r14, 28
    sete r15b
    bool.212.12.end:
    func.assert..212.5:
        if.39.24.212.5:
        cmp.39.27.212.5:
        je if.39.24.212.5.end
        if.39.24.212.5.code:
            mov rdi, 1
            jmp baz_exit
        if.39.24.212.5.end:
    func.assert..212.5.end:
    cmp.213.12:
        mov r14, qword [rbp + 8]
        neg r14
        jo baz_overflow_line_213
        sar r14, 1
    cmp r14, -4
    sete r15b
    bool.213.12.end:
    func.assert..213.5:
        if.39.24.213.5:
        cmp.39.27.213.5:
        je if.39.24.213.5.end
        if.39.24.213.5.code:
            mov rdi, 1
            jmp baz_exit
        if.39.24.213.5.end:
    func.assert..213.5.end:
    cmp.216.12:
        mov r14, qword [rbp + 8]
        mov r13, qword [rbp + 8]
        sal r13, 1
        add r14, r13
        jo baz_overflow_line_216
    cmp r14, 21
    sete r15b
    bool.216.12.end:
    func.assert..216.5:
        if.39.24.216.5:
        cmp.39.27.216.5:
        je if.39.24.216.5.end
        if.39.24.216.5.code:
            mov rdi, 1
            jmp baz_exit
        if.39.24.216.5.end:
    func.assert..216.5.end:
    cmp.217.12:
        mov r14, qword [rbp + 8]
        add r14, qword [rbp + 8]
        jo baz_overflow_line_217
        sal r14, 1
    cmp r14, 28
    sete r15b
    bool.217.12.end:
    func.assert..217.5:
        if.39.24.217.5:
        cmp.39.27.217.5:
        je if.39.24.217.5.end
        if.39.24.217.5.code:
            mov rdi, 1
            jmp baz_exit
        if.39.24.217.5.end:
    func.assert..217.5.end:
    cmp.222.12:
    cmp qword [rbp + 8], 0
    setne r15b
    je bool.222.12.end
    cmp.222.23:
    cmp.222.24:
    cmp qword [rbp + 8], 7
    setge r15b
    jge bool.222.12.end
    cmp.222.34:
    cmp qword [rbp + 8], 0
    setl r15b
    bool.222.12.end:
    func.assert..222.5:
        if.39.24.222.5:
        cmp.39.27.222.5:
        test r15b, r15b
        jne if.39.24.222.5.end
        if.39.24.222.5.code:
            mov rdi, 1
            jmp baz_exit
        if.39.24.222.5.end:
    func.assert..222.5.end:
    mov byte [rbp + 16], 100
    mov r15b, byte [rbp + 16]
    add r15b, byte [rbp + 16]
    mov byte [rbp + 16], r15b
    cmp.227.12:
    cmp byte [rbp + 16], -56
    sete r15b
    bool.227.12.end:
    func.assert..227.5:
        if.39.24.227.5:
        cmp.39.27.227.5:
        je if.39.24.227.5.end
        if.39.24.227.5.code:
            mov rdi, 1
            jmp baz_exit
        if.39.24.227.5.end:
    func.assert..227.5.end:
    movsx r15w, byte [rbp + 16]
    movsx r15, r15w
    mov qword [rbp + 24], r15
    cmp.232.12:
    cmp qword [rbp + 24], -56
    sete r15b
    bool.232.12.end:
    func.assert..232.5:
        if.39.24.232.5:
        cmp.39.27.232.5:
        je if.39.24.232.5.end
        if.39.24.232.5.code:
            mov rdi, 1
            jmp baz_exit
        if.39.24.232.5.end:
    func.assert..232.5.end:
    mov qword [rbp + 32], 65
    cmp.240.12:
    cmp qword [rbp + 32], 65
    sete r15b
    bool.240.12.end:
    func.assert..240.5:
        if.39.24.240.5:
        cmp.39.27.240.5:
        je if.39.24.240.5.end
        if.39.24.240.5.code:
            mov rdi, 1
            jmp baz_exit
        if.39.24.240.5.end:
    func.assert..240.5.end:
    mov qword [rbp + 40], 0
    mov qword [rbp + 48], 0
    mov qword [rbp + 56], 1
    mov r15, qword [rbp + 56]
    cmp r15, 4
    jae baz_bounds_line_246
    mov dword [rbp + r15 * 4 + 40], 2
    mov r15, qword [rbp + 56]
    inc r15
    jo baz_overflow_line_247
    cmp r15, 4
    jae baz_bounds_line_247
    mov r14, qword [rbp + 56]
    cmp r14, 4
    jae baz_bounds_line_247
    mov r14d, dword [rbp + r14 * 4 + 40]
    mov dword [rbp + r15 * 4 + 40], r14d
    cmp.248.12:
    cmp dword [rbp + 44], 2
    sete r15b
    bool.248.12.end:
    func.assert..248.5:
        if.39.24.248.5:
        cmp.39.27.248.5:
        je if.39.24.248.5.end
        if.39.24.248.5.code:
            mov rdi, 1
            jmp baz_exit
        if.39.24.248.5.end:
    func.assert..248.5.end:
    cmp.249.12:
    cmp dword [rbp + 48], 2
    sete r15b
    bool.249.12.end:
    func.assert..249.5:
        if.39.24.249.5:
        cmp.39.27.249.5:
        je if.39.24.249.5.end
        if.39.24.249.5.code:
            mov rdi, 1
            jmp baz_exit
        if.39.24.249.5.end:
    func.assert..249.5.end:
    mov r15, qword [rbp + 48]
    mov qword [rbp + 40], r15
    cmp.252.12:
    cmp dword [rbp + 40], 2
    sete r15b
    bool.252.12.end:
    func.assert..252.5:
        if.39.24.252.5:
        cmp.39.27.252.5:
        je if.39.24.252.5.end
        if.39.24.252.5.code:
            mov rdi, 1
            jmp baz_exit
        if.39.24.252.5.end:
    func.assert..252.5.end:
    mov qword [rbp + 64], 0
    mov qword [rbp + 72], 0
    mov qword [rbp + 80], 0
    mov qword [rbp + 88], 0
    mov r15, qword [rbp + 40]
    mov qword [rbp + 64], r15
    mov r15, qword [rbp + 48]
    mov qword [rbp + 72], r15
    lea rsi, [rbp + 44]
    lea rdi, [rbp + 68]
    cmpsq
    jne .Lbaz_equal.0
    cmpsd
    .Lbaz_equal.0:
    sete byte [rbp + 96]
    func.assert..260.5:
        if.39.24.260.5:
        cmp.39.27.260.5:
        je if.39.24.260.5.end
        if.39.24.260.5.code:
            mov rdi, 1
            jmp baz_exit
        if.39.24.260.5.end:
    func.assert..260.5.end:
    mov dword [rbp + 72], -1
    cmp.263.12:
        lea rsi, [rbp + 40]
        lea rdi, [rbp + 64]
        cmpsq
        jne .Lbaz_equal.1
        cmpsq
        .Lbaz_equal.1:
        sete r15b
    test r15b, r15b
    sete r15b
    bool.263.12.end:
    func.assert..263.5:
        if.39.24.263.5:
        cmp.39.27.263.5:
        je if.39.24.263.5.end
        if.39.24.263.5.code:
            mov rdi, 1
            jmp baz_exit
        if.39.24.263.5.end:
    func.assert..263.5.end:
    mov r15, qword [rbp + 40]
    mov qword [rbp + 100], r15
    mov r15, qword [rbp + 48]
    mov qword [rbp + 108], r15
    cmp.266.12:
        lea rsi, [rbp + 40]
        lea rdi, [rbp + 100]
        cmpsq
        jne .Lbaz_equal.2
        cmpsq
        .Lbaz_equal.2:
        sete r15b
    bool.266.12.end:
    func.assert..266.5:
        if.39.24.266.5:
        cmp.39.27.266.5:
        je if.39.24.266.5.end
        if.39.24.266.5.code:
            mov rdi, 1
            jmp baz_exit
        if.39.24.266.5.end:
    func.assert..266.5.end:
    mov qword [rbp + 56], 3
    mov r15, qword [rbp + 56]
    dec r15
    jo baz_overflow_line_273
    cmp r15, 4
    jae baz_bounds_line_273
    func.inv..273.16:
        mov r14d, dword [rbp + r15 * 4 + 40]
        mov dword [rbp + 116], r14d
        not dword [rbp + 116]
    func.inv..273.16.end:
    not dword [rbp + 116]
    mov r15, qword [rbp + 56]
    cmp r15, 4
    jae baz_bounds_line_274
    mov r14d, dword [rbp + 116]
    mov dword [rbp + r15 * 4 + 40], r14d
    cmp.275.12:
    mov r14, qword [rbp + 56]
    cmp r14, 4
    jae baz_bounds_line_275
    cmp dword [rbp + r14 * 4 + 40], 2
    sete r15b
    bool.275.12.end:
    func.assert..275.5:
        if.39.24.275.5:
        cmp.39.27.275.5:
        je if.39.24.275.5.end
        if.39.24.275.5.code:
            mov rdi, 1
            jmp baz_exit
        if.39.24.275.5.end:
    func.assert..275.5.end:
    func.faz..277.5:
        mov dword [rbp + 44], 254
    func.faz..277.5.end:
    cmp.278.12:
    cmp dword [rbp + 44], 254
    sete r15b
    bool.278.12.end:
    func.assert..278.5:
        if.39.24.278.5:
        cmp.39.27.278.5:
        je if.39.24.278.5.end
        if.39.24.278.5.code:
            mov rdi, 1
            jmp baz_exit
        if.39.24.278.5.end:
    func.assert..278.5.end:
    mov qword [rbp + 120], 3
    mov qword [rbp + 128], 5
    lea r15, [rbp + 120]
    xor r14d, r14d
    foo.281.5:
        add qword [r15], r14
        jo baz_overflow_line_282
        add qword [r15], 2
        jo baz_overflow_line_282
        foo.281.5.continue:
            add r15, 8
            inc r14
            cmp r14, 2
            jne foo.281.5
    foo.281.5.end:
    cmp.284.12:
    cmp qword [rbp + 120], 5
    sete r15b
    bool.284.12.end:
    func.assert..284.5:
        if.39.24.284.5:
        cmp.39.27.284.5:
        je if.39.24.284.5.end
        if.39.24.284.5.code:
            mov rdi, 1
            jmp baz_exit
        if.39.24.284.5.end:
    func.assert..284.5.end:
    cmp.285.12:
    cmp qword [rbp + 128], 8
    sete r15b
    bool.285.12.end:
    func.assert..285.5:
        if.39.24.285.5:
        cmp.39.27.285.5:
        je if.39.24.285.5.end
        if.39.24.285.5.code:
            mov rdi, 1
            jmp baz_exit
        if.39.24.285.5.end:
    func.assert..285.5.end:
    mov qword [rbp + 136], 0
    mov qword [rbp + 144], 0
    func.point.fooz..293.7:
        mov qword [rbp + 136], 2
        mov qword [rbp + 144], 11
    func.point.fooz..293.7.end:
    cmp.296.12:
    cmp qword [rbp + 136], 2
    sete r15b
    bool.296.12.end:
    func.assert..296.5:
        if.39.24.296.5:
        cmp.39.27.296.5:
        je if.39.24.296.5.end
        if.39.24.296.5.code:
            mov rdi, 1
            jmp baz_exit
        if.39.24.296.5.end:
    func.assert..296.5.end:
    cmp.297.12:
    cmp qword [rbp + 144], 11
    sete r15b
    bool.297.12.end:
    func.assert..297.5:
        if.39.24.297.5:
        cmp.39.27.297.5:
        je if.39.24.297.5.end
        if.39.24.297.5.code:
            mov rdi, 1
            jmp baz_exit
        if.39.24.297.5.end:
    func.assert..297.5.end:
    mov r15, qword [rbp + 136]
    mov qword [rbp + 152], r15
    mov r15, qword [rbp + 144]
    mov qword [rbp + 160], r15
    cmp.302.12:
        lea rsi, [rbp + 136]
        lea rdi, [rbp + 152]
        cmpsq
        jne .Lbaz_equal.3
        cmpsq
        .Lbaz_equal.3:
        sete r15b
    bool.302.12.end:
    func.assert..302.5:
        if.39.24.302.5:
        cmp.39.27.302.5:
        je if.39.24.302.5.end
        if.39.24.302.5.code:
            mov rdi, 1
            jmp baz_exit
        if.39.24.302.5.end:
    func.assert..302.5.end:
    mov qword [rbp + 152], 3
    cmp.307.12:
        lea rsi, [rbp + 136]
        lea rdi, [rbp + 152]
        cmpsq
        jne .Lbaz_equal.4
        cmpsq
        .Lbaz_equal.4:
        setne r15b
    bool.307.12.end:
    func.assert..307.5:
        if.39.24.307.5:
        cmp.39.27.307.5:
        jne if.39.24.307.5.end
        if.39.24.307.5.code:
            mov rdi, 1
            jmp baz_exit
        if.39.24.307.5.end:
    func.assert..307.5.end:
    mov qword [rbp + 168], 0
    func.bar..310.5:
        if.61.5.310.5:
        cmp.61.8.310.5:
        cmp qword [rbp + 168], 0
        je func.bar..310.5.end
        if.61.5.310.5.code:
        if.61.5.310.5.end:
        mov qword [rbp + 168], 255
    func.bar..310.5.end:
    cmp.311.12:
    cmp qword [rbp + 168], 0
    sete r15b
    bool.311.12.end:
    func.assert..311.5:
        if.39.24.311.5:
        cmp.39.27.311.5:
        je if.39.24.311.5.end
        if.39.24.311.5.code:
            mov rdi, 1
            jmp baz_exit
        if.39.24.311.5.end:
    func.assert..311.5.end:
    mov qword [rbp + 168], 1
    func.bar..314.5:
        if.61.5.314.5:
        cmp.61.8.314.5:
        cmp qword [rbp + 168], 0
        je func.bar..314.5.end
        if.61.5.314.5.code:
        if.61.5.314.5.end:
        mov qword [rbp + 168], 255
    func.bar..314.5.end:
    cmp.315.12:
    cmp qword [rbp + 168], 255
    sete r15b
    bool.315.12.end:
    func.assert..315.5:
        if.39.24.315.5:
        cmp.39.27.315.5:
        je if.39.24.315.5.end
        if.39.24.315.5.code:
            mov rdi, 1
            jmp baz_exit
        if.39.24.315.5.end:
    func.assert..315.5.end:
    mov qword [rbp + 176], 1
    func.baz..318.13:
        mov r15, qword [rbp + 176]
        imul r15, 2
        jo baz_overflow_line_68
        mov qword [rbp + 184], r15
    func.baz..318.13.end:
    cmp.319.12:
    cmp qword [rbp + 184], 2
    sete r15b
    bool.319.12.end:
    func.assert..319.5:
        if.39.24.319.5:
        cmp.39.27.319.5:
        je if.39.24.319.5.end
        if.39.24.319.5.code:
            mov rdi, 1
            jmp baz_exit
        if.39.24.319.5.end:
    func.assert..319.5.end:
    func.baz..321.9:
        mov qword [rbp + 184], 2
    func.baz..321.9.end:
    cmp.322.12:
    cmp qword [rbp + 184], 2
    sete r15b
    bool.322.12.end:
    func.assert..322.5:
        if.39.24.322.5:
        cmp.39.27.322.5:
        je if.39.24.322.5.end
        if.39.24.322.5.code:
            mov rdi, 1
            jmp baz_exit
        if.39.24.322.5.end:
    func.assert..322.5.end:
    mov qword [rbp + 192], 5
    mov r15, strict qword vars.end - size.func.factorial - 208
    cmp r15, rbp
    jl baz_frame_overflow
    lea r15, [rbp + 200]
    mov qword [rbp + 208], r15
    lea r15, [rbp + 192]
    mov qword [rbp + 216], r15
    lea rbx, [rbp + 208]
    call func.factorial
    cmp.326.12:
    cmp qword [rbp + 200], 120
    sete r15b
    bool.326.12.end:
    func.assert..326.5:
        if.39.24.326.5:
        cmp.39.27.326.5:
        je if.39.24.326.5.end
        if.39.24.326.5.code:
            mov rdi, 1
            jmp baz_exit
        if.39.24.326.5.end:
    func.assert..326.5.end:
    func.baz..328.20:
        mov qword [rbp + 208], 6
    func.baz..328.20.end:
    mov qword [rbp + 216], 0
    cmp.329.12:
    cmp qword [rbp + 208], 6
    sete r15b
    bool.329.12.end:
    func.assert..329.5:
        if.39.24.329.5:
        cmp.39.27.329.5:
        je if.39.24.329.5.end
        if.39.24.329.5.code:
            mov rdi, 1
            jmp baz_exit
        if.39.24.329.5.end:
    func.assert..329.5.end:
    func.point.at..331.14:
        mov qword [rbp + 224], -1
        mov qword [rbp + 232], -2
    func.point.at..331.14.end:
    cmp.335.12:
    cmp qword [rbp + 224], -1
    sete r15b
    bool.335.12.end:
    func.assert..335.5:
        if.39.24.335.5:
        cmp.39.27.335.5:
        je if.39.24.335.5.end
        if.39.24.335.5.code:
            mov rdi, 1
            jmp baz_exit
        if.39.24.335.5.end:
    func.assert..335.5.end:
    cmp.336.12:
    cmp qword [rbp + 232], -2
    sete r15b
    bool.336.12.end:
    func.assert..336.5:
        if.39.24.336.5:
        cmp.39.27.336.5:
        je if.39.24.336.5.end
        if.39.24.336.5.code:
            mov rdi, 1
            jmp baz_exit
        if.39.24.336.5.end:
    func.assert..336.5.end:
    func.point.x..338.8:
        mov qword [rbp + 224], 2
    func.point.x..338.8.end:
    cmp.339.12:
    cmp qword [rbp + 224], 2
    sete r15b
    bool.339.12.end:
    func.assert..339.5:
        if.39.24.339.5:
        cmp.39.27.339.5:
        je if.39.24.339.5.end
        if.39.24.339.5.code:
            mov rdi, 1
            jmp baz_exit
        if.39.24.339.5.end:
    func.assert..339.5.end:
    cmp.340.12:
        func.point.sum..340.15:
            mov r14, qword [rbp + 224]
            add r14, qword [rbp + 232]
            jo baz_overflow_line_56
        func.point.sum..340.15.end:
    test r14, r14
    sete r15b
    bool.340.12.end:
    func.assert..340.5:
        if.39.24.340.5:
        cmp.39.27.340.5:
        je if.39.24.340.5.end
        if.39.24.340.5.code:
            mov rdi, 1
            jmp baz_exit
        if.39.24.340.5.end:
    func.assert..340.5.end:
    mov qword [rbp + 240], 1
    mov qword [rbp + 248], 2
    mov r15, qword [rbp + 240]
    imul r15, 10
    jo baz_overflow_line_345
    mov qword [rbp + 256], r15
    mov r15, qword [rbp + 248]
    mov qword [rbp + 264], r15
    mov dword [rbp + 272], 16711680
    mov dword [rbp + 276], 0
    cmp.346.12:
    cmp qword [rbp + 256], 10
    sete r15b
    bool.346.12.end:
    func.assert..346.5:
        if.39.24.346.5:
        cmp.39.27.346.5:
        je if.39.24.346.5.end
        if.39.24.346.5.code:
            mov rdi, 1
            jmp baz_exit
        if.39.24.346.5.end:
    func.assert..346.5.end:
    cmp.347.12:
    cmp qword [rbp + 264], 2
    sete r15b
    bool.347.12.end:
    func.assert..347.5:
        if.39.24.347.5:
        cmp.39.27.347.5:
        je if.39.24.347.5.end
        if.39.24.347.5.code:
            mov rdi, 1
            jmp baz_exit
        if.39.24.347.5.end:
    func.assert..347.5.end:
    cmp.348.12:
    cmp dword [rbp + 272], 16711680
    sete r15b
    bool.348.12.end:
    func.assert..348.5:
        if.39.24.348.5:
        cmp.39.27.348.5:
        je if.39.24.348.5.end
        if.39.24.348.5.code:
            mov rdi, 1
            jmp baz_exit
        if.39.24.348.5.end:
    func.assert..348.5.end:
    mov r15, qword [rbp + 240]
    mov qword [rbp + 280], r15
    neg qword [rbp + 280]
    jo baz_overflow_line_350
    mov r15, qword [rbp + 248]
    mov qword [rbp + 288], r15
    neg qword [rbp + 288]
    jo baz_overflow_line_350
    mov r15, qword [rbp + 280]
    mov qword [rbp + 256], r15
    mov r15, qword [rbp + 288]
    mov qword [rbp + 264], r15
    cmp.352.12:
    cmp qword [rbp + 256], -1
    sete r15b
    bool.352.12.end:
    func.assert..352.5:
        if.39.24.352.5:
        cmp.39.27.352.5:
        je if.39.24.352.5.end
        if.39.24.352.5.code:
            mov rdi, 1
            jmp baz_exit
        if.39.24.352.5.end:
    func.assert..352.5.end:
    cmp.353.12:
    cmp qword [rbp + 264], -2
    sete r15b
    bool.353.12.end:
    func.assert..353.5:
        if.39.24.353.5:
        cmp.39.27.353.5:
        je if.39.24.353.5.end
        if.39.24.353.5.code:
            mov rdi, 1
            jmp baz_exit
        if.39.24.353.5.end:
    func.assert..353.5.end:
    lea rsi, [rbp + 256]
    lea rdi, [rbp + 296]
    mov rcx, 24
    rep movsb
    cmp.356.12:
    cmp qword [rbp + 296], -1
    sete r15b
    bool.356.12.end:
    func.assert..356.5:
        if.39.24.356.5:
        cmp.39.27.356.5:
        je if.39.24.356.5.end
        if.39.24.356.5.code:
            mov rdi, 1
            jmp baz_exit
        if.39.24.356.5.end:
    func.assert..356.5.end:
    cmp.357.12:
    cmp qword [rbp + 304], -2
    sete r15b
    bool.357.12.end:
    func.assert..357.5:
        if.39.24.357.5:
        cmp.39.27.357.5:
        je if.39.24.357.5.end
        if.39.24.357.5.code:
            mov rdi, 1
            jmp baz_exit
        if.39.24.357.5.end:
    func.assert..357.5.end:
    cmp.358.12:
    cmp dword [rbp + 312], 16711680
    sete r15b
    bool.358.12.end:
    func.assert..358.5:
        if.39.24.358.5:
        cmp.39.27.358.5:
        je if.39.24.358.5.end
        if.39.24.358.5.code:
            mov rdi, 1
            jmp baz_exit
        if.39.24.358.5.end:
    func.assert..358.5.end:
    mov r15, qword [rbp + 240]
    mov qword [rbp + 296], r15
    mov r15, qword [rbp + 248]
    mov qword [rbp + 304], r15
    cmp.361.12:
    cmp qword [rbp + 296], 1
    sete r15b
    bool.361.12.end:
    func.assert..361.5:
        if.39.24.361.5:
        cmp.39.27.361.5:
        je if.39.24.361.5.end
        if.39.24.361.5.code:
            mov rdi, 1
            jmp baz_exit
        if.39.24.361.5.end:
    func.assert..361.5.end:
    mov r15, qword [rbp + 248]
    mov qword [rbp + 296], r15
    mov r15, qword [rbp + 240]
    mov qword [rbp + 304], r15
    cmp.363.12:
    cmp qword [rbp + 296], 2
    sete r15b
    bool.363.12.end:
    func.assert..363.5:
        if.39.24.363.5:
        cmp.39.27.363.5:
        je if.39.24.363.5.end
        if.39.24.363.5.code:
            mov rdi, 1
            jmp baz_exit
        if.39.24.363.5.end:
    func.assert..363.5.end:
    xor al, al
    lea rdi, [rbp + 320]
    mov rcx, 48
    rep stosb
    mov qword [rbp + 328], 73
    cmp.373.12:
    cmp qword [rbp + 328], 73
    sete r15b
    bool.373.12.end:
    func.assert..373.5:
        if.39.24.373.5:
        cmp.39.27.373.5:
        je if.39.24.373.5.end
        if.39.24.373.5.code:
            mov rdi, 1
            jmp baz_exit
        if.39.24.373.5.end:
    func.assert..373.5.end:
    mov dword [rbp + 364], 0
    func.object.at..374.13:
        func.point.at..121.16.374.13:
            mov qword [rbp + 344], 2
            mov qword [rbp + 352], 74
        func.point.at..121.16.374.13.end:
        mov dword [rbp + 360], 16777215
    func.object.at..374.13.end:
    cmp.375.12:
    cmp qword [rbp + 352], 74
    sete r15b
    bool.375.12.end:
    func.assert..375.5:
        if.39.24.375.5:
        cmp.39.27.375.5:
        je if.39.24.375.5.end
        if.39.24.375.5.code:
            mov rdi, 1
            jmp baz_exit
        if.39.24.375.5.end:
    func.assert..375.5.end:
    func.point.fooz..377.15:
        mov qword [rbp + 344], 2
        mov qword [rbp + 352], 11
    func.point.fooz..377.15.end:
    cmp.378.12:
        func.point.sum..378.22:
            mov r14, qword [rbp + 344]
            add r14, qword [rbp + 352]
            jo baz_overflow_line_56
        func.point.sum..378.22.end:
    cmp r14, 13
    sete r15b
    bool.378.12.end:
    func.assert..378.5:
        if.39.24.378.5:
        cmp.39.27.378.5:
        je if.39.24.378.5.end
        if.39.24.378.5.code:
            mov rdi, 1
            jmp baz_exit
        if.39.24.378.5.end:
    func.assert..378.5.end:
    xor al, al
    lea rdi, [rbp + 368]
    mov rcx, 512
    rep stosb
    mov qword [rbp + 440], 65518
    cmp.383.12:
    cmp qword [rbp + 440], 65518
    sete r15b
    bool.383.12.end:
    func.assert..383.5:
        if.39.24.383.5:
        cmp.39.27.383.5:
        je if.39.24.383.5.end
        if.39.24.383.5.code:
            mov rdi, 1
            jmp baz_exit
        if.39.24.383.5.end:
    func.assert..383.5.end:
    lea rsi, [rbp + 432]
    lea rdi, [rbp + 368]
    mov rcx, 64
    rep movsb
    cmp.392.12:
    cmp qword [rbp + 376], 65518
    sete r15b
    bool.392.12.end:
    func.assert..392.5:
        if.39.24.392.5:
        cmp.39.27.392.5:
        je if.39.24.392.5.end
        if.39.24.392.5.code:
            mov rdi, 1
            jmp baz_exit
        if.39.24.392.5.end:
    func.assert..392.5.end:
    lea rsi, [rbp + 368]
    lea rdi, [rbp + 432]
    mov rcx, 8
    repe cmpsq
    sete r15b
    func.assert..393.5:
        if.39.24.393.5:
        cmp.39.27.393.5:
        je if.39.24.393.5.end
        if.39.24.393.5.code:
            mov rdi, 1
            jmp baz_exit
        if.39.24.393.5.end:
    func.assert..393.5.end:
    mov qword [rbp + 880], -1
    mov qword [rbp + 888], 2
    func.assert..400.5:
        if.39.24.400.5:
        cmp.39.27.400.5:
        if.39.24.400.5.end:
    func.assert..400.5.end:
    cmp.401.12:
    cmp qword [rbp + 880], -1
    sete r15b
    bool.401.12.end:
    func.assert..401.5:
        if.39.24.401.5:
        cmp.39.27.401.5:
        je if.39.24.401.5.end
        if.39.24.401.5.code:
            mov rdi, 1
            jmp baz_exit
        if.39.24.401.5.end:
    func.assert..401.5.end:
    cmp.402.12:
    cmp qword [rbp + 888], 2
    sete r15b
    bool.402.12.end:
    func.assert..402.5:
        if.39.24.402.5:
        cmp.39.27.402.5:
        je if.39.24.402.5.end
        if.39.24.402.5.code:
            mov rdi, 1
            jmp baz_exit
        if.39.24.402.5.end:
    func.assert..402.5.end:
    mov qword [rbp + 896], 0
    xor al, al
    lea rdi, [rbp + 904]
    mov rcx, 128
    rep stosb
    func.print..406.5:
        mov rdi, 1
        lea rsi, [rbp - 384]
        mov rdx, 21
        call baz_write
    func.print..406.5.end:
    loop.407.5:
        inc qword [rbp + 896]
        jo baz_overflow_line_408
        mov r15, strict qword vars.end - size.func.print_num - 1032
        cmp r15, rbp
        jl baz_frame_overflow
        lea r15, [rbp + 896]
        mov qword [rbp + 1032], r15
        lea rbx, [rbp + 1032]
        call func.print_num
        func.print..410.9:
            mov rdi, 1
            lea rsi, [rbp - 323]
            mov rdx, 2
            call baz_write
        func.print..410.9.end:
        func.print..411.9:
            mov rdi, 1
            lea rsi, [rbp - 363]
            mov rdx, 12
            call baz_write
        func.print..411.9.end:
        func.str.input..412.12:
            xor edi, edi
            lea rsi, [rbp + 905]
            mov rdx, 127
            call baz_read
            mov qword [rbp + 1032], rax
            mov r15b, byte [rbp + 1032]
            mov byte [rbp + 904], r15b
            dec byte [rbp + 904]
        func.str.input..412.12.end:
        if.414.9:
        cmp.414.12:
        cmp byte [rbp + 904], 0
        jle loop.407.5.end
        if.414.9.code:
        if.414.9.1:
        cmp.416.19:
        cmp byte [rbp + 904], 4
        jg if.414.9.else
        if.414.9.1.code:
            func.print..417.13:
                mov rdi, 1
                lea rsi, [rbp - 351]
                mov rdx, 20
                call baz_write
            func.print..417.13.end:
            jmp loop.407.5
        if.414.9.else:
            func.greet..420.13:
                func.print..101.5.420.13:
                    mov rdi, 1
                    lea rsi, [rbp - 331]
                    mov rdx, 6
                    call baz_write
                func.print..101.5.420.13.end:
                func.str.print..102.10.420.13:
                    mov rdi, 1
                    lea rsi, [rbp + 905]
                    movsx rdx, byte [rbp + 904]
                    cmp rdx, 127
                    ja baz_bounds_line_97
                    call baz_write
                func.str.print..102.10.420.13.end:
                func.print..103.5.420.13:
                    mov rdi, 1
                    lea rsi, [rbp - 325]
                    mov rdx, 1
                    call baz_write
                func.print..103.5.420.13.end:
                func.print..104.5.420.13:
                    mov rdi, 1
                    lea rsi, [rbp - 324]
                    mov rdx, 1
                    call baz_write
                func.print..104.5.420.13.end:
                inc qword [rbp - 16]
                jo baz_overflow_line_105
            func.greet..420.13.end:
        if.414.9.end:
    jmp loop.407.5
    loop.407.5.end:
    func.print..424.5:
        mov rdi, 1
        lea rsi, [rbp - 32]
        mov rdx, 15
        call baz_write
    func.print..424.5.end:
    mov r15, strict qword vars.end - size.func.print_num - 1032
    cmp r15, rbp
    jl baz_frame_overflow
    lea r15, [rbp - 16]
    mov qword [rbp + 1032], r15
    lea rbx, [rbp + 1032]
    call func.print_num
    func.print..426.5:
        mov rdi, 1
        lea rsi, [rbp - 324]
        mov rdx, 1
        call baz_write
    func.print..426.5.end:
    mov dword [rbp + 1032], 543521122
    mov dword [rbp + 1036], 1836020326
    mov dword [rbp + 1040], 2053202464
    mov byte [rbp + 1044], 10
    mov rdi, 1
    lea rsi, [rbp + 1032]
    mov rdx, 3
    call baz_write
    mov rdi, 1
    lea rsi, [rbp + 1032]
    mov rdx, 1
    add rsi, 12
    call baz_write
    xor edi, edi
    jmp baz_exit
func.factorial:
    mov r15, qword [rbx]
    mov qword [r15], 1
    if.179.5:
    cmp.179.8:
    mov r15, qword [rbx + 8]
    cmp qword [r15], 1
    jg if.179.5.end
    if.179.5.code:
        ret
    if.179.5.end:
    mov r15, qword [rbx + 8]
    mov r15, qword [r15]
    mov qword [rbx + 16], r15
    dec qword [rbx + 16]
    jo baz_overflow_line_181
    mov r15, strict qword vars.end - size.func.factorial - 32
    cmp r15, rbx
    jl baz_frame_overflow
    lea r15, [rbx + 24]
    mov qword [rbx + 32], r15
    lea r15, [rbx + 16]
    mov qword [rbx + 40], r15
    push rbx
    lea rbx, [rbx + 32]
    call func.factorial
    pop rbx
    mov r15, qword [rbx]
    mov r13, qword [rbx + 8]
    mov r14, qword [r13]
    imul r14, qword [rbx + 24]
    jo baz_overflow_line_183
    mov qword [r15], r14
    ret
size.func.factorial equ 32
func.print_num:
    mov qword [rbx + 8], 0
    mov qword [rbx + 16], 0
    mov dword [rbx + 24], 0
    mov r15, qword [rbx]
    mov r15, qword [r15]
    mov qword [rbx + 32], r15
    mov byte [rbx + 40], 0
    if.146.5:
    cmp.146.8:
    cmp qword [rbx + 32], 0
    jge if.146.5.end
    if.146.5.code:
        mov byte [rbx + 40], 1
    if.146.5.end:
    if.149.5:
    cmp.149.8:
    cmp qword [rbx + 32], 0
    jle if.149.5.end
    if.149.5.code:
        neg qword [rbx + 32]
        jo baz_overflow_line_150
    if.149.5.end:
    mov qword [rbx + 48], 20
    loop.154.5:
        dec qword [rbx + 48]
        jo baz_overflow_line_155
        mov r15, qword [rbx + 48]
        cmp r15, 20
        jae baz_bounds_line_156
        mov r14, 48
        mov rax, qword [rbx + 32]
        mov r12, 10
        cqo
        idiv r12
        mov r13, rdx
        sub r14, r13
        mov byte [rbx + r15 + 8], r14b
        mov rax, qword [rbx + 32]
        mov r15, 10
        cqo
        idiv r15
        mov qword [rbx + 32], rax
        if.158.9:
        cmp.158.12:
        cmp qword [rbx + 32], 0
        jne loop.154.5
        if.158.9.code:
        if.158.9.end:
    loop.154.5.end:
    if.161.5:
    cmp.161.8:
    cmp byte [rbx + 40], 0
    je if.161.5.end
    if.161.5.code:
        dec qword [rbx + 48]
        jo baz_overflow_line_162
        mov r15, qword [rbx + 48]
        cmp r15, 20
        jae baz_bounds_line_163
        mov byte [rbx + r15 + 8], 45
    if.161.5.end:
    mov qword [rbx + 56], 0
    loop.167.5:
        mov r15, qword [rbx + 56]
        cmp r15, 20
        jae baz_bounds_line_168
        mov r14, qword [rbx + 48]
        cmp r14, 20
        jae baz_bounds_line_168
        mov r14b, byte [rbx + r14 + 8]
        mov byte [rbx + r15 + 8], r14b
        inc qword [rbx + 56]
        jo baz_overflow_line_169
        inc qword [rbx + 48]
        jo baz_overflow_line_170
        if.171.9:
        cmp.171.12:
        cmp qword [rbx + 48], 20
        jne loop.167.5
        if.171.9.code:
        if.171.9.end:
    loop.167.5.end:
    mov rdi, 1
    lea rsi, [rbx + 8]
    mov rdx, qword [rbx + 56]
    cmp rdx, 20
    ja baz_bounds_line_174
    call baz_write
    ret
size.func.print_num equ 64
baz_frame_overflow:
    mov rax, 1
    mov rdi, 2
    lea rsi, [baz_frame_overflow_message]
    mov rdx, 23
    syscall
    mov rdi, 254
    jmp baz_exit
section .rodata
baz_frame_overflow_message:
db `\npanic: frame overflow\n`
section .text
baz_overflow_line_56:
    mov rbp, 56
    jmp baz_overflow_panic_file_0
baz_overflow_line_68:
    mov rbp, 68
    jmp baz_overflow_panic_file_0
baz_overflow_line_105:
    mov rbp, 105
    jmp baz_overflow_panic_file_0
baz_overflow_line_150:
    mov rbp, 150
    jmp baz_overflow_panic_file_0
baz_overflow_line_155:
    mov rbp, 155
    jmp baz_overflow_panic_file_0
baz_overflow_line_162:
    mov rbp, 162
    jmp baz_overflow_panic_file_0
baz_overflow_line_169:
    mov rbp, 169
    jmp baz_overflow_panic_file_0
baz_overflow_line_170:
    mov rbp, 170
    jmp baz_overflow_panic_file_0
baz_overflow_line_181:
    mov rbp, 181
    jmp baz_overflow_panic_file_0
baz_overflow_line_183:
    mov rbp, 183
    jmp baz_overflow_panic_file_0
baz_overflow_line_213:
    mov rbp, 213
    jmp baz_overflow_panic_file_0
baz_overflow_line_216:
    mov rbp, 216
    jmp baz_overflow_panic_file_0
baz_overflow_line_217:
    mov rbp, 217
    jmp baz_overflow_panic_file_0
baz_overflow_line_247:
    mov rbp, 247
    jmp baz_overflow_panic_file_0
baz_overflow_line_273:
    mov rbp, 273
    jmp baz_overflow_panic_file_0
baz_overflow_line_282:
    mov rbp, 282
    jmp baz_overflow_panic_file_0
baz_overflow_line_345:
    mov rbp, 345
    jmp baz_overflow_panic_file_0
baz_overflow_line_350:
    mov rbp, 350
    jmp baz_overflow_panic_file_0
baz_overflow_line_408:
    mov rbp, 408
baz_overflow_panic_file_0:
    mov rax, 1
    mov rdi, 2
    lea rsi, [baz_overflow_panic_file_0_message]
    mov rdx, 29
    syscall
    mov rbx, 249
    jmp baz_report_line
section .rodata
baz_overflow_panic_file_0_message:
db `\npanic: overflow at prog.baz:`
section .text
baz_bounds_line_97:
    mov rbp, 97
    jmp baz_bounds_panic_file_0
baz_bounds_line_156:
    mov rbp, 156
    jmp baz_bounds_panic_file_0
baz_bounds_line_163:
    mov rbp, 163
    jmp baz_bounds_panic_file_0
baz_bounds_line_168:
    mov rbp, 168
    jmp baz_bounds_panic_file_0
baz_bounds_line_174:
    mov rbp, 174
    jmp baz_bounds_panic_file_0
baz_bounds_line_246:
    mov rbp, 246
    jmp baz_bounds_panic_file_0
baz_bounds_line_247:
    mov rbp, 247
    jmp baz_bounds_panic_file_0
baz_bounds_line_273:
    mov rbp, 273
    jmp baz_bounds_panic_file_0
baz_bounds_line_274:
    mov rbp, 274
    jmp baz_bounds_panic_file_0
baz_bounds_line_275:
    mov rbp, 275
baz_bounds_panic_file_0:
    mov rax, 1
    mov rdi, 2
    lea rsi, [baz_bounds_panic_file_0_message]
    mov rdx, 27
    syscall
    mov rbx, 255
section .rodata
baz_bounds_panic_file_0_message:
db `\npanic: bounds at prog.baz:`
section .text
baz_report_line:
    mov rax, rbp
    lea rdi, [rsp - 1]
    mov byte [rdi], 10
    dec rdi
    mov rcx, 10
.convert_loop:
    xor edx, edx
    div rcx
    add dl, '0'
    mov [rdi], dl
    dec rdi
    test rax, rax
    jne .convert_loop
    inc rdi
    mov rax, 1
    mov rsi, rdi
    mov rdx, rsp
    sub rdx, rdi
    mov rdi, 2
    syscall
    mov rdi, rbx
baz_exit:
    mov rax, 60
    syscall
baz_read:
    test rdi, rdi
    jne baz_bad_descriptor
    xor eax, eax
    syscall
    ret
baz_write:
    lea rax, [rdi - 1]
    cmp rax, 2
    jae baz_bad_descriptor
    mov eax, 1
    syscall
    ret
baz_bad_descriptor:
    mov rax, -9
    ret
section .data
align 16
dat:
db `hello world from baz\n`
db `enter name:\n`
db `that is not a name.\n`
db `hello `
db `.`
db `\n`
db `: `
times 1 db 0
dq 1
times 24 db 0
db 3
times 127 db 0
db 3
db `baz`
times 124 db 0
db `names greeted: `
times 1 db 0
dq 0
dat.end:
section .bss.vars nobits alloc write
align 16
vars:
resb 65536
vars.end:
```

## With comments

```nasm

;
; generated by baz
;

default rel

section .text
bits 64
global _start
_start:

; allocate backend register rbp
mov rbp, strict qword vars

; [prog.baz:8:1] point : 16 B    fields:
; [prog.baz:8:1]       name :  offset :    size :  array? : array size
; [prog.baz:8:1]          x :       0 :       8 :      no :           
; [prog.baz:8:1]          y :       8 :       8 :      no :           
;
; [prog.baz:10:1] object : 24 B    fields:
; [prog.baz:10:1]       name :  offset :    size :  array? : array size
; [prog.baz:10:1]        pos :       0 :      16 :      no :           
; [prog.baz:10:1]      color :      16 :       4 :      no :           
;
; [prog.baz:12:1] world : 64 B    fields:
; [prog.baz:12:1]       name :  offset :    size :  array? : array size
; [prog.baz:12:1]  locations :       0 :      64 :     yes :          8
;
; [prog.baz:15:1] str : 128 B    fields:
; [prog.baz:15:1]       name :  offset :    size :  array? : array size
; [prog.baz:15:1]        len :       0 :       1 :      no :           
; [prog.baz:15:1]       data :       1 :     127 :     yes :        127
;
; [prog.baz:23:1] dat hello = "hello world from baz\n"
; [prog.baz:23:7] hello: i8[21] (21 B @ [rbp - 384])
; [prog.baz:24:1] dat prompt1 = "enter name:\n"
; [prog.baz:24:5] prompt1: i8[12] (12 B @ [rbp - 363])
; [prog.baz:25:1] dat prompt2 = "that is not a name.\n"
; [prog.baz:25:5] prompt2: i8[20] (20 B @ [rbp - 351])
; [prog.baz:26:1] dat prompt3 = "hello "
; [prog.baz:26:5] prompt3: i8[6] (6 B @ [rbp - 331])
; [prog.baz:27:1] dat dot = "."
; [prog.baz:27:9] dot: i8[1] (1 B @ [rbp - 325])
; [prog.baz:28:1] dat nl = "\n"
; [prog.baz:28:10] nl: i8[1] (1 B @ [rbp - 324])
; [prog.baz:29:1] dat colon = ": "
; [prog.baz:29:7] colon: i8[2] (2 B @ [rbp - 323])
; [prog.baz:30:1] dat nums = [4]{ 1 }
; [prog.baz:30:8] nums: i64[4] (32 B @ [rbp - 320])
; [prog.baz:31:1] dat str1 = str{ 3 }
; [prog.baz:31:8] str1: str (128 B @ [rbp - 288])
; [prog.baz:32:1] dat str2 = str{ 3, "baz" }
; [prog.baz:32:8] str2: str (128 B @ [rbp - 160])
; [prog.baz:34:1] dat greeted = "names greeted: "
; [prog.baz:34:5] greeted: i8[15] (15 B @ [rbp - 32])
; [prog.baz:35:1] dat names = 0
; [prog.baz:35:7] names: i64 (8 B @ [rbp - 16])
; [prog.baz:125:1] let yes = 1
; [prog.baz:125:5] const yes = 1
; [prog.baz:126:1] let no = 0
; [prog.baz:126:5] const no = 0
; [prog.baz:127:1] let maybe = -1
; [prog.baz:127:5] const maybe = -1
;
main:
;   [prog.baz:189:5] var answer = 0
;   [prog.baz:189:9] answer: i64 (8 B @ [rbp])
;   [prog.baz:189:9] answer = 0
;   [prog.baz:189:18] answer = 0
;   [prog.baz:189:18] src: folded constant '0'
    mov qword [rbp], 0
;   [prog.baz:191:5] assert(answer == 0)
;   [prog.baz:191:12] allocate scratch register -> r15
;   [prog.baz:191:12] ? answer == 0
    cmp.191.12:
    cmp qword [rbp], 0
    sete r15b
    bool.191.12.end:
;   [prog.baz:39:6] assert(ok bool)
    func.assert..191.5:
;       [prog.baz:191:5] bind ok -> r15b
        if.39.24.191.5:
;       [prog.baz:39:27] ? shorthand: not ok
        cmp.39.27.191.5:
        je if.39.24.191.5.end
        if.39.24.191.5.code:
;           [prog.baz:39:34] exit(1)
;           [prog.baz:39:34] allocate named register rdi
;           [prog.baz:39:39] rdi = 1
;           [prog.baz:39:39] src: folded constant '1'
            mov rdi, 1
            jmp baz_exit
;           [prog.baz:39:34] free named register rdi
        if.39.24.191.5.end:
    func.assert..191.5.end:
;   [prog.baz:191:12] free scratch register r15
;   [prog.baz:193:5] answer = maybe
;   [prog.baz:193:14] answer = -1
;   [prog.baz:193:14] src: folded constant 'maybe'
    mov qword [rbp], -1
;   [prog.baz:194:5] assert(answer == -1)
;   [prog.baz:194:12] allocate scratch register -> r15
;   [prog.baz:194:12] ? answer == -1
    cmp.194.12:
    cmp qword [rbp], -1
    sete r15b
    bool.194.12.end:
;   [prog.baz:39:6] assert(ok bool)
    func.assert..194.5:
;       [prog.baz:194:5] bind ok -> r15b
        if.39.24.194.5:
;       [prog.baz:39:27] ? shorthand: not ok
        cmp.39.27.194.5:
        je if.39.24.194.5.end
        if.39.24.194.5.code:
;           [prog.baz:39:34] exit(1)
;           [prog.baz:39:34] allocate named register rdi
;           [prog.baz:39:39] rdi = 1
;           [prog.baz:39:39] src: folded constant '1'
            mov rdi, 1
            jmp baz_exit
;           [prog.baz:39:34] free named register rdi
        if.39.24.194.5.end:
    func.assert..194.5.end:
;   [prog.baz:194:12] free scratch register r15
;       [prog.baz:199:9] let maybe = 33
;       [prog.baz:199:13] const maybe = 33
;       [prog.baz:200:9] assert(maybe == 33)
;       [prog.baz:39:6] assert(ok bool)
        func.assert..200.9:
;           [prog.baz:200:9] bind ok -> 1
            if.39.24.200.9:
;           [prog.baz:39:27] ? shorthand: not ok
            cmp.39.27.200.9:
;           [prog.baz:39:31] const eval to false
            if.39.24.200.9.end:
        func.assert..200.9.end:
;   [prog.baz:203:5] assert(maybe == -1)
;   [prog.baz:39:6] assert(ok bool)
    func.assert..203.5:
;       [prog.baz:203:5] bind ok -> 1
        if.39.24.203.5:
;       [prog.baz:39:27] ? shorthand: not ok
        cmp.39.27.203.5:
;       [prog.baz:39:31] const eval to false
        if.39.24.203.5.end:
    func.assert..203.5.end:
;   [prog.baz:205:5] assert(nums[0] == 1 and nums[3] == 0)
;   [prog.baz:205:12] allocate scratch register -> r15
;   [prog.baz:205:12] ? nums[0] == 1 and nums[3] == 0
;   [prog.baz:205:12] ? nums[0] == 1
    cmp.205.12:
    cmp qword [rbp - 320], 1
    sete r15b
    jne bool.205.12.end
;   [prog.baz:205:29] ? nums[3] == 0
    cmp.205.29:
    cmp qword [rbp - 296], 0
    sete r15b
    bool.205.12.end:
;   [prog.baz:39:6] assert(ok bool)
    func.assert..205.5:
;       [prog.baz:205:5] bind ok -> r15b
        if.39.24.205.5:
;       [prog.baz:39:27] ? shorthand: not ok
        cmp.39.27.205.5:
        test r15b, r15b
        jne if.39.24.205.5.end
        if.39.24.205.5.code:
;           [prog.baz:39:34] exit(1)
;           [prog.baz:39:34] allocate named register rdi
;           [prog.baz:39:39] rdi = 1
;           [prog.baz:39:39] src: folded constant '1'
            mov rdi, 1
            jmp baz_exit
;           [prog.baz:39:34] free named register rdi
        if.39.24.205.5.end:
    func.assert..205.5.end:
;   [prog.baz:205:12] free scratch register r15
;   [prog.baz:206:5] assert(str2.len == 3 and str2.data[2] == 'z')
;   [prog.baz:206:12] allocate scratch register -> r15
;   [prog.baz:206:12] ? str2.len == 3 and str2.data[2] == 'z'
;   [prog.baz:206:12] ? str2.len == 3
    cmp.206.12:
    cmp byte [rbp - 160], 3
    sete r15b
    jne bool.206.12.end
;   [prog.baz:206:30] ? str2.data[2] == 'z'
    cmp.206.30:
    cmp byte [rbp - 157], 122
    sete r15b
    bool.206.12.end:
;   [prog.baz:39:6] assert(ok bool)
    func.assert..206.5:
;       [prog.baz:206:5] bind ok -> r15b
        if.39.24.206.5:
;       [prog.baz:39:27] ? shorthand: not ok
        cmp.39.27.206.5:
        test r15b, r15b
        jne if.39.24.206.5.end
        if.39.24.206.5.code:
;           [prog.baz:39:34] exit(1)
;           [prog.baz:39:34] allocate named register rdi
;           [prog.baz:39:39] rdi = 1
;           [prog.baz:39:39] src: folded constant '1'
            mov rdi, 1
            jmp baz_exit
;           [prog.baz:39:34] free named register rdi
        if.39.24.206.5.end:
    func.assert..206.5.end:
;   [prog.baz:206:12] free scratch register r15
;   [prog.baz:208:5] var a = 7
;   [prog.baz:208:9] a: i64 (8 B @ [rbp + 8])
;   [prog.baz:208:9] a = 7
;   [prog.baz:208:13] a = 7
;   [prog.baz:208:13] src: folded constant '7'
    mov qword [rbp + 8], 7
;   [prog.baz:209:5] assert(a & 3 == 3)
;   [prog.baz:209:12] allocate scratch register -> r15
;   [prog.baz:209:12] ? a & 3 == 3
    cmp.209.12:
;   [prog.baz:209:12] allocate scratch register -> r14
;       [prog.baz:209:12] a
        mov r14, qword [rbp + 8]
;       [prog.baz:209:16] r14 & 3
;       [prog.baz:209:16] src: folded constant '& 3'
        and r14, 3
    cmp r14, 3
    sete r15b
;   [prog.baz:209:12] free scratch register r14
    bool.209.12.end:
;   [prog.baz:39:6] assert(ok bool)
    func.assert..209.5:
;       [prog.baz:209:5] bind ok -> r15b
        if.39.24.209.5:
;       [prog.baz:39:27] ? shorthand: not ok
        cmp.39.27.209.5:
        je if.39.24.209.5.end
        if.39.24.209.5.code:
;           [prog.baz:39:34] exit(1)
;           [prog.baz:39:34] allocate named register rdi
;           [prog.baz:39:39] rdi = 1
;           [prog.baz:39:39] src: folded constant '1'
            mov rdi, 1
            jmp baz_exit
;           [prog.baz:39:34] free named register rdi
        if.39.24.209.5.end:
    func.assert..209.5.end:
;   [prog.baz:209:12] free scratch register r15
;   [prog.baz:210:5] assert(a | 8 == 15)
;   [prog.baz:210:12] allocate scratch register -> r15
;   [prog.baz:210:12] ? a | 8 == 15
    cmp.210.12:
;   [prog.baz:210:12] allocate scratch register -> r14
;       [prog.baz:210:12] a
        mov r14, qword [rbp + 8]
;       [prog.baz:210:16] r14 | 8
;       [prog.baz:210:16] src: folded constant '| 8'
        or r14, 8
    cmp r14, 15
    sete r15b
;   [prog.baz:210:12] free scratch register r14
    bool.210.12.end:
;   [prog.baz:39:6] assert(ok bool)
    func.assert..210.5:
;       [prog.baz:210:5] bind ok -> r15b
        if.39.24.210.5:
;       [prog.baz:39:27] ? shorthand: not ok
        cmp.39.27.210.5:
        je if.39.24.210.5.end
        if.39.24.210.5.code:
;           [prog.baz:39:34] exit(1)
;           [prog.baz:39:34] allocate named register rdi
;           [prog.baz:39:39] rdi = 1
;           [prog.baz:39:39] src: folded constant '1'
            mov rdi, 1
            jmp baz_exit
;           [prog.baz:39:34] free named register rdi
        if.39.24.210.5.end:
    func.assert..210.5.end:
;   [prog.baz:210:12] free scratch register r15
;   [prog.baz:211:5] assert(a ^ 1 == 6)
;   [prog.baz:211:12] allocate scratch register -> r15
;   [prog.baz:211:12] ? a ^ 1 == 6
    cmp.211.12:
;   [prog.baz:211:12] allocate scratch register -> r14
;       [prog.baz:211:12] a
        mov r14, qword [rbp + 8]
;       [prog.baz:211:16] r14 ^ 1
;       [prog.baz:211:16] src: folded constant '^ 1'
        xor r14, 1
    cmp r14, 6
    sete r15b
;   [prog.baz:211:12] free scratch register r14
    bool.211.12.end:
;   [prog.baz:39:6] assert(ok bool)
    func.assert..211.5:
;       [prog.baz:211:5] bind ok -> r15b
        if.39.24.211.5:
;       [prog.baz:39:27] ? shorthand: not ok
        cmp.39.27.211.5:
        je if.39.24.211.5.end
        if.39.24.211.5.code:
;           [prog.baz:39:34] exit(1)
;           [prog.baz:39:34] allocate named register rdi
;           [prog.baz:39:39] rdi = 1
;           [prog.baz:39:39] src: folded constant '1'
            mov rdi, 1
            jmp baz_exit
;           [prog.baz:39:34] free named register rdi
        if.39.24.211.5.end:
    func.assert..211.5.end:
;   [prog.baz:211:12] free scratch register r15
;   [prog.baz:212:5] assert(a << 2 == 28)
;   [prog.baz:212:12] allocate scratch register -> r15
;   [prog.baz:212:12] ? a << 2 == 28
    cmp.212.12:
;   [prog.baz:212:12] allocate scratch register -> r14
;       [prog.baz:212:12] a
        mov r14, qword [rbp + 8]
;       [prog.baz:212:17] r14 << 2
;       [prog.baz:212:17] src: folded constant '<< 2'
        sal r14, 2
    cmp r14, 28
    sete r15b
;   [prog.baz:212:12] free scratch register r14
    bool.212.12.end:
;   [prog.baz:39:6] assert(ok bool)
    func.assert..212.5:
;       [prog.baz:212:5] bind ok -> r15b
        if.39.24.212.5:
;       [prog.baz:39:27] ? shorthand: not ok
        cmp.39.27.212.5:
        je if.39.24.212.5.end
        if.39.24.212.5.code:
;           [prog.baz:39:34] exit(1)
;           [prog.baz:39:34] allocate named register rdi
;           [prog.baz:39:39] rdi = 1
;           [prog.baz:39:39] src: folded constant '1'
            mov rdi, 1
            jmp baz_exit
;           [prog.baz:39:34] free named register rdi
        if.39.24.212.5.end:
    func.assert..212.5.end:
;   [prog.baz:212:12] free scratch register r15
;   [prog.baz:213:5] assert(-a >> 1 == -4)
;   [prog.baz:213:12] allocate scratch register -> r15
;   [prog.baz:213:12] ? -a >> 1 == -4
    cmp.213.12:
;   [prog.baz:213:12] allocate scratch register -> r14
;       [prog.baz:213:13] -a
        mov r14, qword [rbp + 8]
        neg r14
        jo baz_overflow_line_213
;       [prog.baz:213:18] r14 >> 1
;       [prog.baz:213:18] src: folded constant '>> 1'
        sar r14, 1
    cmp r14, -4
    sete r15b
;   [prog.baz:213:12] free scratch register r14
    bool.213.12.end:
;   [prog.baz:39:6] assert(ok bool)
    func.assert..213.5:
;       [prog.baz:213:5] bind ok -> r15b
        if.39.24.213.5:
;       [prog.baz:39:27] ? shorthand: not ok
        cmp.39.27.213.5:
        je if.39.24.213.5.end
        if.39.24.213.5.code:
;           [prog.baz:39:34] exit(1)
;           [prog.baz:39:34] allocate named register rdi
;           [prog.baz:39:39] rdi = 1
;           [prog.baz:39:39] src: folded constant '1'
            mov rdi, 1
            jmp baz_exit
;           [prog.baz:39:34] free named register rdi
        if.39.24.213.5.end:
    func.assert..213.5.end:
;   [prog.baz:213:12] free scratch register r15
;   [prog.baz:216:5] assert(a + a << 1 == 21)
;   [prog.baz:216:12] allocate scratch register -> r15
;   [prog.baz:216:12] ? a + a << 1 == 21
    cmp.216.12:
;   [prog.baz:216:12] allocate scratch register -> r14
;       [prog.baz:216:12] a
        mov r14, qword [rbp + 8]
;       [prog.baz:216:16] r14 + a << 1
;       [prog.baz:216:16] src: expression
;       [prog.baz:216:16] allocate scratch register -> r13
;       [prog.baz:216:16] a
        mov r13, qword [rbp + 8]
;       [prog.baz:216:21] r13 << 1
;       [prog.baz:216:21] src: folded constant '<< 1'
        sal r13, 1
        add r14, r13
        jo baz_overflow_line_216
;       [prog.baz:216:16] free scratch register r13
    cmp r14, 21
    sete r15b
;   [prog.baz:216:12] free scratch register r14
    bool.216.12.end:
;   [prog.baz:39:6] assert(ok bool)
    func.assert..216.5:
;       [prog.baz:216:5] bind ok -> r15b
        if.39.24.216.5:
;       [prog.baz:39:27] ? shorthand: not ok
        cmp.39.27.216.5:
        je if.39.24.216.5.end
        if.39.24.216.5.code:
;           [prog.baz:39:34] exit(1)
;           [prog.baz:39:34] allocate named register rdi
;           [prog.baz:39:39] rdi = 1
;           [prog.baz:39:39] src: folded constant '1'
            mov rdi, 1
            jmp baz_exit
;           [prog.baz:39:34] free named register rdi
        if.39.24.216.5.end:
    func.assert..216.5.end:
;   [prog.baz:216:12] free scratch register r15
;   [prog.baz:217:5] assert((a + a) << 1 == 28)
;   [prog.baz:217:12] allocate scratch register -> r15
;   [prog.baz:217:12] ? (a + a) << 1 == 28
    cmp.217.12:
;   [prog.baz:217:12] allocate scratch register -> r14
;       [prog.baz:217:12] r14 = (a + a)
;       [prog.baz:217:12] = expression
;       [prog.baz:217:13] a
        mov r14, qword [rbp + 8]
;       [prog.baz:217:17] r14 + a
;       [prog.baz:217:17] src: operand
        add r14, qword [rbp + 8]
        jo baz_overflow_line_217
;       [prog.baz:217:23] r14 << 1
;       [prog.baz:217:23] src: folded constant '<< 1'
        sal r14, 1
    cmp r14, 28
    sete r15b
;   [prog.baz:217:12] free scratch register r14
    bool.217.12.end:
;   [prog.baz:39:6] assert(ok bool)
    func.assert..217.5:
;       [prog.baz:217:5] bind ok -> r15b
        if.39.24.217.5:
;       [prog.baz:39:27] ? shorthand: not ok
        cmp.39.27.217.5:
        je if.39.24.217.5.end
        if.39.24.217.5.code:
;           [prog.baz:39:34] exit(1)
;           [prog.baz:39:34] allocate named register rdi
;           [prog.baz:39:39] rdi = 1
;           [prog.baz:39:39] src: folded constant '1'
            mov rdi, 1
            jmp baz_exit
;           [prog.baz:39:34] free named register rdi
        if.39.24.217.5.end:
    func.assert..217.5.end:
;   [prog.baz:217:12] free scratch register r15
;   [prog.baz:222:5] assert(a != 0 and (a >= 7 or a < 0))
;   [prog.baz:222:12] allocate scratch register -> r15
;   [prog.baz:222:12] ? a != 0 and (a >= 7 or a < 0)
;   [prog.baz:222:12] ? a != 0
    cmp.222.12:
    cmp qword [rbp + 8], 0
    setne r15b
    je bool.222.12.end
    cmp.222.23:
;   [prog.baz:222:23] ? (a >= 7 or a < 0)
;   [prog.baz:222:24] ? a >= 7
    cmp.222.24:
    cmp qword [rbp + 8], 7
    setge r15b
    jge bool.222.12.end
;   [prog.baz:222:34] ? a < 0
    cmp.222.34:
    cmp qword [rbp + 8], 0
    setl r15b
    bool.222.12.end:
;   [prog.baz:39:6] assert(ok bool)
    func.assert..222.5:
;       [prog.baz:222:5] bind ok -> r15b
        if.39.24.222.5:
;       [prog.baz:39:27] ? shorthand: not ok
        cmp.39.27.222.5:
        test r15b, r15b
        jne if.39.24.222.5.end
        if.39.24.222.5.code:
;           [prog.baz:39:34] exit(1)
;           [prog.baz:39:34] allocate named register rdi
;           [prog.baz:39:39] rdi = 1
;           [prog.baz:39:39] src: folded constant '1'
            mov rdi, 1
            jmp baz_exit
;           [prog.baz:39:34] free named register rdi
        if.39.24.222.5.end:
    func.assert..222.5.end:
;   [prog.baz:222:12] free scratch register r15
;   [prog.baz:225:5] var small = i8(100)
;   [prog.baz:225:9] small: i8 (1 B @ [rbp + 16])
;   [prog.baz:225:9] small = i8(100)
;   [prog.baz:225:17] small = 100
;   [prog.baz:225:17] src: folded constant 'i8(100)'
    mov byte [rbp + 16], 100
;   [prog.baz:226:5] small = i8(small + small)
;   [prog.baz:226:13] small = i8(small + small)
;   [prog.baz:226:13] = expression
;   [prog.baz:226:16] allocate scratch register -> r15
;   [prog.baz:226:16] small
    mov r15b, byte [rbp + 16]
;   [prog.baz:226:24] r15b + small
;   [prog.baz:226:24] src: operand
    add r15b, byte [rbp + 16]
    mov byte [rbp + 16], r15b
;   [prog.baz:226:16] free scratch register r15
;   [prog.baz:227:5] assert(small == -56)
;   [prog.baz:227:12] allocate scratch register -> r15
;   [prog.baz:227:12] ? small == -56
    cmp.227.12:
    cmp byte [rbp + 16], -56
    sete r15b
    bool.227.12.end:
;   [prog.baz:39:6] assert(ok bool)
    func.assert..227.5:
;       [prog.baz:227:5] bind ok -> r15b
        if.39.24.227.5:
;       [prog.baz:39:27] ? shorthand: not ok
        cmp.39.27.227.5:
        je if.39.24.227.5.end
        if.39.24.227.5.code:
;           [prog.baz:39:34] exit(1)
;           [prog.baz:39:34] allocate named register rdi
;           [prog.baz:39:39] rdi = 1
;           [prog.baz:39:39] src: folded constant '1'
            mov rdi, 1
            jmp baz_exit
;           [prog.baz:39:34] free named register rdi
        if.39.24.227.5.end:
    func.assert..227.5.end:
;   [prog.baz:227:12] free scratch register r15
;   [prog.baz:231:5] var wide = int(i16(small))
;   [prog.baz:231:9] wide: i64 (8 B @ [rbp + 24])
;   [prog.baz:231:9] wide = int(i16(small))
;   [prog.baz:231:16] wide = int(i16(small))
;   [prog.baz:231:16] = expression
;   [prog.baz:231:20] wide = i16(small)
;   [prog.baz:231:20] = expression
;   [prog.baz:231:20] allocate scratch register -> r15
;   [prog.baz:231:24] small
    movsx r15w, byte [rbp + 16]
    movsx r15, r15w
    mov qword [rbp + 24], r15
;   [prog.baz:231:20] free scratch register r15
;   [prog.baz:232:5] assert(wide == -56)
;   [prog.baz:232:12] allocate scratch register -> r15
;   [prog.baz:232:12] ? wide == -56
    cmp.232.12:
    cmp qword [rbp + 24], -56
    sete r15b
    bool.232.12.end:
;   [prog.baz:39:6] assert(ok bool)
    func.assert..232.5:
;       [prog.baz:232:5] bind ok -> r15b
        if.39.24.232.5:
;       [prog.baz:39:27] ? shorthand: not ok
        cmp.39.27.232.5:
        je if.39.24.232.5.end
        if.39.24.232.5.code:
;           [prog.baz:39:34] exit(1)
;           [prog.baz:39:34] allocate named register rdi
;           [prog.baz:39:39] rdi = 1
;           [prog.baz:39:39] src: folded constant '1'
            mov rdi, 1
            jmp baz_exit
;           [prog.baz:39:34] free named register rdi
        if.39.24.232.5.end:
    func.assert..232.5.end:
;   [prog.baz:232:12] free scratch register r15
;   [prog.baz:239:5] var letter = '\x41'
;   [prog.baz:239:9] letter: i64 (8 B @ [rbp + 32])
;   [prog.baz:239:9] letter = '\x41'
;   [prog.baz:239:18] letter = 65
;   [prog.baz:239:18] src: folded constant '\x41'
    mov qword [rbp + 32], 65
;   [prog.baz:240:5] assert(letter == 'A')
;   [prog.baz:240:12] allocate scratch register -> r15
;   [prog.baz:240:12] ? letter == 'A'
    cmp.240.12:
    cmp qword [rbp + 32], 65
    sete r15b
    bool.240.12.end:
;   [prog.baz:39:6] assert(ok bool)
    func.assert..240.5:
;       [prog.baz:240:5] bind ok -> r15b
        if.39.24.240.5:
;       [prog.baz:39:27] ? shorthand: not ok
        cmp.39.27.240.5:
        je if.39.24.240.5.end
        if.39.24.240.5.code:
;           [prog.baz:39:34] exit(1)
;           [prog.baz:39:34] allocate named register rdi
;           [prog.baz:39:39] rdi = 1
;           [prog.baz:39:39] src: folded constant '1'
            mov rdi, 1
            jmp baz_exit
;           [prog.baz:39:34] free named register rdi
        if.39.24.240.5.end:
    func.assert..240.5.end:
;   [prog.baz:240:12] free scratch register r15
;   [prog.baz:243:5] var arr = i32[4]
;   [prog.baz:243:9] arr: i32[4] (16 B @ [rbp + 40])
;   [prog.baz:243:9] arr = i32[4]
;   [prog.baz:243:15] zero remaining elements: 4 * 4 B = 16 B
;   [prog.baz:243:15] 2 parts, use mov
    mov qword [rbp + 40], 0
    mov qword [rbp + 48], 0
;   [prog.baz:245:5] var ix = 1
;   [prog.baz:245:9] ix: i64 (8 B @ [rbp + 56])
;   [prog.baz:245:9] ix = 1
;   [prog.baz:245:14] ix = 1
;   [prog.baz:245:14] src: folded constant '1'
    mov qword [rbp + 56], 1
;   [prog.baz:246:5] arr[ix] = 2
;   [prog.baz:246:9] allocate scratch register -> r15
;   [prog.baz:246:9] set array index
;   [prog.baz:246:9] ix
    mov r15, qword [rbp + 56]
;   [prog.baz:246:9] bounds check begin
;   [prog.baz:246:9] lower bound
;   [prog.baz:246:9] r15 lower bound covered by the unsigned upper bound
;   [prog.baz:246:9] upper bound
    cmp r15, 4
    jae baz_bounds_line_246
;   [prog.baz:246:9] bounds check end
;   [prog.baz:246:15] arr[ix] = 2
;   [prog.baz:246:15] src: folded constant '2'
    mov dword [rbp + r15 * 4 + 40], 2
;   [prog.baz:246:9] free scratch register r15
;   [prog.baz:247:5] arr[ix + 1] = arr[ix]
;   [prog.baz:247:9] allocate scratch register -> r15
;   [prog.baz:247:9] set array index
;   [prog.baz:247:9] ix
    mov r15, qword [rbp + 56]
;   [prog.baz:247:14] r15 + 1
;   [prog.baz:247:14] src: folded constant '+ 1'
    inc r15
    jo baz_overflow_line_247
;   [prog.baz:247:9] bounds check begin
;   [prog.baz:247:9] lower bound
;   [prog.baz:247:9] r15 lower bound covered by the unsigned upper bound
;   [prog.baz:247:9] upper bound
    cmp r15, 4
    jae baz_bounds_line_247
;   [prog.baz:247:9] bounds check end
;   [prog.baz:247:19] arr[ix]
;   [prog.baz:247:23] allocate scratch register -> r14
;   [prog.baz:247:23] set array index
;   [prog.baz:247:23] ix
    mov r14, qword [rbp + 56]
;   [prog.baz:247:23] bounds check begin
;   [prog.baz:247:23] lower bound
;   [prog.baz:247:23] r14 lower bound covered by the unsigned upper bound
;   [prog.baz:247:23] upper bound
    cmp r14, 4
    jae baz_bounds_line_247
;   [prog.baz:247:23] bounds check end
;   [prog.baz:247:23] free scratch register r14
;   [prog.baz:247:19] allocate scratch register -> r14
    mov r14d, dword [rbp + r14 * 4 + 40]
    mov dword [rbp + r15 * 4 + 40], r14d
;   [prog.baz:247:19] free scratch register r14
;   [prog.baz:247:9] free scratch register r15
;   [prog.baz:248:5] assert(arr[1] == 2)
;   [prog.baz:248:12] allocate scratch register -> r15
;   [prog.baz:248:12] ? arr[1] == 2
    cmp.248.12:
    cmp dword [rbp + 44], 2
    sete r15b
    bool.248.12.end:
;   [prog.baz:39:6] assert(ok bool)
    func.assert..248.5:
;       [prog.baz:248:5] bind ok -> r15b
        if.39.24.248.5:
;       [prog.baz:39:27] ? shorthand: not ok
        cmp.39.27.248.5:
        je if.39.24.248.5.end
        if.39.24.248.5.code:
;           [prog.baz:39:34] exit(1)
;           [prog.baz:39:34] allocate named register rdi
;           [prog.baz:39:39] rdi = 1
;           [prog.baz:39:39] src: folded constant '1'
            mov rdi, 1
            jmp baz_exit
;           [prog.baz:39:34] free named register rdi
        if.39.24.248.5.end:
    func.assert..248.5.end:
;   [prog.baz:248:12] free scratch register r15
;   [prog.baz:249:5] assert(arr[2] == 2)
;   [prog.baz:249:12] allocate scratch register -> r15
;   [prog.baz:249:12] ? arr[2] == 2
    cmp.249.12:
    cmp dword [rbp + 48], 2
    sete r15b
    bool.249.12.end:
;   [prog.baz:39:6] assert(ok bool)
    func.assert..249.5:
;       [prog.baz:249:5] bind ok -> r15b
        if.39.24.249.5:
;       [prog.baz:39:27] ? shorthand: not ok
        cmp.39.27.249.5:
        je if.39.24.249.5.end
        if.39.24.249.5.code:
;           [prog.baz:39:34] exit(1)
;           [prog.baz:39:34] allocate named register rdi
;           [prog.baz:39:39] rdi = 1
;           [prog.baz:39:39] src: folded constant '1'
            mov rdi, 1
            jmp baz_exit
;           [prog.baz:39:34] free named register rdi
        if.39.24.249.5.end:
    func.assert..249.5.end:
;   [prog.baz:249:12] free scratch register r15
;   [prog.baz:251:5] array_copy(arr[2], arr, 2)
;   [prog.baz:251:16] arr[2]
;   [prog.baz:251:24] arr
;   [prog.baz:251:5] 1 part, use mov
;   [prog.baz:251:5] allocate scratch register -> r15
    mov r15, qword [rbp + 48]
    mov qword [rbp + 40], r15
;   [prog.baz:251:5] free scratch register r15
;   [prog.baz:252:5] assert(arr[0] == 2)
;   [prog.baz:252:12] allocate scratch register -> r15
;   [prog.baz:252:12] ? arr[0] == 2
    cmp.252.12:
    cmp dword [rbp + 40], 2
    sete r15b
    bool.252.12.end:
;   [prog.baz:39:6] assert(ok bool)
    func.assert..252.5:
;       [prog.baz:252:5] bind ok -> r15b
        if.39.24.252.5:
;       [prog.baz:39:27] ? shorthand: not ok
        cmp.39.27.252.5:
        je if.39.24.252.5.end
        if.39.24.252.5.code:
;           [prog.baz:39:34] exit(1)
;           [prog.baz:39:34] allocate named register rdi
;           [prog.baz:39:39] rdi = 1
;           [prog.baz:39:39] src: folded constant '1'
            mov rdi, 1
            jmp baz_exit
;           [prog.baz:39:34] free named register rdi
        if.39.24.252.5.end:
    func.assert..252.5.end:
;   [prog.baz:252:12] free scratch register r15
;   [prog.baz:255:5] var arr1 = i32[8]
;   [prog.baz:255:9] arr1: i32[8] (32 B @ [rbp + 64])
;   [prog.baz:255:9] arr1 = i32[8]
;   [prog.baz:255:16] zero remaining elements: 8 * 4 B = 32 B
;   [prog.baz:255:16] 4 parts, use mov
    mov qword [rbp + 64], 0
    mov qword [rbp + 72], 0
    mov qword [rbp + 80], 0
    mov qword [rbp + 88], 0
;   [prog.baz:256:5] array_copy(arr, arr1, 4)
;   [prog.baz:256:16] arr
;   [prog.baz:256:21] arr1
;   [prog.baz:256:5] 2 parts, use mov
;   [prog.baz:256:5] allocate scratch register -> r15
    mov r15, qword [rbp + 40]
    mov qword [rbp + 64], r15
    mov r15, qword [rbp + 48]
    mov qword [rbp + 72], r15
;   [prog.baz:256:5] free scratch register r15
;   [prog.baz:257:5] var eq = arrays_equal(arr[1], arr1[1], 3)
;   [prog.baz:257:9] eq: bool (1 B @ [rbp + 96])
;   [prog.baz:257:9] eq = arrays_equal(arr[1], arr1[1], 3)
;   [prog.baz:257:14] eq = arrays_equal(arr[1], arr1[1], 3)
;   [prog.baz:257:14] = expression
;   [prog.baz:257:14] arrays_equal(arr[1], arr1[1], 3)
;   [prog.baz:257:27] arr[1]
;   [prog.baz:257:35] arr1[1]
;   [prog.baz:257:14] allocate named register rsi
;   [prog.baz:257:14] allocate named register rdi
    lea rsi, [rbp + 44]
    lea rdi, [rbp + 68]
    cmpsq
    jne .Lbaz_equal.0
    cmpsd
    .Lbaz_equal.0:
    sete byte [rbp + 96]
;   [prog.baz:257:14] free named register rdi
;   [prog.baz:257:14] free named register rsi
;   [prog.baz:260:5] assert(eq)
;   [prog.baz:39:6] assert(ok bool)
    func.assert..260.5:
;       [prog.baz:260:5] bind ok -> eq (address: rbp + 96)
        if.39.24.260.5:
;       [prog.baz:39:27] ? shorthand: not ok
        cmp.39.27.260.5:
        je if.39.24.260.5.end
        if.39.24.260.5.code:
;           [prog.baz:39:34] exit(1)
;           [prog.baz:39:34] allocate named register rdi
;           [prog.baz:39:39] rdi = 1
;           [prog.baz:39:39] src: folded constant '1'
            mov rdi, 1
            jmp baz_exit
;           [prog.baz:39:34] free named register rdi
        if.39.24.260.5.end:
    func.assert..260.5.end:
;   [prog.baz:262:5] arr1[2] = -1
;   [prog.baz:262:15] arr1[2] = -1
;   [prog.baz:262:15] src: folded constant '-1'
    mov dword [rbp + 72], -1
;   [prog.baz:263:5] assert(not arrays_equal(arr, arr1, 4))
;   [prog.baz:263:12] allocate scratch register -> r15
;   [prog.baz:263:12] ? shorthand: not arrays_equal(arr, arr1, 4)
    cmp.263.12:
;       [prog.baz:263:16] r15b = arrays_equal(arr, arr1, 4)
;       [prog.baz:263:16] = expression
;       [prog.baz:263:16] arrays_equal(arr, arr1, 4)
;       [prog.baz:263:29] arr
;       [prog.baz:263:34] arr1
;       [prog.baz:263:16] allocate named register rsi
;       [prog.baz:263:16] allocate named register rdi
        lea rsi, [rbp + 40]
        lea rdi, [rbp + 64]
        cmpsq
        jne .Lbaz_equal.1
        cmpsq
        .Lbaz_equal.1:
        sete r15b
;       [prog.baz:263:16] free named register rdi
;       [prog.baz:263:16] free named register rsi
    test r15b, r15b
    sete r15b
    bool.263.12.end:
;   [prog.baz:39:6] assert(ok bool)
    func.assert..263.5:
;       [prog.baz:263:5] bind ok -> r15b
        if.39.24.263.5:
;       [prog.baz:39:27] ? shorthand: not ok
        cmp.39.27.263.5:
        je if.39.24.263.5.end
        if.39.24.263.5.code:
;           [prog.baz:39:34] exit(1)
;           [prog.baz:39:34] allocate named register rdi
;           [prog.baz:39:39] rdi = 1
;           [prog.baz:39:39] src: folded constant '1'
            mov rdi, 1
            jmp baz_exit
;           [prog.baz:39:34] free named register rdi
        if.39.24.263.5.end:
    func.assert..263.5.end:
;   [prog.baz:263:12] free scratch register r15
;   [prog.baz:265:5] var arr4 = arr
;   [prog.baz:265:9] arr4: i32[4] (16 B @ [rbp + 100])
;   [prog.baz:265:9] arr4 = arr
;   [prog.baz:265:16] 2 parts, use mov
;   [prog.baz:265:16] allocate scratch register -> r15
    mov r15, qword [rbp + 40]
    mov qword [rbp + 100], r15
    mov r15, qword [rbp + 48]
    mov qword [rbp + 108], r15
;   [prog.baz:265:16] free scratch register r15
;   [prog.baz:266:5] assert(arr == arr4)
;   [prog.baz:266:12] allocate scratch register -> r15
;   [prog.baz:266:12] ? arr == arr4
    cmp.266.12:
;       [prog.baz:266:12] arr
;       [prog.baz:266:19] arr4
;       [prog.baz:266:12] allocate named register rsi
;       [prog.baz:266:12] allocate named register rdi
        lea rsi, [rbp + 40]
        lea rdi, [rbp + 100]
        cmpsq
        jne .Lbaz_equal.2
        cmpsq
        .Lbaz_equal.2:
        sete r15b
;       [prog.baz:266:12] free named register rdi
;       [prog.baz:266:12] free named register rsi
    bool.266.12.end:
;   [prog.baz:39:6] assert(ok bool)
    func.assert..266.5:
;       [prog.baz:266:5] bind ok -> r15b
        if.39.24.266.5:
;       [prog.baz:39:27] ? shorthand: not ok
        cmp.39.27.266.5:
        je if.39.24.266.5.end
        if.39.24.266.5.code:
;           [prog.baz:39:34] exit(1)
;           [prog.baz:39:34] allocate named register rdi
;           [prog.baz:39:39] rdi = 1
;           [prog.baz:39:39] src: folded constant '1'
            mov rdi, 1
            jmp baz_exit
;           [prog.baz:39:34] free named register rdi
        if.39.24.266.5.end:
    func.assert..266.5.end:
;   [prog.baz:266:12] free scratch register r15
;   [prog.baz:272:5] ix = 3
;   [prog.baz:272:10] ix = 3
;   [prog.baz:272:10] src: folded constant '3'
    mov qword [rbp + 56], 3
;   [prog.baz:273:5] var tmp = ~inv(arr[ix - 1])
;   [prog.baz:273:9] tmp: i32 (4 B @ [rbp + 116])
;   [prog.baz:273:9] tmp = ~inv(arr[ix - 1])
;   [prog.baz:273:16] tmp = ~inv(arr[ix - 1])
;   [prog.baz:273:16] = expression
;   [prog.baz:273:16] ~inv(arr[ix - 1])
;   [prog.baz:273:24] allocate scratch register -> r15
;   [prog.baz:273:24] set array index
;   [prog.baz:273:24] ix
    mov r15, qword [rbp + 56]
;   [prog.baz:273:29] r15 - 1
;   [prog.baz:273:29] src: folded constant '- 1'
    dec r15
    jo baz_overflow_line_273
;   [prog.baz:273:24] bounds check begin
;   [prog.baz:273:24] lower bound
;   [prog.baz:273:24] r15 lower bound covered by the unsigned upper bound
;   [prog.baz:273:24] upper bound
    cmp r15, 4
    jae baz_bounds_line_273
;   [prog.baz:273:24] bounds check end
;   [prog.baz:73:6] inv(i i32) res i32
    func.inv..273.16:
;       [prog.baz:273:16] bind res -> tmp (address: rbp + 116)
;       [prog.baz:273:16] bind i -> arr[ix - 1] (address: rbp + r15 * 4 + 40)
;       [prog.baz:74:5] res = ~i
;       [prog.baz:74:11] kept the first of two versions of 3 and 3 instructions, the first of equal sizes
;       [prog.baz:74:12] ~i
;       [prog.baz:74:12] allocate scratch register -> r14
        mov r14d, dword [rbp + r15 * 4 + 40]
        mov dword [rbp + 116], r14d
;       [prog.baz:74:12] free scratch register r14
        not dword [rbp + 116]
    func.inv..273.16.end:
;   [prog.baz:273:24] free scratch register r15
    not dword [rbp + 116]
;   [prog.baz:274:5] arr[ix] = tmp
;   [prog.baz:274:9] allocate scratch register -> r15
;   [prog.baz:274:9] set array index
;   [prog.baz:274:9] ix
    mov r15, qword [rbp + 56]
;   [prog.baz:274:9] bounds check begin
;   [prog.baz:274:9] lower bound
;   [prog.baz:274:9] r15 lower bound covered by the unsigned upper bound
;   [prog.baz:274:9] upper bound
    cmp r15, 4
    jae baz_bounds_line_274
;   [prog.baz:274:9] bounds check end
;   [prog.baz:274:15] tmp
;   [prog.baz:274:15] allocate scratch register -> r14
    mov r14d, dword [rbp + 116]
    mov dword [rbp + r15 * 4 + 40], r14d
;   [prog.baz:274:15] free scratch register r14
;   [prog.baz:274:9] free scratch register r15
;   [prog.baz:275:5] assert(arr[ix] == 2)
;   [prog.baz:275:12] allocate scratch register -> r15
;   [prog.baz:275:12] ? arr[ix] == 2
    cmp.275.12:
;   [prog.baz:275:16] allocate scratch register -> r14
;   [prog.baz:275:16] set array index
;   [prog.baz:275:16] ix
    mov r14, qword [rbp + 56]
;   [prog.baz:275:16] bounds check begin
;   [prog.baz:275:16] lower bound
;   [prog.baz:275:16] r14 lower bound covered by the unsigned upper bound
;   [prog.baz:275:16] upper bound
    cmp r14, 4
    jae baz_bounds_line_275
;   [prog.baz:275:16] bounds check end
    cmp dword [rbp + r14 * 4 + 40], 2
    sete r15b
;   [prog.baz:275:16] free scratch register r14
    bool.275.12.end:
;   [prog.baz:39:6] assert(ok bool)
    func.assert..275.5:
;       [prog.baz:275:5] bind ok -> r15b
        if.39.24.275.5:
;       [prog.baz:39:27] ? shorthand: not ok
        cmp.39.27.275.5:
        je if.39.24.275.5.end
        if.39.24.275.5.code:
;           [prog.baz:39:34] exit(1)
;           [prog.baz:39:34] allocate named register rdi
;           [prog.baz:39:39] rdi = 1
;           [prog.baz:39:39] src: folded constant '1'
            mov rdi, 1
            jmp baz_exit
;           [prog.baz:39:34] free named register rdi
        if.39.24.275.5.end:
    func.assert..275.5.end:
;   [prog.baz:275:12] free scratch register r15
;   [prog.baz:277:5] faz(arr)
;   [prog.baz:79:6] faz(arg mut i32[])
    func.faz..277.5:
;       [prog.baz:277:5] bind arg -> arr (address: rbp + 40)
;       [prog.baz:80:5] arg[1] = 0xfe
;       [prog.baz:80:14] arg[1] = 254
;       [prog.baz:80:14] src: folded constant '0xfe'
        mov dword [rbp + 44], 254
    func.faz..277.5.end:
;   [prog.baz:278:5] assert(arr[1] == 0xfe)
;   [prog.baz:278:12] allocate scratch register -> r15
;   [prog.baz:278:12] ? arr[1] == 0xfe
    cmp.278.12:
    cmp dword [rbp + 44], 254
    sete r15b
    bool.278.12.end:
;   [prog.baz:39:6] assert(ok bool)
    func.assert..278.5:
;       [prog.baz:278:5] bind ok -> r15b
        if.39.24.278.5:
;       [prog.baz:39:27] ? shorthand: not ok
        cmp.39.27.278.5:
        je if.39.24.278.5.end
        if.39.24.278.5.code:
;           [prog.baz:39:34] exit(1)
;           [prog.baz:39:34] allocate named register rdi
;           [prog.baz:39:39] rdi = 1
;           [prog.baz:39:39] src: folded constant '1'
            mov rdi, 1
            jmp baz_exit
;           [prog.baz:39:34] free named register rdi
        if.39.24.278.5.end:
    func.assert..278.5.end:
;   [prog.baz:278:12] free scratch register r15
;   [prog.baz:280:5] var arr3 = []{ 3, 5 }
;   [prog.baz:280:9] arr3: i64[2] (16 B @ [rbp + 120])
;   [prog.baz:280:9] arr3 = []{ 3, 5 }
;   [prog.baz:280:18] size <= 16 B, use immediates
    mov qword [rbp + 120], 3
    mov qword [rbp + 128], 5
;   [prog.baz:281:5] foo arr3
;   [prog.baz:281:9] allocate scratch register -> r15
;   [prog.baz:281:9] initialize iterator e
    lea r15, [rbp + 120]
;   [prog.baz:281:5] allocate scratch register -> r14
;   [prog.baz:281:9] e: i64 (@ [r15])
;   [prog.baz:281:9] i: i64 (r14)
;   [prog.baz:281:9] const n = 2
;   [prog.baz:281:5] initialize counter i
    xor r14d, r14d
    foo.281.5:
;       [prog.baz:282:9] e = e + i + n
;       [prog.baz:282:13] kept the first of two versions of 4 and 6 instructions, the smaller
;       [prog.baz:282:13] e
;       [prog.baz:282:17] e + i
;       [prog.baz:282:17] src: operand
        add qword [r15], r14
        jo baz_overflow_line_282
;       [prog.baz:282:21] e + 2
;       [prog.baz:282:21] src: folded constant '+ n'
        add qword [r15], 2
        jo baz_overflow_line_282
        foo.281.5.continue:
            add r15, 8
            inc r14
            cmp r14, 2
            jne foo.281.5
    foo.281.5.end:
;   [prog.baz:281:5] free scratch register r14
;   [prog.baz:281:9] free scratch register r15
;   [prog.baz:284:5] assert(arr3[0] == 3 + 0 + 2)
;   [prog.baz:284:12] allocate scratch register -> r15
;   [prog.baz:284:12] ? arr3[0] == 3 + 0 + 2
    cmp.284.12:
;   [prog.baz:284:23] src: folded constant '3 + 0 + 2'
    cmp qword [rbp + 120], 5
    sete r15b
    bool.284.12.end:
;   [prog.baz:39:6] assert(ok bool)
    func.assert..284.5:
;       [prog.baz:284:5] bind ok -> r15b
        if.39.24.284.5:
;       [prog.baz:39:27] ? shorthand: not ok
        cmp.39.27.284.5:
        je if.39.24.284.5.end
        if.39.24.284.5.code:
;           [prog.baz:39:34] exit(1)
;           [prog.baz:39:34] allocate named register rdi
;           [prog.baz:39:39] rdi = 1
;           [prog.baz:39:39] src: folded constant '1'
            mov rdi, 1
            jmp baz_exit
;           [prog.baz:39:34] free named register rdi
        if.39.24.284.5.end:
    func.assert..284.5.end:
;   [prog.baz:284:12] free scratch register r15
;   [prog.baz:285:5] assert(arr3[1] == 5 + 1 + 2)
;   [prog.baz:285:12] allocate scratch register -> r15
;   [prog.baz:285:12] ? arr3[1] == 5 + 1 + 2
    cmp.285.12:
;   [prog.baz:285:23] src: folded constant '5 + 1 + 2'
    cmp qword [rbp + 128], 8
    sete r15b
    bool.285.12.end:
;   [prog.baz:39:6] assert(ok bool)
    func.assert..285.5:
;       [prog.baz:285:5] bind ok -> r15b
        if.39.24.285.5:
;       [prog.baz:39:27] ? shorthand: not ok
        cmp.39.27.285.5:
        je if.39.24.285.5.end
        if.39.24.285.5.code:
;           [prog.baz:39:34] exit(1)
;           [prog.baz:39:34] allocate named register rdi
;           [prog.baz:39:39] rdi = 1
;           [prog.baz:39:39] src: folded constant '1'
            mov rdi, 1
            jmp baz_exit
;           [prog.baz:39:34] free named register rdi
        if.39.24.285.5.end:
    func.assert..285.5.end:
;   [prog.baz:285:12] free scratch register r15
;   [prog.baz:291:5] var p = point
;   [prog.baz:291:9] p: point (16 B @ [rbp + 136])
;   [prog.baz:291:9] p = point
;   [prog.baz:291:13] zero remaining fields and padding: 16 B
;   [prog.baz:291:13] 2 parts, use mov
    mov qword [rbp + 136], 0
    mov qword [rbp + 144], 0
;   [prog.baz:293:7] p.fooz()
;   [prog.baz:48:10] mut point.fooz()
    func.point.fooz..293.7:
;       [prog.baz:293:7] bind self -> p (address: rbp + 136)
;       [prog.baz:49:5] self.x = 0b10
;       [prog.baz:49:14] self.x = 2
;       [prog.baz:49:14] src: folded constant '0b10'
        mov qword [rbp + 136], 2
;       [prog.baz:50:5] self.y = 0xb
;       [prog.baz:50:14] self.y = 11
;       [prog.baz:50:14] src: folded constant '0xb'
        mov qword [rbp + 144], 11
    func.point.fooz..293.7.end:
;   [prog.baz:296:5] assert(p.x == 2)
;   [prog.baz:296:12] allocate scratch register -> r15
;   [prog.baz:296:12] ? p.x == 2
    cmp.296.12:
    cmp qword [rbp + 136], 2
    sete r15b
    bool.296.12.end:
;   [prog.baz:39:6] assert(ok bool)
    func.assert..296.5:
;       [prog.baz:296:5] bind ok -> r15b
        if.39.24.296.5:
;       [prog.baz:39:27] ? shorthand: not ok
        cmp.39.27.296.5:
        je if.39.24.296.5.end
        if.39.24.296.5.code:
;           [prog.baz:39:34] exit(1)
;           [prog.baz:39:34] allocate named register rdi
;           [prog.baz:39:39] rdi = 1
;           [prog.baz:39:39] src: folded constant '1'
            mov rdi, 1
            jmp baz_exit
;           [prog.baz:39:34] free named register rdi
        if.39.24.296.5.end:
    func.assert..296.5.end:
;   [prog.baz:296:12] free scratch register r15
;   [prog.baz:297:5] assert(p.y == 0xb)
;   [prog.baz:297:12] allocate scratch register -> r15
;   [prog.baz:297:12] ? p.y == 0xb
    cmp.297.12:
    cmp qword [rbp + 144], 11
    sete r15b
    bool.297.12.end:
;   [prog.baz:39:6] assert(ok bool)
    func.assert..297.5:
;       [prog.baz:297:5] bind ok -> r15b
        if.39.24.297.5:
;       [prog.baz:39:27] ? shorthand: not ok
        cmp.39.27.297.5:
        je if.39.24.297.5.end
        if.39.24.297.5.code:
;           [prog.baz:39:34] exit(1)
;           [prog.baz:39:34] allocate named register rdi
;           [prog.baz:39:39] rdi = 1
;           [prog.baz:39:39] src: folded constant '1'
            mov rdi, 1
            jmp baz_exit
;           [prog.baz:39:34] free named register rdi
        if.39.24.297.5.end:
    func.assert..297.5.end:
;   [prog.baz:297:12] free scratch register r15
;   [prog.baz:299:5] var q = p
;   [prog.baz:299:9] q: point (16 B @ [rbp + 152])
;   [prog.baz:299:9] q = p
;   [prog.baz:299:13] 2 parts, use mov
;   [prog.baz:299:13] allocate scratch register -> r15
    mov r15, qword [rbp + 136]
    mov qword [rbp + 152], r15
    mov r15, qword [rbp + 144]
    mov qword [rbp + 160], r15
;   [prog.baz:299:13] free scratch register r15
;   [prog.baz:302:5] assert(p == q)
;   [prog.baz:302:12] allocate scratch register -> r15
;   [prog.baz:302:12] ? p == q
    cmp.302.12:
;       [prog.baz:302:12] p
;       [prog.baz:302:17] q
;       [prog.baz:302:12] allocate named register rsi
;       [prog.baz:302:12] allocate named register rdi
        lea rsi, [rbp + 136]
        lea rdi, [rbp + 152]
        cmpsq
        jne .Lbaz_equal.3
        cmpsq
        .Lbaz_equal.3:
        sete r15b
;       [prog.baz:302:12] free named register rdi
;       [prog.baz:302:12] free named register rsi
    bool.302.12.end:
;   [prog.baz:39:6] assert(ok bool)
    func.assert..302.5:
;       [prog.baz:302:5] bind ok -> r15b
        if.39.24.302.5:
;       [prog.baz:39:27] ? shorthand: not ok
        cmp.39.27.302.5:
        je if.39.24.302.5.end
        if.39.24.302.5.code:
;           [prog.baz:39:34] exit(1)
;           [prog.baz:39:34] allocate named register rdi
;           [prog.baz:39:39] rdi = 1
;           [prog.baz:39:39] src: folded constant '1'
            mov rdi, 1
            jmp baz_exit
;           [prog.baz:39:34] free named register rdi
        if.39.24.302.5.end:
    func.assert..302.5.end:
;   [prog.baz:302:12] free scratch register r15
;   [prog.baz:306:5] q.x = 3
;   [prog.baz:306:11] q.x = 3
;   [prog.baz:306:11] src: folded constant '3'
    mov qword [rbp + 152], 3
;   [prog.baz:307:5] assert(p != q)
;   [prog.baz:307:12] allocate scratch register -> r15
;   [prog.baz:307:12] ? p != q
    cmp.307.12:
;       [prog.baz:307:12] p
;       [prog.baz:307:17] q
;       [prog.baz:307:12] allocate named register rsi
;       [prog.baz:307:12] allocate named register rdi
        lea rsi, [rbp + 136]
        lea rdi, [rbp + 152]
        cmpsq
        jne .Lbaz_equal.4
        cmpsq
        .Lbaz_equal.4:
        setne r15b
;       [prog.baz:307:12] free named register rdi
;       [prog.baz:307:12] free named register rsi
    bool.307.12.end:
;   [prog.baz:39:6] assert(ok bool)
    func.assert..307.5:
;       [prog.baz:307:5] bind ok -> r15b
        if.39.24.307.5:
;       [prog.baz:39:27] ? shorthand: not ok
        cmp.39.27.307.5:
        jne if.39.24.307.5.end
        if.39.24.307.5.code:
;           [prog.baz:39:34] exit(1)
;           [prog.baz:39:34] allocate named register rdi
;           [prog.baz:39:39] rdi = 1
;           [prog.baz:39:39] src: folded constant '1'
            mov rdi, 1
            jmp baz_exit
;           [prog.baz:39:34] free named register rdi
        if.39.24.307.5.end:
    func.assert..307.5.end:
;   [prog.baz:307:12] free scratch register r15
;   [prog.baz:309:5] var i = 0
;   [prog.baz:309:9] i: i64 (8 B @ [rbp + 168])
;   [prog.baz:309:9] i = 0
;   [prog.baz:309:13] i = 0
;   [prog.baz:309:13] src: folded constant '0'
    mov qword [rbp + 168], 0
;   [prog.baz:310:5] bar(i)
;   [prog.baz:60:6] bar(arg mut)
    func.bar..310.5:
;       [prog.baz:310:5] bind arg -> i (address: rbp + 168)
        if.61.5.310.5:
;       [prog.baz:61:8] ? arg == 0
        cmp.61.8.310.5:
        cmp qword [rbp + 168], 0
        je func.bar..310.5.end
        if.61.5.310.5.code:
;           [prog.baz:61:17] return
        if.61.5.310.5.end:
;       [prog.baz:62:5] arg = 0xff
;       [prog.baz:62:11] arg = 255
;       [prog.baz:62:11] src: folded constant '0xff'
        mov qword [rbp + 168], 255
    func.bar..310.5.end:
;   [prog.baz:311:5] assert(i == 0)
;   [prog.baz:311:12] allocate scratch register -> r15
;   [prog.baz:311:12] ? i == 0
    cmp.311.12:
    cmp qword [rbp + 168], 0
    sete r15b
    bool.311.12.end:
;   [prog.baz:39:6] assert(ok bool)
    func.assert..311.5:
;       [prog.baz:311:5] bind ok -> r15b
        if.39.24.311.5:
;       [prog.baz:39:27] ? shorthand: not ok
        cmp.39.27.311.5:
        je if.39.24.311.5.end
        if.39.24.311.5.code:
;           [prog.baz:39:34] exit(1)
;           [prog.baz:39:34] allocate named register rdi
;           [prog.baz:39:39] rdi = 1
;           [prog.baz:39:39] src: folded constant '1'
            mov rdi, 1
            jmp baz_exit
;           [prog.baz:39:34] free named register rdi
        if.39.24.311.5.end:
    func.assert..311.5.end:
;   [prog.baz:311:12] free scratch register r15
;   [prog.baz:313:5] i = 1
;   [prog.baz:313:9] i = 1
;   [prog.baz:313:9] src: folded constant '1'
    mov qword [rbp + 168], 1
;   [prog.baz:314:5] bar(i)
;   [prog.baz:60:6] bar(arg mut)
    func.bar..314.5:
;       [prog.baz:314:5] bind arg -> i (address: rbp + 168)
        if.61.5.314.5:
;       [prog.baz:61:8] ? arg == 0
        cmp.61.8.314.5:
        cmp qword [rbp + 168], 0
        je func.bar..314.5.end
        if.61.5.314.5.code:
;           [prog.baz:61:17] return
        if.61.5.314.5.end:
;       [prog.baz:62:5] arg = 0xff
;       [prog.baz:62:11] arg = 255
;       [prog.baz:62:11] src: folded constant '0xff'
        mov qword [rbp + 168], 255
    func.bar..314.5.end:
;   [prog.baz:315:5] assert(i == 0xff)
;   [prog.baz:315:12] allocate scratch register -> r15
;   [prog.baz:315:12] ? i == 0xff
    cmp.315.12:
    cmp qword [rbp + 168], 255
    sete r15b
    bool.315.12.end:
;   [prog.baz:39:6] assert(ok bool)
    func.assert..315.5:
;       [prog.baz:315:5] bind ok -> r15b
        if.39.24.315.5:
;       [prog.baz:39:27] ? shorthand: not ok
        cmp.39.27.315.5:
        je if.39.24.315.5.end
        if.39.24.315.5.code:
;           [prog.baz:39:34] exit(1)
;           [prog.baz:39:34] allocate named register rdi
;           [prog.baz:39:39] rdi = 1
;           [prog.baz:39:39] src: folded constant '1'
            mov rdi, 1
            jmp baz_exit
;           [prog.baz:39:34] free named register rdi
        if.39.24.315.5.end:
    func.assert..315.5.end:
;   [prog.baz:315:12] free scratch register r15
;   [prog.baz:317:5] var j = 1
;   [prog.baz:317:9] j: i64 (8 B @ [rbp + 176])
;   [prog.baz:317:9] j = 1
;   [prog.baz:317:13] j = 1
;   [prog.baz:317:13] src: folded constant '1'
    mov qword [rbp + 176], 1
;   [prog.baz:318:5] var k = baz(j)
;   [prog.baz:318:9] k: i64 (8 B @ [rbp + 184])
;   [prog.baz:318:9] k = baz(j)
;   [prog.baz:318:13] k = baz(j)
;   [prog.baz:318:13] = expression
;   [prog.baz:318:13] baz(j)
;   [prog.baz:67:6] baz(arg) res
    func.baz..318.13:
;       [prog.baz:318:13] bind res -> k (address: rbp + 184)
;       [prog.baz:318:13] bind arg -> j (address: rbp + 176)
;       [prog.baz:68:5] res = arg * 2
;       [prog.baz:68:11] kept the second of two versions of 6 and 4 instructions, the smaller
;       [prog.baz:68:11] allocate scratch register -> r15
;       [prog.baz:68:11] arg
        mov r15, qword [rbp + 176]
;       [prog.baz:68:17] r15 * 2
;       [prog.baz:68:17] src: folded constant '* 2'
        imul r15, 2
        jo baz_overflow_line_68
        mov qword [rbp + 184], r15
;       [prog.baz:68:11] free scratch register r15
    func.baz..318.13.end:
;   [prog.baz:319:5] assert(k == 2)
;   [prog.baz:319:12] allocate scratch register -> r15
;   [prog.baz:319:12] ? k == 2
    cmp.319.12:
    cmp qword [rbp + 184], 2
    sete r15b
    bool.319.12.end:
;   [prog.baz:39:6] assert(ok bool)
    func.assert..319.5:
;       [prog.baz:319:5] bind ok -> r15b
        if.39.24.319.5:
;       [prog.baz:39:27] ? shorthand: not ok
        cmp.39.27.319.5:
        je if.39.24.319.5.end
        if.39.24.319.5.code:
;           [prog.baz:39:34] exit(1)
;           [prog.baz:39:34] allocate named register rdi
;           [prog.baz:39:39] rdi = 1
;           [prog.baz:39:39] src: folded constant '1'
            mov rdi, 1
            jmp baz_exit
;           [prog.baz:39:34] free named register rdi
        if.39.24.319.5.end:
    func.assert..319.5.end:
;   [prog.baz:319:12] free scratch register r15
;   [prog.baz:321:5] k = baz(1)
;   [prog.baz:321:9] k = baz(1)
;   [prog.baz:321:9] = expression
;   [prog.baz:321:9] baz(1)
;   [prog.baz:67:6] baz(arg) res
    func.baz..321.9:
;       [prog.baz:321:9] bind res -> k (address: rbp + 184)
;       [prog.baz:321:9] bind arg -> 1
;       [prog.baz:68:5] res = arg * 2
;       [prog.baz:68:11] res = 2
;       [prog.baz:68:11] src: folded constant 'arg * 2'
        mov qword [rbp + 184], 2
    func.baz..321.9.end:
;   [prog.baz:322:5] assert(k == 2)
;   [prog.baz:322:12] allocate scratch register -> r15
;   [prog.baz:322:12] ? k == 2
    cmp.322.12:
    cmp qword [rbp + 184], 2
    sete r15b
    bool.322.12.end:
;   [prog.baz:39:6] assert(ok bool)
    func.assert..322.5:
;       [prog.baz:322:5] bind ok -> r15b
        if.39.24.322.5:
;       [prog.baz:39:27] ? shorthand: not ok
        cmp.39.27.322.5:
        je if.39.24.322.5.end
        if.39.24.322.5.code:
;           [prog.baz:39:34] exit(1)
;           [prog.baz:39:34] allocate named register rdi
;           [prog.baz:39:39] rdi = 1
;           [prog.baz:39:39] src: folded constant '1'
            mov rdi, 1
            jmp baz_exit
;           [prog.baz:39:34] free named register rdi
        if.39.24.322.5.end:
    func.assert..322.5.end:
;   [prog.baz:322:12] free scratch register r15
;   [prog.baz:324:5] var five = 5
;   [prog.baz:324:9] five: i64 (8 B @ [rbp + 192])
;   [prog.baz:324:9] five = 5
;   [prog.baz:324:16] five = 5
;   [prog.baz:324:16] src: folded constant '5'
    mov qword [rbp + 192], 5
;   [prog.baz:325:5] var f = factorial(five)
;   [prog.baz:325:9] f: i64 (8 B @ [rbp + 200])
;   [prog.baz:325:9] f = factorial(five)
;   [prog.baz:325:13] f = factorial(five)
;   [prog.baz:325:13] = expression
;   [prog.baz:325:13] factorial(five)
;   [prog.baz:325:13] frame capacity check begin
;   [prog.baz:325:13] callee storage starts after the caller's storage (rbp + 208)
;   [prog.baz:325:13] allocate scratch register -> r15
    mov r15, strict qword vars.end - size.func.factorial - 208
    cmp r15, rbp
    jl baz_frame_overflow
;   [prog.baz:325:13] frame capacity check end
;   [prog.baz:325:13] free scratch register r15
;   [prog.baz:325:13] result address in callee frame
;   [prog.baz:325:13] allocate scratch register -> r15
    lea r15, [rbp + 200]
    mov qword [rbp + 208], r15
;   [prog.baz:325:13] free scratch register r15
;   [prog.baz:325:13] address of argument 'five' to parameter 'n'
;   [prog.baz:325:13] allocate scratch register -> r15
    lea r15, [rbp + 192]
    mov qword [rbp + 216], r15
;   [prog.baz:325:13] free scratch register r15
;   [prog.baz:325:13] set function frame base
    lea rbx, [rbp + 208]
    call func.factorial
;   [prog.baz:326:5] assert(f == 120)
;   [prog.baz:326:12] allocate scratch register -> r15
;   [prog.baz:326:12] ? f == 120
    cmp.326.12:
    cmp qword [rbp + 200], 120
    sete r15b
    bool.326.12.end:
;   [prog.baz:39:6] assert(ok bool)
    func.assert..326.5:
;       [prog.baz:326:5] bind ok -> r15b
        if.39.24.326.5:
;       [prog.baz:39:27] ? shorthand: not ok
        cmp.39.27.326.5:
        je if.39.24.326.5.end
        if.39.24.326.5.code:
;           [prog.baz:39:34] exit(1)
;           [prog.baz:39:34] allocate named register rdi
;           [prog.baz:39:39] rdi = 1
;           [prog.baz:39:39] src: folded constant '1'
            mov rdi, 1
            jmp baz_exit
;           [prog.baz:39:34] free named register rdi
        if.39.24.326.5.end:
    func.assert..326.5.end:
;   [prog.baz:326:12] free scratch register r15
;   [prog.baz:328:5] var p0 = point{baz(3), 0}
;   [prog.baz:328:9] p0: point (16 B @ [rbp + 208])
;   [prog.baz:328:9] p0 = point{baz(3), 0}
;   [prog.baz:328:20] copy field 'x'
;   [prog.baz:328:20] p0.x = baz(3)
;   [prog.baz:328:20] = expression
;   [prog.baz:328:20] baz(3)
;   [prog.baz:67:6] baz(arg) res
    func.baz..328.20:
;       [prog.baz:328:20] bind res -> p0.x (address: rbp + 208)
;       [prog.baz:328:20] bind arg -> 3
;       [prog.baz:68:5] res = arg * 2
;       [prog.baz:68:11] res = 6
;       [prog.baz:68:11] src: folded constant 'arg * 2'
        mov qword [rbp + 208], 6
    func.baz..328.20.end:
;   [prog.baz:328:28] copy field 'y'
;   [prog.baz:328:28] p0.y = 0
;   [prog.baz:328:28] src: folded constant '0'
    mov qword [rbp + 216], 0
;   [prog.baz:329:5] assert(p0.x == 6)
;   [prog.baz:329:12] allocate scratch register -> r15
;   [prog.baz:329:12] ? p0.x == 6
    cmp.329.12:
    cmp qword [rbp + 208], 6
    sete r15b
    bool.329.12.end:
;   [prog.baz:39:6] assert(ok bool)
    func.assert..329.5:
;       [prog.baz:329:5] bind ok -> r15b
        if.39.24.329.5:
;       [prog.baz:39:27] ? shorthand: not ok
        cmp.39.27.329.5:
        je if.39.24.329.5.end
        if.39.24.329.5.code:
;           [prog.baz:39:34] exit(1)
;           [prog.baz:39:34] allocate named register rdi
;           [prog.baz:39:39] rdi = 1
;           [prog.baz:39:39] src: folded constant '1'
            mov rdi, 1
            jmp baz_exit
;           [prog.baz:39:34] free named register rdi
        if.39.24.329.5.end:
    func.assert..329.5.end:
;   [prog.baz:329:12] free scratch register r15
;   [prog.baz:331:5] var pt = point.at(-1, -2)
;   [prog.baz:331:9] pt: point (16 B @ [rbp + 224])
;   [prog.baz:331:9] pt = point.at(-1, -2)
;   [prog.baz:331:14] point.at(-1, -2)
;   [prog.baz:109:6] point.at(x, y) self
    func.point.at..331.14:
;       [prog.baz:331:14] bind self -> pt (address: rbp + 224)
;       [prog.baz:331:14] bind x -> -1
;       [prog.baz:331:14] bind y -> -2
;       [prog.baz:110:5] self.x = x
;       [prog.baz:110:14] self.x = -1
;       [prog.baz:110:14] src: folded constant 'x'
        mov qword [rbp + 224], -1
;       [prog.baz:111:5] self.y = y
;       [prog.baz:111:14] self.y = -2
;       [prog.baz:111:14] src: folded constant 'y'
        mov qword [rbp + 232], -2
    func.point.at..331.14.end:
;   [prog.baz:335:5] assert(pt.x == -1)
;   [prog.baz:335:12] allocate scratch register -> r15
;   [prog.baz:335:12] ? pt.x == -1
    cmp.335.12:
    cmp qword [rbp + 224], -1
    sete r15b
    bool.335.12.end:
;   [prog.baz:39:6] assert(ok bool)
    func.assert..335.5:
;       [prog.baz:335:5] bind ok -> r15b
        if.39.24.335.5:
;       [prog.baz:39:27] ? shorthand: not ok
        cmp.39.27.335.5:
        je if.39.24.335.5.end
        if.39.24.335.5.code:
;           [prog.baz:39:34] exit(1)
;           [prog.baz:39:34] allocate named register rdi
;           [prog.baz:39:39] rdi = 1
;           [prog.baz:39:39] src: folded constant '1'
            mov rdi, 1
            jmp baz_exit
;           [prog.baz:39:34] free named register rdi
        if.39.24.335.5.end:
    func.assert..335.5.end:
;   [prog.baz:335:12] free scratch register r15
;   [prog.baz:336:5] assert(pt.y == -2)
;   [prog.baz:336:12] allocate scratch register -> r15
;   [prog.baz:336:12] ? pt.y == -2
    cmp.336.12:
    cmp qword [rbp + 232], -2
    sete r15b
    bool.336.12.end:
;   [prog.baz:39:6] assert(ok bool)
    func.assert..336.5:
;       [prog.baz:336:5] bind ok -> r15b
        if.39.24.336.5:
;       [prog.baz:39:27] ? shorthand: not ok
        cmp.39.27.336.5:
        je if.39.24.336.5.end
        if.39.24.336.5.code:
;           [prog.baz:39:34] exit(1)
;           [prog.baz:39:34] allocate named register rdi
;           [prog.baz:39:39] rdi = 1
;           [prog.baz:39:39] src: folded constant '1'
            mov rdi, 1
            jmp baz_exit
;           [prog.baz:39:34] free named register rdi
        if.39.24.336.5.end:
    func.assert..336.5.end:
;   [prog.baz:336:12] free scratch register r15
;   [prog.baz:338:8] pt.x(2)
;   [prog.baz:115:10] mut point.x(x)
    func.point.x..338.8:
;       [prog.baz:338:8] bind self -> pt (address: rbp + 224)
;       [prog.baz:338:8] bind x -> 2
;       [prog.baz:116:5] self.x = x
;       [prog.baz:116:14] self.x = 2
;       [prog.baz:116:14] src: folded constant 'x'
        mov qword [rbp + 224], 2
    func.point.x..338.8.end:
;   [prog.baz:339:5] assert(pt.x == 2)
;   [prog.baz:339:12] allocate scratch register -> r15
;   [prog.baz:339:12] ? pt.x == 2
    cmp.339.12:
    cmp qword [rbp + 224], 2
    sete r15b
    bool.339.12.end:
;   [prog.baz:39:6] assert(ok bool)
    func.assert..339.5:
;       [prog.baz:339:5] bind ok -> r15b
        if.39.24.339.5:
;       [prog.baz:39:27] ? shorthand: not ok
        cmp.39.27.339.5:
        je if.39.24.339.5.end
        if.39.24.339.5.code:
;           [prog.baz:39:34] exit(1)
;           [prog.baz:39:34] allocate named register rdi
;           [prog.baz:39:39] rdi = 1
;           [prog.baz:39:39] src: folded constant '1'
            mov rdi, 1
            jmp baz_exit
;           [prog.baz:39:34] free named register rdi
        if.39.24.339.5.end:
    func.assert..339.5.end:
;   [prog.baz:339:12] free scratch register r15
;   [prog.baz:340:5] assert(pt.sum() == 0)
;   [prog.baz:340:12] allocate scratch register -> r15
;   [prog.baz:340:12] ? pt.sum() == 0
    cmp.340.12:
;   [prog.baz:340:12] allocate scratch register -> r14
;       [prog.baz:340:15] r14 = pt.sum()
;       [prog.baz:340:15] = expression
;       [prog.baz:340:15] pt.sum()
;       [prog.baz:55:6] point.sum() res
        func.point.sum..340.15:
;           [prog.baz:340:15] bind res -> r14
;           [prog.baz:340:15] bind self -> pt (address: rbp + 224)
;           [prog.baz:56:5] res = self.x + self.y
;           [prog.baz:56:11] self.x
            mov r14, qword [rbp + 224]
;           [prog.baz:56:20] res + self.y
;           [prog.baz:56:20] src: operand
            add r14, qword [rbp + 232]
            jo baz_overflow_line_56
        func.point.sum..340.15.end:
    test r14, r14
    sete r15b
;   [prog.baz:340:12] free scratch register r14
    bool.340.12.end:
;   [prog.baz:39:6] assert(ok bool)
    func.assert..340.5:
;       [prog.baz:340:5] bind ok -> r15b
        if.39.24.340.5:
;       [prog.baz:39:27] ? shorthand: not ok
        cmp.39.27.340.5:
        je if.39.24.340.5.end
        if.39.24.340.5.code:
;           [prog.baz:39:34] exit(1)
;           [prog.baz:39:34] allocate named register rdi
;           [prog.baz:39:39] rdi = 1
;           [prog.baz:39:39] src: folded constant '1'
            mov rdi, 1
            jmp baz_exit
;           [prog.baz:39:34] free named register rdi
        if.39.24.340.5.end:
    func.assert..340.5.end:
;   [prog.baz:340:12] free scratch register r15
;   [prog.baz:342:5] var x = 1
;   [prog.baz:342:9] x: i64 (8 B @ [rbp + 240])
;   [prog.baz:342:9] x = 1
;   [prog.baz:342:13] x = 1
;   [prog.baz:342:13] src: folded constant '1'
    mov qword [rbp + 240], 1
;   [prog.baz:343:5] var y = 2
;   [prog.baz:343:9] y: i64 (8 B @ [rbp + 248])
;   [prog.baz:343:9] y = 2
;   [prog.baz:343:13] y = 2
;   [prog.baz:343:13] src: folded constant '2'
    mov qword [rbp + 248], 2
;   [prog.baz:345:5] var o1 = object{{x * 10, y}, 0xff0000}
;   [prog.baz:345:9] o1: object (24 B @ [rbp + 256])
;   [prog.baz:345:9] o1 = object{{x * 10, y}, 0xff0000}
;   [prog.baz:345:21] copy field 'pos'
;   [prog.baz:345:22] copy field 'x'
;   [prog.baz:345:22] kept the second of two versions of 6 and 4 instructions, the smaller
;   [prog.baz:345:22] allocate scratch register -> r15
;   [prog.baz:345:22] x
    mov r15, qword [rbp + 240]
;   [prog.baz:345:26] r15 * 10
;   [prog.baz:345:26] src: folded constant '* 10'
    imul r15, 10
    jo baz_overflow_line_345
    mov qword [rbp + 256], r15
;   [prog.baz:345:22] free scratch register r15
;   [prog.baz:345:30] copy field 'y'
;   [prog.baz:345:30] y
;   [prog.baz:345:30] allocate scratch register -> r15
    mov r15, qword [rbp + 248]
    mov qword [rbp + 264], r15
;   [prog.baz:345:30] free scratch register r15
;   [prog.baz:345:34] copy field 'color'
;   [prog.baz:345:34] o1.color = 16711680
;   [prog.baz:345:34] src: folded constant '0xff0000'
    mov dword [rbp + 272], 16711680
;   [prog.baz:345:14] zero padding: 4 B
;   [prog.baz:345:14] 1 part, use mov
    mov dword [rbp + 276], 0
;   [prog.baz:346:5] assert(o1.pos.x == 10)
;   [prog.baz:346:12] allocate scratch register -> r15
;   [prog.baz:346:12] ? o1.pos.x == 10
    cmp.346.12:
    cmp qword [rbp + 256], 10
    sete r15b
    bool.346.12.end:
;   [prog.baz:39:6] assert(ok bool)
    func.assert..346.5:
;       [prog.baz:346:5] bind ok -> r15b
        if.39.24.346.5:
;       [prog.baz:39:27] ? shorthand: not ok
        cmp.39.27.346.5:
        je if.39.24.346.5.end
        if.39.24.346.5.code:
;           [prog.baz:39:34] exit(1)
;           [prog.baz:39:34] allocate named register rdi
;           [prog.baz:39:39] rdi = 1
;           [prog.baz:39:39] src: folded constant '1'
            mov rdi, 1
            jmp baz_exit
;           [prog.baz:39:34] free named register rdi
        if.39.24.346.5.end:
    func.assert..346.5.end:
;   [prog.baz:346:12] free scratch register r15
;   [prog.baz:347:5] assert(o1.pos.y == 2)
;   [prog.baz:347:12] allocate scratch register -> r15
;   [prog.baz:347:12] ? o1.pos.y == 2
    cmp.347.12:
    cmp qword [rbp + 264], 2
    sete r15b
    bool.347.12.end:
;   [prog.baz:39:6] assert(ok bool)
    func.assert..347.5:
;       [prog.baz:347:5] bind ok -> r15b
        if.39.24.347.5:
;       [prog.baz:39:27] ? shorthand: not ok
        cmp.39.27.347.5:
        je if.39.24.347.5.end
        if.39.24.347.5.code:
;           [prog.baz:39:34] exit(1)
;           [prog.baz:39:34] allocate named register rdi
;           [prog.baz:39:39] rdi = 1
;           [prog.baz:39:39] src: folded constant '1'
            mov rdi, 1
            jmp baz_exit
;           [prog.baz:39:34] free named register rdi
        if.39.24.347.5.end:
    func.assert..347.5.end:
;   [prog.baz:347:12] free scratch register r15
;   [prog.baz:348:5] assert(o1.color == 0xff0000)
;   [prog.baz:348:12] allocate scratch register -> r15
;   [prog.baz:348:12] ? o1.color == 0xff0000
    cmp.348.12:
    cmp dword [rbp + 272], 16711680
    sete r15b
    bool.348.12.end:
;   [prog.baz:39:6] assert(ok bool)
    func.assert..348.5:
;       [prog.baz:348:5] bind ok -> r15b
        if.39.24.348.5:
;       [prog.baz:39:27] ? shorthand: not ok
        cmp.39.27.348.5:
        je if.39.24.348.5.end
        if.39.24.348.5.code:
;           [prog.baz:39:34] exit(1)
;           [prog.baz:39:34] allocate named register rdi
;           [prog.baz:39:39] rdi = 1
;           [prog.baz:39:39] src: folded constant '1'
            mov rdi, 1
            jmp baz_exit
;           [prog.baz:39:34] free named register rdi
        if.39.24.348.5.end:
    func.assert..348.5.end:
;   [prog.baz:348:12] free scratch register r15
;   [prog.baz:350:5] var p1 = point{-x, -y}
;   [prog.baz:350:9] p1: point (16 B @ [rbp + 280])
;   [prog.baz:350:9] p1 = point{-x, -y}
;   [prog.baz:350:20] copy field 'x'
;   [prog.baz:350:20] kept the first of two versions of 4 and 4 instructions, the first of equal sizes
;   [prog.baz:350:21] -x
;   [prog.baz:350:21] allocate scratch register -> r15
    mov r15, qword [rbp + 240]
    mov qword [rbp + 280], r15
;   [prog.baz:350:21] free scratch register r15
    neg qword [rbp + 280]
    jo baz_overflow_line_350
;   [prog.baz:350:24] copy field 'y'
;   [prog.baz:350:24] kept the first of two versions of 4 and 4 instructions, the first of equal sizes
;   [prog.baz:350:25] -y
;   [prog.baz:350:25] allocate scratch register -> r15
    mov r15, qword [rbp + 248]
    mov qword [rbp + 288], r15
;   [prog.baz:350:25] free scratch register r15
    neg qword [rbp + 288]
    jo baz_overflow_line_350
;   [prog.baz:351:5] o1.pos = p1
;   [prog.baz:351:14] 2 parts, use mov
;   [prog.baz:351:14] allocate scratch register -> r15
    mov r15, qword [rbp + 280]
    mov qword [rbp + 256], r15
    mov r15, qword [rbp + 288]
    mov qword [rbp + 264], r15
;   [prog.baz:351:14] free scratch register r15
;   [prog.baz:352:5] assert(o1.pos.x == -1)
;   [prog.baz:352:12] allocate scratch register -> r15
;   [prog.baz:352:12] ? o1.pos.x == -1
    cmp.352.12:
    cmp qword [rbp + 256], -1
    sete r15b
    bool.352.12.end:
;   [prog.baz:39:6] assert(ok bool)
    func.assert..352.5:
;       [prog.baz:352:5] bind ok -> r15b
        if.39.24.352.5:
;       [prog.baz:39:27] ? shorthand: not ok
        cmp.39.27.352.5:
        je if.39.24.352.5.end
        if.39.24.352.5.code:
;           [prog.baz:39:34] exit(1)
;           [prog.baz:39:34] allocate named register rdi
;           [prog.baz:39:39] rdi = 1
;           [prog.baz:39:39] src: folded constant '1'
            mov rdi, 1
            jmp baz_exit
;           [prog.baz:39:34] free named register rdi
        if.39.24.352.5.end:
    func.assert..352.5.end:
;   [prog.baz:352:12] free scratch register r15
;   [prog.baz:353:5] assert(o1.pos.y == -2)
;   [prog.baz:353:12] allocate scratch register -> r15
;   [prog.baz:353:12] ? o1.pos.y == -2
    cmp.353.12:
    cmp qword [rbp + 264], -2
    sete r15b
    bool.353.12.end:
;   [prog.baz:39:6] assert(ok bool)
    func.assert..353.5:
;       [prog.baz:353:5] bind ok -> r15b
        if.39.24.353.5:
;       [prog.baz:39:27] ? shorthand: not ok
        cmp.39.27.353.5:
        je if.39.24.353.5.end
        if.39.24.353.5.code:
;           [prog.baz:39:34] exit(1)
;           [prog.baz:39:34] allocate named register rdi
;           [prog.baz:39:39] rdi = 1
;           [prog.baz:39:39] src: folded constant '1'
            mov rdi, 1
            jmp baz_exit
;           [prog.baz:39:34] free named register rdi
        if.39.24.353.5.end:
    func.assert..353.5.end:
;   [prog.baz:353:12] free scratch register r15
;   [prog.baz:355:5] var o2 = o1
;   [prog.baz:355:9] o2: object (24 B @ [rbp + 296])
;   [prog.baz:355:9] o2 = o1
;   [prog.baz:355:14] allocate named register rsi
    lea rsi, [rbp + 256]
;   [prog.baz:355:14] allocate named register rdi
    lea rdi, [rbp + 296]
;   [prog.baz:355:14] allocate named register rcx
    mov rcx, 24
    rep movsb
;   [prog.baz:355:14] free named register rcx
;   [prog.baz:355:14] free named register rdi
;   [prog.baz:355:14] free named register rsi
;   [prog.baz:356:5] assert(o2.pos.x == -1)
;   [prog.baz:356:12] allocate scratch register -> r15
;   [prog.baz:356:12] ? o2.pos.x == -1
    cmp.356.12:
    cmp qword [rbp + 296], -1
    sete r15b
    bool.356.12.end:
;   [prog.baz:39:6] assert(ok bool)
    func.assert..356.5:
;       [prog.baz:356:5] bind ok -> r15b
        if.39.24.356.5:
;       [prog.baz:39:27] ? shorthand: not ok
        cmp.39.27.356.5:
        je if.39.24.356.5.end
        if.39.24.356.5.code:
;           [prog.baz:39:34] exit(1)
;           [prog.baz:39:34] allocate named register rdi
;           [prog.baz:39:39] rdi = 1
;           [prog.baz:39:39] src: folded constant '1'
            mov rdi, 1
            jmp baz_exit
;           [prog.baz:39:34] free named register rdi
        if.39.24.356.5.end:
    func.assert..356.5.end:
;   [prog.baz:356:12] free scratch register r15
;   [prog.baz:357:5] assert(o2.pos.y == -2)
;   [prog.baz:357:12] allocate scratch register -> r15
;   [prog.baz:357:12] ? o2.pos.y == -2
    cmp.357.12:
    cmp qword [rbp + 304], -2
    sete r15b
    bool.357.12.end:
;   [prog.baz:39:6] assert(ok bool)
    func.assert..357.5:
;       [prog.baz:357:5] bind ok -> r15b
        if.39.24.357.5:
;       [prog.baz:39:27] ? shorthand: not ok
        cmp.39.27.357.5:
        je if.39.24.357.5.end
        if.39.24.357.5.code:
;           [prog.baz:39:34] exit(1)
;           [prog.baz:39:34] allocate named register rdi
;           [prog.baz:39:39] rdi = 1
;           [prog.baz:39:39] src: folded constant '1'
            mov rdi, 1
            jmp baz_exit
;           [prog.baz:39:34] free named register rdi
        if.39.24.357.5.end:
    func.assert..357.5.end:
;   [prog.baz:357:12] free scratch register r15
;   [prog.baz:358:5] assert(o2.color == 0xff0000)
;   [prog.baz:358:12] allocate scratch register -> r15
;   [prog.baz:358:12] ? o2.color == 0xff0000
    cmp.358.12:
    cmp dword [rbp + 312], 16711680
    sete r15b
    bool.358.12.end:
;   [prog.baz:39:6] assert(ok bool)
    func.assert..358.5:
;       [prog.baz:358:5] bind ok -> r15b
        if.39.24.358.5:
;       [prog.baz:39:27] ? shorthand: not ok
        cmp.39.27.358.5:
        je if.39.24.358.5.end
        if.39.24.358.5.code:
;           [prog.baz:39:34] exit(1)
;           [prog.baz:39:34] allocate named register rdi
;           [prog.baz:39:39] rdi = 1
;           [prog.baz:39:39] src: folded constant '1'
            mov rdi, 1
            jmp baz_exit
;           [prog.baz:39:34] free named register rdi
        if.39.24.358.5.end:
    func.assert..358.5.end:
;   [prog.baz:358:12] free scratch register r15
;   [prog.baz:360:5] o2.pos = {x, y}
;   [prog.baz:360:15] copy field 'x'
;   [prog.baz:360:15] x
;   [prog.baz:360:15] allocate scratch register -> r15
    mov r15, qword [rbp + 240]
    mov qword [rbp + 296], r15
;   [prog.baz:360:15] free scratch register r15
;   [prog.baz:360:18] copy field 'y'
;   [prog.baz:360:18] y
;   [prog.baz:360:18] allocate scratch register -> r15
    mov r15, qword [rbp + 248]
    mov qword [rbp + 304], r15
;   [prog.baz:360:18] free scratch register r15
;   [prog.baz:361:5] assert(o2.pos.x == 1)
;   [prog.baz:361:12] allocate scratch register -> r15
;   [prog.baz:361:12] ? o2.pos.x == 1
    cmp.361.12:
    cmp qword [rbp + 296], 1
    sete r15b
    bool.361.12.end:
;   [prog.baz:39:6] assert(ok bool)
    func.assert..361.5:
;       [prog.baz:361:5] bind ok -> r15b
        if.39.24.361.5:
;       [prog.baz:39:27] ? shorthand: not ok
        cmp.39.27.361.5:
        je if.39.24.361.5.end
        if.39.24.361.5.code:
;           [prog.baz:39:34] exit(1)
;           [prog.baz:39:34] allocate named register rdi
;           [prog.baz:39:39] rdi = 1
;           [prog.baz:39:39] src: folded constant '1'
            mov rdi, 1
            jmp baz_exit
;           [prog.baz:39:34] free named register rdi
        if.39.24.361.5.end:
    func.assert..361.5.end:
;   [prog.baz:361:12] free scratch register r15
;   [prog.baz:362:5] o2.pos = {y, x}
;   [prog.baz:362:15] copy field 'x'
;   [prog.baz:362:15] y
;   [prog.baz:362:15] allocate scratch register -> r15
    mov r15, qword [rbp + 248]
    mov qword [rbp + 296], r15
;   [prog.baz:362:15] free scratch register r15
;   [prog.baz:362:18] copy field 'y'
;   [prog.baz:362:18] x
;   [prog.baz:362:18] allocate scratch register -> r15
    mov r15, qword [rbp + 240]
    mov qword [rbp + 304], r15
;   [prog.baz:362:18] free scratch register r15
;   [prog.baz:363:5] assert(o2.pos.x == 2)
;   [prog.baz:363:12] allocate scratch register -> r15
;   [prog.baz:363:12] ? o2.pos.x == 2
    cmp.363.12:
    cmp qword [rbp + 296], 2
    sete r15b
    bool.363.12.end:
;   [prog.baz:39:6] assert(ok bool)
    func.assert..363.5:
;       [prog.baz:363:5] bind ok -> r15b
        if.39.24.363.5:
;       [prog.baz:39:27] ? shorthand: not ok
        cmp.39.27.363.5:
        je if.39.24.363.5.end
        if.39.24.363.5.code:
;           [prog.baz:39:34] exit(1)
;           [prog.baz:39:34] allocate named register rdi
;           [prog.baz:39:39] rdi = 1
;           [prog.baz:39:39] src: folded constant '1'
            mov rdi, 1
            jmp baz_exit
;           [prog.baz:39:34] free named register rdi
        if.39.24.363.5.end:
    func.assert..363.5.end:
;   [prog.baz:363:12] free scratch register r15
;   [prog.baz:370:5] var o3 = object[2]
;   [prog.baz:370:9] o3: object[2] (48 B @ [rbp + 320])
;   [prog.baz:370:9] o3 = object[2]
;   [prog.baz:370:14] zero remaining elements: 2 * 24 B = 48 B
;   [prog.baz:370:14] allocate named register rax
    xor al, al
;   [prog.baz:370:14] allocate named register rdi
    lea rdi, [rbp + 320]
;   [prog.baz:370:14] allocate named register rcx
    mov rcx, 48
    rep stosb
;   [prog.baz:370:14] free named register rcx
;   [prog.baz:370:14] free named register rdi
;   [prog.baz:370:14] free named register rax
;   [prog.baz:371:5] o3[0].pos.y = 73
;   [prog.baz:371:19] o3[0].pos.y = 73
;   [prog.baz:371:19] src: folded constant '73'
    mov qword [rbp + 328], 73
;   [prog.baz:373:5] assert(o3[0].pos.y == 73)
;   [prog.baz:373:12] allocate scratch register -> r15
;   [prog.baz:373:12] ? o3[0].pos.y == 73
    cmp.373.12:
    cmp qword [rbp + 328], 73
    sete r15b
    bool.373.12.end:
;   [prog.baz:39:6] assert(ok bool)
    func.assert..373.5:
;       [prog.baz:373:5] bind ok -> r15b
        if.39.24.373.5:
;       [prog.baz:39:27] ? shorthand: not ok
        cmp.39.27.373.5:
        je if.39.24.373.5.end
        if.39.24.373.5.code:
;           [prog.baz:39:34] exit(1)
;           [prog.baz:39:34] allocate named register rdi
;           [prog.baz:39:39] rdi = 1
;           [prog.baz:39:39] src: folded constant '1'
            mov rdi, 1
            jmp baz_exit
;           [prog.baz:39:34] free named register rdi
        if.39.24.373.5.end:
    func.assert..373.5.end:
;   [prog.baz:373:12] free scratch register r15
;   [prog.baz:374:5] o3[1] = object.at(2, 74, 0xffffff)
;   [prog.baz:374:13] object.at(2, 74, 0xffffff)
;   [prog.baz:374:13] zero padding: 4 B
;   [prog.baz:374:13] 1 part, use mov
    mov dword [rbp + 364], 0
;   [prog.baz:120:6] object.at(x, y, color i32) self
    func.object.at..374.13:
;       [prog.baz:374:13] bind self -> o3[1] (address: rbp + 344)
;       [prog.baz:374:13] bind x -> 2
;       [prog.baz:374:13] bind y -> 74
;       [prog.baz:374:13] bind color -> 16777215
;       [prog.baz:121:5] self.pos = point.at(x, y)
;       [prog.baz:121:16] point.at(x, y)
;       [prog.baz:109:6] point.at(x, y) self
        func.point.at..121.16.374.13:
;           [prog.baz:121:16] bind self -> self.pos (address: rbp + 344)
;           [prog.baz:121:16] bind x -> 2
;           [prog.baz:121:16] bind y -> 74
;           [prog.baz:110:5] self.x = x
;           [prog.baz:110:14] self.x = 2
;           [prog.baz:110:14] src: folded constant 'x'
            mov qword [rbp + 344], 2
;           [prog.baz:111:5] self.y = y
;           [prog.baz:111:14] self.y = 74
;           [prog.baz:111:14] src: folded constant 'y'
            mov qword [rbp + 352], 74
        func.point.at..121.16.374.13.end:
;       [prog.baz:122:5] self.color = color
;       [prog.baz:122:18] self.color = 16777215
;       [prog.baz:122:18] src: folded constant 'color'
        mov dword [rbp + 360], 16777215
    func.object.at..374.13.end:
;   [prog.baz:375:5] assert(o3[1].pos.y == 74)
;   [prog.baz:375:12] allocate scratch register -> r15
;   [prog.baz:375:12] ? o3[1].pos.y == 74
    cmp.375.12:
    cmp qword [rbp + 352], 74
    sete r15b
    bool.375.12.end:
;   [prog.baz:39:6] assert(ok bool)
    func.assert..375.5:
;       [prog.baz:375:5] bind ok -> r15b
        if.39.24.375.5:
;       [prog.baz:39:27] ? shorthand: not ok
        cmp.39.27.375.5:
        je if.39.24.375.5.end
        if.39.24.375.5.code:
;           [prog.baz:39:34] exit(1)
;           [prog.baz:39:34] allocate named register rdi
;           [prog.baz:39:39] rdi = 1
;           [prog.baz:39:39] src: folded constant '1'
            mov rdi, 1
            jmp baz_exit
;           [prog.baz:39:34] free named register rdi
        if.39.24.375.5.end:
    func.assert..375.5.end:
;   [prog.baz:375:12] free scratch register r15
;   [prog.baz:377:15] o3[1].pos.fooz()
;   [prog.baz:48:10] mut point.fooz()
    func.point.fooz..377.15:
;       [prog.baz:377:15] bind self -> o3[1].pos (address: rbp + 344)
;       [prog.baz:49:5] self.x = 0b10
;       [prog.baz:49:14] self.x = 2
;       [prog.baz:49:14] src: folded constant '0b10'
        mov qword [rbp + 344], 2
;       [prog.baz:50:5] self.y = 0xb
;       [prog.baz:50:14] self.y = 11
;       [prog.baz:50:14] src: folded constant '0xb'
        mov qword [rbp + 352], 11
    func.point.fooz..377.15.end:
;   [prog.baz:378:5] assert(o3[1].pos.sum() == 13)
;   [prog.baz:378:12] allocate scratch register -> r15
;   [prog.baz:378:12] ? o3[1].pos.sum() == 13
    cmp.378.12:
;   [prog.baz:378:12] allocate scratch register -> r14
;       [prog.baz:378:22] r14 = o3[1].pos.sum()
;       [prog.baz:378:22] = expression
;       [prog.baz:378:22] o3[1].pos.sum()
;       [prog.baz:55:6] point.sum() res
        func.point.sum..378.22:
;           [prog.baz:378:22] bind res -> r14
;           [prog.baz:378:22] bind self -> o3[1].pos (address: rbp + 344)
;           [prog.baz:56:5] res = self.x + self.y
;           [prog.baz:56:11] self.x
            mov r14, qword [rbp + 344]
;           [prog.baz:56:20] res + self.y
;           [prog.baz:56:20] src: operand
            add r14, qword [rbp + 352]
            jo baz_overflow_line_56
        func.point.sum..378.22.end:
    cmp r14, 13
    sete r15b
;   [prog.baz:378:12] free scratch register r14
    bool.378.12.end:
;   [prog.baz:39:6] assert(ok bool)
    func.assert..378.5:
;       [prog.baz:378:5] bind ok -> r15b
        if.39.24.378.5:
;       [prog.baz:39:27] ? shorthand: not ok
        cmp.39.27.378.5:
        je if.39.24.378.5.end
        if.39.24.378.5.code:
;           [prog.baz:39:34] exit(1)
;           [prog.baz:39:34] allocate named register rdi
;           [prog.baz:39:39] rdi = 1
;           [prog.baz:39:39] src: folded constant '1'
            mov rdi, 1
            jmp baz_exit
;           [prog.baz:39:34] free named register rdi
        if.39.24.378.5.end:
    func.assert..378.5.end:
;   [prog.baz:378:12] free scratch register r15
;   [prog.baz:381:5] var worlds = world[8]
;   [prog.baz:381:9] worlds: world[8] (512 B @ [rbp + 368])
;   [prog.baz:381:9] worlds = world[8]
;   [prog.baz:381:18] zero remaining elements: 8 * 64 B = 512 B
;   [prog.baz:381:18] allocate named register rax
    xor al, al
;   [prog.baz:381:18] allocate named register rdi
    lea rdi, [rbp + 368]
;   [prog.baz:381:18] allocate named register rcx
    mov rcx, 512
    rep stosb
;   [prog.baz:381:18] free named register rcx
;   [prog.baz:381:18] free named register rdi
;   [prog.baz:381:18] free named register rax
;   [prog.baz:382:5] worlds[1].locations[1] = 0xffee
;   [prog.baz:382:30] worlds[1].locations[1] = 65518
;   [prog.baz:382:30] src: folded constant '0xffee'
    mov qword [rbp + 440], 65518
;   [prog.baz:383:5] assert(worlds[1].locations[1] == 0xffee)
;   [prog.baz:383:12] allocate scratch register -> r15
;   [prog.baz:383:12] ? worlds[1].locations[1] == 0xffee
    cmp.383.12:
    cmp qword [rbp + 440], 65518
    sete r15b
    bool.383.12.end:
;   [prog.baz:39:6] assert(ok bool)
    func.assert..383.5:
;       [prog.baz:383:5] bind ok -> r15b
        if.39.24.383.5:
;       [prog.baz:39:27] ? shorthand: not ok
        cmp.39.27.383.5:
        je if.39.24.383.5.end
        if.39.24.383.5.code:
;           [prog.baz:39:34] exit(1)
;           [prog.baz:39:34] allocate named register rdi
;           [prog.baz:39:39] rdi = 1
;           [prog.baz:39:39] src: folded constant '1'
            mov rdi, 1
            jmp baz_exit
;           [prog.baz:39:34] free named register rdi
        if.39.24.383.5.end:
    func.assert..383.5.end:
;   [prog.baz:383:12] free scratch register r15
;   [prog.baz:385:5] array_copy( worlds[1].locations, worlds[0].locations, array_length(worlds[0].locations) )
;   [prog.baz:386:9] worlds[1].locations
;   [prog.baz:387:9] worlds[0].locations
;   [prog.baz:385:5] allocate named register rsi
    lea rsi, [rbp + 432]
;   [prog.baz:385:5] allocate named register rdi
    lea rdi, [rbp + 368]
;   [prog.baz:385:5] allocate named register rcx
    mov rcx, 64
    rep movsb
;   [prog.baz:385:5] free named register rcx
;   [prog.baz:385:5] free named register rdi
;   [prog.baz:385:5] free named register rsi
;   [prog.baz:392:5] assert(worlds[0].locations[1] == 0xffee)
;   [prog.baz:392:12] allocate scratch register -> r15
;   [prog.baz:392:12] ? worlds[0].locations[1] == 0xffee
    cmp.392.12:
    cmp qword [rbp + 376], 65518
    sete r15b
    bool.392.12.end:
;   [prog.baz:39:6] assert(ok bool)
    func.assert..392.5:
;       [prog.baz:392:5] bind ok -> r15b
        if.39.24.392.5:
;       [prog.baz:39:27] ? shorthand: not ok
        cmp.39.27.392.5:
        je if.39.24.392.5.end
        if.39.24.392.5.code:
;           [prog.baz:39:34] exit(1)
;           [prog.baz:39:34] allocate named register rdi
;           [prog.baz:39:39] rdi = 1
;           [prog.baz:39:39] src: folded constant '1'
            mov rdi, 1
            jmp baz_exit
;           [prog.baz:39:34] free named register rdi
        if.39.24.392.5.end:
    func.assert..392.5.end:
;   [prog.baz:392:12] free scratch register r15
;   [prog.baz:393:5] assert(arrays_equal( worlds[0].locations, worlds[1].locations, array_length(worlds[0].locations) ))
;   [prog.baz:393:12] allocate scratch register -> r15
;   [prog.baz:393:12] r15b = arrays_equal( worlds[0].locations, worlds[1].locations, array_length(worlds[0].locations) )
;   [prog.baz:393:12] = expression
;   [prog.baz:393:12] arrays_equal( worlds[0].locations, worlds[1].locations, array_length(worlds[0].locations) )
;   [prog.baz:394:14] worlds[0].locations
;   [prog.baz:395:14] worlds[1].locations
;   [prog.baz:393:12] allocate named register rsi
;   [prog.baz:393:12] allocate named register rdi
    lea rsi, [rbp + 368]
    lea rdi, [rbp + 432]
;   [prog.baz:393:12] allocate named register rcx
    mov rcx, 8
    repe cmpsq
    sete r15b
;   [prog.baz:393:12] free named register rcx
;   [prog.baz:393:12] free named register rdi
;   [prog.baz:393:12] free named register rsi
;   [prog.baz:39:6] assert(ok bool)
    func.assert..393.5:
;       [prog.baz:393:5] bind ok -> r15b
        if.39.24.393.5:
;       [prog.baz:39:27] ? shorthand: not ok
        cmp.39.27.393.5:
        je if.39.24.393.5.end
        if.39.24.393.5.code:
;           [prog.baz:39:34] exit(1)
;           [prog.baz:39:34] allocate named register rdi
;           [prog.baz:39:39] rdi = 1
;           [prog.baz:39:39] src: folded constant '1'
            mov rdi, 1
            jmp baz_exit
;           [prog.baz:39:34] free named register rdi
        if.39.24.393.5.end:
    func.assert..393.5.end:
;   [prog.baz:393:12] free scratch register r15
;   [prog.baz:399:5] var arr2 = []{ -1, 2 }
;   [prog.baz:399:9] arr2: i64[2] (16 B @ [rbp + 880])
;   [prog.baz:399:9] arr2 = []{ -1, 2 }
;   [prog.baz:399:18] size <= 16 B, use immediates
    mov qword [rbp + 880], -1
    mov qword [rbp + 888], 2
;   [prog.baz:400:5] assert(array_length(arr2) == 2)
;   [prog.baz:39:6] assert(ok bool)
    func.assert..400.5:
;       [prog.baz:400:5] bind ok -> 1
        if.39.24.400.5:
;       [prog.baz:39:27] ? shorthand: not ok
        cmp.39.27.400.5:
;       [prog.baz:39:31] const eval to false
        if.39.24.400.5.end:
    func.assert..400.5.end:
;   [prog.baz:401:5] assert(arr2[0] == -1)
;   [prog.baz:401:12] allocate scratch register -> r15
;   [prog.baz:401:12] ? arr2[0] == -1
    cmp.401.12:
    cmp qword [rbp + 880], -1
    sete r15b
    bool.401.12.end:
;   [prog.baz:39:6] assert(ok bool)
    func.assert..401.5:
;       [prog.baz:401:5] bind ok -> r15b
        if.39.24.401.5:
;       [prog.baz:39:27] ? shorthand: not ok
        cmp.39.27.401.5:
        je if.39.24.401.5.end
        if.39.24.401.5.code:
;           [prog.baz:39:34] exit(1)
;           [prog.baz:39:34] allocate named register rdi
;           [prog.baz:39:39] rdi = 1
;           [prog.baz:39:39] src: folded constant '1'
            mov rdi, 1
            jmp baz_exit
;           [prog.baz:39:34] free named register rdi
        if.39.24.401.5.end:
    func.assert..401.5.end:
;   [prog.baz:401:12] free scratch register r15
;   [prog.baz:402:5] assert(arr2[1] == 2)
;   [prog.baz:402:12] allocate scratch register -> r15
;   [prog.baz:402:12] ? arr2[1] == 2
    cmp.402.12:
    cmp qword [rbp + 888], 2
    sete r15b
    bool.402.12.end:
;   [prog.baz:39:6] assert(ok bool)
    func.assert..402.5:
;       [prog.baz:402:5] bind ok -> r15b
        if.39.24.402.5:
;       [prog.baz:39:27] ? shorthand: not ok
        cmp.39.27.402.5:
        je if.39.24.402.5.end
        if.39.24.402.5.code:
;           [prog.baz:39:34] exit(1)
;           [prog.baz:39:34] allocate named register rdi
;           [prog.baz:39:39] rdi = 1
;           [prog.baz:39:39] src: folded constant '1'
            mov rdi, 1
            jmp baz_exit
;           [prog.baz:39:34] free named register rdi
        if.39.24.402.5.end:
    func.assert..402.5.end:
;   [prog.baz:402:12] free scratch register r15
;   [prog.baz:404:5] var counter = 0
;   [prog.baz:404:9] counter: i64 (8 B @ [rbp + 896])
;   [prog.baz:404:9] counter = 0
;   [prog.baz:404:19] counter = 0
;   [prog.baz:404:19] src: folded constant '0'
    mov qword [rbp + 896], 0
;   [prog.baz:405:5] var nm = str
;   [prog.baz:405:9] nm: str (128 B @ [rbp + 904])
;   [prog.baz:405:9] nm = str
;   [prog.baz:405:14] zero remaining fields and padding: 128 B
;   [prog.baz:405:14] allocate named register rax
    xor al, al
;   [prog.baz:405:14] allocate named register rdi
    lea rdi, [rbp + 904]
;   [prog.baz:405:14] allocate named register rcx
    mov rcx, 128
    rep stosb
;   [prog.baz:405:14] free named register rcx
;   [prog.baz:405:14] free named register rdi
;   [prog.baz:405:14] free named register rax
;   [prog.baz:406:5] print(hello)
;   [prog.baz:42:6] print(str i8[])
    func.print..406.5:
;       [prog.baz:406:5] bind str -> hello (address: rbp - 384)
;       [prog.baz:43:5] write(1, str)
;       [prog.baz:43:5] allocate named register rdi
;       [prog.baz:43:5] allocate named register rsi
;       [prog.baz:43:5] allocate named register rdx
;       [prog.baz:43:11] rdi = 1
;       [prog.baz:43:11] src: folded constant '1'
        mov rdi, 1
        lea rsi, [rbp - 384]
        mov rdx, 21
;       [prog.baz:43:5] allocate named register rax
        call baz_write
;       [prog.baz:43:5] free named register rax
;       [prog.baz:43:5] free named register rdx
;       [prog.baz:43:5] free named register rsi
;       [prog.baz:43:5] free named register rdi
    func.print..406.5.end:
;   [prog.baz:407:5] loop
    loop.407.5:
;       [prog.baz:408:9] counter = counter + 1
;       [prog.baz:408:19] kept the first of two versions of 2 and 4 instructions, the smaller
;       [prog.baz:408:19] counter
;       [prog.baz:408:29] counter + 1
;       [prog.baz:408:29] src: folded constant '+ 1'
        inc qword [rbp + 896]
        jo baz_overflow_line_408
;       [prog.baz:409:9] print_num(counter)
;       [prog.baz:409:9] frame capacity check begin
;       [prog.baz:409:9] callee storage starts after the caller's storage (rbp + 1032)
;       [prog.baz:409:9] allocate scratch register -> r15
        mov r15, strict qword vars.end - size.func.print_num - 1032
        cmp r15, rbp
        jl baz_frame_overflow
;       [prog.baz:409:9] frame capacity check end
;       [prog.baz:409:9] free scratch register r15
;       [prog.baz:409:9] address of argument 'counter' to parameter 'num'
;       [prog.baz:409:9] allocate scratch register -> r15
        lea r15, [rbp + 896]
        mov qword [rbp + 1032], r15
;       [prog.baz:409:9] free scratch register r15
;       [prog.baz:409:9] set function frame base
        lea rbx, [rbp + 1032]
        call func.print_num
;       [prog.baz:410:9] print(colon)
;       [prog.baz:42:6] print(str i8[])
        func.print..410.9:
;           [prog.baz:410:9] bind str -> colon (address: rbp - 323)
;           [prog.baz:43:5] write(1, str)
;           [prog.baz:43:5] allocate named register rdi
;           [prog.baz:43:5] allocate named register rsi
;           [prog.baz:43:5] allocate named register rdx
;           [prog.baz:43:11] rdi = 1
;           [prog.baz:43:11] src: folded constant '1'
            mov rdi, 1
            lea rsi, [rbp - 323]
            mov rdx, 2
;           [prog.baz:43:5] allocate named register rax
            call baz_write
;           [prog.baz:43:5] free named register rax
;           [prog.baz:43:5] free named register rdx
;           [prog.baz:43:5] free named register rsi
;           [prog.baz:43:5] free named register rdi
        func.print..410.9.end:
;       [prog.baz:411:9] print(prompt1)
;       [prog.baz:42:6] print(str i8[])
        func.print..411.9:
;           [prog.baz:411:9] bind str -> prompt1 (address: rbp - 363)
;           [prog.baz:43:5] write(1, str)
;           [prog.baz:43:5] allocate named register rdi
;           [prog.baz:43:5] allocate named register rsi
;           [prog.baz:43:5] allocate named register rdx
;           [prog.baz:43:11] rdi = 1
;           [prog.baz:43:11] src: folded constant '1'
            mov rdi, 1
            lea rsi, [rbp - 363]
            mov rdx, 12
;           [prog.baz:43:5] allocate named register rax
            call baz_write
;           [prog.baz:43:5] free named register rax
;           [prog.baz:43:5] free named register rdx
;           [prog.baz:43:5] free named register rsi
;           [prog.baz:43:5] free named register rdi
        func.print..411.9.end:
;       [prog.baz:412:12] nm.input()
;       [prog.baz:89:10] mut str.input()
        func.str.input..412.12:
;           [prog.baz:412:12] bind self -> nm (address: rbp + 904)
;           [prog.baz:90:5] var nbytes = read(0, self.data)
;           [prog.baz:90:9] nbytes: i64 (8 B @ [rbp + 1032])
;           [prog.baz:90:9] nbytes = read(0, self.data)
;           [prog.baz:90:18] nbytes = read(0, self.data)
;           [prog.baz:90:18] = expression
;           [prog.baz:90:18] read(0, self.data)
;           [prog.baz:90:18] allocate named register rdi
;           [prog.baz:90:18] allocate named register rsi
;           [prog.baz:90:18] allocate named register rdx
;           [prog.baz:90:23] rdi = 0
;           [prog.baz:90:23] src: folded constant '0'
            xor edi, edi
            lea rsi, [rbp + 905]
            mov rdx, 127
;           [prog.baz:90:18] allocate named register rax
            call baz_read
            mov qword [rbp + 1032], rax
;           [prog.baz:90:18] free named register rax
;           [prog.baz:90:18] free named register rdx
;           [prog.baz:90:18] free named register rsi
;           [prog.baz:90:18] free named register rdi
;           [prog.baz:93:5] self.len = i8(nbytes - 1)
;           [prog.baz:93:16] self.len = i8(nbytes - 1)
;           [prog.baz:93:16] = expression
;           [prog.baz:93:19] kept the first of two versions of 3 and 3 instructions, the first of equal sizes
;           [prog.baz:93:19] nbytes
;           [prog.baz:93:19] allocate scratch register -> r15
            mov r15b, byte [rbp + 1032]
            mov byte [rbp + 904], r15b
;           [prog.baz:93:19] free scratch register r15
;           [prog.baz:93:19] self.len - 1
;           [prog.baz:93:19] src: folded constant '- 1'
            dec byte [rbp + 904]
        func.str.input..412.12.end:
        if.414.9:
;       [prog.baz:414:12] ? nm.len <= 0
        cmp.414.12:
        cmp byte [rbp + 904], 0
        jle loop.407.5.end
        if.414.9.code:
;           [prog.baz:415:13] break
        if.414.9.1:
;       [prog.baz:416:19] ? nm.len <= 4
        cmp.416.19:
        cmp byte [rbp + 904], 4
        jg if.414.9.else
        if.414.9.1.code:
;           [prog.baz:417:13] print(prompt2)
;           [prog.baz:42:6] print(str i8[])
            func.print..417.13:
;               [prog.baz:417:13] bind str -> prompt2 (address: rbp - 351)
;               [prog.baz:43:5] write(1, str)
;               [prog.baz:43:5] allocate named register rdi
;               [prog.baz:43:5] allocate named register rsi
;               [prog.baz:43:5] allocate named register rdx
;               [prog.baz:43:11] rdi = 1
;               [prog.baz:43:11] src: folded constant '1'
                mov rdi, 1
                lea rsi, [rbp - 351]
                mov rdx, 20
;               [prog.baz:43:5] allocate named register rax
                call baz_write
;               [prog.baz:43:5] free named register rax
;               [prog.baz:43:5] free named register rdx
;               [prog.baz:43:5] free named register rsi
;               [prog.baz:43:5] free named register rdi
            func.print..417.13.end:
;           [prog.baz:418:13] continue
            jmp loop.407.5
        if.414.9.else:
;           [prog.baz:420:13] greet(nm)
;           [prog.baz:100:6] greet(name str)
            func.greet..420.13:
;               [prog.baz:420:13] bind name -> nm (address: rbp + 904)
;               [prog.baz:101:5] print(prompt3)
;               [prog.baz:42:6] print(str i8[])
                func.print..101.5.420.13:
;                   [prog.baz:101:5] bind str -> prompt3 (address: rbp - 331)
;                   [prog.baz:43:5] write(1, str)
;                   [prog.baz:43:5] allocate named register rdi
;                   [prog.baz:43:5] allocate named register rsi
;                   [prog.baz:43:5] allocate named register rdx
;                   [prog.baz:43:11] rdi = 1
;                   [prog.baz:43:11] src: folded constant '1'
                    mov rdi, 1
                    lea rsi, [rbp - 331]
                    mov rdx, 6
;                   [prog.baz:43:5] allocate named register rax
                    call baz_write
;                   [prog.baz:43:5] free named register rax
;                   [prog.baz:43:5] free named register rdx
;                   [prog.baz:43:5] free named register rsi
;                   [prog.baz:43:5] free named register rdi
                func.print..101.5.420.13.end:
;               [prog.baz:102:10] name.print()
;               [prog.baz:96:6] str.print()
                func.str.print..102.10.420.13:
;                   [prog.baz:102:10] bind self -> name (address: rbp + 904)
;                   [prog.baz:97:5] write(1, self.data, self.len)
;                   [prog.baz:97:5] allocate named register rdi
;                   [prog.baz:97:5] allocate named register rsi
;                   [prog.baz:97:5] allocate named register rdx
;                   [prog.baz:97:11] rdi = 1
;                   [prog.baz:97:11] src: folded constant '1'
                    mov rdi, 1
                    lea rsi, [rbp + 905]
;                   [prog.baz:97:25] self.len
                    movsx rdx, byte [rbp + 904]
;                   [prog.baz:97:25] bounds check begin
;                   [prog.baz:97:25] lower bound
;                   [prog.baz:97:25] rdx lower bound covered by the unsigned upper bound
;                   [prog.baz:97:25] upper bound
                    cmp rdx, 127
                    ja baz_bounds_line_97
;                   [prog.baz:97:25] bounds check end
;                   [prog.baz:97:5] allocate named register rax
                    call baz_write
;                   [prog.baz:97:5] free named register rax
;                   [prog.baz:97:5] free named register rdx
;                   [prog.baz:97:5] free named register rsi
;                   [prog.baz:97:5] free named register rdi
                func.str.print..102.10.420.13.end:
;               [prog.baz:103:5] print(dot)
;               [prog.baz:42:6] print(str i8[])
                func.print..103.5.420.13:
;                   [prog.baz:103:5] bind str -> dot (address: rbp - 325)
;                   [prog.baz:43:5] write(1, str)
;                   [prog.baz:43:5] allocate named register rdi
;                   [prog.baz:43:5] allocate named register rsi
;                   [prog.baz:43:5] allocate named register rdx
;                   [prog.baz:43:11] rdi = 1
;                   [prog.baz:43:11] src: folded constant '1'
                    mov rdi, 1
                    lea rsi, [rbp - 325]
                    mov rdx, 1
;                   [prog.baz:43:5] allocate named register rax
                    call baz_write
;                   [prog.baz:43:5] free named register rax
;                   [prog.baz:43:5] free named register rdx
;                   [prog.baz:43:5] free named register rsi
;                   [prog.baz:43:5] free named register rdi
                func.print..103.5.420.13.end:
;               [prog.baz:104:5] print(nl)
;               [prog.baz:42:6] print(str i8[])
                func.print..104.5.420.13:
;                   [prog.baz:104:5] bind str -> nl (address: rbp - 324)
;                   [prog.baz:43:5] write(1, str)
;                   [prog.baz:43:5] allocate named register rdi
;                   [prog.baz:43:5] allocate named register rsi
;                   [prog.baz:43:5] allocate named register rdx
;                   [prog.baz:43:11] rdi = 1
;                   [prog.baz:43:11] src: folded constant '1'
                    mov rdi, 1
                    lea rsi, [rbp - 324]
                    mov rdx, 1
;                   [prog.baz:43:5] allocate named register rax
                    call baz_write
;                   [prog.baz:43:5] free named register rax
;                   [prog.baz:43:5] free named register rdx
;                   [prog.baz:43:5] free named register rsi
;                   [prog.baz:43:5] free named register rdi
                func.print..104.5.420.13.end:
;               [prog.baz:105:5] names = names + 1
;               [prog.baz:105:13] kept the first of two versions of 2 and 4 instructions, the smaller
;               [prog.baz:105:13] names
;               [prog.baz:105:21] names + 1
;               [prog.baz:105:21] src: folded constant '+ 1'
                inc qword [rbp - 16]
                jo baz_overflow_line_105
            func.greet..420.13.end:
        if.414.9.end:
    jmp loop.407.5
    loop.407.5.end:
;   [prog.baz:424:5] print(greeted)
;   [prog.baz:42:6] print(str i8[])
    func.print..424.5:
;       [prog.baz:424:5] bind str -> greeted (address: rbp - 32)
;       [prog.baz:43:5] write(1, str)
;       [prog.baz:43:5] allocate named register rdi
;       [prog.baz:43:5] allocate named register rsi
;       [prog.baz:43:5] allocate named register rdx
;       [prog.baz:43:11] rdi = 1
;       [prog.baz:43:11] src: folded constant '1'
        mov rdi, 1
        lea rsi, [rbp - 32]
        mov rdx, 15
;       [prog.baz:43:5] allocate named register rax
        call baz_write
;       [prog.baz:43:5] free named register rax
;       [prog.baz:43:5] free named register rdx
;       [prog.baz:43:5] free named register rsi
;       [prog.baz:43:5] free named register rdi
    func.print..424.5.end:
;   [prog.baz:425:5] print_num(names)
;   [prog.baz:425:5] frame capacity check begin
;   [prog.baz:425:5] callee storage starts after the caller's storage (rbp + 1032)
;   [prog.baz:425:5] allocate scratch register -> r15
    mov r15, strict qword vars.end - size.func.print_num - 1032
    cmp r15, rbp
    jl baz_frame_overflow
;   [prog.baz:425:5] frame capacity check end
;   [prog.baz:425:5] free scratch register r15
;   [prog.baz:425:5] address of argument 'names' to parameter 'num'
;   [prog.baz:425:5] allocate scratch register -> r15
    lea r15, [rbp - 16]
    mov qword [rbp + 1032], r15
;   [prog.baz:425:5] free scratch register r15
;   [prog.baz:425:5] set function frame base
    lea rbx, [rbp + 1032]
    call func.print_num
;   [prog.baz:426:5] print(nl)
;   [prog.baz:42:6] print(str i8[])
    func.print..426.5:
;       [prog.baz:426:5] bind str -> nl (address: rbp - 324)
;       [prog.baz:43:5] write(1, str)
;       [prog.baz:43:5] allocate named register rdi
;       [prog.baz:43:5] allocate named register rsi
;       [prog.baz:43:5] allocate named register rdx
;       [prog.baz:43:11] rdi = 1
;       [prog.baz:43:11] src: folded constant '1'
        mov rdi, 1
        lea rsi, [rbp - 324]
        mov rdx, 1
;       [prog.baz:43:5] allocate named register rax
        call baz_write
;       [prog.baz:43:5] free named register rax
;       [prog.baz:43:5] free named register rdx
;       [prog.baz:43:5] free named register rsi
;       [prog.baz:43:5] free named register rdi
    func.print..426.5.end:
;   [prog.baz:428:5] var bye = "bye from baz\n"
;   [prog.baz:428:9] bye: i8[13] (13 B @ [rbp + 1032])
;   [prog.baz:428:9] bye = "bye from baz\n"
;   [prog.baz:428:15] size <= 16 B, use immediates
    mov dword [rbp + 1032], 543521122
    mov dword [rbp + 1036], 1836020326
    mov dword [rbp + 1040], 2053202464
    mov byte [rbp + 1044], 10
;   [prog.baz:429:5] write(1, bye, 3)
;   [prog.baz:429:5] allocate named register rdi
;   [prog.baz:429:5] allocate named register rsi
;   [prog.baz:429:5] allocate named register rdx
;   [prog.baz:429:11] rdi = 1
;   [prog.baz:429:11] src: folded constant '1'
    mov rdi, 1
    lea rsi, [rbp + 1032]
    mov rdx, 3
;   [prog.baz:429:5] allocate named register rax
    call baz_write
;   [prog.baz:429:5] free named register rax
;   [prog.baz:429:5] free named register rdx
;   [prog.baz:429:5] free named register rsi
;   [prog.baz:429:5] free named register rdi
;   [prog.baz:430:5] write(1, bye, 1, array_length(bye) - 1)
;   [prog.baz:430:5] allocate named register rdi
;   [prog.baz:430:5] allocate named register rsi
;   [prog.baz:430:5] allocate named register rdx
;   [prog.baz:430:11] rdi = 1
;   [prog.baz:430:11] src: folded constant '1'
    mov rdi, 1
    lea rsi, [rbp + 1032]
    mov rdx, 1
    add rsi, 12
;   [prog.baz:430:5] allocate named register rax
    call baz_write
;   [prog.baz:430:5] free named register rax
;   [prog.baz:430:5] free named register rdx
;   [prog.baz:430:5] free named register rsi
;   [prog.baz:430:5] free named register rdi
    xor edi, edi
    jmp baz_exit
;
; [prog.baz:177:15] noinline factorial(n) res
func.factorial:
; allocate backend register rbx
;   [prog.baz:177:28] res: i64 (address @ [rbx])
;   [prog.baz:177:25] n: i64 (address @ [rbx + 8])
;   [prog.baz:178:5] res = 1
;   [prog.baz:178:5] allocate scratch register -> r15
    mov r15, qword [rbx]
;   [prog.baz:178:11] res = 1
;   [prog.baz:178:11] src: folded constant '1'
    mov qword [r15], 1
;   [prog.baz:178:5] free scratch register r15
    if.179.5:
;   [prog.baz:179:8] ? n <= 1
    cmp.179.8:
;   [prog.baz:179:8] allocate scratch register -> r15
    mov r15, qword [rbx + 8]
    cmp qword [r15], 1
    jg if.179.5.end
;   [prog.baz:179:8] free scratch register r15
    if.179.5.code:
;       [prog.baz:179:15] return
        ret
    if.179.5.end:
;   [prog.baz:181:5] var m = n - 1
;   [prog.baz:181:9] m: i64 (8 B @ [rbx + 16])
;   [prog.baz:181:9] m = n - 1
;   [prog.baz:181:13] kept the first of two versions of 5 and 5 instructions, the first of equal sizes
;   [prog.baz:181:13] n
;   [prog.baz:181:13] allocate scratch register -> r15
    mov r15, qword [rbx + 8]
;   [prog.baz:181:13] free scratch register r15
;   [prog.baz:181:13] allocate scratch register -> r15
    mov r15, qword [r15]
    mov qword [rbx + 16], r15
;   [prog.baz:181:13] free scratch register r15
;   [prog.baz:181:17] m - 1
;   [prog.baz:181:17] src: folded constant '- 1'
    dec qword [rbx + 16]
    jo baz_overflow_line_181
;   [prog.baz:182:5] var partial = factorial(m)
;   [prog.baz:182:9] partial: i64 (8 B @ [rbx + 24])
;   [prog.baz:182:9] partial = factorial(m)
;   [prog.baz:182:19] partial = factorial(m)
;   [prog.baz:182:19] = expression
;   [prog.baz:182:19] factorial(m)
;   [prog.baz:182:19] frame capacity check begin
;   [prog.baz:182:19] callee storage starts after the caller's storage (rbx + 32)
;   [prog.baz:182:19] allocate scratch register -> r15
    mov r15, strict qword vars.end - size.func.factorial - 32
    cmp r15, rbx
    jl baz_frame_overflow
;   [prog.baz:182:19] frame capacity check end
;   [prog.baz:182:19] free scratch register r15
;   [prog.baz:182:19] result address in callee frame
;   [prog.baz:182:19] allocate scratch register -> r15
    lea r15, [rbx + 24]
    mov qword [rbx + 32], r15
;   [prog.baz:182:19] free scratch register r15
;   [prog.baz:182:19] address of argument 'm' to parameter 'n'
;   [prog.baz:182:19] allocate scratch register -> r15
    lea r15, [rbx + 16]
    mov qword [rbx + 40], r15
;   [prog.baz:182:19] free scratch register r15
;   [prog.baz:182:19] before call: save allocated registers
    push rbx
;   [prog.baz:182:19] set function frame base
    lea rbx, [rbx + 32]
    call func.factorial
;   [prog.baz:182:19] after call: restore saved registers
    pop rbx
;   [prog.baz:183:5] res = n * partial
;   [prog.baz:183:5] allocate scratch register -> r15
    mov r15, qword [rbx]
;   [prog.baz:183:11] kept the second of two versions of 7 and 5 instructions, the smaller
;   [prog.baz:183:11] allocate scratch register -> r14
;   [prog.baz:183:11] n
;   [prog.baz:183:11] allocate scratch register -> r13
    mov r13, qword [rbx + 8]
;   [prog.baz:183:11] free scratch register r13
    mov r14, qword [r13]
;   [prog.baz:183:15] r14 * partial
;   [prog.baz:183:15] src: operand
    imul r14, qword [rbx + 24]
    jo baz_overflow_line_183
    mov qword [r15], r14
;   [prog.baz:183:11] free scratch register r14
;   [prog.baz:183:5] free scratch register r15
    ret
; free backend register rbx
size.func.factorial equ 32
;
; [prog.baz:136:15] noinline print_num(num)
func.print_num:
; allocate backend register rbx
;   [prog.baz:136:25] num: i64 (address @ [rbx])
;   [prog.baz:138:5] let buf_count = 20
;   [prog.baz:138:9] const buf_count = 20
;   [prog.baz:140:5] var buf = i8[buf_count]
;   [prog.baz:140:9] buf: i8[20] (20 B @ [rbx + 8])
;   [prog.baz:140:9] buf = i8[buf_count]
;   [prog.baz:140:15] zero remaining elements: 20 * 1 B = 20 B
;   [prog.baz:140:15] 3 parts, use mov
    mov qword [rbx + 8], 0
    mov qword [rbx + 16], 0
    mov dword [rbx + 24], 0
;   [prog.baz:141:5] var n = num
;   [prog.baz:141:9] n: i64 (8 B @ [rbx + 32])
;   [prog.baz:141:9] n = num
;   [prog.baz:141:13] num
;   [prog.baz:141:13] allocate scratch register -> r15
    mov r15, qword [rbx]
;   [prog.baz:141:13] free scratch register r15
;   [prog.baz:141:13] allocate scratch register -> r15
    mov r15, qword [r15]
    mov qword [rbx + 32], r15
;   [prog.baz:141:13] free scratch register r15
;   [prog.baz:142:5] var is_negative = false
;   [prog.baz:142:9] is_negative: bool (1 B @ [rbx + 40])
;   [prog.baz:142:9] is_negative = false
;   [prog.baz:142:23] is_negative = 0
;   [prog.baz:142:23] src: folded constant 'false'
    mov byte [rbx + 40], 0
    if.146.5:
;   [prog.baz:146:8] ? n < 0
    cmp.146.8:
    cmp qword [rbx + 32], 0
    jge if.146.5.end
    if.146.5.code:
;       [prog.baz:147:9] is_negative = true
;       [prog.baz:147:23] is_negative = 1
;       [prog.baz:147:23] src: folded constant 'true'
        mov byte [rbx + 40], 1
    if.146.5.end:
    if.149.5:
;   [prog.baz:149:8] ? n > 0
    cmp.149.8:
    cmp qword [rbx + 32], 0
    jle if.149.5.end
    if.149.5.code:
;       [prog.baz:150:9] n = -n
;       [prog.baz:150:13] kept the first of two versions of 2 and 4 instructions, the smaller
;       [prog.baz:150:14] -n
        neg qword [rbx + 32]
        jo baz_overflow_line_150
    if.149.5.end:
;   [prog.baz:153:5] var i = buf_count
;   [prog.baz:153:9] i: i64 (8 B @ [rbx + 48])
;   [prog.baz:153:9] i = buf_count
;   [prog.baz:153:13] i = 20
;   [prog.baz:153:13] src: folded constant 'buf_count'
    mov qword [rbx + 48], 20
;   [prog.baz:154:5] loop
    loop.154.5:
;       [prog.baz:155:9] i = i - 1
;       [prog.baz:155:13] kept the first of two versions of 2 and 4 instructions, the smaller
;       [prog.baz:155:13] i
;       [prog.baz:155:17] i - 1
;       [prog.baz:155:17] src: folded constant '- 1'
        dec qword [rbx + 48]
        jo baz_overflow_line_155
;       [prog.baz:156:9] buf[i] = i8('0' - n % 10)
;       [prog.baz:156:13] allocate scratch register -> r15
;       [prog.baz:156:13] set array index
;       [prog.baz:156:13] i
        mov r15, qword [rbx + 48]
;       [prog.baz:156:13] bounds check begin
;       [prog.baz:156:13] lower bound
;       [prog.baz:156:13] r15 lower bound covered by the unsigned upper bound
;       [prog.baz:156:13] upper bound
        cmp r15, 20
        jae baz_bounds_line_156
;       [prog.baz:156:13] bounds check end
;       [prog.baz:156:18] buf[i] = i8('0' - n % 10)
;       [prog.baz:156:18] = expression
;       [prog.baz:156:18] allocate scratch register -> r14
;       [prog.baz:156:21] r14 = 48
;       [prog.baz:156:21] src: folded constant + '0'
        mov r14, 48
;       [prog.baz:156:27] r14 - n % 10
;       [prog.baz:156:27] src: expression
;       [prog.baz:156:27] allocate scratch register -> r13
;       [prog.baz:156:27] n
        mov rax, qword [rbx + 32]
;       [prog.baz:156:31] r13 % 10
;       [prog.baz:156:31] src: folded constant '% 10'
;       [prog.baz:156:31] allocate named register rax
;       [prog.baz:156:31] allocate named register rdx
;       [prog.baz:156:31] allocate scratch register -> r12
        mov r12, 10
        cqo
        idiv r12
;       [prog.baz:156:31] free scratch register r12
        mov r13, rdx
;       [prog.baz:156:31] free named register rdx
;       [prog.baz:156:31] free named register rax
        sub r14, r13
;       [prog.baz:156:27] free scratch register r13
        mov byte [rbx + r15 + 8], r14b
;       [prog.baz:156:18] free scratch register r14
;       [prog.baz:156:13] free scratch register r15
;       [prog.baz:157:9] n = n / 10
;       [prog.baz:157:13] kept the first of two versions of 5 and 6 instructions, the smaller
;       [prog.baz:157:13] n
;       [prog.baz:157:17] n / 10
;       [prog.baz:157:17] src: folded constant '/ 10'
;       [prog.baz:157:17] allocate named register rax
        mov rax, qword [rbx + 32]
;       [prog.baz:157:17] allocate named register rdx
;       [prog.baz:157:17] allocate scratch register -> r15
        mov r15, 10
        cqo
        idiv r15
;       [prog.baz:157:17] free scratch register r15
        mov qword [rbx + 32], rax
;       [prog.baz:157:17] free named register rdx
;       [prog.baz:157:17] free named register rax
        if.158.9:
;       [prog.baz:158:12] ? n == 0
        cmp.158.12:
        cmp qword [rbx + 32], 0
        jne loop.154.5
        if.158.9.code:
;           [prog.baz:158:19] break
        if.158.9.end:
    loop.154.5.end:
    if.161.5:
;   [prog.baz:161:8] ? shorthand: is_negative
    cmp.161.8:
    cmp byte [rbx + 40], 0
    je if.161.5.end
    if.161.5.code:
;       [prog.baz:162:9] i = i - 1
;       [prog.baz:162:13] kept the first of two versions of 2 and 4 instructions, the smaller
;       [prog.baz:162:13] i
;       [prog.baz:162:17] i - 1
;       [prog.baz:162:17] src: folded constant '- 1'
        dec qword [rbx + 48]
        jo baz_overflow_line_162
;       [prog.baz:163:9] buf[i] = '-'
;       [prog.baz:163:13] allocate scratch register -> r15
;       [prog.baz:163:13] set array index
;       [prog.baz:163:13] i
        mov r15, qword [rbx + 48]
;       [prog.baz:163:13] bounds check begin
;       [prog.baz:163:13] lower bound
;       [prog.baz:163:13] r15 lower bound covered by the unsigned upper bound
;       [prog.baz:163:13] upper bound
        cmp r15, 20
        jae baz_bounds_line_163
;       [prog.baz:163:13] bounds check end
;       [prog.baz:163:18] buf[i] = 45
;       [prog.baz:163:18] src: folded constant '-'
        mov byte [rbx + r15 + 8], 45
;       [prog.baz:163:13] free scratch register r15
    if.161.5.end:
;   [prog.baz:166:5] var write_pos = 0
;   [prog.baz:166:9] write_pos: i64 (8 B @ [rbx + 56])
;   [prog.baz:166:9] write_pos = 0
;   [prog.baz:166:21] write_pos = 0
;   [prog.baz:166:21] src: folded constant '0'
    mov qword [rbx + 56], 0
;   [prog.baz:167:5] loop
    loop.167.5:
;       [prog.baz:168:9] buf[write_pos] = buf[i]
;       [prog.baz:168:13] allocate scratch register -> r15
;       [prog.baz:168:13] set array index
;       [prog.baz:168:13] write_pos
        mov r15, qword [rbx + 56]
;       [prog.baz:168:13] bounds check begin
;       [prog.baz:168:13] lower bound
;       [prog.baz:168:13] r15 lower bound covered by the unsigned upper bound
;       [prog.baz:168:13] upper bound
        cmp r15, 20
        jae baz_bounds_line_168
;       [prog.baz:168:13] bounds check end
;       [prog.baz:168:26] buf[i]
;       [prog.baz:168:30] allocate scratch register -> r14
;       [prog.baz:168:30] set array index
;       [prog.baz:168:30] i
        mov r14, qword [rbx + 48]
;       [prog.baz:168:30] bounds check begin
;       [prog.baz:168:30] lower bound
;       [prog.baz:168:30] r14 lower bound covered by the unsigned upper bound
;       [prog.baz:168:30] upper bound
        cmp r14, 20
        jae baz_bounds_line_168
;       [prog.baz:168:30] bounds check end
;       [prog.baz:168:30] free scratch register r14
;       [prog.baz:168:26] allocate scratch register -> r14
        mov r14b, byte [rbx + r14 + 8]
        mov byte [rbx + r15 + 8], r14b
;       [prog.baz:168:26] free scratch register r14
;       [prog.baz:168:13] free scratch register r15
;       [prog.baz:169:9] write_pos = write_pos + 1
;       [prog.baz:169:21] kept the first of two versions of 2 and 4 instructions, the smaller
;       [prog.baz:169:21] write_pos
;       [prog.baz:169:33] write_pos + 1
;       [prog.baz:169:33] src: folded constant '+ 1'
        inc qword [rbx + 56]
        jo baz_overflow_line_169
;       [prog.baz:170:9] i = i + 1
;       [prog.baz:170:13] kept the first of two versions of 2 and 4 instructions, the smaller
;       [prog.baz:170:13] i
;       [prog.baz:170:17] i + 1
;       [prog.baz:170:17] src: folded constant '+ 1'
        inc qword [rbx + 48]
        jo baz_overflow_line_170
        if.171.9:
;       [prog.baz:171:12] ? i == buf_count
        cmp.171.12:
        cmp qword [rbx + 48], 20
        jne loop.167.5
        if.171.9.code:
;           [prog.baz:171:27] break
        if.171.9.end:
    loop.167.5.end:
;   [prog.baz:174:5] write(1, buf, write_pos)
;   [prog.baz:174:5] allocate named register rdi
;   [prog.baz:174:5] allocate named register rsi
;   [prog.baz:174:5] allocate named register rdx
;   [prog.baz:174:11] rdi = 1
;   [prog.baz:174:11] src: folded constant '1'
    mov rdi, 1
    lea rsi, [rbx + 8]
;   [prog.baz:174:19] write_pos
    mov rdx, qword [rbx + 56]
;   [prog.baz:174:19] bounds check begin
;   [prog.baz:174:19] lower bound
;   [prog.baz:174:19] rdx lower bound covered by the unsigned upper bound
;   [prog.baz:174:19] upper bound
    cmp rdx, 20
    ja baz_bounds_line_174
;   [prog.baz:174:19] bounds check end
;   [prog.baz:174:5] allocate named register rax
    call baz_write
;   [prog.baz:174:5] free named register rax
;   [prog.baz:174:5] free named register rdx
;   [prog.baz:174:5] free named register rsi
;   [prog.baz:174:5] free named register rdi
    ret
; free backend register rbx
size.func.print_num equ 64
; frame overflow handler (--checks=frame)
baz_frame_overflow:
;   print message to stderr
    mov rax, 1
    mov rdi, 2
    lea rsi, [baz_frame_overflow_message]
    mov rdx, 23
    syscall
    mov rdi, 254
    jmp baz_exit
section .rodata
baz_frame_overflow_message:
db `\npanic: frame overflow\n`
section .text
; overflow failure handler (--checks=overflow)
baz_overflow_line_56:
    mov rbp, 56
    jmp baz_overflow_panic_file_0
baz_overflow_line_68:
    mov rbp, 68
    jmp baz_overflow_panic_file_0
baz_overflow_line_105:
    mov rbp, 105
    jmp baz_overflow_panic_file_0
baz_overflow_line_150:
    mov rbp, 150
    jmp baz_overflow_panic_file_0
baz_overflow_line_155:
    mov rbp, 155
    jmp baz_overflow_panic_file_0
baz_overflow_line_162:
    mov rbp, 162
    jmp baz_overflow_panic_file_0
baz_overflow_line_169:
    mov rbp, 169
    jmp baz_overflow_panic_file_0
baz_overflow_line_170:
    mov rbp, 170
    jmp baz_overflow_panic_file_0
baz_overflow_line_181:
    mov rbp, 181
    jmp baz_overflow_panic_file_0
baz_overflow_line_183:
    mov rbp, 183
    jmp baz_overflow_panic_file_0
baz_overflow_line_213:
    mov rbp, 213
    jmp baz_overflow_panic_file_0
baz_overflow_line_216:
    mov rbp, 216
    jmp baz_overflow_panic_file_0
baz_overflow_line_217:
    mov rbp, 217
    jmp baz_overflow_panic_file_0
baz_overflow_line_247:
    mov rbp, 247
    jmp baz_overflow_panic_file_0
baz_overflow_line_273:
    mov rbp, 273
    jmp baz_overflow_panic_file_0
baz_overflow_line_282:
    mov rbp, 282
    jmp baz_overflow_panic_file_0
baz_overflow_line_345:
    mov rbp, 345
    jmp baz_overflow_panic_file_0
baz_overflow_line_350:
    mov rbp, 350
    jmp baz_overflow_panic_file_0
baz_overflow_line_408:
    mov rbp, 408
baz_overflow_panic_file_0:
;   print message to stderr
    mov rax, 1
    mov rdi, 2
    lea rsi, [baz_overflow_panic_file_0_message]
    mov rdx, 29
    syscall
    mov rbx, 249
    jmp baz_report_line
section .rodata
baz_overflow_panic_file_0_message:
db `\npanic: overflow at prog.baz:`
section .text
; bounds failure handler (--checks=upper or --checks=lower)
baz_bounds_line_97:
    mov rbp, 97
    jmp baz_bounds_panic_file_0
baz_bounds_line_156:
    mov rbp, 156
    jmp baz_bounds_panic_file_0
baz_bounds_line_163:
    mov rbp, 163
    jmp baz_bounds_panic_file_0
baz_bounds_line_168:
    mov rbp, 168
    jmp baz_bounds_panic_file_0
baz_bounds_line_174:
    mov rbp, 174
    jmp baz_bounds_panic_file_0
baz_bounds_line_246:
    mov rbp, 246
    jmp baz_bounds_panic_file_0
baz_bounds_line_247:
    mov rbp, 247
    jmp baz_bounds_panic_file_0
baz_bounds_line_273:
    mov rbp, 273
    jmp baz_bounds_panic_file_0
baz_bounds_line_274:
    mov rbp, 274
    jmp baz_bounds_panic_file_0
baz_bounds_line_275:
    mov rbp, 275
baz_bounds_panic_file_0:
;   print message to stderr
    mov rax, 1
    mov rdi, 2
    lea rsi, [baz_bounds_panic_file_0_message]
    mov rdx, 27
    syscall
    mov rbx, 255
section .rodata
baz_bounds_panic_file_0_message:
db `\npanic: bounds at prog.baz:`
section .text
baz_report_line:
;   line number is in 'rbp'
    mov rax, rbp
;   convert to string
    lea rdi, [rsp - 1]
    mov byte [rdi], 10
    dec rdi
    mov rcx, 10
.convert_loop:
    xor edx, edx
    div rcx
    add dl, '0'
    mov [rdi], dl
    dec rdi
    test rax, rax
    jne .convert_loop
    inc rdi
;   print line number to stderr
    mov rax, 1
    mov rsi, rdi
    mov rdx, rsp
    sub rdx, rdi
    mov rdi, 2
    syscall
    mov rdi, rbx
baz_exit:
    mov rax, 60
    syscall

baz_read:
    test rdi, rdi
    jne baz_bad_descriptor
    xor eax, eax
    syscall
    ret
baz_write:
    lea rax, [rdi - 1]
    cmp rax, 2
    jae baz_bad_descriptor
    mov eax, 1
    syscall
    ret
baz_bad_descriptor:
    mov rax, -9
    ret
; free backend register rbp

section .data
align 16
dat:
; [prog.baz:23:7] hello
; [prog.baz:23:15] i8[21]
db `hello world from baz\n`
; [prog.baz:24:5] prompt1
; [prog.baz:24:15] i8[12]
db `enter name:\n`
; [prog.baz:25:5] prompt2
; [prog.baz:25:15] i8[20]
db `that is not a name.\n`
; [prog.baz:26:5] prompt3
; [prog.baz:26:15] i8[6]
db `hello `
; [prog.baz:27:9] dot
; [prog.baz:27:15] i8[1]
db `.`
; [prog.baz:28:10] nl
; [prog.baz:28:15] i8[1]
db `\n`
; [prog.baz:29:7] colon
; [prog.baz:29:15] i8[2]
db `: `
; padding: 1 B
times 1 db 0
; [prog.baz:30:8] nums
; [prog.baz:30:15] i64[4]
dq 1
; [prog.baz:30:15] zero remaining elements: 3 * 8 B = 24 B
times 24 db 0
; [prog.baz:31:8] str1
; [prog.baz:31:20] i8
db 3
; [prog.baz:31:15] zero remaining fields and padding: 127 B
times 127 db 0
; [prog.baz:32:8] str2
; [prog.baz:32:20] i8
db 3
; [prog.baz:32:23] i8[127]
db `baz`
; [prog.baz:32:23] zero remaining elements: 124 * 1 B = 124 B
times 124 db 0
; [prog.baz:34:5] greeted
; [prog.baz:34:15] i8[15]
db `names greeted: `
; padding: 1 B
times 1 db 0
; [prog.baz:35:7] names
; [prog.baz:35:15] i64
dq 0
dat.end:

section .bss.vars nobits alloc write
align 16
vars:
resb 65536
vars.end:

;           noinline functions:
;                    factorial: 1 body, 2 calls, 29 instructions
;                    print_num: 1 body, 2 calls, 65 instructions
;
;   removed jumps to next code: 74
;    removed unreachable jumps: 2
; removed same target branches: 0
; inverted branches over jumps: 7
; removed reloads after stores: 0
;      removed register copies: 0
;    removed tests after setcc: 54
; max scratch registers in use: 4
;            max scopes in use: 10
;                     dat size: 376 B
;              dat var padding: 8 B
;           max body vars size: 1045 B
;                 instructions: 820
;
; register use at the peak: 6 of 13 registers live, 2 named by instructions
;
;   held  frame, registers (allocated at)
;      6  print_num (noinline body)
;           r15 156:13
;           r14 156:18
;           r13 156:27
;           rax 156:31 (named)
;           rdx 156:31 (named)
;           r12 156:31
;
; the peak is in a function with a body of its own, compiled with all 13
; registers free, its callers are not on this stack
;
; per callee, the most registers one call holds itself
;
;   own  calls  callee
;     6      2  print_num (noinline body)
;     4      1  main
;     4      9  print
;     4      1  str.input
;     4      1  str.print
;     3      2  factorial (noinline body)
;     1     60  assert
;     1      3  baz
;     1      1  inv
;     0      2  bar
;     0      1  faz
;     0      1  greet
;     0      1  object.at
;     0      2  point.at
;     0      2  point.fooz
;     0      2  point.sum
;     0      1  point.x
;
; calls of functions with a body of their own save the registers held at the
; call, in a noinline body also its frame base
;
;   saved  calls  callee, most saved at
;       1      2  factorial 182:19
;       0      2  print_num 409:9
```
