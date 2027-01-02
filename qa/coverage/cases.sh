# The list of compiler test cases, sourced by 'test-coverage.sh' after it
# defines the helpers below. One case is a source
# 'tests/NNN.baz' and a helper that says how it is judged. The comment above a
# case describes it, mostly as the first comment of its source does.
#
#   EXP=N        the expected exit code of the program or run
#   RUN          compile, run, and compare the exit code with 'EXP'
#   RUN_ERR      like 'RUN', and compare the error output with 'NNN.out'
#   DIFF         run, and compare the output with 'NNN.out'
#   DIFFINP      like 'DIFF' with 'NNN.in' as input
#   DIFFLINES    like 'DIFFINP' with the input given one line per read
#   DIFFPY       compile, run the script 'NNN.py' and compare its output with
#                'NNN.out'
#   DIFFNOPT     like 'RUN', and compare the difference of the listings of
#                '--nopt' and of the optimized compile with 'NNN.TARGET.diff'
#   COMPERR      the compile fails with exit code 1 and its message is
#                'NNN.out'
#   LISTING KIND compile with the defaults of the compiler (no checks, no
#                'OPTS'), and compare the part of the listing that
#                'listing.py KIND' extracts with 'NNN.TARGET.KIND'
#
# Prefixes of one helper call, e.g. 'OPTS="--checks=noub" RUN':
#
#   OPTS="..."   the compiler options of this case instead of the defaults
#                of 'test-coverage.sh'
#   SDCARD=SIZE  the sd card image of this case, sparse, e.g. 1M; without it
#                an empty image
#
# These and 'EXP' apply to one case: the helper clears them. A case that judges
# an exit code ('RUN', 'RUN_ERR', 'DIFFNOPT') needs an 'EXP', the others take
# none.
#
# A case expects 'NNN.TARGET.out' instead of 'NNN.out' when that file exists.
# For the output of a compile (COMPERR, LISTING) TARGET is the target of the
# compiler, rv32i also for rv32i-qemu and rv32i-fpga, and a 'LISTING' has no
# 'NNN.KIND' to fall back to; for the output of a run it is the target of the
# run, else that of the compiler. A 'DIFFNOPT' case
# has one 'NNN.TARGET.diff' for each target of a run, e.g.
# '0006.rv32i-qemu.diff'. A program judged by its output (DIFF, DIFFINP,
# DIFFLINES, DIFFPY) must exit 0.
#
# A case inside 'if [[ $MACHINE ... ]]; then ...; fi' runs only for those
# targets (x86_64, rv32i, rv32i-qemu, rv32i-fpga), e.g. a 'RUN' whose exit
# code differs by target; the guard is on the line of the case, so 'ONLY' of
# 'test-coverage.sh' keeps it. A commented case is disabled on purpose.
#
# A case is written 'SRC=NNN && EXP=N && OPTS="..." SDCARD=SIZE HELPER', in
# that order, the options optional; 'test-coverage.sh' rejects a line of
# another form before it runs any case.
#
# The cases are mostly in the order they were written, related ones in runs.
# The test of a rule is found by its comment here, the test of an error
# message by its expected file, e.g. 'grep -l "is negative" tests/*.out'.

# arithmetic precedence and grouping
SRC=0001 && EXP=58 && RUN

# scalar variable initialization and exit
SRC=0002 && EXP=1 && RUN

# multiplication binds tighter than addition
SRC=0003 && EXP=7 && RUN

# grouped boolean conjunction and disjunction
SRC=0004 && EXP=0 && RUN

# boolean grouping with conjunction on both sides
SRC=0005 && EXP=0 && RUN

# jump optimization patterns, the optimized output is compared with --nopt in
# the '0006.TARGET.diff' of each target
SRC=0006 && EXP=0 && DIFFNOPT

# negated comparison
SRC=0007 && EXP=0 && RUN

# conjunction of independent comparisons
SRC=0008 && EXP=0 && RUN

# chained boolean conjunction
SRC=0009 && EXP=0 && RUN

# chained boolean disjunction
SRC=0010 && EXP=0 && RUN

# addition of independently multiplied terms
SRC=0011 && EXP=14 && RUN

# chained multiplication
SRC=0012 && EXP=24 && RUN

# mutable data declaration
SRC=0013 && EXP=2 && RUN

# assignments across data and variable declarations
SRC=0014 && EXP=0 && RUN

# data array passed through functions and printed in a loop
SRC=0015 && DIFF

# mutable parameter counts a loop down, early 'return' inside a loop
SRC=0016 && DIFF

# loop with a local and a mutable parameter, printing part of a data array
SRC=0017 && DIFF

# function result used as an argument, loop with 'break' after printing
SRC=0018 && DIFF

# nested inlined function calls
SRC=0019 && EXP=7 && RUN

# nested calls with repeated subexpressions
SRC=0020 && EXP=12 && RUN

# nested calls combine variables and function results
SRC=0021 && EXP=16 && RUN

# nested calls with local function temporaries
SRC=0022 && EXP=17 && RUN

# nested call result propagates through multiple functions
SRC=0023 && EXP=7 && RUN

# chained unary negation
SRC=0024 && EXP=0 && RUN

# unary negation across equivalent expressions
SRC=0025 && EXP=0 && RUN

# nested unary subtraction
SRC=0026 && EXP=0 && RUN

# negated parameter and negated product in a function result
SRC=0027 && EXP=0 && RUN

# unary argument passed to a function result
SRC=0028 && EXP=0 && RUN

# negation of a grouped constant sum
SRC=0029 && EXP=0 && RUN

# grouped unary negation
SRC=0030 && EXP=0 && RUN

# unary negation with multiplication precedence
SRC=0031 && EXP=0 && RUN

# optimized nested unary multiplication
SRC=0032 && EXP=0 && RUN

# unary negation of data and variables
SRC=0033 && EXP=0 && RUN

# bytes read from input into a data array and printed minus the newline
SRC=0034 && DIFFLINES

# negated function result
SRC=0035 && EXP=0 && RUN

# nested negated function calls
SRC=0036 && EXP=0 && RUN

# complement and negation composition
SRC=0037 && EXP=0 && RUN

# complement with arithmetic precedence
SRC=0038 && EXP=0 && RUN

# complement in products and differences of constants and variables
SRC=0039 && EXP=0 && RUN

# bitwise operators and their precedence
SRC=0040 && EXP=0 && RUN

# left and right shift operations
SRC=0041 && EXP=0 && RUN

# division, remainder, and arithmetic precedence
SRC=0042 && EXP=0 && RUN

# signed division with nested unary operands
SRC=0043 && EXP=0 && RUN

# grouped negated boolean expressions
SRC=0044 && EXP=0 && RUN

# short-circuit boolean disjunction
SRC=0045 && EXP=0 && RUN

# short-circuit conjunction and disjunction
SRC=0046 && EXP=0 && RUN

# disjunction of two grouped conjunctions, both false
SRC=0047 && EXP=0 && RUN

# integers compared with 0, negated and in a conjunction
SRC=0048 && EXP=0 && RUN

# nested struct fields
SRC=0049 && EXP=0 && RUN

# assignments to narrow struct fields
SRC=0050 && EXP=0 && RUN

# mixed-width function parameters
SRC=0051 && EXP=0 && RUN

# signed unary results across integer widths
SRC=0052 && EXP=0 && RUN

# boolean comparisons and negation
SRC=0053 && EXP=0 && RUN

# boolean function results
SRC=0054 && EXP=0 && RUN

# conditional result assignment
SRC=0055 && EXP=0 && RUN

# boolean inequality
SRC=0056 && EXP=0 && RUN

# function parameters mutate caller variables
SRC=0057 && EXP=0 && RUN

# interactive loop: prompts, rejects short names, greets, ends on empty line
SRC=0058 && DIFFPY

# relational operators over booleans and integers
SRC=0059 && EXP=0 && RUN

# mixed arithmetic and bitwise precedence
SRC=0060 && EXP=0 && RUN

# nested struct initialization and copying
SRC=0061 && EXP=0 && RUN

# nested struct assignment and copying
SRC=0062 && EXP=0 && RUN

# arguments with unary values
SRC=0063 && EXP=0 && RUN

# nested 'and', 'or' and 'not' over comparisons and constants
SRC=0064 && EXP=0 && RUN

# struct literal fields from function results
SRC=0065 && EXP=0 && RUN

# struct values: 'mut' parameters, results, nested literals and copies
SRC=0066 && EXP=0 && RUN

# function mutation of caller data
SRC=0067 && EXP=0 && RUN

# constant boolean condition is folded
SRC=0068 && EXP=5 && RUN

# arithmetic with mixed precedence, grouping, division and remainder
SRC=0069 && EXP=0 && RUN

# boolean conditions mixing comparisons, bitwise and shift operators
SRC=0070 && EXP=0 && RUN

# struct values with a nested struct: literals from expressions, copies,
# field writes and extreme values (generated by Claude 4.5)
SRC=0071 && EXP=0 && RUN

# struct literals and fields computed by nested calls of small functions
# with results (generated by Claude 4.5)
SRC=0072 && EXP=0 && RUN

# complements applied to array elements
SRC=0073 && EXP=0 && RUN

# computed array indexes and element functions
SRC=0074 && EXP=0 && RUN

# mutable struct parameters, hex and binary literals, complement in nested
# struct array elements
SRC=0075 && EXP=0 && RUN

# nested struct fields inside arrays
SRC=0076 && EXP=0 && RUN

# assignment and copying of nested structs
SRC=0077 && EXP=0 && RUN

# constant, variable and computed indexes at every level of nested arrays
# of structs (generated by Claude Sonnet 4.5)
SRC=0078 && EXP=0 && RUN

# fields of structs in arrays inside an element of an array of structs
SRC=0079 && EXP=0 && RUN

# a struct field assigned from a struct variable, a struct copied whole
SRC=0080 && EXP=0 && RUN

# the same as 0080 with an array of structs as the field
SRC=0081 && EXP=0 && RUN

# reads lines into struct array elements and prints them with their lengths
SRC=0082 && DIFFLINES

# reads input into a local byte array and prints it
SRC=0083 && DIFFLINES

# reads lines into nested struct fields in an array and prints them
SRC=0084 && DIFFLINES

# assignments and conversions between 'i8', 'i16', 'i32' and default integers
SRC=0085 && EXP=0 && RUN

# prints integers of several widths including the extreme 32-bit values
SRC=0086 && DIFF

# prints 32-bit values as hex with shifts, masks and a separator
SRC=0087 && DIFF

# reads lines into nested struct arrays and prints them by stored size
SRC=0088 && DIFFLINES

# block-local variable shadowing
SRC=0089 && EXP=0 && RUN

# block-local shadowing preserves the outer variable
SRC=0090 && EXP=0 && RUN

# escaped characters in string data
SRC=0091 && DIFF

# remove an input prefix with array_copy
SRC=0092 && DIFFLINES

# array_copy from an indexed struct element
SRC=0093 && EXP=0 && RUN

# 'arrays_equal' on input arrays, equal and different prefixes
SRC=0094 && DIFFLINES

# function argument cannot read its own uninitialized caller variable
SRC=0095 && COMPERR

# conditional return assignment is not guaranteed
SRC=0096 && COMPERR

# variable cannot initialize itself
SRC=0097 && COMPERR

# array parameter mutation is visible to the caller
SRC=0098 && EXP=0 && RUN

# nested link mutation through a struct parameter
SRC=0099 && EXP=0 && RUN

# nested array mutation through chained parameters
SRC=0100 && EXP=0 && RUN

# array_copy of an indexed struct element, with and without the checks
SRC=0101 && EXP=0 && RUN
SRC=0101 && EXP=0 && OPTS="" RUN

# arrays_equal on nested link arrays
SRC=0102 && EXP=0 && RUN

# array and struct parameters share nested storage
SRC=0103 && EXP=0 && RUN

# array_length follows nested array fields
SRC=0104 && EXP=0 && RUN

# deeply nested structs and arrays initialized, transformed and verified
SRC=0105 && EXP=0 && RUN

# nested structs in arrays passed as 'mut' parameters, scaled and verified
SRC=0106 && EXP=0 && RUN

# struct array elements passed by value to a function
SRC=0107 && EXP=0 && RUN

# struct array elements passed through two nested function calls
SRC=0108 && EXP=0 && RUN

# mixed-size struct layout and array stride
SRC=0109 && EXP=0 && RUN

# mutation through function references and return values
SRC=0110 && EXP=0 && RUN

# nested function mutation propagation
SRC=0111 && EXP=0 && RUN

# break and continue in nested loops
SRC=0112 && EXP=0 && RUN

# seventeen live variables summed in one expression
SRC=0113 && EXP=0 && RUN

# state mutation across nested function calls
SRC=0114 && EXP=0 && RUN

# constant index past the end is rejected at compile
SRC=0115 && COMPERR

# negative constant index is rejected at compile
SRC=0116 && COMPERR

# recursive initialization is rejected, also inside a conversion
SRC=0117 && COMPERR

# return skips the required result assignment
SRC=0118 && COMPERR

# break skips the required result assignment
SRC=0119 && COMPERR

# continue does not leave the loop, the later break still skips the result
SRC=0120 && COMPERR

# a struct field copied by a literal of its fields between array elements
SRC=0121 && EXP=0 && RUN

# indexed struct argument is passed by reference
SRC=0122 && EXP=0 && RUN

# indexed values participate in a shift expression
SRC=0123 && EXP=0 && RUN

# indexed values participate in multiplication
SRC=0124 && EXP=0 && RUN

# indexed values participate in division
SRC=0125 && EXP=0 && RUN

# indexed array values passed to a function
SRC=0126 && EXP=0 && RUN

# i32 array values passed to a typed function
SRC=0127 && EXP=0 && RUN

# indexed value inside a function argument expression
SRC=0128 && EXP=0 && RUN

# argument aliasing an array element with 'i32' multiply and complement
SRC=0129 && EXP=0 && RUN

# argument aliasing an array element with 'i8' multiply and complement
SRC=0130 && EXP=0 && RUN

# division and remainder with complement on array element arguments
SRC=0131 && EXP=0 && RUN

# division and remainder with complement on 'i32' array element arguments
SRC=0132 && EXP=0 && RUN

# division by and multiplication with a parenthesized sum of array elements
SRC=0133 && EXP=0 && RUN

# left shift by array elements, constants and a complemented operand
SRC=0134 && EXP=0 && RUN

# constant and non-constant conditions with 'not', 'and', 'or' and 'else'
SRC=0135 && EXP=0 && RUN

# constant boolean expression folding
SRC=0136 && EXP=0 && RUN

# constant evaluation of the last operand of grouped boolean expressions
SRC=0137 && EXP=0 && RUN

# == compares user-defined values
SRC=0138 && EXP=0 && RUN

# == compares arrays
SRC=0139 && EXP=0 && RUN

# boolean assignment from comparisons, an integer is compared first
SRC=0140 && EXP=0 && RUN

# arithmetic and bitwise assignment operators
SRC=0141 && EXP=0 && RUN

# 'dat' initializers of scalars, arrays, structs and strings, then mutation
SRC=0142 && EXP=0 && RUN

# constant identifiers in data initializers
SRC=0143 && EXP=0 && RUN

# struct literals with nested and partial fields, array field assignment
SRC=0144 && EXP=0 && RUN

# nested string-field mutation through functions
SRC=0145 && EXP=0 && RUN

# array literals of structs with expressions and array assignment
SRC=0146 && EXP=0 && RUN

# nested struct and array literal assignment, partial literals, array copy
SRC=0147 && EXP=0 && RUN

# nested struct literal initialization
SRC=0148 && EXP=0 && RUN

# struct assignment from a function result
SRC=0149 && EXP=0 && RUN

# nested user-type array fields passed through functions
SRC=0150 && EXP=0 && RUN

# unterminated string is rejected
SRC=0151 && COMPERR

# too many initializers for a user type
SRC=0152 && COMPERR

# unterminated escaped string is rejected
SRC=0153 && COMPERR

# malformed decimal literal is rejected
SRC=0154 && COMPERR

# malformed hexadecimal literal is rejected
SRC=0155 && COMPERR

# malformed binary literal is rejected
SRC=0156 && COMPERR

# source and destination array sizes must match
SRC=0157 && COMPERR

# an array field initializer must have the size of the field
SRC=0158 && COMPERR

# array initializers require commas
SRC=0159 && COMPERR

# assignment is not a boolean condition
SRC=0160 && COMPERR

# invalid comparison operator is rejected
SRC=0161 && COMPERR

# 'and' and 'or' are not mixed without parentheses
SRC=0162 && COMPERR

# array_length requires an array argument
SRC=0163 && COMPERR

# array_copy requires matching array types
SRC=0164 && COMPERR

# arrays_equal requires matching array types
SRC=0165 && COMPERR

# function argument count must match
SRC=0166 && COMPERR

# duplicate constant declarations are rejected
SRC=0167 && COMPERR

# duplicate type declarations are rejected
SRC=0168 && COMPERR

# array type size requires a closing bracket
SRC=0169 && COMPERR

# break is only valid inside a loop
SRC=0170 && COMPERR

# continue is only valid inside a loop
SRC=0171 && COMPERR

# function parameters require a delimiter
SRC=0172 && COMPERR

# type fields require a name
SRC=0173 && COMPERR

# array_length requires an opening parenthesis
SRC=0174 && COMPERR

# array_length requires a closing parenthesis
SRC=0175 && COMPERR

# 'arrays_equal' without a ',' before its 2nd argument is rejected
SRC=0176 && COMPERR

# a result type written as 'r int.x' is rejected
SRC=0177 && COMPERR

# a program without a 'main' function is rejected
SRC=0178 && COMPERR

# a function that may return without setting its result is rejected
SRC=0179 && COMPERR

# a variable declaration without '=' and an initializer is rejected
SRC=0180 && COMPERR

# a second 'var' of the same name in one scope is rejected
SRC=0181 && COMPERR

# assignment to a 'let' constant is rejected
SRC=0182 && COMPERR

# unknown function calls are rejected
SRC=0183 && COMPERR

# function return value is ignored
SRC=0184 && COMPERR

# void function cannot produce a value
SRC=0185 && COMPERR

# scalar value cannot satisfy an array parameter
SRC=0186 && COMPERR

# dat requires a declared name
SRC=0187 && COMPERR

# strings require i8 arrays
SRC=0188 && COMPERR

# data array type requires a closing bracket
SRC=0189 && COMPERR

# data array initializer requires commas
SRC=0190 && COMPERR

# data array cannot exceed its declared size
SRC=0191 && COMPERR

# boolean data requires a boolean initializer
SRC=0192 && COMPERR

# a type declaration without '{' is rejected
SRC=0193 && COMPERR

# type fields require delimiters
SRC=0194 && COMPERR

# type fields require known types
SRC=0195 && COMPERR

# type field array requires a closing bracket
SRC=0196 && COMPERR

# function parameters require known types
SRC=0197 && COMPERR

# function results require known types
SRC=0198 && COMPERR

# a read of an unknown field is rejected
SRC=0199 && COMPERR

# scalar indexing is rejected
SRC=0200 && COMPERR

# an index requires an expression
SRC=0201 && COMPERR

# conditional expression requires a closing parenthesis
SRC=0202 && COMPERR

# == requires matching array sizes
SRC=0203 && COMPERR

# array_length result requires a wide destination
SRC=0204 && COMPERR

# array_copy requires parentheses
SRC=0205 && COMPERR

# array_copy arguments require commas
SRC=0206 && COMPERR

# array_copy requires a count argument
SRC=0207 && COMPERR

# 'arrays_equal' without a ',' before its 3rd argument is rejected
SRC=0208 && COMPERR

# array literal size requires a closing bracket
SRC=0209 && COMPERR

# constant declarations require a name
SRC=0210 && COMPERR

# constant declarations require an equals sign
SRC=0211 && COMPERR

# constant values require known identifiers
SRC=0212 && COMPERR

# decimal constants must fit in i64
SRC=0213 && COMPERR

# hexadecimal constants must fit in i64
SRC=0214 && COMPERR

# a constant that does not fit in 64 bits is rejected
SRC=0215 && COMPERR

# a function name not followed by '(' is rejected
SRC=0216 && COMPERR

# function results must be assigned
SRC=0217 && COMPERR

# distinct user types cannot be assigned
SRC=0218 && COMPERR

# scalar values cannot be assigned to user types
SRC=0219 && COMPERR

# user type initializers must match their fields
SRC=0220 && COMPERR

# a missing initializer expression after '=' is rejected
SRC=0221 && COMPERR

# nested user-type array fields must match
SRC=0222 && COMPERR

# == compares indexed byte values
SRC=0223 && EXP=0 && RUN

# arrays_equal compares indexed byte ranges
SRC=0224 && EXP=0 && RUN

# unary negation of an array element passes its value to an inlined call
SRC=0225 && EXP=2 && RUN

# == compares indexed i32 values
SRC=0226 && EXP=0 && RUN

# incomplete addition is rejected
SRC=0227 && COMPERR

# a call rejects a trailing comma
SRC=0228 && COMPERR

# function calls reject a trailing comma
SRC=0229 && COMPERR

# function arguments require commas
SRC=0230 && COMPERR

# array index expressions require a closing bracket
SRC=0231 && COMPERR

# a string cannot exceed the size of its data field
SRC=0232 && COMPERR

# a data array initializer is complete without '{}', a value after it is
# unexpected
SRC=0233 && COMPERR

# user-type array initializers cannot exceed their size
SRC=0234 && COMPERR

# user-type fields require structured initializers
SRC=0235 && COMPERR

# == compares indexed i16 values
SRC=0236 && EXP=0 && RUN

# arrays_equal compares i32 array values
SRC=0237 && EXP=0 && RUN

# distinct user types cannot be passed to a function
SRC=0238 && COMPERR

# unary operations are forbidden on arrays_equal
SRC=0239 && COMPERR

# a whole array is not compared with a number
SRC=0240 && COMPERR

# arrays_equal requires parentheses
SRC=0241 && COMPERR

# arrays_equal requires a closing parenthesis
SRC=0242 && COMPERR

# fixed-size arrays accept empty initializers
SRC=0243 && EXP=0 && RUN

# inferred empty array is rejected
SRC=0244 && COMPERR

# fixed-size array may use an empty initializer
SRC=0245 && EXP=0 && RUN

# fixed-size array assignment may use an empty initializer
SRC=0246 && EXP=0 && RUN

# '{}' is not an array argument
SRC=0247 && COMPERR

# function shift by a parameter expression
SRC=0248 && EXP=0 && RUN

# missing initializer delimiter is rejected
SRC=0249 && COMPERR

# signed sixteen-bit division
SRC=0250 && EXP=0 && RUN

# signed eight-bit division
SRC=0251 && EXP=0 && RUN

# string escape decoding
SRC=0252 && DIFF

# hexadecimal string escape decoding
SRC=0253 && DIFF

# a unary operator on 'array_length' applies to its value
SRC=0254 && EXP=0 && RUN

# array_length requires an array
SRC=0255 && COMPERR

# a data array initializer is complete without '{}', a scalar after it is
# unexpected
SRC=0256 && COMPERR

# scalar source cannot be assigned to an array
SRC=0257 && COMPERR

# data array initializer closes each element
SRC=0258 && EXP=0 && RUN

# malformed single-statement if block inside a braced function
SRC=0259 && COMPERR

# statement requires an assignment operator
SRC=0260 && COMPERR

# data array initializer must close
SRC=0261 && COMPERR

# array_copy requires a closing parenthesis
SRC=0262 && COMPERR

# assignment applies unary negation before storing
SRC=0263 && EXP=0 && RUN

# constant-sized array declaration
SRC=0264 && EXP=0 && RUN

# negative constant array size is rejected
SRC=0265 && COMPERR

# negating a negative size produces a valid array
SRC=0266 && EXP=0 && RUN

# an array size of -1 in a field is rejected
SRC=0267 && COMPERR

# spaced unary negative constant
SRC=0268 && EXP=0 && RUN

# unusual spacing between tokens, constants, nested types and calls
SRC=0269 && EXP=0 && RUN

# arbitrary whitespace between tokens
SRC=0270 && EXP=0 && RUN

# unknown function call is rejected
SRC=0271 && COMPERR

# duplicate function definitions are rejected
SRC=0272 && COMPERR

# a write to an unknown field is rejected
SRC=0273 && COMPERR

# nested expression that takes all eight x86 scratch registers r8-r15
SRC=0274 && EXP=0 && RUN

# constant declaration requires a value
SRC=0275 && COMPERR

# negative type-level array size is rejected
SRC=0276 && COMPERR

# indexing an instance element of an array parameter
SRC=0277 && EXP=0 && RUN

# direct default-type array indexing
SRC=0278 && EXP=0 && OPTS="" RUN

# nested array and field indexing
SRC=0279 && EXP=0 && RUN

# incompatible user types cannot be passed
SRC=0280 && COMPERR

# function returns a constructed value
SRC=0281 && EXP=0 && RUN

# function transforms a returned value
SRC=0282 && EXP=0 && RUN

# nested returned values build a structure
SRC=0283 && EXP=0 && RUN

# function result initializes a struct field
SRC=0284 && EXP=0 && RUN

# a struct result computed from a struct parameter assigned to a variable
SRC=0285 && EXP=0 && RUN

# indexed struct field receives a function result
SRC=0286 && EXP=0 && RUN

# void function results cannot be negated
SRC=0287 && COMPERR

# narrowing conversion preserves the low byte
SRC=0288 && EXP=0 && RUN

# partial array and instance initializers zero-fill the rest
SRC=0289 && EXP=0 && RUN

# boolean values can be copied
SRC=0290 && EXP=0 && RUN

# dotted field used as an array index
SRC=0291 && EXP=0 && RUN

# indexed field passed by reference
SRC=0292 && EXP=0 && RUN

# indexing a non-array field must fail
SRC=0293 && COMPERR

# valid lower array boundary
SRC=0294 && EXP=0 && RUN

# valid upper array boundary
SRC=0295 && EXP=0 && RUN

# dynamic upper-bound failure
SRC=0296 && EXP=255 && RUN_ERR

# dynamic lower-bound read failure
SRC=0297 && EXP=255 && RUN_ERR

# constant outer nested index out of bounds is rejected at compile
SRC=0298 && COMPERR

# constant inner nested index out of bounds is rejected at compile
SRC=0299 && COMPERR

# an index that a sum moves past the end panics
SRC=0300 && EXP=255 && RUN_ERR

# lower-bound check without upper check
SRC=0301 && EXP=255 && OPTS="--vars=0x10000 --checks=lower,line" RUN_ERR

# upper-bound check without lower check
SRC=0302 && EXP=255 && OPTS="--vars=0x10000 --checks=upper,line" RUN_ERR

# panic line from a multiline index
SRC=0303 && EXP=255 && RUN_ERR

# parenthesized in-range index
SRC=0304 && EXP=0 && RUN

# an index that a difference moves below 0 panics
SRC=0305 && EXP=255 && RUN_ERR

# the largest 64-bit index panics, x86_64 only: the default type of rv32i
# cannot hold it
if [[ $MACHINE == x86_64 ]]; then SRC=0306 && EXP=255 && RUN_ERR; fi

# out-of-range index returned by a function
SRC=0307 && EXP=255 && RUN_ERR

# valid boundary of a one-element array
SRC=0308 && EXP=0 && RUN

# one-element lower failure without line output
SRC=0309 && EXP=255 && OPTS="--vars=0x10000 --checks=lower" RUN_ERR

# one-element upper failure without line output
SRC=0310 && EXP=255 && OPTS="--vars=0x10000 --checks=upper" RUN_ERR

# signed eight-bit index remains negative
SRC=0311 && EXP=255 && OPTS="--vars=0x10000 --checks=lower,line" RUN_ERR

# signed sixteen-bit index remains negative
SRC=0312 && EXP=255 && OPTS="--vars=0x10000 --checks=lower,line" RUN_ERR

# signed thirty-two-bit index remains negative
SRC=0313 && EXP=255 && OPTS="--vars=0x10000 --checks=lower,line" RUN_ERR

# signed default-type index remains negative
SRC=0314 && EXP=255 && RUN_ERR

# constant index past the end of an array argument is rejected at compile
SRC=0315 && COMPERR

# element access checks a computed index
SRC=0316 && EXP=255 && RUN_ERR

# negative constant index into an array argument is rejected at compile
SRC=0317 && COMPERR

# valid upper boundary through an array parameter
SRC=0318 && EXP=0 && RUN

# combined bounds checks without line output
SRC=0319 && EXP=255 && OPTS="--vars=0x10000 --checks=upper,lower" RUN_ERR

# unary negative constant index is rejected at compile
SRC=0320 && COMPERR

# computed inner index in a nested array
SRC=0321 && EXP=255 && RUN_ERR

# valid upper boundary through a computed index
SRC=0322 && EXP=0 && RUN

# valid default-type element scaling
SRC=0323 && EXP=0 && RUN

# valid index returned by a function
SRC=0324 && EXP=0 && RUN

# a zero-length array is rejected at its size, so it has no index zero
SRC=0325 && COMPERR

# valid two-byte element scaling
SRC=0326 && EXP=0 && RUN

# valid four-byte element scaling
SRC=0327 && EXP=0 && RUN

# minimum signed narrow index must remain negative
SRC=0328 && EXP=255 && OPTS="--vars=0x10000 --checks=lower,line" RUN_ERR

# bounds checking must resolve an index from a field
SRC=0329 && EXP=255 && RUN_ERR

# computed index must respect array-parameter bounds
SRC=0330 && EXP=255 && RUN_ERR

# an empty array cannot be declared, so its element cannot be accessed
SRC=0331 && COMPERR

# explicit zero-sized variable arrays are invalid
SRC=0332 && COMPERR

# explicit zero-sized data arrays are invalid
SRC=0333 && COMPERR

# a sized dat array without an initializer is zeroed
SRC=0334 && EXP=0 && RUN

# assign an empty string to a sized array variable
SRC=0335 && EXP=0 && RUN

# empty string is invalid without an explicit array size
SRC=0336 && COMPERR

# boolean result cannot be assigned to an integer variable
SRC=0337 && COMPERR

# boolean not applied to arrays_equal
SRC=0338 && EXP=0 && RUN

# boolean values cannot be arithmetic operands
SRC=0339 && COMPERR

# boolean arrays_equal result used in non-boolean arithmetic argument
SRC=0340 && COMPERR

# missing field initializer delimiter is rejected
SRC=0341 && COMPERR

# user types with identical fields are still incompatible
SRC=0342 && COMPERR

# array initializer element types must match
SRC=0343 && COMPERR

# scalar values cannot initialize array fields
SRC=0344 && COMPERR

# a method call on a name that is not defined is rejected
SRC=0345 && COMPERR

# array_copy handles a byte remainder
SRC=0346 && EXP=0 && RUN

# unknown field after array indexing is rejected
SRC=0347 && COMPERR

# empty brace data arrays require a size
SRC=0348 && COMPERR

# too many data array elements are rejected before parsing the next element
SRC=0349 && COMPERR

# arrays_equal writes its result to a memory field
SRC=0350 && EXP=0 && RUN

# mixed width values and indexed addressing
SRC=0351 && EXP=0 && RUN

# too many elements in a user type array
SRC=0352 && COMPERR

# truncate a qword to byte word and dword
if [[ $MACHINE == x86_64 ]]; then SRC=0353 && EXP=0 && RUN; fi

# empty arithmetic parentheses
SRC=0354 && COMPERR

# nested empty arithmetic parentheses
SRC=0355 && COMPERR

# constants shadow across nested blocks
SRC=0356 && EXP=0 && RUN

# duplicate constants in one block are rejected
SRC=0357 && COMPERR

# global variable shadowing in a nested block
SRC=0358 && EXP=0 && RUN

# a 'dat' between global variables
SRC=0359 && EXP=6 && RUN

# 'foo' loop over a data array with 'continue', 'break' and nesting
SRC=0360 && EXP=0 && RUN

# foo over an array of user types
SRC=0361 && EXP=0 && RUN

# foo over a user type with an array field
SRC=0362 && EXP=0 && RUN

# foo over a holder with an array of user types
SRC=0363 && EXP=0 && RUN

# foo over an indexed array of user types
SRC=0364 && EXP=0 && RUN

# foo over an array field of an indexed holder argument
SRC=0365 && EXP=0 && RUN

# foo over an array field of an indexed holder array argument
SRC=0366 && EXP=0 && RUN

# foo over a points array in an indexed holder
SRC=0367 && EXP=0 && RUN

# 'foo' over a name that is not an array is rejected
SRC=0368 && COMPERR

# 'foo' without an array is rejected
SRC=0369 && COMPERR

# foo loop variable passed to a mutating function
SRC=0370 && EXP=0 && RUN

# foo loop variable indexes its data field
SRC=0371 && EXP=0 && RUN

# foo passes a user type field to a mutating function
SRC=0372 && EXP=0 && RUN

# foo indexes an array of user types in a user-type field
SRC=0373 && EXP=0 && RUN

# increment indexes an array member of its user-type argument
SRC=0374 && EXP=0 && RUN

# foo and increment both index through nested user types
SRC=0375 && EXP=0 && RUN

# variable array initialization for built-in and user types
SRC=0376 && EXP=0 && RUN

# aggregate assignment with an array field
SRC=0377 && EXP=0 && RUN

# array variable assignment
SRC=0378 && EXP=0 && RUN

# local array initializes an array of types with array fields
SRC=0379 && EXP=0 && RUN

# struct literal built from structs and a comparison, plus a call
SRC=0380 && EXP=0 && RUN

# fields of array elements of structs as 'mut' arguments and call results
SRC=0381 && EXP=0 && RUN

# fields of elements at run-time indexes copied, swapped and set by calls
SRC=0382 && EXP=0 && RUN

# a call result of each width compared with 0 uses a register of its width
SRC=0383 && EXP=0 && RUN

# function results of struct type set by field and by literal
SRC=0384 && EXP=0 && RUN

# complement of an array element result kept in a temporary
SRC=0385 && EXP=0 && RUN

# == compares indexed default-type values (true and false paths)
SRC=0386 && EXP=0 && RUN

# integers and their unary '~' compared with 0 across scalar widths
SRC=0387 && EXP=0 && RUN

# 'arr[ix]' with a call that increments 'ix' is the element before the call
SRC=0388 && EXP=0 && RUN

# the same with variables as the destination and the 'mut' argument
SRC=0389 && EXP=0 && RUN

# user-type results and arguments that are elements at run-time indexes
SRC=0390 && EXP=0 && RUN

# 'mut' arguments 'a[i]' keep their element when the body changes 'i'
SRC=0391 && EXP=0 && RUN

# the same with user-type elements, 16 B on x86_64, more than an index scale
SRC=0392 && EXP=0 && RUN

# a 'mut' struct element: its fields set while the body changes its index
SRC=0393 && EXP=0 && RUN

# a struct result stored in a 'mut' element whose index the body changes
SRC=0394 && EXP=0 && RUN

# 'array_copy' with a run-time count between whole arrays, not elements: the
# count is checked against the arrays, the elements past it are not copied
SRC=0395 && EXP=0 && RUN

# a value literal assigned to an element at a run-time index, its nested
# literal assigned in place to the field of a user type
SRC=0396 && EXP=0 && RUN

# a value literal assigned to an element at a run-time index names an array
# for the array field of the element, the array is copied into the field
SRC=0397 && EXP=0 && RUN

# a 'mut' parameter bound to a field of a field writes into the variable
SRC=0398 && EXP=0 && RUN

# the same with a field of an element at run-time indexes
SRC=0399 && EXP=0 && RUN

# register names are ordinary identifiers on every target
SRC=0400 && EXP=0 && RUN

# signed byte multiplication: wide results expose missing sign extension
SRC=0401 && EXP=0 && RUN

# non-inline reference arguments: narrow writes, globals and inline forwarding
SRC=0402 && EXP=0 && RUN

# non-inline return destinations: nested calls, pointer forwarding and early
# returns
SRC=0403 && EXP=0 && RUN

# non-inline print_num: repeated calls, local arrays and inline syscall
# helpers
SRC=0404 && DIFF

# non-inline recursion: factorial results and caller-local preservation
SRC=0405 && EXP=0 && RUN

# --checks=frame: the same recursion fits the variables, the check passes
SRC=0405 && EXP=0 && OPTS="--vars=0x40000 --checks=frame" RUN

# --checks=frame: the same recursion past 64 B of variables panics
SRC=0405 && EXP=254 && OPTS="--vars=0x40 --checks=frame" RUN_ERR

# non-inline user types: nested fields, reference mutation, copies and returns
SRC=0406 && EXP=0 && RUN

# --checks=frame: the same calls fit the variables, the check passes
SRC=0406 && EXP=0 && OPTS="--vars=0x40000 --checks=frame" RUN

# non-inline return value cannot be discarded
SRC=0407 && COMPERR

# non-inline void call cannot supply a value
SRC=0408 && COMPERR

# unary operator on a non-inline call is applied to its result
SRC=0409 && EXP=2 && RUN

# a non-inline result is written to an element of an array literal
SRC=0410 && EXP=0 && RUN

# non-inline result wider than its destination is rejected
SRC=0411 && COMPERR

# non-inline argument can be a computed expression
SRC=0412 && EXP=2 && RUN

# non-inline argument can have unary operators
SRC=0413 && EXP=4 && RUN

# non-inline argument can be a constant
SRC=0414 && EXP=7 && RUN

# a whole array is passed to a non-inline array parameter
SRC=0415 && EXP=0 && RUN

# non-inline argument must have the declared parameter type
SRC=0416 && COMPERR

# an element cannot be passed to a non-inline array parameter
SRC=0417 && COMPERR

# builtin exit with a constant status
SRC=0418 && EXP=42 && RUN

# copy an i32 scalar and exit with the copied value
SRC=0419 && EXP=42 && RUN

# write and read an indexed field in a 12-byte instance
SRC=0420 && EXP=42 && RUN

# reject redefinition of the reserved exit builtin
SRC=0421 && COMPERR

# portable read/write with byte counts, errors, and discarded results
SRC=0422 && DIFFINP

# read requires a descriptor and an array
SRC=0423 && COMPERR

# write requires an array, not an address
SRC=0424 && COMPERR

# foo over 8196-byte instances, beyond the RV32I addi immediate range
SRC=0425 && EXP=0 && RUN

# non-inline recursion, references, aggregate returns and large local frames
SRC=0426 && EXP=0 && RUN

# --checks=frame: the same calls fit the variables, the check passes
SRC=0426 && EXP=0 && OPTS="--vars=0x40000 --checks=upper,lower,line,frame" RUN

