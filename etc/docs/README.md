# baz: how the compiler works

The design documents of the compiler, in reading order: each chapter
builds on the ones before it. A comment in the sources or the scripts that
says 'README 7.7' or 'README chapter 8' means a chapter of this document,
not of the 'README.md' of the repository root.

For a reviewer:

1. the language: 'README.md', then 'etc/tutorial.baz'
2. the code: the reading order in 1.1, the choices in chapter 7
3. build: './make.sh build' (clang++ with c++26), one translation unit
4. test: after './make.sh -O3 build',
   'qa/coverage/test-coverage.sh --target=x86_64 run' (the cases of
   'qa/coverage/cases.sh' on one target, well under a minute) and
   'qa/coverage/test-cli.sh'; 'qa/coverage/test-all.sh' runs the cases on
   every target and the other suites of 'qa/coverage' (the far jumps only
   with short bodies) with a coverage and sanitizer build, many times
   slower, see
   its header and AGENTS.md "Tests" (needs nasm, ld, llvm-mc, llvm-objcopy,
   llvm-objdump, ld.lld, llvm-profdata, llvm-cov, qemu-riscv32,
   qemu-system-riscv32, g++ and python3); a four-digit number in this
   document, e.g. (1711), is the test 'qa/coverage/tests/1711.baz'
5. lint and format: 'qa/lint/clang-tidy.sh', 'qa/lint/cppcheck.sh',
   'qa/lint/check-all.sh' (the design rules), 'qa/lint/format-source.sh',
   'qa/lint/fix-source.py' ('format-source.py' and 'fix-source.py' need the
   python libclang bindings); each script says what it does in its header
6. fuzzing: 'qa/fuzz/fuzz-all.sh', see 'qa/fuzz/README.md'
7. known limitations and planned work: 'etc/todo.txt', the reasons of past
   decisions: 'etc/todo-resolved.txt'

## 1. Architecture: from source to assembly and binary image

### 1.1 Pipeline

```text
main.cpp         options, the backend for '--target', error printing
  |
program.hpp      parse: every file, an included one before its includer,
  |              and the definite assignment of the results
  |              compile: globals, 'main', noinline bodies, the checks
  |              of the bodies without their calls, handlers, used
  |              routines, read-only data, data and variables
  |              report after the code
  v
nodes            statement.hpp, stmt_*.hpp, expr_*.hpp: a node parses
  |              itself through 'parse_toc', then compiles through
  |              'compile_toc' (toc.hpp, the names and the checks) into
  |              'machine'
  v
machine.hpp      one virtual method per operation the front end needs,
  |              e.g. 'add_subtract', 'copy_block', 'shift'; allocates
  |              the registers ('register_pool')
  |              machine_x86_64.hpp, machine_rv32i.hpp with its targets
  |              machine_rv32i_linux.hpp and the bare-metal
  |              machine_rv32i_qemu.hpp and machine_rv32i_fpga.hpp
  |              (machine_rv32i_bare_metal.hpp)
  v
assembler.hpp    buffers the lines, optimizes the jumps, removes reloads,
                 on rv32i register copies and on x86_64 tests after a
                 'setcc'
                 assembler_x86_64.hpp: nasm text
                 assembler_rv32i.hpp: llvm assembler text and the flat
                 binary image of the rv32i targets
```

The build is one translation unit: 'main.cpp' includes the headers.

The headers in layers, a header includes only headers of its own layer and of
the layers with a lower number ('qa/lint/check-layers.py' checks it):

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

The backend, layer 3, reaches the layers with a higher number only through
callbacks: the versions of 'machine::emit_most_efficient' and the code of
'machine::dry_run' compile statements, as do the count and address
emitters of the bulk operations; 'store_bytes' asks 'compile_toc' for a
read-only label.

Reading order, each step builds on the ones before it, except that the nodes
of steps 7 and 8 hold the values of step 9, read by their comments there. The
code takes more than a day: 'read' marks what to read through, 'skim' what to
read by its header comments and class maps first.

```text
1. main.cpp, program.hpp, stmt_include.hpp
                               skim: the driver (from 'main' at the end of
                               the file up), the passes and the files
2. compile_error.hpp           read: the error every step throws (1.9)
   token.hpp, source_files.hpp, lut.hpp, constant_parser.hpp,
   constant_arith.hpp, type.hpp, operand.hpp, ident_info.hpp,
   access_path.hpp, ub_reads.hpp, ub_assigned.hpp
                               skim: the vocabulary of the node signatures,
                               'type', 'operand', 'destination',
                               'ident_info', 'folded_value', 'value_use', and
                               the walks every node takes part in (3.1)
   toc.hpp, its file map       read the map at the top, not the file: what
                               every node asks its context for, 'parse_toc'
                               or 'compile_toc' (the file is step 12)
   machine.hpp, its class map  read the map, not the file: the operations
                               every compile calls (the file is step 13)
3. statement.hpp, unary_ops.hpp
                               read: the node interface every statement has
4. tokenizer.hpp, parse_lookahead.hpp
                               skim: the tokens and 'classify_term', which
                               the parse of a statement or an operand asks
5. stmt_block.hpp, decouple.hpp, parse_statement.hpp
                               read: a block, the statement it parses next
                               and the definitions of the top level
6. stmt_identifier.hpp         skim: a path of names, fields and indexes, or
                               a literal (6)
   ub_order.hpp                read: the order checks, a read against the
                               writes before it in the order the code runs
                               (3.1 to 3.5)
7. stmt_if.hpp, stmt_loop.hpp, stmt_loop_jump.hpp, stmt_return.hpp,
   stmt_builtin_foo.hpp
                               read: control flow, the simplest nodes; 'foo'
                               loops over an array
8. stmt_def_var.hpp, stmt_def_dat.hpp, stmt_assign_var.hpp
                               read: a variable defined and assigned; the
                               'write_plan' is in expr_type.hpp (step 9, 3.7)
9. expr_zero.hpp, expr_arith.hpp, expr_bool.hpp, expr_type.hpp, expr_any.hpp,
   expr_type_impl.hpp, stmt_identifier_impl.hpp
                               skim: values, arithmetic, conditions,
                               instances and the write plan, then 'expr_any'
                               that holds each of them; the index steps of
                               the walk of a path are in
                               stmt_identifier_impl.hpp
10. stmt_builtin_*.hpp, bulk_operands.hpp
                               skim: the built-ins, conversion, io, array
                               copy, compare and length, exit, which
                               'parse_builtin' dispatches; their arguments
                               are a 'builtin_arguments' (stmt_call.hpp,
                               before 'stmt_call')
11. generics.hpp, stmt_def_func.hpp, stmt_def_func_param.hpp, stmt_call.hpp,
    stmt_def_type.hpp, stmt_def_type_field.hpp
                               skim: the records of generic definitions and
                               instances, functions, inlined and noinline
                               calls (4), the generic instances (2.11)
12. toc.hpp                    skim: what the names are while parsing and
                               compiling
13. machine.hpp, register_pool.hpp, register_report.hpp, machine_x86_64.hpp,
    assembler.hpp, assembler_x86_64.hpp
                               skim: the operations, the registers (1.8),
                               the versions (5) and one backend
14. machine_rv32i.hpp, machine_rv32i_linux.hpp, machine_rv32i_bare_metal.hpp,
    machine_rv32i_qemu.hpp, machine_rv32i_fpga.hpp, assembler_rv32i.hpp
                               skim: the load/store backend, its targets and
                               its image
```

A first day: chapters 1, 7, 3 and 4 of this document, then the header
comments and class maps of steps 1 to 5.

The formatter ('qa/lint/format-source.sh') sorts the members of a class by
name within their section banners ('// statics', '// class methods', ...), so
a class does not read top to bottom in the order its steps run; the class and
file maps at the top give that order, e.g. those of 'toc', 'machine' and
'stmt_call'.

The names most methods share: 'tc' the context of the phase, a 'parse_toc',
a 'compile_toc' or, for what both phases run, a 'toc'; 'tz' the tokenizer of
the parse, 'x' the 'machine', 'dst' the 'destination' of a value, 'src_loc_tk'
the token that an error, a listing comment and a label point at (line 0 has no
place), and 'indent' the depth of the listing lines emitted
('assembler::indentation'), one more for each nested block. The front end
reads it from 'compile_toc::indent', which the code that nests sets for what
it compiles ('compile_toc::indent_scope'), e.g. a block for its statements;
the backend takes it in an 'emit_site'.

Invariants the code relies on:

1. a statement parses in its constructor and emits nothing until it is compiled;
   a node has no default constructor, its members are made in the member list
   (the one exception is the body of a 'stmt_def_func', see 'stmt_block'); a
   compile may run more than once (1.4)
2. the front end never writes assembly, it calls 'machine' operations
   with operands; the backend lowers them to what the target encodes
3. registers are freed in the reverse order of their allocation, an
   operation frees the registers it allocated before it returns
4. a name is resolved again at every compile through the scopes, an
   inlined parameter is bound to what its argument resolved to, never a
   copy
5. a 'destination' is not changed after it is made, a field or element
   of it is a destination of its own
6. labels are named by source location and call path, so a body inlined
   twice or compiled twice gets the same or distinct labels as needed

### 1.2 Passes

1. parse ('program' constructor): every statement parses itself in its
   constructor through a 'parse_toc' and emits nothing. The grammar needs to
   know the names (7.2), so the parse declares types, functions, constants and
   variables in the tables ('toc_tables') as it goes. Where a type or a
   size is learned from the initializer, the initializer is parsed, the
   tokenizer rewound and parsed again
   ('initializer_declaration'). A generic definition is kept as
   text and parsed again for each instance ('generics.hpp'). A function checks
   when parsed that every path through it sets its result
   ('stmt_def_func::assert_sets_result', 'ub_assigned.hpp'). An included
   file is named by its directory as the file system resolves it
   ('source_files::include_path'), so listings and messages name the file that
   was opened, and it is read once, also when reached through another path
   or a link ('source_files::contains'). A path through a link that the
   system makes per process is named by its target, e.g. an include of
   '/proc/self/fd/0' is '/proc/714319/fd/0' in a message.

2. compile ('program::build'): the statements are walked again through a
   'compile_toc' over the same tables, with a fresh scope stack. Global
   variables and data are declared again, the initializer of a global
   variable is emitted there, in the order of the files, and runs before
   'main' (it holds no call, 'assert_call_in_func'), then 'main' is compiled,
   which that code falls into. An inlined call compiles the body of the
   callee in place (1.3). A noinline call adds a body to compile for the
   array lengths of its arguments; the bodies are compiled after 'main', and
   compiling one can add more. Then each function but 'main' and an emitted
   noinline body without array parameters is checked once without its calls
   and emits nothing (1.5),
   then the noinline bodies that skipped code and those checks asked for
   ('program::check_noinline_bodies'). Then the failure handlers that the code
   branches to ('machine::emit_used_failure_handlers'), the routines and helpers
   the code and the handlers marked used ('machine::emit_used_routines'), the
   read-only constants, the data and the variables.

3. output ('machine::finish', then 'report_renderer', then 'write_assembly'):
   the buffered lines get their jumps optimized (not with '--nopt'); then
   three passes run also with '--nopt': a load right after a store of its
   register to the same address is removed ('assembler::remove_reloads'), on
   rv32i a register copy is removed when its reads up to the next write of
   the register in straight code can take the source
   ('assembler::remove_copies'), on x86_64 the test of what a 'setcc' just
   stored is removed, the branch after it takes the condition
   ('assembler::remove_retests'), and on rv32i the jumps that
   do not reach their targets grow ('assembler_rv32i::resolve_jumps'; one
   without a free scratch register borrows 't0', restored at a landing before
   the target, so '--nopt' decides no verdict but the fit of a larger image
   in the device memory), the report is added as comments, the assembly is
   written, the rv32i targets also write the binary image. An image or a
   listing that cannot be written whole, e.g. on a full disk or to a reader
   that stops early (the compiler ignores 'SIGPIPE'), leaves no image: the
   file is removed, also through a symbolic link, but not a device or a pipe
   ('machine_rv32i::remove_image'). The image names no source file, not the
   sd card and not the file of stdout ('check_output_files').

### 1.3 Names during compile: scopes and bindings

'toc_tables' keeps a stack of scopes ('scope_stack'): blocks, loops, 'foo'
loops and functions. What a name means is decided by one rule,
'scope_stack::lookup': a type parameter of the generic instance being parsed
names no value; any other name is looked for in the scopes of the innermost
function from the innermost outwards, then the root scope that holds the
globals; the first scope that declares the name decides. A scope
declares a variable or a constant of a name, not both, a second declaration is
rejected. The body of a function is the block above its scope, a name declared
there that repeats a parameter, the result or a constant of the generic
instance is rejected, a deeper block or a 'foo' may hide it
('definition_checks::assert_not_hiding_signature', test 2263). In a
function scope a parameter hides a constant of the generic instance, which is
the context of the definition. A generic parameter hides a global of its name,
a type, a generic type, a function, a generic function, a variable or a
constant, defined before or after it: a constant parameter is a constant of
the instance scope, a type parameter wins in the type table, in the lookup,
which gives no value for it, and over a function in the parser; where a type
is written, e.g. the 'N' of a parameter 'p N', a constant parameter is no
type, so a global type of its name is meant there (8546)
('type_param_named'), e.g. 'T(5)' in 'func f<T type>()' converts also when a
function 'T' exists, and as a generic argument it is the type also after
'let T = 5' (tests 3940, 3941). A local
cannot be named like a type parameter. Every
question about a name asks this lookup: the resolver ('ident_resolver'), the
aliasing check, and the lookaheads of the parser, where a variable, a
parameter or a constant hides a type or a generic function of its name, e.g.
after 'let point = 3' the 'point' of 'point + 1' is the constant; a built-in
type, e.g. 'i8', names no value, and neither does a type parameter, whatever
its argument. A name followed by '(' is a call, no value is called. The same
statement can resolve to another variable, register or constant each time it
is compiled.

