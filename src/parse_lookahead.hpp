#pragma once

// what the next tokens are, decided before they are parsed: 'classify_term'
// tells what the first token of a value or a statement denotes; a name
// followed by a character has one meaning only, e.g. 'point{' is an instance
// literal and 'show<' a generic call; 'array_literal_type' gives the element
// type of an array literal, 'builtin_value_type' the type of the value of a
// built-in, 'builtin_function_type' that of a call of a built-in function; the
// name after a '.' is decided by 'stmt_identifier::is_method_name', a function
// head by 'func_head'; the rejections that run before a parse would misread
// ('assert_*') and the predicates of the shape of what follows ('continues_*',
// 'is_*', 'starts_value')

#include <cassert>
#include <cstddef>
#include <cstdint>
#include <format>
#include <optional>
#include <string_view>
#include <tuple>

#include "compile_error.hpp"
#include "constant_parser.hpp"
#include "toc.hpp"
#include "token.hpp"
#include "tokenizer.hpp"
#include "type.hpp"

// a comparison or a connective follows, which makes a condition, e.g. the
// '==' of 'p == q' or the 'and' of 'b and c'
[[nodiscard]] inline auto continues_condition(const tokenizer& tz) -> bool {
    if (comparison_of(tz.peek_operator())) {
        return true;
    }

    return connective_of(tz.peek_token()).has_value();
}

// a binary operator follows or a condition continues, which would continue
// the expression, e.g. the '+' of 'x + 1' or the 'and' of 'b and c'
[[nodiscard]] inline auto continues_expression(const tokenizer& tz) -> bool {
    return binary_operator_of(tz.peek_operator()) or continues_condition(tz);
}

// 'ch' is what 'peek_char_after_whitespace' gives, '\0' at the end
[[nodiscard]] inline auto is_closer_or_end(const char ch) -> bool {
    return ch == ')' or ch == ']' or ch == '}' or ch == '\0';
}

// 'tz' is after the last of 'count' arguments: a ',' there starts a surplus
// argument or is a trailing ','; without parameters anything but a closer or
// the end starts one, e.g. 'f(1)' of 'func f()'; a missing ')' is the caller's
inline auto assert_no_surplus_argument(const tokenizer& tz,
                                       const std::string_view name,
                                       const size_t count) -> void {

    const char next{tz.peek_char_after_whitespace()};

    if (is_closer_or_end(next)) {
        return;
    }

    if (count != 0 and next != ',') {
        return;
    }

    // e.g. 'f(1, 2,)' has no surplus argument, the ',' of 'f(,)' follows
    // no argument
    if (count != 0) {
        tokenizer probe{tz};
        const token delimiter_tk{probe.seen_char_token(',')};
        probe.assert_no_trailing_delimiter(delimiter_tk, ')', "a call");
    }

    throw compile_error{tz, argument_count_text(name, count, count)};
}

// a value can start at the next token, not a closer, a ',', the end of the
// source or a keyword no value starts with, e.g. not at the ')' of
// '[2]{1, 2, )' or at the 'var' of the next statement
[[nodiscard]] inline auto starts_value(const tokenizer& tz) -> bool {
    const char next{tz.peek_char_after_whitespace()};

    if (next == ',' or is_closer_or_end(next)) {
        return false;
    }

    const token tk{tz.peek_token()};

    if (not reserved_names::is_keyword(tk.text())) {
        return true;
    }

    return tk.is_text(reserved_names::self) or tk.is_text("not") or
           constant_parser::is_bool_literal(tk.text());
}

// a string is in read-only data that an array parameter would refer to, a
// string for a number is rejected where the number is parsed
inline auto assert_not_string_argument(const tokenizer& tz) -> void {
    if (tz.peek_char_after_whitespace() != '"') {
        return;
    }

    throw compile_error{tz.peek_token(),
                        "a string is not an argument, it would refer to "
                        "read-only data; pass a variable initialized with it"};
}