# --checks=frame: the same calls past 4128 B of variables panic
SRC=0426 && EXP=254 && OPTS="--vars=0x1020 --checks=frame" RUN_ERR

# arrays with omitted element type use the target's default integer type
SRC=0427 && EXP=0 && RUN

# name-first return declarations with default, explicit and aggregate types
SRC=0428 && EXP=0 && RUN

# an 'or' of two grouped 'and' conditions takes the first group, also read by
# 'CLI_JUMP_OPTIMIZATIONS' of 'test-cli.sh' (its labels name the lines)
SRC=0429 && EXP=0 && RUN

# 'arrays_equal' and its negation passed as a 'bool' argument; the source
# says what the listing should show, which no expected file pins
SRC=0430 && EXP=0 && RUN

# 'arrays_equal' and its negation assigned to a 'bool' variable; the source
# says what the listing should show, which no expected file pins
SRC=0431 && EXP=0 && RUN

# inline function bodies require braces even for one statement
SRC=0432 && COMPERR

# non-inline function bodies require braces across newlines too
SRC=0433 && COMPERR

# a function cannot omit its body at end of input
SRC=0434 && COMPERR

# braced functions retain single-statement if and loop bodies
SRC=0435 && EXP=0 && RUN

# colonless declarations retain default types, arrays and adjacent statements
SRC=0436 && EXP=0 && RUN

# colon syntax is no longer accepted for parameters
SRC=0437 && COMPERR

# colon syntax is no longer accepted for variables
SRC=0438 && COMPERR

# colon syntax is no longer accepted for fields
SRC=0439 && COMPERR

# colon syntax is no longer accepted for function results
SRC=0440 && COMPERR

# colon syntax is no longer accepted for data
SRC=0441 && COMPERR

# arrays follow names, with optional element types
SRC=0442 && EXP=0 && RUN

# a type between the name of a 'dat' and its '=' is rejected, the initializer
# gives the type
SRC=0443 && COMPERR

# a type after the variable name is rejected, the initializer gives the type
SRC=0444 && COMPERR

# array brackets follow the field element type
SRC=0445 && COMPERR

# array brackets follow the parameter element type
SRC=0446 && COMPERR

# omitting identical memory copies preserves subsequent operations
SRC=0447 && EXP=0 && RUN

# structured address scales include non-powers of two and values above 255
SRC=0448 && EXP=0 && RUN

# constant last elements after non-constant elements decide the list only when
# they short-circuit it
SRC=0449 && EXP=0 && RUN

# constant nested lists as last elements branch to the enclosing true target
SRC=0450 && EXP=0 && RUN

# negated constants are expressions
SRC=0451 && EXP=0 && RUN

# an 'else' assignment does not cover an 'if' branch that skips the result
SRC=0452 && COMPERR

# a conditional return skips the result assignment
SRC=0453 && COMPERR

# a conditional break skips the result assignment
SRC=0454 && COMPERR

# the result is read inside an 'if' branch before it is set
SRC=0455 && COMPERR

# the result is read inside a loop before it is set
SRC=0456 && COMPERR

# results set on every path stay accepted, including early returns and loops
SRC=0457 && EXP=0 && RUN

# 64-bit constants outside the sign-extended 32-bit immediate range
if [[ $MACHINE == x86_64 ]]; then SRC=0458 && EXP=0 && RUN; fi

# a field of the variable is read in its own initializer
SRC=0459 && COMPERR

# the variable is copied from itself in its own initializer
SRC=0460 && COMPERR

# the variable is passed to the function that initializes it
SRC=0461 && COMPERR

# the variable is read in an index of its own initializer
SRC=0462 && COMPERR

# a field of the result is read before the result is set
SRC=0463 && COMPERR

# assigning one field does not set the whole result
SRC=0464 && COMPERR

# nested result fields set one at a time and read after they are set
SRC=0465 && EXP=0 && RUN

# a field set in only one branch is not set after the 'if'
SRC=0466 && COMPERR

# fields set on every path through 'if', 'else' and early returns
SRC=0467 && EXP=0 && RUN

# constant indexes set every element of an array field
SRC=0468 && EXP=0 && RUN

# a constant index sets only its element
SRC=0469 && COMPERR

# a runtime index does not prove which element is set
SRC=0470 && COMPERR

# a field of the result is read before it is set
SRC=0471 && COMPERR

# a return inside 'foo' skips the result assignment
SRC=0472 && COMPERR

# a result that may share storage with an argument is rejected: written
# before the argument is read it would change the argument, also with
# --checks=noub
SRC=0473 && OPTS="--checks=noub" COMPERR

# the destination is read by a later element of its own expression
SRC=0474 && EXP=0 && RUN

# an instance value reads the destination it assigns
SRC=0475 && COMPERR

# a boolean list reads the destination it assigns
SRC=0476 && EXP=0 && RUN

# a runtime index may already have written the element an instance value reads
SRC=0477 && COMPERR

# a narrower operand widens to the destination size in arithmetic
SRC=0478 && EXP=0 && RUN

# a comparison may not truncate a wider right-hand side
SRC=0479 && COMPERR

# a comparison may not truncate a constant
SRC=0480 && COMPERR

# an inline argument must have the declared parameter type
SRC=0481 && COMPERR

# 'i8(...)' 'i16(...)' 'i32(...)' narrow on purpose and the store truncates
SRC=0482 && EXP=0 && RUN

# narrowing a variable must be stated with the builtin
SRC=0483 && COMPERR

# a constant outside the signed range must be stated with the builtin
SRC=0484 && COMPERR

# an inlined narrower result is made in a register of its type and widens
# into the destination
SRC=0485 && EXP=0 && RUN

# an instance literal assigns every element of an array-of-instances field
SRC=0486 && EXP=0 && RUN

# an array literal may not have more elements than the array
SRC=0487 && COMPERR

# an array field literal may not have more elements than the field
SRC=0488 && COMPERR

# an instance argument can be a temporary such as a literal
SRC=0489 && EXP=3 && RUN

# an instance argument can be a temporary such as a call result
SRC=0490 && EXP=3 && RUN

# a named constant argument is the caller's constant even when the callee
# declares a constant with the same name
SRC=0491 && EXP=0 && RUN

# constant arguments with unary operators are folded before aliasing
SRC=0492 && EXP=0 && RUN

# function names do not clash with registers, assembler keywords or internal
# labels
SRC=0493 && EXP=0 && RUN

# inline call labels are unique for any function name
SRC=0494 && EXP=0 && RUN

# constant argument must fit the parameter type
SRC=0495 && COMPERR

# constant argument with unary operators must fit the parameter type
SRC=0496 && COMPERR

# folding negation of the minimum constant wraps like the run-time negation
if [[ $MACHINE == x86_64 ]]; then SRC=0497 && EXP=0 && RUN; fi

# a negated variable argument must fit the parameter type
SRC=0498 && COMPERR

# a loop without 'break' is left only by 'return', so the result is set
SRC=0499 && EXP=0 && RUN

# a non-inline result can be an operand in an expression
SRC=0500 && EXP=2 && RUN

# 'read' and 'write' take an array, an optional element count and an optional
# start element, like 'pread'/'pwrite'
SRC=0501 && DIFFINP

# a run-time element count beyond the array panics
SRC=0502 && EXP=255 && RUN_ERR

# the start element plus the count must stay within the array
SRC=0503 && EXP=255 && RUN_ERR

# a negative run-time count of 'write' after a run-time start panics, also
# when the end of the range, start plus count, is inside the array
SRC=7860 && EXP=255 && RUN_ERR

# an element is not an array, the parameter would see the whole array's length
SRC=0504 && COMPERR

# the start is the 4th argument, not an element
SRC=0505 && COMPERR

# without a count the whole array is transferred, an instance array field too
SRC=0506 && DIFFINP

# a range may end exactly at the array end, an empty range may start there
SRC=0507 && DIFFINP

# a start past the array end panics
SRC=0508 && EXP=255 && RUN_ERR

# a negative start panics
SRC=0509 && EXP=255 && RUN_ERR

# a negative count with a start panics
SRC=0510 && EXP=255 && RUN_ERR

# a negative 'array_copy' count with start elements panics
SRC=0511 && EXP=255 && RUN_ERR

# a negative 'arrays_equal' count with start elements panics
SRC=0512 && EXP=255 && RUN_ERR

# constant multiplication with shifts and adds or subtracts matches the
# runtime multiply for many constants, operands and widths
SRC=0513 && EXP=0 && RUN

# an inline result may share storage with an argument
SRC=0514 && COMPERR

# an instance result may share storage with another element
SRC=0515 && COMPERR

# a non-inline result may share storage with an argument
SRC=0516 && COMPERR

# two by-reference arguments may share storage when one is 'mut'
SRC=0517 && COMPERR

# a global passed as 'mut' to an inlined function that also names it
SRC=0518 && COMPERR

# a global passed to a non-inline function that also names it
SRC=0519 && COMPERR

# calls whose references cannot share storage are accepted
SRC=0520 && EXP=0 && RUN

# comments inside arithmetic expressions and call arguments
SRC=0521 && EXP=0 && RUN

# comments inside initializers, type definitions and parameter lists
SRC=0522 && EXP=0 && RUN

# comments in single statement blocks and boolean expressions
SRC=0523 && EXP=0 && RUN

# a '#' inside a string is not a comment and a comment needs no space
SRC=0524 && DIFF

# a comment at the end of the file without a final newline
SRC=0525 && EXP=0 && RUN

# nested expressions deeper than the nine x86 scratch registers that no instruction needs
SRC=0526 && EXP=0 && RUN

# x86: division needs 'rax' while it holds a last resort scratch value
if [[ $MACHINE == x86_64 ]]; then SRC=0527 && COMPERR; fi

# x86: a variable shift needs 'rcx' while it holds a last resort scratch value,
# the other version of the code compiles
if [[ $MACHINE == x86_64 ]]; then SRC=0528 && EXP=119 && RUN; fi

# x86: a nested expression deeper than all fourteen scratch registers
if [[ $MACHINE == x86_64 ]]; then SRC=0529 && COMPERR; fi

# natural alignment: words at multiples of 4 and half words at even offsets,
# padding between and after fields is zero so instances compare byte by byte
SRC=0530 && EXP=0 && RUN

# character literals are constants with the value of their byte
SRC=0531 && DIFF

# character literal without a character
SRC=0532 && COMPERR

# character literal with more than one character
SRC=0533 && COMPERR

# character literal with an unsupported escape
SRC=0534 && COMPERR

# character literal without the closing quote
SRC=0535 && COMPERR

# strings initialize and assign 'i8' arrays: the bytes are stored or copied
# from read-only data and the rest of the array is zeroed
SRC=0536 && DIFF

# a string longer than the destination array
SRC=0537 && COMPERR

# only 'i8' arrays take strings
SRC=0538 && COMPERR

# a string is not an argument, it would refer to read-only data
SRC=0539 && COMPERR

# an unsized parameter has the size of the argument, which is too small
SRC=0540 && COMPERR

# an empty string cannot give a 'var' array its size
SRC=0541 && COMPERR

# a '{...}' initializer of an unsized parameter uses the argument size: the
# unlisted elements of the argument are zeroed
SRC=0542 && EXP=0 && RUN

# a '{...}' initializer of an unsized parameter cannot have more elements than
# the argument
SRC=0543 && COMPERR

# short strings are stored with immediates when that takes no more code than
# copying from read-only data, the constants are word aligned; x86_64 stores
# all of these with immediates
SRC=0544 && DIFF
SRC=0544 && LISTING stores

# string with an unsupported escape
SRC=0545 && COMPERR

# constant '{...}' elements are stored as packed bytes and 'array_copy' with a
# constant count copies like an assignment
SRC=0546 && EXP=0 && RUN

# a constant 'array_copy' count past the end of the array panics
SRC=0547 && EXP=255 && RUN_ERR

# methods: 'func list.add(x)' is called as 'lst.add(x)' with 'lst' as the
# implicit first parameter 'self'
SRC=0548 && EXP=0 && RUN

# method on a type that does not exist
SRC=0549 && COMPERR

# methods on built-in types are not supported
SRC=0550 && COMPERR

# a method may share its name with a field: 'p.x(3)' calls the method and
# 'p.x' is the field, also when a variable is named like its type
SRC=0551 && EXP=0 && RUN

# the receiver of a method cannot be a whole array
SRC=0552 && COMPERR

# a method name must be followed by the arguments
SRC=0553 && COMPERR

# arguments of a method are numbered without the receiver
SRC=0554 && COMPERR

# the receiver is a reference like the other arguments
SRC=0555 && COMPERR

# 'self' is the implicit first parameter of a method
SRC=0556 && COMPERR

# trailing whitespace ends at a newline: operators, brackets and parentheses
# may still start the next line
SRC=0557 && EXP=0 && RUN

# an instance literal field narrows only with 'i8(...)' etc, also for a plain
# identifier that is copied directly
SRC=0558 && COMPERR

# data initializers at the limits of their signed types are stored as written
SRC=0559 && EXP=0 && RUN

# an array data element outside the signed range of its type is rejected
SRC=0560 && COMPERR

# an instance data field is checked after its unary operations
SRC=0561 && COMPERR

# a scalar data value converted to its type wraps like the conversion in a
# 'var': 2147483648 is -2147483648 as an 'i32'
SRC=0562 && EXP=0 && RUN

# rv32i: constant multiplication by shifts and adds, e.g. the element size of
# an array index, keeps the original value until the last add or sub; x86_64
# multiplies with 'imul'
SRC=0563 && EXP=0 && RUN

# an instance copied from an indexed array element copies one element and leaves
# the bytes after the destination untouched
SRC=0564 && EXP=0 && RUN

# an instance array field copied from an array of another size
SRC=0565 && COMPERR

# an instance copied from a whole array
SRC=0566 && COMPERR

# an instance array field copied from a single instance
SRC=0567 && COMPERR

# an array copied from an indexed array element
SRC=0568 && COMPERR

# 'array_length' of an indexed element
SRC=0569 && COMPERR

# a whole array read as a scalar is not its first element
SRC=0570 && COMPERR

# a field of an array is reached through an indexed element
SRC=0571 && COMPERR

# a whole array passed to a scalar parameter
SRC=0572 && COMPERR

# '==' of a whole array and an element
SRC=0573 && COMPERR

# a parameter bound to an array element reads the element
SRC=0574 && EXP=0 && RUN

# a trailing comma after the last field of a type
SRC=0575 && EXP=0 && RUN

# a trailing comma is followed by '}', not another comma
SRC=0576 && COMPERR

# rv32i bulk loops use words when the addresses prove more alignment than the
# type; tails and unaligned addresses keep smaller accesses
SRC=0577 && EXP=0 && RUN
if [[ $MACHINE != x86_64 ]]; then SRC=0577 && LISTING widths; fi

# rv32i unrolled zero, copy and constant stores at an address inside a word
# take a byte and a halfword up to the word boundary, then words and a tail; a
# copy between different positions within a word keeps smaller accesses
SRC=0578 && EXP=0 && RUN

# rv32i zero, copy and compare loops at an address inside a word take a byte
# and a halfword head up to the loop width when every address is the same
# distance from it; a run-time count may end within the head
SRC=0579 && EXP=0 && RUN
if [[ $MACHINE != x86_64 ]]; then SRC=0579 && LISTING widths; fi

# constant elements of an arithmetic list fold at compile at the width of the
# destination and give the same values as the run-time computation; the
# instructions of the lines marked '# folds' are pinned
SRC=0580 && EXP=0 && RUN
SRC=0580 && LISTING folds

# a comparison may not truncate a folded constant
SRC=0581 && COMPERR

# a constant index in range is an offset known at compile, no index register
# is computed at run time; the instructions of the lines marked '# folds' are
# pinned
SRC=0582 && EXP=0 && RUN
SRC=0582 && LISTING folds

# a constant range start past the end is rejected at compile
SRC=0583 && COMPERR

# a constant left side of a comparison may not truncate either
SRC=0584 && COMPERR

# '==' of a known size compares the qwords, then the remaining dword, word
# and byte; a difference in any byte of any part makes it false
SRC=0585 && EXP=0 && RUN
if [[ $MACHINE == x86_64 ]]; then SRC=0585 && LISTING compares; fi

# constructors: 'func point.at(x, y) self' builds a 'point' in 'self' and is
# called as 'point.at(1, 2)'
SRC=0586 && EXP=0 && RUN

# a constructor that leaves a field of 'self' unset is rejected
SRC=0587 && COMPERR

# reading a field of 'self' before it is assigned is rejected
SRC=0588 && COMPERR

# calling a constructor on a value instead of the type is rejected
SRC=0589 && COMPERR

# calling a method on the type instead of on a value is rejected
SRC=0590 && COMPERR

# a result named 'self' in a function that is not a constructor is rejected
SRC=0591 && COMPERR

# a constructor result with a written type is rejected
SRC=0592 && COMPERR

# a variable named 'self' is rejected
SRC=0593 && COMPERR

# calling a constructor that the type does not have is rejected
SRC=0594 && COMPERR

# discarding the value built by a constructor is rejected
SRC=0595 && COMPERR

# an untyped variable has the type of its initializer: a comparison or a
# 'bool' operand is a 'bool', a single operand has its own type, the first
# operand decides the type of several operands, a constant has the default
# type; the type on the lines marked '# is TYPE' is checked, 'default' is the
# default type of the target
SRC=0596 && EXP=0 && RUN
SRC=0596 && LISTING types

# a typed instance literal must name the type of the destination
SRC=0597 && COMPERR

# an untyped variable cannot take its type from '{...}', e.g. 'point{1, 2}'
# names it
SRC=0598 && COMPERR

# an array literal must name the element type of the destination
SRC=0599 && COMPERR

# a literal assigned to an array names no type, the destination gives it
SRC=0600 && COMPERR

# an array literal without elements and without a size has no size
SRC=0601 && COMPERR

# an array literal with a size holds at most that many elements
SRC=0602 && COMPERR

# a type after the variable name is rejected, the initializer gives the type,
# e.g. 'var x = i32(0)'
SRC=0603 && COMPERR

# an array size after the variable name is rejected, an array literal gives
# the element type and size, e.g. 'var a = i8[4]'
SRC=0604 && COMPERR

# an unsized array parameter has no size for a copy in a new variable
SRC=0605 && COMPERR

# calling a method that does not exist reports the method, not a missing field
SRC=0606 && COMPERR

# data declarations take the type and size from the initializer like 'var'
SRC=0607 && EXP=0 && RUN

# a type after the data name is rejected, the initializer gives the type, e.g.
# 'dat x = i32(0)'
SRC=0608 && COMPERR

# an array size after the data name is rejected, an array literal gives the
# element type and size, e.g. 'dat a = i8[4]{}'
SRC=0609 && COMPERR

# a data conversion needs its closing parenthesis
SRC=0610 && COMPERR

# 'true' and 'false' are of type 'bool' and cannot be arithmetic operands
SRC=0611 && COMPERR

# an array literal without a type name has the default type which must match
# the destination
SRC=0612 && COMPERR

# a missing first argument of a user type is reported as missing rather than
# as a malformed instance value
SRC=0613 && COMPERR

# a call without a result inside a function with a result is a statement, not
# an assignment to the caller's destination
SRC=0614 && EXP=13 && RUN

# a call whose result is discarded is rejected, also inside a function with
# a result
SRC=0615 && COMPERR

# foo with a count visits the first 'count' elements
SRC=0616 && EXP=0 && RUN

# foo count larger than the array fails the upper bound check
SRC=0617 && EXP=255 && RUN_ERR

# the bounds check of a run-time 'foo' count on a line of its own names the
# line of the count
SRC=6501 && EXP=255 && OPTS="--checks=upper,line" RUN_ERR

# negative foo count fails the lower bound check
SRC=0618 && EXP=255 && RUN_ERR

# the foo counter 'i' is read-only
SRC=0619 && COMPERR

# the foo counter 'i' is read-only also through a parameter
SRC=0620 && COMPERR

# data instance initializer requires the type name
SRC=0621 && COMPERR

# data built-in field initialized with braces
SRC=0622 && COMPERR

# data array initializer with a trailing comma
SRC=0623 && EXP=10 && RUN

# a backslash at the end of a line continues the string on the next line,
# leading whitespace of the next line is part of the string
SRC=0624 && EXP=0 && RUN

# arguments sharing storage are allowed when both parameters are not 'mut',
# for inline and non-inline functions
SRC=0625 && EXP=0 && RUN

# a parameter without 'mut' cannot be assigned
SRC=0626 && COMPERR

# a field of a parameter without 'mut' cannot be assigned
SRC=0627 && COMPERR

# 'array_copy' cannot copy into an array parameter without 'mut'
SRC=0628 && COMPERR

# 'read' cannot fill an array parameter without 'mut'
SRC=0629 && COMPERR

# the element of 'foo' over an array parameter without 'mut' cannot be
# assigned
SRC=0630 && COMPERR

# a parameter without 'mut' cannot be written through an inline callee
SRC=0631 && COMPERR

# a parameter without 'mut' cannot be passed to a 'mut' non-inline parameter
SRC=0632 && COMPERR

# a 'mut' parameter still conflicts with a read-only one
SRC=0633 && COMPERR

# a parameter without 'mut' may not share storage with the result
SRC=0634 && COMPERR

# 'mut' goes after the parameter name
SRC=0635 && COMPERR

# 'let' with a non-constant initializer is a 'var' that cannot be assigned
# after its initializer
SRC=0636 && EXP=0 && RUN

# a 'let' variable cannot be assigned
SRC=0637 && COMPERR

# a field of a 'let' variable cannot be assigned
SRC=0638 && COMPERR

# an element of a 'let' array cannot be assigned
SRC=0639 && COMPERR

# 'array_copy' cannot copy into a 'let' array
SRC=0640 && COMPERR

# 'read' cannot fill a 'let' array
SRC=0641 && COMPERR

# a 'let' variable cannot be passed to a 'mut' non-inline parameter
SRC=0642 && COMPERR

# a 'let' variable cannot be written through an inline callee
SRC=0643 && COMPERR

# a 'let' needs an initializer
SRC=0644 && COMPERR

# a file level 'let' variable cannot be assigned in a function
SRC=0645 && COMPERR

# a 'let' variable cannot be assigned in a function that is never called
SRC=0646 && COMPERR

# a parameter without 'mut' cannot be assigned in a function that is never
# called
SRC=0647 && COMPERR

# a method that writes its receiver cannot be called on a read-only argument,
# also in a function inlined into another
SRC=0648 && COMPERR

# a read-only argument passed to a function that writes it is rejected at the
# call, also inside a function that is never called
SRC=0649 && COMPERR

# a read-only array is not passed on to the 'mut' parameter of the function
# that writes it through the element 'e' of 'foo', rejected at the call
SRC=0650 && COMPERR

# a read-only array is not passed on to the 'mut' parameter of the function
# that reads into it, rejected at the call
SRC=0651 && COMPERR

# a read-only array is not passed on to the 'mut' parameter of the function
# that copies into it, rejected at the call
SRC=0652 && COMPERR

# 'array_copy' cannot copy into a read-only array parameter, also in a
# function that is never called
SRC=0653 && COMPERR

# 'read' cannot fill a read-only array parameter, also in a function that is
# never called
SRC=0654 && COMPERR

# a method without 'mut' cannot write 'self'
SRC=0655 && COMPERR

# a method without 'mut' cannot call a 'mut' method on 'self'
SRC=0656 && COMPERR

# a constructor builds 'self' so it needs no 'mut'
SRC=0657 && COMPERR

# 'mut' marks the receiver of a method, a function has none
SRC=0658 && COMPERR

# 'mut' before the receiver type lets a method write 'self', other methods
# work on read-only receivers
SRC=0659 && EXP=0 && RUN

# '==' compares the bytes of instances: a constructor result has its padding
# zeroed whatever the storage held
SRC=0660 && EXP=0 && RUN

# an array literal with call elements writes each result at its element
SRC=0661 && EXP=0 && RUN

# 'array_length' is a constant at compile: comparisons, counts, indexes and
# arguments use its value; the instructions of the lines marked '# folds' are
# pinned
SRC=0662 && EXP=0 && RUN
SRC=0662 && LISTING folds

# comparing two variables far from the start of the frame: on rv32i both
# addresses share one 'lui' and 'add', for 8, 16 and 32-bit variables; the
# instructions of the lines marked '# folds' are pinned on rv32i
SRC=0663 && EXP=0 && RUN
if [[ $MACHINE != x86_64 ]]; then SRC=0663 && LISTING folds; fi

# a constant added to or subtracted from a run-time index goes into the
# displacement when bounds checks are off, with checks on the sum is computed
# in the index register
SRC=0664 && EXP=0 && RUN
SRC=0664 && EXP=0 && OPTS="" RUN

# dat items and variables are addressed from one base: on rv32i the base is
# 2032 B past the start of the variables, the dat items lie before them
SRC=0665 && EXP=0 && RUN

# arguments that reach different bytes of one variable can be passed together
SRC=0666 && EXP=0 && RUN

# arguments with run-time indexes into one array may share storage
SRC=0667 && COMPERR

# a read-only variable can be initialized from an array of the default type
SRC=0668 && EXP=0 && RUN

# exit takes one argument
SRC=0669 && COMPERR

# a constant must be a parsable number
SRC=0670 && COMPERR

# convert requires a closing parenthesis
SRC=0671 && COMPERR

# a narrow destination computes a converted operand at the wide width
SRC=0672 && EXP=1 && RUN

# == requires arrays of the same element type
SRC=0673 && COMPERR

# a non-inline function reads an array parameter
SRC=0674 && EXP=0 && RUN

# a method name follows the dot
SRC=0675 && COMPERR

# a block requires its closing brace
SRC=0676 && COMPERR

# a built-in element of a data definition must be a constant
SRC=0677 && COMPERR

# an array field gets its initializer after a delimiter
SRC=0678 && COMPERR

# a call requires parentheses
SRC=0679 && COMPERR

# a constructor name follows the dot
SRC=0680 && COMPERR

# a constructor call requires parentheses
SRC=0681 && COMPERR

# a constant quotient that wraps folds to the wrapped value unless the
# division check is on, then it is rejected like a constant zero divisor
SRC=0682 && EXP=7 && RUN
SRC=0682 && OPTS="--checks=division" COMPERR

# a function name has no fields
SRC=0683 && COMPERR

# read and write take 2 to 4 arguments
SRC=0684 && COMPERR

# read requires an array to fill
SRC=0685 && COMPERR

# a negative constant 'array_copy' count is rejected
SRC=0686 && COMPERR

# 'noinline' is a keyword, not a function name
SRC=0687 && COMPERR

# a field array size is required
SRC=0688 && COMPERR

# a 'let' of a string is a read-only array, not a constant operand
SRC=0689 && EXP=3 && RUN

# a let initializer starting with a symbol is not a constant
SRC=0690 && COMPERR

# read cannot fill a constant
SRC=0691 && COMPERR

# a negative count is rejected by the lower check alone
SRC=0692 && EXP=255 && OPTS="--vars=0x10000 --checks=lower" RUN_ERR

# a constant count in range is accepted with the lower check alone; 2331 has
# the count past the end
SRC=0693 && EXP=0 && OPTS="--vars=0x10000 --checks=lower" RUN_ERR

# a constant count past the end is rejected by the lower check alone
SRC=2331 && OPTS="--vars=0x10000 --checks=lower" COMPERR

# a global passed to a non-inline function that also names it shares storage
SRC=0694 && COMPERR

# a constant passed to a mut parameter cannot be written
SRC=0695 && COMPERR

# an error in a method body names the method call
SRC=0696 && COMPERR

# a constant element decides a boolean list passed to an inline function
SRC=0697 && EXP=2 && RUN

# a type name followed by an operator is not a data value
SRC=0698 && COMPERR

# a read-only argument cannot be passed to a mut parameter of a method
SRC=0699 && COMPERR

# nested indexed addresses are folded into the array copy address registers
SRC=0700 && EXP=0 && RUN

# an index ending in a multiplied or divided constant gets no displacement
SRC=0701 && EXP=5 && OPTS="" RUN

# adding the most negative value of the width stays an addition
SRC=0702 && EXP=0 && RUN

# an instance value reads the whole destination after writing a field
SRC=0703 && COMPERR

# a constant shift by a negative count is rejected, also in code that does not
# run
SRC=0704 && COMPERR

# dat is only allowed in the global scope
SRC=0705 && COMPERR

# foo is a builtin iterator and cannot name a function
SRC=0706 && COMPERR

# a variable must fit in the vars section
SRC=0707 && OPTS="--vars=0x40" COMPERR

# a statement is not allowed at the top level
SRC=0708 && COMPERR

# main is compiled where the program starts
SRC=0709 && COMPERR

# bell and backspace escapes in strings and character literals
SRC=0710 && EXP=0 && RUN

# a character literal escape has one character
SRC=0711 && COMPERR

# a hex escape in a character literal has two digits
SRC=0712 && COMPERR

# a hex escape in a string has two hex digits
SRC=0713 && COMPERR

# an instance value starts with '{'
SRC=0714 && COMPERR

# a call result wider than the destination is narrowed explicitly
SRC=0715 && COMPERR

# x86: a division needs 'rdx' while the iterator of a loop holds it
if [[ $MACHINE == x86_64 ]]; then SRC=0716 && COMPERR; fi

# x86: the count of an 'array_copy' is computed while 'rcx' is reserved
if [[ $MACHINE == x86_64 ]]; then SRC=0717 && COMPERR; fi

# a system call inside nested loops keeps the loop register 'r11' of x86
SRC=0718 && DIFF

# rv32i: 'write' needs 'a1', which is held by a loop register
if [[ $MACHINE != x86_64 ]]; then SRC=0719 && COMPERR; fi

# rv32i: nested loops hold every scratch register
if [[ $MACHINE != x86_64 ]]; then SRC=0720 && COMPERR; fi

# a constant count whose bytes would exceed the 32-bit address range is past
# the end of the array
SRC=0721 && OPTS="--vars=0x10000" COMPERR

# rv32i: 'i64' is not available, also as the element type of a 'dat'
if [[ $MACHINE != x86_64 ]]; then SRC=0722 && COMPERR; fi

# an unknown escape in a string constant
SRC=0723 && COMPERR

# rv32i: data beyond the 32-bit address range
if [[ $MACHINE == rv32i ]]; then SRC=0724 && COMPERR; fi

# copy between variables far from the variables base
SRC=0725 && EXP=7 && RUN

# and with zero and or with all bits yield constants
SRC=0726 && EXP=0 && RUN

# an array whose size exceeds the signed 64-bit range
SRC=0727 && COMPERR

# an instance field whose size exceeds the signed 64-bit range
SRC=0728 && COMPERR

# instance fields whose sizes together exceed the signed 64-bit range
SRC=0729 && COMPERR

# data arrays whose sizes together exceed the signed 64-bit range, the first
# is past the memory the target addresses
SRC=0730 && COMPERR

# x86: a constant count at the signed 64-bit maximum is past the end of the
# array
if [[ $MACHINE == x86_64 ]]; then SRC=0731 && COMPERR; fi

# an unsupported escape after a line continuation is located on its own line
SRC=0732 && COMPERR

# rv32i: 'i64' is not available, a 64-bit variable is wider than a register
if [[ $MACHINE != x86_64 ]]; then SRC=0733 && COMPERR; fi

# the largest constant shift counts of narrow values
SRC=0734 && EXP=1 && RUN

# a sum with a constant that does not fit one immediate
SRC=0735 && EXP=3 && RUN

# rv32i: loops nested so deeply that no scratch register is left for a far jump
if [[ $MACHINE != x86_64 ]]; then SRC=0736 && EXP=101 && RUN; fi

# rv32i: a remainder keeps its result while loop registers are saved
if [[ $MACHINE != x86_64 ]]; then SRC=0737 && EXP=2 && RUN; fi

# a range with a runtime start and count when only the upper limit is checked
SRC=0738 && OPTS="--vars=0x40000 --checks=upper" DIFF

# rv32i: a constant shift count of a 32-bit value must be below 32
if [[ $MACHINE != x86_64 ]]; then SRC=0739 && COMPERR; fi

# a constant shift count beyond the width is rejected, also in code that does
# not run
SRC=0740 && COMPERR

# a constant shift count of an 8-bit value must be below 8
SRC=0741 && COMPERR

# a constant right shift count of a 16-bit value must be below 16
SRC=0742 && COMPERR

# a constant shift by zero changes nothing
SRC=0743 && EXP=5 && RUN

# a non-inline parameter shares storage with a global only if a caller passes it
SRC=0744 && EXP=21 && RUN

# a global reaches a global named by a callee through two non-inline calls
SRC=0745 && COMPERR

# a recursive non-inline call is checked once
SRC=0746 && EXP=0 && RUN

# an indexed argument may be the array element a non-inline body names
SRC=0747 && COMPERR

# a type or array initializer without '{}' is the same as with an empty '{}'
SRC=0748 && EXP=0 && RUN

# a built-in type initializer without '(0)' is the same as with '(0)'
SRC=0749 && EXP=0 && RUN

# a type name followed by an operator is not an initializer
SRC=0750 && COMPERR

# a non-inline function takes arrays of different lengths, one body each
SRC=0751 && EXP=0 && RUN

# a non-inline body uses its array parameter like an inline one
SRC=0752 && EXP=0 && RUN

# two array parameters, recursion, methods, a dat array and an uncalled
# function
SRC=0753 && EXP=0 && RUN
SRC=0753 && EXP=0 && OPTS="--vars=0x40000 --checks=frame" RUN

# a constant index out of bounds is found for the lengths of one call
SRC=0754 && COMPERR

# a run-time index is checked against the length of each body
SRC=0755 && EXP=255 && RUN_ERR

# an array argument must have the element type of the parameter
SRC=0756 && COMPERR

# generic functions: type parameters replaced per list of type arguments
SRC=0757 && EXP=0 && RUN

# a generic function is called with type arguments when its arguments do not
# tell them
SRC=0758 && COMPERR

# a generic function takes as many type arguments as type parameters
SRC=0759 && COMPERR

# a type argument names a type
SRC=0760 && COMPERR

# the body of a generic function is checked per instance
SRC=0761 && COMPERR

# a type parameter has the kind 'type'
SRC=0762 && COMPERR

# generic types: constants and types as parameters, one method for all the
# instances of a type
SRC=0763 && EXP=0 && RUN

# an alias names a generic type
SRC=0764 && COMPERR

# a generic type takes as many arguments as parameters
SRC=0765 && COMPERR

# the argument of a constant parameter is a number or a constant
SRC=0766 && COMPERR

# a generic type is used with arguments
SRC=0767 && COMPERR

# the argument of a type parameter names a type
SRC=0768 && COMPERR

# a method of a generic type with a type parameter of its own
SRC=0769 && EXP=0 && RUN

# the type argument of a method is deduced from a variable, not from an
# expression
SRC=0770 && COMPERR

# the type arguments of a call end with '>'
SRC=0771 && COMPERR

# the type arguments of a call are not empty
SRC=0772 && COMPERR

# the arguments of an alias end with '>'
SRC=0773 && COMPERR

# the arguments of an alias are not empty
SRC=0774 && COMPERR

# an error in a method of a generic type names the alias that needs it
SRC=0775 && COMPERR

# also for a method defined after the alias
SRC=0776 && COMPERR

# an error in the fields of a generic type names the alias that needs it
SRC=0777 && COMPERR

# a generic parameter is declared once
SRC=0778 && COMPERR

# a parameter of a generic function hides a type of its name
SRC=0779 && EXP=7 && RUN

# a generic type is not a type until an alias names an instance
SRC=0780 && COMPERR

# a generic type is not a value
SRC=0781 && COMPERR

# a generic function is not a value
SRC=0782 && COMPERR

# an alias does not take the name of a generic type
SRC=0783 && COMPERR

# the argument of a type parameter is not a constant
SRC=0784 && COMPERR

# the argument of a constant parameter is not a type
SRC=0785 && COMPERR

# the type argument of a call is not a constant
SRC=0786 && COMPERR

# a generic definition with a result of its type parameter, nested generics
# and recursion
SRC=0787 && EXP=0 && RUN

# a generic definition without its closing brace
SRC=0788 && COMPERR

# the label of a noinline generic instance does not clash with a noinline method
SRC=0789 && EXP=0 && RUN

# a generic parameter list has at least one parameter
SRC=0790 && COMPERR

# a generic parameter is a constant or has the kind 'type'
SRC=0791 && COMPERR

# generic parameters are separated by a comma
SRC=0792 && COMPERR

# a comma in a generic parameter list is followed by a parameter
SRC=0793 && COMPERR

# a parameter of a generic type hides a type of its name
SRC=0794 && EXP=7 && RUN

# a generic function cannot have the name of a function
SRC=0795 && COMPERR

# a function cannot have the name of a generic function
SRC=0796 && COMPERR

# a generic type cannot have the name of another generic type
SRC=0797 && COMPERR

# the constant argument of an alias must make a valid type
SRC=0798 && COMPERR

# a generic type is known where the alias is, not before
SRC=0799 && COMPERR

# a type parameter is not known outside its generic
SRC=0800 && COMPERR

# the arguments of an instance are checked like those of any function
SRC=0801 && COMPERR

# an alias is defined once
SRC=0802 && COMPERR

# a method of a generic type is defined once, reported at the definition
SRC=0803 && COMPERR

# a function that is not generic takes no type arguments
SRC=0804 && COMPERR

# also in an expression
SRC=0805 && COMPERR

# an alias names a generic type, not a type
SRC=0806 && COMPERR

# the type arguments of a call are deduced from variables, fields and elements
SRC=0807 && EXP=0 && RUN

# a literal does not tell the type
SRC=0808 && COMPERR

# the arguments of a deduced instance are checked like any other
SRC=0809 && COMPERR

# an array parameter tells the type: the element type of the array
SRC=0810 && EXP=3 && RUN

# '{}' assigned is the zero value of an instance or an array, '0' and 'false'
# of a built-in
SRC=0811 && EXP=0 && RUN

# '{}' is the zero value of a field in an instance literal
SRC=0812 && EXP=0 && RUN

# '{}' as an argument is a temporary, a zeroed instance
SRC=0813 && EXP=1 && RUN

# an array declared without braces needs a size
SRC=0814 && COMPERR

# a parameter has a name
SRC=0815 && COMPERR

# the parameters of a generic function are read where it is defined
SRC=0816 && COMPERR

# the type arguments of a call are deduced from the type it is assigned to
SRC=0817 && EXP=0 && RUN

# data larger than the address range of rv32i is rejected at its declaration
if [[ $MACHINE != x86_64 ]]; then SRC=0818 && COMPERR; fi

