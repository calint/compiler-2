---
name: baz
description: How to write, compile, run and debug programs in the baz language ('.baz' files) of this repository. Use when creating or changing baz code.
---

# Programming in baz

Baz is a small, statically typed language compiled to x86_64 (Linux) and RV32I.
It looks like Go or C but differs in ways that make code written from habit
fail. Read sections 1 to 3 before writing code, look up the rest.

More detail: [`etc/tutorial.baz`](etc/tutorial.baz) (every feature, in runnable
code), [`roome/src/`](roome/src/) (a larger program),
[`README.md`](README.md) (options, targets).

## 1. Workflow

Build the compiler if `./baz` is missing: `./make.sh -O3 build`.

```text
./baz --checks=noub,line NAME.baz > /dev/null       compile only, shows the error
./run.sh NAME.baz                                   compile, assemble, run
printf 'some input\n' | ./run.sh NAME.baz           with input
./run.sh NAME.baz --target=rv32i                    another target
```

* `run.sh` turns on `--checks=noub,line`; plain `baz` has no run-time check on.
  Develop with the checks on.
* `run.sh` changes to the repository root first, so `NAME.baz` is relative to
  the root (or absolute). It writes its output files beside the source.
* `run.sh` exits with 0 whenever the program ran: read the last line,
  `returned: CODE`, for the exit code of the program.
* The compiler stops at the first error, `FILE:LINE:COLUMN: message`. The
  message usually names the fix. Fix it, compile again, repeat.
* Targets: `x86_64` (default), `rv32i` (Linux, qemu), `rv32i-qemu` and
  `rv32i-fpga` (bare metal). On bare metal, input from a pipe must end with the
  byte 4: `printf 'x\n\004' | ./run.sh NAME.baz --target=rv32i-fpga`.

## 2. A complete program

Reads lines and prints the sum of the numbers in each. It shows the usual
shape: `dat` strings, an output helper, a generic buffer with methods, a result
type for more than one value, byte-wise input and a `main`.

```baz
dat nl = "\n"
dat label = "sum: "
dat not_number = "not a number\n"

func print(s i8[]) {
    write(1, s)
}

# digits are taken from the negative value, the minimum has no positive one
func noinline print_num(num) {
    let size = 20
    var buf = i8[size]
    var n = num
    if n > 0 n = -n
    var i = size
    loop {
        i = i - 1
        buf[i] = i8('0' - n % 10)
        n = n / 10
        if n == 0 break
    }
    if num < 0 {
        i = i - 1
        buf[i] = '-'
    }
    write(1, buf, size - i, i)
}

type text<capacity> {
    data i8[capacity],
    len,
}

type line = text<80>

func text.is_full() res bool {
    res = self.len == capacity
}

func mut text.add(c i8) {
    self.data[self.len] = c
    self.len = self.len + 1
}

# false at the end of the input, a longer line is cut
func mut text.input() res bool {
    res = false
    self.len = 0
    var c = i8[1]
    loop {
        if read(0, c, 1) <= 0 break
        res = true
        if c[0] == '\n' break
        if self.is_full() continue
        self.add(c[0])
    }
}

type parsed {
    ok bool,
    value,
}

func noinline sum_of(l line) res parsed {
    res = {true, 0}
    var number = 0
    foo l.data, l.len {
        if e == ' ' {
            res.value = res.value + number
            number = 0
            continue
        }
        if e < '0' or e > '9' {
            res.ok = false
            return
        }
        number = number * 10 + e - '0'
    }
    res.value = res.value + number
}

func main() {
    var l = line
    loop {
        let more = l.input()
        if not more break
        let r = sum_of(l)
        if not r.ok {
            print(not_number)
            continue
        }
        print(label)
        print_num(r.value)
        print(nl)
    }
}
```

## 3. What differs from other languages