An inlined call does not copy its arguments. It enters a function scope that
maps each parameter name to the argument ('param_binding'), e.g. 'p' to
'world.rooms[i]' with the address of that element computed once, '3' to the
constant 3, 'x' to a scratch register holding the value of an expression, or
an instance literal or a call result to a temporary of the call. The result
name maps to the destination of the call. A binding holds what the
argument resolved to in the scopes of the caller: resolving 'p' in the body
gives it, and 'p.x' steps to the field from there. The scopes
below the binding do not change while the body compiles, so this is what a
lookup in the caller would find. The result has the type of the destination,
except that a narrower integer widens into it like a name, e.g. 'exit(f8())' or
the 'g()' of 'w + g()': an inlined result is made in a register of its type and
copied ('inline_call::compile_widened'); a call is an argument by its value, so
it widens into a parameter where a name, bound to the parameter, must have its
type. 'stmt_call::compile' checks the result before the inlined and the noinline
paths split, so both accept the same. A result that the body passes to a 'mut'
parameter is made in a temporary of the call when the destination is a register,
so a 'mut' argument always has storage ('body_uses::is_result_passed_as_mut').

A noinline function has a body of its own and a frame in memory that holds the
addresses of its result and arguments (4.1).

What resolution gives is an 'ident_info': a constant, a register or a variable
with its memory operand, which may be an address an inlined call computed. The
resolver looks up one name; a path resolves its root and steps each field
('ident_info::field', 'stmt_identifier::for_each_prefix'). 'statement::compile'
writes its value to a 'destination': nowhere for a statement, a register, or the
storage a resolved name is at.

Seven types answer "where is this value", each at its own step:

| type | what it holds | made by | read by |
|---|---|---|---|
| 'var_info', 'var_placement' ('ident_info.hpp') | a declared variable and where it lives: storage, an address register or a value register | the declarations, placed by 'compile_toc::add_var' | the resolver |
| 'ident_info' | what a name resolves to: a constant, a register or a variable with its operand | the resolver ('ident_resolver') | every node |
| 'param_binding' ('toc.hpp') | a parameter of an inlined call bound to the 'ident_info' of its argument | the inlined call | the resolver, in the body |
| 'destination' | where 'compile' writes: nowhere, a register or storage | the caller of 'compile' | 'compile' |
| 'place' ('stmt_identifier.hpp') | storage a node reads or passes in place, its path and its 'ident_info' | 'as_place' | calls, io and bulk built-ins |
| 'storage_path' ('access_path.hpp') | the identity of the bytes a path names, for aliasing and order (3.3) | 'stmt_identifier::storage' | the no-UB checks |
| 'value_use' | the width a value is computed at and whether it is checked for overflow | 'compile_toc::use_of', 'toc::use_at' | the arithmetic |

### 1.4 Dry runs

Some code is compiled and then dropped: a dry run only to be checked, and
the longer of two versions after both are measured:

1. 'compile_toc::dry_run' over 'machine::dry_run': the body of each
   function but 'main' and an emitted noinline body without array parameters,
   without its calls (1.5), an inlined recursion there, and code that a compile
   skips ('compile_toc::check_skipped', 1.5.1): the code after a statement that
   leaves on every path, a branch whose condition folds to false, the branches
   and the 'else' after one that always runs, the operands of 'and' and 'or'
   after the one that decides and the body of a 'foo' whose count folds to 0;
   and the noinline bodies that only such code asks for (1.5 item 4)
2. 'compile_toc::emit_most_efficient' over 'machine::emit_most_efficient': two
   versions are compiled, each from the state before it, and the one with fewer
   instructions is kept with the state it ended in, e.g. with and without a
   scratch register, see 5.3

A dry run writes no listing comments ('machine::comment' returns while
'version_state::is_dry_run' is set); a version writes them, its lines may be
kept.

What dropped code changed is put back by its owner, also when an error
unwinds it:

1. 'compile_toc::version_scope', for a dry run and for a version: the
   'compile_toc::compile_state' (the deepest scope count, the count of bodies
   inlined under the outermost inlined call, the storage peak and the frame
   peak ('storage_layout::peaks'), and whether the code after is
   reached, 'scope_stack::reach_state') and the read-only constants added
2. 'compile_toc::emit_most_efficient', for the kept version: the peaks and
   reach state it ended with ('compile_toc::version_end') are set again,
   e.g. the frame size of a noinline body that '--checks=frame' checks; the
   read-only constants a version added leave the table with it and those of
   the kept one are given back: the two may lay out one constant differently
   under the same label, e.g. on rv32i a string stored to a local that a
   temporary of one version moves within its word (test 3490)
3. 'machine::version_scope', for a version and for the code of
   'machine::dry_run': the members of 'machine::version_state', e.g.
   the registers held, the routines marked used ('machine::mark_used') and
   the mode of a dry run ('version_state::is_dry_run', read through
   'compile_toc::is_dry_run'): a noinline call reached inside a dry run adds a
   body to check only, not to emit ('compile_toc::add_noinline_body'); and
   the failure locations and the register call log added since it began

So a statement can be compiled more than once, and what its compile adds to
'compile_toc' is the same each time or put back by its owner; the class
comment of 'compile_toc' lists each write of a compile and how it keeps the
rule, and 'statement::compile' points there.

### 1.5 Checks

'--checks' ('check_options' in 'machine.hpp') turns on run-time checks, which
the machine emits as a compare and a branch to a failure handler; 'line' adds
the source line to the message of a failed bounds, division, shift, overlap or
overflow check. The compile-time rules (narrowing, uninitialized reads,
constants out of range, shared storage) always hold, see 8.1. The options are
one record, held by the machine with the checks its target cannot honor off
('machine::checks', e.g. 'stack' on x86_64): a check of its own,
'check_bounds', 'check_frame_capacity' and 'check_stack_capacity', emits
nothing when its option is off, so a caller asks the option only for what it
prepares for the check, e.g. the register of a run-time start (the caller of
'check_bounds' says in the 'bounds_range' what is already known not to be
negative, e.g. 'count_lower_checked' for the count of a bulk operation at the
range of its second array, which the check of the first tested); an
operation with a check, e.g. 'divide', takes a 'runtime_check' from its
caller, which knows whether the operation can fail, e.g. not for a constant
divisor other than -1 ('compile_toc::overflow_check' for the arithmetic, off
where the destination wraps), and 'toc::checks' gives the record to the front
end for that and for the compile-time rules that follow a check, e.g. a constant
that overflows.

The rule: whether a program is accepted does not depend on its calls, except
for what needs the arguments of a call. So it can depend on inlining: in
'res = 1 << n' an inlined 'sh(65)' folds the count and is rejected, a noinline
'sh' checks it at run time ('shift'). The run-time result of an accepted
program does not depend on inlining.

1. Every function is checked once without its calls, also one that nothing
   calls: after the noinline bodies, 'program::check_function_bodies' compiles
   each function but 'main' like a noinline body under 'compile_toc::dry_run'
   ('stmt_def_func::check_body'); an emitted noinline body without array
   parameters takes nothing from a call, it was checked as it was emitted. So
   a rule that needs no argument holds also in code that the constant
   arguments of a call fold away (1.5.1), and adding a call cannot make a
   rejected function accepted. Its errors have no "called from" frame; an
   emitted noinline body without array parameters reports the call that asked
   for it (4.1). An instance of a generic definition is a function like the
   others: a use of a generic function makes it, an alias of a generic type
   makes its methods, and an instance that nothing calls is checked too; a
   generic function that nothing instantiates is listed in the report (1.6).
2. What a body lacks without a call is the length of an unsized array
   parameter ('ident_info::is_length_unknown') and the arguments:
   - the rules that need the length are left to the calls: 's[7]' and
     'array_copy(s, d, 2)' are accepted, 's[-1]' is not, nor a constant index,
     start or count whose elements end past the storage the target addresses
     ('longest_array_len', 2199 to 2201); the 'n' of a 'foo' over
     such a parameter is a read-only variable there and in the parse, not a
     constant; a 'let' whose value folds only at a call is a constant only
     at the call, e.g. 'let m = n': 's[m]' past the end is rejected there
     like 's[n]', and '[m]' is no array size in the body
   - the constants that end an inlined recursion: a recursive inlined call in
     the check ('scope_stack::is_in_body_taking_from_call'), also a call of the
     function in its own check ('scope_stack::inlined_nesting'), is compiled in
     a dry run with its deeper levels, where a limit of the compile, which
     depends on the arguments of a call ('compile_error::is_limit'), running
     out of scratch registers or of the variable storage or the nesting limit,
     ends the recursion, not the check ('inline_call::check_recursion'); the
     arguments decide how:

     | arguments | compiled | the limit | example |
     |---|---|---|---|
     | every value argument folds and every array argument has its length, an instance or a 'mut' argument does not count ('nests_alike_at_every_call'): it nests as deep at every call | the levels | the nesting limit rejects the function, running out of registers ends the recursion | a 'g(k + 1)' entered as 'g(2)' that ends only at 'k == 0', an 'r()' that calls 'r()' |
     | otherwise | only the arguments, bound as for the body ('inline_call::compile_arguments_without_body') | none, the body is checked where the recursion is entered and in its own check | a recursion that only a constant argument of the call ends is no error there; the 'g(x, 2)' of an 'f(x)' that nothing calls checks its first level, its deeper levels are checked at a call of 'f', so whether the check is accepted does not depend on the registers of the target |

3. Outside such a recursion the check is judged like a noinline body: running
   out of scratch registers or of the variable storage rejects the function,
   also where every call compiles. The check has the registers of a noinline
   body (1.8), as many as any call of a noinline function and one fewer than
   'main', which does not hold the frame base, and reaches the parameters and
   an inlined result through addresses in its frame: an inlined function
   that needs every register of 'main' is rejected also where its only call,
   from 'main', compiles (e.g. 14 nested 'a + (a * ...' levels on x86_64),
   and so is a 'g(v)' whose call 'sum(v, v, ...)' loads its parameter for
   each of twelve parameters, which a call 'g(3)' folds. A function that
   takes nothing from a call, a noinline one without unsized array
   parameters or an inlined one without parameters and result, knows the
   constants of its recursions: they are compiled as at a call.
4. A noinline call in skipped code or in the check of a function without
   its calls asks for a body that is checked with the lengths of its array
   arguments and not emitted, as an inlined call there compiles its body
   ('program::check_noinline_bodies'). So 'f(a)' in 'if 1 == 2 { ... }' is
   rejected for 's[5]' in 'f(s i8[])' on an 'i8[4]' inlined or noinline. Its
   errors have the "called from" frame of the first such call. A call with
   an array argument of unknown length asks for a body with that length
   unknown and the others known, which takes from a call as 'check_body'
   does and, as an inlined body, does not check its skipped code; with no
   length known the body is that of 'check_body', not asked for: 'f(ps, b)'
   in a function 'g(ps i8[])' that nothing calls, with 'b' an 'i8[4]',
   rejects 't[5]' of 'f(s i8[], t i8[])' with length 4, inlined or
   noinline; a noinline recursion that swaps its arrays is the exception
   (8.3).

#### 1.5.1 Code that is not reached

A statement after a path that cannot continue is rejected at the parse: after
'return', 'break', 'continue', 'exit', an 'if' that leaves on every path or a
'loop' without 'break' ('stmt_block::trace_assignment', on the conditions known
where the code is written). A constant parameter of a generic type is known
where each instance is parsed (7.4), so a method of 'box<N>' with 'if N == 2
return' before a statement is rejected for 'box<2>' alone. The compile knows
more, the conditions that constant arguments of an inlined call decide: a
branch whose condition folds to false is
not compiled, nor is the code after a statement that leaves on every path, e.g.
after the 'return' of 'if n > 5 return' in an inlined 'count(6)', which ends the
expansion of a recursion with constant arguments, or after a 'loop' whose
'break' folds away. The compile says it in the words of the parse walk
('assignment_flow'): the function scope keeps whether the current statement is
reached ('compile_toc::is_reachable'), 'compile_toc::end_path' and
'compile_toc::record_break' end a path, 'compile_toc::path_merge' joins the
branches of an 'if' with the same chain rule as the parse,
'compile_toc::join_loop' reaches the end of a loop only at a compiled jump to
it, as the parse walk does ('loop_reach'; the skip of a 'foo' body that runs
zero times and its counter step, which is reached where its body or a
'continue' reaches it, 'compile_toc::join_continue', are such jumps), an
inlined call whose body reaches
neither its end nor a 'return' leaves the code after the call unreached
('compile_toc::pop_scope'), and the end of 'main' is emitted when the compile
reaches it.

The compile decides, the parse is only the first validation, so every rule of
the compile holds in all code. Code that a compile skips is compiled for its
checks in a dry run ('compile_toc::check_skipped') where what it folds is no
constant of a call: in 'main', in a noinline body without array parameters, in
the initializer of a global and in the check of a body without its calls. That
is a branch whose condition folds to false, the branches and the 'else' after
one that always runs, the operands of 'and' and 'or' after the one that decides,
the body of a 'foo' whose count folds to 0, and the code after a
statement that leaves on every path, e.g. 'if 1 == 2 { n = a }' with 'a' an
array is rejected. Such code is judged as if it ran, with the
registers and the variable storage in use where it stands; a 'break' or
'return' in it does not end the paths of the code that runs
('scope_stack::reach_state'). The parse walk does the same for the branches of
an 'if' that it knows never run ('assignment_flow::path_merge::trace_skipped'):
they are walked as if they ran from the 'if', so in them too a read of an unset
result, a 'return' before it is set and a statement after a path that cannot
continue are rejected. In a compile with the constants of a call skipped code is
not checked, a constant argument decides it: 'if b != 0 { res = a / b }' in
'ratio(10, 0)' guards the division, and the check of the body without its
calls, where the guard does not fold, holds the rules in it. That check has no
array lengths, so a rule that needs the length a call gives an unsized array
parameter does not hold in skipped code, e.g. 'if false { res = x[5] }' at a
call that gives 'x' 4 elements is accepted (etc/todo.txt).

### 1.6 Reports

After the code, as comments: noinline functions, uninstantiated generics, jump
optimizations, removed reloads, copies and tests, usage ('report_renderer' in
'program.hpp'), and with '--report=registers' the use of registers at the
busiest point ('register_report.hpp').

A noinline function is one line: its bodies (one per set of array lengths,
4.1), the call instructions that reach them and the instructions of the
bodies, e.g. 'fib: 1 body, 3 calls, 74 instructions' for a recursion called
once from 'main'; 'no reuse' when there are no more calls than bodies, each
body serves one call, so inlining the function would not repeat its code.

The usage entries:

```text
max scratch registers in use   the most scratch registers held at once
max scopes in use              the deepest nesting of scopes: the globals,
                               functions, blocks, loops and inlined calls
dat size                       the bytes of the 'dat' definitions
dat var padding                the padding between the dats and the variables
max body vars size             the most bytes of variables in use while one
                               body is compiled: the globals with 'main' or
                               with one noinline body, inlined calls included;
                               the frames of noinline calls stack at run time,
                               '--checks=frame' checks that they fit; not the
                               least '--vars': the check of a function has a
                               frame like a noinline body, not counted here
                               (1.5 item 3)
instructions                   the machine instructions of the code
```

"max scratch registers in use" leaves out the registers an instruction names,
e.g. 'rdi' of 'exit' on x86_64, which the register report counts, so the peak
of the report can be higher.

The tables of '--report=registers' ('register_reporter'):

```text
register use at the peak  where the kept code holds the most registers: the
                          live ones of the scratch registers the backend does
                          not hold, by frame, 'main' or a noinline body then
                          the calls inlined in it, each register with where
                          it was allocated, '(named)' if an instruction
                          names it
candidate frame           with two frames or more: the inlined calls that
                          could be made noinline, the registers held inside
                          them and above them, which the call would save; an
                          estimate from the inlined code
per callee                over the whole program: the most registers one call
                          holds itself and the calls
calls of functions with   over the whole program: the most registers a call
a body of their own       saves, in a noinline body also its frame base, the
                          calls and where the most are saved
```

An error that the registers ran out or are held by a value adds the first two
tables at the failure ('machine::register_error').

#### 1.6.1 Reading a listing

Each construct emits a comment with its source and location, then its code
under labels named by where it is written and by the inlined calls around
it ('compile_toc::call_path_at'), so a label is unique per call path:

```text
if.L.C         an 'if' at line L, column C; '.N' its branch N, '.code',
               '.else', '.end'
cmp.L.C        a condition
bool.L.C.end   the end of a condition stored as a value
loop.L.C       a 'loop', '.end'
foo.L.C        a 'foo', '.continue', '.end'
init.L.C       the read-only bytes of a constant '{...}', 'str.L.C' of a string
func.NAME..L.C a body inlined by the call at L:C, '.end'
func.NAME      a noinline body, 'func.NAME..len.4' for array lengths,
               'size.func.NAME' its frame size; 'f<i8>' is 'f..i8'
baz_NAME       a failure handler, and a routine of the x86_64 runtime,
               e.g. 'baz_bounds_panic'; with '--checks=line' a stub per
               line ('line_failure_label') enters the handler of its file
               ('failure_entry_label'), e.g. baz_bounds_line_9, in an
               included file baz_bounds_f1_line_9, and
               baz_bounds_panic_file_0; its message is baz_NAME_message
.Lbaz_NAME     a routine of the rv32i runtime; numbered, a jump target
               inside one operation, e.g. '.Lbaz_equal.0' on x86_64
               (numeric labels such as '1:' on rv32i, named by '1b' or
               '3f'), and on rv32i '.Lbaz_jump.0' the
               skip of a grown branch and '.Lbaz_landing.NAME' the landing
               before 'NAME' where a far jump that borrowed 't0' restores it
.convert_loop  the digit loop of the x86_64 routine that writes a line
               number
```

E.g. 'if.7.5.36.13' is the 'if' at 7:5 in a body inlined by the call at
36:13. Inside a noinline body for array lengths the lengths follow the
location in every label, e.g. 'loop.14.5.len.3' and 'loop.14.5.len.3.end'. A
location in an included file is 'fN.L.C', N the index of the file. A path
follows a name after '..', as type arguments do; a plain and a generic
function or method cannot share a name, so the function 'h' for array lengths
('func.h..len.4') and the method 'h.len' inlined at 4:1 ('func.h.len..4.1')
have labels of their own.

The comment lines say what was compiled and how:

```text
bind x -> 3            a name of an inlined body bound at the call: the
                       result to the destination, e.g. 'bind res -> t0',
                       then 'self' to the receiver and each parameter to
                       its argument; '(address: r15 + r14)' after it the
                       address the call computed for the argument (6.5)
src: operand           an operand read as it is stored; 'src: operand with
                       unary ops' its '-' and '~' applied in a register;
                       'src: negated operand' a '-b' read as it is stored,
                       the add or subtract swapped (only without the
                       overflow check); 'src: folded constant' a
                       value known at compile time, with the source of the
                       constants merged into it, e.g. '+ 3 + 5'; 'src:
                       expression' one computed first; 'r15 = (a + b)'
                       then '= expression' a first element computed in
                       the destination
? a < b                a condition, then each element of it at its 'cmp'
                       label; 'shorthand:' an operand alone, tested as
                       '!= 0', copied when it is not inverted and ends a
                       stored value; ''and' inverted:' an element of a list that
                       the 'not's before its parentheses invert, compiled
                       inverted and joined by the 'and' or 'or' named, e.g.
                       'a == 3' of 'not (a == 3 or b == 4)'; 'const eval to
                       true' the value of one that folded, after the
                       inversion
copy field 'x'         a part of an instance literal
zero padding: 4 B      the bytes no field writes; 'zero remaining fields
                       and padding' also the fields that an instance
                       literal or a declaration does not list
zero remaining elements: 9 * 1 B = 9 B
                       the elements of an array that its declaration or
                       literal does not list
set array index        an index computed into a register, then its
                       bounds check if any
const n = 8            a 'let' whose value is known at compile time, also
                       a constant parameter of a generic type and the
                       length 'n' of a 'foo'; it has no storage
bounds check begin     a run-time check of '--checks' up to 'bounds check
                       end', likewise 'shift', 'overflow', 'division' and
                       'overlap'; 't0 lower bound covered by the unsigned
                       upper bound' a lower bound test left out: the
                       unsigned compare with the length fails a negative
                       index too
2 parts, use mov       on x86_64 a block copied or zeroed by moves; a longer
                       one is a 'rep movsb' or 'rep stosb' without the
                       comment ('takes_rep_form')
zero loop of 4-byte accesses: start word aligned
                       on rv32i a block of known size zeroed, copied or
                       compared in a loop of its widest access, after
                       narrower ones if any, e.g. 'after a 3 B head', and
                       where each address starts in its word; '4-byte
                       accesses: both addresses 4-byte aligned, type 1-byte
                       aligned' the width of a run-time count's loop and
                       what allows it, the known addresses or the type
address of argument 'a' to parameter 'p'
                       a slot of the frame of a noinline call (4.1),
                       'result address in callee frame' the slot of its
                       result, then 'set function frame base' before the
                       call; 'frame capacity check' that the frame fits
                       ('--checks=frame'), 'stack capacity check' that the
                       call fits in the stack ('--checks=stack' on
                       rv32i-qemu and rv32i-fpga), its constant the lowest
                       address of the stack
allocate scratch register -> r15, free scratch register r15
                       the registers a step holds; the free of an
                       address register may stand above the load that
                       reads it (6.7); a step names the register it was
                       given, also when the load into it was turned into
                       a load into the register the next operation reads,
                       e.g. 'r14 % 10' with the dividend loaded into 'rax'
                       ('move_consumed'); 'named register rdi' one an
                       instruction requires, e.g. an argument of 'read';
                       'backend register rbx' one the backend holds
                       itself, the variables base or the frame base of a
                       noinline body
x: i64 (8 B @ [rbp + 8])
                       a variable, its size and where it is stored;
                       '(address @ [rbx])' a slot that holds its address,
                       e.g. a parameter of a noinline body, '(@ [r11])'
                       at the address in a register, e.g. the receiver of
                       a noinline method, '(r14)' in a register, e.g. the
                       counter of a 'foo'
kept the second of two versions of 6 and 4 instructions, the smaller
                       the version kept of code compiled two ways (5),
                       counted before the jump optimizations and the far
                       branches of rv32i
kept the first of two versions, inside a version
                       a choice inside a version, not measured (5.2)
```

The variables the compiler adds are named by the byte offset of the call in
its file, not by its line: 'call-arg-OFFSET-I' holds argument I,
'call-result-OFFSET-0' the result. The '-' keeps them apart from the names of
the source.

### 1.7 Values known at compile time

A constant follows the rules of a variable; only the code differs, an
immediate instead of a load. One virtual, 'statement::fold', evaluates a value
known at compile time, also an array size ('stmt_array_size' folds at 'i64',
e.g. 'i8[n * 2]'). The one exception is read at the parse from a literal or a
constant name: the constant arguments of a generic
('parse_toc::constant_value_of'). The result of 'fold', 'folded_value', is
stored as it is wherever a constant is kept ('ident_info', the alias of an
inlined argument, the constant of a 'let'):

- typed: it has the rules of a variable of its 'own_type': a conversion
  ('i8(300)', 'i16(k)'), a constant argument of an inlined call,
  'array_length', a list led by one, a list led by an untyped one that
  holds one, at the type of the list ('0 + k' with 'k' an 'i32' constant is
  an 'int', as with a variable 'k'), a 'let' of a type other than the
  default type, e.g. 'let k = i8(3)' or 'let b = true'; one wider than its
  use is rejected as narrowed before its overflow is checked, e.g. the '-j'
  of 'let k = i8(1) + -j' with 'j' an 'i32' (see 'fold_checked' below)
- untyped: a literal or a 'let' of untyped values, checked by its value where
  it is used, e.g. 'let k = 5' fits an 'i8', 'let k = 300' does not; a 'let'
  of one constant keeps it whole as its literal does, e.g. 'let u =
  0x80000000' on rv32i, a 'let' of a list is computed and checked at the
  default type where it is defined ('stmt_def_const::fold_let'); a typed
  'let' passed as a constant argument of a generic is untyped there, e.g.
  with 'let k = i8(100)' and 'box<k>', 'N * 2' is 200

The default type ('int') is the width of a register, 'i64' on x86_64 and 'i32'
on rv32i (7.12). A variable or a parameter without a type has it, and so has
a list led by a literal, since the first element decides the type of a list:
'1 << k' with 'k' an 'i32' is computed at the default type. Their arithmetic
depends on the target (chapter 8); a portable program writes the type, e.g.
'lim i32' or 'i32(1) << k'. How the default type mixes with a fixed width
does not: the narrowing rules compare it as 64 bits wide on every target
('type::is_wider_than'), and on rv32i it is a type of its own, named
'int', so 'x = k' or 'x == k' of an 'i32' 'x' and 'f(x)' of a 'mut'
parameter without a type are rejected on rv32i as on x86_64.

Where it is used is a 'value_use': the width the value is computed at and
whether its arithmetic is checked for overflow, made by 'compile_toc::use_of'
from a destination or by 'toc::use_at' for a value without one (a comparison
side, an initializer, an argument). A destination carries the overflow policy
('destination::as_wrapping' for the argument of a conversion). The value is
wrapped to the width of its use; the unary ops apply by
'unary_ops::evaluate_at', which rejects a negation of the minimum under the
overflow check.

A conversion 'T(arg)' ('stmt_builtin_convert') behaves like a temporary of
type T: its argument is a list computed at W, the wider of T and the type of
the argument's first element (on a tie the argument's type, so the 'b' of
'i8(b)' stays 'bool'), where a wider element is rejected as narrowed and the
arithmetic wraps. A destination carries whether the arithmetic of its value is
checked for overflow ('destination::as_wrapping',
'compile_toc::overflow_check'):
the argument is compiled into a wrapping one, which its scratch registers
keep; a call in it builds destinations of its own, so its arguments and body
are checked as anywhere else, while the call's own unary ops follow the
argument. The conversion's own '-' and '~' apply where
the value is used, at the width of the destination or of the list it is an
operand of, as for '-v' of a variable of type T. The argument is compiled as
an operand, so a narrower call result widens into it.

'fold' does not check that the value fits; a conversion folds its argument
like a list at its width W, where it wraps, checks it there unless it is one
untyped constant, which converts whole (e.g. 'i32(0xfedc1234)' on rv32i), and
narrows the result to its type; 'statement::fold_checked' adds the check of
'assert_not_narrowed' at the same width, so a folded comparison side or
initializer is rejected where a computed one is: a probe ('is_known', a
fold that checks and computes nothing but the sides of a condition) tells
whether the value is known, then it checks the narrowing and folds at the
use, so a value that does not fit is narrowed under every '--checks', not
an overflow under 'overflow', and the error is the one the compile of
variables reports, e.g. the '-p' of '-p << p' with 'p' an 'i8' of -128
overflows before its count is outside the width (tests 7660 to 7663). The
constant elements that lead a list are folded like a constant expression, so
under the overflow check 'c = 100 + 100 + b' of an 'i8' 'c' is rejected at
compile time, also in code that never runs, where 'c = b + 100 + 100' is
checked at run time. A
constant reaches a destination only through the list that holds it
('expr_arith', the immediate by 'constant_operand'); the nodes in a list
never emit one.
A comparison side has its own rule ('expr_bool_op::right_operand'): the
immediate has the type of its side, which is the own type of a typed
constant; the backend compares at the width of the left side, so an
untyped constant on the right is checked to fit it ('assert_sides_fit');
a constant on the left that fits the right side is moved to the right
('compile_comparison'), so '300 == s' of an 'i8' is rejected as 's == 300'
is.

The result: a typed constant and a variable of the same type and value get the
same verdict and the same result; an overflow or zero divisor certain at
compile time is an error where the variable gives the panic. The spelling mode
of 'qa/fuzz/fuzz-exprs.py' checks it.

### 1.8 Registers

The front end holds registers, the backend names and picks them
('register_pool.hpp', 'machine'):

1. A register has one of three holders: a scratch register, picked by
   'machine::alloc_scratch_register' in the order of the target
   ('target_description::scratch_registers'); a named register, fixed by an
   instruction or the calling convention ('machine::alloc_named_register',
   or 'machine::reserve_named_register' where no operand of it is needed),
   e.g. 'rcx' of a shift count or 'rax' and 'rdx' of a division on x86_64,
   or the argument registers of a system call; and the backend's own, the
   variables base and the frame base of a noinline body, which no source
   location asked for.
2. Registers are freed in the reverse order of their allocation, by the
   scope that holds them. A front-end step allocates only through
   'machine::held_registers', the scratch registers of its
   operands and a register it needs by name (the exit code, the receiver of a
   noinline body), which frees them when the step ends; a backend operation
   holds its own in 'machine::operation_scope', which also keeps the
   registers of its operands from being picked while it is lowered. Both
   comment a free at the place and indent of its allocation.
3. No free scratch register is the error kind 'out_of_registers'
   ('machine::out_of_registers_error'), and so is a named register that a
   scratch value holds, since which register a scratch value takes depends on
   how many are live. A named register that another operation fixed is an error
   of the program that advises to compute an operand with 'let'. Who reads the
   kind: 1.9.