# user type instances and arrays are compared with == and !=
SRC=0819 && EXP=0 && RUN

# an instance of a user type is not a condition
SRC=0820 && COMPERR

# a user type instance is compared only with an instance of the same type
SRC=0821 && COMPERR

# a user type instance is not compared with a number by an operator
SRC=0822 && COMPERR

# 'int' names the default type, also as a type argument and a field type
SRC=0823 && EXP=0 && RUN

# 'int' is a type name, a type cannot be defined with it
SRC=0824 && COMPERR

# nested foo loops deep enough for x86_64 to count in memory
SRC=0825 && EXP=0 && RUN

# a copy of memory needs rsi, rdi and rcx, the last resort registers on x86_64,
# below nine live scratch values and the bounds checks
SRC=0826 && EXP=0 && RUN

# a constructor is called on a type parameter, T.at(...) builds a point in place
SRC=0827 && EXP=0 && RUN

# a constructor called on a type parameter must exist for its argument
SRC=0828 && COMPERR

# x86: running out of registers in nested inline calls reports who holds them and
# what a noinline frame would save
if [[ $MACHINE == x86_64 ]]; then SRC=0829 && COMPERR; fi

# an operator other than equality does not compare user type instances
SRC=0830 && COMPERR

# a whole array is not compared with an instance of its element type
SRC=0831 && COMPERR

# an instance is not compared with a whole array of its type
SRC=0832 && COMPERR

# a generic method named without '(' needs its '(' like a plain one
SRC=0833 && COMPERR

# an array field of a data instance is initialized with braces
SRC=0834 && COMPERR

# a generic type without a body is rejected where the body should start
SRC=0835 && COMPERR

# a generic function without a body reports the '}' that closes nothing
SRC=0836 && COMPERR

# a type parameter is deduced from a later argument, nested calls are skipped
SRC=0837 && EXP=0 && RUN

# a type parameter is not deduced from an expression argument
SRC=0838 && COMPERR

# a missing argument that would deduce a type parameter is reported as
# missing, not as a type that cannot be deduced
SRC=0839 && COMPERR

# generics that are never instantiated are listed in the footer, 'test-cli.sh'
# checks it
SRC=0840 && EXP=0 && RUN

# x86: a function name longer than the register report is not wrapped
if [[ $MACHINE == x86_64 ]]; then SRC=0841 && COMPERR; fi

# the code ends with the jump of a loop, no function body follows it
SRC=0842 && EXP=3 && RUN

# two instances of a generic 'noinline' function have unique labels
SRC=0843 && EXP=6 && RUN

# a non-inline 'bool' result in conditions, expression and nested arguments
SRC=0844 && EXP=17 && RUN

# a non-inline argument that is narrowed to its parameter is rejected
SRC=0845 && COMPERR

# the unary operators of a non-inline call apply to its result
SRC=0846 && EXP=100 && RUN

# the receiver or first slot of a non-inline call is passed in a register
SRC=0847 && EXP=40 && RUN

# instance arguments that are not variables, to an inlined and a non-inline
# function
SRC=0848 && EXP=58 && RUN

# a type parameter is deduced from an instance literal, a constructor call and
# a call result
SRC=0849 && EXP=81 && RUN

# a bare instance literal does not tell the type parameter
SRC=0850 && COMPERR

# a noinline function that nothing calls leaves no code, a method that passes
# its own receiver on does not load it into the receiver register
SRC=0851 && DIFFPY

# a constant argument has the type of its parameter in an inlined function
SRC=0852 && COMPERR

# the same in a noinline function, the message is the same
SRC=0853 && COMPERR

# a constant argument is narrowed like a variable of its parameter's type
SRC=0854 && COMPERR

# a constant argument of a wider parameter, inlined and noinline
SRC=0855 && EXP=22 && RUN

# two constant arguments are compared like variables of their parameters' types
SRC=0856 && COMPERR

# a method of an alias clashes with the generic method defined before it
SRC=0857 && COMPERR

# a generic method clashes with the method of an alias defined before it
SRC=0858 && COMPERR

# an inlined recursion that does not end at compile time is rejected
SRC=0859 && COMPERR

# a result that may share storage with an argument is rejected on every
# target; other calls are 8304 to 8306, 0518 and 0519
SRC=0860 && COMPERR

# a delimiter where a definition should start is rejected
SRC=0861 && COMPERR

# a delimiter where a statement should start is rejected
SRC=0862 && COMPERR

# a delimiter where the single statement of a block should start is rejected
SRC=0863 && COMPERR

# a function name is an identifier
SRC=0864 && COMPERR

# a type without a name is rejected
SRC=0865 && COMPERR

# a global variable is not initialized with a call
SRC=0866 && COMPERR

# exit has no value to assign
SRC=0867 && COMPERR

# a generic type has its body right after its parameters
SRC=0868 && COMPERR

# a string cannot start a statement
SRC=0869 && COMPERR

# a string after the branch of an if cannot start a statement
SRC=0870 && COMPERR

# the destination of array_copy is an array
SRC=0871 && COMPERR

# the compared of arrays_equal is an array
SRC=0872 && COMPERR

# an array is not assigned the result of a call
SRC=0873 && COMPERR

# an expression is not an array argument
SRC=0874 && COMPERR

# a record literal initializes a global variable
SRC=0875 && EXP=3 && RUN

# a variable shadows the function of the same name
SRC=0876 && EXP=5 && RUN

# a data constant is not missing after a unary operator
SRC=0877 && COMPERR

# a data constant is not a string
SRC=0878 && COMPERR

# a boolean value is not a name
SRC=0879 && COMPERR

# a global variable is initialized with a boolean expression
SRC=0880 && EXP=3 && RUN

# a condition is not the call of a function without a result
SRC=0881 && COMPERR

# a comparison is not made with the call of a function without a result
SRC=0882 && COMPERR

# blocks nested more than 128 levels are rejected
SRC=0883 && COMPERR

# expressions nested more than 128 levels are rejected
SRC=0884 && COMPERR

# inlined calls nested deeper than the limit of 256 scopes are rejected, each
# call takes two: the call and the block of its body
SRC=0885 && COMPERR

# an array field is not initialized with the name of its element type
SRC=0886 && COMPERR

# a constant shadows the function of the same name
SRC=0887 && EXP=8 && RUN

# a call checked for aliasing inside the body of a function that is not inlined
SRC=0888 && EXP=0 && OPTS="--checks=noub" RUN

# a constant of a run-time index whose elements pass the range of the
# displacement goes into it, which wraps as the address does
if [[ $MACHINE == x86_64 ]]; then SRC=0889 && EXP=7 && OPTS="--vars=0x40000" RUN; fi

# a comment on the last line without a line end
SRC=0890 && EXP=3 && RUN

# a conversion of a struct value is rejected
SRC=0891 && COMPERR

# an included file with an include of its own and the same file included twice
SRC=0892 && EXP=42 && RUN

# an error in an included file is reported with the name of the file
SRC=0893 && COMPERR

# an include after a definition is rejected
SRC=0894 && COMPERR

# a file that includes the file that includes it is parsed once
SRC=0895 && EXP=3 && RUN

# an included file that does not exist is rejected
SRC=0896 && COMPERR

# a definition in an included file is reported with its file at the clash
SRC=0897 && COMPERR

# an include without a file name in quotes is rejected
SRC=0898 && COMPERR

# an include of a directory is rejected
SRC=0899 && COMPERR

# an included file without content adds nothing
SRC=0900 && EXP=7 && RUN

# a unary operator before a hex or binary constant
SRC=0901 && EXP=0 && RUN

# the mark under a token counts characters, not bytes
SRC=0902 && COMPERR

# a constant shift count from unary operators is checked like a literal, '~n'
# is -4
SRC=0903 && COMPERR

# a conversion truncates to its type also when the value is stored in a wider
# variable, and is computed at its own width in a narrow expression
SRC=0904 && EXP=0 && RUN

# a folded conversion keeps its type as the first element of an expression
SRC=0905 && EXP=0 && RUN

# a constant expression argument is folded at the width of its parameter
SRC=0906 && EXP=0 && RUN

# a string cannot span lines, the source is echoed in assembly comments
SRC=0907 && COMPERR

# a 'foo' element assigned a value that reads the array gets the value
# computed before it is written
SRC=0908 && EXP=0 && RUN

# a 'foo' element assigned from itself, another array and a separate variable
# is accepted
SRC=0909 && EXP=0 && RUN

# a 'foo' element reading other fields of its variable and its own field
SRC=0910 && EXP=0 && RUN

# a result and an argument that are different fields are accepted
SRC=0911 && EXP=0 && RUN

# a result and an argument that are the same field conflict
SRC=0912 && COMPERR

# a function that writes a 'mut' parameter and reads the data that the
# argument names is rejected, inlined and noinline alike
SRC=0913 && COMPERR
SRC=0914 && COMPERR
SRC=0915 && COMPERR
SRC=0916 && COMPERR
SRC=0917 && COMPERR

# arguments that are other bytes than the data the function reads are
# accepted
SRC=0918 && EXP=0 && RUN
SRC=0919 && EXP=0 && RUN
SRC=0920 && EXP=0 && RUN

# a call result written into data that the function reads is rejected,
# inlined and noinline alike
SRC=0921 && COMPERR
SRC=0922 && COMPERR

# a run-time element written and read at the same field is rejected
SRC=0923 && COMPERR

# a run-time element written and read at different fields
SRC=0924 && EXP=0 && RUN

# a destination set from its own whole value
SRC=0925 && EXP=0 && RUN

# a noinline body that fits alone is called inside an expression that holds
# registers, the body has its own registers
if [[ $MACHINE == x86_64 ]]; then SRC=0926 && EXP=15 && RUN; fi
if [[ $MACHINE != x86_64 ]]; then SRC=0927 && EXP=31 && RUN; fi

# a noinline body calls another noinline function inside an expression that
# holds registers
if [[ $MACHINE == x86_64 ]]; then SRC=0928 && EXP=15 && RUN; fi
if [[ $MACHINE != x86_64 ]]; then SRC=0929 && EXP=31 && RUN; fi

# indexes that may be equal at run time may share storage
SRC=0930 && COMPERR

# arrays of different element sizes that overlap are assumed to reach the
# same bytes
SRC=0931 && COMPERR

# the aliasing is made inside the body of the function that passes a
# parameter and a global that name the same data
SRC=0932 && COMPERR

# the same for non-inlined functions, the aliasing is made inside the body of
# the function that passes a parameter and a global
SRC=0933 && COMPERR

# the element 'e' of a 'foo' is passed to a function that reads the array,
# which can be the element itself
SRC=0934 && COMPERR

# the same for a non-inlined function
SRC=0935 && COMPERR

# a call result is written into the element 'e' of a 'foo' and the function
# reads the array, which can be the element itself
SRC=0936 && COMPERR

# the element 'e' of a 'foo' is passed to a function that reads another
# array, which is accepted
SRC=0937 && EXP=0 && RUN

# the element 'e' of a 'foo' inside the element of another 'foo' reads
# another field of the outer array, which is accepted
SRC=0938 && EXP=0 && RUN

# the element 'e' of a 'foo' inside the element of another 'foo' reads the
# same field of the outer array, which can be the element itself
SRC=0939 && EXP=0 && RUN

# three nested 'foo' read a field outside the arrays they iterate, which is
# accepted
SRC=0940 && EXP=0 && RUN

# three nested 'foo' read the array the second one iterates, which can
# contain the element itself, the value is computed before the destination is
# written
SRC=0941 && EXP=0 && RUN

# three nested 'foo' read another field of the element of the array the
# second one iterates, which is accepted
SRC=0942 && EXP=0 && RUN

# the element 'e' of a 'foo' inside another 'foo' is assigned from another
# field of the same inner array element, which is accepted
SRC=0943 && EXP=0 && RUN

# two run-time indexes in a path, the read is of the same field of an element
# that both indexes can select
SRC=0944 && COMPERR

# two run-time indexes in a path, the read is of another field of the
# elements, which is accepted
SRC=0945 && EXP=0 && RUN

# the destination has two run-time indexes and the read one, the fields in
# the elements are different, which is accepted
SRC=0946 && EXP=0 && RUN

# the destination has two run-time indexes and the read one, the read is of
# the same field that the destination can select
SRC=0947 && COMPERR

# the destination has one run-time index and the read two, the fields in the
# elements are different, which is accepted
SRC=0948 && EXP=0 && RUN

# the read has two run-time indexes and the destination one, the fields in
# the elements are different, which is accepted
SRC=0949 && EXP=0 && RUN

# disjoint elements forwarded through parameters do not share storage, which is
# accepted
SRC=0950 && EXP=0 && RUN

# the same element forwarded through parameters shares storage
SRC=0951 && COMPERR

# the element of a 'foo' over a constant element field and the read of
# another field of an element at a run-time index, which is accepted
SRC=0952 && EXP=0 && RUN

# the element of a 'foo' over a constant element field and the read of the
# same field of an element at a run-time index, the value is computed before
# the destination is written
SRC=0953 && EXP=0 && RUN

# --checks=division: defined divisions pass
SRC=0954 && EXP=0 && OPTS="--checks=division" RUN_ERR

# --checks=division: zero divisor
SRC=0955 && EXP=253 && OPTS="--checks=division" RUN_ERR

# --checks=division: zero divisor of a remainder
SRC=0956 && EXP=253 && OPTS="--checks=division" RUN_ERR

# --checks=division: minimum divided by -1
SRC=0957 && EXP=253 && OPTS="--checks=division" RUN_ERR

# --checks=division: minimum of 'i8' divided by -1
SRC=0958 && EXP=253 && OPTS="--checks=division" RUN_ERR

# --checks=division: minimum of 'i64' divided by -1, a trap of the hardware
if [[ $MACHINE == x86_64 ]]; then SRC=0959 && EXP=253 && OPTS="--checks=division" RUN_ERR; fi

# --checks=division,line: zero divisor with the line
SRC=0960 && EXP=253 && OPTS="--checks=division,line" RUN_ERR

# --checks=division,line: minimum divided by -1 with the line
SRC=0961 && EXP=253 && OPTS="--checks=division,line" RUN_ERR

# --checks=upper,division,line: a bounds failure next to the division handler
SRC=0962 && EXP=255 && OPTS="--checks=upper,division,line" RUN_ERR

# --checks=upper,division,line: the failing one of two divisions
SRC=0963 && EXP=253 && OPTS="--checks=upper,division,line" RUN_ERR

# --checks=shift: counts within the width pass
SRC=0964 && EXP=0 && OPTS="--checks=shift" RUN_ERR

# --checks=shift: count not below the width
SRC=0965 && EXP=252 && OPTS="--checks=shift" RUN_ERR

# --checks=shift: negative count
SRC=0966 && EXP=252 && OPTS="--checks=shift" RUN_ERR

# --checks=shift: count not below the width of 'i32'
SRC=0967 && EXP=252 && OPTS="--checks=shift" RUN_ERR

# --checks=shift,line: count not below the width with the line
SRC=0968 && EXP=252 && OPTS="--checks=shift,line" RUN_ERR

# --checks=shift: constant count outside the width
SRC=0969 && OPTS="--checks=shift" COMPERR

# --checks=shift: a count checked at the width of the value after a system
# call that leaves high bits in the count register ('rcx' on x86_64)
SRC=8000 && OPTS="--checks=shift" DIFF

# --checks=overlap: disjoint, adjacent, identical and shifted down ranges pass
SRC=0970 && EXP=0 && OPTS="--checks=overlap" RUN_ERR

# --checks=overlap: destination starts inside the source
SRC=0971 && EXP=251 && OPTS="--checks=overlap" RUN_ERR

# --checks=overlap: copies whose constant starts, and count where it matters,
# keep the destination out of the source copy as without the check, which
# they do not take; 'test-cli.sh' compares the listings
SRC=6580 && EXP=0 && OPTS="--checks=overlap" RUN

# --checks=overlap: destination starts inside the source, runtime count
SRC=0972 && EXP=251 && OPTS="--checks=overlap" RUN_ERR

# --checks=overlap,line: overlapping copy with the line
SRC=0973 && EXP=251 && OPTS="--checks=overlap,line" RUN_ERR

# --checks=stack: recursion that fits in the stack
SRC=0974 && EXP=0 && OPTS="--checks=stack" RUN

# --memory: the stack starts at the end of a smaller memory and fits, the
# emulator has more memory
if [[ $MACHINE == rv32i-fpga ]]; then SRC=0974 && EXP=0 && OPTS="--memory=0x20000 --stack=0x1000 --checks=stack" RUN; fi

# --checks=stack: the operating system stops an overflow, no check is emitted
# (listing of 0981 in 'test-cli.sh'), the recursion runs
if [[ $MACHINE == x86_64 || $MACHINE == rv32i ]]; then SRC=0975 && EXP=0 && OPTS="--checks=stack" RUN; fi

# --checks=stack: recursion deeper than the stack panics
if [[ $MACHINE == rv32i-qemu || $MACHINE == rv32i-fpga ]]; then SRC=0975 && EXP=250 && OPTS="--stack=0x100 --checks=stack" RUN_ERR; fi

# --memory: recursion deeper than the stack of a smaller memory panics
if [[ $MACHINE == rv32i-fpga ]]; then SRC=0975 && EXP=250 && OPTS="--memory=0x20000 --stack=0x100 --checks=stack" RUN_ERR; fi

# --checks=lower,stack: the check keeps the registers the call still uses
SRC=0976 && EXP=0 && OPTS="--checks=lower,stack" RUN

# --checks=overflow: results at the limits of the widths and conversions
SRC=0977 && EXP=0 && OPTS="--checks=overflow" RUN

# --checks=overflow: signed overflow of each operation
SRC=0978 && EXP=249 && OPTS="--checks=overflow" RUN_ERR
SRC=0979 && EXP=249 && OPTS="--checks=overflow" RUN_ERR
SRC=0980 && EXP=249 && OPTS="--checks=overflow" RUN_ERR
SRC=0981 && EXP=249 && OPTS="--checks=overflow" RUN_ERR
SRC=0982 && EXP=249 && OPTS="--checks=overflow" RUN_ERR

# --checks=overflow,line: overflow with the line
SRC=0983 && EXP=249 && OPTS="--checks=overflow,line" RUN_ERR

# --checks=overflow: constant expression that overflows
SRC=0984 && OPTS="--checks=overflow" COMPERR

# --checks=overflow: product by a constant and a narrow array element
SRC=0985 && EXP=249 && OPTS="--checks=overflow" RUN_ERR
SRC=0986 && EXP=249 && OPTS="--checks=overflow" RUN_ERR

# --checks=overflow: 64 bit only on x86_64
if [[ $MACHINE == x86_64 ]]; then SRC=0987 && EXP=249 && OPTS="--checks=overflow" RUN_ERR; fi

# --checks=overflow: a bitwise operation with a constant that changes nothing
SRC=0988 && EXP=0 && OPTS="--checks=overflow" RUN

# --checks=overflow: the negation of the minimum as an operand of a bitwise operation
SRC=0989 && EXP=249 && OPTS="--checks=overflow" RUN_ERR
SRC=0990 && EXP=249 && OPTS="--checks=overflow" RUN_ERR

# --checks=overflow: the negation of the minimum of a typed constant is rejected
SRC=0991 && OPTS="--checks=overflow" COMPERR

# --checks=overflow: negation and complement of typed constants that fit run
SRC=0992 && EXP=3 && OPTS="--checks=overflow" RUN

# a local of a callee with the name of a variable the caller passes as 'mut' is another variable
SRC=0993 && EXP=12 && RUN

# an array of bool initialized with conditions gives each label of its own
SRC=0994 && EXP=5 && RUN

# 'void' is not the type of a value
SRC=0995 && COMPERR

# --checks=overflow: the negation of the minimum of a narrow type in a sum or difference
SRC=0996 && EXP=249 && OPTS="--checks=overflow" RUN_ERR
SRC=0997 && EXP=249 && OPTS="--checks=overflow" RUN_ERR

# a built-in call needs a ',' between the arguments
SRC=0998 && COMPERR

# --checks=overflow: the negation of a folded constant that is the minimum of i64 is rejected
if [[ $MACHINE == x86_64 ]]; then SRC=0999 && OPTS="--checks=overflow" COMPERR; fi

# an empty 'else' block is written back by --reproduce-source
SRC=1000 && EXP=0 && RUN

# the end of a range of two 64 bit values that sum beyond the maximum is out of bounds
if [[ $MACHINE == x86_64 ]]; then SRC=1001 && EXP=255 && RUN_ERR; fi

# a write of a count that added to the start passes the maximum of i64 is out of bounds
if [[ $MACHINE == x86_64 ]]; then SRC=1002 && EXP=255 && RUN_ERR; fi

# a read of a count that added to the start passes the maximum of i64 is out of bounds
if [[ $MACHINE == x86_64 ]]; then SRC=1003 && EXP=255 && RUN_ERR; fi

# the destination of a copy at the maximum of i32 with a count of one is out of bounds
SRC=1004 && EXP=255 && RUN_ERR

# a shift count wider than the value is narrowed, as any operand: an 'i64'
# count of an 'i16'
if [[ $MACHINE == x86_64 ]]; then SRC=1005 && COMPERR; fi

# the same for an 'i32' count of an 'i8'
SRC=1006 && COMPERR

# x86: a shift count computed in 'rcx' while the other scratch registers hold
# values, the other version of the code compiles up to the index error
if [[ $MACHINE == x86_64 ]]; then SRC=1007 && COMPERR; fi

# a shift count wider than the value in a condition is narrowed
SRC=1008 && COMPERR

# a variable declared from an expression has the type of its first element, the sum overflows as an i8
SRC=1009 && EXP=249 && OPTS="--checks=overflow" RUN_ERR

# a comparison operand whose later element is wider than the first is narrowed
SRC=1010 && COMPERR

# a comparison stored in a variable whose operand has a later element wider than the first is narrowed
SRC=1011 && COMPERR

# several 'not' before a parenthesized condition negate it once for each 'not'
SRC=1012 && EXP=0 && RUN

# a parenthesis that is not closed in an assignment is rejected
SRC=1013 && COMPERR

# a variable named like a scratch register is not the storage of an argument that is computed into that register
SRC=1014 && EXP=0 && RUN

# a 'let' of an expression of constants is a constant: it can precede 'dat' and size an array
SRC=1015 && EXP=0 && RUN

# --checks=overflow: a sum that overflows in a constant expression is rejected
if [[ $MACHINE == x86_64 ]]; then SRC=1016 && OPTS="--checks=overflow" COMPERR; fi

# --checks=overflow: a product that overflows in a constant expression is rejected
if [[ $MACHINE == x86_64 ]]; then SRC=1017 && OPTS="--checks=overflow" COMPERR; fi

# the result of a function called in an expression is a temporary, a call inside it that passes that result and writes its own is not an alias
SRC=1018 && EXP=0 && RUN

# --checks=overflow: the result of an inlined function that is a register is read by the expression that writes it
SRC=1019 && EXP=18 && OPTS="--checks=overflow" RUN

# a negated operand that is also the destination is read before a leading constant is stored
SRC=1020 && EXP=0 && RUN

# a noinline call with a register argument is checked against the temporary of the call
SRC=1021 && EXP=0 && RUN

# a keyword is not a variable name
SRC=1022 && COMPERR

# a keyword is not a constant name
SRC=1023 && COMPERR

# a keyword is not a parameter name
SRC=1024 && COMPERR

# a function is not named as the operator
SRC=1025 && COMPERR

# a field name is declared once in a type
SRC=1026 && COMPERR

# a result is named like a variable
SRC=1027 && COMPERR

# a string keeps its bytes when an escape is followed by a digit or is a backquote
SRC=1028 && EXP=0 && RUN

# a function without parameters takes no arguments
SRC=1029 && COMPERR

# a path that ends with 'exit' does not return, so it need not set the result
SRC=1030 && EXP=2 && RUN

# a built-in function name is not a variable name
SRC=1031 && COMPERR

# a 'bool' holds 'true', 'false' or a comparison, not an integer
SRC=1032 && COMPERR

# 'sector_write' and 'sector_read' transfer one sector: at a start, above 4 GB,
# at the last sector and into arrays of other element types
if [[ $MACHINE != rv32i-qemu ]]; then SRC=1033 && SDCARD=5G DIFF; fi

# the start of a sector function is bounds checked with the elements of a
# sector
if [[ $MACHINE != rv32i-qemu ]]; then SRC=1034 && EXP=255 && SDCARD=1M RUN_ERR; fi

# a sector past the end of the sd card image panics
if [[ $MACHINE == x86_64 || $MACHINE == rv32i ]]; then SRC=1035 && EXP=248 && SDCARD=1M RUN_ERR; fi

# x86_64: a sector from 2^32, which a 32 bit register cannot hold, panics even
# when its value modulo 2^32 is a sector of the image
if [[ $MACHINE == x86_64 ]]; then SRC=1036 && EXP=248 && SDCARD=1M RUN_ERR; fi

# an sd card image that cannot be opened panics
if [[ $MACHINE == x86_64 || $MACHINE == rv32i ]]; then SRC=1037 && EXP=248 && OPTS="--sdcard=missing.img" RUN_ERR; fi

# a sector is a whole number of elements of the buffer
if [[ $MACHINE != rv32i-qemu ]]; then SRC=1038 && COMPERR; fi

# the buffer of a sector function holds at least a sector
if [[ $MACHINE != rv32i-qemu ]]; then SRC=1039 && COMPERR; fi

# the buffer of a sector function is an array
if [[ $MACHINE != rv32i-qemu ]]; then SRC=1040 && COMPERR; fi

# the start of a sector function is its 3rd argument, not an element
if [[ $MACHINE != rv32i-qemu ]]; then SRC=1041 && COMPERR; fi

# 'sector_read' cannot fill an array parameter without 'mut'
if [[ $MACHINE != rv32i-qemu ]]; then SRC=1042 && COMPERR; fi

# a sector function takes the sector, the buffer and the optional start
if [[ $MACHINE != rv32i-qemu ]]; then SRC=1043 && COMPERR; fi

# a sector function has no value
SRC=1044 && COMPERR

# a sector function name is not a variable name
SRC=1045 && COMPERR

# a sector of an empty sd card image panics, the qemu machine has no sd card
# and panics alike; rv32i-fpga does not detect it
if [[ $MACHINE != rv32i-fpga ]]; then SRC=1046 && EXP=248 && RUN_ERR; fi

# the loop counters that registers hold survive the sector functions
if [[ $MACHINE != rv32i-qemu ]]; then SRC=1047 && EXP=32 && SDCARD=1M RUN; fi

# a sector from 2^31 is written as a negative number, -2147483648 is the
# sector 2^31 at 1 TB
if [[ $MACHINE != rv32i-qemu ]]; then SRC=1048 && SDCARD=1100G DIFF; fi

# a generic type based on another has the fields and the methods of the base
# and its own, its methods are made only for its instances so their bodies may
# use 'i8' next to a list of records
SRC=1049 && EXP=0 && RUN

# a generic type based on another passes a type parameter through and renames
# a constant parameter
SRC=1050 && EXP=0 && RUN

# a generic type based on a generic type that has a base, each level adds
# methods
SRC=1051 && EXP=0 && RUN

# a generic type is based on a generic type, not a type
SRC=1052 && COMPERR

# the base of a generic type is defined before it
SRC=1053 && COMPERR

# the base of a generic type gets an argument per parameter
SRC=1054 && COMPERR

# a type parameter of the base gets a type, the error is reported in the
# definition with the alias that resolved it
SRC=1055 && COMPERR

# an argument of the base is a parameter, a type or a constant
SRC=1056 && COMPERR

# a method name is defined on one level of a generic type and its base
SRC=1057 && COMPERR

# the base of a generic type has arguments
SRC=1058 && COMPERR

# an error in the fields of the base names each level that instantiated it
SRC=1059 && COMPERR

# a generic type is based on a generic type named after '='
SRC=1060 && COMPERR

# an error in a method of a base names each level from the base to the alias,
# also for a method defined after the alias
SRC=1061 && COMPERR

# a generic type based on another declares its parameters in another order
# than the base, the base arguments are resolved by name
SRC=1062 && EXP=0 && RUN

# a method on a type larger than the vars section gets 'self' by reference, the
# parse of its body does not allocate 'self' by value
SRC=1063 && EXP=0 && OPTS="--vars=0x400" RUN

# a type parameter of a method of a generic type cannot have the name of a type
# parameter of the type, the error names the parameter of the type
SRC=1064 && COMPERR

# a type defined after an alias and before a method of the generic type does
# not hide the type parameter of the method's instance
SRC=1065 && EXP=7 && RUN

# a surplus written type argument is reported with the count, before the
# arguments are resolved, like the arguments of a generic type
SRC=1066 && COMPERR

# the instance 'f<a, b>' of a generic function and the instance 'f.a<b>' of a
# generic method of the type 'f' get labels that differ
SRC=1067 && EXP=3 && RUN

# a constructor with type parameters is rejected at its 'self'
SRC=1068 && COMPERR

# a constructor with type parameters of a generic type is rejected at its
# 'self', the error names the method as written
SRC=1069 && COMPERR

# an empty string right before the '}' that ends a generic body does not hide
# that '}' from the skip of the generic text
SRC=1070 && EXP=7 && RUN

# a parenthesized condition on the line after its 'not' keeps its indentation
# when the source is reproduced
SRC=1071 && EXP=1 && RUN

# a negated 'bool' is not 0 or 1, '-' and '~' are rejected like '+'
SRC=1072 && COMPERR

# the unary operators of a 'bool' are rejected at the operand
SRC=1073 && COMPERR

# a unary operator on the 'bool' result of a call is rejected
SRC=1074 && COMPERR

# a negated 'bool' literal does not initialize a 'dat' of the default type
SRC=1075 && COMPERR

# a complemented 'bool' element of a 'dat' array would store a byte that is
# neither 'true' nor 'false'
SRC=1076 && COMPERR

# a '(' that starts a condition is a parenthesized list unless an operator
# follows its ')', then it starts an operand of a comparison
SRC=1077 && EXP=0 && RUN

# a 'let' whose initializer folds is a constant, else a read-only variable;
# the initializer is parsed once at the deduced type
SRC=1078 && EXP=0 && RUN

# the initializer of an inner variable reads the variable it declares, not an
# outer one of the same name
SRC=1079 && COMPERR

# rv32i: a constant operand that does not fit the default type
if [[ $MACHINE != x86_64 ]]; then SRC=1080 && COMPERR; fi

# rv32i: a constant index that does not fit the default type
if [[ $MACHINE != x86_64 ]]; then SRC=1081 && COMPERR; fi

# a constant expression argument that does not fit the parameter
SRC=1082 && COMPERR

# an array field takes its type from the record, a literal names none
SRC=1083 && COMPERR

# a record field takes its type from the record, a literal names none
SRC=1084 && COMPERR

# a record literal assigned names no type, the destination gives it
SRC=1085 && COMPERR

# an element of an array literal takes its type from the array
SRC=1086 && COMPERR

# an argument takes its type from a parameter of a known type
SRC=1087 && COMPERR

# the zero value assigned to a record is '{}', not the type name
SRC=1088 && COMPERR

# the zero value of a record field is '{}', not the type name
SRC=1089 && COMPERR

# the zero value assigned to a built-in is '{}', not the type name
SRC=1090 && COMPERR

# the zero value assigned to a 'bool' is '{}', not the type name
SRC=1091 && COMPERR

# the zero value assigned to an array is '{}', not the array type
SRC=1092 && COMPERR

# an array literal of the default type assigned names no type either
SRC=1093 && COMPERR

# a type argument written makes the parameter type known, so a literal
# argument names no type, only a deducing argument does
SRC=1094 && COMPERR

# '{}' is the zero value of a built-in too: assigned, a field, an element, an
# argument and the result of a generic function for a built-in and a record
SRC=1095 && EXP=9 && RUN

# '{}' is the zero value of a built-in in a 'dat' too: a field, an element of
# an array field and of an array
SRC=1096 && EXP=5 && RUN

# '==', 'arrays_equal' and 'array_copy' on arrays of records: indexed starts,
# overlapping and empty ranges and a count from a call that copies too
SRC=1097 && EXP=0 && RUN

# every escape of a string literal reaches the output byte for byte
SRC=1098 && DIFF

# 'write' to a descriptor that is not open returns the error, -9 is 'EBADF'
SRC=1099 && EXP=0 && RUN

# a negative index fails the bounds check with both bounds enabled, the
# handler without a line prints only its message
SRC=1100 && EXP=255 && OPTS="--vars=0x10000 --checks=upper,lower" RUN_ERR

# a unary operator before a character literal inside parentheses
SRC=1101 && EXP=34 && RUN

# a constant 'array_copy' count past the end of the array is rejected
SRC=1102 && COMPERR

# a constant 'array_copy' count past the end from a constant index is rejected
SRC=1103 && COMPERR

# a constant 'arrays_equal' count past the end of the array is rejected
SRC=1104 && COMPERR

# a constant 'foo' count past the end of the array is rejected
SRC=1105 && COMPERR

# constant counts up to the end of the array are accepted
SRC=1106 && EXP=0 && RUN

# a constant divisor of zero is rejected
SRC=1107 && COMPERR

# a constant divisor that folds to zero is rejected
SRC=1108 && COMPERR

# a negative constant 'arrays_equal' count is rejected
SRC=1109 && COMPERR

# a constant count of zero at the end of the array copies nothing, with and
# without the checks
SRC=1110 && EXP=0 && RUN
SRC=1110 && EXP=0 && OPTS="" RUN

# a negative constant 'foo' count is rejected
SRC=1111 && COMPERR

# a hexadecimal prefix without digits is a malformed number
SRC=1112 && COMPERR

# x86: a division in the count of 'write' needs 'rdx', which the call holds
if [[ $MACHINE == x86_64 ]]; then SRC=1113 && COMPERR; fi

# a call that writes is an argument of 'write', the inner call needs the
# registers that the outer call holds
SRC=1114 && COMPERR

# a count from a call that copies within an array from a run-time start, with
# the overlap check the copy is a loop at run time; x86: the inner copy needs
# 'rsi', which the outer copy holds
if [[ $MACHINE == x86_64 ]]; then SRC=1115 && OPTS="--checks=noub" COMPERR; fi
if [[ $MACHINE != x86_64 ]]; then SRC=1115 && EXP=0 && OPTS="--vars=0x40000 --checks=noub" RUN; fi

# a keyword is not a variable name, 'else = 7' after an 'if' would be read as
# its 'else'
SRC=1116 && COMPERR

# a built-in function name is not a function name, every call would be of the
# built-in
SRC=1117 && COMPERR

# a 'mut' parameter takes a variable, also when the callee is 'noinline'
SRC=1118 && COMPERR

# a 'mut bool' parameter writes the variable of the caller, inlined or not
SRC=1119 && EXP=0 && RUN

# a 'dat' after a function, whose variables the parse places before it
SRC=1120 && EXP=3 && RUN

# a constant element of an 'i8' array is folded at the width of the element,
# as an assignment of the same expression is: '(127 + 1) >> 1' is -64
SRC=1121 && EXP=0 && RUN

# 'array_length' as the left side of a multiplication by a run-time value
SRC=1122 && EXP=6 && OPTS="--vars=0x40000 --checks=noub,line" RUN

# the checked multiply on rv32i changes 'a4', which the deep sum holds; x86_64
# has too few registers for the sum
if [[ $MACHINE != x86_64 ]]; then SRC=1123 && EXP=11 && OPTS="--vars=0x40000 --checks=overflow" RUN; fi

# a token made only of utf-8 continuation bytes is reported with a caret
SRC=1124 && COMPERR

# a local that hides a global does not share storage with the global that an
# inlined body reads
SRC=1125 && EXP=4 && RUN

# the innermost declaration of a name wins, a constant or a variable
SRC=1126 && EXP=0 && RUN

# a variable hides a global constant, also where a constant is expected
SRC=1127 && COMPERR

# a 'dat' initializer is parsed like the one of a 'var' and folded to
# constants: expressions, named constants, conversions and nested literals
SRC=1128 && EXP=0 && RUN

# a 'dat' holds constants, a copy of another array is made at run time
SRC=1129 && COMPERR

# a 'dat' holds constants, a field of another 'dat' is read at run time
SRC=1130 && COMPERR

# a 'dat' holds constants, a call is made at run time
SRC=1131 && COMPERR

# the aliasing of a noinline call is checked for each field it passes, a call
# with another field checked before does not stand for it
SRC=1132 && COMPERR

# a local that hides a global is not the global in the aliasing check of a
# noinline call, a call with the local checked before does not stand for one
# with the global
SRC=1133 && COMPERR

# an included file of comments only is reproduced by '--reproduce-source'
SRC=1134 && EXP=0 && RUN

# '-noub' does not turn off the rejection of storage that may be shared
SRC=1135 && OPTS="--checks=noub,-noub" COMPERR

# a constant count past the end of the buffer of 'write' is rejected
SRC=1136 && COMPERR

# a constant start and count past the end of the buffer of 'read' are rejected
SRC=1137 && COMPERR

# a constant start that leaves less than a sector of the buffer of
# 'sector_read' is rejected
if [[ $MACHINE != rv32i-qemu ]]; then SRC=1138 && COMPERR; fi

# a negative constant count of 'write' is rejected
SRC=1139 && COMPERR

# a negative constant start of 'read' is rejected
SRC=1140 && COMPERR

# an assignment to a constant is rejected also in a function that is never
# called
SRC=1141 && COMPERR

# an array assigned an array of another size is rejected also in a function
# that is never called
SRC=1142 && COMPERR

# 'foo' over an element of an array that is not an array names the element
SRC=1143 && COMPERR

# a 'let' of the 'array_length' of an unsized array parameter is the length
# of the argument of each call, inline and noinline
SRC=1144 && EXP=24 && RUN

# a conversion of a named constant folds: a 'dat' takes it, also negated and
# as an array element, and a 'var' adds to it at compile time
SRC=1145 && EXP=17 && RUN

# a 'dat' divided by a constant zero is rejected like a 'var'
SRC=1146 && COMPERR

# a 'dat' remainder by a constant zero is rejected like a 'var'
SRC=1147 && COMPERR

# a 'dat' array element divided by a constant zero is rejected like a 'var'
SRC=1148 && COMPERR

# a 'dat' field divided by a constant zero is rejected like a 'var'
SRC=1149 && COMPERR

# a 'dat' shifted by a constant count past the width is rejected like a 'var'
SRC=1150 && COMPERR

# a 'dat' shifted by a negative constant count is rejected like a 'var'
SRC=1151 && COMPERR

