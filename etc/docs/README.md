# baz: how the compiler works

The design documents of the compiler, in reading order: each chapter builds
on the ones before it. A source comment that says 'README 7.7' or 'README
chapter 8' means this document, not the 'README.md' of the repository root.
A four-digit number, e.g. (1711), is the test 'qa/coverage/tests/1711.baz'.

For a maintainer:

1. the language: 'README.md', then 'etc/tutorial.baz'
2. the code: the reading order in 1.1, the choices in chapter 7
3. build: './make.sh build' (clang++ with c++26), one translation unit
4. test: after './make.sh -O3 build', 'qa/coverage/test-coverage.sh
   --target=x86_64 run' (under a minute) and 'qa/coverage/test-cli.sh';
   'qa/coverage/test-all.sh' runs every target and suite with a coverage and
   sanitizer build, see its header for the tools it needs. A fixed bug gets
   a case: the reduced program as 'qa/coverage/tests/NNNN.baz' with the next
   free number, its line at the end of 'qa/coverage/cases.sh' (the kinds are
   in its header); 'ONLY=NNNN' runs it alone, 'UPDATE=1' writes its expected
   output, see the header of 'test-coverage.sh'. To see which listings a
   change touches: 'qa/coverage/compare-listings.sh' with a build of before
5. lint and format: 'qa/lint/clang-tidy.sh', 'qa/lint/cppcheck.sh',
   'qa/lint/check-all.sh' (the design rules), 'qa/lint/format-source.sh',
   'qa/lint/fix-source.py'; each script says what it does in its header
6. fuzzing: 'qa/fuzz/fuzz-all.sh', see 'qa/fuzz/README.md'
7. known limitations and planned work: 'etc/todo.txt'; the reasons of past
   decisions: 'etc/todo-resolved.txt'

## 1. Architecture: from source to assembly and binary image

### 1.1 Pipeline

```text
main.cpp         options, the backend for '--target', error printing
  |
program.hpp      parse every file, then compile: globals, 'main', noinline
  |              bodies, the checks of the bodies without their calls,
  |              handlers, routines, data; then the report
  v
nodes            statement.hpp, stmt_*.hpp, expr_*.hpp: a node parses
  |              itself through 'parse_toc', then compiles through
  |              'compile_toc' (toc.hpp, the names and the checks)
  v
machine.hpp      one virtual method per operation the front end needs,
  |              e.g. 'add_subtract', 'copy_block'; allocates the registers
  |              machine_x86_64.hpp, machine_rv32i.hpp and its targets
  v
assembler.hpp    buffers the lines and optimizes them
                 assembler_x86_64.hpp: nasm text
                 assembler_rv32i.hpp: llvm assembler text and binary image
```

The build is one translation unit: 'main.cpp' includes the headers.

The headers in layers: a header includes only headers of its own layer or a
lower one ('qa/lint/check-layers.py' checks it):

```text
1. vocabulary        token, lut, compile_error, operand, type,
                     constant_parser, constant_arith, source_files, access_path
2. assembler         assembler, assembler_x86_64, assembler_rv32i
3. backend           register_pool, machine, machine_x86_64, machine_rv32i,
                     machine_rv32i_linux, machine_rv32i_bare_metal,
                     machine_rv32i_qemu, machine_rv32i_fpga, register_report
4. names and checks  tokenizer, generics, ident_info, ub_reads, ub_assigned,
                     toc
5. nodes             statement, unary_ops, parse_lookahead,
                     decouple, parse_statement, stmt_identifier, ub_order,
                     bulk_operands, expr_*, stmt_*
6. driver            program, main.cpp
```

The backend reaches the higher layers only through callbacks: the versions
of 'machine::emit_most_efficient', the code of 'machine::dry_run' and the
emitters of the bulk operations compile statements.

Reading order, each step builds on the ones before it. 'read' marks what to
read through, 'skim' what to read by its header comments and class maps. The
whole takes more than a day.

```text
1. main.cpp, program.hpp, stmt_include.hpp
                               skim: the driver (from 'main' at the end of
                               the file up), the passes and the files
2. compile_error.hpp           read: the error every step throws (1.9)
   token.hpp, source_files.hpp, lut.hpp, constant_parser.hpp,
   constant_arith.hpp, type.hpp, operand.hpp, ident_info.hpp,
   access_path.hpp, ub_reads.hpp, ub_assigned.hpp
                               skim: the vocabulary of the node signatures
   toc.hpp, its file map       read the map only (the file is step 12)
   machine.hpp, its class map  read the map only (the file is step 13)
3. statement.hpp, unary_ops.hpp
                               read: the node interface
4. tokenizer.hpp, parse_lookahead.hpp
                               skim: the tokens and 'classify_term'
5. stmt_block.hpp, decouple.hpp, parse_statement.hpp
                               read: a block and the statements it parses
6. stmt_identifier.hpp         skim: a path of names, fields and indexes (6)
   ub_order.hpp                read: the order checks (3.1 to 3.5)
7. stmt_if.hpp, stmt_loop.hpp, stmt_loop_jump.hpp, stmt_return.hpp,
   stmt_builtin_foo.hpp
                               read: control flow, the simplest nodes
8. stmt_def_var.hpp, stmt_def_dat.hpp, stmt_assign_var.hpp
                               read: a variable defined and assigned
9. expr_zero.hpp, expr_arith.hpp, expr_bool.hpp, expr_type.hpp, expr_any.hpp,
   expr_type_impl.hpp, stmt_identifier_impl.hpp
                               skim: values, arithmetic, conditions,
                               instances and the write plan (3.7)
10. stmt_builtin_*.hpp, bulk_operands.hpp
                               skim: the built-ins
11. generics.hpp, stmt_def_func.hpp, stmt_def_func_param.hpp, stmt_call.hpp,
    stmt_def_type.hpp, stmt_def_type_field.hpp
                               skim: functions, calls (4), generics (2)
12. toc.hpp                    skim: the names while parsing and compiling
13. machine.hpp, register_pool.hpp, register_report.hpp, machine_x86_64.hpp,
    assembler.hpp, assembler_x86_64.hpp
                               skim: the operations, the registers (1.8),
                               the versions (5) and one backend
14. machine_rv32i.hpp, machine_rv32i_linux.hpp, machine_rv32i_bare_metal.hpp,
    machine_rv32i_qemu.hpp, machine_rv32i_fpga.hpp, assembler_rv32i.hpp
                               skim: the load/store backend and its targets
```

A first day: chapters 1, 7, 3 and 4, then the header comments and class maps
of steps 1 to 5.

The formatter sorts the members of a class by name within their section
banners, so a class does not read in the order its steps run; the class and
file maps at the top give that order.

Names most methods share: 'tc' the context of the phase ('parse_toc',
'compile_toc', or 'toc' for both), 'tz' the tokenizer, 'x' the 'machine',
'dst' the 'destination' of a value, 'src_loc_tk' the token an error, a
comment or a label points at, and 'indent' the depth of the listing lines.

Invariants the code relies on:

1. a statement parses in its constructor and emits nothing until compiled;
   a compile may run more than once (1.4)
2. the front end never writes assembly, it calls 'machine' operations
3. registers are freed in the reverse order of their allocation
4. a name is resolved again at every compile; an inlined parameter is bound
   to what its argument resolved to, never a copy
5. a 'destination' does not change after it is made
6. labels are named by source location and call path, so a body inlined
   twice gets distinct labels

### 1.2 Passes

1. Parse ('program' constructor). Every statement parses itself and emits
   nothing. The grammar needs the names (7.2), so the parse declares types,
   functions, constants and variables as it goes. Where a type or size comes
   from the initializer, the initializer is parsed twice
   ('initializer_declaration'). A generic definition is kept as text (2). A
   function is checked to set its result on every path (3.10). An included
   file is read once, named by the path the file system resolves.
2. Compile ('program::build'). The statements are walked again through a
   'compile_toc' over the same tables. Global initializers run before
   'main', an included file before the file that includes it. An inlined
   call compiles the callee's body in place (1.3). A noinline call asks for
   a body, compiled after 'main' (4.1). Then every function but 'main' is
   checked once without its calls (1.5). Last come
   the failure handlers, the routines used, the read-only constants, the
   data and the variables.
3. Output ('machine::finish', 'report_renderer', 'write_assembly'). The
   jumps are optimized (not with '--nopt'). Then, also with '--nopt':
   1. a load right after a store of its register to the same address is
      removed ('assembler::remove_reloads')
   2. rv32i: a register copy whose reads can take its source is removed
      ('assembler::remove_copies')
   3. x86_64: the test of what a 'setcc' just stored is removed
      ('assembler::remove_retests')
   4. rv32i: a jump that does not reach its target grows
      ('assembler_rv32i::resolve_jumps')

   The report is added as comments and the assembly written; the rv32i
   targets also write the image. An output that cannot be written whole
   leaves no image ('machine_rv32i::remove_image').

### 1.3 Names during compile: scopes and bindings

'toc_tables' keeps a stack of scopes: blocks, loops, 'foo' loops and
functions. One rule decides what a name means ('scope_stack::lookup'): look
in the scopes of the innermost function from the inside out, then in the
globals; the first scope that declares the name wins. The resolver, the
aliasing check and the parser's lookaheads all ask this one lookup.

1. A scope may not declare a name twice.
2. A local in a function body may not repeat a parameter or the result; a
   deeper block may.
3. A value hides a type or a generic function of its name: after 'let point
   = 3', 'point + 1' is the constant.
