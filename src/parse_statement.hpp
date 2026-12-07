#pragma once

// the grammar: a definition of the top level ('parse_definition'), a
// statement of a block ('parse_statement') and an operand of an expression
// ('parse_operand'), the last two declared in 'decouple.hpp' because
// 'stmt_block' and 'expr_arith', which call them, are included by the
// statements they make; 'program' keeps the files and their includes; a
// function is defined before its use, so the entry points are last: read from
// the bottom

#include <cassert>
#include <cstdint>
#include <format>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <variant>

#include "compile_error.hpp"
#include "constant_parser.hpp"
#include "decouple.hpp"
#include "operand.hpp"
#include "parse_lookahead.hpp"
#include "stmt_assign_var.hpp"
#include "stmt_builtin_array_copy.hpp"
#include "stmt_builtin_array_length.hpp"
#include "stmt_builtin_arrays_equal.hpp"
#include "stmt_builtin_convert.hpp"
#include "stmt_builtin_exit.hpp"
#include "stmt_builtin_foo.hpp"
#include "stmt_builtin_io.hpp"
#include "stmt_call.hpp"
#include "stmt_def_dat.hpp"
#include "stmt_def_func.hpp"
#include "stmt_def_type.hpp"
#include "stmt_def_var.hpp"
#include "stmt_identifier.hpp"
#include "stmt_if.hpp"
#include "stmt_loop.hpp"
#include "stmt_loop_jump.hpp"
#include "stmt_return.hpp"
#include "toc.hpp"
#include "token.hpp"
#include "tokenizer.hpp"
#include "unary_ops.hpp"

// a call with a result as a statement of its own, e.g. 'f(x)'
[[noreturn]] inline auto throw_discarded_result(const token& call_tk,
                                                const std::string_view name)
    -> void {

    throw compile_error{
        call_tk, std::format("the result of {} is discarded", in_quotes(name))};
}

// where a call of a built-in is parsed: in a value, or alone as a statement
enum class builtin_place : uint8_t { value, statement };

// the built-in function 'fn' may stand at 'at', e.g. 'exit' has no value and
// 'arrays_equal' is no statement
inline auto assert_builtin_place(const token& tk,
                                 const reserved_names::builtin_function& fn,
                                 const builtin_place at) -> void {

    const bool has_value{fn.value != reserved_names::builtin_value::none};

    if (at == builtin_place::value and not has_value) {
        throw_no_value(tk, tk.text());
    }

    if (at == builtin_place::statement and has_value and
        not fn.is_value_discardable) {

        throw_discarded_result(tk, tk.text());
    }
}

// the statement of the built-in function at 'tk'
[[nodiscard]] inline auto make_builtin_function(parse_toc& tc, tokenizer& tz,
                                                const token& tk, unary_ops uops)
    -> std::unique_ptr<statement> {

    if (const stmt_builtin_io::io_function* const io{
            stmt_builtin_io::find(tk.text()),
        }) {

        return std::make_unique<stmt_builtin_io>(tc, *io, std::move(uops), tk,
                                                 tz);
    }

    if (tk.is_text("array_copy")) {
        return std::make_unique<stmt_builtin_array_copy>(tc, tk, tz);
    }

    if (tk.is_text("exit")) {
        return std::make_unique<stmt_builtin_exit>(tc, tk, tz);
    }

    if (tk.is_text("array_length")) {
        return std::make_unique<stmt_builtin_array_length>(tc, std::move(uops),
                                                           tk, tz);
    }

    // note: every other built-in of 'reserved_names::builtin_functions' has
    //       a branch above

    assert(tk.is_text("arrays_equal"));

    return std::make_unique<stmt_builtin_arrays_equal>(tc, std::move(uops), tk,
                                                       tz);
}