// a '(' or a unary operator makes a value and a 'not' a condition where
// 'what' is expected, e.g. the '(' of 'array_length((a))', the '-' of
// 'q = -p' for "an instance of 'pt'" or the 'not' of 'f(not bs)'
inline auto assert_no_value_operator(const tokenizer& tz,
                                     const std::string_view what) -> void {

    const token next_tk{tz.peek_token()};

    if (next_tk.is_text("not")) {
        throw compile_error{
            next_tk, std::format("'not' makes a condition, not {}", what)};
    }

    if (tz.peek_char_after_whitespace() == '(') {
        throw compile_error{
            tz, std::format("parentheses make a value, not {}", what)};
    }

    if (unary_operator_of(tz.peek_operator())) {
        throw compile_error{
            tz, std::format("a unary operator makes a value, not {}", what)};
    }
}

// an operator after an array makes a value, e.g. the '+' of
// 'array_length(a + 1)' or of 'f(a + 1)' for an array parameter
inline auto assert_no_operator_after_array(const tokenizer& tz) -> void {
    if (not continues_expression(tz)) {
        return;
    }

    throw compile_error{tz, "an operator makes a value, not an array"};
}

// '{}' follows, the zero value of a typed destination
[[nodiscard]] inline auto is_zero_value(const tokenizer& tz) -> bool {
    tokenizer probe{tz};

    return probe.accept_char_token('{') and
           probe.peek_char_after_whitespace() == '}';
}

// a '{' touches the type 'type_tk', e.g. 'i8{}', 'tz' is after the type; a
// '{' after a space or on a later line starts a block
[[nodiscard]] inline auto is_brace_at_type(const token& type_tk,
                                           const tokenizer& tz) -> bool {

    return type_tk.end_index() == type_tk.source_end_index() and
           tz.peek_char_after_whitespace() == '{';
}

// what the token at the start of a value or a statement is, see
// 'classify_term'
enum class term_kind : uint8_t {
    // no token, e.g. the end of the source or a delimiter
    none,
    // e.g. '"abc"'
    string,
    // e.g. '12', ''a'', 'true'
    literal,
    // e.g. 'array_length' or 'read'
    builtin_function,
    // a built-in type followed by '(', e.g. 'i8(x)' or 'T(x)' where 'T' is
    // 'i8', only the integer types convert
    conversion,
    // a built-in type alone, e.g. the 'i8' of 'var x = i8'
    builtin_type,
    // a type followed by '[', e.g. 'i8[]{1, 2}', or no token before a '[',
    // e.g. '[]{1, 2}' of the default type, no expression starts with '['
    array_literal,
    // a user type followed by '{', e.g. 'point{1, 2}'
    instance_literal,
    // a type followed by '.', e.g. 'point.at(1, 2)'
    constructor_call,
    // a user type alone, e.g. the 'point' of 'var p = point'
    user_type,
    // a name followed by '(', e.g. 'f(x)' or 'point(3)' of a function 'point'
    call,
    // a user type with no function of its name or a type parameter bound to
    // one, followed by '(', e.g. 'point(5)' or 'T(5)' where 'T' is 'point',
    // which is an error where a value is expected
    type_called,
    // a generic function followed by '<' or '(', e.g. 'show<i8>(x)'
    generic_call,
    // a variable, a parameter or a constant, e.g. 'x' of 'x + 1'
    value,
    // a function that is not called, e.g. 'f' of 'f + 1' or 'f<i8>' of a
    // function that is not generic
    function_name,
    // a keyword where a value is expected, e.g. 'else' of 'x = else'
    keyword,
    // a name that names nothing here
    unknown,
};

// a type where a value or an array is expected: a user or built-in type that
// is not converted, called or made an instance of by a constructor, or the
// start of an array or instance literal
[[nodiscard]] inline auto names_type(const term_kind kind) -> bool {
    return kind == term_kind::builtin_type or kind == term_kind::user_type or
           kind == term_kind::array_literal or
           kind == term_kind::instance_literal;
}

// a built-in function or a conversion, the terms 'parse_builtin' takes
[[nodiscard]] inline auto is_builtin_term(const term_kind tm) -> bool {
    return tm == term_kind::builtin_function or tm == term_kind::conversion;
}