# the minimum of a 'dat' element divided by -1 wraps like the run-time code
# without the division check
SRC=1152 && EXP=1 && RUN

# a constant start of 'write' far past the end of the buffer is rejected, the
# start and the count are not added
# note: the start is the maximum of the default type of the target
if [[ $MACHINE == x86_64 ]]; then SRC=1153 && COMPERR; fi
if [[ $MACHINE != x86_64 ]]; then SRC=2330 && COMPERR; fi

# a constant compared with an inlined constant argument of a narrower
# parameter is rejected like with a variable of that type
SRC=1154 && COMPERR

# a constant compared with an inlined constant argument of a narrower
# parameter on its right is rejected like with a variable of that type
SRC=1155 && COMPERR

# the body of a 'noinline' function has its own registers, the variables base
# and the frame base are not handed out
SRC=1156 && COMPERR

# a 'dat' in a block is rejected at the 'dat' before its initializer is
# checked
SRC=1157 && COMPERR

# an include of a path longer than the system allows is rejected at the path
SRC=1158 && COMPERR

# a conversion assigned to an instance is rejected for its type
SRC=1159 && COMPERR

# 'array_length' assigned to an array is rejected, the source must be an
# array
SRC=1160 && COMPERR

# 'arrays_equal' assigned to an instance is rejected for its type
SRC=1161 && COMPERR

# a type alias without a generic type after '=' at the end of the file is
# rejected after the '='
SRC=1162 && COMPERR

# a lone utf-8 continuation byte before the token is shown as its escape
# '\xa9', four columns of the padding of the caret
SRC=1163 && COMPERR

# an array size reads its unary operators like an expression, whitespace
# after them included, and a negative size is rejected
SRC=1164 && COMPERR

# a built-in type name followed by '==' is not a bare type, it is read as a
# name
SRC=1165 && COMPERR

# a built-in type name followed by '!=' is not a bare type, it is read as a
# name
SRC=1166 && COMPERR

# a variable cannot be named like a built-in type, also when its initializer
# names the type
SRC=1167 && COMPERR

# a variable cannot be named 'int', the name of the default type
SRC=1168 && COMPERR

# a global variable cannot be named like a built-in type
SRC=1169 && COMPERR

# a variable named like a record type hides the type in its own array
# initializer
SRC=1170 && COMPERR

# a variable cannot be named like a built-in type, also when initialized with
# a string
SRC=1171 && COMPERR

# a constant named like a variable of the same block is rejected
SRC=1172 && COMPERR

# a global constant named like a global variable is rejected
SRC=1173 && COMPERR

# a global variable named like a global constant is rejected
SRC=1174 && COMPERR

# a 'dat' named like a global constant is rejected
SRC=1175 && COMPERR

# a global constant named like a 'dat' is rejected
SRC=1176 && COMPERR

# a parameter hides a constant of the generic type of its method, inlined or
# not
SRC=1177 && EXP=0 && RUN

# a variable of a method body named like a parameter that hides a constant of
# the generic type hides the parameter
SRC=6541 && COMPERR

# a constant hides a type of its name
SRC=1178 && EXP=0 && RUN

# a variable or a constant named like a function is an operand of '<'
SRC=1179 && EXP=0 && RUN

# a name followed by '(' calls the function, no value is called, so a
# constant or a variable of that name does not hide it
SRC=1180 && EXP=10 && RUN

# a constant that hides a global does not share storage with the global that
# the argument names
SRC=1181 && EXP=4 && RUN

# a constant that hides the array of a 'foo' does not share storage with its
# element
SRC=1182 && EXP=4 && RUN

# a 'dat' cannot be named like a built-in type
SRC=1183 && COMPERR

# a 'dat' named like a record type hides the type in a later initializer
SRC=1184 && COMPERR

# the innermost declaration of a name hides the others: a constant hides a
# variable, a variable a constant, a parameter a constant of the generic
# type and a constant a type
SRC=1185 && EXP=0 && RUN

# a 'bool' is not assigned to an integer variable, 'int(b)' converts it
SRC=1186 && COMPERR

# the literal 'true' is not assigned to an integer variable
SRC=1187 && COMPERR

# a 'bool' is not assigned to an 'i8' variable, though it has the same size
SRC=1188 && COMPERR

# a 'bool' is not assigned to an integer result, also in a function never
# called
SRC=1189 && COMPERR

# a 'bool' is not assigned to an integer field of a record
SRC=1190 && COMPERR

# a 'bool' is not assigned to an element of an integer array
SRC=1191 && COMPERR

# a 'bool' is not assigned to a variable initialized with a conversion
SRC=1192 && COMPERR

# a 'bool' literal is not an argument for an integer parameter
SRC=1193 && COMPERR

# a 'bool' is not a value for an integer field of a record literal
SRC=1194 && COMPERR

# a 'bool' is not an element of an integer array literal
SRC=1195 && COMPERR

# a 'bool' converted to an integer is 1 for 'true' and 0 for 'false'
SRC=1196 && EXP=2 && RUN

# a 'bool' is not an exit code, 'int(b)' converts it
SRC=1197 && COMPERR

# a constant index out of bounds is rejected also in a function that is never
# called
SRC=1198 && COMPERR

# a constant that does not fit the variable is rejected also in a function
# that is never called
SRC=1199 && COMPERR

# a constant 'array_copy' count past the end is rejected also in a function
# that is never called
SRC=1200 && COMPERR

# 'break' outside a loop is rejected also in a function that is never called
SRC=1201 && COMPERR

# 'continue' outside a loop is rejected also in a function that is never
# called
SRC=1202 && COMPERR

# an unsized array parameter has no length in a function that is never
# called, so the checks that need its length are left to the calls
SRC=1203 && EXP=0 && RUN

# a noinline function that is never called is checked like a called one
SRC=1204 && COMPERR

# a method that is never called is checked like a called one
SRC=1205 && COMPERR

# functions that nothing calls are checked without a trace: the output is the
# output of the source without them
SRC=1206 && DIFFPY

# the buffer of a sector function that is an unsized array parameter is
# checked by its calls, not in a function that is never called
if [[ $MACHINE != rv32i-qemu ]]; then SRC=1207 && EXP=0 && SDCARD=1M RUN; fi

# the buffer that 'sector_read' fills is written, not read, also a result that
# is not set yet
if [[ $MACHINE != rv32i-qemu ]]; then SRC=7001 && EXP=7 && SDCARD=1M RUN; fi

# a negative constant index is rejected also for an unsized array parameter in
# a function that is never called
SRC=1208 && COMPERR

# a negative constant start of 'write' is rejected also for an unsized array
# parameter in a function that is never called
SRC=1209 && COMPERR

# a 'bool' is not an array index, 'int(b)' converts it
SRC=1210 && COMPERR

# a nested expression that fits the fourteen x86 scratch registers only when
# computed in its memory destination: the version through a scratch register
# runs out and the other is kept
SRC=1211 && EXP=136 && RUN

# fifteen indexed arguments of an inlined call on rv32i: the version that
# folds each address into a register runs out of registers and the version
# that keeps the indexed addresses is kept
if [[ $MACHINE != x86_64 ]]; then SRC=1212 && EXP=5 && RUN; fi

# fourteen indexed arguments of an inlined call on rv32i: both versions fit,
# the footer counts the scratch registers of the kept version only
if [[ $MACHINE != x86_64 ]]; then SRC=1213 && EXP=3 && RUN; fi

# --checks=shift: the count of a shift in an 'i8' expression is compared with
# the width of 'i8' also when the expression is computed in a wider register
SRC=1214 && EXP=252 && OPTS="--checks=shift" RUN_ERR

# --checks=shift: a shift in the argument of a conversion to a narrower type
# is checked against the width of the argument, in a register and in memory
SRC=1215 && EXP=5 && OPTS="--vars=0x40000 --checks=shift" RUN

# an array copy in an inlined body on rv32i: the version that folds the
# indexed arguments into registers runs out of registers inside the copy and
# leaves no bulk registers behind
if [[ $MACHINE != x86_64 ]]; then SRC=1216 && EXP=7 && RUN; fi

# a shift in the argument of a conversion to a narrower type is computed at
# the width of the argument, in a register and in memory
SRC=1217 && EXP=102 && RUN

# a shift by a count not below 32 in the argument of a conversion to 'i32'
# is computed at 64 bits, where the low bits of the result are zero
if [[ $MACHINE == x86_64 ]]; then SRC=1218 && EXP=7 && RUN; fi

# the check of a body without its calls rejects a function that runs out of
# scratch registers there, also where its calls fit: each argument 'v' of
# 'sum' is loaded from the frame, which the call 'g(3)' folds; rv32i has the
# registers
if [[ $MACHINE == x86_64 ]]; then SRC=1219 && COMPERR; else SRC=1219 && EXP=3 && RUN; fi

# an inlined recursion that a constant argument ends is accepted when nothing
# calls it, its depth depends on the arguments of a call
SRC=1220 && EXP=4 && RUN

# a shift count wider than the width a conversion computes its argument at is
# rejected like outside a conversion
SRC=1221 && COMPERR

# a conversion to a wider type computes its argument at the width of the type,
# also where an operand reads the high bits
SRC=1222 && EXP=20 && RUN

# a conversion to a wider type computes its argument at the width of the type,
# where an inlined call's narrower result widens like any operand
SRC=1223 && EXP=40 && RUN

# --checks=overflow: the negation of a conversion is checked at the width of
# its destination at run time
SRC=1224 && EXP=249 && OPTS="--checks=overflow" RUN_ERR

# the 'n' of a 'foo' over an unsized array parameter is the length of the
# argument, also where a 'let' reads it
SRC=1225 && EXP=4 && RUN

# the 'n' of a 'foo' over an unsized array parameter is not a constant before
# a call gives the length, so a function that nothing calls is not rejected by
# it
SRC=1226 && EXP=7 && RUN

# the 'n' of a 'foo' over an unsized array parameter cannot be assigned
SRC=1227 && COMPERR

# a built-in field of a record literal set from an indexed name reads the
# indexed element
SRC=1228 && EXP=18 && RUN

# a long chain of noinline calls compiles, each body once: the script compiles
# a generated chain
SRC=1229 && DIFFPY

# a 'bool' result of a noinline call is not an integer, also when it is
# given to a register
SRC=1230 && COMPERR

# a 'bool' result of a noinline call is not an index
SRC=1231 && COMPERR

# a 'bool' result of a noinline call is not an integer argument of an inlined
# call
SRC=1232 && COMPERR

# a bare type is not a value before a word operator: 'and'
SRC=1233 && COMPERR

# a bare type is not a value before a word operator: 'or'
SRC=1234 && COMPERR

# the negation of a named 64-bit minimum is an overflow, with the check or not
if [[ $MACHINE == x86_64 ]]; then SRC=1235 && OPTS="--checks=overflow" COMPERR; fi
if [[ $MACHINE == x86_64 ]]; then SRC=1235 && COMPERR; fi

# the braced elements of an array field are written one by one, so an element
# is read before the writes of the elements after it, and an array field may
# be copied from itself
SRC=1236 && EXP=9 && RUN

# the braced elements of an array field are written one by one, an element
# written before it is read is rejected
SRC=1237 && COMPERR

# the temporary that holds the argument of a call is not named in the error
# when it does not fit in the variable storage
SRC=1238 && OPTS="--vars=16" COMPERR

# the temporary that holds the result of a call is not named in the error when
# it does not fit in the variable storage
SRC=1239 && OPTS="--vars=16" COMPERR

# a register error in an included file names the file of each location in
# the message and in the register report
SRC=1240 && COMPERR

# a result named like a parameter is rejected at the result
SRC=1241 && COMPERR

# two parameters with the same name are rejected at the second one
SRC=1242 && COMPERR

# a missing argument that would deduce a type of a generic method is reported
# as missing
SRC=1243 && COMPERR

# a string where an array is named is rejected at the string
SRC=1244 && COMPERR

# 'main' calling itself is rejected, it cannot be declared 'noinline'
SRC=1245 && COMPERR

# a parameter as an array size is not a constant
SRC=1246 && COMPERR

# an unknown name as an array size cannot be resolved
SRC=1247 && COMPERR

# a widening conversion inside a narrowing one computes at its own width
# before it is narrowed
SRC=1248 && EXP=50 && RUN

# a variable in the body of a function that repeats a parameter is rejected
SRC=1249 && COMPERR

# a variable in the body of a noinline function that repeats 'res' is
# rejected
SRC=1250 && COMPERR

# a constant in the body of a function that repeats a named result is rejected
SRC=1251 && COMPERR

# a block inside the body of a function and the element of a 'foo' may hide
# a parameter
SRC=1252 && EXP=11 && RUN

# an integer as the condition of an if is rejected
SRC=1253 && COMPERR

# an integer as the condition of an else if is rejected
SRC=1254 && COMPERR

# an integer as an element of an and in a condition is rejected
SRC=1255 && COMPERR

# an integer as a later element of an or in a condition is rejected
SRC=1256 && COMPERR

# a negated integer as a condition is rejected
SRC=1257 && COMPERR

# a parenthesized integer as a condition is rejected
SRC=1258 && COMPERR

# a bool compared with an integer literal is rejected
SRC=1259 && COMPERR

# an integer literal compared with a bool is rejected
SRC=1260 && COMPERR

# a bool compared with an integer in a condition is rejected
SRC=1261 && COMPERR

# a bool literal compared with an integer variable is rejected
SRC=1262 && COMPERR

# a comparison of a bool with an integer after an element that decides the
# condition is rejected
SRC=1263 && COMPERR

# an inlined call's narrower result widens as an operand, its unary ops
# apply at the width of the operand
SRC=1264 && EXP=7 && RUN

# a noinline call's narrower result widens as an operand, its unary ops
# apply at the width of the operand
SRC=1265 && EXP=7 && RUN

# a noinline call's narrower result assigned alone widens like an inlined
# one
SRC=1266 && EXP=1 && RUN

# a noinline call's narrower result alone as the argument of 'exit' widens
# like an inlined one
SRC=1267 && EXP=1 && RUN

# a noinline call's narrower result alone as the argument of an inlined
# call widens into a temporary of the parameter, a name would be rejected
SRC=1268 && EXP=1 && RUN

# a call into an instance whose padding lies in the elements of an array
# zeroes the whole instance before the call, the code stays small
SRC=1269 && EXP=8 && RUN

# a method of a generic type that nothing calls is checked for each instance
# like a function that nothing calls: a constant index out of bounds
SRC=1270 && COMPERR

# a constant index out of bounds names the array by its path, like the error
# about a count
SRC=1271 && COMPERR

# a constant start of a bulk operation out of bounds names the array by its
# path, like the error about a count
SRC=1272 && COMPERR

# a constant negative count of 'write' with a start computed at run time is
# rejected, like the count of 'array_copy'
SRC=1273 && COMPERR

# a constant negative count of 'read' with a start computed at run time is
# rejected, like the count of 'array_copy'
SRC=1274 && COMPERR

# a call into an instance with six gaps of padding: x86_64 zeroes the whole
# instance, rv32i each gap, and both compare equal byte by byte
SRC=1275 && EXP=8 && RUN

# a noinline function that runs out of scratch registers is rejected also when
# nothing calls it, its body is compiled the same for every call
SRC=1276 && COMPERR

# an inlined recursion in a noinline function is rejected also when nothing
# calls the function, its argument is not known at any call
SRC=1277 && COMPERR

# a noinline function without parameters that runs out of scratch registers is
# rejected also when nothing calls it
SRC=1278 && COMPERR

# a unary operator on a parameter of a noinline function passes its value to an
# inlined call
SRC=1279 && EXP=4 && RUN

# a unary operator on a parameter that names an indexed element passes its
# value to an inlined call, like one on the element itself
SRC=1280 && EXP=5 && RUN

# a unary operator on a parameter passed to an inlined call is accepted in a
# function that nothing calls
SRC=1281 && EXP=7 && RUN

# a constant count of 'array_copy' larger than the array is rejected also when
# the start is computed at run time
SRC=1282 && COMPERR

# a constant count of 'write' larger than the array is rejected also when the
# start is computed at run time
SRC=1283 && COMPERR

# a constant count of 'read' larger than the array is rejected also when the
# start is computed at run time
SRC=1284 && COMPERR

# a constant count of 'arrays_equal' larger than the arrays is rejected also
# when both starts are computed at run time
SRC=1285 && COMPERR

# a constant count of 'array_copy' larger than the arrays is rejected also when
# both starts are computed at run time
SRC=1286 && COMPERR

# a call of 'main' is rejected also in a function that nothing calls
SRC=1287 && COMPERR

# a call with more arguments than parameters and no comma between them is
# rejected at the extra argument
SRC=1288 && COMPERR

# a 'let' that reads its own name is rejected as uninitialized, also when an
# outer block has a constant of that name
SRC=1289 && COMPERR

# a 'let' that reads its own name is rejected as uninitialized, also when a
# global constant has that name
SRC=1290 && COMPERR

# a 'let' that reads its own name is rejected as uninitialized, like a 'var'
SRC=1291 && COMPERR

# a unary operator on the buffer of 'write' is rejected, the buffer is an array
SRC=1292 && COMPERR

# a unary operator on the buffer of 'read' is rejected, the buffer is an array
SRC=1293 && COMPERR

# a unary operator on an argument of an array parameter is rejected, the
# parameter takes an array
SRC=1294 && COMPERR

# a unary operator on an argument of an array parameter of a noinline function
# is rejected, the parameter takes an array
SRC=1295 && COMPERR

# a unary operator on an indexed side of a comparison applies before the
# comparison, with a constant or a run-time index, on either side
SRC=1296 && EXP=15 && RUN

# a unary operator on a side of a comparison whose address is computed, a
# parameter naming an element or a field of a noinline record parameter,
# applies before the comparison
SRC=1297 && EXP=3 && RUN

# braced elements assigned to the array they read are rejected when an element
# reads one written before it
SRC=1298 && COMPERR

# braced instances assigned to the array they read are rejected when a field
# reads an instance written before it
SRC=1299 && COMPERR

# braced elements assigned to an array at a run-time index are rejected when an
# element reads that array, any of its elements may have been written
SRC=1300 && COMPERR

# a call that is a field of an instance field reads the fields written before
# it, its argument is checked like a braced field
SRC=1301 && COMPERR

# the count of 'read' assigned to an instance is rejected like any value of a
# built-in type
SRC=1302 && COMPERR

# 'exit' assigned to an instance is rejected, it does not return a value
SRC=1303 && COMPERR

# the count of 'read' assigned to an array is rejected as a call, the source
# must be an array
SRC=1304 && COMPERR

# a condition in parentheses compared with a 'bool' is rejected at its
# comparison, it is stored in a 'bool' first
SRC=1305 && COMPERR

# a condition in parentheses on the right side of a comparison is rejected at
# its comparison
SRC=1306 && COMPERR

# a global initializer that runs out of scratch registers reports its
# registers under the frame of the global initializers
SRC=1307 && COMPERR

# a field of a global constant is rejected, a constant has no fields
SRC=1308 && COMPERR

# a field of a local constant is rejected, a constant has no fields
SRC=1309 && COMPERR

# a field whose alignment takes its offset past the storage limit is rejected
SRC=1310 && COMPERR

# a type whose size rounded up to its alignment passes the storage limit is
# rejected
SRC=1311 && COMPERR

# a string where a definition is expected is reported with its quotes
SRC=1312 && COMPERR

# a character literal where a definition is expected is reported as written
SRC=1313 && COMPERR

# a control byte in a name where a definition is expected is reported as
# an escape
SRC=1314 && COMPERR

# a call of the wrong type in a field of an instance literal is reported at the
# call
SRC=1315 && COMPERR

# a call of the wrong type in a field of a braced instance assigned to a
# variable is reported at the call
SRC=1316 && COMPERR

# 'arrays_equal' in a field of an instance literal of the wrong type is
# reported at the 'arrays_equal'
SRC=1317 && COMPERR

# a 'not' in an arithmetic operand is rejected, a condition is stored in a
# 'bool' first
SRC=1318 && COMPERR

# a 'not' on the right side of a comparison is rejected, a condition is stored
# in a 'bool' first
SRC=1319 && COMPERR

# an element of a conversion's argument wider than the first element is
# rejected like outside a conversion
SRC=1320 && COMPERR

# a conversion computes its argument at the wider of its type and the type of
# the first element, where a narrower element widens
SRC=1321 && EXP=116 && RUN

# an 'array_length' in a conversion's argument narrower than its type is
# rejected
SRC=1322 && COMPERR

# an 'array_length' in a conversion's argument to a wider type is rejected
# when the first element is narrower than 'array_length'
SRC=1323 && COMPERR

# a constant in a conversion's argument that does not fit the type of the
# first element is rejected like outside a conversion
SRC=1324 && COMPERR

# a conversion of a 'bool' to 'i8' computes the argument as a 'bool', also a
# call that returns one
SRC=1325 && EXP=3 && RUN

# a conversion to a wider type applies the unary ops of a single call at the
# width of the type
SRC=1326 && EXP=0 && RUN

# a call in a conversion to a wider type widens like any operand, also
# negated or complemented
SRC=1327 && EXP=0 && RUN

# the unary ops of a conversion apply at the width where its value is used,
# like those of a variable of its type
SRC=1328 && EXP=0 && RUN

# --checks=overflow: the negation of a conversion used at a wider width than
# its type does not overflow
SRC=1329 && EXP=0 && OPTS="--checks=overflow" RUN_ERR

# the unary ops of a conversion of a constant apply where its value is used,
# like those of a constant of its type
SRC=1330 && EXP=0 && RUN

# --checks=overflow: the negation of a conversion of a constant used at a
# wider width than its type does not overflow
SRC=1331 && EXP=0 && OPTS="--checks=overflow" RUN_ERR

# a noinline recursion that swaps a global and a local argument is checked for
# both kinds of call and ends
SRC=1332 && EXP=12 && RUN

# a chain of 100 noinline calls with an inlined call in each body is
# accepted: the script compiles a generated chain
SRC=1333 && DIFFPY

# rv32i: a product whose right operand is in 'a0', the last scratch register,
# is out of scratch registers, the helper takes its arguments in 'a0' and 'a1'
SRC=1334 && COMPERR

# the negation of a named 64-bit minimum as an element of a narrower array is
# an overflow of the negation, with the check or not
if [[ $MACHINE == x86_64 ]]; then SRC=1335 && OPTS="--checks=overflow" COMPERR; fi
if [[ $MACHINE == x86_64 ]]; then SRC=1335 && COMPERR; fi

# a folded conversion compared is a value of its type, its unary ops apply at
# that type like those of a variable
SRC=1336 && EXP=0 && RUN

# a constant argument of an inlined call compared is a value of the type of
# its parameter, its unary ops apply at that type like those of a variable
SRC=1337 && EXP=0 && RUN

# the unary ops of a conversion of a 'bool' apply at the type of the
# conversion, e.g. '-i8(b)' is -1 for a true 'b'
SRC=1338 && EXP=0 && RUN

# --checks=overflow: the body of an inlined function called in the argument of
# a conversion is checked, only the conversion's own arithmetic wraps
SRC=1339 && EXP=249 && OPTS="--checks=overflow" RUN_ERR

# a folded conversion passed to an inlined function is a value of the type of
# the parameter, its unary ops apply at that type
SRC=1340 && EXP=0 && RUN

# --checks=overflow: the negation of a folded conversion passed to an inlined
# function overflows the type of the parameter
SRC=1341 && OPTS="--checks=overflow" COMPERR

# --checks=upper: a range whose start plus count passes the signed maximum is
# out of bounds also without the lower bound check
SRC=1342 && EXP=255 && OPTS="--checks=upper" RUN_ERR

# the check of an uncalled inlined function with a result has the registers
# of a noinline body and reaches the result through an address, so an
# expression that fits the registers of 'main' is rejected
SRC=1343 && COMPERR

# the parameter of a generic type is a name like the others, not a keyword
SRC=1344 && COMPERR

# the parameter of a generic function is a name like the others, not a
# built-in function
SRC=1345 && COMPERR

# a generic parameter cannot hide a built-in type, which has no place in the
# source
SRC=1346 && COMPERR

# an indexed 'bool' operand is converted as a whole, the hint does not name
# only its array
SRC=1347 && COMPERR

# a comparison in parentheses as an arithmetic operand makes a condition, which
# is not an operand
SRC=1348 && COMPERR

# the parse of a generic instance nests in the parse that needs it, so a long
# chain of them is past the nesting limit, not a crash; an included file is
# parsed before the file that includes it, so a long chain of them adds no
# nesting: the script compiles a generated chain of each
SRC=1349 && DIFFPY

# a call in a braced literal is checked for shared storage with the field or
# the element it writes, not with the whole variable
SRC=1350 && EXP=0 && RUN

# a field read at a run-time index is not overwritten by the fields of a
# literal written before it when it is another field
SRC=1351 && EXP=4 && RUN

# a field read at a run-time index may be the field of a literal written
# before it
SRC=1352 && COMPERR

# a constant named in the 'array_length' of its own initializer is the
# uninitialized constant, not an outer array of the same name
SRC=1353 && COMPERR

# a unary operator applies to a number, not to an instance
SRC=1354 && COMPERR

# a unary operator applies to a number, not to an instance compared with an
# instance
SRC=1355 && COMPERR

# x86_64: '==' of 16 bytes compares with two 'cmpsq' and does not take 'rcx',
# the count register of 'repe cmpsq': the script prints the lines of the
# compare that name 'rcx'
if [[ $MACHINE == x86_64 ]]; then SRC=1356 && DIFFPY; fi

# a constant list whose first element is a typed constant is compared as a
# value of its type like the same list of a variable, e.g. 'i16(300) + 1'
SRC=1357 && EXP=0 && RUN

# a constant list whose first element is a typed constant is wider than a
# narrower left side like the same list of a variable
SRC=1358 && COMPERR

# a constant list whose first element is not typed and that holds a typed
# element is a value of the list's type like the same list of a variable
SRC=1359 && EXP=1 && RUN

# a constant is stored at the width of its destination: the low bits of a
# wider typed constant and an inlined argument with its unary ops
SRC=1360 && EXP=44 && RUN

# a conversion of a constant name is a value of its type like the
# conversion of a literal, also of an inlined parameter
SRC=1361 && EXP=0 && RUN

# a conversion of a constant name is wider than a narrower left side
SRC=1362 && COMPERR

# a conversion of an inlined parameter bound to a constant is wider than a
# narrower left side
SRC=1363 && COMPERR

# a folded right side of a comparison is checked as a computed one is
SRC=1364 && COMPERR

# a folded right side with an inlined parameter is checked as a computed one
# is
SRC=1365 && COMPERR

# the unary ops of a conversion apply at the width the value is used at, a
# narrower argument widens first, with and without the overflow check
SRC=1366 && EXP=0 && RUN
SRC=1366 && EXP=0 && OPTS="--checks=overflow" RUN

# the '-' of a conversion overflows at the width of its use under the
# overflow check
SRC=1367 && EXP=249 && OPTS="--checks=overflow" RUN_ERR

# the unary ops of a call in the argument of a conversion wrap under the
# overflow check, as the argument's arithmetic does
SRC=1368 && EXP=0 && OPTS="--checks=overflow" RUN

# the arguments of a call in the argument of a conversion are checked
SRC=1369 && EXP=249 && OPTS="--checks=overflow" RUN_ERR

# an instance is not a number: a whole value, an operand, an element of an
# array of instances on every target, a 'bool' destination and an index
SRC=1370 && COMPERR
SRC=1371 && COMPERR
SRC=1372 && COMPERR
SRC=1373 && COMPERR
SRC=1374 && COMPERR

# 'array_length' is a value of the default type also when it folds
SRC=1375 && COMPERR
SRC=1376 && EXP=0 && RUN

# a 'let' of a typed initializer keeps the type
SRC=1377 && COMPERR
SRC=1378 && EXP=0 && RUN

# an element of an array field of a literal is a destination of its own
SRC=1379 && EXP=0 && RUN
SRC=1380 && COMPERR

# shared storage is reported with the source text, indexes included
SRC=1381 && COMPERR
SRC=1382 && COMPERR

# a value written in parts is checked on the paths of the parts written before
# a read: a destination at a run-time index and a nested instance
SRC=1383 && EXP=0 && RUN
SRC=1384 && COMPERR
SRC=1385 && EXP=0 && RUN
SRC=1386 && COMPERR

# a part read under another name of the destination: a parameter, rejected as
# storage that may be shared, the element of a 'foo', and a local that hides
# the global
SRC=1387 && COMPERR
SRC=1388 && COMPERR
SRC=1389 && EXP=0 && RUN

# a value read under another name of the destination, the element of a 'foo':
# while it is computed, once, and a part not written yet; a noinline parameter
# is rejected as storage that may be shared
SRC=1390 && EXP=0 && RUN
SRC=1391 && EXP=0 && RUN
SRC=1392 && EXP=0 && RUN
SRC=1393 && COMPERR
SRC=1394 && COMPERR

# a typed constant and a parameter held in a register passed to a wider
# parameter are rejected like a variable
SRC=1395 && COMPERR
SRC=1396 && COMPERR

# a generic parameter hides a generic type and a type defined later
SRC=1397 && EXP=11 && RUN
SRC=1398 && EXP=6 && RUN

# an operator on a whole array; the path of an 'include' decodes its escapes
SRC=1399 && COMPERR
SRC=1400 && EXP=0 && RUN

# parentheses around an instance or an array group nothing
SRC=1401 && COMPERR
SRC=1402 && COMPERR

# a generic function or method without a body does not take the next
# definition as its body
SRC=1403 && COMPERR
SRC=1404 && COMPERR

# 'main' has no parameters, result or type parameters
SRC=1405 && COMPERR
SRC=1406 && COMPERR
SRC=1407 && COMPERR

# a 'break' or 'continue' outside a loop is rejected in code never compiled
SRC=1408 && COMPERR
SRC=1409 && COMPERR
SRC=1410 && COMPERR

# the line of an error after a blank line and a comment line
SRC=1411 && COMPERR

# a small copy takes any free register
SRC=1412 && EXP=12 && RUN

# a function named like an integer type, whose call would be a conversion
SRC=1413 && COMPERR

# a string is not a type name, a constant array size or a generic argument
SRC=1414 && COMPERR
SRC=1415 && COMPERR
SRC=1416 && COMPERR
SRC=1417 && COMPERR

# a control character in the name of an included file
SRC=1418 && COMPERR

# an error in a call that is an argument of an inlined call is called from the
# argument only
SRC=1419 && COMPERR

# a global variable is not initialized with 'read' or 'write'
SRC=1420 && COMPERR

# an unchecked division by zero ends the program: x86_64 with SIGFPE, rv32i
# with the exit code of the division panic
if [[ $MACHINE == x86_64 ]]; then SRC=1421 && EXP=136 && RUN; fi
if [[ $MACHINE != x86_64 ]]; then SRC=1421 && EXP=253 && RUN; fi

# a built-in without a value used as one, a built-in value not used
SRC=1422 && COMPERR
SRC=1423 && COMPERR
SRC=1424 && COMPERR
SRC=1425 && COMPERR

# a branch that a constant argument makes false is not compiled
SRC=1426 && EXP=7 && RUN

# a stored condition decided by a constant or an instance compare after a
# run-time element
SRC=1427 && EXP=0 && RUN

# a constant initializer with bytes that differ per call or per instance
SRC=1428 && EXP=7 && RUN

# an error in an included function keeps the frame of the call whose offsets
# in the calling file span it
SRC=1429 && COMPERR

# a declaration named like the result hides it in the definite-assignment check
SRC=1430 && EXP=11 && RUN
SRC=1431 && COMPERR

# a generic function or a method of a generic type without '('
SRC=1432 && COMPERR
SRC=1433 && COMPERR

# a function named like a type is called in an initializer
SRC=1434 && EXP=7 && RUN

# a unary operator on a name of a buffer, an array or an instance makes a
# value
SRC=1435 && COMPERR
SRC=1436 && COMPERR
SRC=1437 && COMPERR

# a path that ends at a method where an array is expected
SRC=1438 && COMPERR
SRC=1439 && COMPERR
SRC=1440 && COMPERR

# unary operators separated by whitespace
SRC=1441 && EXP=14 && RUN

# an ordering comparison of two 'bool's
SRC=1442 && COMPERR

# a definition or an include in a block, an 'else' without 'if'
SRC=1443 && COMPERR
SRC=1444 && COMPERR
SRC=1445 && COMPERR
SRC=1446 && COMPERR

# a built-in given type arguments, a type argument deduced from a built-in
SRC=1447 && COMPERR
SRC=1448 && COMPERR
SRC=1449 && COMPERR
SRC=1450 && EXP=7 && RUN

# a string where a name is expected: a parameter, a generic parameter, a
# method of a type and of a generic type, a constructor, the base of a generic
# type and an alias
SRC=1451 && COMPERR
SRC=1452 && COMPERR
SRC=1453 && COMPERR
SRC=1454 && COMPERR
SRC=1455 && COMPERR
SRC=1456 && COMPERR
SRC=1457 && COMPERR

# 'write' returns bytes while its count is in elements
SRC=1458 && DIFF

# an instance from a call or a literal is stored in a variable before it is
# compared
SRC=1459 && COMPERR
SRC=1460 && COMPERR
SRC=1461 && COMPERR

# a trailing ',' ends a braced list, not parameters, a call or type arguments
SRC=1462 && EXP=15 && RUN
SRC=1463 && COMPERR
SRC=1464 && COMPERR
SRC=1465 && COMPERR

# a global that a function uses, also through its calls, counts as an
# argument of its calls, inlined and noinline alike
SRC=1466 && COMPERR
SRC=1467 && COMPERR
SRC=1468 && COMPERR
SRC=1469 && COMPERR
SRC=1470 && COMPERR
SRC=1471 && EXP=19 && RUN

# '{}' is a whole value of a typed destination, not an operand
SRC=1472 && COMPERR
SRC=1473 && COMPERR
SRC=1474 && COMPERR
SRC=1475 && COMPERR

# a character literal is checked as it is read, like a string
SRC=1476 && COMPERR
SRC=1477 && COMPERR

# a clash of a generic method with type parameters names the generic method
SRC=1478 && COMPERR
SRC=1479 && COMPERR
SRC=1480 && COMPERR
SRC=1481 && COMPERR

# an array parameter with a size, parentheses around an array that is
# copied, a value hiding a type before '{'
SRC=1482 && COMPERR
SRC=1483 && COMPERR
SRC=1484 && COMPERR
SRC=1485 && COMPERR

# a path goes on across whitespace and line ends, a name follows each '.'
SRC=1486 && EXP=3 && RUN
SRC=1487 && COMPERR

# an unknown name in deduction, an inlined recursion that runs out of
# registers
SRC=1488 && COMPERR
SRC=1489 && COMPERR

# a message quotes a control byte as an escape
SRC=1490 && COMPERR

# a failed check in an included file names that file
SRC=1491 && EXP=255 && RUN_ERR

# a parenthesized 'and' is not an operand, a bare type name with an arithmetic
# operator is not a number
SRC=1492 && COMPERR
SRC=1493 && COMPERR
SRC=1494 && COMPERR

# an error found after the parse of an instance names what made the instance
SRC=1495 && COMPERR
SRC=1496 && COMPERR

# a duplicate generic method without an alias, a type named like a built-in,
# a generic result deduced from a built-in destination
SRC=1497 && COMPERR
SRC=1498 && COMPERR
SRC=1499 && EXP=100 && RUN
SRC=1500 && COMPERR

# a generic sees only the definitions before it, like a plain body
SRC=1501 && COMPERR
SRC=1502 && COMPERR
SRC=1503 && COMPERR
SRC=1504 && COMPERR
SRC=1505 && COMPERR
SRC=1506 && EXP=23 && RUN

# an overlap a noinline body sees itself is protected, not rejected
SRC=1507 && EXP=236 && RUN

# a far frame address of a noinline call is lowered through a scratch
# register that is not the register of the receiver address
if [[ $MACHINE == x86_64 ]]; then SRC=1508 && EXP=6 && OPTS="--vars=0x100000000" RUN; fi

# unary operators without a value are not an array size
SRC=1509 && COMPERR

# a string whose text names a built-in type is a string, not the type
SRC=1510 && COMPERR

# a buffer with an operator is not an array, also when it names a 'let'
SRC=1511 && COMPERR

# the parameters of a generic function end with ')', checked at the definition
SRC=1512 && COMPERR

# a constant that is a small value shifted left is loaded as llvm loads it
SRC=1513 && EXP=9 && RUN

# a type parameter bound to a built-in type converts like the type and alone
# is its zero value
SRC=1514 && EXP=5 && RUN
SRC=1515 && EXP=6 && RUN

# a generic result is deduced from a 'bool' destination, a variable, a field
# or a parameter
SRC=1516 && EXP=5 && RUN

# a control byte in the quoted source line is shown as an escape and the
# caret stays under the token
SRC=1517 && COMPERR

# rv32i: 'i64' is not available, also in a field that is only copied, in an
# array that is only written out and alone as a zero value
if [[ $MACHINE != x86_64 ]]; then SRC=1518 && COMPERR; fi
if [[ $MACHINE != x86_64 ]]; then SRC=1519 && COMPERR; fi
if [[ $MACHINE != x86_64 ]]; then SRC=1520 && COMPERR; fi

# a 'bool' array is a buffer of bytes like a record with 'bool' fields
SRC=1521 && DIFF

# a value cannot be named like a built-in type, it would hide the type only
# in some places
SRC=1522 && COMPERR

# an inlined recursion that ends at compile time but nests too deep is not
# said to be endless
SRC=1523 && COMPERR

# a comparison where a number is expected is reported at the comparison, in a
# conversion, an index or an assignment
SRC=1524 && COMPERR
SRC=1525 && COMPERR
SRC=1526 && COMPERR

# an 'if' without a condition is reported as such
SRC=1527 && COMPERR

# a 'return' takes no value, the value after it is not a statement
SRC=1528 && COMPERR

# a number followed by '(' is not a call
SRC=1529 && COMPERR

# an unknown function in an argument that a generic call deduces from is
# reported as a function
SRC=1530 && COMPERR

# a string is not an argument of a built-in, like of a function
SRC=1531 && COMPERR

# a field of a call result is read from a variable, the call is stored first
SRC=1532 && COMPERR

# a method of a generic type is checked for a valid name at its definition,
# also when no alias makes an instance
SRC=1533 && COMPERR

# a constant count with a constant start is checked at compile time, its
# range is not checked again at run time; the range of a run-time start is
# checked once
SRC=1534 && DIFFPY