4. A generic parameter hides a global of its name, defined before or after
   it; a type parameter names no value ('type_param_named'). Where a type is
   written, a constant parameter is no type, so the global type is meant.
5. A name followed by '(' is a call.

An inlined call does not copy its arguments. Its function scope maps each
parameter to what the argument resolved to in the caller ('param_binding'):
'p' to 'world.rooms[i]' with the address computed once, '3' to the constant
3, an expression to a scratch register, an instance literal to a temporary.
The result maps to the destination of the call. A narrower integer result
widens into it ('inline_call::compile_widened'). A result passed to a 'mut'
parameter always gets storage ('body_uses::is_result_passed_as_mut').

Resolution gives an 'ident_info': a constant, a register or a variable with
its memory operand. A path resolves its root and steps each field.
'statement::compile' writes its value to a 'destination'.

Seven types answer "where is this value":

| type | what it holds | made by | read by |
|---|---|---|---|
| 'var_info', 'var_placement' ('ident_info.hpp') | a declared variable and where it lives | 'compile_toc::add_var' | the resolver |
| 'ident_info' | what a name resolves to | 'ident_resolver' | every node |
| 'param_binding' ('toc.hpp') | an inlined parameter bound to its argument | the inlined call | the resolver |
| 'destination' | where 'compile' writes: nowhere, a register or storage | the caller of 'compile' | 'compile' |
| 'place' ('stmt_identifier.hpp') | storage read or passed in place | 'as_place' | calls, io and bulk built-ins |
| 'storage_path' ('access_path.hpp') | the identity of the bytes a path names (3.3) | 'stmt_identifier::storage' | the no-UB checks |
| 'value_use' | the width a value is computed at and whether overflow is checked | 'compile_toc::use_of', 'toc::use_at' | the arithmetic |

### 1.4 Dry runs

Some code is compiled and then dropped:

1. a dry run ('compile_toc::dry_run'), compiled only for its checks: the
   check of a function without its calls (1.5) and code the compile skips
   (1.5.1)
2. the longer of two versions ('compile_toc::emit_most_efficient', chapter
   5)

A dry run writes no listing comments. What dropped code changed is put back
by its owner, also when an error unwinds it:

1. 'compile_toc::version_scope': the 'compile_toc::compile_state' (scope
   depth, inlining count, storage and frame peaks, reach state) and the
   read-only constants added
2. 'compile_toc::emit_most_efficient': sets the end state of the kept
   version again, including its read-only constants (3490)
3. 'machine::version_scope': the 'machine::version_state' (registers held,
   routines used, dry-run mode), the failure locations and the register log

So a statement can be compiled more than once. The class comment of
'compile_toc' lists each write of a compile and how it keeps this rule.

### 1.5 Checks

'--checks' turns on run-time checks: a compare and a branch to a failure
handler; 'line' adds the source line to the message. The compile-time rules
always hold (8.1).

The options are one record, 'check_options', held by the machine with the
checks its target cannot honor turned off ('machine::checks'). A check that
is an operation of its own, e.g. 'check_bounds', emits nothing when off. An
operation that can fail, e.g. 'divide', takes a 'runtime_check' from its
caller, which knows whether the value can fail ('expr_arith::emit_operation'
for a constant divisor, 'compile_toc::overflow_check' for a destination that
wraps).

The rule: whether a program is accepted does not depend on its calls, except
for what needs their arguments. So it may depend on inlining: in 'res = 1 <<
n' an inlined 'sh(65)' folds and is rejected, a noinline 'sh' checks at run
time. The run-time result never depends on inlining.

1. Every function is checked once without its calls, also one that nothing
   calls ('program::check_function_bodies', 'stmt_def_func::check_body'), in
   a dry run, like a noinline body. 'main' and a noinline body without array
   parameters need no such check: they take nothing from a call and were
   checked as they were emitted. So adding a call cannot make a rejected
   function accepted. Generic instances are checked like any function.
2. What a body lacks without a call is the arguments and the length of an
   unsized array parameter:
   1. a rule that needs the length is left to the calls: 's[7]' is
      accepted, 's[-1]' is not, nor a constant index whose element ends
      past the storage the target addresses (2199 to 2201); the 'n' of a
      'foo' over such a parameter is a read-only variable, not a constant
   2. where an inlined recursion ends may depend on the arguments, so in
      the check a limit of the compile ends the recursion instead of
      rejecting the function ('inline_call::check_recursion'). A recursion
      whose value arguments all fold and whose array arguments have their
      lengths nests alike at every call
      ('nests_alike_at_every_call'): its levels are compiled and the
      nesting limit is an error. Otherwise only its arguments are compiled
3. Outside such a recursion the check is judged like a noinline body, with
   its registers (1.8): running out of registers or storage rejects the
   function, also where every call would compile.
4. A noinline call in skipped code or in the check of a function asks for a
   body that is checked but not emitted ('program::check_noinline_bodies'),
   as an inlined call there compiles its body. Its errors carry the "called
   from" frame of the first such call.

#### 1.5.1 Code that is not reached

The parse rejects a statement after a path that cannot continue: after
'return', 'break', 'continue', 'exit', an 'if' that leaves on every path or
a 'loop' without 'break' ('stmt_block::trace_assignment').

The compile also knows the constant arguments of an inlined call: a branch
whose condition folds to false is not emitted, nor the code after a
statement that leaves on every path, e.g. after 'if n > 5 return' in an
inlined 'count(6)'. The compile tracks reach with the same join rules as the
parse ('assignment_flow'; 'compile_toc::is_reachable',
'compile_toc::path_merge', 'compile_toc::pop_scope').

The parse is only the first validation; every rule of the compile holds in
all code. Code that a compile skips is compiled for its checks in a dry run
('compile_toc::check_skipped'): in 'main', in a noinline body without array
parameters, in a global initializer and in the check of a body. That covers
a branch that folds to false, the branches after one that always runs, the
operands of 'and' and 'or' after the one that decides, the body of a 'foo'
whose count folds to 0, and the code after a statement that leaves. Such
code is judged as if it ran, with the registers in use where it stands.

At a call with constant arguments the skipped code is not checked: in
'ratio(10, 0)', 'if b != 0 { res = a / b }' guards the division, and the
check of the body without its calls holds the rules in it. That check has no
array lengths, so 'if false { res = x[5] }' at a call that gives 'x' 4
elements is accepted ('etc/todo.txt').

### 1.6 Reports

After the code, as comments: the noinline functions, the generic functions
never instantiated, the jump optimizations, the removed reloads, copies and
tests, and the usage ('report_renderer' in 'program.hpp').
'--report=registers' adds the use of registers at the busiest point
('register_report.hpp').

A noinline function is one line, e.g. 'fib: 1 body, 3 calls, 74
instructions'; 'no reuse' when each body serves one call, so inlining it
would not repeat code.

The usage entries:

```text
max scratch registers in use   the most scratch registers held at once,
                               without those an instruction names
max scopes in use              the deepest nesting of scopes
dat size                       the bytes of the 'dat' definitions
dat var padding                the padding between the dats and the variables
max body vars size             the most bytes of variables in use while one
                               body is compiled, the globals included; not
                               the frames of noinline calls, which stack at
                               run time ('--checks=frame'); not the least
                               '--vars', the check of an inlined function
                               needs storage too (1.5)
instructions                   the machine instructions of the code
```

The tables of '--report=registers' ('register_reporter'):

```text
register use at the peak  the registers live where the kept code holds the
                          most, by frame, each with where it was allocated
candidate frame           the inlined calls that could be made noinline and
                          the registers that would save, an estimate
per callee                the most registers one call holds
calls of functions with   the most registers a call saves
a body of their own
```

An error for running out of registers adds the first two tables taken at
the failure, the first titled 'register use at the failure'
('machine::register_error').

#### 1.6.1 Reading a listing

Each construct emits a comment with its source and location, then its code
under labels named by where it is written and by the inlined calls around it
('compile_toc::call_path_at'):

```text
if.L.C         an 'if' at line L, column C; '.N' its branch N, '.code',
               '.else', '.end'
cmp.L.C        a condition
bool.L.C.end   the end of a condition stored as a value
loop.L.C       a 'loop', '.end'
foo.L.C        a 'foo', '.continue', '.end'
init.L.C       the read-only bytes of a constant '{...}', 'str.L.C' a string
func.NAME..L.C a body inlined by the call at L:C, '.end'
func.NAME      a noinline body, 'func.NAME..len.4' for array lengths,
               'size.func.NAME' its frame size; 'f<i8>' is 'f..i8'
baz_NAME       a failure handler, a routine or its data, e.g.
               'baz_bounds_panic'; with '--checks=line' a stub per line,
               e.g. baz_bounds_line_9
.Lbaz_NAME.N   x86_64: a jump inside one operation; rv32i:
               '.Lbaz_jump.0' the skip of a grown branch, '.Lbaz_landing.NAME'
               where a far jump that borrowed 't0' restores it
1, 2, ...      rv32i: the other jumps inside one operation; the numbers
               repeat, '2f' is the next '2:' and '1b' the previous '1:'
```

E.g. 'if.7.5.36.13' is the 'if' at 7:5 in a body inlined by the call at
36:13. In a noinline body for array lengths the lengths follow the
location, e.g. 'loop.14.5.len.3.end'. A location in an included file is
'fN.L.C'.

The comment lines:

```text
bind x -> 3            a name of an inlined body bound at the call;
                       '(address: r15 + r14)' where a variable is (6.5)
src: operand           an operand read as stored; 'with unary ops', 'negated
                       operand', 'folded constant', 'expression' how else
? a < b                a condition, then each element at its 'cmp' label;
                       'shorthand' an operand alone, compared with 0,
                       ''and' inverted' an element of an 'or' list under a
                       'not', an 'and' of the negated elements; ''or'
                       inverted' one of an 'and' list under a 'not'
copy field 'x'         a part of an instance literal
zero padding: 4 B      the bytes no field writes; 'zero remaining fields
                       and padding', 'zero remaining elements' likewise
set array index        an index computed into a register
const n = 8            a 'let' known at compile time or a constant parameter
                       of a generic type, no storage
bounds check begin     a run-time check up to 'bounds check end'; likewise
                       'shift', 'division', 'overlap' and, on rv32i,
                       'overflow' (x86_64: a 'jo' alone)
2 parts, use mov       x86_64: a block copied or zeroed by moves
zero loop of 4-byte accesses
                       rv32i: a block handled in a loop of its widest access
address of argument 'a' to parameter 'p'
                       a frame slot of a noinline call (4.1); 'frame capacity
                       check', 'stack capacity check' its checks
allocate scratch register -> r15, free scratch register r15
                       the registers a step holds; 'named register rdi' one an
                       instruction or a call requires, e.g. 's11' or 'r11' for
                       the receiver of a noinline method (4.1), 'backend
                       register rbx' one the backend holds; a copy reads the
                       registers freed just before it and may load into them;
                       on x86_64 the dividend of '/' and '%' may load straight
                       into 'rax', above the line that allocates it
x: i64 (8 B @ [rbp + 8])
                       a variable, its size and where it is stored; in a
                       noinline body 'in: rec (address @ [s1])' a parameter
                       whose address is stored there, so an access loads the
                       address first, and 'self: rec (@ [s11])' the receiver,
                       whose address the register holds (4.1)
kept the second of two versions of 6 and 4 instructions
                       the version kept (5); 'kept the first of two versions,
                       inside a version' a choice not measured (5.2)
```

A comment with no instruction under it lost its code to an output pass
(1.2), e.g. the load of a value just stored, which the footer counts, or
names an element already in its destination, e.g. the first 'a' of
'a = a + b'.

The variables the compiler adds are named by the byte offset of the call:
'call-arg-OFFSET-I' and 'call-result-OFFSET-0'. The '-' keeps them apart
from source names.

The fpga emulator traps a misaligned access, which qemu user mode performs,
and prints its 'pc'. The line of the listing at that address, e.g. 0x20:

```text
llvm-mc -triple=riscv32 -mattr=-m,-a,-f,-d,-c -g -filetype=obj NAME.s -o NAME.o
ld.lld -m elf32lriscv -T qa/coverage/rv32i-image.ld -e _start -o NAME.elf NAME.o
llvm-symbolizer -e NAME.elf 0x20
```

### 1.7 Values known at compile time

A constant follows the rules of a variable; only the code differs, an
immediate instead of a load. One virtual, 'statement::fold', evaluates a
value known at compile time. Its result, 'folded_value', is either:

1. typed: it has the rules of a variable of its type, e.g. 'i8(300)', a
   constant argument of an inlined call, 'array_length', or 'let k = i8(3)'
2. untyped: a literal or a 'let' of literals, checked by its value where it
   is used, e.g. 'let k = 5' fits an 'i8', 'let k = 300' does not

The default type ('int') is the width of a register: 'i64' on x86_64, on rv32i
a 32 bit type of its own, not 'i32' (7.12). A variable without a type has it,
and so has a list led by a literal where no destination gives the width, since
the first element decides the type: 'var m = 1 << k' is computed in the default
type, 'r = 1 << k' at the width of 'r'. Its arithmetic depends on the target
(chapter 8); a portable program writes the type. The narrowing rules treat it
as 64 bits wide on every target ('type::is_wider_than'), so they do not depend
on the target. An array size is computed at 'i64' on every target
('stmt_array_size').

Where a value is used is a 'value_use': the width it is computed at and
whether its overflow is checked ('compile_toc::use_of', 'toc::use_at').

A conversion 'T(arg)' ('stmt_builtin_convert') behaves like a temporary of
type T. Its argument is computed at the wider of T and its own type, and
wraps ('destination::as_wrapping'). A call inside it is checked as anywhere.

'fold' does not check that the value fits. 'statement::fold_checked' adds
the narrowing check, so a folded value is rejected where a computed one is,
with the same error (7660 to 7663). The constants leading a list fold
together, so under the overflow check 'c = 100 + 100 + b' of an 'i8' is
rejected at compile time, while 'c = b + 100 + 100' is checked at run time.
A constant on the left of a comparison is moved to the right
('compile_comparison'), so '300 == s' is rejected as 's == 300' is.

The result: a typed constant and a variable of the same type and value get
the same verdict and result. The spelling mode of 'qa/fuzz/fuzz-exprs.py'
checks it.

### 1.8 Registers

The front end holds registers, the backend names and picks them
('register_pool.hpp', 'machine'):

1. A register has one of three holders: a scratch register
   ('machine::alloc_scratch_register'); a named register fixed by an
   instruction or the calling convention, e.g. 'rcx' of a shift count on
   x86_64 or the receiver register of a noinline method (4.1)
   ('machine::alloc_named_register'); or the backend's own, the variables
   base and the frame base of a noinline body.
2. Registers are freed in the reverse order of their allocation by the
   scope that holds them: 'machine::held_registers' in the front end,
   'machine::operation_scope' in the backend.
3. No free scratch register is the error kind 'out_of_registers' (1.9). A
   named register held by a scratch value is the same kind, since which
   register a value takes depends on how many are live.
4. An inlined body compiles with its caller's registers held, so a deep
   chain of inlined calls can run out where noinline would not. The check
   of a body (1.5) is compiled like a noinline body
   ('stmt_def_func::compile_in_frame'), with one register fewer than 'main',
   which has no frame base; skipped code keeps the registers held where it
   stands.

### 1.9 Errors

An error is a 'compile_error' at the token that caused it. Its location is
'file:line:column', the column in bytes. The first error ends the compile
(7.8); 'main.cpp' prints it with its frames, the includes that loaded its
file and its 'detail', e.g. the register use at the failure.

1. Frames are added while the error unwinds: an inlined call adds "called
   from", a generic instance the instances that led to it
   ('generic_trace'), a noinline body the call that needed it (4.1). Equal
   frames in a row print once with their count.
2. Kinds ('compile_error::error_kind'): 'source', an error of the program,
   and the limits of the compile ('compile_error::is_limit'):
   'out_of_registers', 'out_of_storage' and 'inlining_limit'. Three places
   read the kind instead of ending the compile: a version that reaches a
   limit is dropped (5.3), an inlined recursion that runs out of registers
   is reported as the recursion, and an inlined recursion in the check of a
   body ends at a limit (1.5). The comment of 'error_kind' names the
   functions.
3. A file that cannot be read is an 'unlocated_error', located at its
   'include' ('program::parse_include'). A byte order mark or a lone
   carriage return is rejected before the first token
   ('tokenizer::assert_source_well_formed').
4. A message stays on its line and is valid UTF-8: a control byte, invalid
   UTF-8 or an invisible character is shown as '\xNN' ('printable',
   'is_escaped_code_point').

## 2. Generic types: how 'type' with parameters becomes real types

### 2.1 The three kinds of 'type'

```text
type point { x, y }                       plain
type text<capacity> { ... }               generic
type text<capacity> = list<i8, capacity>  generic, based on another
type str = text<127>                      alias, a real type
```

A plain type is a type right away.

A generic type is not a type, it is a recipe: its fields depend on the
parameters. Nothing is checked inside it yet; the compiler only remembers
where its text starts.

Only an alias makes a real type, by reading the recipe again with the
arguments filled in. Reading the text again means an instance is checked
and laid out exactly like a type written by hand (7.4). The alias also
gives the instance the name that errors and labels print.

### 2.2 Plain type

The fields are read between '{' and '}', separated by ',' (a trailing ','
is allowed). A field without a type has the default type.

### 2.3 Generic type

```text
type list<T type, capacity> {
    array T[capacity],
    len,
}
```

'T type' is a type parameter, 'capacity' a constant parameter. A parameter
may not be a keyword, a built-in name, the name of the type, of its base or
of another parameter. It hides a global of its name (1.3).

The braced block is skipped unread, so an error in the fields is found only
when an alias reads them. A keyword that starts a definition, e.g. 'func',
ends the skip, so a missing '}' is reported at the next definition.

### 2.4 Generic type based on another generic type

```text
type text<capacity> = list<i8, capacity>
```

This specializes a generic type without repeating its fields. The base must
be a generic type with as many parameters as arguments given (1054). The
arguments are kept as written, since they may name parameters that have no
value yet.

### 2.5 Alias

```text
type str = text<8>
```

Each argument is checked against its parameter: a type for a type
parameter, a constant for a constant parameter. The result, a list of
'generic_arg', builds the instance (2.6); then 'str' is registered and its
methods are made (2.7).

### 2.6 Building the instance, level by level

The bases are followed down until one has fields of its own:

```text
str = text<8>
  level 1: text, arguments capacity = 8
           base is list<i8, capacity>
  level 2: list, arguments T = i8, capacity = 8
           no base: read the fields here
```