// a call of the built-in at 'tk', classified as 'tm' ('is_builtin_term'); the
// catalog says where a function may stand ('assert_builtin_place')
[[nodiscard]] inline auto parse_builtin(parse_toc& tc, tokenizer& tz,
                                        const token& tk, const term_kind tm,
                                        unary_ops uops, const builtin_place at)
    -> std::unique_ptr<statement> {

    assert(is_builtin_term(tm));

    // e.g. 'bool(5)' or 'void(5)', only the integer types convert; a
    // conversion has a value only, e.g. not 'i8(x)' alone
    if (tm == term_kind::conversion) {
        const type& converted{conversion_type(tc, tk)};

        if (at == builtin_place::statement) {
            throw_discarded_result(tk, tk.text());
        }

        return std::make_unique<stmt_builtin_convert>(tc, converted,
                                                      std::move(uops), tk, tz);
    }

    const reserved_names::builtin_function* const fn{
        reserved_names::find_builtin_function(tk.text()),
    };

    // note: the name was classified as a built-in function
    assert(fn != nullptr);

    // a built-in is not generic, e.g. 'read<i8>(0, buf)'
    if (tz.is_type_args_next()) {
        throw_not_generic(tk, "built-in function", tk.text());
    }

    // checked before where it may stand, e.g. a lone 'exit' or the
    // 'array_length a' of a value
    if (tz.peek_char_after_whitespace() != '(') {
        throw compile_error{
            tz, std::format("expected '(' after {}", in_quotes(tk.text()))};
    }

    assert_builtin_place(tk, *fn, at);

    return make_builtin_function(tc, tz, tk, std::move(uops));
}

// e.g. the 'a' of 'return a', a value on the line of the 'return' that no
// statement starts with, not the 'g()' of 'if x return g()', which is the
// statement after the 'if'
inline auto assert_return_without_value(const tokenizer& tz,
                                        const token& return_tk) -> void {

    tokenizer probe{tz};

    const token tk{probe.next_token()};

    if (tk.at_line() != return_tk.at_line()) {
        return;
    }

    const bool is_literal{tk.is_string() or constant_parser::is_literal(tk)};

    // note: a name that is not followed by what a statement continues with,
    //       e.g. the 'a' of 'a + b' but not of 'a = b', 'f(a)' or 'p.x = 1'

    const bool is_lone_name{
        is_identifier(tk.text()) and
            not reserved_names::is_keyword(tk.text()) and
            not probe.is_lone_equals_next() and
            not std::string_view{"(.[<"}.contains(
                probe.peek_char_after_whitespace()),
    };

    // e.g. the '-' of 'return -1', no statement starts with an operator, a
    // '(' or 'not'
    const bool is_operator_first{
        tk.is_text("not") or
            (tk.is_none() and std::string_view{"-~("}.contains(
                                  probe.peek_char_after_whitespace())),
    };

    if (is_literal or is_lone_name or is_operator_first) {
        throw compile_error{tk, "'return' takes no value, a result is "
                                "assigned, e.g. 'res = a', and a program "
                                "ends with 'exit'"};
    }
}

// a statement that starts with a keyword, null for a name or for a keyword
// the caller rejects, e.g. 'mut'
[[nodiscard]] inline auto parse_keyword_statement(parse_toc& tc, tokenizer& tz,
                                                  const token& tk)
    -> std::unique_ptr<statement> {

    if (tk.is_text("var") or tk.is_text("let")) {
        return make_stmt_def_var(tc, tk, tz);
    }

    // rejected before its initializer or body, whose errors would hide this
    // one
    if (reserved_names::is_definition_keyword(tk.text())) {
        throw_not_global(tk);
    }

    // e.g. a second 'else', or an 'else' after a statement that is not 'if'
    if (tk.is_text("else")) {
        throw compile_error{tk, "'else' without 'if'"};
    }

    if (tk.is_text("break") or tk.is_text("continue")) {
        return std::make_unique<stmt_loop_jump>(tc, tk);
    }

    if (tk.is_text("return")) {
        assert_return_without_value(tz, tk);
        return std::make_unique<stmt_return>(tk);
    }

    if (tk.is_text("loop")) {
        return std::make_unique<stmt_loop>(tc, tk, tz);
    }

    if (tk.is_text("if")) {
        return std::make_unique<stmt_if>(tc, tk, tz);
    }

    if (tk.is_text(reserved_names::foo)) {
        return std::make_unique<stmt_builtin_foo>(tc, tk, tz);
    }

    return nullptr;
}

// a call, or an identifier that is not the receiver of a method
using call_or_identifier =
    std::variant<std::unique_ptr<stmt_call>, std::unique_ptr<stmt_identifier>>;