# a condition stored in an inlined result that a later element reads, the
# result is written after all elements are read
SRC=1535 && EXP=4 && RUN

# a constant addend of a run-time index whose bytes pass the 32-bit address
# range goes into the displacement, addresses wrap at the width of the target
SRC=1536 && EXP=7 && OPTS="" RUN

# a generic type and its base see only the constants defined before them,
# like a generic function
SRC=1537 && COMPERR
SRC=1538 && COMPERR

# a nested last field covers the padding after the instance that holds it,
# like the last element, so assigning every field sets the result
SRC=1539 && EXP=14 && RUN

# a constant count 0 compares nothing, a start at the end of the array is
# accepted like in 'array_copy' and 'write'
SRC=1540 && EXP=5 && RUN

# a variable is not named like a type parameter, here bound to a built-in type,
# which it would hide only in some places, e.g. 'U(v)' still converts
SRC=1541 && COMPERR

# a type parameter of a method of a generic type is not named like a
# constant parameter of the type, see 1064 for a type parameter
SRC=1542 && COMPERR

# the type parameters of 'main' are rejected where it is defined, before a
# later definition of 'main'
SRC=1543 && COMPERR

# the parameters of a generic function or of a method of a generic type are
# read like those of a function at the definition, also without an instance
SRC=1544 && COMPERR
SRC=1545 && COMPERR

# the unary operators of an array size apply like in an expression, with or
# without whitespace after them
SRC=1546 && EXP=6 && RUN

# a character literal that does not fit is quoted once in the message, it
# brings its own quotes
SRC=1547 && COMPERR

# a receiver is read with the '.' on the next line, like where the '.' follows
# the type, so a built-in type gets the message of a method
SRC=1548 && COMPERR

# a field or parameter type with type arguments is not a type, an instance is
# named first
SRC=1549 && COMPERR
SRC=1550 && COMPERR

# 'bool' has no conversion, a comparison makes a 'bool'
SRC=1551 && COMPERR

# a method of a call result is called on a variable, the result is stored
# first, like for a field
SRC=1552 && COMPERR

# an array size is a constant expression, a built-in that folds is one
SRC=1553 && EXP=5 && RUN

# a generic parameter hides a global variable of its name
SRC=1554 && EXP=8 && RUN

# a generic parameter hides a global constant of its name, 'U(5)' converts
SRC=1555 && EXP=8 && RUN

# a generic parameter hides a global defined after it too, the order of the
# definitions does not matter
SRC=1556 && EXP=7 && RUN

# a function reached only by the check of an uncalled function is checked on
# its own, 'g<i8>' takes nothing from a call
SRC=1557 && COMPERR

# 'read' fills its buffer without reading it, the result is set only in part
SRC=1558 && COMPERR

# a statement does not start with a character literal
SRC=1559 && COMPERR

# a statement does not start with 'true' or 'false'
SRC=1560 && COMPERR

# a character literal with a unary operator is quoted once in the message
SRC=1561 && COMPERR

# a character literal as a condition is quoted once in the message
SRC=1562 && COMPERR

# a character literal of two escapes holds more than one character
SRC=1563 && COMPERR

# an assignment to a constant is rejected where it is parsed, before an error
# that a later definition has
SRC=1564 && COMPERR

# a type parameter bound to 'bool' has no conversion like 'bool'
SRC=1565 && COMPERR

# a type is not called, an instance is made with '{...}'
SRC=1566 && COMPERR

# a built-in type of another type than the destination is not its zero value
SRC=1567 && COMPERR

# a type is not an operand, also after an operator
SRC=1568 && COMPERR

# a result that is a variable the compiler added is not named in the message
SRC=1569 && COMPERR

# the ',' of a call of a function without parameters is not a trailing one
SRC=1570 && COMPERR

# the built-in fields of an instance value with unary operators are computed
# like any value, in a scratch register when that is shorter
SRC=1571 && EXP=6 && RUN

# a type parameter of a method of a generic type is checked at the definition,
# also without an instance of the type
SRC=1572 && COMPERR

# a type parameter of a method of a generic type has the kind 'type'
SRC=1573 && COMPERR

# a constructor of a generic type has no type parameters, also without an
# instance of the type
SRC=1574 && COMPERR

# a raw control byte in a literal is echoed escaped in the assembly comments,
# a raw NUL ends a line for nasm
SRC=1575 && EXP=3 && RUN

# a generic function may be named like a type, like a plain function, and is
# called with deduced or explicit type arguments
SRC=1576 && EXP=34 && RUN

# a character literal in a message is not quoted again
SRC=1577 && COMPERR

# a character literal argument in a message is not quoted again
SRC=1578 && COMPERR

# a type parameter in a message names the type it is bound to
SRC=1579 && COMPERR

# a built-in type is a type, not a value, also before a '{'
SRC=1580 && COMPERR

# the array of a built-in is not a call
SRC=1581 && COMPERR

# the array of a built-in is not a type
SRC=1582 && COMPERR

# the array of 'foo' is not a function
SRC=1583 && COMPERR

# a number has no field
SRC=1584 && COMPERR

# a method that is not generic takes no type arguments
SRC=1585 && COMPERR

# an array size that names a type says so
SRC=1586 && COMPERR

# an array size is an integer, not a 'bool'
SRC=1587 && COMPERR

# an array size that names a function says so
SRC=1588 && COMPERR

# an array size is a constant expression, also in a field
SRC=1589 && EXP=8 && RUN

# a read of an element that an array field literal zeroed before it
SRC=1590 && COMPERR

# a read of a field that a record field literal zeroed before it
SRC=1591 && COMPERR

# a read of a field that a zero value '{}' wrote before it
SRC=1592 && COMPERR

# a read of a field that an element literal of an array zeroed before it
SRC=1593 && COMPERR

# a read of an element that an array of records field zeroed before it
SRC=1594 && COMPERR

# the remaining elements are zeroed after the listed ones, which read them first
SRC=1595 && EXP=4 && RUN

# a type parameter of a method of a generic type hides a global defined after
# it
SRC=1596 && EXP=6 && RUN

# a type parameter is not named like its function, also when bound to a user
# type
SRC=1597 && COMPERR

# a type parameter is not named like a parameter, also when bound to a built-in
SRC=1598 && COMPERR

# a type parameter is not named like the result
SRC=1599 && COMPERR

# a type parameter of a method of a generic type is not named like the method
SRC=1600 && COMPERR

# a generic function that is not a method has no 'self' result
SRC=1601 && COMPERR

# parentheses around a single name group nothing
SRC=1602 && COMPERR

# parentheses after a unary operator around a single name group nothing, the
# operator applies to the name
SRC=1603 && COMPERR

# parentheses around a parenthesized list group nothing
SRC=1604 && COMPERR

# parentheses around a single call group nothing
SRC=1605 && COMPERR

# parentheses around a single condition group nothing
SRC=1606 && COMPERR

# parentheses after a 'not' around a single condition group nothing
SRC=1607 && COMPERR

# parentheses around a parenthesized condition group nothing
SRC=1608 && COMPERR

# parentheses group an operation: a unary operator, a binary operator, a
# comparison, a 'not' or a connective, also around a whole value
SRC=1609 && EXP=4 && RUN

# a parameter bound to a computed argument passed on as a name has the type of
# the parameter it is passed to, as a variable, inlined or 'noinline'
SRC=1610 && COMPERR
SRC=1611 && COMPERR

# a call that writes the destination of the arithmetic it is in keeps the
# destination unwritten until the value is computed, inlined or 'noinline'
SRC=1612 && EXP=1 && RUN
SRC=1613 && EXP=1 && RUN

# a call that reads the destination of the arithmetic it is in reads it before
# the statement writes it, inlined or 'noinline'
SRC=1614 && EXP=6 && RUN
SRC=1615 && EXP=6 && RUN

# a call in a value written in parts that reads a part written before it,
# inlined or 'noinline'
SRC=1616 && COMPERR
SRC=1617 && COMPERR

# an argument that a call in a later argument may write is rejected, evaluation
# is left to right, inlined or 'noinline'
SRC=1618 && COMPERR
SRC=1619 && COMPERR

# a side of a comparison that a call on the other side may write is rejected,
# inlined or 'noinline'
SRC=1620 && COMPERR
SRC=1621 && COMPERR

# an operand of arithmetic that a call in a later operand writes is read
# before the call, also the destination named again
SRC=1622 && EXP=1 && RUN

# an array of 'arrays_equal' or the source of 'array_copy' that the call of the
# count may write is rejected
SRC=1623 && COMPERR
SRC=1624 && COMPERR

# the buffer that 'read' fills may be written by the call of its count, the
# buffer is written after the count
SRC=1625 && EXP=7 && RUN

# a call in a value written in parts that writes a part written before it
SRC=1626 && COMPERR

# an inlined recursion ends at compile time where a constant argument makes its
# 'return' always taken, the code after it is not compiled
SRC=1627 && EXP=6 && RUN

# a result set only in a branch whose condition is a constant true is set on
# every path
SRC=1628 && EXP=2 && RUN

# an 'if' without a final 'else' does not set the result on every path, also
# when a branch before it has a constant false condition
SRC=1629 && COMPERR

# the condition of a parameter of an inlined function is not known where the
# function is written, the result is not set on every path
SRC=1630 && COMPERR

# an 'if' whose every branch returns ends the path; a constant false branch
# runs no code
SRC=1631 && EXP=7 && RUN

# the arrays of 'array_copy' are computed before the count, which reads what
# a call in an array argument wrote
SRC=1632 && EXP=3 && RUN

# the arrays of 'arrays_equal' are computed before the count, which reads what
# a call in an array argument wrote
SRC=1633 && EXP=0 && RUN

# the buffer of 'write' is computed before the count, which reads what a call
# in the buffer argument wrote
SRC=1634 && DIFF

# a call in an array argument of 'array_copy' that writes nothing the count
# reads gives the left-to-right result
SRC=1635 && EXP=8 && RUN

# two strings with the same bytes share one read-only constant, however their
# escapes spell them; above 16 B a string is copied from read-only data, each
# starts a word as rv32i lays a constant out from where in a word it is stored
# (listing in 'test-cli.sh')
SRC=1636 && DIFF

# a statement after an 'if' whose every branch returns is not reached
SRC=1637 && COMPERR

# a statement after a 'loop' without 'break' is not reached
SRC=1638 && COMPERR

# a loop whose 'break' folds away for a constant argument is not left, the
# code after it and after the call is not compiled; the parse cannot tell
SRC=1639 && EXP=7 && RUN

# a 'let' of a typed value is a constant of its type
SRC=1640 && EXP=5 && RUN

# an index that is a typed constant is checked at compile time
SRC=1641 && COMPERR

# a 'let' of a 'bool' is a constant 'bool'
SRC=1642 && EXP=2 && RUN

# a conversion folds its argument like a list at its width
SRC=1643 && EXP=35 && RUN

# 'array_copy' checks its arguments in the order 'arrays_equal' does: a
# source that the count may write is reported before the element types
SRC=1644 && COMPERR

# a bare type is a zero value, an '=' after it is not an operator
SRC=1645 && COMPERR

# a bare user type is a zero instance, a '!' after it is not an operator
SRC=1646 && COMPERR

# a '{}' is a whole value, an '=' after it is not an operator
SRC=1647 && COMPERR

# a '{}' is a whole value, a '!' after it is not an operator
SRC=1648 && COMPERR

# a bare type is a zero value, a '~' after it is a prefix, not an operator
SRC=1649 && COMPERR

# a bare user type is a zero instance, a '~' after it is not an operator
SRC=1650 && COMPERR

# a type argument is a type name, an array parameter is written 'a T[]'
SRC=1651 && COMPERR

# a stored condition whose last element folds stores its value without a
# branch at its end
SRC=1652 && EXP=7 && RUN

# a call outside a function is rejected where it is parsed, before its
# arguments
SRC=1653 && COMPERR

# a discarded result is rejected where it is parsed, also in a branch that is
# not compiled
SRC=1654 && COMPERR

# the buffer of an io built-in is read like the array of 'array_length': a type
# is not an array
SRC=1655 && COMPERR

# the buffer of an io built-in is read like the array of 'array_length': a call
# is not an array
SRC=1656 && COMPERR

# the buffer of an io built-in is an array where it is parsed, also in a branch
# that is not compiled
SRC=1657 && COMPERR

# a rule that needs no argument holds in a branch that a constant argument of
# an inlined call folds away
SRC=1658 && COMPERR

# a guard on a parameter is not folded without the call, a constant argument
# folds the branch away with its division by zero; 8307 has the run-time guard
SRC=1659 && EXP=3 && RUN

# the indexes of a destination are computed before the value: the call in the
# index writes 'i' before the value reads it
SRC=1660 && EXP=6 && RUN

# a call in a value stored to memory compiles in place, without the
# temporary that a version through a scratch register would take
SRC=1661 && EXP=3 && RUN

# a 'bool' call result is not a number, at the parse, so also in a
# branch that folds away
SRC=1662 && COMPERR

# 'arrays_equal' is a 'bool', not a number, at the parse, so also in a
# branch that folds away
SRC=1663 && COMPERR

# an instance call result is not a number, at the parse, so also in a
# branch that folds away
SRC=1664 && COMPERR

# an instance is not a condition, at the parse, so also in a branch that
# folds away
SRC=1665 && COMPERR

# a surplus argument of 'array_length' is reported as its argument count
SRC=1666 && COMPERR

# a conversion without its argument is reported as its argument count
SRC=1667 && COMPERR

# a surplus argument of a conversion is reported as its argument count
SRC=1668 && COMPERR

# a surplus argument of 'arrays_equal' is reported as its argument count
SRC=1669 && COMPERR

# a trailing ',' after the argument of a built-in is the error of a call
SRC=1670 && COMPERR

# a narrower integer from a call result widens into a wider destination like
# a name, inlined and noinline, a negative value keeps its sign
SRC=1671 && EXP=1 && RUN

# code that a constant condition skips holds the compile rules, e.g. a whole
# array is no number in a branch that never runs
SRC=1672 && COMPERR

# the else after a branch that always runs holds the compile rules, e.g. the
# element types of 'array_copy'
SRC=1673 && COMPERR

# an operand after a constant that decides an 'and' list holds the compile
# rules, e.g. the element types of 'arrays_equal'
SRC=1674 && COMPERR

# the code after an inlined call that leaves on every path holds the
# compile rules
SRC=1675 && COMPERR

# the check of a body without its call goes on after an inlined recursion
# that no constant ends, the code after it is checked
SRC=1676 && COMPERR

# a built-in without '(' is rejected as a missing '(' where a value is
# parsed: an operand and an initializer
SRC=1677 && COMPERR
SRC=1678 && COMPERR

# a comparison that folds is checked like one that is compiled, also the
# initializer of a 'let', which is never compiled: a constant that does not
# fit, a wider typed side, and inside an 'or' list
SRC=1679 && COMPERR
SRC=1680 && COMPERR
SRC=1681 && COMPERR

# a result of an inlined call that its body passes to a 'mut' parameter has
# storage, also when the destination is a register: the write of a noinline
# callee is kept, and a read before a later call sees it like that of a
# variable
SRC=1682 && EXP=11 && RUN
SRC=1683 && EXP=12 && RUN
SRC=1684 && EXP=2 && RUN

# an inlined call makes the temporaries of its arguments in argument order,
# like a noinline one: a call in an earlier argument runs first
SRC=1685 && EXP=55 && RUN
SRC=1686 && EXP=77 && RUN

# the start element of a bulk operand, e.g. 'g[1]' of 'array_copy(s, g[1],
# 3)', reaches to the end of the array: the order, the shared-storage and the
# definite-assignment checks see the elements after it
SRC=1687 && EXP=6 && RUN
SRC=1688 && EXP=1 && RUN
SRC=1689 && COMPERR
SRC=1690 && COMPERR
SRC=1691 && COMPERR

# a call of a generic function hidden by a value is still its call
SRC=1692 && EXP=1 && RUN

# a call writes of a 'mut' argument what its body writes: an earlier read of
# another field is accepted
SRC=1693 && EXP=29 && RUN

# two arguments may name the same storage when the parts the body reaches of
# them are disjoint or only read
SRC=1694 && EXP=34 && RUN
SRC=1695 && COMPERR

# a 'let' folded at its type wraps without the overflow check, the compile
# folds it the same way
SRC=1696 && EXP=0 && OPTS="--checks=upper" RUN
SRC=1697 && OPTS="--checks=overflow" COMPERR

# an expression stored to memory that calls an inlined function: a deep chain
# compiles in milliseconds, a choice inside a version takes its first (not
# with '--versions=nested' or 'last')
SRC=1698 && EXP=48 && RUN

# a generic instance cannot call back the function whose body instantiates it,
# directly or through a method of a type argument
SRC=1699 && COMPERR
SRC=1700 && COMPERR

# a version that runs out of registers inside an inlined body leaves the code
# after the call reached
if [[ $MACHINE != x86_64 ]]; then SRC=1701 && EXP=3 && RUN; fi

# a type is smaller than what the target addresses, rv32i rejects a type of
# 4 GiB that x86_64 accepts
if [[ $MACHINE == x86_64 ]]; then SRC=1702 && EXP=0 && RUN; fi
if [[ $MACHINE != x86_64 ]]; then SRC=1702 && COMPERR; fi
if [[ $MACHINE == x86_64 ]]; then SRC=1703 && EXP=0 && RUN; fi
if [[ $MACHINE != x86_64 ]]; then SRC=1703 && COMPERR; fi

# a 'bool' constant is no number for the constant parameter of a generic type
SRC=1704 && COMPERR

# a call hidden by a constant of its name still tells its type to a deduction
SRC=1705 && EXP=8 && RUN

# a missing body is reported at the keyword of the next definition
SRC=1706 && COMPERR

# the arrays of 'array_copy' are computed before the count, a call in an array
# argument reads what a call in the count writes later
SRC=1707 && EXP=5 && RUN

# the arrays of 'arrays_equal' are computed before the count, a call in an
# array argument reads what a call in the count writes later
SRC=1708 && EXP=1 && RUN

# the buffer of 'write' is computed before the count, a call in the buffer
# argument reads what a call in the count writes later
SRC=1709 && DIFF

# the arrays of 'array_copy' are computed before the count, a call in the
# count reads what a call in an array argument wrote
SRC=1710 && EXP=5 && RUN

# a noinline call computes the address of a place in the order of the
# arguments: the call in the index of 'v[w()]' writes 'g' before the later
# argument reads it
SRC=1711 && EXP=214 && RUN

# a noinline call computes the address of a place in the order of the
# arguments: the call in the index of 'v[h()]' reads 'g' before the call in
# the later argument writes it
SRC=1712 && EXP=10 && RUN

# the address of a place with a run-time index is held in a register across a
# later argument that calls a noinline function, and the callee writes through
# it
SRC=1713 && EXP=42 && RUN

# a method name without '(' at the end of a line is reported at the name, not
# at the next line
SRC=1714 && COMPERR

# the length of an element's array is folded, an index in the argument of
# 'array_length' must be a constant: the call in 'm[f()]' would not run
SRC=1715 && COMPERR

# a constant index in the argument of 'array_length' is checked against its
# array like any other
SRC=1716 && COMPERR

# a 'bool' element that starts a line keeps the whitespace and comments before
# it in the reproduced source, as a number does
SRC=1717 && EXP=3 && RUN

# 'array_length' without '(' at the end of a line is reported at the next
# token, on the next line
SRC=1718 && COMPERR

# a block that is not reached is reported at its '{', after the comments
# before it
SRC=1719 && COMPERR

# a 'foo' whose count an inlined call folds to 0 skips its body like a branch
# that folds to false: the division by the count is not checked there
SRC=1720 && EXP=5 && RUN

# a 'foo' with a constant count of 0 outside an inlined call still checks its
# body, as a branch that folds to false does
SRC=1721 && COMPERR

# a 'dat' after an included file that declares a variable and after a 'let'
# of an array
SRC=1722 && EXP=104 && RUN

# a whole array of instances assigned to a number is rejected as an array that
# must be indexed, before its type is asked
SRC=1723 && COMPERR

# a whole array of instances as an index is rejected as an array that must be
# indexed
SRC=1724 && COMPERR

# a whole array of instances as an element of an array literal is rejected as
# an array that must be indexed
SRC=1725 && COMPERR

# a whole array given to a narrower number is rejected as an array that must be
# indexed, not as narrowed
SRC=1726 && COMPERR

# rv32i: an inlined recursion that runs out of registers in one version only
# keeps the other version, the error of the dropped one does not end the
# compile
if [[ $MACHINE != x86_64 ]]; then SRC=1727 && EXP=108 && RUN; fi

# code that a constant condition skips in 'main' is checked with the registers
# it would have if it ran, not with those of a noinline body
SRC=1728 && EXP=1 && RUN

# a constant count of 0 still evaluates both paths: the calls in their indexes
# run
SRC=1729 && EXP=12 && RUN

# a run-time start past the end of the array is rejected at run time also with
# a constant count of 0
SRC=1730 && EXP=255 && RUN_ERR

# the run-time index of an element on the path of a constant count of 0 is
# checked
SRC=1731 && EXP=255 && RUN_ERR

# an inlined count that folds to 0 evaluates the paths as a noinline call does
SRC=1732 && EXP=1 && RUN

# the end of an array, where a range may start, is out of bounds for an element
# compared as a whole value
SRC=1733 && COMPERR

# an inlined call that never returns in a later element of an 'or' does not end
# the statement: the short circuit of 'x > 0' reaches the code after it
SRC=1734 && EXP=9 && RUN

# the statements after a list whose later element never returns are compiled
# in a noinline body
SRC=1735 && EXP=6 && RUN

# an inlined loop without 'break' in a later element of an 'and' does not end
# the statement
SRC=1736 && EXP=9 && RUN

# the padding of a call result is zeroed after the arguments are computed: the
# whole instance is zeroed for its 5 gaps on x86_64, the argument reads the
# destination first
SRC=1737 && EXP=43 && RUN

# the padding of a call result is zeroed after the arguments are computed, on
# both targets the whole instance for its 10 gaps; inlined and noinline, the
# result an element of a literal
SRC=1738 && EXP=86 && RUN

# a list in the initializer of a global that a constant decides: the elements
# after it are skipped, outside of any function
SRC=1739 && EXP=4 && RUN

# the skipped elements of a list in the initializer of a global are checked as
# in 'main'
SRC=1740 && COMPERR

# lists with run-time elements in the initializers of globals, one with a
# constant element that does not decide it
SRC=1741 && EXP=3 && RUN

# the arguments of 'array_copy', 'arrays_equal' and 'write' are computed in
# their order, the count after the arrays and the buffer
SRC=1742 && DIFF

# the start of a range is checked after the count: the division by zero in the
# count fails before the bounds check
SRC=1743 && EXP=253 && OPTS="--checks=noub" RUN_ERR

# the start of a range is checked after the count: the call in the count exits
# before the bounds check fails
SRC=1744 && EXP=7 && OPTS="--checks=noub" RUN_ERR

# ranges that end at the length of the arrays, a start at the length with a
# count of 0
SRC=1745 && OPTS="--checks=noub" DIFF

# a run-time start with a constant count past the end fails the bounds check
SRC=1746 && EXP=255 && RUN_ERR

# a keyword before '(' in the argument of a generic call is not a call
SRC=1747 && EXP=4 && RUN

# a constant index past the end in a write of a result is reported as out of
# bounds before the check of the result
SRC=1748 && COMPERR

# a constant index past the end in an argument is reported as out of bounds
# before the check of shared storage
SRC=1749 && COMPERR

# 'self' deduces the type argument of a generic call
SRC=1750 && EXP=10 && RUN

# a constant count with a run-time start into an array parameter
SRC=1751 && EXP=14 && OPTS="--checks=noub" RUN

# a constant start with a run-time count into an array parameter
SRC=1752 && EXP=7 && OPTS="--checks=noub" RUN

# a noinline call in skipped code checks the body with its array lengths
SRC=1753 && COMPERR

# a noinline call in a function that nothing calls checks the body with its
# array lengths
SRC=1754 && COMPERR

# the bodies that only skipped code and the checks without calls ask for are
# checked, not emitted; a length unknown there is checked unknown
SRC=1755 && EXP=7 && RUN

# an array is not a condition
SRC=1756 && COMPERR

# under the division check a constant minimum divided by -1 is rejected
SRC=1757 && OPTS="--checks=division" COMPERR

# the minimum divided by -1 in a 'dat' is rejected under the division check
SRC=1758 && OPTS="--checks=noub" COMPERR

# the 64-bit minimum divided by -1 is rejected also without checks
# note: rv32i has no 64-bit type
if [[ $MACHINE == x86_64 ]]; then SRC=1759 && COMPERR; fi

# a function named like a type and a method of that type have labels of
# their own
SRC=1760 && EXP=27 && RUN

# a method inlined in the main file and a function inlined at the same line
# and column of an included file have labels of their own
SRC=1761 && EXP=9 && RUN

# a condition that never returns ends the path of the 'if'
SRC=1762 && EXP=5 && RUN

# the paths after an 'else if' condition that never returns are not reached
SRC=1763 && EXP=5 && RUN

# a 'foo' count that never returns ends the path
SRC=1764 && EXP=5 && RUN

# an inlined recursion ended by a condition that never returns
SRC=1765 && EXP=3 && RUN

# a 'foo' whose constant count runs a body that never returns ends the path
SRC=1766 && EXP=5 && RUN

# a 'continue' in skipped code does not reach the counter step of a 'foo'
SRC=1767 && EXP=5 && RUN

# a 'continue' reaches the counter step of a 'foo' whose body never returns
SRC=1768 && EXP=7 && RUN

# the methods of an alias's levels are made in the order they are defined:
# a method of the base calls one of the alias's level defined before it
SRC=1769 && EXP=7 && RUN

# the methods of an alias's levels are made in the order they are defined:
# a method does not see one of another level defined after it
SRC=1770 && COMPERR

# a type parameter of a function is checked as a name before its kind: a
# keyword
SRC=1771 && COMPERR

# a type parameter of a function is checked as a name before its kind: a
# quote in the name
SRC=1772 && COMPERR

# code that a compile skips is held to '--vars' as if it ran
SRC=1773 && COMPERR

# a typed constant on the left of a comparison compares as an immediate on the
# right when it fits, at the left side's width where it does not
SRC=1774 && EXP=0 && RUN

# the body of a generic type is skipped to its '}': a closer without an opener
# ends the skip early
SRC=1775 && COMPERR

# the body of a generic function is skipped to its '}': a closer without an
# opener ends the skip early
SRC=1776 && COMPERR

# the body of a generic type is skipped to its '}': a closer that does not
# close the last open bracket ends the skip
SRC=1777 && COMPERR

# the operand of a bulk operation that is not an array is quoted as written
SRC=1778 && COMPERR

# --checks=overflow: an increment at the maximum overflows
SRC=1779 && EXP=249 && OPTS="--checks=overflow" RUN_ERR

# --checks=overflow: a decrement at the minimum overflows
SRC=1780 && EXP=249 && OPTS="--checks=overflow" RUN_ERR

# --checks=overflow: increments and decrements up to the limits
SRC=1781 && EXP=0 && OPTS="--checks=overflow" RUN

# a first element with unary ops that reads the destination computes in place
SRC=1782 && EXP=0 && OPTS="--checks=noub" RUN

# a name alone as a statement is reported at the next token, also when it
# is on a later line
SRC=1783 && COMPERR

# a value of a type with all its fields and no closing '}'
SRC=1784 && COMPERR

# --checks=overflow: 32 bit add and subtract with large constants and memory
# operands up to the limits
SRC=1785 && EXP=0 && OPTS="--checks=overflow" RUN

# --checks=overflow: a 32 bit add of a large constant past the maximum
SRC=1786 && EXP=249 && OPTS="--checks=overflow" RUN_ERR

# a 'bool' result passed to the call that writes it shares storage
SRC=1787 && COMPERR

# --checks=upper: a range end below the minimum fails on every target
SRC=1788 && EXP=255 && OPTS="--checks=upper" RUN_ERR

# a keyword where a value is expected
SRC=1789 && COMPERR

# a keyword as a later parameter name is reported where it is read
SRC=1790 && COMPERR

# a keyword as a parameter name of a generic function nothing calls
SRC=1791 && COMPERR

# a string where a built-in takes an array
SRC=1792 && COMPERR

# a constant 'let' checks the operands after the one that decides the list
SRC=1793 && COMPERR

# a constant 'let' checks a zero divisor after the one that decides the list
SRC=1794 && COMPERR

# a global constant 'let' checks the operands after the one that decides it
SRC=1795 && COMPERR

# a type at the start of a statement is not a value
SRC=1796 && COMPERR

# an instance literal at the start of a statement is not a value
SRC=1797 && COMPERR

# a constant 'let' in nested loops that hold every scratch register
SRC=1798 && EXP=3 && RUN

# a constant 'bool' argument of an inlined call checks its skipped elements
SRC=1799 && COMPERR

# a constant 'bool' argument of a noinline call checks its skipped elements
SRC=1800 && COMPERR

# a 'dat' past the memory the target addresses, then one past the storage limit
SRC=1801 && COMPERR

# a 'dat' past the memory the target addresses before it is placed
SRC=1802 && COMPERR

# a constant 'let' reads no unset result in its skipped elements
SRC=1803 && COMPERR

# a condition false at the parse reads no unset result in its skipped elements
SRC=1804 && COMPERR

# 'true' followed by '(' is not a call
SRC=1805 && COMPERR

# a 'dat' checks the elements of a condition after the one that decides it
SRC=1806 && COMPERR

# a 'dat' checks the skipped elements of a condition in an array literal
SRC=1807 && COMPERR

# a 'dat' checks the skipped elements of a condition in a field
SRC=1808 && COMPERR

# a constant start of 'write' before the array with a count known at run time
SRC=1809 && COMPERR

# a constant start of 'read' past the array with a count known at run time
SRC=1810 && COMPERR

# a branch false at the parse reads no unset result
SRC=1811 && COMPERR

# a condition after a branch true at the parse reads no unset result
SRC=1812 && COMPERR

# a 'return' in a branch false at the parse checks the result
SRC=1813 && COMPERR

# a statement after an 'exit' in a branch false at the parse is not reached
SRC=1814 && COMPERR

# 'void' has no conversion, also alone as a statement
SRC=1815 && COMPERR

# an array literal is not an argument of an array parameter
SRC=1816 && COMPERR

# data of the whole rv32i address space is rejected where it is declared
if [[ $MACHINE != x86_64 ]]; then SRC=1817 && COMPERR; fi

# data of the whole x86_64 address space is rejected where it is declared
if [[ $MACHINE == x86_64 ]]; then SRC=1818 && COMPERR; fi

# an error in a branch that runs is reported before one in a later skipped branch
SRC=1819 && COMPERR

# 'bool' has no conversion, also where the argument deduces a type
SRC=1820 && COMPERR

# 'void' is not a type of a value, also where the argument deduces a type
SRC=1821 && COMPERR

# a type wider than rv32i is reported at the conversion of a deducing argument
if [[ $MACHINE != x86_64 ]]; then SRC=1822 && COMPERR; fi

# a character literal is a constant, it has no field
SRC=1823 && COMPERR

# an array literal of the default type is not an argument of an array parameter
SRC=1824 && COMPERR

# a keyword as a field name is reported before an error in a later field
SRC=1825 && COMPERR

# a field declared twice is reported before an error in a later field
SRC=1826 && COMPERR

# type arguments after a type that is not generic
SRC=1827 && COMPERR

# a string type argument of a generic function names its parameter
SRC=1828 && COMPERR

# a token that cannot start an array where an array is expected
SRC=1829 && COMPERR

# a result of 1 TiB, its definite assignment is traced by byte ranges
if [[ $MACHINE == x86_64 ]]; then SRC=1830 && EXP=0 && RUN; fi

# type arguments after a type that is not generic, as a parameter type
SRC=1831 && COMPERR

# type arguments after a type that is not generic, as a result type
SRC=1832 && COMPERR

# a generic type as a result type names an instance first
SRC=1833 && COMPERR

# a value called as a function is reported as a value, not as a missing
# function
SRC=1834 && COMPERR

# a trailing comma in a generic call is reported before the argument that
# would tell the type
SRC=1835 && COMPERR

# type arguments after a constructor, which is never generic
SRC=1836 && COMPERR

# a frame check whose displacement does not fit 32 bits panics, not truncated
if [[ $MACHINE == x86_64 ]]; then SRC=1837 && EXP=254 && OPTS="--vars=0x100000000 --checks=noub" RUN_ERR; fi

# a function without a body before a generic function is reported as the
# missing body, not as type arguments of a result type
SRC=1838 && COMPERR

# a function without a body before a generic type is reported as the missing
# body, not as type arguments of a result type
SRC=1839 && COMPERR

# type arguments after an unknown name as a parameter type: not a generic
# type, no hint to name an instance
SRC=1840 && COMPERR

# type arguments after a type parameter: not a generic type, no hint to name
# an instance
SRC=1841 && COMPERR

# an operator after a copied instance: an instance is not a number
SRC=1842 && COMPERR

# an operator after a call result instance: an instance is not a number
SRC=1843 && COMPERR

# an operator after a copied array makes a value, not an array
SRC=1844 && COMPERR

# the mark under a token that holds a tab reaches the end of the token
SRC=1845 && COMPERR

# type arguments after the 'self' result of a constructor
SRC=1846 && COMPERR

# a constructor without a body is reported at what follows its result
SRC=1847 && COMPERR

# a method without a result as a value is named with its type
SRC=1848 && COMPERR

# an include of an empty file name
SRC=1849 && COMPERR

# a comparison after an instance is a condition, like after a number
SRC=1850 && COMPERR

# an ordering comparison after an instance: an instance is not a number
SRC=1851 && COMPERR

# a divisor of 1 and a shift count of 0 change nothing
SRC=1852 && EXP=7 && RUN

# a copy between two variables has no overlap check, within one it stays
SRC=1853 && EXP=251 && OPTS="--checks=noub" RUN_ERR

# a generic function of a type called like a constructor is a method
SRC=1854 && COMPERR

# a generic argument is one token, a negative constant is named with 'let'
SRC=1855 && COMPERR

# an error at the end of the source after blank lines is shown on its last
# line with text
SRC=1856 && COMPERR

# a string assigned to an instance is rejected
SRC=1857 && COMPERR

# a generic function takes only types, no hint about constants
SRC=1858 && COMPERR

# an inlined recursion of a constructor is reported at the constructor name
SRC=1859 && COMPERR

# a result destination sharing storage with a global the constructor uses is
# reported at the constructor name
SRC=1860 && COMPERR

# a generic parameter hides a function of its name, in both orders
SRC=1861 && EXP=17 && RUN
SRC=1862 && EXP=7 && RUN

# a generic parameter bound to a user type hides a function of its name,
# 'T(5)' is rejected, not a call
SRC=7900 && COMPERR

# the arguments of a base see the names defined before the type based on it
SRC=7901 && EXP=10 && RUN

# an array length that does not fit the default type is rejected on rv32i
if [[ $MACHINE != x86_64 ]]; then SRC=1863 && OPTS="--vars=0x80001000" COMPERR; fi

# a bool literal as a constant generic argument is a bool constant
SRC=1864 && COMPERR

# a ',' or a closer after a full list is not a value too many
SRC=1865 && COMPERR
SRC=1866 && COMPERR

# an array as a generic type argument
SRC=1867 && COMPERR

# a comparison followed by another is reported at the first, its condition
# is not an operand
SRC=1868 && COMPERR

# a character that cannot start a name is not looked up
SRC=1869 && COMPERR

# a type cannot contain itself
SRC=1870 && COMPERR

# a '<' right after a parameter name
SRC=1871 && COMPERR

# a field of a call result on the next line
SRC=1872 && COMPERR

# a generic parameter hides a generic function of its name
SRC=1873 && EXP=9 && RUN

# a constant index past the 64-bit offset range of an unsized array
if [[ $MACHINE == x86_64 ]]; then SRC=1874 && COMPERR; fi

# an overflowing inner negation is located at its '-'
SRC=1875 && OPTS="--checks=overflow" COMPERR

# 'mut' without a method in a generic function never instantiated
SRC=1876 && COMPERR

# 'mut' on a constructor of a generic type never instantiated
SRC=1877 && COMPERR

# a type after 'self' of a constructor of a generic type never instantiated
SRC=1878 && COMPERR

# a built-in type as a function name followed by '(.'
SRC=1879 && COMPERR

# a built-in type followed by '.'
SRC=1880 && COMPERR

# a type parameter named like its generic type, with a method and an alias
SRC=1881 && COMPERR

# a type parameter named like its based generic type
SRC=1882 && COMPERR

# a variable named like a scratch register in a deep list
SRC=1883 && EXP=173 && RUN

# a whole array of instances in a comparison
SRC=1884 && COMPERR

# a call without parameters and without its ')'
SRC=1885 && COMPERR

# a generic call with a stray token after an argument
SRC=1886 && COMPERR

# a chained comparison as an argument
SRC=1887 && COMPERR

# a field list without its '}'
SRC=1888 && COMPERR

# a parameter list without its ')'
SRC=1889 && COMPERR

# an element indexed again
SRC=1890 && COMPERR

# a built-in name without '(' as a statement
SRC=1891 && COMPERR

# a keyword where an array is expected
SRC=1892 && COMPERR

# a comparison as a statement
SRC=1893 && COMPERR

# a full array literal without its '}'
SRC=1894 && COMPERR

# a generic call whose argument is not a value
SRC=1895 && COMPERR

# an 'else' right after a condition
SRC=1896 && COMPERR

# a keyword after the '=' of an alias
SRC=1897 && COMPERR

# an array literal followed by an operator
SRC=1898 && COMPERR

# a string followed by an operator in a field value
SRC=1899 && COMPERR

# a type defined twice
SRC=1900 && COMPERR

# a broken number as a generic argument
SRC=1901 && COMPERR

# a call of a generic type
SRC=1902 && COMPERR

# an array result
SRC=1903 && COMPERR

# a generic call with a stray token after a literal argument
SRC=1904 && COMPERR

# a generic call with an unclosed instance literal argument
SRC=1905 && COMPERR

# a call without a result to an instance
SRC=1906 && COMPERR

# a call without a result to an array
SRC=1907 && COMPERR

# a 'bool' literal argument of a generic function deduces 'bool'
SRC=1908 && EXP=4 && RUN

# a built-in with all its arguments and no ')'
SRC=1909 && COMPERR

# an i/o call in a global initializer
SRC=1910 && COMPERR

# a generic call that ends before the deducing argument names the first
# missing one
SRC=1911 && COMPERR