At each level a 'parse_toc::generic_scope' makes the parameters visible,
the types in 'type_table' and the constants in a block of the scopes, and
the base arguments are resolved in it; it ends before the next level, so a
base may reuse the same parameter names. At the last level the fields are
read from the saved text, so 'str' gets 'array i8[8]' and 'len'. Every level
is recorded as an instance, so the methods of every level are made for 'str'
and an error can name each step.

### 2.7 Methods

```text
func list.is_full() res bool { ... }
```

A method of a generic type is a recipe too: every instance gets its own
copy, read again with its arguments.

1. When an alias is made, the methods of every level are made in the order
   they are defined.
2. A method defined after some aliases is made at once for each of them, so
   the order in the source does not decide which instances have it.
3. In a method the name of its generic type is the type of the instance, e.g.
   'other list' of 'func list.append(other list)'. Any other generic type
   needs an alias, also in a field, so 'e entry<K, V>' in a generic type is
   rejected: the type of 'e' is made a parameter, which the alias fills in.

### 2.8 Errors

An error in an instance is caused by the arguments but sits in the generic
text, so it is reported where the bad code is, followed by each step that
led there:

```text
type list<T type, capacity> { ... }
type text<capacity> = list<capacity, capacity>
type str = text<8>

example.baz:9:28: generic parameter 'T' of 'list' needs a type, got the
                  constant 'capacity'
type text<capacity> = list<capacity, capacity>
                           ^~~~~~~~
example.baz:11:6: instantiated by
type str = text<8>
     ^~~
```

An error inside a base adds one frame per base, e.g. 'list<i8, 8>'.

### 2.9 Order rules

1. A generic type is defined before an alias or a based type names it.
2. A method of a generic type may come before or after the aliases (2.7).
3. The fields and methods of a generic type see the names defined before
   them, also when a later alias instantiates them.
4. A generic parameter hides a global of its name wherever the global is
   defined (1.3).

### 2.10 Generic functions

```text
func make<T type>(n) res T { ... }
func same<T type>(a T, b T) res bool { ... }
func tokenizer.to<T type>() res T { ... }
```

A generic function has type parameters only. Like a generic type it is kept
as text and checked when a call needs an instance. A constructor cannot be
generic: 'point.at(...)' has no place for type arguments.

#### 2.10.1 Definition

A type parameter may not be a keyword, a built-in name, or the name of the
function, of the method's type, of another generic parameter, of a
parameter or of the result. It hides a global of its name (1.3).

For a call to omit the type arguments, the definition keeps the declared
types of its parameters and result ('generic_signature'). A call looks for
each type parameter in:

1. the first parameter declared with exactly that type or an array of it,
   e.g. 'a T' or 'a T[]'
2. the result, when declared 'res T'

A method of a generic type with type parameters of its own is one generic
function per instance of the type, e.g. 'str.append' (0770).

#### 2.10.2 Call: the type arguments

```text
make<str>(3)       written: T = str
same(s, t)         deduced from the argument 's': T = the type of 's'
x = tz.to()        deduced from the destination: T = the type of 'x'
```

Written type arguments must match the count and each names a type, not an
array: 'f<i32>(buf)' passes the 'i32[]' 'buf' to 'a T[]'.

Deduced, each type parameter is looked for in order:

1. The argument of the parameter declared with it (2.10.1, item 1). The
   arguments are parsed left to right at their parameter types, so the
   deducing argument is read ahead for its type
   ('generic_call::argument_type'). Only an argument whose text shows its
   type tells it:

   ```text
   same(s, t)              T = the type of 's', likewise a field or element
   same(k, t)              T = i8 for 'let k = i8(3)'
   same(true, b)           T = bool (1908)
   same(name{}, t)         T = name, likewise a constructor call
   same(i8{}, t)           T = i8, likewise 'i8' or 'name' alone (9045)
   same(mk(), t)           T = the return type of a non-generic 'mk'
   same(i8(n), t)          T = i8
   sum(b)                  T = i8 for 'a T[]' and 'b i8[4]' (0810, 8660)
   ```

   These tell nothing, and step 2 is tried:

   ```text
   same(1, t)              a number: its type depends on where it goes
   same(n, t)              an untyped constant
   same({}, t)             '{}' does not name a type
   same(s + 1, t)          an expression
   same(s.get(), t)        a method call
   ```

2. The destination, when the result is declared with it: the type the call
   is assigned to, also as an element of a list assigned to it. A
   conversion or a comparison gives none; a value computed in the default
   type, e.g. an index, gives 'int' (9041).

   ```text
   var m = name{}
   m = make(2)                 T = name, the type of 'm'
   c = k + make(2)             T = i16 with 'c' an 'i16' and 'k' an 'i8'
   c = i16(make(2))            rejected: "cannot deduce 'T' ..."
   ```

   'var m = make(2)' has no destination type, since 'm' takes its type from
   the call. A 'bool' destination counts only when the call is the whole
   value, e.g. 'b = make(2)' (3360).

3. If neither tells the type, every argument is still parsed in order, and
   after the ')' the first type parameter not deduced is reported. So the
   errors of the arguments come first, in the order of the call (2249, 3362
   to 3365, 4201). The call asks for the type arguments to be written:

   ```text
   example.baz:15:13: cannot deduce 'T' of generic function 'make', write
                      'make<...>'
   var m = make(2)
           ^~~~
   ```

   Written, the same call is 'var m = make<name>(2)'.

#### 2.10.3 Call: the instance

The instance is named like an instance of a generic type, e.g. 'make<str>'
or 'tokenizer.to<name>'. A label has no '<', '>', ',' or ' ', so there it
is 'tokenizer.to..name'; since a name has no '..', 'f<a, b>' ('f..a.b') and
'f.a<b>' ('f.a..b') stay apart.

An existing instance is reused, so each combination is checked once.
Otherwise the definition is read again with each type parameter naming its
argument, and added as an ordinary function. From then on the call is a
call of an ordinary function, inlined or noinline.

An error in the body is reported where the bad code is, then the call that
needed the instance, as in 2.8:

```text
example.baz:9:9: field 'size' not found in type 'name'
    res.size = n
        ^~~~
example.baz:13:13: instantiated by 'make<name>'
    var m = make<name>(2)
            ^~~~
```

#### 2.10.4 Order rules

1. A generic function is defined before a call names it.
2. The type of a parameter is fixed before its argument is parsed, so an
   argument is parsed at its type in the instance. This is why a deducing
   argument is read ahead; written type arguments make the instance before
   the arguments, deduced ones after them.
3. The body sees the names defined before the generic function, as a plain
   body does, and the methods and instances reached through its type
   arguments that are defined before the call.

### 2.11 Where in the code

```text
generic_registry (generics.hpp)       the generic definitions and the type
                                      instances
stmt_def_type_generic                 a generic type definition, kept as
  (stmt_def_type.hpp)                 text
type_instantiator (stmt_def_type.hpp) a type instance from an alias
stmt_def_func_generic                 a generic function definition, kept
  (stmt_def_func.hpp)                 as text
func_instantiator (stmt_def_func.hpp) the instances of generic functions and
                                      the methods of type instances
generic_call (stmt_call.hpp)          the type arguments of a call
func_instance (generics.hpp)          what an instance keeps of its generic
definition_order (generics.hpp)       what is defined before what
generic_reparse,                      the text parsed again with each
  parse_toc::generic_scope (toc.hpp)  parameter naming its argument
generic_trace (generics.hpp)          the instances that led to an error
```

## 3. Reads and writes: the no-UB checks

### 3.1 Reads, writes and their order

Evaluation is left to right: the operands of a list, the arguments of a
call, the parts of a statement and the parts a literal writes. Code
generation follows the same order, so the checks walk a statement in that
order and check each read against the writes before it: the code that is
checked is the code that is emitted.

A name in an argument, a comparison side or a bulk or io argument is read
where it is used, after the later operands, so a call in a later operand
that may write it is rejected ('assert_not_written_later'). An arithmetic
list reads each operand at its place. The check is stricter than needed:
'p.get() == p.incget()' is rejected though the read comes first.

Each node lists its operands in evaluation order in 'visit_operands', and
the walks of the checks follow from it. Its default is
'std::unreachable()', so a node that does not list its operands fails a
test that reaches it instead of skipping the checks. An operand is a
'node_operand' ('ub_reads.hpp'). The class comment of 'statement' lists the
walks, the header of 'ub_order.hpp' the order checks. The aliasing of call
arguments is not an order: see 3.2 to 3.7 and 4.2.

### 3.2 Aliasing: the problem

Two accesses to the same root variable alias when they can reach a common
byte. With a run-time index the byte is not known, so the check asks "can
these ever be the same byte for some value of the indexes".

The check answers "disjoint" only when that is proven. Anything unknown is
"may alias": a missed alias is undefined behavior, a false alarm only asks
for the code to be written differently.

### 3.3 The path

An access is the path from its root variable: one step per field, constant
index or run-time index. A constant index is a range of indexes: one long
for 'a[1]', longer for the elements a literal writes at once (3.7) and to
the end for the start of a bulk operand (3.6).

```text
step         holds
field        offset of the field in its parent, a range of one
index range  the first index and the end
run-time     the range of every index, from 0 to 'access_path::run_time_end'

rooms[i].items[1].name

steps:  index (run-time)  field 'items'  index (constant 1)  field 'name'
```

Two paths from the same root follow the same types, so at one position both
are fields or both indexes. Fields never overlap, so different offsets are
different fields.

### 3.4 Why paths and not bytes

A run-time index turns one byte range into a set of ranges spaced by the
element size; comparing such sets means lining up periods and alignment. A
path keeps the structure the bytes lose: two accesses that take different
fields at the same position never meet, whatever the indexes. So the check
is exact for every path the language can write.