// a term that is neither a value nor a call, e.g. the 'i8' of 'i8 + 1' or
// the 'f' of 'f + 1'; an unknown name is reported where 'stmt_identifier'
// resolves it
inline auto assert_value_or_call(const parse_toc& tc, const tokenizer& tz,
                                 const token& tk, const term_kind tm) -> void {

    // e.g. the 'loop' of 'x = loop(1)' or a 'mut' that starts a statement
    if (tm == term_kind::keyword) {
        throw_unexpected_keyword(tk);
    }

    // e.g. the 'i8' of 'i8 + 1' or of 'i8 = 1', the 'point' of '1 + point'
    // or of 'point{1, 2}' that starts a statement, or the 'i8[]' of
    // 'i8[]{1}' that starts a statement
    if (names_type(tm)) {
        throw compile_error{
            tk, std::format("{} is a type, not a value", in_quotes(tk.text()))};
    }

    const char next{tz.peek_char_after_whitespace()};

    // e.g. 'point{1, 2}' after 'var point = 1', the value hides the type
    if (tm == term_kind::value and tc.types().has(tk.text()) and next == '{') {
        throw_value_hides_type(tk, tk.text());
    }

    // e.g. '1 (2)' or 'true(1)', a literal is not called
    if (tm == term_kind::literal and next == '(') {
        throw_not_a_function(tk, "constant", tk.text());
    }

    // note: 'parse_builtin' made the conversions
    assert(tm != term_kind::conversion);

    // e.g. 'point(5)'
    if (tm == term_kind::type_called) {
        throw compile_error{
            tk, std::format("{} is a type, not a function, an instance "
                            "is made with '{}{{...}}'",
                            in_quotes(tk.text()), tk.text())};
    }

    // note: a function name followed by '(' is a call ('classify_term')

    // e.g. 'show<name>(x)' where 'show' is not generic, says so instead of
    // reading the '<' as an operator; a variable or a constant of that name is
    // an operand of '<'
    if (tm == term_kind::function_name and tz.is_type_args_next()) {
        throw_not_generic(tk, "function", tk.text());
    }

    // e.g. the 'f' of 'x = f + 1', also of a generic function
    if (tm == term_kind::function_name) {
        throw compile_error{
            tk, std::format("{} is a function, not a value, a call ends with "
                            "'()'",
                            in_quotes(tk.text()))};
    }
}

// parses what follows the token 'tk', classified as 'tm', as a call of a
// function, a generic function, a constructor or a method, otherwise as an
// identifier, 'uops' go to the call or the identifier and 'expected_type' is
// the type the call is assigned to or null
[[nodiscard]] inline auto parse_call_or_identifier(
    parse_toc& tc, tokenizer& tz, const token& tk, const term_kind tm,
    unary_ops uops, const type* const expected_type) -> call_or_identifier {

    assert_value_or_call(tc, tz, tk, tm);

    // e.g. 'f(x)' or 'show<name>(x)', the call reads the type arguments
    if (tm == term_kind::call or tm == term_kind::generic_call) {
        return std::make_unique<stmt_call>(tc, std::move(uops), tk, tz,
                                           expected_type);
    }

    // e.g. 'point.at(1, 2)'
    if (tm == term_kind::constructor_call) {
        return std::make_unique<stmt_call>(constructor_call_tag{}, tc,
                                           std::move(uops), tk, tz);
    }

    // e.g. 'x', 'p.x', 'a[i]' or the literal '0x80'
    stmt_identifier ident{tc, tk, tz};

    // e.g. '-lst.size()' negates the result, not the receiver
    if (ident.is_method_receiver()) {
        return std::make_unique<stmt_call>(tc, std::move(uops),
                                           std::move(ident), tz, expected_type);
    }

    // note: the ops are the identifier's only now, a receiver's go to its
    //       call

    ident.set_unary_ops(std::move(uops));

    return std::make_unique<stmt_identifier>(std::move(ident));
}