# a generic call with a stray token after an earlier argument
SRC=1912 && COMPERR

# the result name of a generic function without an instance
SRC=1913 && COMPERR

# a parameter name of a generic function without an instance
SRC=1914 && COMPERR

# a '==' after the name of a 'var'
SRC=1915 && COMPERR

# a '==' after the name of a type
SRC=1916 && COMPERR

# a surplus argument of a built-in
SRC=1917 && COMPERR

# an empty string assigned to an unsized array parameter
SRC=1918 && EXP=7 && RUN

# a parameter declared twice in a generic function without an instance
SRC=1919 && COMPERR

# a result named like a parameter in a generic function without an instance
SRC=1920 && COMPERR

# a parameter declared twice in a method of a generic type without an
# instance
SRC=1921 && COMPERR

# a typed instance literal of a type parameter names the bound type
SRC=1922 && COMPERR

# a user type alone for a number
SRC=1923 && COMPERR

# an instance literal for a number
SRC=1924 && COMPERR

# a built-in type alone for an instance
SRC=1925 && COMPERR

# a built-in type alone for an array
SRC=1926 && COMPERR

# a method call where an array is expected
SRC=1927 && COMPERR

# a generic call in a global initializer
SRC=1928 && COMPERR

# a generic method call in a global initializer
SRC=1929 && COMPERR

# a modifier used as the type of a method name
SRC=1930 && COMPERR

# an instance literal for a 'bool'
SRC=1931 && COMPERR

# an untyped array literal after an operator
SRC=1932 && COMPERR

# a typed array literal after an operator
SRC=1933 && COMPERR

# a whole array literal for a number
SRC=1934 && COMPERR

# a whole array literal for a 'bool'
SRC=1935 && COMPERR

# a compared array literal
SRC=1936 && COMPERR

# a 'var' initializer that compares an instance literal
SRC=1937 && COMPERR

# a 'var' initializer that compares an array literal
SRC=1938 && COMPERR

# a 'let' initializer with an instance literal in an 'and'
SRC=1939 && COMPERR

# a whole array literal for an instance
SRC=1940 && COMPERR

# an array literal of the default type for an instance
SRC=1941 && COMPERR

# an error in the fields of a generic type names the definition
SRC=1942 && COMPERR

# an error in the fields of a base of bases names the root
SRC=1943 && COMPERR

# an instance of a generic type as a generic type argument
SRC=1944 && COMPERR

# an instance of a generic type as a type argument of a call
SRC=1945 && COMPERR

# an instance for an array parameter of 'i8'
SRC=1946 && COMPERR

# a 'bool' for an array parameter of 'i8'
SRC=1947 && COMPERR

# a number for an array parameter of instances
SRC=1948 && COMPERR

# a type for an array parameter
SRC=1949 && COMPERR

# a type parameter bound to a user type where the destination gives the type
SRC=1950 && COMPERR

# an instance of a type parameter for an array field
SRC=1951 && COMPERR

# a type parameter bound to a built-in where the destination gives the type
SRC=1952 && COMPERR

# a 'foo' without a count before its block
SRC=1953 && COMPERR

# a 'var' initializer that compares a string
SRC=1954 && COMPERR

# a 'var' initializer with a string and an operator
SRC=1955 && COMPERR

# a type parameter named like the alias of its instance
SRC=1956 && EXP=5 && RUN

# a typed constant deduces a generic parameter
SRC=1957 && EXP=6 && RUN

# a call where a built-in takes an array
SRC=1958 && COMPERR

# a whole array for an instance
SRC=1959 && COMPERR

# a whole array for an instance parameter
SRC=1960 && COMPERR

# an array of another element type for an array parameter of instances
SRC=1961 && COMPERR

# a whole array compared with an instance
SRC=1962 && COMPERR

# a method call assigned to an array
SRC=1963 && COMPERR

# a constructor call where a built-in takes an array
SRC=1964 && COMPERR

# a type followed by '(' where 'foo' takes an array
SRC=1965 && COMPERR

# a delimiter after the '=' of an alias
SRC=1966 && COMPERR

# an operator after the array of a 'foo'
SRC=1967 && COMPERR

# an operator after the array of a built-in
SRC=1968 && COMPERR

# a string where a built-in takes a number
SRC=1969 && COMPERR

# a string for a parameter that is not an array
SRC=1970 && COMPERR

# a method parameter named like a type parameter of its generic type
SRC=1971 && COMPERR

# a method result named like a type parameter of its generic type
SRC=1972 && COMPERR

# a generic parameter of a function named like a built-in type
SRC=1973 && COMPERR

# a type defined after a generic function and before its instance
SRC=1974 && EXP=5 && RUN

# a string for an untyped parameter of a generic function
SRC=1975 && COMPERR

# an array literal where a built-in takes an array
SRC=1976 && COMPERR

# an array literal without a type where a built-in takes an array
SRC=1977 && COMPERR

# constant elements of an unsized array parameter
SRC=1978 && EXP=0 && RUN

# a constant element of an unsized array parameter written before its read
SRC=1979 && COMPERR

# a stray closer in a generic body without an instance
SRC=1980 && COMPERR

# a variable indexed in its own initializer
SRC=1981 && COMPERR

# a variable compared in its own initializer
SRC=1982 && COMPERR

# a field of a variable in its own initializer
SRC=1983 && COMPERR

# a string as a parameter type of a generic function
SRC=1984 && COMPERR

# a string as the result type of a generic function
SRC=1985 && COMPERR

# a missing ',' before an argument a built-in needs
SRC=1986 && COMPERR

# 'not' where an instance goes
SRC=1987 && COMPERR

# 'not' where an array goes
SRC=1988 && COMPERR

# a variable named like a type parameter bound to a user type
SRC=1989 && COMPERR

# a call where a function takes an array
SRC=1990 && COMPERR

# a method call where a function takes an array
SRC=1991 && COMPERR

# an array receiver of a generic method whose type cannot be deduced
SRC=1992 && COMPERR

# an array receiver of a generic method whose instance has an error
SRC=1993 && COMPERR

# a 'let' initializer that is '{}'
SRC=1994 && COMPERR

# a 'foo' name like a type parameter bound to a built-in
SRC=1995 && COMPERR

# a 'foo' name like a type parameter of the generic type of a method
SRC=1996 && COMPERR

# a field read of the call of a function without a result
SRC=1997 && COMPERR

# a method call on the call of a method without a result
SRC=1998 && COMPERR

# an operator after a statement
SRC=1999 && COMPERR

# a constructor called on a value with type arguments
SRC=2000 && COMPERR

# an array receiver of a method called with type arguments
SRC=2001 && COMPERR

# a method called on a type parameter
SRC=2002 && COMPERR

# a type parameter where a built-in takes an array
SRC=2003 && COMPERR

# a conversion assigned to an array
SRC=2004 && COMPERR

# a field hides the type arguments of a generic method of the same name
SRC=2005 && EXP=0 && RUN

# the caret after stray utf-8 continuation bytes
SRC=2006 && COMPERR

# a call of a generic method where an array is expected
SRC=2007 && COMPERR

# a function without a body before a type definition
SRC=2008 && COMPERR

# an operator after an instance literal whose type the destination gives
SRC=2009 && COMPERR

# an operator after an array literal whose type the destination gives
SRC=2010 && COMPERR

# a type alone compared where the destination gives the type
SRC=2011 && COMPERR

# a stray closer after a space in a skipped generic body
SRC=2012 && COMPERR

# a mismatched closer in a skipped generic function body
SRC=2013 && COMPERR

# a field name after '.' that is not a valid name
SRC=2014 && COMPERR

# a method name after '.' that is a keyword
SRC=2015 && COMPERR

# an instance literal and an arithmetic operator that start a 'var'
SRC=2016 && COMPERR

# an array literal and an arithmetic operator that start a 'dat'
SRC=2017 && COMPERR

# an instance literal and an arithmetic operator for a 'bool'
SRC=2018 && COMPERR

# an instance literal without values whose type the destination gives
SRC=2019 && COMPERR

# an array literal without values whose type the destination gives
SRC=2020 && COMPERR

# x86: a function name that makes a row of the register report longer than
# the line stays on the row
if [[ $MACHINE == x86_64 ]]; then SRC=2021 && COMPERR; fi

# a constructor name after '.' that is a keyword
SRC=2022 && COMPERR

# a constructor name after '.' that is not a valid name
SRC=2023 && COMPERR

# a parameter of 'main' written in its body
SRC=2024 && COMPERR

# a call followed by '['
SRC=2025 && COMPERR

# a method call followed by '[' in a condition
SRC=2026 && COMPERR

# x86: a frame row of the register report longer than the line stays whole
if [[ $MACHINE == x86_64 ]]; then SRC=2027 && COMPERR; fi

# a generic function named without '('
SRC=2028 && COMPERR

# a generic method named without '('
SRC=2029 && COMPERR

# a method call without a result assigned to an array
SRC=2030 && COMPERR

# a method call without a result for an array field
SRC=2031 && COMPERR

# a wrapping conversion of a bitwise operation on wider operands
SRC=2032 && EXP=37 && RUN

# the narrow result of a bitwise operation on wider operands in a wider use
SRC=2033 && EXP=72 && RUN

# a 'bool' array argument of a 'bool' array parameter
SRC=2034 && EXP=6 && RUN

# a 'foo' over an array whose last index does not fit its counter is rejected
if [[ $MACHINE != x86_64 ]]; then SRC=2035 && OPTS="--vars=0x80001000" COMPERR; fi

# nested noinline calls in an expression stored to memory compile in linear time
SRC=2036 && EXP=29 && RUN

# a 'let' of the 'n' of a 'foo' over an unsized array is a constant at a call
SRC=2037 && COMPERR
SRC=2038 && COMPERR

# a 'let' that folds only at a call keeps its type
SRC=2039 && EXP=2 && RUN

# a 'let' of a literal-led list that holds a typed constant is narrowed like
# the same 'var'
SRC=2040 && COMPERR

# a constant divisor that does not fit is rejected before its zero low bits
if [[ $MACHINE != x86_64 ]]; then SRC=2041 && COMPERR; fi

# parentheses where an array goes
SRC=2042 && COMPERR

# a path is checked left to right
SRC=2043 && COMPERR

# the overflow of a constant step reports the line of the constant
SRC=2044 && EXP=249 && OPTS="--checks=overflow,line" RUN_ERR

# a call outside a function is reported before its callee is looked up
SRC=2045 && COMPERR

# a function nothing calls is held to '--vars' as if it were called
SRC=2046 && COMPERR

# the check of a body without its call expands an inlined recursion whose
# arguments are constants
SRC=2047 && COMPERR

# a unary operator makes a value, not an instance
SRC=2048 && COMPERR

# the check of a body without its call goes on after an inlined recursion
# that an unsized array ends
SRC=2049 && COMPERR

# the check of a body without its call does not expand an inlined recursion
# that a constant argument ends beside one that does not fold
SRC=2050 && EXP=0 && RUN

# the check of a body without its call goes on after an inlined recursion
# that an argument it does not know drives past the nesting limit
SRC=2051 && COMPERR

# the check of a body without its call does not expand an inlined recursion
# that the constant it has ends
SRC=2052 && EXP=0 && RUN

# the check of a body without its calls rejects an inlined recursion that an
# instance drives beside a constant argument, as every call does
SRC=2053 && COMPERR

# the check of a body without its call binds an array argument of an inlined
# recursion it does not expand
SRC=2054 && COMPERR

# the check of a body without its call binds an instance argument of an
# inlined recursion it does not expand
SRC=2055 && COMPERR

# a whole array of instances in arithmetic is reported as an array
SRC=2056 && COMPERR

# a whole array of 'bool' under a unary operator is reported as an array
SRC=2057 && COMPERR

# a whole array converted is reported as an array
SRC=2058 && COMPERR

# the check of a body without its call does not expand the call of the
# function in it, a recursion that no constant drives
SRC=2059 && COMPERR

# the check of a body without its call binds the arguments of a recursion
# it does not expand in a dry run, running out of registers there ends the
# recursion, not the check
SRC=2060 && COMPERR

# 'not' before the argument of an array parameter is reported as a condition
SRC=2061 && COMPERR

# the range of a run-time start with a constant count is checked after the
# later arguments, the call exits before it
SRC=2062 && EXP=7 && OPTS="--checks=noub" RUN

# the range of a run-time start with a constant count is checked after the
# division in the second array of 'arrays_equal'
SRC=2063 && EXP=253 && OPTS="--checks=noub" RUN_ERR

# the range of a run-time start with a constant count is checked after the
# division in the second array of a copy that checks the overlap
SRC=2064 && EXP=253 && OPTS="--checks=noub" RUN_ERR

# an array argument before a missing argument of a generic call is read as
# in the call: a unary operator makes a value
SRC=2065 && COMPERR

# an array argument before a missing argument of a generic call is read as
# in the call: an element is not an array
SRC=2066 && COMPERR

# a negated memory comparison of arrays and instances that only branches
SRC=2067 && EXP=22 && RUN

# the check of a body without its calls rejects an inlined recursion whose
# arguments all fold at the nesting limit
SRC=2068 && COMPERR

# the check of a body without its calls rejects a function that runs out of
# variable storage there, also where its one call fits: the check holds the
# address of 'x' in its frame too
SRC=2069 && COMPERR

# the check of a body without its calls rejects an inlined recursion without
# arguments as every call does
SRC=2070 && COMPERR

# the arguments of a call are checked left to right
SRC=2071 && COMPERR

# the check of a body without its calls rejects an inlined recursion that a
# 'mut' argument drives as every call does
SRC=2072 && COMPERR

# the check of a body without its calls does not expand an inlined recursion
# that a constant argument ends, so its verdict does not depend on the
# registers of the target
SRC=2073 && EXP=0 && RUN

# a '<<' after a generic argument is an operator, not the '<' of an instance
SRC=2074 && COMPERR

# a constructor or a built-in named as the argument a type argument is
# deduced from needs its '('
SRC=2075 && COMPERR
SRC=2076 && COMPERR

# the result of a method call does not tell a type argument
SRC=2077 && COMPERR

# a comparison of a known size compiles both addresses before it takes its
# registers, so an index may shift or divide on x86_64
SRC=2078 && EXP=0 && RUN

# an instance literal before a deducing argument takes the type of its
# parameter: a missing argument, a missing ','
SRC=2079 && COMPERR
SRC=2080 && COMPERR

# an array literal tells no type argument
SRC=2081 && COMPERR

# a result written in parts: set when every part is, out of order; a gap is
# not set
SRC=2082 && EXP=2 && RUN
SRC=2083 && COMPERR

# a built-in without a result tells no type argument
SRC=2084 && COMPERR

# an instance literal that the source ends inside of
SRC=2085 && COMPERR

# a stray closer inside an argument before a deducing one
SRC=2086 && COMPERR

# a known-size copy or zero under register pressure takes the form whose
# registers are free: x86_64 by parts with 'rsi' or 'rax' held, rv32i unrolled
# without free registers for the loop
SRC=2087 && EXP=5 && RUN
SRC=2088 && EXP=4 && RUN
if [[ $MACHINE == x86_64 ]]; then SRC=2089 && COMPERR; else SRC=2089 && EXP=6 && RUN; fi

# a break in a branch that never runs leaves the breaks of its loop
SRC=2090 && EXP=3 && RUN

# --vars=48: an inlined body runs out of variable storage at its call, on rv32i
# in both versions of a body with an indexed argument
SRC=2091 && OPTS="--vars=48" COMPERR

# a constant without a type, an instance literal, a constructor call or a
# built-in value that an operator continues, or a call without a result tells
# no type argument
SRC=2092 && COMPERR
SRC=2093 && COMPERR
SRC=2094 && COMPERR
SRC=2095 && COMPERR
SRC=2096 && COMPERR

# an inlined recursion ended by a constant argument binds an instance literal
# in a temporary at a level that does not fold
SRC=2097 && EXP=4 && RUN

# an instance literal that a comparison continues, or an array literal at the
# default type, where a number is expected; a generic call where an array is
# expected
SRC=2098 && COMPERR
SRC=2099 && COMPERR
SRC=2100 && COMPERR

# the branches after one that always runs hold the compile rules too, e.g. a
# noinline call there checks the body with the lengths of its array arguments
SRC=2101 && COMPERR

# the mark under an error counts a character of three or four bytes as one
# column
SRC=2102 && COMPERR

# an 'array_length' in a constant list narrower than its type is rejected
SRC=2103 && COMPERR

# a trailing ',' after the last listed field of a partial instance literal
SRC=2104 && EXP=7 && RUN

# a positive index constant whose elements pass the displacement range goes
# into it, as in 0889 a negative one
if [[ $MACHINE == x86_64 ]]; then SRC=2105 && EXP=7 && OPTS="--vars=0x40000" RUN; fi

# the register peak in a global initializer, see 'test-cli.sh'
SRC=2106 && EXP=4 && RUN

# the check of a generic function instance without its calls names the call
# that instantiated it
SRC=2107 && COMPERR

# an inlined recursion that does not end at compile time in a version of a
# call with an indexed argument (rv32i)
SRC=2108 && COMPERR

# the source of a multiplication in 'a0' fails the version through a scratch
# register (rv32i)
if [[ $MACHINE != x86_64 ]]; then SRC=2109 && EXP=29 && RUN; fi

# a character literal that ends with a '\' at the end of the file, a string
# that the end of the file ends and a character literal that ends with a '\'
# at the end of a line are unterminated
SRC=2110 && COMPERR
SRC=2111 && COMPERR
SRC=2112 && COMPERR

# the prefixes '0X' and '0B' upper case, in a literal and an option value
SRC=2113 && EXP=28 && OPTS="--vars=0X40000 --checks=upper,lower,line" RUN

# a keyword before a '{' where the result type of a function is expected
SRC=2114 && COMPERR

# a '\x' escape whose two characters are not both hexadecimal digits
SRC=2115 && COMPERR

# 'false' is not a type argument
SRC=2116 && COMPERR

# a program that only writes sectors has no read routine (listing in
# 'test-cli.sh')
if [[ $MACHINE != rv32i-qemu ]]; then SRC=2117 && EXP=7 && SDCARD=1M RUN; fi

# a '$' of a source line that the listing quotes is part of a symbol for the
# jump optimizer
SRC=2118 && EXP=36 && RUN

# a constant division with the division check: a quotient that fits and -1
# as the divisor of a value that is not the minimum
SRC=2119 && EXP=12 && OPTS="--checks=noub" RUN

# an array without a size and an element type; an instance literal compared
# into a 'bool'
SRC=2120 && COMPERR
SRC=2121 && COMPERR

# an array of known length compared with an array parameter of any length
SRC=2122 && EXP=7 && RUN

# a lone '=' and '!' after a parenthesized operand
SRC=2123 && COMPERR
SRC=2124 && COMPERR

# a literal of the type the destination gives that the end of the file ends
SRC=2125 && COMPERR

# a generic type defined after the generic function that uses it
SRC=2126 && COMPERR

# a generic type with two constants, one a typed constant; a field whose type
# ends in padding; fields assigned on different paths; a negated conversion
SRC=2127 && EXP=19 && RUN

# with the shift check, a conversion that narrows and one that does not
SRC=2128 && EXP=5 && OPTS="--checks=noub" RUN

# the end of the arguments of a call and of an array literal: a ']' and the
# end of the file where a ')' or a '}' is expected
SRC=2129 && COMPERR
SRC=2130 && COMPERR
SRC=2131 && COMPERR
SRC=2132 && COMPERR

# an array literal as a statement and compared into a variable, a type
# parameter called like a function, 'noinline' as a generic function name, an
# array parameter with a size, a comparison as the argument of
# 'array_length'
SRC=2133 && COMPERR
SRC=2134 && COMPERR
SRC=2135 && COMPERR
SRC=2136 && COMPERR
SRC=2137 && COMPERR
SRC=2138 && COMPERR

# the lower check alone of a write whose start and count are known at run time
SRC=2139 && OPTS="--checks=lower" DIFF

# an inlined 'i8' parameter compared at the width of the left side
SRC=2140 && EXP=5 && RUN

# with the overflow check, logic constants wider than an immediate and the
# subtraction of the immediate minimum
SRC=2141 && EXP=2 && OPTS="--checks=noub" RUN

# a register that an operation holds is needed by an inlined call that zeroes
# many parts (x86_64)
if [[ $MACHINE == x86_64 ]]; then SRC=2142 && COMPERR; fi

# a constant index past the length an unsized array parameter gets from its
# call, in the argument of 'array_length'
SRC=2143 && COMPERR

# a method definition without its '('
SRC=2144 && COMPERR

# every check of '--checks=noub' changes the code on rv32i-fpga, see
# 'CLI_CHECKS_NOUB' of 'test-cli.sh'
SRC=2145 && EXP=1 && OPTS="--checks=noub" RUN

# a constant index past the length an unsized array parameter gets from its
# call, in an array size
SRC=2146 && COMPERR

# a literal reached into by a field or an index is not an operand
SRC=2147 && COMPERR
SRC=2148 && COMPERR
SRC=2149 && COMPERR
SRC=2150 && COMPERR

# a field of a call's result where an array is expected
SRC=2151 && COMPERR
SRC=2152 && COMPERR

# an unsupported escape in a character literal before its length
SRC=2153 && COMPERR

# a call or a literal reached into where an array is expected
SRC=2154 && COMPERR
SRC=2155 && COMPERR
SRC=2156 && COMPERR
SRC=2157 && COMPERR

# an unsupported escape after the first byte of a character literal
SRC=2158 && COMPERR

# a zero value reached into
SRC=2159 && COMPERR
SRC=2160 && COMPERR

# a generic call deduced from its argument, a generic call with nested type
# arguments and an index of a call where an array is expected
SRC=2161 && COMPERR
SRC=2162 && COMPERR
SRC=2163 && COMPERR

# a constructor call reached into where an array is expected
SRC=2164 && COMPERR

# an array literal reached into where an instance is expected
SRC=2165 && COMPERR

# a non-ASCII character after a backslash is quoted whole
SRC=2166 && COMPERR

# the same in a character literal
SRC=2167 && COMPERR

# a byte after an escape that does not continue a UTF-8 character is data
SRC=2168 && EXP=4 && RUN

# a byte after an escape in a character literal is a second byte
SRC=2169 && COMPERR

# an escape quotes the continuation bytes its lead byte announces
SRC=2170 && COMPERR

# a byte order mark at the start of the source is rejected
SRC=2171 && COMPERR

# a carriage return without a line feed ends no comment
SRC=2172 && COMPERR

# a carriage return without a line feed in a string
SRC=2173 && COMPERR

# a byte outside a whole UTF-8 character is escaped in a message
SRC=2174 && COMPERR

# --checks=upper,line: a stub per failing line, the check names its own line
SRC=2175 && EXP=255 && OPTS="--checks=upper,line" RUN_ERR

# --checks=overflow,line: a sum with a negative operand in a register
SRC=2176 && EXP=249 && OPTS="--checks=overflow,line" RUN_ERR

# --checks=overflow,line: a difference with a positive operand in a register
SRC=2177 && EXP=249 && OPTS="--checks=overflow,line" RUN_ERR

# a carriage return alone on the last line of the file is shown
SRC=2178 && COMPERR

# a carriage return at the end of the file is shown
SRC=2179 && COMPERR

# an overlong character, a surrogate and a lead byte past U+10FFFF are escaped
SRC=2180 && COMPERR

# a C1 control character is escaped in a message
SRC=2181 && COMPERR

# --checks=upper,line: failed checks in two files, an entry of the handler per
# file
SRC=2182 && EXP=255 && OPTS="--checks=upper,line" RUN_ERR

# a value called where an array is expected is reported as for any call
SRC=2183 && COMPERR

# a type parameter of a method is not named like the generic type of the
# method, which names the instance in the method
SRC=2184 && COMPERR

# a type parameter of a method is not named like the type of the method, also
# when no instance is made
SRC=2185 && COMPERR

# a type parameter named like a generic type names its argument: a local of
# its name is rejected as for any type parameter
SRC=2186 && COMPERR

# a 'foo' in a method does not declare 'e' while the type parameter 'e' of the
# generic type of the method names a type, also when 'e' names a generic type
SRC=2187 && COMPERR

# the generic type of a method names its instance like a type name does, so a
# 'foo' in the method may declare 'e' when the generic type is 'e'
SRC=2188 && EXP=7 && RUN

# a whole array tells no type parameter, it is rejected as in a call without
# type parameters
SRC=2189 && COMPERR

# a call result reached into tells no type parameter, it is rejected as in a
# call without type parameters
SRC=2190 && COMPERR

# a value that hides a type tells no type parameter before a '{', the literal
# is rejected as in a call without type parameters
SRC=2191 && COMPERR

# a method called on its type tells no type parameter, it is rejected as in a
# call without type parameters
SRC=2192 && COMPERR

# a whole array followed by '{' tells no type parameter, it is rejected as
# unindexed as in a call without type parameters
SRC=2193 && COMPERR

# a constant count past the storage the target addresses of an unsized array
# parameter, in a function checked without its calls
if [[ $MACHINE == x86_64 ]]; then SRC=2194 && COMPERR; fi

# a constant count of records past the storage the target addresses of an
# unsized array parameter, in code skipped at the parse
if [[ $MACHINE == x86_64 ]]; then SRC=2195 && COMPERR; fi

# a 'foo' whose array is not reached ends the path, also with a count of 0
SRC=2196 && EXP=5 && RUN

# a constant count of records that fill the storage the target addresses, on
# an unsized array parameter
SRC=2197 && COMPERR

# the same at the 4 GiB of rv32i, one record less is accepted
if [[ $MACHINE != x86_64 ]]; then SRC=2198 && COMPERR; fi

# the same source on x86_64, which addresses more, is accepted
if [[ $MACHINE == x86_64 ]]; then SRC=2198 && EXP=0 && RUN; fi

# a constant index whose element ends past the storage the target addresses,
# on an unsized array parameter
SRC=2199 && COMPERR

# a constant start and count past the 4 GiB of rv32i, one element less is
# accepted
if [[ $MACHINE != x86_64 ]]; then SRC=2200 && COMPERR; fi

# the same source on x86_64, which addresses more, is accepted
if [[ $MACHINE == x86_64 ]]; then SRC=2200 && EXP=0 && RUN; fi

# a constant index past the 4 GiB of rv32i on an unsized array parameter of
# records, one element less is accepted
if [[ $MACHINE != x86_64 ]]; then SRC=2201 && COMPERR; fi

# the same source on x86_64, which addresses more, is accepted
if [[ $MACHINE == x86_64 ]]; then SRC=2201 && EXP=0 && RUN; fi

# '--checks=upper' alone passes the indexes of an array of 2^31 or more
# elements; rv32i-fpga cannot hold the array (listing in 'test-cli.sh')
if [[ $MACHINE == x86_64 || $MACHINE == rv32i ]]; then SRC=2202 && EXP=3 && OPTS="--vars=0x80000040 --checks=upper" RUN; fi

# the same for ranges that end at 2^31 or more within the count
if [[ $MACHINE == x86_64 || $MACHINE == rv32i ]]; then SRC=2203 && EXP=7 && OPTS="--vars=0x80000040 --checks=upper" RUN; fi

# a range that ends one element past the count fails
if [[ $MACHINE == x86_64 || $MACHINE == rv32i ]]; then SRC=2204 && EXP=255 && OPTS="--vars=0x80000040 --checks=upper" RUN_ERR; fi

# a comparison of instances and of arrays where a number is expected is
# reported at the comparison before the kind of the operand
SRC=2205 && COMPERR
SRC=2206 && COMPERR

# a lead byte at the end of a quoted name is escaped in a message
SRC=2207 && COMPERR

# an escape of a lead byte that the end of the literal cuts short
SRC=2208 && COMPERR

# an escape of a lead byte that an ASCII byte follows quotes the lead byte
# alone
SRC=2209 && COMPERR

# a comment on the last line without a line end after a global, which the
# listing comment of the global holds
SRC=2210 && EXP=2 && RUN

# a variable without an initializer at the end of its line is reported at
# the next token, on the next line
SRC=2211 && COMPERR

# a statement that ends with a semicolon
SRC=2212 && COMPERR

# a value after 'return'
SRC=2213 && COMPERR

# a compound assignment
SRC=2214 && COMPERR

# an increment
SRC=2215 && COMPERR

# a '!' before a condition
SRC=2216 && COMPERR

# '&&' between conditions
SRC=2217 && COMPERR

# '||' between conditions
SRC=2218 && COMPERR

# 'noinline' before 'func'
SRC=2219 && COMPERR

# 'foo e in arr'
SRC=2220 && COMPERR

# 'a.length' on an array of integers
SRC=2221 && COMPERR

# an instance literal that names its fields
SRC=2222 && COMPERR

# a wider variable for a narrower parameter
SRC=2223 && COMPERR

# an error in a file included through another lists the includes
SRC=2224 && COMPERR

# a statement after 'return' on its line and an 'else' after it are accepted
SRC=2225 && EXP=3 && RUN

# a 'foo' body that assigns a variable 'in'
SRC=2226 && EXP=6 && RUN

# the length hint for an array in an indexed element
SRC=2227 && COMPERR

# pairs of the same unary op cancel, '--' of the minimum gives the minimum
SRC=2228 && EXP=0 && RUN

# --checks=overflow: a negation pair still panics at the minimum
SRC=2229 && EXP=249 && OPTS="--checks=overflow" RUN_ERR

# a constant above 16 bytes stored at each position within a word
SRC=2230 && EXP=0 && RUN

# an alias names a generic type with arguments, not a plain type
SRC=2231 && COMPERR

# a generic type is based on a generic type, not on a built-in type
SRC=2232 && COMPERR

# --checks=shift: a narrowing conversion without a shift is computed in its
# destination, the shift of an inner conversion is checked at its width
SRC=2233 && EXP=105 && OPTS="--vars=0x40000 --checks=shift" RUN

# the sector -1 is the last sector 2^32 - 1 of a card of 2 TB, which a count
# of the sectors in 32 bits would leave out
if [[ $MACHINE != rv32i-qemu ]]; then SRC=2234 && SDCARD=2T DIFF; fi

# a sector of 32 bits or less is its value modulo 2^32 on every target, the
# 'i32' and 'i16' sector -2 is the sector 2^32 - 2 of a card of 2 TB
if [[ $MACHINE != rv32i-qemu ]]; then SRC=2235 && SDCARD=2T DIFF; fi

# a sector led by an 'i32' is computed at 'i32', an 'i64' in it is narrowed
if [[ $MACHINE == x86_64 ]]; then SRC=2236 && COMPERR; fi

# a character literal after 'return' is a value as a number is
SRC=2237 && COMPERR

# a constructor called through a value that hides its type names the value
SRC=2238 && COMPERR

# a hex escape ends before a UTF-8 character, which is not quoted
SRC=2239 && COMPERR

# a value after 'return' that starts with an operator is reported as a value
SRC=2240 && COMPERR

# --checks=upper,line: a run-time range of 'array_copy' past the end reports
# the line of its count, as a constant count is rejected at the count
SRC=2241 && EXP=255 && OPTS="--checks=upper,line" RUN_ERR

# a typed literal passed to a 'mut' parameter is not a variable
SRC=2242 && COMPERR

# a braced literal is not an operand
SRC=2243 && COMPERR

# a value that hides a type is not indexed as the type
SRC=2244 && COMPERR

# rv32i-qemu: an image that needs the 2 MiB that qemu keeps for its device
# tree is rejected
if [[ $MACHINE == rv32i-qemu ]]; then SRC=2245 && COMPERR; fi

# an argument before the deducing one is reported before "cannot deduce"
SRC=2246 && COMPERR

# the arguments of a call deduced from its result are reported first
SRC=2247 && COMPERR

# an argument of the default type is its destination, as in the call
SRC=2248 && COMPERR

# a surplus argument of a call deduced from its result is reported first
SRC=2249 && COMPERR

# a leading zero is decimal, not octal as in C
SRC=2250 && EXP=28 && RUN

# a name with a lone apostrophe is quoted in the message
SRC=2251 && COMPERR

# a string inside the braces of an 'i8' array is not an element
SRC=2252 && COMPERR

# a constant read in its own initializer
SRC=2253 && COMPERR

# a 'foo' body cannot declare the element 'e' it is given
SRC=2254 && COMPERR

# a 'foo' body cannot declare the counter 'i' it is given
SRC=2255 && COMPERR

# a 'foo' body cannot declare the length 'n' it is given, a block inside it can
SRC=2256 && COMPERR

# a read-only element is named with its index
SRC=2257 && COMPERR

# a result takes no 'mut'
SRC=2258 && COMPERR

# a constant named like a type parameter of its generic
SRC=2259 && COMPERR

# a constant exit code outside 0 to 255 is rejected
SRC=2260 && COMPERR

# a long string stored while 'array_copy' holds the 'rep movsb' registers, as
# immediates on x86_64
SRC=2261 && EXP=0 && RUN
if [[ $MACHINE == x86_64 ]]; then SRC=2261 && LISTING stores; fi

# a block where the operand after 'and' is expected
SRC=2262 && COMPERR

# a constant of a method body named like a constant of its generic type
SRC=2263 && COMPERR

# an error in a called generic instance names the instance in its call frames
SRC=2264 && COMPERR

# a character that looks like a space or like nothing is escaped in a message
SRC=2265 && COMPERR

# a read-only receiver of a 'mut' method is named with its indexes
SRC=2266 && COMPERR

# --checks=noub: an element that does not fit is reported before the
# overflow of its list, as without the check
SRC=2267 && OPTS="--checks=noub" COMPERR

# a method defined twice is named a method
SRC=2268 && COMPERR

# a ';' after a field type is reported as unused, not as a type 'i8;'
SRC=2269 && COMPERR

# an unindexed array before a field is named as written
SRC=2270 && COMPERR

# a field that is no array is named as written up to it
SRC=2271 && COMPERR

# an index out of bounds names its array as written up to it
SRC=2272 && COMPERR

# a count past the end names its array as written
SRC=2273 && COMPERR

# an unindexed array operand is named as written
SRC=2274 && COMPERR

# a generic function before '<=' is used as a value
SRC=2275 && COMPERR

# a function before '<<' is used as a value, not given type arguments
SRC=2276 && COMPERR

# a generic method before '<=' lacks its '('
SRC=2277 && COMPERR

# a generic method before '<=' where an array is expected is no call
SRC=2278 && COMPERR

# a built-in function before '<=' lacks its '('
SRC=2279 && COMPERR

# a constructor before '<<' lacks its '('
SRC=2280 && COMPERR

# a ';' after a definition of the top level is not used
SRC=2281 && COMPERR

# a space other than the no-break space is escaped in a message too
SRC=2282 && COMPERR

# a displacement at the end of its range and a field after it wrap as the
# address does
if [[ $MACHINE == x86_64 ]]; then SRC=2283 && EXP=14 && OPTS="--vars=0x40000" RUN; fi

# a keyword after the trailing ',' of a full array is a missing '}', not an
# element too many
SRC=2290 && COMPERR

# a constant where the type of a field is expected is not a type that is
# missing
SRC=2291 && COMPERR

# a string at the top level is not quoted back, it may span lines
SRC=2293 && COMPERR

# a called name with a quote inside is not a valid name, not a function that
# is missing
SRC=2294 && COMPERR

# an instance assigned from a value that starts with none of a name, a '{' or
# a value operator, e.g. the '*' of a pointer, expects the '{' of its fields
SRC=2340 && COMPERR

# the source of a multiplication in 'a0', the last register and the first
# argument of the helper routine (rv32i), runs out of registers in the first
# version too, so the error of the call of the helper is reported
if [[ $MACHINE != x86_64 ]]; then SRC=2341 && COMPERR; fi

# x86: running out of registers in an inlined call whose caller holds none, no
# noinline frame would help
if [[ $MACHINE == x86_64 ]]; then SRC=2342 && COMPERR; fi

# a later 'break' that leaves the result unset narrows what the earlier breaks
# set
SRC=2360 && COMPERR

# a result set only in a 'foo' whose count may be zero is not set after it
SRC=2361 && COMPERR

# with only the upper bound checked, a start and count whose sum overflows 64
# bits fails the bounds check instead of passing as a negative end
if [[ $MACHINE == x86_64 ]]; then SRC=2362 && EXP=255 && OPTS="--vars=0x40000 --checks=upper,line" RUN_ERR; fi

# --checks=overflow: a narrow product that does not fit panics
SRC=2363 && EXP=249 && OPTS="--checks=overflow" RUN_ERR

# --checks=overflow: a narrow difference below the minimum panics
SRC=2364 && EXP=249 && OPTS="--checks=overflow" RUN_ERR

# a displacement with the low 12 bits 2047, the largest offset of a load or
# store, stays in the instruction (rv32i)
SRC=2370 && EXP=7 && RUN

# a conditional branch over 4096 bytes, just past its reach, grows to a jump
# and one over 4092 bytes does not (rv32i)
SRC=2371 && EXP=58 && RUN

# adding the most negative constant of the width is not turned into a
# subtraction, which would overflow under the check
SRC=2372 && EXP=5 && OPTS="--checks=noub" RUN

# a narrow value shifted left by a run-time count is sign extended in its
# register (rv32i)
SRC=2373 && EXP=2 && RUN

# --checks=frame: a frame that passes the end of the variables by its last
# byte panics
if [[ $MACHINE == x86_64 ]]; then SRC=2374 && EXP=254 && OPTS="--vars=32 --checks=frame" RUN_ERR; fi
if [[ $MACHINE != x86_64 ]]; then SRC=2375 && EXP=254 && OPTS="--vars=32 --checks=frame" RUN_ERR; fi

# the padding of the result of a noinline call is zeroed, '==' compares it
SRC=2376 && EXP=2 && RUN

# a typed constant wraps at the width of its use like a variable: the '-p' of
# an 'i8' 'p' bound to -128 folds to -128, so '-p / 2' is -64
SRC=2390 && EXP=1 && RUN

# the '-' of a conversion folds at the width of its use and wraps there: the
# '-i8(-128)' of an 'i8' list is -128, so '-i8(-128) / 2' is -64
SRC=2391 && EXP=1 && RUN

# a branch whose condition folds to false at a call is no path to the end of
# the 'if', the code after it is not reached when the next branch exits
SRC=2430 && EXP=3 && RUN

# a branch whose condition folds to true at a call ends the chain and needs no
# jump past the others, also with '--nopt'
SRC=2431 && EXP=5 && DIFFNOPT

# a backslash before a crlf line end continues the string, the line end is not
# part of it
SRC=2410 && EXP=0 && RUN