### 3.5 Comparing two paths

The steps are walked together, and one test, whether the ranges meet,
decides every row ('access_path::overlaps'):

```text
run-time index on either side             => go on, its range meets any
field, different offset in the parent     => disjoint
constant index ranges, no index in both   => disjoint
same field (same offset) or ranges meet   => go on
paths ran out                             => may alias (one is inside the
                                             other, or they are the same)
```

Examples:

```text
'items[i].id' and 'items[j].name'
    different fields                                  => disjoint
'items[i].name' and 'items[j].name'
    same field, run-time index                        => may alias
'es[1].items[i].f' and 'es[k].other'
    [1] and [k] go on, 'items' and 'other' differ     => disjoint
'arr[1]' and 'arr[2]'
    different constant indexes                        => disjoint
'arr[1]' and 'arr[i]'
    run-time index                                    => may alias
'arr[i - 1]' and 'arr[i]'
    run-time indexes, their values are not compared   => may alias
'es' and 'es[i].other'
    the first path ran out                            => may alias
```

### 3.6 Building paths

'.name' adds a field, '[3]' a constant index, '[i]' a run-time index. The
start of a bulk operand, e.g. 'g[1]' of 'array_copy(s, g[1], 3)', adds the
range from it to the end of the array. The whole variable has the empty
path.

A parameter or the result of an inlined call is a root variable of its own:
storage it shares with a name of the caller is rejected at the call (4.2).
The element 'e' of a 'foo' stands for its array with a run-time index.

### 3.7 A value written in parts

A value is written part by part in the order 'compile' writes it
('plan_writes' makes a 'write_plan'): a field list field by field, an array
literal element by element, a list of constants, a string, the zeroed rest,
a call or a copy at once. A 'dat' folds the values of the same plan at the
parse and emits it as data lines. Each read in a part is resolved to its root
variable ('toc::storage_of'), so the 'e' of a 'foo' and its array are the
same variable:

```text
p = {p.y, p.x}                 'x' is written first, then 'p.x' reads it =>
                               "'p.x' is read but has been overwritten in the
                               same statement"; with a run-time index on either
                               side "may have been overwritten"

e = {1, ps[0].x}               the same in a 'foo' over 'ps', 'e' may be
                               'ps[0]': "may have been overwritten"

e = ps[1] * 2 + ps[1]          'e' may be 'ps[1]': the compile would write
                               'e' before it reads 'ps[1]' again, so the value
                               goes through a scratch register
```

The last case is decided by
'expr_arith::destination_is_clobbered_before_read'.

### 3.8 Fuzzing the aliasing check

The aliasing check is tested against a brute force over the bytes, trying
every value of every run-time index: 'qa/fuzz/fuzz-alias.sh'.

### 3.9 What a call does

The parse summarizes each body ('body_uses', 4.2): the globals it reads and
writes, also through its calls, and what it reads and writes of each
argument, e.g. only 'q.y' of 'sety(q)' ('stmt_call::visit_callee_effects').
A path passed on to a call is recorded as read whole (8.3). A function that
calls itself has no complete summary yet, so there a 'mut' argument counts
as written whole and another as read whole; no fixed point is needed.

### 3.10 Definite assignment

'ub_assigned.hpp' tells which bytes of a function's result are set before
they are read. 'assignment_flow' walks the body; every path must set the
result before it returns ('stmt_def_func::assert_sets_result'). Each
statement reports what it does ('assign', 'end_path', 'record_break'), the
walk joins the paths, and 'assigned_bytes' keeps the bytes set on every
path. A read outside them is "result 'res' is read before it is set". The
same walk finds unreached statements (1.5.1).

A variable is set where it is declared, so the only local that can be read
unset is one its own initializer names, 'var x = x + 1', which the resolver
rejects ('scope::initializer').

Unlike aliasing, this check needs bytes, since it asks whether a read is
inside what was assigned:

```text
type point {x, y}

func point.at(x) self {        a constructor must assign every field: it
    self.x = x                 assigns the bytes of 'x', not those of 'y'
}                              => "function may return without setting
                               its result 'self'"

func make() res point {        the same for the result of a function
    res.x = 1
}
```

Both checks share one walk ('statement::visit_reads'), which hands out the
path of each read; a path from the result also keeps its bytes. After a
run-time index the element is unknown, so the bytes are the whole array: a
write through 'arr[i]' assigns nothing, and a read through it needs the whole
array assigned.

## 4. Noinline calls: the frame and the shared storage

### 4.1 The call and its frame

A noinline function has one body per set of lengths of its array arguments,
asked for by the first call that needs it ('compile_toc::add_noinline_body')
and emitted after 'main'. Its callers pass addresses, not values
('noinline_call' in 'stmt_call.hpp'):

```text
frame base +------------------------+
           | caller's storage       |
frame      +------------------------+ <- 'storage_layout::next_frame_address',
address    | result address         |    the callee's frame base
           | argument address       |    one slot per parameter but a
           |                        |    method's receiver
           +------------------------+
           | callee's locals        |
           +------------------------+
```

1. The slots: the address of the result, then one per parameter
   ('stmt_def_func::frame_slots'). A method's receiver goes in a register
   ('r11' on x86_64, 's11' on rv32i). A value that is not a variable in
   memory goes through a temporary of the call. The arguments are computed
   in their order (1711).
2. The frame starts after the caller's storage, aligned to the size of an
   address, not at the stack pointer. The frame base is 'rbx' or 's1'; 'main'
   uses the variables base, 'rbp' or 's0'. A body's frame size is the peak of
   its storage, a constant named after the body ('frame_size_label').
3. 'machine::call_function' saves the registers allocated at the call on the
   stack, loads the receiver's address, sets the frame base, calls and
   restores them. The return address is on the stack too, on rv32i the body
   saves 'ra' there.
4. '--checks=frame' checks that the callee frame fits in '--vars'
   ('machine::check_frame_capacity'); '--checks=stack' on the bare-metal
   targets checks that the call fits in the stack
   ('machine::check_stack_capacity').

An error in the body carries the call that needed it as a frame
('noinline_body::call_tk', 'stmt_def_func::with_call_frame_on_error').

### 4.2 Shared storage

A noinline body is compiled once and receives addresses, so it cannot know
which arguments are the same variable; an inlined body treats a parameter as
a variable of its own too (3.6). So the error "may share storage" is
reported at the call.

The call is judged by what it passes and by the summary of the body
('body_uses', 3.9), without compiling the body
('stmt_call::assert_no_shared_storage'), so the verdict is the same inlined
and noinline. Of the result destination, the arguments and the globals the
callee uses, two may not reach the same bytes where one writes them:

1. 'f(a, a)' is rejected where 'f' writes 'p.x' and reads 'q.x', accepted
   where it reads 'q.y'
2. 'f(g)' is rejected where 'f' writes its parameter and reads 'g'
3. 'g = f()' is rejected where 'f' reads 'g'

A value without storage, a constant or '{1, 2}', shares nothing
(it has no place, 'stmt_call::argument_places').

## 5. Versions of the same code: compiled, measured, the shorter kept

### 5.1 Why

Some statements can be compiled in more than one way, and which is shorter
depends on code not compiled yet:

1. a memory destination: computing in place costs a load and a store per
   operation on rv32i, a scratch register one extra store
2. an indexed argument on rv32i (no base + index addressing): used as it is,
   every access adds base and index again; folded into a register, it costs
   one 'add' but holds a register

Predicting this needs a cost model that duplicates the code generator.
Compiling both and measuring is exact and needs no model (7.10). Other
choices are fixed, since measuring them gains little: five together 0.1% of
the rv32i code of the tests, a sixth 0.16% ('A.8.' and round 151 in
'etc/todo-resolved.txt').

The versions are measured in machine instructions, a pseudo instruction
counting as the ones it expands to. The shorter is kept, on ties the first;
a caller passes first the version without the extra register
('compile_toc::emit_most_efficient').

### 5.2 Nested choices take the first

A choice inside a version or a dry run is not measured: it emits its first
version ('machine::emit_most_efficient'). So the code under a choice
compiles twice whatever its depth, instead of doubling per level of nested
choices. This costs 0.15% of the rv32i code of the tests.
'--versions=nested' measures every choice and '--versions=last' keeps the
second of every choice, at that compile time cost.

Compile time grows with the input in two other places:

1. the padding of an instance: it is zeroed gap by gap, or as a whole past
   a gap count each backend measured, so thousands of gaps stay cheap
   ('machine::zero_padding')
2. deducing a type argument from a path parses the path twice, so a generic
   call nested in such an index doubles per level, e.g.
   'id(a[id(a[id(a[i])])])'; a written type argument avoids it

### 5.3 State: each version starts from the same machine

A version changes more than the lines it emits. The version scopes save what
it changes and put it back when it ends, also when an error unwinds it; the
kept version's end state is then set again (1.4 lists it by owner). So the
report describes the code in the output, and a routine that only a dropped
version calls is not emitted.

A version that hits a limit of the compile (1.9 item 2) is not available,
and the other one is kept, e.g. an inlined call with fifteen indexed
arguments on rv32i. The second version holds the registers of the first and
more, so only the second can run out alone; when the first runs out, its
error is reported. Any other error ends the compile. A dry run inside a
version keeps the kind of its error, so a limit that skipped code reaches
only in the second version drops that version (3150 to 3153).

What a failed version entered is left when its error unwinds:

1. 'assembler::capture' drops the lines it captured
2. the 'compile_toc::scope_entry' of each scope an inlined body entered pops
   it and its storage
3. the rv32i state of a bulk operation is a local of the call
   ('machine_rv32i::bulk_operation')

### 5.4 Testing the version that is dropped

Only the kept version runs, so a miscompile in the other one would stay
hidden: '--versions=first' and '--versions=last' keep that version instead,
and 'qa/coverage/test-versions.sh' runs the cases with each, and with
'--versions=nested'.

## 6. Addresses: how a path such as 'w.rooms[i].items[j].x' becomes an operand

### 6.1 The operand

A variable, a field or an element is reached through one memory operand:

```text
[base + index * scale + displacement]
```

The front end builds it ('compile_lea' in 'stmt_identifier.hpp', named
after the x86 instruction) and the backend lowers it:

```text
x86_64   base and index registers, scale 1, 2, 4 or 8, a 32-bit displacement
rv32i    a base register and a 12-bit offset; an index, a scale and a larger
         displacement are added into a register right before the access
```

So the path walk never asks how an access is encoded. It asks only which
scales the backend lowers ('can_lower_index_scale'), and an inlined call
asks whether the target has base + index addressing
('has_indexed_addressing', 5.1). The operand holds one index register, so a
second run-time index needs the address so far in a register first.

### 6.2 Walking the path

'compile_lea' walks the path from the root and keeps the operand so far:

```text
start      the storage of the root variable, '[rbp + 0]'; or the address of
           a parameter of a noinline function, loaded from its frame slot;
           or an address an inlined call already computed (6.5)
field      its offset is added to the displacement
constant   index * element size is added to the displacement, the index is
index      checked against the array size at compile time
run-time   the index is computed into a register and becomes the index of
index      the operand, with the element size as the scale; an operand that
           already has an index is folded into a register first
           ('path_address::fold_indexed_address')
```

The example below has

```text
type item { tag i8, x }               x86_64: 16 B, 'x' at 8
type room { id, items item[4] }       x86_64: 72 B, 'items' at 8
type world { rooms room[8] }
var w = world                         at '[rbp]'
```

A path of constants only is one displacement:

```text
w.rooms[1].items[2].x = 6             1 * 72 + 8 + 2 * 16 + 8 = 120

    mov qword [rbp + 120], 6
```

Two run-time indexes:

```text
w.rooms[i].items[j].x = 5

    mov r15, qword [rbp + 576]        i
    imul r15, 72                      72 is not a scale x86 encodes (6.3)
    lea r15, [rbp + r15 + 8]          'rooms[i].items' folded, the operand
                                      had an index already
    mov r14, qword [rbp + 584]        j
    sal r14, 4                        16 is not encodable either
    mov qword [r15 + r14 + 8], 5      '+ 8' is the field 'x'
```

On rv32i ('item' is 8 B with 'x' at 4, 'room' is 36 B with 'items' at 4, 's0'
points 2032 B past 'vars', 6.6) the scale 8 of 'j' stays in the operand and
is lowered at the store:

```text
    lw t0, -1744(s0)                  i
    slli t1, t0, 3                    i * 36 as (i * 8 + i) * 4
    add t0, t1, t0
    slli t0, t0, 2
    add t0, s0, t0                    'rooms[i].items' folded
    addi t0, t0, -2028                'w' at -2032, 'items' at +4
    lw t1, -1740(s0)                  j
    slli t2, t1, 3                    the operand '[t0 + t1 * 8 + 4]' lowered
    add t2, t2, t0
    li t3, 5
    sw t3, 4(t2)
```

### 6.3 The scale

An element size the backend lowers stays the scale: 1, 2, 4 and 8 on
x86_64, any power of two on rv32i. Any other size multiplies the index
register first ('scale_index'): 'imul' or a shift on x86_64, shifts and adds
on rv32i ('multiply_by_shifts_and_adds').

### 6.4 A constant added to an index

'w.rooms[i].items[j + 1]' needs no 'add': the '+ 1' becomes 16 more of
displacement ('compile_without_trailing_addend'):

```text
    mov qword [r15 + r14 + 24], 7     8 for 'x' and 16 for the '+ 1'
```

Not with the 'upper', 'lower' or 'overflow' checks, which test the whole
index or the '+ 1' itself; then the index is 'j + 1' in the register:

```text
    mov r14, qword [rbp + 584]
    inc r14
    cmp r14, 4
    jge baz_bounds_panic
    sal r14, 4
    mov qword [r15 + r14 + 8], 7
```

A run-time index is checked in its register before it is scaled. The start
of a bulk operation is checked with its count (7.14).

### 6.5 Addresses an inlined call computed

An argument with a run-time index is computed once at the call; the body
reaches it through its parameter, whose binding keeps the operand
('ident_info::at_address'):

```text
w.rooms[i].items[j].set(8)            func mut item.set(v) { self.x = v }

    ...                               r15 and r14 as in 6.2
    bind self -> w.rooms[i].items[j] (address: r15 + r14)
    mov qword [r15 + r14 + 8], 8      'self.x'
```

A path in the body starts at that address; a field adds its offset
('ident_info::field'). The registers stay allocated until the body is
compiled. On rv32i the body may instead use the address folded into one
register, whichever is shorter (5.1).

### 6.6 The bases

The parse places each 'dat' ('parse_toc::add_dat'), so the variables start
at a fixed point after the dats ('data_table::vars_start_bytes'), whatever
the order in the source. The dats are at negative offsets from 'vars',
followed by the padding that aligns the variables, and 'baz.ld' asserts the
order.

The variables base points a fixed distance past 'vars'
('variables_base_past_vars_bytes'):

1. x86_64: 'rbp' points at 'vars', loaded as an absolute address, since
   'vars' may be beyond the 2 GiB of a 'rip' relative 'lea'
2. rv32i: 's0' points 2032 B past 'vars', so the 12-bit offsets reach the
   first 4080 B of variables directly

A noinline body addresses its locals from its frame base, 'rbx' or 's1'.

### 6.7 Registers

A path ('stmt_identifier::path_address') adds the scratch registers it
allocates to those its caller holds. A fold may overwrite only the path's own
registers ('path_address::fold_register'):

```text
1. the register the caller loads the final address into anyway
2. a base the path loaded itself, an address held in a slot or an earlier
   fold
3. the index register being folded, the next index then gets a new one
4. otherwise a new register
```

The caller frees them in reverse order after its access, or before a copy
of the value, which may then load the value into one of them; so the
listing shows 'free scratch register' above the load.

### 6.8 Where in the code

```text
stmt_identifier::compile_lea          the walk of 6.2
path_address::indexed_element         a run-time index and its scale
                                      (stmt_identifier_impl.hpp)
path_address::fold_indexed_address    the second index
path_address::compile_index           the bounds check and the '+ c' of 6.4
                                      (stmt_identifier_impl.hpp)
stmt_identifier::info_at_address      what a path names, 'compile_lea' only
                                      where a walk is needed
                                      ('needs_compile_lea')
machine_x86_64::lower_address, machine_rv32i::lower_address
                                      what the target encodes
```

## 7. Design decisions

The choices a reader may question first: why each was made, what was
rejected and what it costs. A cost with planned work has an item in
'etc/todo.txt'; the other costs are accepted.

### 7.1 No intermediate representation

A statement compiles itself by calling the operations of 'machine', which
writes the instructions. There is one level to read, and each statement is
quoted above its instructions in the output.

Rejected: a lower-level representation with passes over it, another layer to
learn for optimizations that are local here; where the shorter of two forms
depends on later code, both are compiled (chapter 5).

Cost: no optimization across statements, e.g. a value stored and loaded
again by the next statement. Only a few peephole passes run on the output
(1.2 item 3; 'etc/todo.txt' section 2).

### 7.2 A node parses itself and keeps every token

A call is checked against its callee while it is parsed: type arguments are
deduced and a 'mut' argument must be writable. The grammar needs the names
too: 'point{' is an instance literal only when 'point' is a type, 'f<' a
generic call only when 'f' is generic. So a statement parses in its
constructor and declares names as it goes. It keeps every token with its
whitespace and comments, so the source is reproduced exactly
('--reproduce-source' checks it in every test).

Rejected: a tree built before the names are known; the checks of a call
would move to a second walk.

Cost: a name is defined before it is used, so two functions cannot call each
other ('etc/todo.txt' section 4).

### 7.3 One base class for every node

'statement' has 11 virtual methods; each node overrides the ones it needs.
Code asks a node capability queries ('operand_path', 'fold', ...), never its
kind.

Rejected: the nodes as a 'std::variant', which gains nothing when nothing
switches on the kind and boxes every child; one tree per concern, which
makes each node four classes kept in step.

Cost: a missing override shows when the compiler runs, not when it builds. A
default that no node should reach is 'std::unreachable()', so a missing
override fails a test that reaches it, as a crash without a message; the
stack in a debugger, of a './make.sh build', tells the node.

### 7.4 Generic definitions are text parsed again

An instance of a generic is its definition parsed again with each parameter
naming its argument (chapter 2). An instance is then an ordinary definition:
one code path, the same checks and errors.

Rejected: substituting arguments in a parsed tree; every node class would
need a copy, and the parser could not tell 'T{' or 'T.at' apart without
knowing what 'T' names.

Cost: an error in a generic definition shows at its first instance; the
generic functions never instantiated are listed in the report, a generic
type without an alias is not.

### 7.5 Calls are inlined, parameters are bound to arguments