// what the type 'tp' denotes, 'next' is the character after it; a user type
// followed by '(' is classified before, see 'classify_term'
[[nodiscard]] inline auto classify_type_term(const type& tp, const char next)
    -> term_kind {

    if (next == '[') {
        return term_kind::array_literal;
    }

    // e.g. 'i8.at', reported like a missing constructor of a user type
    if (next == '.') {
        return term_kind::constructor_call;
    }

    if (tp.is_builtin()) {
        return next == '(' ? term_kind::conversion : term_kind::builtin_type;
    }

    return next == '{' ? term_kind::instance_literal : term_kind::user_type;
}

// what 'tk', with 'tz' after it, denotes where a value or a statement starts;
// the rules of hiding: a variable, a parameter or a constant hides a user type
// and a function of its name, a call 'f(...)' still calls the function;
// built-in types, built-in functions and keywords are reserved names, nothing
// hides them
[[nodiscard]] inline auto classify_term(const parse_toc& tc, const token& tk,
                                        const tokenizer& tz) -> term_kind {

    if (tk.is_string()) {
        return term_kind::string;
    }

    const char next{tz.peek_char_after_whitespace()};

    if (tk.is_none() and next == '[') {
        return term_kind::array_literal;
    }

    if (tk.is_none()) {
        return term_kind::none;
    }

    const std::string_view text{tk.text()};

    if (constant_parser::is_literal(tk)) {
        return term_kind::literal;
    }

    if (reserved_names::find_builtin_function(text) != nullptr) {
        return term_kind::builtin_function;
    }

    if (tc.types().has(text) and tc.types().get(text).is_builtin()) {
        return classify_type_term(tc.types().get(text), next);
    }

    // a type parameter hides a global of its name, e.g. the function 'T' in
    // the 'T(5)' of 'func f<T type>()'
    const bool is_type_param{tc.types().type_param_named(text) != nullptr};

    // e.g. 'let point = 3' makes 'point' in 'point + 1' the constant, not the
    // type; a type parameter names no value
    const bool is_hidden{tc.scopes().lookup(text).is_value()};

    // a keyword before '(' is not a call, e.g. 'not (a == 2)'
    // note: 'self' is the one keyword that names a value
    if (not is_hidden and reserved_names::is_keyword(text)) {
        return term_kind::keyword;
    }

    // note: a call 'f()' still calls a hidden function, a hidden 'f<'
    //       starts a comparison

    if (not is_type_param and tc.generics().has_func(text) and
        (next == '(' or (tz.is_type_args_next() and not is_hidden))) {

        return term_kind::generic_call;
    }

    if (next == '(') {
        // note: a function may be named like a type, e.g. 'point(3)'
        if (is_type_param or (not is_hidden and tc.types().has(text) and
                              not tc.funcs().has(text))) {

            return term_kind::type_called;
        }

        return term_kind::call;
    }

    if (is_hidden) {
        return term_kind::value;
    }

    if (tc.types().has(text)) {
        return classify_type_term(tc.types().get(text), next);
    }

    if (tc.is_func(text)) {
        return term_kind::function_name;
    }

    return term_kind::unknown;
}

// the element type of the array literal at 'tk', a 'term_kind::array_literal',
// e.g. 'i8' of 'i8[2]{1, 2}' or the default type of '[2]{1, 2}', which has no
// token before its '['
[[nodiscard]] inline auto array_literal_type(const parse_toc& tc,
                                             const token& tk) -> const type& {

    if (tk.is_none()) {
        return tc.builtins().default_type();
    }

    return tc.get_type_or_throw(tk);
}

// the integer type of a conversion, e.g. 'i8' of 'i8(x)'; 'bool' and 'void'
// have none, 'get_type_or_throw' rejects 'void' and a type wider than the
// target
[[nodiscard]] inline auto conversion_type(const parse_toc& tc, const token& tk)
    -> const type& {

    const type& converted{tc.get_type_or_throw(tk)};

    if (not converted.is_integer()) {
        throw compile_error{tk, "'bool' has no conversion, compare "
                                "instead, e.g. 'x != 0'"};
    }

    return converted;
}

// the type of a call of the built-in function named by 'name_tk', 'void' for
// one without a value; the statement of the call takes it too, so the type
// seen before the parse is the one after it
[[nodiscard]] inline auto builtin_function_type(const toc& tc,
                                                const token& name_tk)
    -> const type& {

    const reserved_names::builtin_function* const fn{
        reserved_names::find_builtin_function(name_tk.text()),
    };

    // note: the name was classified as a built-in function
    assert(fn != nullptr);

    // e.g. the count of 'read(0, buf, 4)'
    if (fn->value == reserved_names::builtin_value::count) {
        return tc.builtins().default_type();
    }

    if (fn->value == reserved_names::builtin_value::boolean) {
        return tc.builtins().boolean();
    }

    assert(fn->value == reserved_names::builtin_value::none);

    return tc.builtins().void_type();
}