// e.g. the '+=' of 'x += 1' or the '++' of 'x++', after the destination
// 'dst', which baz writes as an assignment
inline auto assert_not_compound_assignment(const tokenizer& tz,
                                           const statement& dst) -> void {

    if (tz.peek_operator().empty()) {
        return;
    }

    tokenizer probe{tz};

    const token op_tk{probe.seen_operator()};
    const token after_tk{probe.peek_token_position()};
    const char after{probe.peek_char_after_whitespace()};

    const bool is_adjacent{after_tk.start_index() == op_tk.end_index()};

    const bool is_compound{
        binary_operator_of(op_tk.text()).has_value() and after == '=',
    };

    const bool is_step{
        (op_tk.is_text("+") or op_tk.is_text("-")) and
            after == op_tk.text().front(),
    };

    if (not is_adjacent or not(is_compound or is_step)) {
        return;
    }

    const std::string name{statement::trimmed_source(dst)};
    const std::string written{std::format("{}{}", op_tk.text(), after)};

    const std::string example{
        std::format("{} = {} {} 1", name, name, op_tk.text()),
    };

    throw compile_error{
        op_tk, std::format("{} is not supported, assign the result, e.g. {}",
                           in_quotes(written), in_quotes(example))};
}

// a statement that starts with a name: a call without a result, e.g. 'f(x)'
// or 'lst.add(x)', otherwise an assignment
[[nodiscard]] inline auto parse_name_statement(parse_toc& tc, tokenizer& tz,
                                               const token& tk,
                                               const term_kind tm)
    -> std::unique_ptr<statement> {

    // no destination: no type argument is deduced from it, and a result
    // would be discarded, rejected below like the result of a built-in; a
    // statement starts at its name, no unary operator comes before it
    call_or_identifier parsed{
        parse_call_or_identifier(tc, tz, tk, tm, unary_ops{}, nullptr),
    };

    if (std::unique_ptr<stmt_call>* const call{
            std::get_if<std::unique_ptr<stmt_call>>(&parsed),
        }) {

        if ((*call)->callee().has_result()) {
            throw_discarded_result((*call)->callee_name_token(),
                                   (*call)->callee().name());
        }

        return std::move(*call);
    }

    stmt_identifier& dst{*std::get<std::unique_ptr<stmt_identifier>>(parsed)};

    // e.g. 'p1 = p2', not the comparison 'x == 1'
    if (tz.is_lone_equals_next()) {
        const token equals_tk{tz.seen_char_token('=')};

        return std::make_unique<stmt_assign_var>(tc, tz, std::move(dst),
                                                 equals_tk);
    }

    assert_not_compound_assignment(tz, dst);

    throw compile_error{
        tz, std::format("expected '=' for assignment or '(' for function call "
                        "after {}",
                        in_quotes(statement::trimmed_source(dst)))};
}

// no operand starts at the empty token 'tk', 'tz' is after it
[[noreturn]] inline auto throw_no_operand(const token& tk, const tokenizer& tz)
    -> void {

    // e.g. the '{}' of '1 + {}', which the destination types
    if (is_zero_value(tz)) {
        throw compile_error{
            tk,
            "'{}' is the zero value of a typed destination, not an operand"};
    }

    // e.g. the '!' of '!x', not the '!=' of a comparison
    if (tz.peek_operator().empty() and tz.peek_char_after_whitespace() == '!') {
        throw compile_error{tk, "'!' is not an operator, use 'not'"};
    }

    // e.g. the '{1, 2}' of 'a == {1, 2}', which only a destination types, or
    // the block of 'if a and {', which the operand parse cannot tell apart
    if (tz.peek_char_after_whitespace() == '{') {
        throw compile_error{tk, "expected an operand before '{', a '{...}' "
                                "literal is not one here, store it in a "
                                "variable first"};
    }

    // e.g. the second '/' of 'x = 1 // one', the first is a division
    if (tz.peek_char_after_whitespace() == '/') {
        throw compile_error{tk, "expected a constant, a name or a call, a "
                                "comment starts with '#'"};
    }

    throw compile_error{tk, "expected a constant, a name or a call"};
}

// the kind of the term that 'tk' starts; what is not an operand is rejected
[[nodiscard]] inline auto classify_operand(const parse_toc& tc, const token& tk,
                                           const tokenizer& tz) -> term_kind {

    const term_kind tm{classify_term(tc, tk, tz)};

    // array destinations parse strings in 'expr_any'
    if (tm == term_kind::string) {
        throw compile_error{
            tk, "a string is not a number, it fills a whole array of 'i8', "
                "e.g. 'a = \"abc\"'"};
    }

    // e.g. the 'i8[2]{1, 2}' of 'x + i8[2]{1, 2}' or the '[2]{1, 2}' of
    // 'a == [2]{1, 2}', an array is compared as memory like an instance
    if (tm == term_kind::array_literal) {
        throw_literal_not_operand(tk, "an array literal");
    }

    if (tm == term_kind::none) {
        throw_no_operand(tk, tz);
    }

    // e.g. the 'not b' of 'int(not b)' or of 'a == not b'
    if (tk.is_text("not")) {
        throw_condition_not_operand(tk, "'not'");
    }

    // e.g. the 'point{1, 2}' of 'p == point{1, 2}', an instance is compared
    // as memory, which only a variable has
    if (tm == term_kind::instance_literal) {
        throw_instance_literal_not_operand(tk, tk.text());
    }

    return tm;
}