The programs are super loops, so a call is compiled in place by default and
a parameter names its argument instead of copying it: no call overhead, and a
constant argument folds through the body. 'noinline' gives a function a body
of its own, for recursion and size.

Rejected: copying the arguments, a store per argument and no folding; a body
per function by default, a call and a return in the loop.

Cost:

1. a parameter and another name may reach the same bytes, so aliasing is
   checked at compile time (chapter 3, 4.2)
2. every function is checked without its calls (1.5)
3. a statement compiles once per inlined call and per version, so its
   compile must be repeatable (1.4)
4. an inlined body holds its caller's registers (1.8), and the limits of
   inlining ('inline_call': 64 levels of recursion, 256 open blocks and
   calls, 4096 calls inlined in one call) depend on the caller

### 7.6 'toc' is one facade over the tables, typed by phase

Every statement receives a context over 'toc_tables': the scopes, types,
functions, generics, data and storage layout. A context method changes state
or combines tables; a question to one table goes through its const accessor,
e.g. 'tc.scopes().lookup(name)'.

The phase is the type of the context: the parse takes a 'parse_toc', the
compile a 'compile_toc', and what both run, e.g. 'fold', takes their base
'toc'. So a compile-only method called by the parse does not build.

Rejected: passing the tables one by one, every signature would carry what
its callees need; one context with a run-time phase, asserted in every
method.

Cost: 'toc.hpp' holds about 4k lines, grouped by the maps above the
classes; a node can reach every table its phase reads.

### 7.7 One translation unit

'main.cpp' includes the headers and './make.sh build' compiles it in one
call ('CMakeLists.txt' serves only the profile build of 'scripts/perf.sh').
The include cycles between the node classes are broken in 'decouple.hpp',
'parse_statement.hpp', 'expr_type_impl.hpp' and 'stmt_identifier_impl.hpp'.
For the same reason three headers define members of an earlier class:
'tokenizer.hpp', 'register_report.hpp' and 'stmt_identifier.hpp'. A forward
declaration of a class used only by reference or pointer is allowed.

Rejected: a translation unit per header; each cycle between node classes
would need an interface of its own.

Cost: every change rebuilds everything.

### 7.8 The first error ends the compile

No code recovers from an error of the program; the three places that read
a limit of the compile drop it or report it as another (1.9 item 2), so no
error leads to a second, wrong one.

Rejected: several errors per run, each statement would need a recovery
point and later errors could be caused by earlier ones.

Cost: one error per run.

### 7.9 A range of an array is spelled two ways

'array_copy' and 'arrays_equal' take two arrays and one count, so each array
says where it starts: 'array_copy(a[1], b, n)'. 'read', 'write' and the
sector functions follow the system calls: the count and start are trailing
and optional, 'read(fd, a, n, 1)'. An element there, 'read(fd, a[1])', would
be unclear (one element or the rest?), so it is rejected
('stmt_builtin_io::assert_buffer_path').

Rejected: one spelling for both; the bulk functions would need a start per
array, and the io functions a required count.

Cost: two range models, 'bulk_operands' and 'stmt_builtin_io', sharing
'assert_constant_range'.

### 7.10 Two versions compiled and measured

Where the shorter of two forms depends on code not compiled yet, both are
compiled and the shorter is kept (chapter 5).

Rejected: a cost model, which would duplicate each backend.

Cost: the code under a choice compiles twice, and every compile must be
repeatable (1.4).

### 7.11 The front end holds registers in stack order

A node holds its scratch registers in a 'machine::held_registers', freed in
reverse order (1.8); there is no register allocator.

Rejected: virtual registers and an allocator, which need a representation
below the statements (7.1).

Cost: an expression can run out of registers where an allocator would
spill; the error advises to simplify it. The targets have different numbers
of registers, so acceptance can depend on the target (chapter 8).

### 7.12 The default type is the width of a register

'int' is 'i64' on x86_64 and a 32 bit type of its own on rv32i (1.7), so a
value of it needs no extension or second register.

Rejected: one default type on every target; 'i64' doubles every value on
rv32i, 'i32' gives up the width of x86_64.

Cost: the default type's arithmetic depends on the target, e.g. 'x + x'
with 'x' 2000000000 is 4000000000 on x86_64 and an overflow on rv32i
(chapter 8). A program that writes its types does not, except where the
default type is used whatever is written, e.g. an index.

### 7.13 The kind of a value is checked where it is parsed

The parse checks the kind of a value at its destination: a 'bool' or an
instance where a number is needed, a number where a 'bool' is, a whole array
where any of them is ('expr_any::assert_number_kind',
'expr_bool_op::assert_boolean_operands', 'assert_not_whole_array'). The
compile checks the width ('statement::assert_not_narrowed'), that of a call
argument the parse too ('stmt_call::assert_argument_type').

Why: every value passes one point at the parse, the constructor of
'expr_any', while the compile reaches a value in about seven ways; a check
in each is a type error accepted where one is missed. Since all code is
compiled (1.5.1), the phase changes no verdict.

Rejected: the compile as the one owner; each path that was covered showed
the next one.

Cost: one rule split by phase, the kind at the parse and the width mostly at
the compile.

### 7.14 The range of a bulk operation is checked after its count

The built-ins emit their arguments in source order and check a range once,
when all of it is computed: '0 <= start', '0 <= count' and 'start + count <=
length'. The io functions take the start last
('stmt_builtin_io::check_range'). The bulk functions take each start before
the count, so the address walk keeps it in a register
('lea_request::start_register') and 'bulk_operands::argument_emitters' checks
the range after the count. No element is read or written before the check.

Rejected: checking a start in the walk of its address too, a second model for
the same range; checking a constant count with the start, which computes the
second array after the check, out of source order; the count first, which
runs output and checks in the reverse of the source; the count first in the
language, a language change for a code generation detail.

Cost: a run-time start is held in a register while the count is computed; a
start out of bounds panics after the count has run, at the line of the count.

## 8. Undefined behavior: what is rejected and what is checked

The goal: every program the compiler accepts is free of undefined behavior
when compiled with '--checks=noub'. Each case below is rejected at compile
time or checked at run time, so a result does not depend on the target, on
inlining or on the version of code kept.

The exceptions:

1. the goal holds under 'noub'; by default the run-time checks are off (8.2)
2. the bytes that 'read' and 'sector_read' put into a buffer are not checked
   against their type (below)
3. the target, in the list below
4. whether a program is accepted may depend on inlining (1.5, 8.3) and on the
   run-time checks, which take registers; its result does not

What depends on the target, and nothing else does:

1. The default type, the width of a register (7.12): its arithmetic, its
   constants and its shift counts, e.g. 'var k = 3000000000' is rejected on
   rv32i. Some values are computed in it whatever is written: an index, the
   start and count of a bulk, io or 'foo', the code of 'exit', and a list
   led by a literal where no destination gives the width (1.7). E.g.
   'a[i + i]' with 'i' an 'i32' of 2000000000 panics 'bounds' on x86_64 and
   'overflow' on rv32i. Affects acceptance and result.
2. The types a target has: 'i64' is rejected on rv32i. Affects acceptance.
3. The number of scratch registers and the registers an instruction fixes
   (7.11); a run-time check may take some. E.g.
   'exit(int(arrays_equal(a[s], b, c)))' is rejected on x86_64, where both
   need 'rdi'. Affects acceptance.
4. The limits: '--vars', the memory addressed, the frame size (an address
   is 8 B or 4 B), the stack and the linker's placement on rv32i linux.
   E.g. a field 'i8[0x100000000]' is rejected on rv32i (1702, 1703; a count
   or index past 4 GiB: 2198, 2200, 2201). Affects acceptance and result.
5. The devices of the bare-metal targets: 'rv32i-qemu' has no sd card, so
   'sector_read' panics 'sd card'; 'rv32i-fpga' does not detect a sector
   past the end of the card, which panics on x86_64 and rv32i; on the uart a
   'read' returns at most one line, reads a carriage return as a newline and
   takes ctrl-d as the end of input without storing it; the memory of the
   device. Affects the result.

On every target 'read' serves only descriptor 0 and 'write' only 1 and 2;
any other returns -9 without a system call (2860, 2862, 6960). A descriptor or
a sector led by 'i8' or 'i16' is computed at 'i32'.

So under 'noub' the result of an accepted program does not depend on the
target when it writes its types, stays within the limits and keeps what item
1 computes in the default type within 32 bits.

'==' compares bytes, so the compiler keeps them determined by the fields: a
declaration zeroes its variable, a value written in parts zeroes what it does
not list ('expr_type::plan_unwritten'), a result written field by field has
its padding zeroed ('call_site::zero_result_padding'), and no conversion
makes a 'bool'.

The bytes that 'read' and 'sector_read' put into a buffer are assumed to be
written from the same type: a 'bool' is 0 or 1 and padding is 0. Other bytes
are not checked; a 'bool' read as 120 is true as a condition but equal to
neither 'true' nor 'false', and such a byte converts alike on every target
(7340).

The checks run in three phases: the parse rejects unassigned reads, wrong
kinds of value, narrowed arguments and constant indexes out of bounds, the
compile the order, the aliasing, shared storage and the other narrowing and
constants out of range, and the code the run-time checks.

### 8.1 The catalog