| habit | baz |
| --- | --- |
| `x += 1`, `x++` | `x = x + 1` |
| `var x i32 = 1`, `var x` | `var x = i32(1)`, the initializer gives the type |
| `while c { }`, `for` | `loop { if not c break ... }`, or `foo` over an array |
| `switch`, enum | `let` constants and an `else if` chain |
| `return v` | assign the named result: `res = v`; `return` takes no value |
| `f(x)` ignoring its result | rejected, write `let r = f(x)` |
| `write(1, "text")` | a string is no argument: `dat s = "text"`, `write(1, s)` |
| `s == "text"` | `dat` or `var` for the string, then `arrays_equal` |
| `if x` with an integer | `if x != 0`; a `bool` is not an integer, `int(b)` converts |
| `a or b and c` | parentheses are required: `a or (b and c)` |
| `(x) + 1` | parentheses around a single value are an error |
| `&&`, `\|\|`, `!` | `and`, `or`, `not` |
| `;` | none, statements need no separator |
| `//` comments | `#` to the end of the line |
| `null`, pointers, heap | none: arrays with indexes as links, `-1` for none |
| floating point, unsigned | none, use fixed point and masks |
| `int[3][3]` | none, an array of a type with an array field, or `a[y * w + x]` |
| `make().x`, `p == point{1, 2}` | store the call or the literal in a variable first |
| function pointers, closures | none, a parameter tested with `if`, or a method of a type parameter |
| forward and mutual calls | define a name above its use; join mutually recursive functions into one with a parameter that selects the part |

**Precedence** differs from C. From lowest to highest: `+ -`, `* / %`, `|`,
`&`, `^`, `<< >>`. Bitwise operators and shifts bind tighter than arithmetic:

```text
a + b << 1      is  a + (b << 1)
a * b >> 16     is  a * (b >> 16)
a & b + 1       is  (a & b) + 1
a & 3 == 3      is  (a & 3) == 3
```

**An expression continues** on the next line when that line starts with an
operator, so a line that starts with `-x` continues the one above.

## 4. Types and widths

* `int` is the default type, used where a type is left out: 64 bits on x86_64,
  32 bits on rv32i. `i8`, `i16`, `i32` are on every target, `i64` only on
  x86_64. All are signed. Write `i32` where the width matters.
* **The first element decides the type of an expression.** A constant has the
  default type, so `1 + small` is an `int` and `small + 1` is an `i8`. An
  assignment computes at the width of its destination instead.
* A narrower value widens by itself in an expression or an assignment. A wider
  one needs a conversion: `small = i8(wide)`.
* An argument that is a variable has exactly the type of its parameter:
  `f(int(b))` when `f` takes an `int` and `b` is an `i8`.
* The left side of a comparison is the wider one: `wide > small`, not
  `small < wide`.
* A conversion wraps, also the arithmetic in it: `i32(a * b)` is modulo 2^32.
  Without it an overflow is a panic under `--checks=overflow`. Use this for
  hashes, checksums and random numbers.

```baz
func widths() {
    var b = i8(0xe9)
    var code = int(b) & 0xff            # the byte as 0 to 255, widen first
    var digit = i8('0' + code % 10)     # convert the result, not the operand
    var h = i32(0x811c9dc5)
    h = i32((h ^ (i32(b) & 0xff)) * 16777619)
    var ix = h & 0x7fffffff % 64        # '%' is signed, mask first
    var high = h >> 28 & 0xf            # '>>' keeps the sign, mask the copies
    if code == 0 or digit == 0 or ix == high exit(1)
}
```

## 5. Declarations

```baz
let max_items = 4                       # constant, no storage
dat title = "items\n"                   # global data, writable, constant initializer
dat table = []{1, 2, 4, 8}              # size from the elements, type 'int'
dat total = 0

type point {x, y}                       # fields of the default type

type item {
    pos point,
    color i32,
    tags i8[2],
}

func declarations() {
    var zeros = i32[max_items]          # zeroed, the size is a constant
    var some = i32[4]{1, 2}             # the rest is zeroed
    var p = point                       # zeroed
    var q = point{1, 2}                 # fields in order, no names
    var it = item{{3, 4}, 0xff0000}
    var its = item[2]
    let sum = q.x + q.y                 # read-only, computed at run time
    p = {5, 6}                          # an assigned literal names no type
    q = {}                              # the zero value of any type
    its[1] = it                         # copies all fields
    if p == q or zeros == some exit(sum)
}
```