// the type of the value of the built-in at 'tk', classified as 'tm', e.g. 'i8'
// of 'i8(1)', none when 'tk' names no built-in with a value;
// 'parse_builtin' makes a statement for each
[[nodiscard]] inline auto
builtin_value_type(const parse_toc& tc, const token& tk, const term_kind tm)
    -> const type* {

    if (tm == term_kind::conversion) {
        return &conversion_type(tc, tk);
    }

    if (tm != term_kind::builtin_function) {
        return nullptr;
    }

    const type& value_type{builtin_function_type(tc, tk)};

    // e.g. 'exit', which has no value
    if (value_type.is_same(tc.builtins().void_type())) {
        return nullptr;
    }

    return &value_type;
}

// a built-in type alone as a value, its zero, e.g. 'i8' in 'var x = i8' is
// 'i8(0)' and 'bool' in 'var b = bool' is 'false', not 'i8 + 1' or
// 'bool and true', which continue an expression
[[nodiscard]] inline auto is_bare_builtin_type(const term_kind tm,
                                               const tokenizer& tz) -> bool {

    return tm == term_kind::builtin_type and not continues_expression(tz);
}

// skips the literal at 'probe': an optional '[...]', then an optional
// '{...}', e.g. the '[2]{1, 2}' of '[2]{1, 2} == a'; false when one does not
// end
[[nodiscard]] inline auto skip_literal(tokenizer& probe) -> bool {
    if (probe.peek_char_after_whitespace() == '[' and
        not probe.skip_enclosed()) {

        return false;
    }

    return probe.peek_char_after_whitespace() != '{' or probe.skip_enclosed();
}

// skips the fields and indexes after the first name of a path, e.g. the '[i].x'
// of 'a[i].x'; false when an index does not end
[[nodiscard]] inline auto skip_path_rest(tokenizer& probe) -> bool {
    while (true) {
        if (probe.accept_char_token('.')) {
            std::ignore = probe.next_token();
        } else if (probe.peek_char_after_whitespace() != '[') {
            return true;
        } else if (not probe.skip_enclosed()) {
            return false;
        }
    }
}

// the literal at 'tz', see 'skip_literal', is not an operand of a condition,
// e.g. 'i8[2]{1, 2}' or '[2] + 1', not '[2]{1, 2} == a'; 'tz' is after the
// type name of a typed literal
// note: a literal that does not end is parsed as a whole, which reports it
// note: a literal that is such an operand is rejected where it is parsed
[[nodiscard]] inline auto is_literal_value(const tokenizer& tz) -> bool {
    tokenizer after_literal{tz};

    return not skip_literal(after_literal) or
           not continues_condition(after_literal);
}

// a user type alone or an instance literal that is not an operand of a
// condition, e.g. 'point' or 'point{1, 2} + 1', not 'point{1, 2} == p'
[[nodiscard]] inline auto is_instance_value(const term_kind tm,
                                            const tokenizer& tz) -> bool {

    return (tm == term_kind::user_type or tm == term_kind::instance_literal) and
           is_literal_value(tz);
}

// a field or an element of the value that ends at 'tz' is named, e.g. the
// '.x' of 'pt{1, 2}.x', 'f().x' or 'i8{}.x', or the '[1]' of 'i8[]{1, 2}[1]'
[[nodiscard]] inline auto is_reached_into(const tokenizer& tz) -> bool {
    const char next{tz.peek_char_after_whitespace()};
    return next == '.' or next == '[';
}

// an array or instance literal at 'tz' that is reached into, e.g.
// 'pt{1, 2}.x'; 'tz' is after the type name of a typed literal
[[nodiscard]] inline auto is_literal_reached_into(const tokenizer& tz) -> bool {
    tokenizer after_literal{tz};
    return skip_literal(after_literal) and is_reached_into(after_literal);
}