4. An inlined body compiles with the registers of its caller held, so a deep
   chain of inlined calls can run out where the same body as noinline does
   not. The check of a body without its calls (1.5) starts from the registers
   a noinline body starts with ('machine::begin_dry_run_body': the backend's
   own, the variables base and the frame base), so its verdict does not
   depend on the code around it; skipped code keeps the registers held where
   it stands (1.5.1). A noinline body has one register fewer than 'main',
   which holds no frame base (1.5 item 3).

### 1.9 Errors

An error is a 'compile_error' ('compile_error.hpp') at the token that caused it,
or where the next token starts when a token is missing. Its location is
'file:line:column', the column counts bytes, e.g. 'é' counts 2; the caret under
the source line is placed by characters, so a double-width character before it
moves it one cell left and a combining one, e.g. the accent of 'e' + U+0301,
one cell right. The first error ends the
compile (7.8), 'main.cpp' prints it with its frames, then the includes that
loaded its file ("included from", 'print_include_chain') and then its 'detail',
e.g. the register use at the failure that 'machine::register_error' adds.

1. Frames: the code that led to an error adds itself while the error unwinds
   through it: an inlined call adds "called from" with its source, preceded
   by the name of the instance when the callee is one of a generic function
   or method, the instance of a generic function or type adds the instances
   that led to it ('generic_trace'), and the error of a noinline body gets
   the call that needed the body (4.1). A frame is at the start of its
   call, e.g. the receiver of a method; equal frames in a row, one per level
   of an inlined recursion, print once with their count.
2. Kinds ('compile_error::error_kind'): 'source', an error of the program, and
   the limits of the compile, which depend on the code compiled or on the
   arguments of a call ('compile_error::is_limit'): 'out_of_registers',
   'out_of_storage' and 'inlining_limit'. Three places read the kind and
   change the error instead of ending with it: a version that reaches a limit
   is dropped when the other one is available (5.3), an inlined recursion
   that runs out of registers is reported as the recursion, and an inlined
   recursion in the check of a body that takes from a call ends at a limit,
   but for the nesting limit in one that nests as deep at every call
   ('inline_call::check_recursion', 1.5); the comment of 'error_kind' names the
   functions. An error that ends a dry run keeps its kind: skipped code
   starts from the registers held where it stands, so a limit it reaches is
   read as one of the code around it (5.3).
3. A file that cannot be read is an 'unlocated_error', which
   'program::parse_include' locates at its 'include'; so is a relative name in a
   working directory that was removed ('source_files::load'). A file that
   starts with a byte order mark or has a carriage return without a line feed
   is rejected before its first token is read
   ('tokenizer::assert_source_well_formed').