// an element of 'expr_arith', described at its declaration ('decouple.hpp')
inline auto parse_operand(parse_toc& tc, tokenizer& tz, unary_ops uops,
                          const type* const destination_type)
    -> std::unique_ptr<statement> {

    const token tk{tz.next_token()};
    const term_kind tm{classify_operand(tc, tk, tz)};

    if (is_builtin_term(tm)) {
        return parse_builtin(tc, tz, tk, tm, std::move(uops),
                             builtin_place::value);
    }

    call_or_identifier parsed{
        parse_call_or_identifier(tc, tz, tk, tm, std::move(uops),
                                 destination_type),
    };

    if (std::unique_ptr<stmt_call>* const call{
            std::get_if<std::unique_ptr<stmt_call>>(&parsed),
        }) {

        // a function without a result has no value
        if (not(*call)->callee().has_result()) {
            throw_no_value((*call)->callee_name_token(),
                           (*call)->callee().name());
        }

        return std::move(*call);
    }

    return std::move(std::get<std::unique_ptr<stmt_identifier>>(parsed));
}

// a statement of a block, described at its declaration ('decouple.hpp')
inline auto parse_statement(parse_toc& tc, tokenizer& tz, const token& tk)
    -> std::unique_ptr<statement> {

    if (std::unique_ptr<statement> built{parse_keyword_statement(tc, tz, tk)}) {
        return built;
    }

    const term_kind tm{classify_term(tc, tk, tz)};

    // e.g. the '2' of 'x = 1 2', ''a' = 1' or 'true'
    if (tm == term_kind::string or tm == term_kind::literal) {
        throw compile_error{tk, "expected a statement"};
    }

    // e.g. 'arrays_equal(a, b, 4)' or 'i8(x)' alone is rejected, its value is
    // all it does
    if (is_builtin_term(tm)) {
        return parse_builtin(tc, tz, tk, tm, unary_ops{},
                             builtin_place::statement);
    }

    // e.g. 'lst.add(1)'
    return parse_name_statement(tc, tz, tk, tm);
}

// 'got' at 'src_loc_tk' where a definition must start, e.g. a word or the
// '{' of a block at the top level
[[noreturn]] inline auto throw_expected_definition(const token& src_loc_tk,
                                                   const std::string_view got)
    -> void {

    throw compile_error{src_loc_tk,
                        std::format("expected a definition ('func', 'type', "
                                    "'var', 'let', 'dat' or 'include'), got "
                                    "{}",
                                    got)};
}

// a definition of the top level, 'tk' is its first token; only definitions
// are allowed there
[[nodiscard]] inline auto parse_definition(parse_toc& tc, tokenizer& tz,
                                           const token& tk)
    -> std::unique_ptr<statement> {

    if (tk.is_text("func")) {
        return make_stmt_def_func(tc, tk, tz);
    }

    if (tk.is_text("type")) {
        return make_stmt_def_type(tc, tk, tz);
    }

    if (tk.is_text("var") or tk.is_text("let")) {
        return make_stmt_def_var(tc, tk, tz);
    }

    if (tk.is_text("dat")) {
        return std::make_unique<stmt_def_dat>(tc, tk, tz);
    }

    if (tk.is_text("include")) {
        throw compile_error{
            tk, "'include' must be before the definitions of the file"};
    }

    // e.g. 'noinline func f()', the C order
    if (tk.is_text("noinline")) {
        throw compile_error{
            tk, "'noinline' comes after 'func', e.g. 'func noinline f()'"};
    }

    // e.g. the ';' after 'type point {x, y}'
    throw_if_ends_with_semicolon(tk);

    const std::string got{
        std::format("{}{}", described_token(tk),
                    other_language_hint(tk.text())),
    };

    throw_expected_definition(tk, got);
}