* `var` and `let` copy. To change an element write its path,
  `its[1].pos.x = 1`, or pass it to a `mut` parameter or method.
* Put tables and strings in a `dat`: an array in a function is written again at
  every call.
* A global initializer holds no call.
* The body of a function cannot declare the name of a parameter or the result
  again, a nested block can.

## 6. Functions and methods

```baz
type counter {n}

func add(a, b i32) res {                # 'a' and the result are 'int'
    res = a + b
}

func clear(arr mut i32[]) {             # 'mut' between name and type
    foo arr {
        e = 0
    }
}

func mut counter.step(by) {             # writes 'self'
    self.n = self.n + by
}

func counter.is_done(end) res bool {    # reads 'self'
    res = self.n >= end
}

func counter.at(n) self {               # constructor: 'counter.at(3)'
    self.n = n
}

func noinline fact(n) res {             # recursion needs 'noinline'
    res = 1
    if n <= 1 return
    let below = fact(n - 1)
    res = n * below
}
```

* Parameters are references, read-only without `mut`. A `let` cannot be passed
  to `mut`.
* The result is assigned on every path, or the function is rejected. Assigning
  a default first is the simplest way.
* A function has one result, which is not an array. Return a user type for
  several values; fill a `mut` array of the caller for an array.
* An array parameter `arr i32[]` takes a whole array, never `f(arr[2])`: pass
  the start index as another argument. `array_length(arr)` is known there but
  is no constant: it does not size a local array.
* Functions are inlined by default. Use `noinline` for recursion and for long
  bodies called from several places. A long chain of inlined calls can end in
  the error `out of scratch registers`: make one of them `noinline`.
* Deep recursion needs `--vars=SIZE` (default 65536 bytes) and on bare metal
  `--stack=SIZE`.

## 7. Control flow

```baz
func flow(limit) res {
    res = 0
    var i = 0
    loop {
        if i == limit break
        i = i + 1
        if i % 2 == 0 continue
        res = res + i
    }

    var arr = []{5, 6, 7}
    foo arr {
        arr[i] = e + n
    }
    foo arr, 2 {
        res = res + e
    }
}
```

* `foo arr` injects `e` (the element, assignable when the array is), `i` (the
  index) and `n` (the constant size of the array). They hide outer names, keep
  one with `let outer_i = i`. `foo arr, count` visits the first `count`
  elements, `n` stays the size.
* In a `loop`, step the counter before a `continue`, which skips the rest.
* `break` and `continue` act on the innermost loop, there are no labels.
* A single statement needs no braces: `if x == 0 return`.
* A statement after `break`, `continue`, `return` or `exit` in the same block is
  an error.
* `main` has no parameters. Its end is exit code 0, `exit(CODE)` ends the
  program with 0 to 255.

## 8. Aliasing

Parameters and results are references, so a call where two of them may name the
same storage is rejected, unless both are only read. The fix is a temporary
variable or other parameters.

```baz
func double(v) res {
    res = v * 2
}

# not 'swap(a mut, b mut)' called with two elements of one array
func swap(arr mut [], at, with) {
    let old = arr[at]
    arr[at] = arr[with]
    arr[with] = old
}

func aliasing() {
    var x = 1
    let doubled = double(x)             # not 'x = double(x)'
    x = doubled

    var arr = []{3, 1, 2}
    swap(arr, 0, 2)

    var p = [2]{1, 2}
    let first = p[0]                    # not 'p = {p[1], p[0]}'
    p[0] = p[1]
    p[1] = first
    if x != p[0] exit(1)
}
```

* A global that the function uses counts as an argument: `f(g)` is rejected
  when `f` writes `g`, or writes its parameter and reads `g`. Copy it first.