# a crlf line end counts one line, the panic names the line of the check
SRC=6500 && EXP=255 && OPTS="--checks=upper,line" RUN_ERR

# a character literal ends at its line, a quote on a later line does not close
# it
SRC=2411 && COMPERR

# a backslash at the end of a line does not continue a character literal
SRC=2412 && COMPERR

# an unsupported escape of a three-byte utf-8 character whose lead byte is 0xe0
# is quoted whole
SRC=2413 && COMPERR

# a name may contain and start with 'Z'
SRC=2414 && EXP=3 && RUN

# 'let' is a keyword, not a name
SRC=2415 && COMPERR

# 'include' is a keyword, not a name
SRC=2416 && COMPERR

# a surplus element that starts with 'not' is reported as one too many
SRC=2417 && COMPERR

# a character literal of one byte that is not ascii has the value of the
# unsigned byte, e.g. 233 for the byte 0xe9
SRC=2418 && EXP=33 && RUN

# a name on the line after a 'return' starts the next statement, it is not the
# value of the 'return'
SRC=2419 && COMPERR

# a call of a generic function after a 'return' on its line is the next
# statement, not the value of the 'return'
SRC=2420 && EXP=7 && RUN

# a '~' after a 'return' on its line is meant as its value
SRC=2421 && COMPERR

# 'x--' is not supported, the decrement is written as an assignment
SRC=2422 && COMPERR

# a 'not' after a 'return' on its line is meant as its value
SRC=2423 && COMPERR

# an operator apart from a following '=' is not read as a compound assignment
SRC=2424 && COMPERR

# a branch whose condition is known true ends the chain for the definite
# assignment, the unknown branch and the empty 'else' after it leave no path
# without 'res'
SRC=2440 && EXP=1 && RUN

# the largest exit code the operating system keeps is accepted
SRC=2441 && EXP=255 && RUN

# the code after an 'if' whose condition never returns is not reached and
# holds the compile rules in 'main'
SRC=2442 && COMPERR

# without the lower bound check a negative run-time count skips the body of a
# 'foo'
SRC=2443 && EXP=0 && OPTS="--vars=0x40000 --checks=line" RUN

# an inlined recursion of 65 nested calls passes the limit of 64 by one
SRC=2444 && COMPERR

# inlined calls whose innermost call is made at 256 open scopes are rejected
SRC=2445 && COMPERR

# an inlined recursion that runs out of registers in the arguments of its first
# recursive call is reported as a recursion that runs out of registers
SRC=2446 && COMPERR

# the check of a body without its call does not take an inlined recursion
# that an unsized array argument ends to nest alike at every call
SRC=2447 && EXP=1 && RUN

# in the check of a body without its call, a limit deep in an inlined
# recursion ends the check of the recursion at its first level
SRC=2448 && EXP=0 && RUN

# a noinline body checked with its array lengths asks for the check of the
# bodies it calls with theirs
SRC=2449 && COMPERR

# the noinline bodies that the program calls are compiled before the bodies
# without their calls are checked
SRC=2450 && COMPERR

# a generic method of a plain type defined after a generic function is
# reached through the type argument of the function
SRC=2480 && EXP=5 && RUN

# the report of uninstantiated generics lists each generic function and
# method of a generic type without an instance once, in definition order,
# see 'test-cli.sh'
SRC=2481 && EXP=3 && RUN

# the layout comment of a type marks an array field with its length, see
# 'test-cli.sh'
SRC=2482 && EXP=9 && RUN

# a method of a generic type sees the functions, types and globals defined
# before the method
SRC=2483 && EXP=11 && RUN

# an instance in the data of a 'dat' or written to a 'var' zeroes the padding
# and the fields that are not listed, see 'test-cli.sh' for the comments
SRC=2484 && EXP=14 && RUN

# an 'if' of the main file and one of an included file at the same line and
# column have labels of their own
SRC=2485 && EXP=7 && RUN

# the globals of an included file are initialized before those of the file
# that includes it, which may read them
SRC=2486 && EXP=6 && RUN

# the padding and the fields after a string written through an address are
# zeroed at the alignment their offset has
SRC=2487 && LISTING stores

# 'read' writes its buffer, an element of it in an earlier argument would be
# read after the call
SRC=2460 && COMPERR

# a count of 0 may start at the end of the buffer
SRC=2461 && EXP=0 && RUN

# a constant start moves the range of a count known at run time, the panic
# names the line of the count, which the check tests
SRC=2462 && EXP=255 && RUN_ERR

# an element of 7 bytes does not divide the sector, which leaves 1 byte
if [[ $MACHINE != rv32i-qemu ]]; then SRC=2463 && COMPERR; fi

# a buffer of a sector function one byte short of a sector is rejected
if [[ $MACHINE != rv32i-qemu ]]; then SRC=2464 && COMPERR; fi

# writing the sector at the end of the sd card image panics, the image is not
# extended
if [[ $MACHINE == x86_64 || $MACHINE == rv32i ]]; then SRC=2465 && EXP=248 && SDCARD=1M RUN_ERR; fi

# x86_64: the sector 2^32, which a 32 bit register cannot hold, panics also
# on an image that holds it
if [[ $MACHINE == x86_64 ]]; then SRC=2467 && EXP=248 && SDCARD=3T RUN_ERR; fi

# the registers an expression holds survive a 'write' and the sector functions
# of a function inlined in it
if [[ $MACHINE != rv32i-qemu ]]; then SRC=2468 && EXP=15 && SDCARD=1M RUN; fi

# --checks=stack: the registers saved at a call take an area that keeps 'sp'
# 16-byte aligned
if [[ $MACHINE == rv32i-qemu || $MACHINE == rv32i-fpga ]]; then SRC=2469 && EXP=250 && OPTS="--stack=0x1000 --checks=stack" RUN_ERR; fi

# a constant start of 1 moves the buffer by one byte
SRC=2470 && DIFF

# the sector 2^23 at 4 GB and the sector 0 are apart
if [[ $MACHINE != rv32i-qemu ]]; then SRC=2471 && EXP=1 && SDCARD=5G RUN; fi

# 'read' stops at its count before the newline
SRC=2472 && DIFFINP

# the sectors of a card of 3 TB reach 2^32 - 1, -2147483648 is the sector 2^31
if [[ $MACHINE != rv32i-qemu ]]; then SRC=2473 && EXP=3 && SDCARD=3T RUN; fi

# the report of the use of registers (in 'test-cli.sh'): equal peaks, inlined
# calls, and the noinline calls that save the most
SRC=2474 && EXP=0 && RUN

# the report of the use of registers (in 'test-cli.sh'): an inlined call
# without registers
SRC=2475 && EXP=0 && RUN

# the footer counts the most scratch registers in use (in 'test-cli.sh')
SRC=2476 && EXP=0 && RUN

# a product in memory by a factor that a register holds, the counter 'i',
# leaves the factor unchanged
SRC=2500 && EXP=0 && RUN

# --checks=noub: a run-time shift count narrower than the value is checked at
# the width of the value after a system call
SRC=2501 && EXP=8 && OPTS="--checks=noub" RUN

# the zero of an array with 'rep stosb' clears the byte it stores
SRC=2502 && EXP=33 && RUN

# a system call keeps the partial sums held around an inlined 'write'
SRC=2503 && EXP=15 && RUN

# a sector function keeps the partial sums held around an inlined
# 'sector_write'
if [[ $MACHINE != rv32i-qemu ]]; then SRC=2504 && EXP=10 && SDCARD=1M RUN; fi

# x86_64: with an image of more than 2^32 sectors, sector 2^32 is inside the
# image and still panics, a 32 bit register cannot hold it
if [[ $MACHINE == x86_64 ]]; then SRC=2505 && EXP=248 && SDCARD=3T RUN_ERR; fi

# rv32i loads a constant that is an odd 6-bit value shifted left with 'addi'
# and 'slli', as llvm does, also at the largest and smallest such value
SRC=2540 && EXP=0 && RUN

# an element before the last one of a bulk operand is within its array, the
# end of the array is no element; rejected at the parse, before the next line
SRC=2560 && COMPERR

# a bulk write from a constant index of an unsized array parameter reaches
# the elements after it, so an earlier argument that reads one is rejected
SRC=2561 && COMPERR

# the run-time index of an element before the last one of a bulk operand is
# checked as an element, not as the end of a range
SRC=2562 && EXP=255 && RUN_ERR

# a field after a run-time index may be in any element, so every element must
# be set before it is read
SRC=2563 && COMPERR

# a constant has no field of any name, also of one that is no valid name
SRC=2564 && COMPERR

# x86: a read of an element into memory frees its index register before the
# copy takes one, ten nested loops hold every other register
if [[ $MACHINE == x86_64 ]]; then SRC=2565 && EXP=4 && RUN; fi

# the arithmetic of a conversion wraps also in an operand computed in a
# scratch register, e.g. the '(b + c)' of 'i8(a + (b + c))'
SRC=2566 && EXP=44 && OPTS="--checks=noub,line" RUN

# a 'bool' element of a constant array literal is compiled, not packed, so the
# elements of a condition after the one that decides it are checked
SRC=2567 && COMPERR

# the constant elements of an array literal are stored as packed bytes, not
# one element at a time; the instructions of the lines marked '# folds' are
# pinned
SRC=2568 && EXP=0 && RUN
SRC=2568 && LISTING folds

# the elements after a list are zeroed at the alignment of the element type,
# also behind an address whose alignment only the type gives
SRC=2569 && EXP=3 && RUN
if [[ $MACHINE != x86_64 ]]; then SRC=2569 && LISTING widths; fi

# the unlisted fields after a byte are zeroed at the alignment of their
# offset, not of the type, behind an address whose alignment only the type
# gives
SRC=2570 && EXP=1 && RUN
if [[ $MACHINE != x86_64 ]]; then SRC=2570 && LISTING widths; fi

# a 'let' that folds to the 'n' of a 'foo' only at a call keeps the type of
# its variable, the default type: 'm == x' with 'x' an 'i8' compares at it
SRC=2571 && EXP=2 && RUN

# a constant zero shifted right folds to zero, also at the 64 bits of 'int'
SRC=2600 && EXP=0 && RUN

# a constant comparison '<=' of equal values holds
SRC=2601 && EXP=0 && RUN

# a constant quotient of the minimum by -1 wraps before the next operation
SRC=2602 && EXP=0 && RUN

# constant divisors whose product wraps at the width are not merged
SRC=2603 && EXP=0 && RUN

# --checks=division: the minimum of 'i8' divided by a constant -1 panics
SRC=2604 && EXP=253 && OPTS="--checks=division" RUN_ERR

# a narrowing conversion computes a list at its own width when a later
# element reads high bits
SRC=2605 && EXP=0 && RUN

# --checks=noub: a constant bitwise operation of the minimum and -1 folds
SRC=2606 && EXP=0 && OPTS="--checks=noub" RUN

# --checks=noub: the negation of the left side of a comparison is checked
SRC=2607 && EXP=249 && OPTS="--checks=noub" RUN_ERR

# a constant enclosed list wraps after its unary ops before it is read
SRC=2608 && EXP=0 && RUN

# a constant shifted left wraps at its width before the next operation
SRC=2609 && EXP=0 && RUN

# without the overflow check an i8 difference in a register wraps at its width
SRC=2520 && EXP=0 && RUN

# without the overflow check the negation of the minimum i8 in a register wraps
SRC=2521 && EXP=0 && RUN

# a boolean of 'x > 2047' and 'x <= 2047': rv32i compares with 2047 in a
# register, the threshold 2048 of an 'slti' fits no immediate
SRC=2522 && EXP=0 && RUN

# a quotient and remainder by the minimum i32 divide the magnitudes unsigned
SRC=2523 && EXP=0 && RUN

# a difference with the constant 2048 is one 'addi' of -2048, pinned
SRC=2524 && EXP=0 && RUN
SRC=2524 && LISTING folds

# a constant right shift of a negative value keeps its sign
SRC=2525 && EXP=0 && RUN

# an i8 conversion of an 'xor' of i32 values keeps only the bits of the i8
SRC=2526 && EXP=0 && RUN

# an 'i16' element at a variable index is addressed with the index scaled by 2
SRC=2760 && EXP=0 && RUN

# every scratch register holds a value of each width
SRC=2761 && EXP=0 && RUN

# the form x86_64 picks for a zero, a copy and a string of a known size; the
# instructions of the lines marked '# folds' are pinned
SRC=2762 && EXP=0 && RUN
if [[ $MACHINE == x86_64 ]]; then SRC=2762 && LISTING folds; fi

# the padding of a call result is zeroed at the alignment of its offset, not of
# the type, behind an address whose alignment only the type gives
SRC=2763 && EXP=6 && RUN
if [[ $MACHINE != x86_64 ]]; then SRC=2763 && LISTING folds; fi

# the local 'a' of a deeper block is not the parameter 'a', which the body does
# not use, so 'x' may be passed twice
SRC=2764 && EXP=0 && RUN

# a 'foo' without braces whose body starts with the name after the array
SRC=2765 && EXP=0 && RUN

# an operand whose argument reads the destination and whose body reads other
# storage, the list is computed in a register
SRC=2766 && EXP=0 && RUN

# a global written and then read at one path stays written for the arguments
SRC=2640 && COMPERR

# a global used at two paths keeps both, the field written is the argument
SRC=2641 && COMPERR

# a 'break' checked only after an inlined 'exit' leaves the loop end unreached
SRC=2642 && EXP=3 && RUN
SRC=2642 && LISTING folds

# a branch skipped for an array length in a noinline body is not checked
SRC=2643 && EXP=3 && RUN

# the result of a method may hide a constant of its generic type
SRC=2644 && EXP=7 && RUN

# a generic body sees only the data defined before it
SRC=2645 && COMPERR

# --checks=frame: a body compiled after a larger one keeps its own frame size
SRC=2646 && EXP=3 && OPTS="--vars=112 --checks=frame" RUN

# the untyped constants of a list in a conversion are checked at the default
# type: '0xfedc1234' fits on x86_64, not on rv32i
if [[ $MACHINE == x86_64 ]]; then SRC=2720 && EXP=53 && RUN; fi
if [[ $MACHINE != x86_64 ]]; then SRC=2720 && COMPERR; fi

# a conversion computes its argument in the destination when it can; the
# instructions of the lines marked '# folds' are pinned
SRC=2721 && EXP=178 && RUN
SRC=2721 && LISTING folds

# the argument of a conversion computed in a scratch register wraps under the
# overflow check
SRC=2722 && EXP=144 && OPTS="--checks=noub,line" RUN

# the unary ops of a conversion of a 'bool' call apply to the converted copy
SRC=2723 && EXP=253 && RUN

# a 'break' before an inner loop narrows what is set after the outer loop
SRC=2724 && COMPERR

# the breaks of an inner loop are its own, an outer 'break' does not narrow
# what is set after it
SRC=2725 && EXP=11 && RUN

# the operand of a product by a helper call is an inlined result that an early
# 'return' also sets, so the copy into the helper argument stays
SRC=2580 && EXP=22 && RUN

# a dividend loaded right after the store of the same variable is loaded into
# the division register, so the load stays
SRC=2581 && EXP=3 && RUN

# a load of what the instruction before it stored into the same register is
# removed, a dword load on x86_64 too; the lines marked '# folds' are pinned
SRC=2582 && EXP=51 && RUN
SRC=2582 && LISTING folds

# the jump that ends a failure handler goes to the next code, after the data
# of the handler in another section, so it is removed
SRC=2583 && EXP=3 && DIFFNOPT

# a branch over the jump to the end of an 'if' is inverted to the signed
# inverse, which differs from the unsigned one for a negative operand
SRC=2584 && EXP=15 && RUN

# rv32i: the backward branch of a 'continue' 4096 bytes after the start of its
# loop stays a branch, 4100 bytes after it grows to the inverted branch and 'j'
SRC=2585 && EXP=5 && RUN

# rv32i: two branches in a row to the end of an 'if' compare registers that
# the arguments of an inlined function hold, the first one stays
SRC=2586 && EXP=21 && RUN

# a 'continue' under an 'if' that ends the body of a loop: the inverted branch
# and the jump back after it go to the start of the loop, the jump stays
SRC=2587 && EXP=54 && RUN

# --checks=overflow: a product by a power of two that overflows panics
SRC=2680 && EXP=249 && OPTS="--checks=overflow" RUN_ERR

# --checks=overflow: the minimum of a width multiplied by -1 panics
SRC=2681 && EXP=249 && OPTS="--checks=overflow" RUN_ERR

# the 4 bytes of a string stored with an immediate are a signed word
SRC=2682 && EXP=1 && RUN
SRC=2682 && LISTING stores

# a result with more padding gaps than are zeroed one by one is zeroed whole
SRC=2683 && EXP=0 && RUN

# --checks=stack: a call does not save the variables base
if [[ $MACHINE == rv32i-qemu || $MACHINE == rv32i-fpga ]]; then SRC=2684 && EXP=0 && OPTS="--stack=0x1000 --checks=stack" RUN; fi

# the registers an expression holds survive a sector routine that changes two
if [[ $MACHINE != rv32i-qemu ]]; then SRC=2685 && EXP=16 && SDCARD=1M RUN; fi

# x86_64: a 'foo' started with 6 scratch registers held keeps its counter in
# memory
SRC=2686 && EXP=53 && RUN

# a product by the minimum of its width is a shift, by minus one a negation
SRC=2687 && EXP=0 && RUN
SRC=2687 && LISTING folds

# rv32i: a copy from an element loads into the register of its address
if [[ $MACHINE != x86_64 ]]; then SRC=2688 && EXP=29 && RUN; fi

# the peak of the registers is in a call inlined in a noinline body
SRC=2800 && EXP=0 && RUN

# the check of a noinline body without its call does not take an inlined
# recursion that an unsized array parameter ends to nest alike at every call
SRC=2801 && EXP=1 && RUN

# the check of a function that takes only its result from a call ends an
# inlined recursion that runs out of registers, the call compiles it whole
SRC=2802 && EXP=0 && RUN

# an argument of unknown length: a noinline call checks the known lengths too
SRC=2840 && COMPERR
SRC=2841 && COMPERR

# such a checked body passes the known lengths on, as inlined calls do
SRC=2842 && COMPERR
SRC=2847 && COMPERR

# such a checked body ends an inlined recursion at a limit, as inlined
SRC=2843 && EXP=5 && RUN
SRC=2844 && EXP=5 && RUN

# such a checked body does not check its skipped code, as inlined
SRC=2845 && EXP=0 && RUN
SRC=2846 && EXP=0 && RUN

# 'write' to a descriptor other than 1 and 2 returns -9 on every target
SRC=2860 && DIFF

# 'write' to 2 reaches standard error, 'read' from 2 returns -9
SRC=2861 && EXP=0 && RUN_ERR

# 'read' from a descriptor other than 0 returns -9 on every target
SRC=2862 && DIFFINP

# the sector -1 is 2^32 - 1 on every target, past the end of a card of
# 2^32 - 1 sectors
if [[ $MACHINE == x86_64 || $MACHINE == rv32i ]]; then SRC=2850 && EXP=248 && SDCARD=2199023255040 RUN_ERR; fi

# the sectors -2147483648 and 2147483647 are 2^31 and 2^31 - 1, apart
if [[ $MACHINE != rv32i-qemu ]]; then SRC=2851 && EXP=1 && SDCARD=1100G RUN; fi

# a sector computed negative at run time is its value modulo 2^32
if [[ $MACHINE != rv32i-qemu ]]; then SRC=2852 && EXP=5 && SDCARD=2T RUN; fi

# x86_64: a sector below -2^31 panics even when its value modulo 2^32 is a
# sector of the image
if [[ $MACHINE == x86_64 ]]; then SRC=2853 && EXP=248 && SDCARD=1100G RUN_ERR; fi

# x86_64: the sector 4294967295 is the sector -1
if [[ $MACHINE == x86_64 ]]; then SRC=2854 && EXP=7 && SDCARD=2T RUN; fi

# a 'sector_write' without a card panics, also with a 'sector_read' and on qemu
if [[ $MACHINE != rv32i-fpga ]]; then SRC=2870 && EXP=248 && RUN_ERR; fi
if [[ $MACHINE != rv32i-fpga ]]; then SRC=2871 && EXP=248 && RUN_ERR; fi

# 'read' from a descriptor other than 0 returns -9 in a program without 'write'
SRC=2872 && EXP=0 && RUN

# an element of 512 bytes divides the sector
if [[ $MACHINE != rv32i-qemu ]]; then SRC=2873 && EXP=7 && SDCARD=1M RUN; fi

# after a sector transfer the descriptor 3 of the card image is not served on
# any target
if [[ $MACHINE != rv32i-qemu ]]; then SRC=2900 && SDCARD=1M DIFF; fi

# x86_64: a descriptor is compared at its full width
# note: the harness redirects standard input, so 'write(0)' and 'read(1)' at a
#       terminal, which linux would serve, are not tested
if [[ $MACHINE == x86_64 ]]; then SRC=2901 && DIFF; fi

# a typed array literal assigned to an unsized array parameter names no length
SRC=2910 && COMPERR

# a version that alone runs out of inlined call levels is dropped
SRC=2911 && EXP=2 && RUN

# with only the upper bound check a negative run-time index passes
SRC=2920 && EXP=0 && OPTS="--checks=upper" RUN

# a run-time exit code is taken modulo 256
SRC=2921 && EXP=255 && RUN
SRC=2922 && EXP=44 && RUN

# 'write' and 'read' follow 'exit', which stays the next code of the report of
# a line, and a program without one of them does not emit it
SRC=2960 && EXP=3 && DIFFNOPT
SRC=2961 && EXP=4 && DIFFNOPT

# without a failure handler, which writes its message on the uart targets, a
# program without 'write' does not emit it
SRC=2962 && EXP=0 && DIFFNOPT

# a generic parameter named like the base of its generic type
SRC=2963 && COMPERR

# the default type mixes with 'i32' as on every target: narrowed into it, a
# wider comparison side, not the type of a 'mut' parameter, widened from it
SRC=2964 && COMPERR
SRC=2965 && COMPERR
SRC=2966 && COMPERR
SRC=2967 && EXP=0 && RUN

# an 'i32' result widens into the default type, inlined and noinline
SRC=2968 && EXP=3 && RUN

# a conversion to the default type computes an 'i32' list with 'array_length'
# in an 'i32' scratch on a 32-bit target
SRC=2969 && EXP=2 && RUN

# an 'int' variable for an 'i32' parameter hints at the conversion also where
# the default type is 32 bits wide
SRC=2970 && COMPERR

# a hex escape ends before the escape after it, which is not quoted
SRC=2990 && COMPERR

# a run of semicolons after a statement is reported at its first one
SRC=2991 && COMPERR

# a generic body without its '}' ends at the next definition, as a plain
# body does
SRC=2993 && COMPERR

# a generic type without its '}' ends at the next definition
SRC=2994 && COMPERR

# a record '==' past 2 GiB under ten live values borrows 'rcx' for its address
# before the count of 'repe cmpsq' takes it
if [[ $MACHINE == x86_64 ]]; then SRC=2995 && EXP=111 && OPTS="--vars=0x80000100" RUN; fi

# two noinline functions whose labels share their first 4095 characters
SRC=2996 && EXP=3 && RUN

# an error in a method instance names the alias that made it, also when a
# call compiles the body or instantiates a method with type parameters
SRC=2997 && COMPERR
SRC=2998 && COMPERR
SRC=2999 && COMPERR

# an untyped 'let' of one constant keeps its value whole, as its literal
SRC=3000 && EXP=1 && RUN

# an untyped 'let' of one constant is checked where it is used: does not fit
# 'int' on rv32i
if [[ $MACHINE != x86_64 ]]; then SRC=3001 && COMPERR; fi

# an untyped 'let' of one constant is folded whole before the default type, so
# under the overflow check a negated constant is not rejected on rv32i
SRC=3002 && EXP=1 && OPTS="--checks=noub" RUN

# --checks=stack: the bound of the check is exact, the deepest recursion that
# fits a stack of 4 KB runs and one call more panics
if [[ $MACHINE == rv32i-qemu || $MACHINE == rv32i-fpga ]]; then SRC=3130 && EXP=0 && OPTS="--stack=0x1000 --checks=stack" RUN; fi
if [[ $MACHINE == rv32i-qemu || $MACHINE == rv32i-fpga ]]; then SRC=3131 && EXP=250 && OPTS="--stack=0x1000 --checks=stack" RUN_ERR; fi

# a division under 27 live values: on rv32i the scratch registers are taken
# past 'a4', which the division routine changes, so the call saves them;
# x86_64 has fewer registers
if [[ $MACHINE != x86_64 ]]; then SRC=3132 && EXP=0 && RUN; fi

# a run-time index of an unsized array parameter may be any element, so it
# shares storage with a constant element of the same array
SRC=3133 && COMPERR

# a copy between two variables past the 12-bit offsets of rv32i adds the upper
# part of their addresses to the base once (listing in 'test-cli.sh')
SRC=3135 && EXP=7 && RUN

# a 'bool' variable in memory that is tested right after it is set (x86_64
# removes the test, listing in 'test-cli.sh')
SRC=3134 && EXP=1 && RUN

# skipped code inside a version that runs out of registers only in the second
# version drops that version, the first is kept
if [[ $MACHINE == x86_64 ]]; then SRC=3150 && EXP=8 && RUN; fi
if [[ $MACHINE != x86_64 ]]; then SRC=3151 && EXP=8 && RUN; fi

# so the verdict does not depend on '--versions': a choice inside a version
# compiles its second version only with 'nested' and 'last'
if [[ $MACHINE == x86_64 ]]; then SRC=3152 && EXP=9 && OPTS="--versions=nested" RUN; fi
if [[ $MACHINE != x86_64 ]]; then SRC=3153 && EXP=9 && OPTS="--versions=nested" RUN; fi

# the ',' of written type arguments ends no argument where a deduced call
# looks ahead for the argument that tells a type
SRC=3330 && EXP=144 && RUN

# so a literal after such an argument tells no type
SRC=3331 && COMPERR

# and the one argument of a call deduced from its result is not two
SRC=3332 && COMPERR

# the result of a generic method is deduced from a 'bool' destination like
# that of a generic function
SRC=3360 && EXP=36 && RUN

# an argument of a deduced call that is not there is reported before the ','
# after it, not as a trailing ','
SRC=3361 && COMPERR

# the arguments before a missing deducing argument are reported in order
SRC=3362 && COMPERR

# an argument that tells its type is parsed before a missing ',' after it
SRC=3363 && COMPERR

# an argument before a missing deducing argument is parsed at the type of
# its parameter: an instance literal that names its type, a 'bool' for an
# 'i8'
SRC=3364 && COMPERR
SRC=3365 && COMPERR

# a generic call before a missing deducing argument takes its type from the
# parameter
SRC=3367 && COMPERR

# a parameter declared with a parameter of the generic type of the method:
# a type gives the type of the argument, a constant none
SRC=3368 && COMPERR
SRC=3369 && COMPERR

# a deduced generic call stored in a 'bool' whose argument tells another type
# for its result is rejected like the call with written type arguments
SRC=3370 && COMPERR
SRC=3371 && COMPERR

# what follows a deduced generic call stored in a 'bool' is reported as after
# any other condition
SRC=3450 && COMPERR
SRC=3451 && COMPERR
SRC=3452 && COMPERR

# a built-in type alone where a 'mut' parameter has another type is reported
# by its type
SRC=3453 && COMPERR
SRC=3454 && COMPERR

# x86_64 and rv32i keep the card image above the standard descriptors: a
# program started without one of them does not reach the image with 'read' or
# 'write', and a panic does not print into it
if [[ $MACHINE == x86_64 || $MACHINE == rv32i ]]; then SRC=3470 && SDCARD=1M DIFFPY; fi

# also without two or all three of them, when the lowest free descriptor after
# the open is another standard one
if [[ $MACHINE == x86_64 || $MACHINE == rv32i ]]; then SRC=7000 && SDCARD=1M DIFFPY; fi

# x86_64 and rv32i: a card image that shrinks after it is opened makes the
# transfer of a sector it no longer holds short, which panics
if [[ $MACHINE == x86_64 || $MACHINE == rv32i ]]; then SRC=7002 && SDCARD=1M DIFFPY; fi

# a character that looks like a space or like nothing and is no space of
# Unicode is escaped in a message: the braille blank, a variation selector
# and a format character
SRC=3480 && COMPERR
SRC=3481 && COMPERR
SRC=3482 && COMPERR

# the two versions of a list lay out one read-only constant differently under
# the same label: the constants of the dropped version leave the table
SRC=3490 && EXP=116 && RUN

# the second version of a list runs out of variable storage after it added a
# read-only constant laid out differently under the label of the kept one:
# the constants of a version that fails leave the table
if [[ $MACHINE != x86_64 ]]; then SRC=3500 && EXP=117 && OPTS="--vars=64 --checks=upper,lower,line" RUN; fi

# a type lists the bytes its fields cover as its fields are added, so the
# padding of a result is found without walking nested types and arrays: types
# on both sides of the gap counts that are zeroed one by one (8241 compares
# the stores)
SRC=3510 && EXP=0 && RUN

# a generic noinline function with an array parameter gets a body for each
# array length of its instance
SRC=3530 && EXP=12 && RUN

# an 'int' conversion of a narrower list inside an 'i32' conversion computes
# the list in a register of type 'int', which takes the 'int' result of a call
# or the 'array_length' of an unsized parameter in it, also on rv32i where
# 'int' and 'i32' have the same size
SRC=3540 && EXP=20 && RUN

# without the division check the minimum divided by -1 wraps to the minimum,
# folded as at run time, and the next division reads the wrapped value
SRC=3541 && EXP=6 && OPTS="--checks=upper,lower" RUN

# a skipped generic body without its closing brace ends at an operator and
# the whitespace after it
SRC=3570 && COMPERR

# an 'i32' conversion of a call that takes or writes its 'int' destination
# makes the result in a register on every target, also on rv32i where 'int'
# and 'i32' have the same size, so the destination does not share storage
# with the result
SRC=3550 && EXP=14 && RUN

# an 'array_length' in a 'dat' of a narrower type is reported as narrowed, as
# a typed constant in its place, on every target
SRC=3551 && COMPERR

# an 'int' conversion of a narrower call with a unary op is computed in its
# destination on every target, also on rv32i where 'int' and 'i32' have the
# same size, so a destination that the call takes is rejected there too
SRC=3552 && COMPERR

# the check of a body without its call binds only the arguments of an
# inlined recursion that no constant ends, also one level deeper, inside a
# recursion that it expands
SRC=3800 && EXP=2 && RUN

# a stored comparison, a negation, a complement and an increment of variables
# past 2 GiB lower the address through a scratch register
if [[ $MACHINE == x86_64 ]]; then SRC=3920 && EXP=10 && OPTS="--vars=0x80000100" RUN; fi

# a type parameter hides a global constant of its name also where it is
# written as a generic argument: of a call, of a method call and of a base
SRC=3940 && EXP=67 && RUN

# a type parameter named like a global constant is no constant: as the
# argument of a constant parameter it is rejected, the global is not taken
SRC=3941 && COMPERR

# a statement compiled in two versions that leaves on every path, here by an
# inlined 'exit' in an arithmetic list, ends the path of the code after it,
# which an inlined call with a constant argument then does not compile
SRC=3960 && EXP=3 && RUN

# an 'else if' after a branch condition that never returns is not reached,
# also one whose condition folds to true, nor is the code after the 'if'
SRC=3961 && EXP=4 && RUN

# a call that tells no type checks each argument at the type its parameter has
# in the generic function: a type parameter of the function that calls does
# not name it, and in a method the generic type names its instance
SRC=4000 && COMPERR
SRC=4001 && COMPERR

# a call that tells no type reports an argument at the type arguments deduced
# before it, and what follows a literal it skips, as a call without type
# parameters
SRC=4200 && COMPERR
SRC=4201 && COMPERR

# a call that tells no type reports an argument at a type parameter deduced
# from an argument before it, also one declared after the type parameter not
# deduced, and reads no deducing argument after the arguments it reports
SRC=4220 && COMPERR
SRC=4221 && COMPERR
SRC=4222 && COMPERR

# a call that tells no type skips a literal that an operator continues or that
# is reached into, its error depends on the type not deduced
SRC=4223 && COMPERR
SRC=4224 && COMPERR

# a generic call takes the type of its destination for its result also at a
# 'mut' parameter, which rejects it as not a variable
SRC=4240 && COMPERR

# a call that tells no type reads the deducing argument of a type parameter
# declared after the one not deduced when it reaches it, and parses a deducing
# argument as the call does, its literal names its type
SRC=4260 && COMPERR
SRC=4261 && COMPERR
SRC=4262 && COMPERR

# a type parameter is deduced only from its deducing argument, not from a later
# argument declared with it, and from the destination only when the result is
# declared with it
SRC=4263 && COMPERR
SRC=4264 && COMPERR
SRC=4265 && EXP=1 && RUN

# a type parameter declared after the one not deduced takes the destination
# when the parse reaches its deducing argument, which tells nothing
SRC=4300 && COMPERR

# a literal that names its type at a 'mut' parameter is not a variable
SRC=4340 && COMPERR

# an argument of a parameter with no known type is parsed at the type it tells
SRC=4341 && COMPERR

# a variable before '{' tells no type, the destination stays
SRC=4342 && COMPERR

# the rules of a signature that need no types are checked before the type of
# the result is resolved, so the first error is reported
SRC=4360 && COMPERR
SRC=4361 && COMPERR
SRC=4362 && COMPERR

# the rules of a signature come in source order, the 'mut' before the result
SRC=4560 && COMPERR
SRC=4561 && COMPERR

# the mirror of 4000: an argument that is wrong at the global type its
# parameter names is rejected for itself, the type parameter of that name in
# the function that calls does not accept it
SRC=3981 && COMPERR

# a conversion with unary ops into a destination of its type is made in a
# register with the overflow check off as on, so a call in its argument does
# not write the destination: accepted either way
SRC=4520 && EXP=8 && RUN
SRC=4521 && EXP=8 && OPTS="--checks=noub" RUN

# a copy of a copy is removed too: the copies are tried in order, so the
# second is tried with the source the fold of the first gave it
SRC=4920 && EXP=0 && RUN
SRC=4920 && LISTING folds

# x86: a variable shift with all fourteen registers live needs 'rcx', which
# holds its count: rejected; the rv32i targets have the registers
if [[ $MACHINE == x86_64 ]]; then SRC=4940 && COMPERR; else SRC=4940 && EXP=15 && RUN; fi

# a conversion inside a conversion widens its narrower argument before its
# unary ops
SRC=5420 && EXP=0 && RUN

# a 'read' into a 'mut' parameter writes its argument: 'f(a, a)' of an 'f'
# that reads into 'u' and then reads 'v' is rejected
SRC=5460 && COMPERR

# a 'read' into a global is a write of the global in the record of the
# function: 'f(g)' of an 'f' that reads into 'g' and reads 'v' is rejected
SRC=5461 && COMPERR

# a run-time count from a constant start is checked against the elements after
# the start
SRC=5580 && EXP=255 && RUN_ERR

# a run-time start moves the buffer by whole elements wider than a register
SRC=5581 && DIFF

# a folded '>>' of a negative constant shifts in its sign bit
SRC=5700 && EXP=0 && RUN

# failed checks at the same line of two files have stubs of their own, the
# panic names the included file
SRC=5980 && EXP=255 && RUN_ERR

# rv32i: a remainder into the temporary of a noinline call argument while
# 'a1', where the helper returns it, holds a value of the expression around:
# the result is kept in another register before the saved ones are restored
if [[ $MACHINE != x86_64 ]]; then SRC=6060 && EXP=7 && RUN; fi

# the register report after the code: the frames at the first of two equal
# peaks, the frames worth making noinline, the most registers each callee
# holds itself without the backend's own, and what the noinline calls save;
# the script prints the report and the most scratch registers of the footer
SRC=6061 && DIFFPY

# rv32i: a remainder into the temporary of a noinline call argument takes a
# register for its result while the helper keeps only its first argument
if [[ $MACHINE != x86_64 ]]; then SRC=6062 && EXP=37 && RUN; fi

# rv32i: a far element as the divisor deep in an expression, the helper keeps
# 'a0' while the address is built: out of scratch registers with one free but
# kept by the operation, which the report counts
if [[ $MACHINE != x86_64 ]]; then SRC=7120 && COMPERR; fi

# rv32i: a product whose factor is an element of an array past 2 KiB of
# variables, with the nesting holding the scratch registers before 'a7': the
# version computed in the destination runs out of registers, since the
# address of the element needs one besides 'a0' and 'a1', which hold the
# factors of the helper, and the other version is kept
if [[ $MACHINE != x86_64 ]]; then SRC=6063 && EXP=65 && RUN; fi

# x86_64: a comparison right after the 'setcc' that stores a bool is not a
# test of the stored value, so the branch after it reads the flags of its own
# comparison
SRC=6100 && EXP=0 && RUN

# a result written field by field has the padding after each element of an
# array field zeroed, for an element type of one run of bytes with padding at
# its end, on a frame that an earlier call left nonzero
SRC=6160 && EXP=0 && RUN

# a 'dat' of a user type places each field after padding of 1 and 2 bytes,
# also in a nested instance and in an array of the type
SRC=6161 && EXP=0 && RUN

# --checks=stack: a recursion that keeps values in registers across its calls
# fits a stack of exactly what the checks reserve, 16 B less panics
if [[ $MACHINE == rv32i-qemu || $MACHINE == rv32i-fpga ]]; then SRC=6220 && EXP=0 && OPTS="--stack=720 --checks=stack" RUN; fi
if [[ $MACHINE == rv32i-qemu || $MACHINE == rv32i-fpga ]]; then SRC=6220 && EXP=250 && OPTS="--stack=704 --checks=stack" RUN_ERR; fi

# --checks=frame: a recursion whose last frame ends exactly at the end of
# '--vars' passes (rv32i: 4 B are left, 8236 has the exact fit), 16 B less
# panics; x86_64 has other frame sizes
if [[ $MACHINE != x86_64 ]]; then SRC=6221 && EXP=0 && OPTS="--vars=320 --checks=frame" RUN; fi
if [[ $MACHINE != x86_64 ]]; then SRC=6221 && EXP=254 && OPTS="--vars=304 --checks=frame" RUN_ERR; fi
if [[ $MACHINE == x86_64 ]]; then SRC=6221 && EXP=0 && OPTS="--vars=544 --checks=frame" RUN; fi
if [[ $MACHINE == x86_64 ]]; then SRC=6221 && EXP=254 && OPTS="--vars=528 --checks=frame" RUN_ERR; fi