4. A message stays on its line and is valid UTF-8: a control byte, a byte
   outside a whole UTF-8 character or a character that looks like a space or
   like nothing (the spaces other than ' ', the braille blank and what
   Unicode ignores by default: soft hyphen, zero width, variation selector,
   filler, tag and bidi characters) of the message, the quoted source line,
   a file name, also in a run-time panic, is shown as '\xNN' ('printable',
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

A generic type is not a type. It is a recipe. Its fields depend on the
parameters, so the size of an array or the type of a field is not known until
the parameters have values. Nothing is checked inside it yet; the compiler
only remembers where its text starts.

An alias names a generic type with arguments. Only an alias makes a real
type, and it does so by reading the recipe again with the arguments filled
in. Reading the text again, instead of substituting into a stored form, means
an instance is checked and laid out exactly like a type written by hand: there
is one way to read fields, not two that must agree.

An instance needs a name, because a type is printed in errors and used in
labels. The alias gives it that name, so 'text<127>' is not written in place
of a type; it is named once and the name is used.

### 2.2 Plain type

The fields are read between '{' and '}', separated by ',' (a trailing ',' is
allowed). A duplicate name is rejected, a field without a type name has the
default type, and the type is registered under its name.

### 2.3 Generic type

```text
type list<T type, capacity> {
    array T[capacity],
    len,
}
```

'T type' is a type parameter, 'capacity' is a constant parameter. A parameter
may not be a keyword, a built-in name, the name of the generic type, of its
base (2.4) or of another parameter; it hides a global of its name (1.3), so
that inside the recipe a name has one meaning, except a constant parameter
named like a global type where a type is written. In a method of the type a 'var
n' at body level is rejected as hiding the parameter 'n', but the 'n' a 'foo'
declares, the length of its array, hides it inside the 'foo' body.

The braced block is skipped without reading the fields. An error in the fields
is therefore found only when an alias reads them: until then there are no
values to check them with. Only a keyword that starts a definition, e.g.
'func', ends the skip early, as it ends a block that is parsed, so a block
without its '}' is reported at the next definition, not at the end of the
file. The text is kept so the source can be printed back.

### 2.4 Generic type based on another generic type

```text
type text<capacity> = list<i8, capacity>
```

This specializes a generic type without repeating its fields. The base must
already be a generic type and the count of its arguments must match, both
checked here, without an alias (1054). Its arguments are kept as written,
because they may name parameters ('capacity') that have no value yet; they are
resolved when an alias gives the values. The type has no fields of its own:
its fields are those of the base.

### 2.5 Alias

```text
type str = text<8>
```

The generic type must already be defined, and the count of arguments must match.
Each argument is checked against its parameter: a type parameter gets a type, a
constant parameter gets a constant. The result is a list of arguments
('generic_arg', 'capacity' = 8), from which the instance is built (2.6), 'str'
is registered as a real type, and the methods are made (2.7).

### 2.6 Building the instance, level by level

Starting at the generic type the alias names, the bases are followed down
until one has fields of its own.

```text
str = text<8>
  level 1: text, arguments capacity = 8
           base is list<i8, capacity>
  level 2: list, arguments T = i8, capacity = 8
           no base: read the fields here
```

At a level with a base, the parameters of that level are made visible in a
temporary block ('capacity' becomes the constant 8, a type parameter becomes a
name for its type) and the base arguments are resolved in it, giving the
arguments of the next level. The block is then closed. Each level has its own
parameters, and closing the block lets a base reuse the same parameter names
without a clash.

At the last level the parameters are made visible the same way, the fields are
read from the saved start of the generic definition as for a plain type, and
they are added to the type being built. All levels build the same type, so
'str' gets the fields 'array i8[8]' and 'len'.

Every level is recorded as an instance of its generic type with its arguments.
This is what lets the methods of every level be made for 'str', and what lets
an error name each step that led to it.

### 2.7 Methods

```text
func list.is_full() res bool { ... }
```

A method of a generic type is a recipe too, for the same reason as the fields:
its body depends on the parameters. Every instance of the type gets its own
copy, read again with the arguments of that instance visible.

1. When an alias is made, the methods are made for every level in the order
   they are defined, as for a type written by hand: a method of 'text' can
   call one of 'list' defined before it, and one of 'list' can call one of
   'text' defined before it.
2. When a method of a generic type is defined after some aliases already
   exist, it is made at once for each of them. Otherwise the order of methods
   and aliases in the source would decide which instances have the method.

### 2.8 Errors

An error in an instance is caused by the arguments but is in the generic
text. Reporting only one of the two places is not enough to fix it, so the
error is reported where the bad code is, and then each step that led there is
listed with "instantiated by".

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

For an error inside a base, there is one extra frame per base, showing the
base with the arguments it got, e.g. 'list<i8, 8>', before the alias frame.

### 2.9 Order rules

1. A generic type is defined before an alias or a based generic type names
   it, since the alias reads it at once.
2. A method of a generic type may come before or after the aliases (2.7, item
   2).
3. The fields and the methods of a generic type see the names defined
   before them, like a plain definition, also when an alias after them
   instantiates them.
4. A generic parameter hides a global of its name wherever the global is
   defined (1.3), so a method defined after the global still sees the
   parameter.

### 2.10 Generic functions

```text
func make<T type>(n) res T { ... }
func same<T type>(a T, b T) res bool { ... }
func tokenizer.to<T type>() res T { ... }
```

A generic function has type parameters only; a constant parameter is
rejected. Like a generic type it is a recipe: the text after 'func' is kept
and the body is not checked until a call needs an instance.

A constructor cannot be generic: it is called as 'point.at(...)', with no
place for type arguments, so 'func point.at<T type>(v T) self' is rejected at
its 'self'.

#### 2.10.1 Definition

Each type parameter has the kind 'type'. It may not be a keyword, a built-in
name, the name of the function, of the type of a method, of another generic
parameter, of a generic parameter of the receiver, of a parameter or of the
result; it hides a global of its name (1.3).

So that a call can omit the type arguments, the definition keeps the declared
types of its parameters and its result ('generic_signature'), and a call looks
in them for each type parameter ('generic_signature::deduced_type_param',
'generic_signature::is_result_type'):

1. the first parameter declared with exactly that type or with arrays of
   it, e.g. 'a T' or 'a T[]'
2. whether the result is declared with exactly that type, 'res T'

A method of a generic type with type parameters of its own, e.g.
'func text.append<T type>(s T)', is one generic function per instance of the
type ('str.append', 'name.append'). An error in a call or in the body names
the instance, e.g. "cannot deduce 'T' of generic function 'str.append'"
(0770); a clash of two definitions and the report of a generic never
instantiated name it after the generic type, 'text.append', the name written
in the source.

#### 2.10.2 Call: the type arguments

A call gives the type arguments in one of two ways:

```text
make<str>(3)       written: T = str
same(s, t)         deduced from the argument 's': T = the type of 's'
x = tz.to()        deduced from the destination: T = the type of 'x'
```

Written, after '<', the count must match the type parameters and each
argument names a type; a constant is rejected. A type argument is a type
name, not an array: a parameter 'a T[]' takes an array of 'T', so
'f<i32>(buf)' passes the 'i32[]' 'buf'.

Deduced, without '<', each type parameter is looked for in two places, in this
order. The examples use 'make' and 'same' from the start of 2.10 and a type
'name'.

1. The argument for the parameter declared with it (2.10.1, item 1). For
   'same(a T, b T)' that is the first argument; the second is not looked at.

   The call parses its arguments left to right, each at the type of its
   parameter (2.10.4, item 2); the arguments before the deducing one are
   parsed already, at types known without it. The deducing argument is
   parsed at the type it gives, so when the parse reaches it, it is read
   ahead for that type ('generic_call::argument_type') and then parsed at
   it; only an argument whose type shows in its text tells the type:

   1. a variable, a field, an element or a typed constant that is the
      whole argument

      ```text
      same(s, t)              T = the type of 's'
      same(p.x, q.x)          T = the type of the field 'x'
      same(a[i], t)           T = the element type of 'a'
      same(k, t)              T = i8 for 'let k = i8(3)'
      ```

      For an array parameter 'a T[]' the argument is a whole array, which
      tells its element type, e.g. 'T' = i8 for 'sum(b)' with 'b i8[4]'
      (0810, 8660); the array tells it before the destination, so
      'exit(sum(b))' is 'sum<i8>', its result widened (8660). Another
      parameter declared with 'T' takes the type it told, e.g. "expected
      type 'i8' for parameter 'b', got 'i16'" for 'same(x, y)' of
      'func same<T type>(a T[], b T[])' (8661 to 8663).

   2. a value that names its type: 'true' or 'false', an instance literal,
      a constructor call, a call of a function that is not generic and
      returns a value, or a built-in with a value

      ```text
      same(true, b)           T = bool (1908)
      same(name{}, t)         T = name
      same(point.at(1, 2), p) T = point
      same(mk(), t)           T = the return type of 'mk'
      same(i8(n), t)          T = i8
      ```

      A generic function does not count: its return type is not known
      until it is instantiated.

      Only such a deducing argument names the type of its literal: where
      the parameter type is known, e.g. 'same<name>({}, t)', the literal is
      written without it, like a field, an element or an assigned value
      ('literal_typing' in 'expr_type.hpp').

   3. anything else tells nothing, and step 2 is tried

      ```text
      same(1, t)              a number: its type depends on where it goes
      same(n, t)              an untyped constant, e.g. 'let n = 3', likewise
      same({}, t)             '{}' does not name a type
      same(s + 1, t)          an expression, not the whole argument
      same(s.get(), t)        a method call
      ```

   An argument that is no value tells nothing either and is rejected as in
   a call without type parameters, not made an instance: a whole array for
   a parameter that is not an array ("array 'a' must be indexed", 2189,
   2193), a call result reached into (2190), a value that hides a type
   before '{' (2191) and a method called on its type (2192).

   A missing argument is rejected as in any call: 'same()' gives "expected
   argument 1 ('a')"; the arguments before it come first, e.g. "'zz' not
   found" for 'last(zz, z)' of 'func last<T type>(c i8, b i16, a T)'
   (3362), and a ',' inside written type arguments ends no argument, e.g.
   that of 'conv<i32, i8>(y)' (3330).

2. The destination, when the result is declared with it (2.10.1, item 2):
   the type the call is assigned to, also when the call is an element of a
   list assigned to it, which is computed at that type; a conversion or a
   comparison gives no destination.

   ```text
   var m = name{}
   m = make(2)                 T = name, the type of 'm'
   c = k + make(2)             T = i16 with 'c' an 'i16' and 'k' an 'i8'
   c = i16(make(2))            rejected: "cannot deduce 'T' ..."
   ```

   'var m = make(2)' has no destination type: 'm' takes its type from the
   call, so there is nothing to take it from; nor has 'var c = k + make(2)',
   whose type is that of its list, known only after the list is parsed.

   What is computed in the default type (chapter 8, item 1) is a
   destination of that type: the code of 'exit', an index and the count of
   a 'foo', a bulk operation or an io built-in, e.g. 'a[make(2)]' is
   'make<int>' (9041).

   A 'bool' destination is a condition, whose operands have no destination;
   a call of a generic function or method that is the whole value is looked
   for ahead and takes the destination, e.g. 'b = make(2)' and 'b = t.to()'
   (3360), not 'b = t.to() or c' and not a part of a condition, e.g. 'if
   make(2) {', 'b = not make(2)' and 'b = (make(2))'; a 'bool' parameter,
   field or element is a destination like any other. A result of another
   type, which an argument told, is rejected as a condition is, e.g.
   "'same(x)' of type 'i8' is not a 'bool'" for a 'same' of one parameter
   (3370) or "an instance of 'point' is not a 'bool'" (3371); the call is
   parsed as the condition it is, so what follows it is reported as after
   any other, e.g. "expected '=='" for 'b = make(2) = true' (3450 to 3452).

3. If neither tells the type, the type parameter is not deduced and the
   parse goes on: every argument is parsed in order as in a call without type
   parameters, at the type of its parameter (3363 to 3365, 3368), whose name
   is read as the instance reads it, not as the code around the call would
   (4000, 4001),
   or at the type another argument deduced, also for a type parameter
   declared later (4200, 4220, 4221, 4260, 4262, 4300); a deducing argument
   names the type of its literal as in the call (4261). An argument whose
   parameter has no known type is parsed at the type it tells (4341), else
   without a type like the initializer of a 'var'; a '{...}' or '[...]'
   there is skipped unchecked; when it has no closer, is continued by an
   operator or is reached into, its error would depend on that type, so the
   instance is made there and reports the type parameter not deduced (4201,
   4222 to 4224).
   After the ')' the instance is made, and the first type parameter in the
   order declared that is not deduced is reported. So the errors of the
   arguments, of the delimiters and of a surplus argument win, in the order
   of the call, e.g. "function 'exit' has no result" for 'show(exit(1))',
   "'zz' not found" for 'same(1, zz)' and for 'f(zz, 1)' of 'func f<A
   type>(b, a A)', and "'make' takes 1 argument" for 'make(2, 3)' (2249);
   the checks of the arguments that need the callee, e.g. that a 'mut'
   argument is a variable or that a constant fits, come after the instance
   is made. Otherwise the call is rejected and asks for the type arguments
   to be written:

   ```text
   example.baz:15:13: cannot deduce 'T' of generic function 'make', write
                      'make<...>'
   var m = make(2)
           ^~~~
   ```

   Written, the same call is 'var m = make<name>(2)'.

A generic function or method named without '(' is not a call, it is rejected
as a plain one is: "'f' is a function, not a value", "expected '(' after
method name".

#### 2.10.3 Call: the instance

The instance is named by the generic name and the type names, spelled as an
instance of a generic type is, e.g. 'make<str>', 'tokenizer.to<name>' or
'f<a, b>'. A label has no '<', '>', ',' or ' ', so there it is
'tokenizer.to..name'. The '..' keeps two instances apart: a name has no '..',
so 'f<a, b>' is 'f..a.b' and the method instance 'f.a<b>' is 'f.a..b'.

An existing instance is used as it is, so each combination of types is
parsed and checked once. Otherwise the definition is read again from its start
with each type parameter naming its type argument (and the generic type of a
method naming its instance), and the result is added as an ordinary function.

From then on the call is a call of an ordinary function: its return type is
the type of the call, its arguments are checked like those of any call, and it
is compiled inline or noinline like any function. Nothing after the instance
is made needs to know it came from a generic.

An error in the body of the instance is reported where the bad code is, then the
call that needed the instance, for the same reason as in 2.8:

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
2. The type argument of a parameter is fixed before its argument is
   parsed, so an argument is parsed with the type its parameter has in the
   instance. This is why a deducing argument is read ahead instead of
   parsed first; written type arguments make the instance before the
   arguments, deduced ones after them.
3. The body sees the names defined before the generic function, like a
   plain body, also when a call after them instantiates it. Methods,
   constructors and instances of generic functions are reached through
   their type and their generic, so the body sees those defined before the
   call that instantiates it, e.g. the methods of a type argument.

### 2.11 Where in the code

```text
generic_registry (generics.hpp)       the generic definitions, kept as text,
                                      and the instances of the types; an
                                      instance of a function is a function
                                      ('function_table')
stmt_def_type_generic                 a generic type definition, kept as
  (stmt_def_type.hpp)                 text
type_instantiator (stmt_def_type.hpp) a generic type instance from an alias
stmt_def_func_generic                 a generic function definition, kept
  (stmt_def_func.hpp)                 as text
func_instantiator::define             a generic function, a method of a
  (stmt_def_func.hpp)                 generic type, recorded, and the method
                                      made for each type instance that
                                      already exists
generic_call (stmt_call.hpp)          the type arguments of a call, written
                                      or deduced from the destination and
                                      from the arguments while 'stmt_call'
                                      parses them, then the instance they
                                      name
func_instantiator::instantiate_func,  the instance of a generic function, the
  instantiate_methods                 methods of a type instance (one with
  (stmt_def_func.hpp)                 type parameters of its own becomes a
                                      generic function of the instance),
                                      both parsed by the private
                                      'func_instantiator::parse_instance'
func_instance (generics.hpp)          what a function made from a generic
                                      keeps of it: its name, its generic
                                      method, its receiver and the call that
                                      made it
definition_order (generics.hpp)       what is defined before what (2.9,
                                      2.10.4)
generic_reparse,                      the text parsed again with each
  parse_toc::generic_scope (toc.hpp)  parameter naming its argument
generic_trace (generics.hpp)          the instances that led to an error
```

## 3. Reads and writes: the no-UB checks

### 3.1 Reads, writes and their order

Evaluation is left to right: the operands of a list, the arguments of a
call, the parts of a statement and the parts a literal writes. Code
generation follows the same order, so the checks walk a statement in that
order and check each read only against what was written before it; the code
that is checked is the code that is emitted. A name in an argument, a side of
a comparison or a bulk or io argument is read where it is used, after the
later operands, so a call in a later operand that may write it is rejected
('assert_not_written_later'); an arithmetic list reads each operand at its
place. The check takes every read of an earlier operand, also of one that is
computed first, so 'add(p.a + 1, p.incget())' and 'p.get() == p.incget()' are
rejected though they would read before the write: stricter than needed.

Each node states its operands in evaluation order in its 'visit_operands', and
the walks of the checks follow from it; its 'compile' emits them in that order,
held by review and the tests, e.g. 1660, also for the built-ins that check a
range after its count (7.14). The
default of 'visit_operands' is 'std::unreachable()': a node that is asked and
does not say fails in the tests instead of skipping the checks. An operand is a
'node_operand' ('ub_reads.hpp'): a node it reads, or a place of which only the
indexes are read, e.g. the buffer that 'read' fills. The walks and their
defaults are listed in the class comment of 'statement', the order checks with
the order each relies on in the header of 'ub_order.hpp'. The aliasing of the
arguments of a call is not an order, it is 3.2 to 3.7 and the call rule of 4.2
('stmt_call::assert_no_shared_storage').

### 3.2 Aliasing: the problem

Two accesses to the same root variable alias when they can reach a common
byte. With a run-time index the byte is not known, so the check must answer
"can these ever be the same byte for some value of the indexes".

The check answers false only when the accesses are provably disjoint.
Anything unknown is "may alias": a missed alias is undefined behavior in the
compiled program, a false alarm only asks for the code to be written
differently.

### 3.3 The path

An access is described by the path from its root variable: one step per
field, constant index or run-time index. The root variable itself is not a
step. A constant index is a range of indexes, one long for 'a[1]', longer
for the elements a literal writes at once (3.7) and from its start for the
start of a bulk operand (3.6).

```text
step         holds
field        offset of the field in its parent, a range of one
index range  the first index and the end
run-time     the range of every index, from 0 to 'access_path::run_time_end'

rooms[i].items[1].name

steps:  index (run-time)  field 'items'  index (constant 1)  field 'name'
```

An index always follows a field or the root variable. Both paths of a
comparison start at the same root variable and follow the same types, so at
one position they are both fields or both indexes.

A field is identified by its offset in the parent. Fields never overlap (every
field has a size, a type has a field and an array has at least one element),
so different offsets are different fields.

### 3.4 Why paths and not bytes

A run-time index turns a single byte range into a set of ranges, one per
element, spaced by the element size. Comparing two such sets as bytes means
lining up periods, slots and alignment, and a constant index after a run-time
index makes the set harder still to describe. A path keeps the structure that
the bytes lose: two accesses that take different fields at the same position
can never meet, whatever the indexes are. The check never compares bytes, so
it is exact for every path the language can write.

### 3.5 Comparing two paths

The steps line up, so they are walked together; each step is a range, so one
test, whether the ranges meet, decides every row ('access_path::overlaps'):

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

An identifier adds a step per element of what it names: '.name' adds a field,
'[3]' a constant index, '[i]' a run-time index. The start element of a bulk
operand, e.g. 'g[1]' of 'array_copy(s, g[1], 3)', adds the range from it to the
end of the array.

A parameter or the result of an inlined call is a root variable of its own:
storage it shares with a name of the caller is rejected at the call (4.2), so
in an accepted call only a body's own names overlap. The element 'e' of a
'foo' stands for the array it iterates with a run-time index, since it is any
element of the array.

The whole variable has the empty path, e.g. a temporary of a call, which is a
root variable of its own.

### 3.7 A value written in parts

A value is written part by part, in the order 'compile' writes it ('plan_writes'
makes a 'write_plan'): a field list field by field, a braced array element by
element (constant elements, a string and the zeroed rest at once), a call or a
copy at once. Each part has its path from the destination.
Each read of a part is resolved to its root variable ('toc::storage_of'), so
the element 'e' of a 'foo' and the array it iterates reach the same variable:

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

The compile decides that in
'expr_arith::destination_is_clobbered_before_read', with the reads resolved
like above.

### 3.8 Fuzzing the aliasing check

The aliasing check is tested against a brute force of the bytes, in which
every value of every run-time index is tried, on random paths and on random
programs: 'qa/fuzz/fuzz-alias.sh', see 'qa/fuzz/README.md'.

### 3.9 What a call does

The effect of a call is a summary that the parse makes of its body
('body_uses', 4.2): the globals the body reads and writes, also through its
calls, and what it reads and writes of each argument through its parameter,
e.g. only 'q.y' of 'sety(q)' ('stmt_call::visit_callee_effects'). The calls in
the arguments come first. The parse records the same summary for the caller,
and with it a read of the whole argument: the parse records a read of each path
it parses before it knows the path is passed in place, e.g. a body that calls
'sety(p)' reads all of 'p' and writes 'p.y' (8.3). A function that calls itself
has no complete summary yet: there the argument of a 'mut' parameter is written
whole and of another parameter read whole, so no fixed point over the bodies is
needed (8.3).

### 3.10 Definite assignment

'ub_assigned.hpp' tells which bytes of the result of a function are set before
they are read. 'assignment_flow' walks the result of a function through its
body, which every path must set before it returns
('stmt_def_func::assert_sets_result'). The
parse tells which reads and writes name the result, by the one lookup of 1.3
('scope_stack::names_result'), so a name that hides it is not the result.
Each statement reports what it does ('assign', 'end_path', 'record_break'), the
class joins the paths ('trace_loop' at the jumps to the end of a loop,
'path_merge' for an
'if'), and 'assigned_bytes' keeps the byte ranges set on every path. A read
outside them is "result 'res' is read before it is set". The same walk finds the
statements that are not reached (1.5.1); a function without a result has no
bytes to assign. A variable is set
where it is declared, so the one local that can be read unset is the variable
its own initializer names, e.g. 'var x = x + 1', which the resolver rejects
without bytes: the initializer is parsed in a scope of its own
('scope::initializer'), where the name is "'x' is read in its own
initializer" ('ident_resolver::resolve'). The compile
tells which code is reached with the same join rules
('compile_toc::path_merge').

Unlike the aliasing check, this check needs bytes, because it asks whether
a read is inside what has been assigned:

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

They share one walk over the reads with the aliasing check, which hands out
both the bytes and the path of each access, so each check takes what it
needs.

The root variable is the whole variable, and each field and each constant
index narrows it. After a run-time index the element is unknown, so the bytes
stay the whole array: a write through 'arr[i]' assigns nothing, and a read
through it needs the whole array to be assigned. Both are the safe answer when
the element is not known.

## 4. Noinline calls: the frame and the shared storage

### 4.1 The call and its frame

A noinline function has one body per set of array lengths of its array
arguments, asked for by the first call that needs it
('compile_toc::add_noinline_body') and emitted after 'main'
('program::emit_noinline_bodies'), and its
callers pass addresses, not values ('noinline_call' in 'stmt_call.hpp'):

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

1. The slots: the address of the result when there is one, then one per
   parameter ('stmt_def_func::frame_slots'); the receiver of a method is
   passed in the receiver register instead, x86_64 'r11' and rv32i 's11'. A
   result or an argument that is not a variable in memory goes through a
   temporary of the call, the result is copied out after the call. The
   arguments are compiled in their order: a temporary is computed at its
   argument, and so are the registers of the address of a variable with a
   run-time index or reached through an address, e.g. a parameter of a
   noinline caller ('stmt_identifier::info_at_address'), held until the
   slots are written, where the address is formed, e.g. the 'w()' of
   'f(v[w()], g + 1)' runs before 'g + 1' (1711).
2. The frame starts after the storage of the caller, aligned to the size of
   an address, not at the stack pointer: in a noinline body after its frame,
   which its frame base holds (x86_64 'rbx', rv32i 's1'), in 'main' at the
   variables base (x86_64 'rbp', rv32i 's0'). The frame size of a body is the
   peak of its storage, a constant named after the body ('frame_size_label').
3. 'machine::call_function' saves the registers allocated at the call on the
   stack, all but the variables base, since the callee may use every other
   register, sets the frame base to the frame address, calls and restores
   them.
4. With '--checks=frame' the call checks that the callee frame fits in the
   variables ('machine::check_frame_capacity', '--vars'), in
   'noinline_call::populate_frame' before the slots are written; with
   '--checks=stack' on the bare-metal targets that the call fits in the
   stack ('machine::check_stack_capacity'), in 'machine::call_function'
   before the registers are saved, for the registers it saves.

The body is compiled for the first call that needs it. An error in the body
carries that call as a frame ('noinline_body::call_tk', added by
'stmt_def_func::with_call_frame_on_error'), so it points both at the call
and at the line in the body; an error the parse finds, e.g. a constant index
past a local array, is reported before any call and has no frame. Every
function but 'main' is also checked without its calls, except an emitted
noinline body without array parameters, which takes nothing from a call and
was checked as it was emitted (1.5).

### 4.2 Shared storage

A noinline body is compiled once and receives addresses, so it cannot know
which arguments are the same variable; an inlined body treats a parameter as a
variable of its own too (3.6). Whether a body is unsafe depends on
the call, so the error ("may share storage") is reported at the call, not once
for the body.

The call is judged by what it passes and by what the parse recorded of the
body, without compiling the body for it ('stmt_call::assert_no_shared_storage'),
inlined and noinline alike, so the verdict does not depend on inlining:

The parse records what each body reaches that its callers name too
('body_uses'): the globals, its parameters and its result, each with its path
and whether it is written, also through its calls. Of the result destination,
the arguments and the globals the callee uses, two may not reach the same bytes
where one of them writes them, e.g. 'f(a, a)' where 'f' writes 'p.x' and reads
'q.x', 'f(g)' where 'f' writes its parameter and reads 'g', or 'g = f()' where
'f' reads 'g'; 'f(a, a)' where 'f' writes 'p.x' and reads 'q.y' is accepted,
but not where it reads 'q.y' through 'gety(q)', which reads 'q' whole in the
record of 'f' (3.9). A call of the function it is in reaches its arguments and
its result whole, its record is not complete yet (3.9).

A value without storage (a constant, '{1, 2}') shares storage with nothing: a
noinline call passes it in a temporary of the call, an inlined call binds a
value of a built-in type, a constant or a register, and passes an instance in
a temporary ('call_site::is_argument_temporary').

## 5. Versions of the same code: compiled, measured, the shorter kept

### 5.1 Why

Some statements can be compiled in more than one way, and which way is
shorter depends on code that has not been compiled yet:

1. a memory destination: computing in place costs a load and a store per
   operation on rv32i, a scratch register costs one extra store
2. an indexed argument on rv32i (no base + index addressing): used as it is,
   every access adds base and index again; folded into a register, it costs
   one 'add' but holds a register

The answer depends on the operations of an expression and on how many times an
inlined body accesses an argument. Predicting this means a cost model
that duplicates the code generator and must stay in step with every backend
change. Compiling each version and measuring is exact and needs no model.

Other choices were measured and gave up at most 0.1% of the rv32i code, so
they are fixed (decided 2026-10-26): a narrow scratch register, a conversion
computed in its destination, the result of an inlined call and its unary
operators in the destination, an address register that holds the
displacement.

The versions are measured in machine instructions, a pseudo instruction
counts as the ones it expands to. The shorter is kept, on ties the first; a
caller passes first the version without an extra register where one of them
has it ('compile_toc::emit_most_efficient').

### 5.2 Nested choices take the first

A version compiles everything under it, including the choices inside it. A
choice inside a version, or inside a dry run, is not
measured: it emits its first version ('machine::emit_most_efficient'). So the
code under a choice compiles twice whatever its depth, and the outermost choice
compares two whole forms: the first version with the first of every choice
inside, and the second version with the first of every choice inside.

Measuring every choice made the work the product of the version counts along a
path: a chain of inlined calls each passing a new indexed argument, e.g. the
'res = r(ps[gi], n - 1)' of 'r', doubled per level on rv32i, 0.46 s at depth
12 and 51 s at depth 20; now 5 ms at either. Taking the first inside a version
cost 0.17% of the rv32i code of the tests (175164 to 175460 instructions, with
their options and with '--checks=noub'), 1 instruction less on x86_64, and 10
of the 7086 of roome on rv32i-fpga (decided 2026-11-07). '--versions=nested'
measures every choice, also those inside a version, for the smaller code at
that compile time: test 1698 takes seconds with it, and 2036 (14 nested
calls) under 1 s, doubling per level; '--versions=last' compiles every choice
too, to run each second version (5.4).

The padding of an instance is zeroed gap by gap or as the whole instance by a
gap count that each backend measured once ('machine::zero_padding'): an
instance with thousands of gaps would cost compile time.

The parse also doubles its work per level in one case. Deducing a type
argument from a path argument parses the path on a copy of the tokenizer with
its indexes; the call then parses it again. A call nested in such an index is
parsed twice per level, e.g. 'id(a[id(a[id(a[i])])])' with 'id' generic: 12
levels parse in about 50 ms, 18 in 2 to 4 s. A type argument, 'id<i32>(...)',
or the index in a 'let' avoids it.

### 5.3 State: each version starts from the same machine

A version changes more than the lines it emits. 'machine::version_scope' and
'compile_toc::version_scope' save what it changes and put it back when the
version ends, also when an error unwinds it, and
'compile_toc::emit_most_efficient' sets the end state of the kept version
again; 1.4 lists it by owner. The routines
marked used ('machine::mark_used') are a set of values like the registers held,
so those of a dropped version or of a dry run are dropped.

Each version starts from the saved state; after the choice the state the kept
version ended in remains. So the footer and '--report=registers' describe the
code that is in the output, and a routine only a dropped version calls is not
emitted.

A version that runs out of scratch registers or of variable storage, or of
inlined call levels, is not available and the other one is kept, e.g. an
inlined call with fifteen indexed arguments on rv32i where folding each address
into a register would need more registers than there are, the temporary of a
scratch version past '--vars', or an inlined recursion that runs out of
registers in one version only. The error carries a kind other than 'source'
('compile_error::error_kind'), which is set where the error is made. The
second version holds the registers of the first and more, so only the second
runs out alone; when the first runs out, its error is reported and the second
is not compiled. Any other error is an error of the program and ends the
compile. An error of a dry run keeps its kind ('compile_toc::dry_run'):
skipped code starts from the registers held where it stands, as if it ran
('machine::dry_run'), and it may stand inside a version, e.g. the operand of
an 'or' after the one that decides in an argument of a call in an arithmetic
list, so a limit it reaches only in the second version drops that version
(tests 3150 to 3153); the check of a body starts from the registers of a
noinline body, which do not depend on the code around it
('machine::begin_dry_run_body'), and is inside no version.

What a failed version entered must be left when its error unwinds:

1. 'assembler::capture' drops the lines it captured
2. the 'compile_toc::scope_entry' of each scope an inlined body entered pops it
   and its storage, back to the scopes of the caller
3. the rv32i state of an array copy or comparison is a local of the call
   ('machine_rv32i::bulk_operation'), which the unwinding drops

The registers that 'machine::operation_scope' holds and the frames of the
register trace that 'machine::register_trace_scope' holds are left by their
own scopes.

### 5.4 Testing the version that is dropped

Only the kept version runs, so a miscompile in the other one would stay hidden:
'--versions=first' and '--versions=last' keep that version instead of the
smaller, and 'qa/coverage/test-versions.sh' runs the cases with each. A choice
inside a version emits its first with 'first' (5.2) and its second with
'last', which compiles both as 'nested' does; the script also runs the cases
with '--versions=nested', which emits the second where it is smaller.

## 6. Addresses: how a path such as 'w.rooms[i].items[j].x' becomes an operand

### 6.1 The operand

A variable, a field or an element is reached through one memory operand:

```text
[base + index * scale + displacement]
```

The front end builds it ('compile_lea' in 'stmt_identifier.hpp', named after
the x86 instruction because the result is what 'lea' would compute) and the
backend lowers it to what the target encodes:

```text
x86_64   base and index registers, scale 1, 2, 4 or 8, a 32-bit displacement
rv32i    a base register and a 12-bit offset; an index, a scale and a larger
         displacement are added into a register right before the access
```

So the path walk never asks how an access is encoded, it only asks the
backend which scales it can lower ('can_lower_index_scale'); an inlined call
asks whether the target has base + index addressing
('has_indexed_addressing') to decide whether to try folding an indexed
argument (5.1). The operand holds
one index register; the second run-time index of a path needs the address so
far in a register first.

### 6.2 Walking the path

'compile_lea' walks the elements of the path from the root variable and keeps
the operand built so far:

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

A path of constants only is one displacement, no instruction computes it:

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

An element size the backend can lower stays the scale of the operand: 1, 2, 4
and 8 on x86_64, any power of two on rv32i (a shift at the access). Any other
size multiplies the index register first ('scale_index') and the operand gets
scale 1: 'imul' on x86_64, or a shift ('sal') for a power of two above 8,
shifts and adds on rv32i (the non-adjacent form of
the factor, 'multiply_by_shifts_and_adds').

### 6.4 A constant added to an index

'w.rooms[i].items[j + 1]' needs no 'add': the '+ 1' becomes 16 more of
displacement ('compile_without_trailing_addend'):

```text
    mov qword [r15 + r14 + 24], 7     8 for 'x' and 16 for the '+ 1'
```

Only without the 'upper', 'lower' and 'overflow' checks: a bounds check
compares the whole index with the array size and the overflow check tests the
'+ 1' itself, so with '--checks=upper' the index is 'j + 1' in the register:

```text
    mov r14, qword [rbp + 584]
    inc r14
    cmp r14, 4
    jge baz_bounds_panic
    sal r14, 4
    mov qword [r15 + r14 + 8], 7
```

A run-time index is checked in its register before it is scaled. With the
count of a bulk operation, e.g. 'array_copy(a[i], b, n)', the check covers
'i + n' after the count ('lea_request::start_register', 7.14).

### 6.5 Addresses an inlined call computed

An argument with a run-time index is computed once at the call, the body of the
inlined function reaches it through its parameter. The binding of the parameter
keeps the operand ('ident_info::at_address') and, for the comment, the argument
as written ('param_binding::text'):

```text
w.rooms[i].items[j].set(8)            func mut item.set(v) { self.x = v }

    ...                               r15 and r14 as in 6.2
    bind self -> w.rooms[i].items[j] (address: r15 + r14)
    mov qword [r15 + r14 + 8], 8      'self.x'
```

A path in the body starts at that address, the operand its root resolves to:
a field adds its offset ('ident_info::field'), that of 'x' for 'self.x', and
only a path with an index is walked by 'compile_lea'. The registers stay
allocated until the body is compiled. On rv32i the body may instead use the
address folded into one register, whichever is shorter (5.1).

### 6.6 The bases

A 'dat' is placed by the parse: 'parse_toc::add_dat' gives it the next offset in
'data_table' and declares its name, so the dats are all placed when the
parse ends and the variables start at a fixed point after them
('data_table::vars_start_bytes'), whatever the order of dats and
variables in the source. The compile declares it again like a global
('compile_toc::add_var'), and 'program::emit_data_section' writes its bytes
('stmt_def_dat::compile_data').

The variables base points a fixed distance past the start of 'vars'
('variables_base_past_vars_bytes'). The variables follow the dats after the
padding that aligns them ('dat var padding' in the report), so the dats are at
negative offsets from 'vars', and 'baz.ld' asserts the order. x86_64
addresses variables from 'rbp', which points at 'vars' and is loaded as an
absolute address: 'vars' may be beyond the 2 GiB of a 'rip' relative 'lea'.
rv32i addresses them from 's0', which points 2032 B past 'vars', so the
12-bit offsets, -2048 to
2047, reach the first 4080 B of variables directly, the next 2048 B through an
'addi' of 2047, further ones need a 'lui'; the dats below 'vars' likewise:
the last 16 B directly, the 2048 B before them through an 'addi' of -2048.
A noinline body addresses its locals from its frame base, 'rbx' or 's1'.

### 6.7 Registers

The scratch registers of a path ('stmt_identifier::path_address') are the
caller's until the path allocates its own. A fold may overwrite only
registers that are the path's own ('path_address::fold_register'):

```text
1. the register the caller loads the final address into anyway
2. a base the path loaded itself, an address held in a slot or an earlier
   fold
3. the index register being folded, the next index then gets a new one
4. otherwise a new register
```

The caller frees all of them in reverse order of allocation: after its
access, or before a copy of the value ('stmt_identifier::compile'), which reads
the address first and may then load the value into one of them
('operation_scope::alloc_load_register'), so the listing shows 'free scratch
register' above the load.

### 6.8 Where in the code

'(_impl)' marks a member defined in 'stmt_identifier_impl.hpp'.

```text
stmt_identifier::compile_lea          the walk of 6.2, a field or a constant
                                      index into the displacement
path_address::indexed_element         a run-time index, its register and the
                                      scale (_impl)
path_address::fold_indexed_address    the second index
path_address::compile_index           the bounds check and the '+ c' of 6.4
                                      (_impl)
stmt_identifier::info_at_address      a path without an index or an address
                                      in a slot is not walked
                                      ('needs_compile_lea'), its operand is
                                      what the name resolves to
                                      ('operand_of' returns it)
machine_x86_64::lower_address, machine_rv32i::lower_address
                                      what the target encodes
```

## 7. Design decisions

The choices a reader may question first: for each, why it was made, what was
rejected and what it costs. A cost with planned work names its item in
'etc/todo.txt'; the other costs are accepted.

### 7.1 No intermediate representation

A statement compiles itself by calling the operations of 'machine' with
operands, the backend writes the instructions. There is one level to read,
the output reads like hand-written code and every statement is quoted above
its instructions.

Rejected: a lower-level representation and passes over it, another layer to
learn for optimizations that are local here; where the shorter of two forms
depends on code not compiled yet, both are compiled and measured (chapter 5).

Cost: no optimization across statements, e.g. a value stored and loaded again
into another register by the next statement; only a load into the register
just stored is removed ('assembler::remove_reloads'; 'etc/todo.txt' section 2),
on rv32i a register copy whose reads can take its source
('assembler::remove_copies') and on x86_64 the test of a condition that a
'setcc' just stored ('assembler::remove_retests').

### 7.2 A node parses itself and keeps every token

A call is checked against its callee while it is parsed: the type arguments
of a generic call are deduced from its arguments, and an argument of a 'mut'
parameter must be writable. The grammar uses the names too: 'point{' is an
instance literal only when 'point' is a type, 'f<' a generic call only when 'f'
is a generic function, 'T.at' a constructor only when 'T' names a type (1.2).
So a statement parses in its constructor and declares names through
'parse_toc' as it goes. It keeps every token with its whitespace and comments:
the source is reproduced exactly ('--reproduce-source' checks it in every test)
and quoted in the comments of the output.

Rejected: a tree built before the names are known, the checks of a call would
move to a second walk over the tree; generic bodies are already kept as text
(7.4), so the grammar alone would not need the names.

Cost: a name is defined before it is used, so two functions cannot call each
other, also not when they are 'noinline' ('etc/todo.txt' section 4). A
generic instance parsed inside a body could call that body's function back,
e.g. 'gen<W>' calling 'W.run' that instantiates it, before its summary (3.9)
is complete: such a call is rejected.

### 7.3 One base class for every node

'statement' has 11 virtual methods, each node overrides the ones it needs
(the groups are listed above the class). A default that no other node reaches
is 'std::unreachable()', the others answer for a node that lacks the
capability, e.g. 'fold' is empty. Every node parses, writes its source back,
compiles and takes part in the definite assignment walk. Code asks a node a few
capability queries ('operand_path', 'fold', ...); none names a kind.

Rejected: the nodes as a 'std::variant', a closed set gains nothing when
nothing switches on the kind, and every child would be boxed and every node
kind would change the visitors; one tree per concern, each node would become
four classes kept in step.

Cost: a virtual with a default lets a new node compile without the capability: a
default that no other node reaches is 'std::unreachable()', so a missing
override shows when the compiler runs, not when it is built; the operands of the
no-UB checks ('visit_operands', 3.1) have that default too, so no node skips the
checks without failing a test that reaches it.

### 7.4 Generic definitions are text parsed again

An instance of a generic type or function is its definition parsed again with
each parameter naming its argument (chapter 2). An instance is then exactly
an ordinary definition: one code path, the same checks and the same errors,
with the instances that led to an error listed as frames.

Rejected: substituting arguments in a parsed tree, every node class would
need a copy, and the parser could not tell 'T{' or 'T.at' apart without
knowing what 'T' names.

Cost: an error in a generic definition shows at its first instance, except
what the tokenizer reads at the definition: strings, character literals and
the closing '}'; the generic functions nothing instantiates are listed in the
report after the code.

### 7.5 Calls are inlined, parameters are bound to arguments

The programs are super loops, so a call is compiled in place by default and a
parameter names its argument instead of copying it: no call overhead, and a
constant argument folds through the body. 'noinline' gives a function a body
of its own for recursion and size.

Rejected: copying the arguments into the callee, a store per argument and no
constant folding through the body; a body per function by default, a call
and a return in the loops of a program that is one super loop.

Cost:

1. a parameter and another name may reach the same bytes, so aliasing is
   checked at compile time (chapter 3)
2. a noinline body cannot see its calls, so a call is rejected when what it
   passes may share storage with what the body writes (4.2)
3. every function is checked without its calls like a noinline body, and an
   error that needs the arguments of a call ends that check (1.5)
4. a statement compiles once per inlined call and per version, so its compile
   must add the same to 'compile_toc' each time (1.4), and a choice inside a
   version takes the first (5.2)
5. an inlined body holds the registers of its caller (1.8), and the limits of
   inlined calls ('inline_call': 64 levels of an inlined recursion, 256 open
   blocks and calls, 4096 calls inlined inside one call, which a recursion
   that calls itself twice reaches at 12 levels) depend on the caller

### 7.6 'toc' is one facade over the tables, typed by phase

Every statement receives a context over 'toc_tables', which owns the scopes,
the types, the functions, the generics, the data and the storage layout. A
method of a context changes state or combines tables, a question to one table
goes through its const accessor, e.g. 'tc.scopes().lookup(name)', on the
context of the phase that reads the table, e.g. 'definitions' on 'parse_toc'
and 'layout' on 'compile_toc'. A table without an accessor is asked through
a context: the parse, the one phase that reads them, asks 'parse_toc' for
'where' and 'source_of' (the source locations) and 'current_definition' (the
definition order); both phases ask 'toc' for two answers of
'ident_resolver', 'resolve_declared' and 'storage_of', and 'compile_toc' also
uses its 'resolve_var' when it places a declaration.

The phase is the type of the context: the parse-time constructors take a
'parse_toc', which declares names without storage, adds definitions and
parses generic instances; 'statement::compile' takes a 'compile_toc', which
carries the indent of the listing, the reachability, the dry runs, the
versions and the noinline bodies, places the declarations and comments them;
what both phases run, e.g. 'fold' or the declarations of a function body,
takes their base 'toc', whose 'add_var' and 'add_const' each context
implements. 'program' makes the 'parse_toc' for the parse and the
'compile_toc' after it, so a compile-only method called by the parse, or the
other way around, does not build. A statement compiles with the names and the
machine together, e.g. a variable resolves to an operand that the machine then
uses; one parameter keeps them consistent.

Rejected: passing the tables one by one, every signature would carry the
ones its callees need; one context with a run-time phase, each method of one
phase asserted it at run time and a declaration branched on it.

Cost: 'toc.hpp' holds about 4k lines; 'toc' has 12 public methods,
'parse_toc' 28 and 'compile_toc' 30, grouped by the maps above the classes;
a node can reach every table its phase reads through its context. A function
that both phases run takes the base, so it cannot ask for what only one phase
has, e.g. the listing indent.

### 7.7 One translation unit

'main.cpp' includes the headers, there is no build system and the compiler
sees the whole program. The include cycles between the statement classes are
broken in 'decouple.hpp', 'parse_statement.hpp', 'expr_type_impl.hpp' and
'stmt_identifier_impl.hpp' (the members of 'stmt_identifier' that use its
index expressions, so that the expressions can include 'stmt_identifier.hpp');
for the same reason three headers define members of an earlier class:
'tokenizer.hpp' the 'compile_error' of a tokenizer, 'register_report.hpp'
'machine::register_error' and 'machine::register_peak_report', and
'stmt_identifier.hpp' the operand walks of 'statement' ('visit_reads',
'visit_call_effects', 'assert_result_set_before_read') and
'statement::bare_path'. A forward declaration of a class used only by
reference or pointer is the opaque-pointer pattern and is also allowed, e.g.
'stmt_def_dat' and 'stmt_def_func' in 'toc.hpp'.

Rejected: a translation unit per header, each cycle between the node
classes would need an interface of its own.

Cost: every change rebuilds everything.

### 7.8 The first error ends the compile

An error is a 'compile_error' at the token that caused it, with the calls and
generic instances that led there (1.9). No code recovers from an
error, so no error leads to a second, wrong one; the places that change an error
instead of ending with it are in 1.9.

Rejected: reporting several errors, each statement would need a point to
recover at and later errors could be caused by earlier ones.

Cost: one error per run.

### 7.9 A range of an array is spelled two ways

'array_copy' and 'arrays_equal' take two arrays and one count, so each array
says where it starts: 'array_copy(a[1], b, n)'. 'read', 'write' and the sector
functions take one array and follow the system calls: the count and the start
are trailing arguments that may be left out, 'read(fd, a, n, 1)', and without
them the whole array (or one sector) is transferred. An element there, e.g.
'read(fd, a[1])', would leave unclear whether it means one element or the rest
of the array, so the io functions reject it and name the start argument
('stmt_builtin_io::assert_buffer_path').

Rejected: one spelling for both. A trailing start for the bulk functions needs
one per array, and an element as the io buffer needs a count to say how far
it reaches, which the io functions make optional.

Cost: two range models in the code, 'bulk_operands' and 'stmt_builtin_io';
the check of a constant range ('assert_constant_range') is shared.

### 7.10 Two versions compiled and measured

Where the shorter of two forms depends on code that is not compiled yet, both
are compiled and the shorter is kept (chapter 5).

Rejected: a cost model, which would duplicate the code generator of each
backend and have to follow every change of it.

Cost: the code under a choice compiles twice, a choice inside it takes the
first (5.2); every compile must be repeatable (1.4); the state a version
changes is saved and put back by its owner (5.3).

### 7.11 The front end holds registers in stack order

A node holds the scratch registers its operands need in a
'machine::held_registers', which frees them in the reverse order (1.8); there
is no register allocator over a function.

Rejected: virtual registers and an allocator, which need a representation below
the statements (7.1).

Cost: an expression can run out of scratch registers where an allocator would
spill to memory, the error advises to simplify the expression; and which
register a value takes depends on how many are live, so the error is one of the
kinds a version or an inlined recursion in the check of a function without its
calls may drop (1.9); the targets have different numbers of scratch registers,
so whether such an expression is accepted depends on the target (chapter 8).

### 7.12 The default type is the width of a register

'int', the type of a variable or a parameter without one, is 'i64' on x86_64 and
'i32' on rv32i (1.7), the width of a register, so a value of it needs no
extension or second register.

Rejected: one default type on every target; 'i64' doubles every value on
rv32i, 'i32' gives up the width of x86_64 (decided 2026-10-26).

Cost: the result of the default type's arithmetic, a panic included, depends on
the target, e.g. 'x + x' with 'x' 2000000000 is 4000000000 on x86_64 and an
overflow on rv32i (chapter 8); a program that writes its types does not,
outside the places computed in the default type whatever is written, e.g. an
index or the code of 'exit' (chapter 8, item 1 of the target).

### 7.13 The kind of a value is checked where it is parsed

The compile decides whether a program is accepted, the parse is its first
validation. One rule is checked at the parse: the kind of a value at its
destination, a 'bool' or an instance where a number is needed and a number or
an instance where a 'bool' is ('expr_any::assert_number_kind',
'expr_bool_op::assert_boolean_operands'), and a whole array where any of them
is, an operand or a compared side included, e.g. 'ps + 1' or 'ps == p' with
'ps' an array, as one message whatever the element type
('assert_not_whole_array'); the compile checks the width of the same value and
asserts the kind ('stmt_identifier::assert_not_narrowed',
'stmt_identifier::compile').

Why: every value passes one point at the parse, the constructor of 'expr_any'
with the type of its destination, while the compile reaches a value in about
seven ways, its compile, its write plan, a fold as a write ('dat') and as a
question ('let' learns whether it is a constant), the index of an element, its
constant value and the field of an instance literal; a check in each is a type
error accepted where one is missed. Since all code is compiled (1.5.1), the
phase changes no verdict.

Rejected: the compile as the one owner (tried 2026-10-26: each path that was
covered showed the next one).

Cost: one rule of the value at its destination is split by phase, the kind at
the parse and the width at the compile.

### 7.14 The range of a bulk operation is checked after its count

'array_copy', 'arrays_equal', 'read', 'write' and the sector functions emit
their arguments in the order of the source. The io functions take the start
last and check the range once it is computed ('stmt_builtin_io::check_range').
The bulk functions take each start before the count: the arrays, then the
count. The range from a start needs the count, so the check is split. The
address walk checks a run-time start as '0 <= start <= length' and copies it
into a register the caller allocated before the walk
('lea_request::start_register'); after the count, or after the second address
when the count is constant, 'bulk_operands::argument_emitters' checks
'start + count <= length' and frees the register. No element is read or
written before the check.

A constant count is not checked with the start in its walk, against the length
less the count: the second array would then be computed after the check, so
'array_copy(a[k], b[f()], 4)' did not run the call when 'k' is past 1 and
'b[1 / z]' panicked on the range instead of the division, unlike the same
copy with the count in a variable (bug hunt round 56 H2).

Rejected: the count first, with a check that the order makes no difference
(the check saw only writes to variables, so output, 'exit' and the run-time
checks ran in the reverse of the source order, bug hunt round 9 W1-1); the
count first in the language, e.g. 'array_copy(n, a, b)' (a language change for
a code generation detail).

Cost: a run-time start is held in a register while the count is computed.

## 8. Undefined behavior: what is rejected and what is checked

The goal is that every program the compiler accepts is free of undefined
behavior when compiled with '--checks=noub': each case below is either
rejected at compile time or, with its '--checks' option, checked at run time,
so a result does not depend on the target, on whether a call is inlined or on
which version of code is kept.

The exceptions, all listed in this chapter:

1. the goal holds under 'noub'; by default the run-time checks are off (8.2)
2. the bytes that 'read' and 'sector_read' put into a buffer are not checked
   against their type (below)
3. the target: items 1 to 5 below
4. whether a program is accepted may depend on inlining (1.5, 8.3) and on
   the run-time checks, which take scratch registers (item 3 below); its
   result does not

What depends on the target is listed here, nothing else does:

1. the default type, the width of a register (1.7, 7.12): its arithmetic, a
   panic included, its constants, e.g. 'var k = 3000000000' is rejected on
   rv32i, its shift counts, e.g. 'x << 40', and an index, the start and the
   count of a bulk operation, an io built-in or a 'foo' and the code of
   'exit', computed in it whatever the type of their first element:
   'a[i + i]' with 'i' an 'i32' of 2000000000 panics 'bounds' on x86_64 and
   'overflow' on rv32i, 'exit(i + i)' ends with 0 on x86_64 and panics
   'overflow' on rv32i; a list led by a literal has it (1.7): with 'k' an
   'i32' of 31, '1 << k < 0' is false on x86_64 and true on rv32i,
   'i32(1) << k < 0' is true on both; how it mixes with a fixed width does
   not depend on the target (1.7)
2. the types a target has: 'i64' is rejected on rv32i
3. the number of scratch registers: code that runs out of them on one
   target, e.g. a deep expression or nested 'foo' loops, whose counters
   hold registers, can be accepted on another (7.11), and the run-time
   checks take some, so code accepted without a check can be rejected with
   it, e.g. the 'overflow' check of the '+' in eight nested
   'a[i] << (1 + ...)' on x86_64 or the 'frame' check of a noinline call
   with many indexed arguments; also the registers an instruction fixes:
   'exit(int(arrays_equal(a[s], b, c)))' is rejected on x86_64, where
   'arrays_equal' needs the 'rdi' that 'exit' holds, and a check may hold
   such a register too: 'array_copy(a[i], a[i << k], 2)' is accepted by
   default and rejected on x86_64 with 'overlap': the checked copy is a
   'rep movsb' that counts in the 'rcx' which the shift count 'k' needs;
   and where an inlined
   recursion that nests as deep at every call ends in the check of a body
   without a call (1.5 item 2): x86_64 runs out of registers at a level
   rv32i reaches, so an error at that level is accepted on x86_64 where
   nothing calls the function
4. the limits of a target: '--vars' and the memory it addresses, which a
   type stays below, e.g. a field 'i8[0x100000000]' is rejected on rv32i,
   and so does a constant index or count on an unsized array parameter,
   e.g. 'arrays_equal(a, b, 0x1000)' of 1 MiB instances (tests 2198, 2200,
   2201), the depth of noinline calls that fits in '--vars' before 'frame'
   stops it, since a frame holds an address for each parameter and the result,
   8 B on x86_64 and 4 B on rv32i (and '--versions': 'nested', 'first' and
   'last' keep other versions than the default, and the frame size follows
   the kept version, 1.4), and a deep noinline recursion, which 'stack'
   stops on the bare-metal targets and the operating system on x86_64 and
   rv32i (8.1), at a depth that also follows the kept version through the
   registers a call saves; on rv32i linux the linker places the program, so
   code, data and variables that fit in 4 GiB from address 0 can still fail
   the link, e.g. '--vars=0xffff0000' with 'ld.lld', which starts it at
   about 0x11000, or link and fail when qemu starts them without room for
   the stack, e.g. '--vars=0xff800000' ("mmap stack: Cannot allocate
   memory", exit code 255); on x86_64 '--vars' reaches 2^47 - 16, and variables
   larger than what the host can map link and fail when the program
   starts; on x86_64 nasm truncates a label to 4095 characters, so the
   listing writes a symbol longer than 4000 characters as its first 4000,
   '$' and a number ('assembler_x86_64::shorten_symbols', test 2996)
5. the devices of the bare-metal targets: 'rv32i-qemu' has no sd card, so
   'sector_read' and 'sector_write' panic 'sd card' there, as on a card
   image without the sector; 'rv32i-fpga' does not detect a sector past the
   end of the card, which panics 'sd card' on x86_64
   and rv32i, its emulator stops a 'sector_read' with "CPU error: 1305"
   and exit code 25, a 'sector_write' with 1304 and 24;
   the descriptors do not differ: on every target 'read' serves only 0 and
   'write' only 1 and 2, compared at the full width of the value (a
   descriptor or a sector led by 'i8' or 'i16' is computed at 'i32',
   e.g. 'write(d8 << 1, b)' with 'd8' 64 writes to 128), and any other
   returns -9 without a system call, also the descriptor of the card
   image that x86_64 and rv32i keep open, which they move above 2, so a
   program started without a standard descriptor does not get the image
   in its place (test 3470);
   on the uart of 'rv32i-qemu' and 'rv32i-fpga' a 'read' returns at most one
   line, a carriage return reads as a newline,
   and an end of transmission byte ends a read, also inside the input; the
   end of the input is not seen, so a 'read' there waits where x86_64 and
   rv32i return 0; the emulator of 'rv32i-fpga' reads a backspace as 0x7f
   as a terminal key sends it; code, data, variables and '--stack' fit in the
   memory of the device, 126 MiB on 'rv32i-qemu' (qemu keeps 2 MiB of its
   128 MiB for its device tree) and '--memory' on 'rv32i-fpga'

So whether a program is accepted can depend on the target through 1 to 5,
and its result through 1, 4 and 5; under 'noub' the result of an accepted
program does not when it writes its types, stays within the limits and
keeps what item 1 computes in the default type whatever is written (an
index, a start, a count, the code of 'exit', a list led by a literal) within
32 bits.

'==' compares bytes, so the compiler keeps them determined by the fields: a
declaration zeroes its variable, a value written in parts zeroes the bytes it
does not list ('expr_type::plan_unwritten'), a result written field by field
has its padding zeroed first ('call_site::zero_result_padding'), definite
assignment makes a result whole, and no conversion makes a 'bool'.

The bytes that 'read' and 'sector_read' put into a buffer are assumed to be
written from the same type, e.g. by 'write' or 'sector_write' of such a
buffer: a 'bool' is 0 or 1 and the padding of an instance is 0. Other bytes are
not checked; a 'bool' read as 120 is then true as a condition and equal to
neither 'true' nor 'false', a conversion of it gives the byte sign extended
on every target, e.g. -1 for 0xff (7340), and two instances with equal
fields compare unequal, since '==' compares their bytes.

The checks run in three phases: the parse rejects the reads of what is not
assigned and the kinds of value a destination does not take, the compile the
order, the aliasing, the storage a call shares, the narrowing and the
constants out of range, and the code the run-time checks.

### 8.1 The catalog

| class | example | how | option | tests |
|---|---|---|---|---|
| uninitialized read | 'var x = x', 'res' read before it is set | rejected ('toc' when it resolves a name in its own initializer, 'initializer_declaration::with_placeholder' in 'stmt_def_var.hpp'; definite assignment of the result, 'ub_assigned.hpp', 3.10) | always | 0095, 0096, 0455, 0456, 1289-1291 |
| an argument sharing bytes with another argument that the call writes | 'f(a, a)' with 'f' writing 'p.x' and reading 'q.x' | rejected ('stmt_call::assert_no_shared_storage', 4.2) | always | 0517, 0633, 0667 |
| a result or a global sharing storage with an argument | 'x = f(x)' with 'f' reading 'x', 'f(g)' with 'f' using the global 'g' | rejected ('stmt_call::assert_no_shared_storage', 3.6, 4.2) | always | 0514-0516, 0518, 0519, 0930 |
| a value written in parts reading a part written before it | 'p = {p.y, p.x}', 'q = {{1}, q.a[3]}', 'g = {7, gx()}' | rejected ('expr_any::assert_parts_not_clobbered' on the 'write_plan' of 'expr_type.hpp', 3.7) | always | 1590-1594, 1616, 1617, 1626 |
| evaluation order | 'f(arr[i], h(i))', 'i == h(i)' with 'h' writing 'i' | evaluation is left to right; an argument, a side of a comparison or a bulk or io argument that a call in a later one may write is rejected ('assert_not_written_later'), an arithmetic list reads each operand at its place; a destination that the value reads, also through a call, is written last ('reaches_destination'), 3.1 | always | 1618-1621, 1623, 1624, 1658; accepted: 1612-1615, 1622, 1625, 1660, 1684 |
| narrowing | 'b = w' with 'b' an 'i8' and 'w' an 'i16' | rejected ('statement::assert_not_narrowed' through 'compile_checked' and 'fold_checked'); a conversion such as 'i8(w)' wraps on purpose (1.7) | always | 0715, 0845, 0854, 1005, 1006, 1008, 1010, 1011 |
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

The goal holds under 'noub'. By default no run-time check is on, so an accepted
program can reach the run-time classes of the table; the defaults stay so for
the size and the speed of the code (decided 2026-10-23). Measured on x86_64
without '--checks': a write past an array goes on silently, a division by zero
stops the program with a floating point exception, a shift by 65 shifts by 1
because the machine masks the count to the width of the operation (6 bits for
a 64-bit one on x86_64, 5 for a narrower one and on rv32i) and a signed
overflow wraps, also a constant one; an 'array_copy' whose destination
starts inside its source copies in blocks of the target, e.g. 'array_copy(a,
a[1], 3)' of 'i32[]{1, 2, 3, 4}' gives '{1, 1, 2, 2}' on x86_64 with a
constant count and '{1, 1, 1, 1}' with a run-time one, on rv32i and with
elements of the default type. Such a result
depends on the target, on inlining and on the version kept. With 'noub' each
of them stops at a panic that names the check, e.g. 'panic: bounds'.

A panic prints its message on a line of its own after the output of the
program, on standard error where there is one, on the uart of rv32i-qemu and
rv32i-fpga, and
exits with the code of its check, the same on every target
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

An unchecked division by zero on an rv32i target exits 253 without the
message, x86_64 stops with a signal. An unchecked run-time 'MIN / -1' wraps
to 'MIN' on rv32i and for 'i8', 'i16' and 'i32' on x86_64; a 64-bit one stops
x86_64 with a signal.

### 8.3 Known limits

- A recursive call's effects treat every argument of a 'mut' parameter as
  written in whole, whatever the body writes, so it needs no fixed point of
  its summary; this rejects more than needed, it accepts no undefined
  behavior.
- In the check of a body that takes from a call an inlined recursion that
  does not nest as deep at every call is not expanded (1.5 item 2), also
  one that a constant argument ends: an error at a deeper level is found
  at a call that compiles the recursion, e.g. 'a[3 - n]' of an 'i8[2]' at
  the second level of 'g(x, 2)' in an 'f(x)' is accepted where nothing calls
  'f' and rejected at 'f(1)'; nothing of it runs where it is accepted. A
  noinline recursion asks for a body per array lengths instead, so one that
  swaps its arrays, 'r(t, s, k - 1)' entered as 'r(ps, b, 1)' with 'b' an
  'i8[4]' in a 'g(ps i8[])' that nothing calls, rejects the 's[4]' of the
  swapped level where the inlined one accepts it; a call of 'g' rejects
  both. Likewise a recursion entered only from code an inlined function
  skips is accepted where the same function made 'noinline' is rejected
  ("recursion of inlined function 'rec' runs out of registers"): the check
  of the body leaves the deeper levels to a call, and a call checks no
  skipped code.
- A body that passes a parameter or a global, or a path into one, on to a
  call, or calls a method of it, reads the passed path whole in its record
  (3.9), whatever the callee reaches of it: 'f(p mut point, q mut point)' that calls 'gety(p)' or
  'sety(p)' and writes 'q.x' is rejected at 'f(a, a)', as is 'f(g)' of an
  'f(p mut point)' that calls 'sety(p)' and writes 'g.x'; so is the
  destination of a list passed to a call in it: 'p = {1, gety(p)}' says "'p'
  is read but has been overwritten in the same statement" though 'gety'
  reads only 'p.y'. The parse records
  a read of each path it parses; deferring it until the call knows the path
  is passed in place complicates the parse.
- Definite assignment does not count the writes of a call, e.g.
  'init(res)' is a read of 'res', and does not end a path at a call that
  never returns: a branch that calls 'stop(k)', whose body is 'exit(k)',
  must still set the result, where a branch with 'exit(k)' need not; both
  are conservative rejections.
- An inlined call that never returns ends the path where it is a whole
  statement, an 'if' condition, a 'foo' count or the body of a 'foo' that
  runs, but not inside a longer expression ('stop(k) + a[k]', an argument,
  an index then the value) or on one exit of an 'and' or 'or'
  ('if x == 1 and stop(k) == 1 { a[k] = 1 }', whose code runs only after
  'stop' returns): the code after it is compiled as reached, so a constant
  argument may make an inlined call reject what a noinline one accepts
  (1.5); no result changes. Ending the path there needs the reach of each
  exit of a condition and every operand list to stop at the call (bug hunt
  round 14 B1-1, B1-2). After an 'if' condition that never returns, the
  bodies and the code after the 'if' are skipped, the conditions of its
  'else if' branches are still compiled as reached.
- The operating system and the emulators keep the low 8 bits of an exit
  code: an 'exit' code outside 0 to 255 that is a constant at the parse is
  rejected ('stmt_builtin_exit::assert_constant_code_fits'), any other one is
  taken modulo 256, so 'exit(k)' with 'k' -1 ends with 255, the code of a
  'bounds' panic; also a code that is a constant only at a call: the
  'exit(k)' of an 'f(k)' called as 'f(300)' ends with 44, inlined or
  noinline.
- The minimum of 'i64' has no literal: the '-' applies after the literal is
  read as an 'i64', so '-9223372036854775808' is rejected ("constant
  '9223372036854775808' is out of range"), as is '0x8000000000000000'; it is
  written '-9223372036854775807 - 1'.
- The x86_64 listing leaves the size of each jump to nasm. On rare listings
  nasm's default search ('-Ox') does not settle ("unable to find valid values
  for all labels"), e.g. 'etc/nasm-issue.s'; 'nasm -O1' assembles it, with
  longer jumps; the fuzzers assemble such a listing with '-O1'.

## 9. Changing a target or a check

The language is final; what a target or a check option touches, the copies
outside 'src' included:

- a target: a subclass of 'machine_rv32i', e.g. 'machine_rv32i_linux', which
  implements the exit and sector routines ('emit_exit_routine',
  'emit_sector_routines') and the transfers ('emit_read_transfer',
  'emit_write_transfer', 'emit_stderr_write'), or of
  'machine_rv32i_bare_metal', which builds its 'target_description' from the
  memory start and size it is given and leaves the exit and sector routines
  and the uart hooks ('emit_receive_byte', 'emit_transmit_byte',
  'emit_uart_setup'); another instruction set is a 'machine' and an
  'assembler' subclass as 'machine_x86_64' and 'assembler_x86_64': a
  'target_description' ('x86_64_target'), the virtual methods of 'machine',
  public the operations and not public what the shared code calls (the entry,
  the checks, the calls, the routines, the failure messages and the names of
  the registers), and those of 'assembler' (the directives and what the
  passes of 'optimize' ask); in 'main.cpp' the
  include of its header, its row in 'target_names' (name, backend, image,
  the options it reads) and its line in 'usage_format', where the lines of
  '--stack', '--memory', '--bin', '--sdcard' and the 'stack' check also name
  the targets that read them; 'etc/readme/make.sh' pastes the usage into
  'README.md'; chapter 8, what depends on
  the target, and the targets of 'run.sh' in 'etc/readme/README.1.md';
  outside: the lists of targets of 'run.sh' (with a run script such as
  'run-rv32i-qemu.sh' for a device), 'qa/coverage/test-coverage.sh' (also
  how it assembles and runs a target), 'qa/coverage/test-all.sh',
  'qa/coverage/test-cli.sh', 'qa/coverage/compare-listings.sh',
  'qa/coverage/test-far-jumps-no-scratch.sh', 'qa/fuzz/fuzzlib.py' (also how
  it runs a target), 'qa/fuzz/fuzz-options.py', 'qa/fuzz/fuzz-combos.py',
  'qa/fuzz/fuzz-mutate.py', 'qa/fuzz/fuzz-frames.py' and
  'qa/fuzz/constructs.py', and in 'qa/coverage/cases.sh' the target
  conditions and the expected files of a target ('NNN.TARGET.out') where a
  result differs
- a check: a field of 'check_options', turned off in the 'machine'
  constructor where the target cannot honor it, and a 'failure_handler' with
  an exit code of its own in 'machine::failure_handlers_' ('machine.hpp'), its
  row in 'check_names' and its line in 'usage_format' ('main.cpp'), also
  named in the 'noub' entry there and, when the handler takes the line, in
  the 'line' entry; the operation that takes the check as a 'runtime_check'
  in both backends and its caller in the front end, which enables it from
  'toc::checks' (1.5), e.g. 'expr_arith::emit_operation'; its tests in
  'qa/coverage/cases.sh' (the exit code of a run),
  the tables of chapter 8 (the row of 8.1 and the 'noub' list below it, the
  exit code in 8.2), the lists of checks and of exit codes in
  'etc/readme/README.1.md', whose panics 'qa/lint/check-doc-examples.py'
  runs, one program each, and the list of checks of 'etc/tutorial.baz';
  outside: 'qa/fuzz/fuzzlib.py' (the exit codes of the panics, which the
  other fuzzers read from it),
  'qa/fuzz/fuzz-options.py', 'qa/fuzz/fuzz-combos.py' and
  'qa/coverage/test-cli.sh' (the check names; each check must change the
  code of its '2145.baz'), a scenario of 'qa/fuzz/fuzz-ub.py' that
  reaches the failure with its row in the mutant list of
  'qa/fuzz/fuzz-ub.sh', and the reference models of 'qa/fuzz/fuzz-whole.py'
  and 'qa/fuzz/fuzz-versions.py' where they generate the operation