| class | example | how | option | tests |
|---|---|---|---|---|
| uninitialized read | 'var x = x', 'res' read before it is set | rejected ('toc' when it resolves a name in its own initializer, 'initializer_declaration::with_placeholder' in 'stmt_def_var.hpp'; definite assignment of the result, 'ub_assigned.hpp', 3.10) | always | 0095, 0096, 0455, 0456, 1289-1291 |
| an argument sharing bytes with another argument that the call writes | 'f(a, a)' with 'f' writing 'p.x' and reading 'q.x' | rejected ('stmt_call::assert_no_shared_storage', 4.2) | always | 0517, 0633, 0667 |
| a result or a global sharing storage with an argument | 'x = f(x)' with 'f' reading 'x', 'f(g)' with 'f' using the global 'g' | rejected ('stmt_call::assert_no_shared_storage', 3.6, 4.2) | always | 0514-0516, 0518, 0519, 0930 |
| a value written in parts reading a part written before it | 'p = {p.y, p.x}', 'q = {{1}, q.a[3]}', 'g = {7, gx()}' | rejected ('expr_any::assert_parts_not_clobbered' on the 'write_plan' of 'expr_type.hpp', 3.7) | always | 1590-1594, 1616, 1617, 1626 |
| evaluation order | 'f(arr[i], h(i))', 'i == h(i)' with 'h' writing 'i' | evaluation is left to right; an argument, a side of a comparison or a bulk or io argument that a call in a later one may write is rejected ('assert_not_written_later'), an arithmetic list reads each operand at its place; a destination that the value reads, also through a call, is written last ('reaches_destination'), 3.1 | always | 1618-1621, 1623, 1624, 1658; accepted: 1612-1615, 1622, 1625, 1660, 1684 |
| narrowing | 'b = w' with 'b' an 'i8' and 'w' an 'i16' | rejected ('statement::assert_not_narrowed' through 'fold_checked' and where a value is written ('emit_write_plan'), an argument is bound, two sides are compared, an index is computed or a list is converted); a conversion such as 'i8(w)' wraps on purpose (1.7) | always | 0715, 0845, 0854, 1005, 1006, 1008, 1010, 1011, 9090, 9091 |
| a constant out of range | 'a[9]' of 'a = i8[4]', 'x / 0', 'x << 70' | rejected ('is_constant_index_in_bounds' for an index, 'assert_constant_range' for the range of a bulk or io built-in, 'expr_arith::assert_constant_operand' for a divisor or a shift count, at a fold and at a constant step, 1.7) | always | 0298, 0299, 0740-0742, 1107, 1108, 2197, 2199-2201 |
| a constant expression that overflows | '0x7fffffffffffffff + 1' | rejected ('fold'), else it wraps | 'overflow' | 0984, 0991, 0999 |
| array index out of bounds | 'a[i]' | run time ('machine::check_bounds' from 'stmt_identifier::path_address::compile_index', the range of a bulk operation or an io built-in ('bulk_operands', 'stmt_builtin_io') and the count of a 'foo') | 'upper', 'lower' | 0295, 0296, 0300-0302, 0617, 0618, 1342 |
| division by zero and 'MIN / -1', also of '%' | 'a / b' | run time ('machine::divide' from 'expr_arith::emit_operation', not for a constant divisor other than -1); a constant 'MIN / -1' is rejected ('fold'), the 64-bit one also without the check, it has no value | 'division' | 0954-0957, 1757-1759 |
| shift count below zero or not below the width | 'a << n' | run time ('machine::shift' with 'check_options::shift', from 'expr_arith::emit_operation') | 'shift' | 0964-0966 |
| signed overflow | 'a + b' | run time ('machine::add_subtract', 'multiply' and 'unary' with 'toc::overflow_check') | 'overflow' | 0977, 0978, 0983 |
| 'array_copy' whose destination starts inside the source | 'array_copy(a, a[1], 3)' | run time ('machine::copy_elements' with the overlap check of 'stmt_builtin_array_copy', where the paths may overlap, 3.5, and constant starts in one array and a constant count do not keep the destination out of the source) | 'overlap' | 0970-0972 |
| the variables of a noinline call past '--vars' | deep noinline recursion | run time ('machine::check_frame_capacity' from 'noinline_call::populate_frame', 4.1) | 'frame' | 0405, 0406, 0426 |
| the stack of a noinline call | deep noinline recursion | run time on rv32i-qemu and rv32i-fpga ('machine::check_stack_capacity' from 'machine::call_function'); on x86_64 and rv32i the operating system stops the program | 'stack' | 0974-0976 |

'noub' turns on every check of the table: 'upper', 'lower', 'frame',
'division', 'shift', 'overlap', 'stack' and 'overflow'.

### 8.2 Without the run-time checks

By default no run-time check is on, for the size and speed of the code, so
an accepted program can reach the run-time classes of the table. Then, on
x86_64: a write past an array goes on silently, a division by zero stops
with a signal, a shift by 65 shifts by 1 (the machine masks the count), a
signed overflow wraps, and an overlapping 'array_copy' copies in the blocks
of the target. Such results can depend on the target, on inlining and on the
version kept. With 'noub' each stops at a panic that names the
check, e.g. 'panic: bounds'.

A panic prints its message on a line of its own, on standard error or on
the uart, and exits with the code of its check on every target
('machine::failure_handler'):

| panic | exit code |
| --- | --- |
| sd card | 248 |
| overflow | 249 |
| stack overflow | 250 |
| overlap | 251 |
| shift | 252 |
| division | 253 |
| frame overflow | 254 |
| bounds | 255 |

### 8.3 Known limits

Each limit rejects more than needed or depends on inlining; none accepts
undefined behavior.

1. A recursive call treats every 'mut' argument as written whole, so no
   fixed point of its summary is needed (3.9).
2. In the check of a body, an inlined recursion that does not nest alike at
   every call is not expanded (1.5 item 2): an error at a deeper level is
   found only at a call, e.g. 'a[3 - n]' of an 'i8[2]' at the second level of
   'g(x, 2)' in an uncalled 'f(x)'. Nothing of it runs where it is accepted.
3. A body that passes a path on to a call reads the path whole in its
   summary (3.9), so 'f(a, a)' is rejected where 'f' calls 'gety(p)' and
   writes 'q.x', and 'p = {1, gety(p)}' is rejected though 'gety' reads only
   'p.y'.
4. Definite assignment does not count the writes of a call: 'init(res)' is
   a read of 'res', and a call that never returns does not end a path.
5. An inlined call that never returns ends the path for the statements after
   it. The rest of its own expression and the conditions of the 'else if'
   branches after it are compiled as reached, e.g. the '5 / n' of
   'die(4) + 5 / n' with 'n' 0, so an inlined call may reject what a noinline
   one accepts.
6. An 'exit' code is taken modulo 256: a constant outside 0 to 255 is
   rejected, 'exit(k)' with 'k' -1 ends with 255.
7. The minimum of 'i64' has no literal: it is written
   '-9223372036854775807 - 1'.
8. On rare x86_64 listings nasm's default jump sizing does not settle
   ('etc/nasm-issue.s'); 'nasm -O1' assembles them.

## 9. Changing a target or a check

The language is final. What a target or a check option touches, the copies
outside 'src' included:

1. A target:
   1. a subclass of 'machine_rv32i' (as 'machine_rv32i_linux': the exit and
      sector routines and the transfers) or of 'machine_rv32i_bare_metal'
      (the exit and sector routines and the uart hooks); another instruction
      set is a 'machine' and an 'assembler' subclass, as 'machine_x86_64'
      and 'assembler_x86_64', with a 'target_description'
   2. 'main.cpp': the include, its row in 'target_names' and its line in
      'usage_format' (also the lines of the options it reads)
   3. docs: chapter 8, the targets in 'etc/readme/README.1.md'
   4. outside: 'run.sh' (and a run script for a device),
      'qa/coverage/test-coverage.sh', 'qa/coverage/test-all.sh',
      'qa/coverage/test-cli.sh', 'qa/coverage/compare-listings.sh',
      'qa/coverage/test-far-jumps-no-scratch.sh', 'qa/fuzz/fuzzlib.py',
      'qa/fuzz/fuzz-options.py', 'qa/fuzz/fuzz-combos.py',
      'qa/fuzz/fuzz-mutate.py', 'qa/fuzz/fuzz-frames.py',
      'qa/fuzz/constructs.py', and in 'qa/coverage/cases.sh' the target
      conditions and the expected files ('NNN.TARGET.out')
2. A check:
   1. a field of 'check_options', off in the 'machine' constructor where
      the target cannot honor it, and a 'failure_handler' with an exit code
      in 'machine::failure_handlers_'
   2. 'main.cpp': its row in 'check_names', its line in 'usage_format', and
      the 'noub' and 'line' entries there
   3. the operation that takes it as a 'runtime_check', or one of its own like
      'machine::check_bounds' (1.5), in both backends, and its caller in the
      front end, e.g. 'expr_arith::emit_operation'
   4. tests in 'qa/coverage/cases.sh'
   5. docs: 1.6.1 (its comments), 8.1, 8.2, the checks and exit codes in
      'etc/readme/README.1.md' (a program per panic in 'PROBES' of
      'qa/lint/check-doc-examples.py'), the checks in 'etc/tutorial.baz'
   6. outside: 'qa/fuzz/fuzzlib.py' (the exit codes),
      'qa/fuzz/fuzz-options.py', 'qa/fuzz/fuzz-combos.py',
      'qa/coverage/test-cli.sh' (each check must change the code of its
      '2145.baz'), a scenario of 'qa/fuzz/fuzz-ub.py' with its row in
      'qa/fuzz/fuzz-ub.sh', and the models of 'qa/fuzz/fuzz-whole.py' and
      'qa/fuzz/fuzz-versions.py'