# --checks=upper,line: a run-time start and count whose end passes the largest
# 32-bit int fail the bounds check of the range, on rv32i the end is compared
# unsigned
SRC=6260 && EXP=255 && OPTS="--checks=upper,line" RUN_ERR

# --checks=upper: a run-time range with a negative start whose end is inside
# the array passes on every target, as a negative index does
SRC=6261 && EXP=0 && OPTS="--checks=upper" RUN

# without the overflow check constant divisors merge, but not a divisor of
# -1: 'm / -1 / 2' of the minimum panics at the '-1'
SRC=6420 && EXP=253 && OPTS="--checks=noub,-overflow" RUN_ERR

# 'main' that is 'noinline' and has type parameters reports the leftmost
# error, 'noinline', as the head is checked in source order
SRC=6380 && COMPERR

# a call of the function it is in reaches its arguments whole: the swapped
# recursive call makes 'f' write its second argument, a global it reads
SRC=6440 && COMPERR

# the start of a bulk operand at a constant index of an unsized array reaches
# from that element on, so a global element before it is not shared
SRC=6441 && EXP=52 && RUN

# a 'foo' over an array of the result reads every element, so all must be set
# before it
SRC=6460 && COMPERR

# the 'else' after a branch true at the parse reads no unset result
SRC=6461 && COMPERR

# --checks=stack: a call that saves one register reserves its aligned area of
# 16 B, 126 calls of 32 B fit a stack of 4 KB, 16 B less panics
if [[ $MACHINE == rv32i-qemu || $MACHINE == rv32i-fpga ]]; then SRC=6520 && EXP=0 && OPTS="--stack=4096 --checks=stack" RUN; fi
if [[ $MACHINE == rv32i-qemu || $MACHINE == rv32i-fpga ]]; then SRC=6520 && EXP=250 && OPTS="--stack=4080 --checks=stack" RUN_ERR; fi

# --checks=stack: the receiver register a noinline method saves at its calls
# is counted, the recursion fits a stack of 2944 B, 16 B less panics
if [[ $MACHINE == rv32i-qemu || $MACHINE == rv32i-fpga ]]; then SRC=6521 && EXP=0 && OPTS="--stack=2944 --checks=stack" RUN; fi
if [[ $MACHINE == rv32i-qemu || $MACHINE == rv32i-fpga ]]; then SRC=6521 && EXP=250 && OPTS="--stack=2928 --checks=stack" RUN_ERR; fi

# a noinline method calling a noinline method of an element of another array,
# indexed by a run-time value, reads its own receiver after the call
SRC=6522 && EXP=0 && RUN

# a string continued after a backslash is one line in the comments of the
# listing, without its line end, also a crlf one
SRC=6540 && DIFFPY

# --checks=upper,line: the bounds check of a run-time start and count of
# 'write' names the line of the start, not the line of the count
SRC=6581 && EXP=255 && OPTS="--checks=upper,line" RUN_ERR

# --checks=lower: the index 'i - 2' is checked whole, not 'i' with the '- 2'
# folded into the address
SRC=6582 && EXP=255 && OPTS="--checks=lower,line" RUN_ERR

# --checks=noub: the stack check is on with the frame check, a recursion whose
# frames fit in '--vars' panics on a stack of 4 KB; x86_64 and rv32i have no
# stack check
if [[ $MACHINE == rv32i-qemu || $MACHINE == rv32i-fpga ]]; then SRC=6583 && EXP=250 && OPTS="--stack=4096 --checks=noub,line" RUN_ERR; fi
if [[ $MACHINE == x86_64 || $MACHINE == rv32i ]]; then SRC=6583 && EXP=0 && OPTS="--checks=noub,line" RUN; fi

# --checks=overflow: a product whose partial sums carry out of 32 bits panics
SRC=6660 && EXP=249 && OPTS="--checks=overflow" RUN_ERR

# --checks=overflow: a product whose multiplicand loses its top bit panics,
# also when the bits it keeps fit the width
SRC=6661 && EXP=249 && OPTS="--checks=overflow" RUN_ERR

# --checks=overflow: a product written to the element it multiplies panics
SRC=6662 && EXP=249 && OPTS="--checks=overflow" RUN_ERR

# --checks=overflow: the argument of a conversion of typed constants wraps
SRC=6663 && EXP=0 && OPTS="--checks=overflow" RUN

# rv32i: a constant exit code that does not fit 'int' is rejected as such, not
# by its wrapped value
if [[ $MACHINE != x86_64 ]]; then SRC=6700 && COMPERR; fi

# a constant exit code past 255 is rejected
SRC=6680 && COMPERR

# a generic body sees the definitions before it also after an instance made
# inside it ends
SRC=6760 && COMPERR

# the range of the destination is checked on its own: a run-time count whose
# source range fits and whose destination range passes the end panics
SRC=6840 && EXP=255 && RUN_ERR

# the range of the second array is checked on its own: a constant count whose
# first range fits and whose second range passes the end panics
SRC=6841 && EXP=255 && RUN_ERR

# what a method writes through a method of its receiver is in its record:
# passing a part of the receiver that the inner call writes is rejected
SRC=6860 && COMPERR

# a 'continue' does not reach the end of a 'loop': with a constant argument the
# 'break' folds away and the recursion after the loop is not expanded
SRC=6900 && EXP=6 && RUN

# constants merged without the overflow check wrap at the width of the list
SRC=6920 && EXP=0 && RUN

# a descriptor above 2 is not served also when it is open: 'write' and 'read'
# of 3 and 4, open to a file, return -9 and the file stays empty
SRC=6960 && DIFFPY

# 'write' reads its buffer at the call: a call in its count or start that may
# write the buffer is rejected
SRC=6961 && COMPERR

# a constant start moves the address by all of its bytes, also past what an
# rv32i immediate reaches
SRC=6962 && DIFFINP

# --checks=frame: the storage of a block skipped at compile time, compiled in a
# dry run, is not part of the frame, eleven frames fit in 512 B
SRC=7020 && EXP=0 && OPTS="--vars=512 --checks=frame" RUN

# 'main' with parameters is reported before a later error of its signature,
# the error furthest left comes first
SRC=7040 && COMPERR

# the array of a 'foo' is taken before its count: a count whose call writes the
# run-time index of the array iterates the element of the index before the
# call, inlined and noinline
SRC=7060 && EXP=0 && RUN

# a 'bool' call result converted inside a narrower conversion is copied out of
# its register before the inner unary ops apply, e.g. 'i8(-i16(t()))' is -1
SRC=7100 && EXP=0 && RUN

# a carriage return without a line feed in an included file is rejected
SRC=7140 && COMPERR

# an error at the end of an included file that ends with a line feed is shown
# after its last token
SRC=7141 && COMPERR

# a conversion wider than the list of a 'let' is rejected as narrowed, also
# under the overflow check, which folds it at the width of the list
SRC=7180 && OPTS="--checks=noub" COMPERR

# a conversion wider than the side of a comparison is rejected as narrowed,
# also under the overflow check
SRC=7181 && OPTS="--checks=noub" COMPERR

# a typed constant wider than the list of a 'let' is rejected as narrowed like
# a variable, also when its negation overflows at the width of the list
SRC=7182 && OPTS="--checks=noub" COMPERR

# a constant remainder has the sign of the dividend as at run time, and a
# constant conversion wraps at its type also in a wider list
SRC=7183 && EXP=0 && RUN

# an operand wider than its use in a nested list, and an untyped constant
# that does not fit, are narrowed before an overflow is checked, so the
# message does not depend on the checks
SRC=7220 && OPTS="--checks=noub" COMPERR
SRC=7221 && OPTS="--checks=noub" COMPERR

# a constant bound to a parameter of an inlined call keeps its 64 bits
if [[ $MACHINE == x86_64 ]]; then SRC=7240 && EXP=0 && RUN; fi

# a 'bool' read as a byte other than 0 or 1 converts to the byte sign extended
# on every target, also as the result of a call
if [[ $MACHINE != rv32i-qemu ]]; then SRC=7340 && SDCARD=1M DIFF; fi

# a copy and a comparison of no elements at a run-time start of the same
# array copy nothing and compare equal, with no overlap check (listing in
# 'test-cli.sh')
SRC=7420 && EXP=1 && OPTS="--checks=overlap" RUN

# a string in an instance literal writes the bytes of its field before the
# fields after it, so a later field that reads one of those bytes is rejected
SRC=7480 && COMPERR

# a ';' alone where a delimiter is expected is reported as unused, as one
# that ends a word ('unused_semicolon_message')
SRC=7500 && COMPERR

# a comment after a call that is the whole line is not part of the line,
# the frame of the call does not quote it
SRC=7530 && COMPERR

# the line of a call frame that ends inside a string continued on the next
# line shows more than the call, the frame quotes it
SRC=7531 && COMPERR

# the footer and the register report agree with the allocations and the
# frames of the listing: a callee that holds no register, the busiest call of
# a callee, a named register, a checked body that is not emitted
SRC=7540 && DIFFPY

# a 'let' or a conversion of constants is rejected as the same of variables:
# for the narrowing first, then for the first operation that fails in the
# order the run-time checks stop at, an overflow before a shift count outside
# the width, a narrowed operand before a shift count, a zero divisor or an
# index out of bounds
SRC=7660 && OPTS="--checks=noub" COMPERR
SRC=7661 && OPTS="--checks=noub" COMPERR
SRC=7662 && OPTS="--checks=noub" COMPERR
SRC=7663 && OPTS="--checks=noub" COMPERR

# an untyped generic argument that is a typed array literal is skipped whole
# ('skip_literal'), so the call reports the type it cannot deduce
SRC=7760 && COMPERR

# the whitespace after the line end that ends a '[' or an 'if' is written back
# by '--reproduce-source'
SRC=8020 && EXP=0 && RUN

# the line of a failed check is printed with every decimal place below its
# first, a zero inside too, here line 1203
SRC=8060 && EXP=255 && RUN_ERR

# rv32i: a 3-byte record that ends one byte past the 12-bit offset is
# stored, copied and compared through a pointer
SRC=8080 && EXP=0 && RUN

# rv32i: two constant-index elements whose offsets have different upper
# parts share no base register
SRC=8081 && EXP=0 && RUN

# without bounds checks the constant of an index goes into the displacement
# scaled by the element size at each level, also of 6 and 12 byte records
SRC=8082 && EXP=0 && OPTS="" RUN

# an error in an argument of an inlined recursive call names the level of the
# recursion that makes the call
SRC=8120 && COMPERR

# a call into an inlined recursion from another instance of the generic method
# or function is a frame, its text is that of the recursive call
SRC=8121 && COMPERR
SRC=8122 && COMPERR

# a noinline call in skipped code checks the body for its array lengths also
# when a body for other lengths is emitted
SRC=8160 && COMPERR

# a run-time 'foo' count over an unsized parameter is checked against the
# length of each noinline body
SRC=8161 && EXP=255 && RUN_ERR

# an error at the bottom of an inlined recursion prints the frame of the
# recursive call once with the count of its levels
SRC=8162 && COMPERR

# a 'dat' that reads itself is rejected as a 'var' is, its name is hidden only
# when it names a type
SRC=8163 && COMPERR

# a type alone as an index is the zero value of a type the index already
# gives, the message names no destination
SRC=8164 && COMPERR

# without the overflow check a literal whose unary ops negate the 64-bit
# minimum is rejected as with it, no type holds the result
if [[ $MACHINE == x86_64 ]]; then SRC=8165 && OPTS="--checks=noub,-overflow" COMPERR; fi

# code skipped by a known condition and a function that nothing calls add
# no scope to 'max scopes in use' ('test-cli.sh' reads it)
SRC=8167 && EXP=0 && RUN

# an error in the count of a bulk operation while the start register is held
# unwinds without freeing what the operation already freed
SRC=8168 && OPTS="--checks=upper" COMPERR

# a method that calls another method of its receiver shows the alias that
# made the type once
SRC=8169 && COMPERR

# 'array_copy' with a run-time count between whole arrays that is beyond
# them panics, see 0395
SRC=8300 && EXP=255 && RUN_ERR

# an element of a 'let' of a string is not assigned, see 0689
SRC=8301 && COMPERR

# a 'let' of a string is not a constant operand, see 0689
SRC=8302 && COMPERR

# a result of a noinline call that may share storage with an argument is
# rejected, see 0860
SRC=8304 && COMPERR

# an instance result that may share storage with an argument is rejected,
# see 0860
SRC=8305 && COMPERR

# an element result that may share storage with an argument is rejected,
# see 0860
SRC=8306 && COMPERR

# a guard on an argument known at run time is kept: the division behind it
# is checked and not reached for a zero divisor, see 1659
SRC=8307 && EXP=3 && OPTS="--checks=noub" RUN

# a read at a run-time index of the data that the argument names rejected
# noinline, see 0915
SRC=8308 && COMPERR

# the data is a record, the argument and the read are the same element
# rejected noinline, see 0916
SRC=8309 && COMPERR

# the read is in a function called by the one that writes the parameter
# rejected noinline, see 0917
SRC=8310 && COMPERR

# the method writes a field of an element chosen at run time and reads the
# same field of another element, which can be the same one
# rejected noinline, see 0923
SRC=8311 && COMPERR

# an element at a run-time index of the first variable, whose address has no
# displacement, is passed to a noinline call by the address of the element
SRC=8230 && EXP=7 && RUN

# --checks=overlap: a copy of a run-time count that ends exactly where the
# destination starts passes, and so does one onto its own range
SRC=8231 && EXP=0 && OPTS="--checks=overlap" RUN

# x86_64: a copy of 4 parts and a zero of 8 parts inside the count of an
# 'array_copy', which holds the registers of the rep forms, are unrolled
SRC=8232 && EXP=0 && RUN

# a noinline method called on a field of the receiver of a noinline method
# gets the address of the field, not that of the receiver
SRC=8233 && EXP=4 && RUN

# a constant added or subtracted at the edges of what two 12-bit immediates
# reach on rv32i: 4094 and -4096 are two steps, 4095 and -4097 are not
SRC=8234 && EXP=0 && RUN

# rv32i: bytes at the offsets 4094 and 4095 from the variables base, the last
# that two 12-bit steps reach and the first past them, and at -4096 and -4097
SRC=8235 && EXP=0 && RUN

# --checks=frame: a recursion whose last frame ends exactly at the end of
# '--vars' passes, on rv32i with 288 B and on x86_64 with 496 B
if [[ $MACHINE != x86_64 ]]; then SRC=8236 && EXP=0 && OPTS="--vars=288 --checks=frame" RUN; fi
if [[ $MACHINE == x86_64 ]]; then SRC=8236 && EXP=0 && OPTS="--vars=496 --checks=frame" RUN; fi

# --checks=upper: a run-time range whose end is negative passes the bounds
# check, its negative count is left to the lower check; nothing is written
SRC=8237 && EXP=0 && OPTS="--checks=upper" RUN

# fields past the reach of two 12-bit steps from the address of a parameter:
# rv32i builds the address without overwriting the base it adds, also indexed
SRC=8238 && EXP=4 && RUN

# rv32i: in 'main' the frame base register 's1' is a scratch register like
# the others, a copy through an unaligned address in it takes bytes
SRC=8239 && EXP=10 && RUN

# x86_64: a product in memory times a factor computed into a register that
# the multiply may overwrite is an 'imul' into the factor and a store of it
SRC=8240 && EXP=0 && RUN
if [[ $MACHINE == x86_64 ]]; then SRC=8240 && LISTING folds; fi

# the padding of a result written in parts is zeroed gap by gap up to 4 gaps
# on x86_64 and 8 on rv32i, as the whole instance above; the stores are compared
SRC=8241 && EXP=4 && RUN
SRC=8241 && LISTING folds

# rv32i: a zero of 64 B is 16 stores and one of 68 B a loop, a copy of 12 B
# is unrolled and one of 16 B a loop; the instructions are compared
SRC=8242 && EXP=11 && RUN
if [[ $MACHINE != x86_64 ]]; then SRC=8242 && LISTING folds; fi

# a copy and a compare of an odd run-time count of 'i16' between word aligned
# arrays take the last element after the words (rv32i: the 2-byte tail)
SRC=8243 && EXP=0 && RUN

# a constant division of the minimum of the width is rejected only for the
# divisor -1, another negative divisor folds
SRC=8200 && EXP=64 && OPTS="--checks=noub" RUN

# with the overflow check a double negation of a variable stays, the first
# negation of the minimum panics
SRC=8201 && EXP=249 && OPTS="--checks=overflow" RUN_ERR

# a constant zero divisor after a constant divisor is not merged with it, the
# error is at the zero
SRC=8202 && COMPERR

# without the bounds checks an index that ends with a constant factor is
# multiplied by it, only a trailing added constant becomes a displacement
SRC=8203 && EXP=7 && OPTS="" RUN

# a parenthesized list as the whole argument of a conversion is a list, not a
# single operand: a narrower one is computed at the width of the type
SRC=8204 && EXP=50 && RUN

# the whole copy of an array into a longer array is rejected like one into a
# shorter array
SRC=8205 && COMPERR

# a list for an array of a known size ends when it is full: the element after
# it is reported as too many before it is parsed
SRC=8206 && COMPERR

# a generic call that a comparison follows is not the whole value of a 'bool'
# destination, it does not take 'bool' for its result
SRC=8207 && COMPERR

# a constant element that decides a condition ends it next to a run-time one:
# the branch never taken emits no code, the lines marked '# folds' are pinned
SRC=8208 && EXP=4 && RUN
SRC=8208 && LISTING folds

# a callee that reads 'a[1]' and then writes the range from 'a[1]' on writes
# 'a[3]' too: the result destination 't[3]' shares storage with the argument
SRC=8260 && COMPERR

# the path of a 'break' does not reach the statement after its 'if': the
# 'return' there has the result that the other path set
SRC=8261 && EXP=21 && RUN

# a call of the function it is in writes its result destination whole: the
# argument 'm' that it reads shares storage with the destination 'm'
SRC=8262 && COMPERR

# an inlined body that passes a parameter, not its result, to a 'mut' parameter
# needs no result temporary: the variables fill '--vars=16' on x86_64
SRC=8263 && EXP=6 && OPTS="--vars=16 --checks=upper,lower,line" RUN

# a limit that another function reaches at the bottom of an inlined recursion
# is not located in the recursive call: every level is a frame of the error
SRC=8264 && COMPERR

# a run-time count of 'array_copy' is tested against the length of each
# array: 3 fits the source of 4 elements, not the destination of 2
SRC=8265 && EXP=255 && RUN_ERR

# a run-time count of 'arrays_equal' is tested against the length of each
# array: 3 fits the first of 4 elements, not the second of 2
SRC=8266 && EXP=255 && RUN_ERR

# a call in the argument of a call in a later argument writes the global
# that the earlier argument 'g' names: 'bump' inside 'id(...)' is seen
SRC=8267 && COMPERR

# a 'continue' is no jump to the end of its loop: a result set before the
# only 'break' is set after the loop
SRC=8350 && EXP=3 && RUN

# a statement after a loop that only a 'continue' could leave is not reached
SRC=8351 && COMPERR

# a 'continue' ends its path: the statement after it is not reached
SRC=8352 && COMPERR

# a branch that continues need not set the result for the 'break' after the
# 'if'
SRC=8353 && EXP=3 && RUN

# an unset result in the index of the destination of an assignment is rejected
SRC=8354 && COMPERR

# the code after a 'foo' whose count folds to 0 is reached and runs
SRC=8355 && EXP=3 && RUN

# the body of a 'foo' whose count folds to 0 holds the compile rules too
SRC=8356 && COMPERR

# an unset result in the count of a 'foo' is rejected
SRC=8357 && COMPERR

# a 'foo' without a count over 2^31 elements is accepted on rv32i, its last
# 'i' fits 'int'; rv32i-qemu and rv32i-fpga cannot hold the array
if [[ $MACHINE == x86_64 || $MACHINE == rv32i ]]; then SRC=8358 && EXP=3 && OPTS="--vars=0x80000040 --checks=upper" RUN; fi

# 'array_copy' between two arrays has no overlap check, which would hold the
# register that the shift count of the destination start needs on x86_64
SRC=8359 && EXP=11 && OPTS="--checks=noub" RUN

# the same for 'array_copy' of 0 elements within one array
SRC=8360 && EXP=7 && OPTS="--checks=noub" RUN

# 'array_length' reads only the length of its array, an unset result is no
# read
SRC=8361 && EXP=10 && RUN

# an unset result in the code of an 'exit' is rejected
SRC=8362 && COMPERR

# a bare type as a value keeps its type: a 'let' of the default type is not
# the untyped literal 0
SRC=8363 && COMPERR

# a field of a list that reads the field it is written into is computed in a
# scratch register first, also a field after the first; the first version is
# the one computed in place
SRC=8364 && EXP=18 && OPTS="--versions=first" RUN

# the same for an element of an array list
SRC=8365 && EXP=18 && OPTS="--versions=first" RUN

# an array of wider elements for an array parameter gets no conversion hint
SRC=8366 && COMPERR

# a malformed number that starts with the digit 9 is a constant that cannot be
# parsed, not a name
SRC=8320 && COMPERR

# an assignment after a 'return' on its line is the next statement, not a
# value of the 'return'
SRC=8321 && EXP=2 && RUN

# a '!=' where an operand is expected is no operand, the hint of 'not' is for
# a '!' alone
SRC=8322 && COMPERR

# a value that starts with 'self' after the last field is one field too many
SRC=8323 && COMPERR

# a type parameter bound to a user type hides the generic function of its
# name, 'T(5)' is a type called, not a call of that function
SRC=8324 && COMPERR

# a variable that hides a type of its name is a value when called, where no
# function has the name
SRC=8325 && COMPERR

# a '#' in a character literal starts no comment in the source that a message
# quotes, the comment after it is dropped
SRC=8326 && COMPERR

# a value after the last field without a ',' before it is a list that is not
# closed, not a field too many
SRC=8327 && COMPERR

# a 'dat' named like a generic type is hidden in its initializer, the name
# there is the generic type
SRC=8328 && COMPERR

# the path of an included file that does not exist is named as written, its
# '..' is not resolved
SRC=8329 && COMPERR

# a 'let' of one operand that is a typed constant of the default type is
# folded at that type, the negated minimum of a 32-bit 'int' overflows
if [[ $MACHINE != x86_64 ]]; then SRC=8330 && OPTS="--checks=noub" COMPERR; fi

# a '(' after a 'return' on its line is a value, which a 'return' does not
# take
SRC=8331 && COMPERR

# a branch followed by a jump to the same target is removed, the optimized
# output is compared with --nopt in the '8380.TARGET.diff' of each target
SRC=8380 && EXP=2 && DIFFNOPT

# two levels of an inlined recursion print the frame of the recursive call
# once with their count, the smallest count that is printed
SRC=8381 && COMPERR

# the dividend is an inlined result that an early 'return' also sets, so the
# load before the end label keeps its register (x86_64: the copy to 'rax')
SRC=8382 && EXP=30 && RUN

# the ends of ranges of characters that a message escapes, and the characters
# next to them, which are shown
SRC=8383 && COMPERR

# a load of another width than the store before it at the same address is no
# reload: a field byte after its instance word, and the word after the byte
SRC=8384 && EXP=0 && RUN

# rv32i: the last constants that 'li' loads as a small value shifted left and
# the first ones past them, the image is compared with what llvm assembles
SRC=8385 && EXP=77 && RUN

# rv32i: the reload of a stored quotient is removed before the copy of the
# helper result is folded ('test-cli.sh' reads the counts)
SRC=8386 && EXP=15 && RUN

# round 597: hints for what a newcomer writes
# a fraction, e.g. '1.5'
SRC=8500 && COMPERR
# 'while'
SRC=8501 && COMPERR
# 'for'
SRC=8502 && COMPERR
# 'elif'
SRC=8503 && COMPERR
# 'const' for 'let'
SRC=8504 && COMPERR
# 'struct' for 'type'
SRC=8505 && COMPERR
# 'fn' for 'func'
SRC=8506 && COMPERR
# 'def' for 'func'
SRC=8507 && COMPERR
# 'function' for 'func'
SRC=8508 && COMPERR

# 'array_copy' down an array, the ranges overlap: every element arrives for
# counts around the block sizes of the targets, of 'i8', 'i16' and 'i32'
SRC=8440 && EXP=0 && OPTS="--checks=noub" RUN

# --checks=frame: the frame of a noinline body counts the local of a call
# inlined in a list compiled in two versions, two such frames pass '--vars'
SRC=8441 && EXP=254 && OPTS="--checks=frame" RUN

# the array of a 'foo' is addressed once: an index of its path that the body
# changes, also through a 'mut' parameter, moves no element
SRC=8442 && EXP=0 && RUN

# the address of a destination element is computed before its value: a call
# in the value that changes the index writes the element the index named
SRC=8443 && EXP=0 && RUN

# a recursive call in a list writes the global the list is assigned to: the
# global is read first; the count of a 'foo' is read once, before its body
SRC=8444 && EXP=0 && RUN

# 'read' in a list fills the array an earlier element of the list and the
# destination are in: the element is read first, the sum is stored after
SRC=8445 && DIFFLINES

# a noinline method calls itself on other elements inside a 'foo' over a
# field of 'self': the element and 'self' are reached after each call
SRC=8446 && EXP=0 && RUN

# inlined calls whose constant arguments fold a 'break', a 'return' or the
# count of a 'foo' away: the code after the loop and after the call still runs
SRC=8447 && EXP=0 && RUN

# a copy into a field of an element ends at the field: one that fits is done,
# one that would reach the next field panics 'bounds'
SRC=8448 && EXP=255 && RUN

# --checks=noub: every operator of 'i8' on a grid of pairs with both limits,
# each computed where its result is defined; no check fires and the values,
# mixed into a checksum, are those of a model
SRC=8449 && EXP=0 && OPTS="--checks=noub" RUN

# the least and the greatest value of 'i8', 'i16' and 'i32' are written in
# every base, with leading zeros, the least one with its sign
SRC=8470 && EXP=0 && RUN

# one below the least 'i8' written in binary is rejected, named with its
# sign and its digits as written
SRC=8471 && COMPERR

# a number has no digit separators
SRC=8472 && COMPERR

# a binary prefix without digits is no number
SRC=8473 && COMPERR

# a value missing at the end of a file is marked where the text of the file
# ends, here after a comment without a line end
SRC=8474 && COMPERR

# a value follows its operator or its '=' on a later line, with blank lines
# and comments between them
SRC=8475 && EXP=7 && RUN

# release round, realistic programs judged by an oracle written in python: each
# runs with the default checks and with every check on

# a tokenizer and two expression evaluators over a script, one recursive, one
# by reverse polish notation; variables and wrapping 32 bit arithmetic
SRC=8400 && DIFF
SRC=8400 && OPTS="--vars=0x40000 --checks=noub" DIFF

# a stack machine interpreter, emitted per code length, runs byte code with
# loops, recursion by call and return and each error it checks itself
SRC=8401 && DIFF
SRC=8401 && OPTS="--vars=0x40000 --checks=noub" DIFF

# big numbers as limbs in arrays: base 10000 in 'i32' with add, subtract,
# multiply, divide and compare, base 2^15 in 'i16' written in decimal
SRC=8402 && DIFF
SRC=8402 && OPTS="--vars=0x40000 --checks=noub" DIFF

# checksums with exact 32 bit wrapping (crc32 two ways, adler32, fletcher16,
# fnv1a, djb2, sdbm, jenkins, murmur3 finalizer), a logical shift from '>>'
SRC=8403 && DIFF
SRC=8403 && OPTS="--vars=0x40000 --checks=noub" DIFF

# bit manipulation at the edges of 'i8', 'i16' and 'i32': counts, reversal,
# rotation, gray code, bit fields, shifts at the width of the destination
SRC=8404 && DIFF
SRC=8404 && OPTS="--vars=0x40000 --checks=noub" DIFF

# generics in depth: a vector by element type and capacity, types based on
# generic types, deduced, explicit and result type arguments, generic methods
SRC=8405 && DIFF
SRC=8405 && OPTS="--vars=0x40000 --checks=noub" DIFF

# a world of rooms and actors as nested types with arrays of types: bags moved
# between two paths of one global, driven by a 'dat' array of commands
SRC=8406 && DIFF
SRC=8406 && OPTS="--vars=0x40000 --checks=noub" DIFF

# evaluation order of calls that advance a global: operands, sides, arguments,
# indexes, conditions that stop early; caller names an inlined callee reuses
SRC=8407 && DIFF
SRC=8407 && OPTS="--vars=0x40000 --checks=noub" DIFF

# deep call chains passing values, a 'mut' total and an instance: inlined and
# noinline give equal results; ackermann, hanoi, permutations, depth 300
SRC=8408 && DIFF
SRC=8408 && OPTS="--vars=0x40000 --checks=noub" DIFF

# a line reader over 'read' that works whatever the chunks are, lines longer
# than its buffer, 'write' with a count and a start, descriptors that fail
SRC=8409 && DIFFINP
SRC=8409 && OPTS="--vars=0x40000 --checks=noub" DIFFINP

# an integer library with every function inlined and noinline: both agree on
# every pair of a table of edge values, the inlined one also with constants
SRC=8410 && DIFF
SRC=8410 && OPTS="--vars=0x40000 --checks=noub" DIFF

# huffman coding: a tree built in an array of nodes, code lengths by a
# recursion, canonical codes, the text packed into bits and decoded again
SRC=8411 && DIFF
SRC=8411 && OPTS="--vars=0x40000 --checks=noub" DIFF

# programs driven by 'dat' tables: a calendar checked over four centuries,
# roman numerals by rows of a user type, numbers in words, a recognizer
SRC=8412 && DIFF
SRC=8412 && OPTS="--vars=0x40000 --checks=noub" DIFF

# loops over arrays that change under them: the count of a 'foo' is read once,
# an element written ahead is seen; copies inside one array both ways
SRC=8413 && DIFF
SRC=8413 && OPTS="--vars=0x40000 --checks=noub" DIFF

# literals and operators as written: every escape, a continued string, unary
# chains, each pair of precedence levels, the zero value of each destination
SRC=8414 && DIFF
SRC=8414 && OPTS="--vars=0x40000 --checks=noub" DIFF

# round 599: the rv32i division routine follows the bits of the quotient: the
# minimum as a divisor and as a dividend, every size of the quotient
SRC=8520 && EXP=0 && RUN

# round 601: the limit of the calls inlined inside one call
# a recursion that calls itself twice
SRC=8530 && COMPERR
# a chain of functions that each call the next twice
SRC=8531 && COMPERR
# below the limit; each outermost call counts from zero
SRC=8532 && EXP=40 && RUN

# round 602: messages for what a newcomer writes
# '//' at a statement
SRC=8540 && COMPERR
# '//' after a value
SRC=8541 && COMPERR
# '//' at the top level
SRC=8542 && COMPERR
# '/*' at the top level
SRC=8543 && COMPERR
# 'i8{5}' in a declaration
SRC=8544 && COMPERR
# '->' before the result
SRC=8545 && COMPERR
# a constant parameter named like a global type, where a type is written
SRC=8546 && EXP=7 && RUN
# a sized array parameter with 'mut', the message writes the parameter whole
SRC=8550 && COMPERR
# 'void' before the name, the example is 'a int'
SRC=8551 && COMPERR
# 'i64' before the name, the example is 'a int' where the target lacks 'i64'
SRC=8552 && COMPERR
# a narrowing in the left side of a comparison comes before the fit of the sides
SRC=8553 && COMPERR
# a string over 16 B stored with immediates when the 'rep movsb' registers
# are held
SRC=8554 && DIFF
# an array argument tells the type before the destination
SRC=8660 && EXP=7 && RUN
# an array argument that deduces the type gives it to the value parameters
# after it
SRC=8661 && COMPERR
# the second array parameter declared with the type parameter takes the type
# the first told
SRC=8662 && COMPERR
# the first parameter declared with the type parameter deduces it, here a
# value before an array
SRC=8663 && COMPERR
# a 'noinline' generic function deduced from arrays of two element types and
# two lengths gets an instance for each
SRC=8664 && EXP=12 && RUN
# a run-time check of a negation names the line of its '-', as the compile-time
# rejection of the same negation of a constant
SRC=8640 && EXP=249 && OPTS="--checks=overflow,line" RUN_ERR
SRC=8641 && OPTS="--checks=overflow,line" COMPERR
SRC=8642 && EXP=249 && OPTS="--checks=overflow,line" RUN_ERR
SRC=8643 && OPTS="--checks=overflow,line" COMPERR
# an array argument tells its element type also when it is a field, a field
# of an element, an array of instances or of a generic type instance, and to
# a method with type parameters of its own
SRC=8670 && EXP=16 && RUN
# a 'let' and a 'dat' of a generic type holding an array of instances, read by
# inline and noinline generic functions and methods; an instance's array
# length as a constant array size and 'foo' count
SRC=9040 && EXP=167 && RUN
# the code of 'exit', an index and the count of a 'foo' and of a bulk operation
# deduce the type parameter of a result 'res T' as the default type
SRC=9041 && EXP=4 && RUN

# a generic function whose result is written after an arrow gets the hint
# of a non-generic one
SRC=9042 && COMPERR

# a built-in type with '{}' is its typed zero value in a declaration
SRC=9043 && EXP=107 && RUN

# an operator after the '{}' of a built-in type
SRC=9044 && COMPERR

# a type as its zero value tells the type of a generic argument
SRC=9045 && EXP=9 && RUN

# a value in the braces of a built-in type as the argument of a 'mut'
# parameter and as a deducing generic argument
SRC=9046 && COMPERR
SRC=9047 && COMPERR

# a comment quoting a label leaves the jumps to it optimized
SRC=9048 && EXP=3 && DIFFNOPT

# a string constant quoting a label leaves the jumps to it optimized
SRC=9049 && EXP=3 && DIFFNOPT

# x86_64: a record copy past 2 GiB lowers its address with the registers of
# 'rep movsb' not yet reserved
if [[ $MACHINE == x86_64 ]]; then SRC=9050 && EXP=67 && OPTS="--vars=0x100000000" RUN; fi

# the zero braces of a built-in type are read before the destination type is
# reported
SRC=9051 && COMPERR
SRC=9052 && COMPERR

# an element or a field after 'return' is a value; an assignment to one or a
# method call there is the statement after the 'if'
SRC=9053 && COMPERR
SRC=9054 && COMPERR
SRC=9055 && EXP=7 && RUN

# the parameters of a generic type repeated in the head of its method
SRC=9056 && COMPERR

# the calls inlined in an argument count apart from those of the call it is
# for, see 8532
SRC=9057 && EXP=4 && RUN

# a type alone where the destination gives it, meant as a conversion
SRC=9058 && COMPERR

# an order error caused by a constructor names the constructor
SRC=9059 && COMPERR
SRC=9060 && COMPERR

# a conversion with unary operators inside a narrower one
SRC=9061 && EXP=0 && RUN

# a call in a conversion takes no register besides that of the destination
SRC=9070 && EXP=0 && RUN

# a 'dat' takes the values of a 'var', field by field
SRC=9071 && EXP=0 && RUN

# the last bytes reach a reader that is slow
SRC=9072 && DIFFPY

# waiting output is kept when the pipe of the input has ended
SRC=9073 && DIFFPY

# a path through nested arrays takes few registers
SRC=9080 && EXP=0 && RUN

# a computed right side of a comparison is narrowed to the type of its first
# element, as a left one
SRC=9090 && COMPERR

# rv32i: a constant in an index that does not fit 'int' is rejected also
# without the bounds checks, where the last constant of the index goes into the
# address
if [[ $MACHINE != x86_64 ]]; then SRC=9091 && OPTS="--checks=line" COMPERR; fi

# a constructor call is no initializer of a global, like a function call
SRC=9092 && COMPERR

# a result named like a built-in type is told that the name comes first
SRC=9093 && COMPERR

# rv32i: a copy without free registers for its loop is unrolled up to 24 B, one
# of 25 B is rejected
if [[ $MACHINE != x86_64 ]]; then SRC=9094 && COMPERR; fi

# a product with a negative right side, without the overflow check
SRC=9095 && EXP=7 && OPTS="--checks=noub,-overflow" RUN

# the range of a bulk copy is checked once, after its count has run
SRC=9096 && EXP=255 && OPTS="--checks=noub,line" RUN_ERR

# a call in the argument of a conversion with unary ops may write the
# destination of another type, the argument is computed in a register
SRC=9097 && EXP=0 && OPTS="--checks=noub" RUN

# the size of a 'dat' is checked before the plan of its value multiplies it
SRC=9098 && COMPERR

# the result of an inlined function in a register is read by the argument of a
# conversion assigned to it, which computes its argument in another register
SRC=9099 && EXP=0 && OPTS="--checks=noub" RUN

# a built-in type with a space before its '{' as a deducing argument
SRC=9100 && COMPERR

# a local before a generic function does not make a later global of its name
# visible in the function
SRC=9101 && COMPERR

# a field is not set by the assignments of the fields around it, the later first
SRC=9102 && COMPERR

# a constant difference that overflows
SRC=9103 && OPTS="--checks=overflow" COMPERR

# an operator that touches a constant is no compound assignment
SRC=9104 && COMPERR

# two operators that are no '++' or '--'
SRC=9105 && COMPERR

# a unary operator before a '=' is no compound assignment
SRC=9106 && COMPERR

# an array of 'bool's is compared as memory, its type is told
SRC=9107 && COMPERR

# a number compared with an instance
SRC=9108 && COMPERR

# an instance of a call that is ordered is no number, storing it does not help
SRC=9109 && COMPERR

# a named constant with a number after the '.' is no fraction
SRC=9110 && COMPERR

# a '-' after a generic argument does not start a negative one
SRC=9111 && COMPERR

# a string after a 'return'
SRC=9112 && COMPERR

# a '<' after a result without a type
SRC=9113 && COMPERR

# a '<' after the '(' of a function starts no type parameters
SRC=9114 && COMPERR

# a string after 'foo' names no element
SRC=9115 && COMPERR

# an index without its ']' after a 'return'
SRC=9116 && COMPERR

# a 'true' after the last element is an element too much
SRC=9117 && COMPERR

# the error of a noinline function that only skipped code calls names no call
SRC=9118 && COMPERR

# the label of a call enters the code: the jump after it is not removed as an
# unreachable one, which the counts of the optimizer tell on x86_64
SRC=9119 && EXP=3 && DIFFNOPT

# a function without parameters and result takes nothing from a call: its check
# rejects an inlined recursion that runs out of registers as every call does
SRC=9120 && COMPERR