* Evaluation is left to right. `f(a[i], h(i))` is rejected when `h` writes `i`:
  store `a[i]` first.

## 9. Generics

```baz
type list<T type, capacity> {
    items T[capacity],
    len,
}

type pair {a, b}
type pairs = list<pair, 8>              # used through an alias
type ints = list<int, 16>

func mut list.push(item T) {            # parameters are not repeated
    self.items[self.len] = item
    self.len = self.len + 1
}

func last<L type, T type>(l L, out mut T) {
    out = l.items[l.len - 1]
}

func generics() {
    var ps = pairs
    ps.push({1, 2})
    var is = ints
    is.push(7)
    var n = 0
    last(is, n)                         # type arguments deduced
    if n != 7 exit(1)
}
```

* A type takes types (`T type`) and constants (`capacity`), a function only
  types.
* `var x = list<int, 4>` is an error, name an alias at the top level first.
* An error in a generic shows up at its first use.

## 10. Built-in functions

| call | note |
| --- | --- |
| `write(fd, arr, count, start)` | `fd` 1 or 2; `count` and `start` are optional; gives the bytes written |
| `read(fd, arr, count, start)` | `fd` 0; gives the bytes read, 0 at the end of the input |
| `array_length(arr)` | elements |
| `array_copy(src, dst, count)` | **source first**; `arr[i]` starts at an element; may only move down within one array |
| `arrays_equal(a, b, count)` | `a == b` compares whole arrays of one size |
| `exit(code)` | 0 to 255 |
| `int(x)`, `i8(x)`, `i16(x)`, `i32(x)`, `i64(x)` | conversions |
| `sector_read(sector, arr, start)`, `sector_write(sector, arr, start)` | 512 bytes of the sd card |

* There is no function to print a number: copy `print_num` of section 2.
* `write(1, arr)` writes the whole array, also trailing zeros. Keep the length
  beside a text and pass it as `count`.
* A `read` of a pipe crosses line ends and one of a terminal gives at most a
  line: read lines one byte at a time, as in section 2.
* To shift elements up within an array, loop from the top down.

## 11. Files

`include "lib.baz"` lines come before the definitions of a file. The path is
relative to the including file, each file is included once, and all names share
one scope.

## 12. When it fails

A failed check prints `panic: NAME at FILE:LINE`, without the place for `frame
overflow`, `stack overflow` and `sd card`, and sets the exit code:

| panic | code | usual cause |
| --- | --- | --- |
| bounds | 255 | an index, or a count of `foo`, `read`, `write`, `array_copy` |
| frame overflow | 254 | recursion too deep, larger `--vars` |
| division | 253 | a zero divisor |
| shift | 252 | a count below 0 or not below the width |
| overlap | 251 | `array_copy` up within one array |
| stack overflow | 250 | bare metal, larger `--stack` |
| overflow | 249 | wrap on purpose with `i32(...)`, or use a wider type |
| sd card | 248 | the file `sdcard.img` is missing or too short, or no card |

| compile error | fix |
| --- | --- |
| `is narrowed to 'i8'` | `i8(...)` around the whole expression, or make the first element wider |
| `is wider than ... swap the operands` | `b < w` becomes `w > b` |
| `expected type ... for parameter` | convert the argument |
| `may share storage with` | a temporary variable, see section 8 |
| `may return without setting its result` | assign a default at the top |
| `the result of 'f' is discarded` | `let r = f(...)` |
| `function 'g' not found` | define `g` above its caller |
| `is not a constant` | array sizes are constants, choose a maximum |
| `recursion of inlined function 'f' runs out of registers` | declare `f` `noinline` |
| `out of scratch registers` | split the expression with a `let`, or make a function of the listed calls `noinline` |

## 13. Before finishing

* Compile and run with `./run.sh`, also with `--target=rv32i` when the program
  is to be portable: `int` is 32 bits there.
* Test the edges: empty input, a full buffer, a negative number.
* Style: 4 spaces, `snake_case`, lowercase comments, and no `{}` on a
  default-initialized declaration (`var a = i8[4]`).
