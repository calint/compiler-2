#pragma once

#include <algorithm>
#include <cassert>
#include <cstddef>
#include <format>
#include <functional>
#include <optional>
#include <ostream>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

#include "compile_error.hpp"
#include "expr_any.hpp"
#include "expr_bool.hpp"
#include "expr_type.hpp"
#include "generics.hpp"
#include "ident_info.hpp"
#include "machine.hpp"
#include "operand.hpp"
#include "parse_lookahead.hpp"
#include "statement.hpp"
#include "stmt_def_func.hpp"
#include "stmt_identifier.hpp"
#include "toc.hpp"
#include "token.hpp"
#include "ub_order.hpp"
#include "ub_reads.hpp"
#include "unary_ops.hpp"

//
// a call, e.g. 'f(x)', 'lst.add(x)' or 'point.at(1, 2)', is the classes below,
// in reading order:
//
//   'stmt_call'       parses the call, prints its source and hands it to one
//                     of the compilers (last in the file, it uses the others)
//   'missing_argument_text', 'missing_delimiter_text',
//   'throw_not_array_argument', 'named_argument_type',
//   'parse_array_param_argument'
//                     free functions that 'generic_call' and 'stmt_call'
//                     use
//   'generic_call'    the instance of a generic function that the call names
//   'call_site'       what compiling the call needs of it
//   'inline_call'     compiles the body of the function in place
//   'noinline_call'   passes addresses to the body that is emitted once
//   'constructor_call_tag'
//                     selects the 'stmt_call' constructor for 'point.at(1, 2)'
//   free functions    'assert_call_in_func', 'path_argument'
//   'builtin_arguments'
//                     the arguments of a built-in that parses like a call,
//                     e.g. 'exit(0)'
//   'shared_storage_check'
//                     the result and the arguments that may share storage
//                     ('stmt_call::assert_no_shared_storage')
//
// 'generic_call' is long and only a call of a generic function needs it, a
// first reading of a plain call can skip to 'call_site'
//
// an argument, from the parse to the body:
//
//   'stmt_call::argument_places' the place each argument names, none for a
//                                value; whether an argument goes through a
//                                temporary is
//                                'call_site::is_argument_temporary'
//   'param_binding'              inlined: what the parameter stands for
//                                ('inline_call::bind_argument')
//   'ident_info'                 noinline: the variable passed, or the
//                                temporary that holds the value, at its
//                                address ('noinline_call::compile_arguments',
//                                'call_site::store_argument')
//   frame slot                   the address written to it
//                                ('noinline_call::slot_referent')
//
// the formatter sorts the functions of a class by name, so the comment above
// each class lists them in the order they run
//

// the argument numbered 'number', counted from 1 without a receiver, is
// missing, the ')' is where it would start
[[nodiscard]] inline auto missing_argument_text(const size_t number,
                                                const std::string_view param)
    -> std::string {

    return std::format("expected argument {} ({})", number, in_quotes(param));
}

// the argument numbered 'number', counted from 1 without a receiver, lacks
// the ',' before it
[[nodiscard]] inline auto missing_delimiter_text(const size_t number,
                                                 const std::string_view param)
    -> std::string {

    return std::format("expected ',' before argument {} ({})", number,
                       in_quotes(param));
}

[[noreturn]] inline auto throw_not_array_argument(const token& src_loc_tk,
                                                  const std::string_view source,
                                                  const std::string_view param)
    -> void {

    throw compile_error{
        src_loc_tk, std::format("{} is not an array, parameter {} takes one",
                                in_quotes(source), in_quotes(param))};
}

// the type that a variable, a field, an element or a typed constant passed
// as an argument has, null for an untyped constant, e.g. 'k' of 'let k = 5',
// which like a literal takes the type of its parameter
[[nodiscard]] inline auto named_argument_type(const toc& tc,
                                              const stmt_identifier& ident)
    -> const type* {

    const ident_info info{make_ident_info(tc, ident)};

    if (info.is_untyped_const()) {
        return nullptr;
    }

    return &info.type_ref();
}

// the whole array the array parameter 'param' takes, read as the array of a
// built-in and not as a value of the element type, which would report its
// kind, e.g. 'p' of a 'point' for 's i8[]'; an element would give the
// parameter the whole array's length
[[nodiscard]] inline auto
parse_array_param_argument(parse_toc& tc, tokenizer& tz,
                           const std::string_view param) -> stmt_identifier {

    // e.g. the '{}' of 'f({})', which has no storage that the parameter
    // refers to
    if (is_zero_value(tz)) {
        throw_not_array_argument(tz.next_token(), "{}", param);
    }

    stmt_identifier array{stmt_identifier::parse_array_argument(tc, tz)};

    if (not array.is_array()) {
        throw_not_array_argument(array.tok().start_position(),
                                 array.path_text(), param);
    }

    return array;
}

// the instance of a generic function that a call names, its type arguments
// written, e.g. 'tz.to<name>()', or deduced from the arguments, e.g. 'f(x)' of
// 'func f<T type>(s T)', see README 2.10
//
// 'written_instance' reads '<...>' and makes the instance before the
// arguments are parsed. without '<' the call deduces: 'stmt_call' parses the
// arguments left to right; a whole array tells its element type when it is
// the deducing argument ('deduce_from_array'), any other argument is parsed
// at the type 'deduce_param_type' gives, which deduces a type parameter at its
// deducing argument from the type that argument tells ('argument_type',
// 'value_type') or from the destination; a parameter not declared with a type
// parameter has the same type in every instance ('fixed_param_type'); an
// argument whose type is not known is read by 'parse_untyped_argument';
// 'instantiate' makes the instance after the arguments
class generic_call {
    // e.g. 'to' of 'tz.to()', the errors of the deduction are located at it
    token name_tk_;
    // e.g. 'tz' of 'tz.to()', the "instantiated by" frame of an error in the
    // instance points at it, as a call frame does
    token call_begin_tk_;
    // e.g. 'tokenizer.to'
    std::string generic_name_;
    // kept by 'generic_registry', a body defines no generic function
    const generic_func_info* generic_{};
    // one per type parameter, null until deduced; a type parameter that the
    // result is declared with starts as the type the call is assigned to,
    // e.g. 'x.f = tz.to()'
    std::vector<const type*> deduced_;

  public:
    // the type an argument is parsed at, see 'deduce_param_type'
    struct param_typing {
        // null when not known
        const type* tp{};
        // a type was deduced from the argument, e.g. 'point{3, 4}' of
        // 'take(point{3, 4})', a literal there names its type
        bool is_deducing{};
    };

    // the instance that a call with '<...>' names
    struct written {
        const stmt_def_func* func{};
        // e.g. '<', 'name' and '>' in 'tz.to<name>()'
        std::vector<token> generic_tks;
    };

    // a call without '<', 'name_tk' is the name as written and
    // 'generic_name' the generic function, e.g. 'to' and 'tokenizer.to'; a
    // type parameter that the result is declared with is the destination's
    // unless its deducing argument tells it
    generic_call(const parse_toc& tc, const token& name_tk,
                 const token& call_begin_tk,
                 const std::string_view generic_name,
                 const type* const expected_type)
        : name_tk_{name_tk}, call_begin_tk_{call_begin_tk},
          generic_name_{generic_name},
          generic_{&tc.generics().get_func(generic_name)} {

        for (const generic_param& type_param :
             generic_->signature.type_params) {

            const bool is_result_type{
                generic_->signature.is_result_type(type_param.name_tk.text()),
            };

            deduced_.push_back(is_result_type ? expected_type : nullptr);
        }
    }

    // the array argument at 'index' deduces the type parameter its
    // parameter is declared with when it is the deducing argument, e.g. 'i8'
    // for the 'T' of 'a T[]' in 'sum(b)' with 'b i8[4]'
    auto deduce_from_array(const size_t index, const type& element_type)
        -> void {

        const generic_signature_param& signature_param{param(index)};

        assert(signature_param.is_array);

        const std::optional<size_t> type_param_index{
            generic_->signature.type_param_index(signature_param.type_name),
        };

        if (not type_param_index) {
            return;
        }

        if (generic_->signature.deducing_param(signature_param.type_name) !=
            index) {

            return;
        }

        deduced_.at(*type_param_index) = &element_type;
    }

    // the type that the argument at 'index', read at 'tz', is parsed at: the
    // type of its parameter in the instance; the deducing argument of a type
    // parameter, the first declared with it, deduces it when it tells a type
    // ('argument_type'), which a number or an expression does not, else the
    // destination stays, see the constructor; a null type when not known: a
    // type parameter not deduced, which 'instantiate' reports, or a name that
    // is no type there, which the instance rejects
    [[nodiscard]] auto deduce_param_type(parse_toc& tc, const tokenizer& tz,
                                         const size_t index) -> param_typing {

        const generic_signature_param& signature_param{param(index)};

        const std::optional<size_t> type_param_index{
            generic_->signature.type_param_index(signature_param.type_name),
        };

        if (not type_param_index) {
            return {
                .tp{fixed_param_type(tc, signature_param)},
            };
        }

        const type*& deduced_type{deduced_.at(*type_param_index)};

        // e.g. the 'b' of 'same(a, b)', 'a' told 'T' or nothing
        if (generic_->signature.deducing_param(signature_param.type_name) !=
            index) {

            return {
                .tp{deduced_type},
            };
        }

        tokenizer scan{tz};

        const type* const told_type{argument_type(tc, scan)};

        if (told_type == nullptr) {
            return {
                .tp{deduced_type},
            };
        }

        deduced_type = told_type;

        return {
            .tp{told_type},
            .is_deducing{true},
        };
    }

    [[nodiscard]] auto generic_name() const -> std::string_view {
        return generic_name_;
    }

    // after the arguments, the instance of the deduced types, an existing one
    // is reused; a type parameter still not deduced, e.g. the 'T' of
    // 'var m = make(2)', is "cannot deduce"
    [[nodiscard]] auto instantiate(parse_toc& tc) const
        -> const stmt_def_func& {

        const std::span<const generic_param> params{
            generic_->signature.type_params,
        };

        std::vector<generic_arg> type_args;
        type_args.reserve(params.size());

        for (const auto [param, deduced_type] :
             std::views::zip(params, deduced_)) {

            if (deduced_type == nullptr) {
                throw_cannot_deduce(param.name_tk);
            }

            type_args.push_back({
                .param_tk{param.name_tk},
                .value{deduced_type},
            });
        }

        return func_instantiator::instantiate_func(tc, call_begin_tk_,
                                                   generic_name_, type_args);
    }

    // e.g. 'x U' of '(x U)', counted without a receiver
    [[nodiscard]] auto param(const size_t index) const
        -> const generic_signature_param& {

        return generic_->signature.params.at(index);
    }

    [[nodiscard]] auto param_count() const -> size_t {
        return generic_->signature.params.size();
    }

    // the argument at 'tz' of a parameter whose type 'deduce_param_type' does
    // not know, parsed as in a call without type parameters as far as no type
    // is needed: at the type it tells, else without a type like the
    // initializer of a 'var'. a literal that takes its type from the
    // parameter, e.g. '{1, 2}', is skipped unchecked; the error of one that is
    // not whole, e.g. '{1, 2} + 1', depends on that type, so the instance is
    // made there, which reports the type not known. 'tz' ends after the
    // argument
    // note: the parse records nothing that outlives the error that follows
    auto parse_untyped_argument(parse_toc& tc, tokenizer& tz) const -> void {
        tokenizer scan{tz};

        // e.g. 'point{1, 2}', which parses only at a type
        if (const type* const told_type{argument_type(tc, scan)};
            told_type != nullptr) {

            std::ignore = expr_any{tc, tz, *told_type, literal_typing::written};
            return;
        }

        const char next{tz.peek_char_after_whitespace()};

        if (next != '{' and next != '[') {
            std::ignore = expr_bool{tc, tz.next_whitespace_token(), tz};
            return;
        }

        // e.g. '{1, 2' without its closer, '{1, 2}.x', '{1, 2} + 1' or
        // '[2]{1, 2} + 1'
        if (not skip_literal(tz) or is_reached_into(tz) or
            continues_expression(tz)) {

            std::ignore = instantiate(tc);

            // note: a type parameter not deduced is "cannot deduce" and a
            //       parameter type name that is no type is rejected by the
            //       instance

            std::unreachable();
        }
    }

    //
    // statics
    //

    // reads '<...>' and makes the instance it names, 'tz' is at the '<'
    [[nodiscard]] static auto
    written_instance(parse_toc& tc, tokenizer& tz, const token& name_tk,
                     const token& call_begin_tk,
                     const std::string_view generic_name) -> written {

        const token open_tk{tz.seen_char_token('<')};

        const generic_arg_tokens args{
            generic_arg_tokens::parse(tz, open_tk, false),
        };

        const std::vector<generic_arg> type_args{
            written_type_arguments(tc, name_tk, generic_name, args.arg_tks),
        };

        return {
            .func{
                &func_instantiator::instantiate_func(tc, call_begin_tk,
                                                     generic_name, type_args),
            },
            .generic_tks{args.list_tks},
        };
    }

  private:
    // the type that 'signature_param' has in every instance: the default
    // type, a type defined before the generic function or an argument of the
    // generic type of a method, e.g. 'i8' for the 'V' of 'func cell.put<T
    // type>(v V, t T)' called on a 'cell<i8>'; null for a name that is no
    // type there, which the instance rejects
    // note: not an array, see 'stmt_call::parse_deduced_argument'
    [[nodiscard]] auto
    fixed_param_type(parse_toc& tc,
                     const generic_signature_param& signature_param) const
        -> const type* {

        const std::string_view name{signature_param.type_name};

        if (name.empty()) {
            return &tc.builtins().default_type();
        }

        // the name is read as the instance reads it, not as the call would,
        // e.g. not as a type parameter of the function that calls
        parse_toc::generic_scope definition{tc, generic_->definition};

        if (generic_->receiver) {
            definition.add_receiver(*generic_->receiver);
        }

        return tc.types().has(name) ? &tc.types().get(name) : nullptr;
    }

    [[noreturn]] auto throw_cannot_deduce(const token& param_tk) const -> void {
        throw compile_error{
            name_tk_, std::format("cannot deduce {} of generic function {}, "
                                  "write '{}<...>'",
                                  in_quotes(param_tk.text()),
                                  in_quotes(generic_name_), name_tk_.text())};
    }

    //
    // statics
    //

    // the type of the argument at 'tz' when it is a variable, a field, an
    // element or a typed constant, or the value it makes names its type:
    // 'point{1, 2}', 'point.at(1, 2)' or 'mk(1, 2)', otherwise null; an
    // argument that no operator continues, no '.' or '[' reaches into and no
    // '{' follows is whole, e.g. 'a' of 'f(a 2)', the parse of the call
    // reports what follows it; it also reports 'point.m()' of a method 'm'
    // and 'mk()' without a result, which tell a type here. 'tz' is at the
    // argument, it ends after the argument when the argument tells its type
    [[nodiscard]] static auto argument_type(parse_toc& tc, tokenizer& tz)
        -> const type* {

        const token tk{tz.next_token()};
        const term_kind tm{classify_term(tc, tk, tz)};

        // e.g. 'mk()' hidden by 'let mk = 5' is still a call, its result
        // tells the type; not the 'mk()' of 'mk().x + 1', which the parse of
        // the argument reports
        if (tm != term_kind::value) {
            const type* const made_type{value_type(tc, tz, tk, tm)};

            if (continues_expression(tz) or is_reached_into(tz)) {
                return nullptr;
            }

            return made_type;
        }

        // note: read from the copy to find where the argument ends and its
        //       type, the call parses it again

        const stmt_identifier ident{tc, tk, tz};

        if (ident.is_method_receiver() or continues_expression(tz)) {
            return nullptr;
        }

        // e.g. 'a' of 'f(a)' or 'f(a{})' for 'a i8[4]', which is not of the
        // element type, as in a call without type parameters
        if (ident.is_array()) {
            throw_unindexed_array(ident.tok(), ident.path_text());
        }

        // e.g. not the 'point' of 'point{1, 2}' with 'var point = 1' or the
        // 'v' of 'v{}', which the parse of the argument reports
        if (tz.peek_char_after_whitespace() == '{') {
            return nullptr;
        }

        return named_argument_type(tc, ident);
    }

    // e.g. 'point.at(1, 2)'; 'tk' is the type and 'tz' is after it
    // note: also of the method 'point.m()' and of 'point.zz(1)', which the
    //       parse of the argument rejects as it does without a type
    [[nodiscard]] static auto
    constructor_call_type(parse_toc& tc, tokenizer& tz, const token& tk)
        -> const type* {

        std::ignore = tz.seen_char_token('.');

        // the type names the result, the constructor, e.g. 'at', does not
        std::ignore = tz.next_token();

        if (tz.peek_char_after_whitespace() != '(') {
            return nullptr;
        }

        std::ignore = tz.skip_enclosed();

        return &tc.get_type_or_throw(tk);
    }

    // the type of a 'bool' literal, an instance literal, a constructor call or
    // a call of a built-in or of a function, 'tk' is its first token and 'tz'
    // is after it; 'tz' ends after the value when it names a type
    // note: an argument is parsed at the type of its parameter, so it is read
    //       here without a parse, unlike a 'var' initializer, see
    //       'initializer_declaration::deduce_from_initializer'
    [[nodiscard]] static auto value_type(parse_toc& tc, tokenizer& tz,
                                         const token& tk, const term_kind tm)
        -> const type* {

        // e.g. 'true', the one literal whose type does not depend on where
        // it goes
        if (tm == term_kind::literal) {
            const bool is_bool{constant_parser::is_bool_literal(tk.text())};
            return is_bool ? &tc.builtins().boolean() : nullptr;
        }

        // e.g. 'point{1, 2}', a missing '}' is left to the parse of the
        // argument
        if (tm == term_kind::instance_literal) {
            std::ignore = tz.skip_enclosed();
            return &tc.get_type_or_throw(tk);
        }

        if (tm == term_kind::constructor_call) {
            return constructor_call_type(tc, tz, tk);
        }

        // e.g. 'read(0, buf)', the value of a built-in
        if (const type* const builtin_type{builtin_value_type(tc, tk, tm)};
            builtin_type != nullptr) {

            if (tz.peek_char_after_whitespace() != '(') {
                return nullptr;
            }

            std::ignore = tz.skip_enclosed();

            return builtin_type;
        }

        // e.g. 'mk(1, 2)', a generic function has no return type before it is
        // instantiated
        if (tm != term_kind::call or not tc.funcs().has(tk.text())) {
            return nullptr;
        }

        std::ignore = tz.skip_enclosed();

        // note: a function without a result tells 'void', which the parse of
        //       the argument rejects as it does without a type

        return &tc.get_func_or_throw(tk, tk.text()).result_type();
    }

    // the types between '<' and '>', one per type parameter, e.g. 'name' of
    // 'tz.to<name>()'
    [[nodiscard]] static auto
    written_type_arguments(const parse_toc& tc, const token& name_tk,
                           const std::string_view generic_name,
                           const std::span<const token> arg_tks)
        -> std::vector<generic_arg> {

        const std::span<const generic_param> params{
            tc.generics().get_func(generic_name).signature.type_params,
        };

        if (arg_tks.size() != params.size()) {
            throw compile_error{
                name_tk, std::format("generic function {} takes {}, got {}",
                                     in_quotes(generic_name),
                                     counted(params.size(), "type argument"),
                                     arg_tks.size())};
        }

        return resolve_generic_args(tc, generic_name, params, arg_tks);
    }
};

// what compiling a call needs of it, 'stmt_call' makes it for each compile
struct call_site {
    // an argument in storage, which the body reaches at its address
    struct stored_argument {
        ident_info info;
        // e.g. 'a[i]' or the name of a temporary
        std::string text;
    };

    // the name of a function or method, the type of a constructor call; the
    // code and the errors of the call are located at it
    token tk;
    // e.g. 'at' of 'point.at(1, 2)', else 'tk'; the limits are located at it
    token name_tk;
    // where the call starts: the receiver of a method, written before the
    // name, else 'tk'; the frame of an error in the body is located at it
    token begin_tk;
    token close_paren_tk;
    // e.g. 'lst.add(x)', for the comment of the call and the frame of an error
    std::string source;
    // a method receiver is the first argument
    std::span<const expr_any> args;
    // the callee, resolved when the call was parsed; never null
    const stmt_def_func* func{};
    // one per argument, the verdict that the checks of the call and its
    // compile share, see 'stmt_call::argument_places'
    std::vector<std::optional<place>> places;

    // an error found while the inlined body compiled gets the call as a
    // frame; at a level of an inlined recursion a limit located in the call
    // itself gets none, a deeper level reached it at the same call, e.g. the
    // nesting limit, whose message names the recursion
    auto add_call_frame(compile_error& e, const bool is_recursion_level) const
        -> void {

        if (is_recursion_level and e.is_limit() and is_located_in_call(e)) {
            return;
        }

        func->add_call_frame(e, begin_tk, source);
    }

    // 'compile' gets the destination of the result: 'dst', or a temporary of
    // the call when 'has_result_temporary', then copied into 'dst', widened
    // when 'dst' is wider; a block holds the temporaries of the call
    // note: a block is a scope, which counts toward the nesting limit and the
    //       'max scopes in use' report, so a call without temporaries enters
    //       none
    auto compile_with_temporaries(
        compile_toc& tc, const destination& dst,
        const std::function_ref<void(const destination&)> compile) const
        -> void {

        const bool is_result_through_temporary{has_result_temporary(dst)};

        std::optional<compile_toc::scope_entry> temporaries;

        if (has_argument_temporary() or is_result_through_temporary) {
            temporaries.emplace(tc, scope::block());
        }

        if (not is_result_through_temporary) {
            compile(dst);
            return;
        }

        const destination result{
            add_temporary(tc, temporary_name(tk, "call-result", 0),
                          func->result_type()),
        };

        compile(result);

        machine& x{tc.machine()};

        x.copy_value({tk, tc.indent()}, dst.operand(), result.operand());
    }

    // the argument at 'index' in storage: the variable it names, at the
    // address computed here, e.g. '[rbp + r14 * 4 + 205]', '[r15 + r14]' or
    // '[r15]', whose registers 'held' holds, or a temporary made here, in the
    // order of the arguments, that holds its value; none for a value that an
    // inlined body binds as a constant or a register
    [[nodiscard]] auto store_argument(compile_toc& tc, const size_t index,
                                      machine::held_registers& held) const
        -> std::optional<stored_argument> {

        if (const std::optional<place>& arg_place{places.at(index)}) {
            const stmt_identifier& ident{*arg_place->ident};

            return stored_argument{
                .info{ident.info_at_address(tc, held)},
                .text{ident.path_text()},
            };
        }

        if (not is_argument_temporary(index)) {
            return std::nullopt;
        }

        const destination temporary{make_argument_temporary(tc, index)};

        return stored_argument{
            .info{temporary.bound_info()},
            .text{temporary.text()},
        };
    }

    // the result is written field by field, so its padding is zeroed for
    // '==' to compare instances byte by byte; called after the arguments are
    // compiled, which may read the destination, e.g. 'p = f(p.a + 1)'
    auto zero_result_padding(compile_toc& tc, const destination& dst) const
        -> void {

        if (dst.is_empty()) {
            return;
        }

        machine& x{tc.machine()};

        x.zero_padding({tk, tc.indent()}, dst.operand(), dst.type_ref());
    }

    //
    // statics
    //

    // 'dst' has another type than the result, after 'assert_result_type' a
    // widening
    [[nodiscard]] static auto result_type_differs(const destination& dst,
                                                  const stmt_def_func& func)
        -> bool {

        return not dst.type_ref().is_same(func.result_type());
    }

  private:
    // a variable in the current block, a root variable of its own
    [[nodiscard]] auto add_temporary(compile_toc& tc, const std::string& name,
                                     const type& tp) const -> destination {

        tc.add_var(
            {
                .name{name},
                .type_ptr{&tp},
                .src_loc_tk{tk},
                .shape{},
                .read_only_why{},
                .placement{},
                .foo_array{},
            },
            var_kind::var);

        const ident_info info{tc.resolve_declared(tk, name)};

        // note: a declared variable resolves to its storage
        assert(not info.is_address_computed());

        return destination::of_name(
            info,
            {
                .storage{tc.storage_of(name, access_path::whole_variable())},
                .text{name},
            });
    }

    [[nodiscard]] auto has_argument_temporary() const -> bool {
        for (size_t i{}; i < places.size(); ++i) {
            if (is_argument_temporary(i)) {
                return true;
            }
        }

        return false;
    }

    // the result reaches the body through 'dst' unless it needs storage at
    // its own type: a noinline body writes it through its address, so a
    // register destination or one it widens into goes through a temporary;
    // an inlined body needs storage only to pass it to a 'mut' parameter
    // note: an inlined call widens its result in a register before
    //       ('inline_call::compile_widened'), an empty 'dst' binds no result
    [[nodiscard]] auto has_result_temporary(const destination& dst) const
        -> bool {

        if (func->is_inlined()) {
            return dst.is_register() and func->uses().is_result_passed_as_mut();
        }

        return func->has_result() and
               (dst.is_register() or result_type_differs(dst, *func));
    }

    // the argument at 'index' is made in a temporary of the call that the
    // body names: a value without a place, except one of a built-in type that
    // an inlined body binds as a constant or a register, see
    // 'stmt_call::argument_places'
    [[nodiscard]] auto is_argument_temporary(const size_t index) const -> bool {
        if (places.at(index)) {
            return false;
        }

        return not func->is_inlined() or
               not func->params().at(index).get_type().is_builtin();
    }

    [[nodiscard]] auto is_located_in_call(const compile_error& e) const
        -> bool {

        // note: a deeper level compiles again the body that holds the call,
        //       so an error can be located before or after the call

        // note: an error in a body is at a token of its source; only a missing
        //       'main' and the registers the backend holds have no place

        assert(e.where);

        return e.where->file_ix == begin_tk.file_index() and
               e.where->start_index >= begin_tk.start_index() and
               e.where->start_index <= close_paren_tk.end_index();
    }

    // a variable of the current block that holds the argument at 'index',
    // compiled into it
    [[nodiscard]] auto make_argument_temporary(compile_toc& tc,
                                               const size_t index) const
        -> destination {

        // note: the name is unique per call and argument, an inlined body
        //       names it through the binding of its parameter and a call in
        //       the body has temporaries of its own; each level of an inlined
        //       recursion declares it again, the binding resolves it in the
        //       caller's scope

        const destination temporary{
            add_temporary(tc, temporary_name(tk, "call-arg", index),
                          func->params().at(index).get_type()),
        };

        args.at(index).compile(tc, temporary);

        return temporary;
    }
};

// compiles a call of an inlined function: the body is compiled in place, its
// parameters and its result are bound to the arguments and the destination
//
// the steps:
//
//   0. 'compile': 'compile_within_limits', the limits on how deep the
//      compile of calls nests, each a recursion of the compiler, or
//      'check_recursion' in the check of a body that takes from a call
//   1. 'compile_at_result_type': a result narrower than the operand it
//      widens into is computed in a register and widened
//      ('compile_widened'), a block holds the temporaries of the call when
//      it has any ('call_site::compile_with_temporaries')
//   2. 'compile_with_bindings': the bindings of the result and the arguments
//      ('make_bindings', 'bind_argument'), an argument of an instance type
//      without a place, e.g. an instance literal or a call result, is made in
//      a temporary ('call_site::is_argument_temporary'), an indexed argument
//      may get its address in a register, the shorter of two versions
//      ('compile_body_with_address_registers')
//   3. 'compile_body': the body in place with the bindings
//      ('stmt_def_func::compile_inlined')
class inline_call final {
    // what the body names by its result and its parameters
    struct call_bindings {
        std::optional<param_binding> result;
        std::vector<param_binding> arguments;
    };

    // the most scopes open at once: blocks, loops and function bodies
    static constexpr size_t max_scope_count_{256};

    // an inlined recursion ends at compile time when a constant argument
    // makes its condition fold, otherwise it would expand without end
    static constexpr size_t max_inlined_nesting_{64};

    // the most bodies inlined under one call that no inlined body holds:
    // calls that double per level stay within the nesting, e.g. a recursion
    // that calls itself twice expands 2^n bodies
    static constexpr size_t max_inlined_body_count_{4096};
    // note: 32 times the most of any test and of 'roome' (127), reached in
    //       under a second

    call_site call_{};
    // the inlined bodies of the callee around the call, a recursion when not
    // 0; the body of the callee is not open yet
    size_t nesting_{};

  public:
    inline_call(const toc& tc, call_site call)
        : call_{std::move(call)},
          nesting_{tc.scopes().inlined_nesting(call_.func->name())} {

        assert(call_.func->is_inlined());
    }

    // a recursion in the check of a body that takes from a call goes to
    // 'check_recursion'
    auto compile(compile_toc& tc, const destination& dst) const -> void {
        if (nesting_ != 0 and tc.scopes().is_in_body_taking_from_call()) {
            check_recursion(tc, dst);
            return;
        }

        compile_within_limits(tc, dst);
    }

  private:
    // the inlined recursions of the callee and the scopes are within their
    // limits
    auto assert_inline_nesting(const toc& tc) const -> void {
        const std::string_view name{call_.func->name()};

        // e.g. a recursion that a constant argument ends too late or never
        if (nesting_ >= max_inlined_nesting_) {
            throw compile_error{
                call_.name_tk,
                std::format("recursion of inlined function {} is nested "
                            "deeper than {} calls, declare it 'noinline'",
                            in_quotes(name), max_inlined_nesting_),
                compile_error::error_kind::inlining_limit,
            };
        }

        if (tc.scopes().count() < max_scope_count_) {
            return;
        }

        throw compile_error{
            call_.name_tk,
            std::format("inlined call nested too deep, it is made inside {} "
                        "open blocks and calls, declare a function 'noinline'",
                        max_scope_count_),
            compile_error::error_kind::inlining_limit,
        };
    }

    // counts the body of this call, see 'max_inlined_body_count_'
    auto assert_inlined_body_count(compile_toc& tc) const -> void {
        if (tc.count_inlined_body() <= max_inlined_body_count_) {
            return;
        }

        throw compile_error{
            call_.name_tk,
            std::format("more than {} calls are inlined inside one call, "
                        "declare a function 'noinline'",
                        max_inlined_body_count_),
            compile_error::error_kind::inlining_limit,
        };
    }

    // a place is bound at its address, an instance value without a place in
    // a temporary ('call_site::is_argument_temporary'), a variable in a
    // register as it is, any other value by 'bind_expression'
    [[nodiscard]] auto bind_argument(compile_toc& tc, const size_t index,
                                     machine::held_registers& held) const
        -> param_binding {

        const expr_any& arg{call_.args.at(index)};
        const stmt_def_func_param& param{call_.func->params().at(index)};

        // note: 'stmt_call::assert_argument_type' checked the type, an array
        //       argument is a place ('parse_array_param_argument')

        assert(call_.places.at(index) or not param.is_array());

        // note: the address registers stay allocated until the inlined body
        //       is compiled

        if (const std::optional<call_site::stored_argument> stored{
                call_.store_argument(tc, index, held),
            }) {

            return param_binding::make_name(param.name(), stored->info,
                                            stored->text);
        }

        // e.g. 'x' bound to a register of the caller; a named constant goes
        // to 'bind_expression', which folds it at the type of the parameter
        if (const stmt_identifier* const ident{arg.bare_path()}) {
            const ident_info info{make_ident_info(tc, *ident)};

            if (info.is_register()) {
                return param_binding::make_name(param.name(), info,
                                                ident->path_text());
            }
        }

        return bind_expression(tc, arg, param, held);
    }

    // the bindings of the arguments of the inlined body, in their order
    [[nodiscard]] auto bind_arguments(compile_toc& tc,
                                      machine::held_registers& held) const
        -> std::vector<param_binding> {

        std::vector<param_binding> arguments;

        for (size_t i{}; i < call_.args.size(); ++i) {
            arguments.push_back(bind_argument(tc, i, held));
        }

        return arguments;
    }

    // a recursion in the check of a body that takes from a call, in a dry run
    // with its deeper levels: a value or an array length the check does not
    // know may not let it end, so a limit ('compile_error::is_limit') ends
    // the recursion, not the check (README 1.5 item 2):
    //   1. it nests as deep at every call ('nests_alike_at_every_call'):
    //      expanded, the nesting limit rejects it, e.g. a 'g(k + 1)' that
    //      'g(2)' enters and that ends only at 'k == 0'
    //   2. otherwise only its arguments are bound, the body is checked where
    //      the recursion is entered and in its own check
    auto check_recursion(compile_toc& tc, const destination& dst) const
        -> void {

        const bool nests_alike{nests_alike_at_every_call(tc)};

        const auto compile_level{
            [&] -> void {
                if (nests_alike) {
                    compile_within_limits(tc, dst);
                } else {
                    compile_arguments_without_body(tc);
                }
            },
        };

        // note: a deeper level is in the dry run of the first
        if (nesting_ > 1) {
            compile_level();
            return;
        }

        try {
            tc.dry_run(compile_level);
        } catch (const compile_error& e) {
            if (not ends_recursion(e, nests_alike)) {
                throw;
            }
        }
    }

    // the arguments bound as for the body, which is not compiled, nor is the
    // result bound: an inlined recursion that the check of a body that takes
    // from a call does not expand ('check_recursion')
    auto compile_arguments_without_body(compile_toc& tc) const -> void {
        call_.compile_with_temporaries(
            tc, destination{}, [&](const destination& /*result*/) -> void {
                machine& x{tc.machine()};

                machine::held_registers held{x};

                std::ignore = bind_arguments(tc, held);
            });
    }

    // the body writes a destination of the result type, a wider one goes
    // through 'compile_widened'
    auto compile_at_result_type(compile_toc& tc, const destination& dst) const
        -> void {

        if (call_.func->has_result() and
            call_site::result_type_differs(dst, *call_.func)) {
            // note: a narrower integer, see 'stmt_call::assert_result_type'

            compile_widened(tc, dst);
            return;
        }

        compile_with_temporaries(tc, dst);
    }

    // an error found in the inlined body reports where it was called from,
    // an error in the arguments is in the caller and has no call frame
    auto compile_body(compile_toc& tc, const call_bindings& bindings) const
        -> void {

        try {
            call_.func->compile_inlined(tc, call_.tk, bindings.result,
                                        bindings.arguments);
        } catch (compile_error& e) {
            call_.add_call_frame(e, nesting_ != 0);
            throw;
        }
    }

    // each indexed address goes into a new register, not into its index
    // register, which an enclosing binding may still use after the call
    auto compile_body_with_address_registers(compile_toc& tc,
                                             call_bindings bindings) const
        -> void {

        machine& x{tc.machine()};

        machine::held_registers held{x};

        for (param_binding& binding : bindings.arguments) {
            if (not is_indexed_reference(binding)) {
                continue;
            }

            ident_info& bound{binding.info};

            const operand address{
                held.alloc_scratch_register({call_.tk, tc.indent()},
                                            tc.builtins().address()),
            };

            x.comment({call_.tk, tc.indent()}, "address of parameter {}",
                      in_quotes(binding.from));

            x.address_of({call_.tk, tc.indent()}, address, bound.operand());

            bound = bound.at_address(
                operand::mem(address, bound.operand().type_ref()));
        }

        compile_body(tc, bindings);
    }

    // the result is made at its type in a scratch register, the copy into
    // the operand widens it
    auto compile_widened(compile_toc& tc, const destination& dst) const
        -> void {

        statement::compile_through_scratch(
            tc, call_.tk, dst.operand(), call_.func->result_type(),
            [&](const operand& result) -> void {
                compile_with_temporaries(tc, destination::of_register(result));
            });
    }

    auto compile_with_bindings(compile_toc& tc, const destination& dst) const
        -> void {

        machine& x{tc.machine()};

        // scratch registers stay allocated until the inlined body is compiled
        machine::held_registers held{x};

        const call_bindings bindings{make_bindings(tc, dst, held)};

        call_.zero_result_padding(tc, dst);

        const bool has_indexed_argument{
            std::ranges::any_of(bindings.arguments, is_indexed_reference),
        };

        // an access can use the indexed address as it is, so computing it
        // into a register is not tried
        if (not has_indexed_argument or x.has_indexed_addressing()) {
            compile_body(tc, bindings);
            return;
        }

        // note: the body is compiled in two versions and the one with the
        //       least code is kept
        //
        //       1. bindings use the indexed addresses as they are, e.g.
        //          '[s0 + t0 * 4 + 28]'
        //       2. each indexed address goes once into a new register, the
        //          displacement included, e.g. '[t1]'
        //
        //       rv32i has no base + index addressing, so in version 1 every
        //       access adds base and index again; a register pays off only
        //       when the body accesses the argument more than once, which is
        //       only known after compiling the body
        //
        //       the argument registers are shared by both versions, so 'held'
        //       frees them after the choice

        tc.emit_most_efficient(
            call_.tk, [&] -> void { compile_body(tc, bindings); },
            [&] -> void { compile_body_with_address_registers(tc, bindings); });
    }

    // 'dst' is at the result type, empty without a result
    auto compile_with_temporaries(compile_toc& tc, const destination& dst) const
        -> void {

        call_.compile_with_temporaries(tc, dst,
                                       [&](const destination& result) -> void {
                                           compile_with_bindings(tc, result);
                                       });
    }

    // the call within the nesting limits; a recursion that does not end at
    // compile time may run out of registers before it reaches the nesting
    // limit, the advice is the same
    auto compile_within_limits(compile_toc& tc, const destination& dst) const
        -> void {

        assert_inline_nesting(tc);
        assert_inlined_body_count(tc);

        try {
            compile_at_result_type(tc, dst);
        } catch (const compile_error& e) {
            if (nesting_ == 0 or
                e.kind != compile_error::error_kind::out_of_registers) {

                throw;
            }

            throw recursion_error();
        }
    }

    // the bindings of the result and of the arguments of the inlined body
    [[nodiscard]] auto make_bindings(compile_toc& tc, const destination& dst,
                                     machine::held_registers& held) const
        -> call_bindings {

        // note: the call checked the use and the type of the result before
        //       the body was entered

        assert(call_.func->has_result() != dst.is_empty());

        call_bindings bindings{};

        // the result names the destination, e.g. the scratch register of an
        // expression or a variable, so the widths must agree
        if (const std::optional<func_result>& result{call_.func->result()}) {

            assert(dst.type_ref().is_same(call_.func->result_type()));

            bindings.result = param_binding::make_name(
                result->name_tk.text(), dst.bound_info(), dst.text());
        }

        bindings.arguments = bind_arguments(tc, held);

        return bindings;
    }

    // what may end a recursion at one call and not at another is known here:
    // every value argument folds and every array argument has its length; an
    // instance or a 'mut' argument folds at no call
    [[nodiscard]] auto nests_alike_at_every_call(const toc& tc) const -> bool {
        return std::ranges::all_of(
            std::views::zip(call_.args, call_.func->params(), call_.places),
            [&](const auto& triple) -> bool {
                const auto& [arg, param, arg_place]{triple};

                if (arg_place and arg_place->info.is_length_unknown()) {
                    return false;
                }

                return not param.is_value() or
                       arg.fold(tc, tc.use_at(param.get_type()));
            });
    }

    // an inlined recursion that runs out of registers, whether or not a
    // constant argument would end it
    [[nodiscard]] auto recursion_error() const -> compile_error {
        return {
            call_.name_tk,
            std::format("recursion of inlined function {} runs out of "
                        "registers before it ends at compile time, declare "
                        "it 'noinline'",
                        in_quotes(call_.func->name())),
            compile_error::error_kind::out_of_registers,
        };
    }

    //
    // statics
    //

    // a constant when the value folds, which lets the inlined body be decided
    // at compile time, else a register that holds the value
    [[nodiscard]] static auto bind_expression(compile_toc& tc,
                                              const expr_any& arg,
                                              const stmt_def_func_param& param,
                                              machine::held_registers& held)
        -> param_binding {

        const std::optional<folded_value> folded{
            arg.fold(tc, tc.use_at(param.get_type())),
        };

        if (folded) {
            // note: what the fold skips is checked, as a noinline call
            //       compiles every argument

            arg.check_folded_conditions(tc);

            return param_binding::make_constant(param.name(), param.get_type(),
                                                folded->value);
        }

        const operand reg{
            held.alloc_scratch_register({arg.tok(), tc.indent()},
                                        param.get_type()),
        };

        arg.compile(tc, destination::of_register(reg));

        return param_binding::make_name(
            param.name(), ident_info::make_register(reg), reg.register_name());
    }

    // a limit ends the recursion, not the check, except the inlining limit of
    // a recursion that nests alike at every call, which rejects it
    [[nodiscard]] static auto ends_recursion(const compile_error& e,
                                             const bool nests_alike) -> bool {

        const bool is_nesting_alike_limit{
            nests_alike and e.kind == compile_error::error_kind::inlining_limit,
        };

        return e.is_limit() and not is_nesting_alike_limit;
    }

    // e.g. '[s0 + t0 * 4 + 28]' but not '[t1 + 28]'
    [[nodiscard]] static auto is_indexed_reference(const param_binding& binding)
        -> bool {

        const ident_info& bound{binding.info};

        return bound.is_address_computed() and
               not bound.operand().index_register().empty();
    }
};

// compiles a call of a 'noinline' function: its body is emitted once for all
// calls and reaches the result and the arguments through their addresses in
// the callee frame
//
// the steps:
//
//   1. 'compile' and 'compile_arguments_and_call': a result or an argument
//      that is not a variable in memory goes through a temporary, the result
//      is copied after the call; the arguments are compiled in their order
//      ('compile_arguments'), the address of a variable at its argument
//   2. 'compile_with_arguments': the arguments agree with the parameters,
//      checked by 'stmt_call::assert_argument_type' before ('assert_call'
//      asserts it); the body for the array lengths is asked for
//      ('compile_toc::add_noinline_body') and compiled after 'main'
//      ('stmt_def_func::emit_noinline_body')
//   3. the addresses are written to the callee frame after the frame check
//      ('populate_frame', which returns the receiver address the callee finds
//      in a register) and the function is called ('machine::call_function',
//      which checks the stack)
class noinline_call final {
    call_site call_{};

  public:
    explicit noinline_call(call_site call) : call_{std::move(call)} {
        assert(not call_.func->is_inlined());
    }

    // the callee reaches the result and the arguments through their addresses,
    // a result destination or an argument that is not a variable in memory,
    // e.g. a register or an expression, goes through a temporary, as does a
    // result that widens into an operand ('call_site::has_result_temporary')
    auto compile(compile_toc& tc, const destination& dst) const -> void {
        call_.compile_with_temporaries(
            tc, dst, [&](const destination& result) -> void {
                compile_arguments_and_call(tc, result);
            });
    }

  private:
    auto comment_frame_slot(compile_toc& tc, const frame_slot& slot) const
        -> void {

        machine& x{tc.machine()};

        if (not slot.param_index) {
            x.comment({call_.tk, tc.indent()},
                      "result address in callee frame");

            return;
        }

        const size_t index{*slot.param_index};
        const expr_any& arg{call_.args.at(index)};
        const stmt_def_func_param& param{call_.func->params().at(index)};

        x.comment(
            {call_.tk, tc.indent()}, "address of argument {} to parameter {}",
            in_quotes(statement::trimmed_source(arg)), in_quotes(param.name()));
    }

    // what is passed for each argument, in their order: the variable it
    // names or a temporary of the current block that holds its value, at its
    // address, which is computed at the argument's position in the list;
    // 'held' holds the registers of an address with a run-time index or of
    // a parameter of a noinline caller reached through its frame slot
    [[nodiscard]] auto compile_arguments(compile_toc& tc,
                                         machine::held_registers& held) const
        -> std::vector<ident_info> {

        std::vector<ident_info> arguments;

        for (size_t i{}; i < call_.args.size(); ++i) {
            const std::optional<call_site::stored_argument> stored{
                call_.store_argument(tc, i, held),
            };

            // note: a noinline call passes every value in a temporary, e.g. a
            //       literal or an expression

            assert(stored);

            arguments.push_back(stored->info);
        }

        return arguments;
    }

    // the arguments are compiled in their order, a call in the index of a
    // place runs before the later arguments as the checks assume
    auto compile_arguments_and_call(compile_toc& tc,
                                    const destination& dst) const -> void {

        machine& x{tc.machine()};

        machine::held_registers held{x};

        const std::vector<ident_info> arguments{
            compile_arguments(tc, held),
        };

        compile_with_arguments(tc, dst, arguments, held);
    }

    // 'held' holds the addresses of the arguments, freed once the frame is
    // written
    auto compile_with_arguments(compile_toc& tc, const destination& dst,
                                const std::span<const ident_info> arguments,
                                machine::held_registers& held) const -> void {

        assert_call(dst, *call_.func, arguments);

        call_.zero_result_padding(tc, dst);

        const std::vector<std::optional<size_t>> array_lengths{
            array_argument_lengths(*call_.func, arguments),
        };

        // a body is emitted for a function that is called, once per set of
        // array lengths, so once for all calls without array parameters; an
        // argument of unknown length, in the check of a function without its
        // calls, asks for a body to check with that length unknown and the
        // others known, as an inlined call compiles it
        tc.add_noinline_body(*call_.func, array_lengths, call_.begin_tk,
                             call_.source);

        // start the callee frame after the caller's storage, not on the stack
        // pointer, the layout of README 4.1
        const operand frame_address{tc.layout().next_frame_address()};

        const std::optional<operand> receiver_address{
            populate_frame(tc, dst, arguments, frame_address, array_lengths),
        };

        held.free();

        machine& x{tc.machine()};

        // the receiver address is loaded after the allocated registers are
        // saved, so a value of the caller in the receiver register is not lost
        x.call_function({call_.tk, tc.indent()}, call_.func->name(),
                        call_.func->body_label(array_lengths), frame_address,
                        receiver_address);
    }

    // the slots of the callee frame at 'frame_address' get the addresses of
    // the result and the arguments, not the values stored at them; the
    // registers that hold them stay allocated until the frame is populated;
    // returns the address the callee finds in a register, none when no slot
    // is in it
    [[nodiscard]] auto populate_frame(
        compile_toc& tc, const destination& dst,
        const std::span<const ident_info> arguments,
        const operand& frame_address,
        const std::span<const std::optional<size_t>> array_lengths) const
        -> std::optional<operand> {

        machine& x{tc.machine()};

        // note: 'held' is not released yet, so the scratch registers of the
        //       check do not take a register that holds an argument address

        x.check_frame_capacity({call_.tk, tc.indent()}, frame_address,
                               call_.func->frame_size_label(array_lengths));

        operand slot_address{frame_address};
        std::optional<operand> receiver_address;

        for (const frame_slot& slot : call_.func->frame_slots()) {
            // the callee finds it in a register, it has no slot
            if (slot.is_in_register) {
                receiver_address = slot_referent(dst, slot, arguments);
                continue;
            }

            comment_frame_slot(tc, slot);

            x.address_of({call_.tk, tc.indent()}, slot_address,
                         slot_referent(dst, slot, arguments));

            slot_address.increment_offset(
                address_offset(x.address_size_bytes()));
        }

        return receiver_address;
    }

    //
    // statics
    //

    // one length per array parameter, none when unknown; the body is compiled
    // for these lengths
    [[nodiscard]] static auto
    array_argument_lengths(const stmt_def_func& func,
                           const std::span<const ident_info> arguments)
        -> std::vector<std::optional<size_t>> {

        std::vector<std::optional<size_t>> lengths;

        for (const auto [argument, param] :
             std::views::zip(arguments, func.params())) {

            if (param.is_array()) {
                lengths.push_back(argument.array_len());
            }
        }

        return lengths;
    }

    // the callee reaches the result and arguments through their addresses
    static auto assert_call(const destination& dst, const stmt_def_func& func,
                            const std::span<const ident_info> arguments)
        -> void {

        // note: 'stmt_call::assert_result_type' checked the result, one in a
        //       register or widened goes through a temporary
        //       ('call_site::has_result_temporary')

        if (func.has_result()) {
            assert(dst.storage());
            assert(dst.type_ref().is_same(func.result_type()));

            // note: an array literal gives its call elements an element
            //       destination

            assert(not dst.is_array());
        }

        // a value without storage is passed in a temporary of the
        // parameter's type
        for (const auto [info, param] :
             std::views::zip(arguments, func.params())) {

            // note: a temporary is a variable
            assert(info.is_var());

            // note: parsing the call rejects an array argument for a non-array
            //       parameter and the reverse

            assert(info.is_array() == param.is_array());

            // note: 'stmt_call::assert_argument_type' checked a variable, a
            //       temporary has the type of its parameter

            assert(info.type_ref().is_same(param.get_type()));
        }
    }

    // the result destination or the argument whose address 'slot' holds
    [[nodiscard]] static auto
    slot_referent(const destination& dst, const frame_slot& slot,
                  const std::span<const ident_info> arguments) -> operand {

        if (not slot.param_index) {
            return dst.operand();
        }

        return arguments.at(*slot.param_index).operand();
    }
};

// selects the constructor of 'stmt_call' for 'point.at(1, 2)'
struct constructor_call_tag {};

// a call outside a function would run before 'main'
inline auto assert_call_in_func(const toc& tc, const token& call_tk) -> void {
    if (not tc.scopes().is_in_func()) {
        throw compile_error{
            call_tk,
            "a call runs only inside a function, not in the initializer of a "
            "global"};
    }
}

// a path as an argument, e.g. the receiver of a method or the array of
// 'array_length'; the whitespace before it belongs to its first token
[[nodiscard]] inline auto path_argument(stmt_identifier path) -> expr_any {
    const token pos_tk{path.tok().start_position()};
    return {pos_tk, expr_path{std::move(path)}};
}

// the arguments of a built-in that parses like a call, e.g. '(1, buf, 4)' of
// 'write(1, buf, 4)'; each is a value at the default type, those at
// 'array_indexes' array paths ('stmt_identifier::parse_array_argument'); the
// built-in gives the count they may have and checks their kinds
class builtin_arguments final {
    token open_paren_tk_;
    std::vector<expr_any> args_;
    std::vector<token> delims_tk_;
    token close_paren_tk_;

  public:
    // the name of the built-in, 'name_tk', is read and 'parse_builtin' saw
    // the '('; a count below 'min_count' is reported at the name, the next
    // token can be on a later line, a ',' after 'max_count' arguments where
    // it stands, as for a call of a function
    builtin_arguments(parse_toc& tc, tokenizer& tz, const token& name_tk,
                      const std::span<const size_t> array_indexes,
                      const size_t min_count, const size_t max_count)
        : open_paren_tk_{tz.seen_char_token('(')} {

        const std::string count_text{
            argument_count_text(name_tk.text(), min_count, max_count),
        };

        read_arguments(tc, tz, array_indexes, min_count, max_count, count_text);

        if (args_.size() < min_count) {
            throw compile_error{name_tk, count_text};
        }
    }

    // the argument at one of the 'array_indexes' the constructor got, an
    // array or an element of one
    [[nodiscard]] auto array_at(const size_t index) const
        -> const stmt_identifier& {

        const stmt_identifier* const path{args_.at(index).bare_path()};

        // note: 'read_argument' made a path argument at each array index
        assert(path != nullptr);

        return *path;
    }

    [[nodiscard]] auto at(const size_t index) const -> const expr_any& {
        return args_.at(index);
    }

    // null past the last argument, e.g. the count that 'read(0, b)' leaves out
    [[nodiscard]] auto find(const size_t index) const -> const expr_any* {
        return index < args_.size() ? &args_.at(index) : nullptr;
    }

    auto source_to(std::ostream& os) const -> void {
        open_paren_tk_.source_to(os);
        statement::source_delimited_to(os, args_, delims_tk_);
        close_paren_tk_.source_to(os);
    }

    // the arguments in their order; of the array at 'index_only_position' only
    // the indexes are read, e.g. the buffer of 'read'
    auto visit_operands(const operand_visitor visitor,
                        const std::optional<size_t> index_only_position) const
        -> void {

        for (const auto [i, e] : std::views::enumerate(args_)) {
            const bool is_index_only{
                index_only_position and std::cmp_equal(i, *index_only_position),
            };

            visitor({
                .node{&e},
                .index_only_place{is_index_only ? e.bare_path() : nullptr},
            });
        }
    }

  private:
    // the next argument: an array or an element of one at the positions of
    // 'array_indexes', otherwise a value
    auto read_argument(parse_toc& tc, tokenizer& tz,
                       const std::span<const size_t> array_indexes) -> void {

        if (not std::ranges::contains(array_indexes, args_.size())) {
            args_.emplace_back(tc, tz, tc.builtins().default_type(),
                               literal_typing::from_destination);

            return;
        }

        stmt_identifier array{stmt_identifier::parse_array_argument(tc, tz)};

        // an array or an element of one, where a bulk operation starts
        // note: 'parse_array_argument' rejected a method
        if (not array.is_array_element()) {
            array.assert_array();
        }

        args_.push_back(path_argument(std::move(array)));
    }

    // up to and including the ')', which follows the argument numbered
    // 'max_count' at the latest; a surplus argument is not parsed, e.g. the
    // 'zz' of 'exit(1, zz)'
    auto read_arguments(parse_toc& tc, tokenizer& tz,
                        const std::span<const size_t> array_indexes,
                        const size_t min_count, const size_t max_count,
                        const std::string_view count_text) -> void {

        while (true) {
            if (const std::optional<token> close_paren_tk{
                    tz.accept_char_token(')'),
                }) {

                close_paren_tk_ = *close_paren_tk;
                return;
            }

            read_argument(tc, tz, array_indexes);

            const std::optional<token> delim_tk{tz.accept_char_token(',')};

            if (not delim_tk) {
                // e.g. 'array_copy(a b, 1)' lacks the ',' like a call of a
                // function, 'write(1, text n)' the ',' or the ')', 'exit(1 n)'
                // the ')'
                close_paren_tk_ = tz.expect_char_token(
                    ')', missing_after_argument_text(args_.size(), min_count,
                                                     max_count));

                return;
            }

            tz.assert_no_trailing_delimiter(*delim_tk, ')', "a call");

            if (args_.size() == max_count) {
                throw compile_error{*delim_tk, std::string{count_text}};
            }

            delims_tk_.emplace_back(*delim_tk);
        }
    }

    //
    // statics
    //

    // the error when neither ',' nor ')' follows the argument numbered 'count'
    [[nodiscard]] static auto
    missing_after_argument_text(const size_t count, const size_t min_count,
                                const size_t max_count) -> std::string {

        if (count < min_count) {
            return std::format("expected ',' before argument {}", count + 1);
        }

        if (count < max_count) {
            return "expected ',' or ')' after the argument";
        }

        return std::string{missing_close_paren_text};
    }
};

// the result destination and the arguments of a call that name variables,
// with what the callee reaches of each: a part that one of them writes may be
// reached through another one or be a global the callee uses, so it may be
// read or written under another name, see 'stmt_call::assert_no_shared_storage'
class shared_storage_check final {
  public:
    // the result destination or an argument that names a variable, with
    // what the callee reaches of it, kept to compare with the next ones
    struct reference {
        token tk;
        // e.g. "argument 1 'a'" or "the result destination 'x'"
        std::string text;
        // the parts reached, all below the root of what 'text' names
        std::vector<call_effect> reached;
    };

  private:
    static constexpr std::string_view use_temporary_fix_{
        "use a temporary variable for one of them",
    };

    std::reference_wrapper<const stmt_def_func> callee_;
    std::vector<reference> references_;

  public:
    explicit shared_storage_check(const stmt_def_func& callee)
        : callee_{callee} {}

    // rejects 'ref' when it reaches a part of an earlier reference that one
    // of the two writes, else keeps it
    auto add(reference ref) -> void {
        for (const reference& other : references_) {
            if (not may_share(ref, other)) {
                continue;
            }

            // note: 'may_share' found a part that 'ref' reaches
            const std::string_view root{ref.reached.front().storage.root.name};

            // note: the result destination is added first, so 'ref' is an
            //       argument, whose root is a name of the source or a
            //       parameter; a temporary is behind a binding

            assert(not is_temporary_name(root));

            throw compile_error{
                ref.tk,
                std::format("{} may share storage with {} (both name {}), {}",
                            ref.text, other.text, in_quotes(root),
                            use_temporary_fix_)};
        }

        references_.push_back(std::move(ref));
    }

    auto assert_not_shared_with_globals() const -> void {
        const stmt_def_func& callee{callee_.get()};

        for (const body_uses::global_use& global : callee.uses().globals()) {
            assert_not_shared_with_global(global);
        }
    }

  private:
    // what the callee writes through the result or an argument may be a
    // global it uses, or what it writes to the global may be what it reaches
    // through them, e.g. 'g = add_g()' where 'add_g' sets 'res' and reads 'g'
    auto
    assert_not_shared_with_global(const body_uses::global_use& global) const
        -> void {

        for (const reference& ref : references_) {
            for (const call_effect& reached : ref.reached) {
                if (not(reached.is_write or global.is_written) or
                    not reached.storage.may_overlap(global.storage)) {

                    continue;
                }

                const stmt_def_func& callee{callee_.get()};

                throw compile_error{
                    ref.tk,
                    std::format("{} may share storage with the global "
                                "{} that {} uses, {}",
                                ref.text, in_quotes(global.storage.root.name),
                                in_quotes(callee.name()), use_temporary_fix_)};
            }
        }
    }

    //
    // statics
    //

    [[nodiscard]] static auto may_share(const reference& lhs,
                                        const reference& rhs) -> bool {

        for (const call_effect& l : lhs.reached) {
            for (const call_effect& r : rhs.reached) {
                if ((l.is_write or r.is_write) and
                    l.storage.may_overlap(r.storage)) {

                    return true;
                }
            }
        }

        return false;
    }
};

// a call of a function, a method or a constructor
//
// parsing, in the constructors: the call is in a function
// ('assert_call_in_func', first as for a built-in), the kind of the callee
// ('assert_method_receiver', 'constructor_func'), the callee
// ('resolve_callee', a generic function through 'generic_call', whose
// instance is made after the arguments when they deduce its type arguments),
// then from the '(' the arguments ('parse_arguments', an array one read by
// 'parse_array_param_argument'), each checked in its order by
// 'check_arguments' ('assert_argument_writable', 'assert_argument_type'),
// then 'record_uses_of_call'
//
// compiling, in 'compile': the checks made before the inlined and noinline
// paths split ('assert_call_accepted'), then 'inline_call' or 'noinline_call'
// compiles the call, an inlined recursion in the check of a body that takes
// from a call through 'inline_call::check_recursion'
class stmt_call final : public statement {
    // e.g. the '.' in 'lst.add(x)', the receiver is the first argument;
    // none when the call is not a method call
    std::optional<token> method_dot_tk_;

    // e.g. the '.' and 'at' in 'point.at(1, 2)', 'tok()' is the type
    struct constructor_tokens {
        token dot_tk;
        token name_tk;
    };

    // none when the call is not a constructor call
    std::optional<constructor_tokens> constructor_;
    // e.g. '<', 'name' and '>' in 'tz.to<name>()'
    std::vector<token> generic_tks_;
    // the callee, resolved at the parse and kept by 'function_table'
    const stmt_def_func* func_{};
    token open_paren_tk_;
    std::vector<expr_any> args_;
    std::vector<token> arg_delims_tk_;
    token close_paren_tk_;

  public:
    // 'tz' is after the name, before its '<' or '('; 'expected_type' is the
    // type the call is assigned to, it tells a type parameter that is the
    // result, e.g. 'x.f = tz.to()'
    stmt_call(parse_toc& tc, const token& tk, tokenizer& tz,
              const type* const expected_type)
        : statement{tk} {

        assert_call_in_func(tc, tok());

        std::optional<generic_call> deduction{
            resolve_callee(tc, tz, tk.text(), expected_type),
        };

        // note: a call of 'main' can only be in 'main' or after it, in a
        //       function that nothing calls, since names are defined before
        //       use; 'main' is not generic

        if (tk.is_text(reserved_names::main)) {
            throw compile_error{tok(), "'main' cannot be called"};
        }

        parse_arguments(tc, tz, "function name", std::move(deduction));
    }

    // e.g. 'lst.add(x)' calls 'list.add' with 'lst' as 'self'
    stmt_call(parse_toc& tc, stmt_identifier receiver, tokenizer& tz,
              const type* const expected_type)
        : statement{receiver.method_name_token()},
          method_dot_tk_{receiver.method_dot_token()} {

        const std::string name{
            method_name_of(receiver.get_type().name(),
                           receiver.method_name_token().text()),
        };

        // the receiver is written first, it is checked before the instance
        // is made and the deduction reads the arguments
        assert_call_in_func(tc, tok());
        assert_method_receiver(tc, receiver, name);

        // e.g. 'p.get<i8>()' where 'get' is not generic, the '<' is not an
        // operator after a method name
        if (not tc.generics().has_func(name) and tz.is_type_args_next()) {

            throw_not_generic(tok(), "method", name);
        }

        // the receiver is the first argument, the call begins at it
        args_.push_back(path_argument(std::move(receiver)));

        std::optional<generic_call> deduction{
            resolve_callee(tc, tz, name, expected_type),
        };

        parse_arguments(tc, tz, "method name", std::move(deduction));
    }

    // e.g. 'point.at(1, 2)' calls the constructor 'point.at', 'tz' is after
    // 'point'
    stmt_call(constructor_call_tag /*tag*/, parse_toc& tc, const token& type_tk,
              tokenizer& tz)
        : statement{type_tk}, constructor_{read_constructor_tokens(tz)},
          func_{&constructor_func(tc)} {

        // e.g. 'point.at<i8>(1, 2)', the '<' is not an operator after a
        // constructor name
        if (tz.is_type_args_next()) {
            throw_not_generic(callee_name_token(), "constructor",
                              callee().name());
        }

        parse_arguments(tc, tz, "constructor name", std::nullopt);
    }

    //
    // overridden methods
    //

    auto source_to(std::ostream& os) const -> void override {
        source_callee_to(os);
        open_paren_tk_.source_to(os);

        // the receiver is written before the name
        const size_t first{first_argument_index()};

        source_delimited_to(os, args_ | std::views::drop(first),
                            arg_delims_tk_);

        close_paren_tk_.source_to(os);
    }

    auto compile(compile_toc& tc, const destination& dst) const
        -> void override {

        // note: the built-ins that parse like a call, e.g. 'exit' and the io
        //       functions, are nodes of their own ('stmt_builtin_*')

        const call_site call{make_call_site(tc)};

        machine& x{tc.machine()};

        x.comment({tok(), tc.indent()}, call.source);

        assert_call_accepted(tc, dst, call.places);

        if (callee().is_inlined()) {
            inline_call{tc, call}.compile(tc, dst);
        } else {
            noinline_call{call}.compile(tc, dst);
        }

        // a call statement, of a callee without a result
        if (dst.is_empty()) {
            // note: the parse gives a call statement no operators
            assert(get_unary_ops().is_empty());

            return;
        }

        // the operators of the call apply to its result where it is used, at
        // the width and with the overflow check of the destination, e.g. the
        // '~' of '~f(x)'
        get_unary_ops().compile(x, tc.indent(), dst.operand(),
                                tc.overflow_check(dst));
    }

    // the calls in the arguments run first, then the body
    auto visit_call_effects(const toc& tc,
                            const call_effect_visitor visitor) const
        -> void override {

        statement::visit_call_effects(tc, visitor);
        visit_callee_effects(tc, argument_places(tc), visitor);
    }

    // the arguments in their order
    auto visit_operands(const operand_visitor visitor) const -> void override {
        for (const expr_any& e : args_) {
            visitor(node_operand::read(e));
        }
    }

    //
    // class methods
    //

    // note: set at the parse, after the arguments of a call that deduces its
    //       type arguments ('parse_arguments')

    [[nodiscard]] auto callee() const -> const stmt_def_func& { return *func_; }

    // e.g. 'at' of 'point.at(1, 2)', 'tok()' is the type there
    [[nodiscard]] auto callee_name_token() const -> const token& {
        return constructor_ ? constructor_->name_tk : tok();
    }

  private:
    // the place each argument names, decided again at the parse, the walk of
    // the effects and each compile because the bindings of the current scope
    // decide it; none for a value without storage:
    //
    //   argument        example         inlined body gets  noinline body
    //   place           'p', 'a[i]'     the name, or the   its address
    //                                   computed address
    //   instance        '{1, 2}',       a temporary        a temporary
    //                   'mk(1, 2)'
    //   value           'x + 1',        a constant, a      a temporary
    //                   '-a[i]', '-x',  register, or the
    //                   '3', 'k', 'x'   register 'x' is
    //                   bound to a      bound to
    //                   register
    [[nodiscard]] auto argument_places(const toc& tc) const
        -> std::vector<std::optional<place>> {

        std::vector<std::optional<place>> places;
        places.reserve(args_.size());

        for (const expr_any& arg : args_) {
            places.push_back(as_place(tc, arg));
        }

        return places;
    }

    // the type of an argument, one verdict for an inlined and a noinline
    // call: a name or a typed constant has the type of its parameter, its
    // storage or typed value is passed; a value that is not a place must fit
    // its built-in parameter, e.g. 'a + 1' and '-a' widen into it
    // note: checked at the parse, a binding has the type of its parameter,
    //       so no call changes the verdict
    auto assert_argument_type(const toc& tc, const size_t index,
                              const std::optional<place>& arg_place) const
        -> void {

        const expr_any& arg{args_.at(index)};
        const stmt_def_func_param& param{callee().params().at(index)};

        if (param.get_type().is_builtin() and not arg_place) {
            arg.assert_not_narrowed(tc, param.get_type());
        }

        const stmt_identifier* const ident{arg.bare_path()};

        if (ident == nullptr) {
            return;
        }

        const type* const arg_type{named_argument_type(tc, *ident)};

        if (arg_type != nullptr and not arg_type->is_same(param.get_type())) {
            throw_param_type_mismatch(arg, param, *arg_type);
        }
    }

    // a callee that writes its parameter writes the variable of the caller:
    // an argument that is not a writable variable is rejected here, also in
    // a function that is never called, so inlining does not change what is
    // accepted
    auto assert_argument_writable(const size_t index,
                                  const std::optional<place>& arg_place) const
        -> void {

        // a parameter without 'mut' takes any argument
        if (callee().params().at(index).is_read_only()) {
            return;
        }

        const expr_any& arg{args_.at(index)};
        const stmt_identifier* const path{arg.bare_path()};

        // e.g. 'a + 1', '-a' or 'point{1, 2}'
        if (path == nullptr) {
            throw_not_writable(index,
                               std::format("{}, which is not a variable,",
                                           in_quotes(trimmed_source(arg))),
                               "");
        }

        // e.g. '2' or a 'let' constant
        if (not arg_place) {
            throw_not_writable(
                index, std::format("constant {}", in_quotes(path->path_text())),
                "");
        }

        if (arg_place->info.is_read_only()) {
            throw_not_writable(
                index,
                std::format("read-only {}",
                            in_quotes(arg_place->ident->path_text())),
                read_only_hint(arg_place->ident->tok().text(),
                               arg_place->info));
        }
    }

    // what the destination and the bindings of the current scope decide,
    // checked before the inlined and the noinline paths split, so inlining
    // does not change what is accepted; an error here is in the caller and
    // has no call frame
    auto assert_call_accepted(
        const toc& tc, const destination& dst,
        const std::span<const std::optional<place>> places) const -> void {

        assert_no_shared_storage(tc, dst, places);

        // note: the parse rejected a discarded result
        //       ('parse_name_statement') and a call without one as a value
        //       ('parse_operand')

        assert(callee().has_result() != dst.is_empty());

        if (callee().has_result()) {
            assert_result_type(dst);
        }

        // e.g. the 'i' of 'f(arr[i], h(i))' with 'h' writing 'i'
        assert_not_written_later(tc, *this, "argument");
    }

    // a function is called after its body or from inside it, so the record of
    // a callee is complete except for a call of itself; a generic instance
    // parsed inside a body may name that body's function, e.g. 'gen<W>'
    // calling back 'W.run' that instantiates it (README 7.2)
    auto assert_callee_body_parsed(const toc& tc) const -> void {
        if (callee().is_body_parsed() or is_call_in_own_body(tc)) {
            return;
        }

        throw compile_error{
            callee_name_token(),
            std::format("{} is called before its body ends, two "
                        "functions cannot call each other",
                        in_quotes(callee().name()))};
    }

    // the function 'name' is a method, not a constructor, and the receiver is
    // not a whole array
    auto assert_method_receiver(const parse_toc& tc,
                                const stmt_identifier& receiver,
                                const std::string_view name) const -> void {

        // a constructor has no receiver, it builds its value; a generic
        // function of a type is a method
        if (not tc.generics().has_func(name) and
            tc.get_func_or_throw(tok(), name).is_constructor()) {

            const std::string path{receiver.path_text()};

            // e.g. 'point.at(1)' after 'dat point = point{}', the value hides
            // the type, 'point.at(...)' is what was written
            if (tc.types().has(path)) {
                throw_value_hides_type(receiver.tok(), path);
            }

            throw compile_error{
                tok(), std::format("{} is a constructor, call it as '{}(...)'",
                                   in_quotes(name), name)};
        }

        // only an element of an array can be the receiver, 'a[1].f()' but not
        // 'a.f()'
        if (receiver.is_array()) {
            throw compile_error{
                receiver.tok(),
                std::format("receiver of method {} cannot be an array",
                            in_quotes(name))};
        }
    }

    // the callee reaches the arguments, the result and the globals in place,
    // so a part that one of them writes may be read or written under
    // another name; the record of the body says which parts it reaches
    // ('body_uses')
    auto assert_no_shared_storage(
        const toc& tc, const destination& dst,
        const std::span<const std::optional<place>> places) const -> void {

        shared_storage_check check{callee()};

        // none for a destination without storage, e.g. a register
        const std::optional<storage_path> dst_storage{dst.storage()};

        if (dst_storage) {
            check.add(make_reference(
                tc, std::nullopt, callee_name_token(),
                std::format("the result destination {}", in_quotes(dst.text())),
                *dst_storage));
        }

        for (size_t i{}; i < args_.size(); ++i) {
            const std::optional<place>& arg_place{places.at(i)};

            // a value or a constant is passed as a copy
            if (not arg_place) {
                continue;
            }

            const expr_any& arg{args_.at(i)};
            const storage_path target{place_storage(tc, *arg_place)};

            check.add(
                make_reference(tc, i, arg.tok(),
                               std::format("{} {}", describe_argument(i),
                                           in_quotes(trimmed_source(arg))),
                               target));
        }

        // note: always, a body compiled once for all calls, a noinline one,
        //       cannot see that a parameter names a global it also uses

        check.assert_not_shared_with_globals();
    }

    // e.g. the '.' of 'mk().y' or 'mk().sum()', a result has no storage to
    // read a field of or to call a method on; the '[' of 'mk()[0]', a result
    // is never an array
    auto assert_result_not_accessed(const tokenizer& tz) const -> void {
        const char next{tz.peek_char_after_whitespace()};

        if (next != '.' and next != '[') {
            return;
        }

        // e.g. 'g().y' of a 'g' without a result, as 'x = g()'
        if (not callee().has_result()) {
            throw_no_value(callee_name_token(), callee().name());
        }

        if (next == '[') {
            throw compile_error{
                callee_name_token(),
                std::format("a call of {} is not an array, it cannot be "
                            "indexed",
                            in_quotes(callee().name()))};
        }

        throw compile_error{tz, std::format("store the result of {} in a "
                                            "variable before reading a field "
                                            "or calling a method of it",
                                            in_quotes(callee().name()))};
    }

    // the result has the type of the destination or is a narrower integer,
    // which widens into it like a name, e.g. 'exit(f8())'
    //
    // note: the parse rejected another kind ('expr_any::assert_number_kind')
    //       or instance type, 'assert_not_narrowed' a wider integer
    auto assert_result_type([[maybe_unused]] const destination& dst) const
        -> void {

        assert(not call_site::result_type_differs(dst, callee()) or
               is_widened_integer(callee().result_type(), dst.type_ref()));
    }

    // the receiver of a method is written before the name
    [[nodiscard]] auto call_begin_token() const -> const token& {
        return is_method() ? args_.at(0).tok() : tok();
    }

    // each argument in its order, then what the callee reaches of the
    // caller is recorded
    auto check_arguments(parse_toc& tc) const -> void {
        const std::vector<std::optional<place>> places{argument_places(tc)};

        for (size_t i{}; i < args_.size(); ++i) {
            const std::optional<place>& arg_place{places.at(i)};

            // note: an array argument is the path of a whole array
            //       ('parse_array_param_argument'), the parse of a value
            //       rejected one ('assert_not_whole_array')

            assert(callee().params().at(i).is_array() ==
                   (arg_place and arg_place->info.is_array()));

            assert_argument_writable(i, arg_place);
            assert_argument_type(tc, i, arg_place);
        }

        record_uses_of_call(tc, places);
    }

    // the type names the constructor after the '.', e.g. 'at' of
    // 'point.at(1, 2)', a method of the type is not one; the call is in a
    // function, checked first as for a function call
    [[nodiscard]] auto constructor_func(const parse_toc& tc) const
        -> const stmt_def_func& {

        // note: only a constructor call asks, from the member initializers,
        //       after 'constructor_' and before 'func_' is set

        assert(constructor_);

        const token& name_tk{constructor_->name_tk};

        assert_call_in_func(tc, name_tk);

        if (not name_tk.is_word()) {
            throw compile_error{name_tk,
                                "expected a constructor name after '.'"};
        }

        // e.g. the '1' of 'point.1(2)' or the 'var' of 'point.var(2)', as
        // where a constructor is defined
        parse_toc::assert_valid_name(name_tk);

        // note: the parse took 'tok()' as a type ('classify_term'), the type
        //       a type parameter is bound to names the constructor, e.g.
        //       'point.at' for 'T.at' where 'T' is 'point'

        const std::string name{
            method_name_of(tc.get_type_or_throw(tok()).name(), name_tk.text()),
        };

        if (not tc.is_func(name)) {
            throw compile_error{
                name_tk, std::format("type {} has no constructor {}",
                                     in_quotes(type_description(tc, tok())),
                                     in_quotes(name_tk.text()))};
        }

        // note: a constructor is not generic, a generic function of the type
        //       is a method ('stmt_def_func_generic::assert_generic_signature')

        const bool names_method{
            tc.generics().has_func(name) or
                not tc.get_func_or_throw(name_tk, name).is_constructor(),
        };

        if (names_method) {
            throw compile_error{
                name_tk,
                std::format("{} is a method, call it on a value of type {}",
                            in_quotes(name),
                            in_quotes(type_description(tc, tok())))};
        }

        return tc.get_func_or_throw(name_tk, name);
    }

    // 'index' counts the receiver, the text does not
    [[nodiscard]] auto describe_argument(const size_t index) const
        -> std::string {

        if (index < first_argument_index()) {
            return "receiver";
        }

        return std::format("argument {}", index + 1 - first_argument_index());
    }

    // the receiver is not counted as an argument
    [[nodiscard]] auto first_argument_index() const -> size_t {
        return is_method() ? 1 : 0;
    }

    // the call is in the body of its callee, a recursion
    [[nodiscard]] auto is_call_in_own_body(const toc& tc) const -> bool {
        return tc.scopes().current_func_scope().is_name(callee().name());
    }

    [[nodiscard]] auto is_method() const -> bool {
        return method_dot_tk_.has_value();
    }

    // what 'inline_call' and 'noinline_call' need of this call
    [[nodiscard]] auto make_call_site(const toc& tc) const -> call_site {
        return {
            .tk{tok()},
            .name_tk{callee_name_token()},
            .begin_tk{call_begin_token()},
            .close_paren_tk{close_paren_tk_},
            .source{trimmed_source(*this)},
            .args{args_},
            .func{func_},
            .places{argument_places(tc)},
        };
    }

    // 'param_index' is none for the result destination
    [[nodiscard]] auto make_reference(const toc& tc,
                                      const std::optional<size_t> param_index,
                                      const token& tk, std::string text,
                                      const storage_path& target) const
        -> shared_storage_check::reference {

        shared_storage_check::reference result{
            .tk{tk},
            .text{std::move(text)},
            .reached{},
        };

        // note: the name is left empty, only the parts are compared and the
        //       effects are kept after the visit ('call_effect::name')

        visit_effects_of(tc, param_index, {}, target,
                         [&](const call_effect& effect) -> void {
                             result.reached.push_back(effect);
                         });

        return result;
    }

    // e.g. 'a' and 'b + 1' of 'f(a, b + 1)', the argument at 'arg_index',
    // counted without a receiver, of a known callee
    auto parse_argument(parse_toc& tc, tokenizer& tz, const size_t arg_index)
        -> void {

        const stmt_def_func_param& param{
            callee().params().at(first_argument_index() + arg_index),
        };

        if (param.is_array()) {
            parse_array_argument(tc, tz, param.name());
            return;
        }

        parse_typed_argument(tc, tz, param.get_type(),
                             not param.is_read_only());
    }

    // from the '(' on, 'what' names the callee; a method receiver is already
    // in 'args_'; a call that deduces its type arguments, 'deduction', makes
    // its callee after the arguments
    auto parse_arguments(parse_toc& tc, tokenizer& tz,
                         const std::string_view what,
                         std::optional<generic_call> deduction) -> void {

        // a callee whose body is not parsed is reported before a missing '('
        if (not deduction) {
            take_callee(tc);
        }

        read_open_paren(tz, what);

        // counted without a receiver
        const size_t arg_count{
            deduction ? deduction->param_count()
                      : callee().params().size() - first_argument_index(),
        };

        args_.reserve(first_argument_index() + arg_count);

        for (size_t i{}; i < arg_count; ++i) {
            const std::string_view param_name{
                deduction
                    ? std::string_view{deduction->param(i).name_tk.text()}
                    : callee().params().at(first_argument_index() + i).name(),
            };

            // otherwise the missing argument is reported as a parse error of
            // the parameter's type
            // e.g. 'f()' of 'func f(x)'
            if (tz.peek_char_after_whitespace() == ')') {
                throw compile_error{tz,
                                    missing_argument_text(i + 1, param_name)};
            }

            if (i != 0) {
                read_argument_delimiter(tz, i, param_name);
            }

            if (deduction) {
                parse_deduced_argument(tc, tz, i, *deduction);
            } else {
                parse_argument(tc, tz, i);
            }
        }

        assert_no_surplus_argument(
            tz, deduction ? deduction->generic_name() : callee().name(),
            arg_count);

        // e.g. 'f(a, b' lacks it
        close_paren_tk_ = tz.expect_char_token(')', missing_close_paren_text);

        if (deduction) {
            func_ = &deduction->instantiate(tc);

            // note: an argument parsed without a type is not in 'args_', its
            //       parameter has a type parameter not deduced or a type the
            //       instance rejected, both thrown above

            assert(args_.size() == callee().params().size());

            take_callee(tc);
        }

        assert_result_not_accessed(tz);

        check_arguments(tc);
    }

    // e.g. the 'bs' of 'f(bs)' for 'gs bool[]', a path as the array of a
    // built-in, not a value of the element type, which for a 'bool' is a
    // condition that rejects a whole array
    auto parse_array_argument(parse_toc& tc, tokenizer& tz,
                              const std::string_view param_name) -> void {

        stmt_identifier array{parse_array_param_argument(tc, tz, param_name)};

        args_.push_back(path_argument(std::move(array)));
    }

    // the argument at 'arg_index', counted without a receiver, of a call that
    // deduces its type arguments, at the type 'deduction' gives its parameter
    auto parse_deduced_argument(parse_toc& tc, tokenizer& tz,
                                const size_t arg_index, generic_call& deduction)
        -> void {

        const generic_signature_param& param{deduction.param(arg_index)};

        if (param.is_array) {
            stmt_identifier array{
                parse_array_param_argument(tc, tz, param.name_tk.text()),
            };

            const ident_info info{make_ident_info(tc, array)};

            deduction.deduce_from_array(arg_index, info.type_ref());

            args_.push_back(path_argument(std::move(array)));

            return;
        }

        const generic_call::param_typing typing{
            deduction.deduce_param_type(tc, tz, arg_index),
        };

        // e.g. the '1' of 'f(1, 2)' for 'func f<T type>(a T, b T)', 'T' is
        // not deduced, the instance reports it after the arguments
        if (typing.tp == nullptr) {
            deduction.parse_untyped_argument(tc, tz);
            return;
        }

        // a literal that deduced the type keeps its written type
        parse_typed_argument(tc, tz, *typing.tp,
                             param.is_mut or typing.is_deducing);
    }

    // e.g. 'b + 1' of 'f(a, b + 1)'; a literal takes the type of its
    // parameter unless 'is_written_type', e.g. of a 'mut' argument, which
    // names its type, so 'f(pt{1, 2})' is rejected as not a variable rather
    // than for the type it writes
    auto parse_typed_argument(parse_toc& tc, tokenizer& tz,
                              const type& param_type,
                              const bool is_written_type) -> void {

        args_.emplace_back(tc, tz, param_type,
                           is_written_type ? literal_typing::written
                                           : literal_typing::from_destination);
    }

    // e.g. the ',' of 'f(a, b)', before the argument at 'arg_index'
    auto read_argument_delimiter(tokenizer& tz, const size_t arg_index,
                                 const std::string_view param_name) -> void {

        const std::string message{
            missing_delimiter_text(arg_index + 1, param_name),
        };

        const token delimiter_tk{tz.expect_char_token(',', message)};

        tz.assert_no_trailing_delimiter(delimiter_tk, ')', "a call");

        arg_delims_tk_.emplace_back(delimiter_tk);
    }

    // the '(' after the callee, 'what' names the callee
    auto read_open_paren(tokenizer& tz, const std::string_view what) -> void {
        const std::optional<token> paren_tk{tz.accept_char_token('(')};

        // at the name, the next token can be on a later line
        if (not paren_tk) {
            throw compile_error{callee_name_token(),
                                std::format("expected '(' after {}", what)};
        }

        open_paren_tk_ = *paren_tk;
    }

    // what the callee reaches of the caller is the caller's use too, see
    // 'visit_callee_effects'; the result passed to a 'mut' parameter is
    // recorded for 'call_site::has_result_temporary'
    auto record_uses_of_call(
        parse_toc& tc, const std::span<const std::optional<place>> places) const
        -> void {

        // note: a call outside a function was rejected ('assert_call_in_func')
        assert(tc.scopes().is_in_func());

        visit_callee_effects(
            tc, places, [&](const call_effect& effect) -> void {
                tc.record_use(effect.storage, effect.is_write ? use_kind::write
                                                              : use_kind::read);
            });

        for (const auto [passed, param] :
             std::views::zip(places, callee().params())) {

            // note: a 'mut' argument needs storage, the result of an inlined
            //       call may be bound to a register

            if (passed and not param.is_read_only() and
                passed->ident->names_result()) {

                tc.record_result_passed_as_mut();
            }
        }
    }

    // the name is read, a generic function has its type arguments before the
    // '(', e.g. 'make<i8>(2)', and the callee is the instance they name; an
    // unknown callee is an error here; without them, e.g. 'same(s, t)', the
    // call deduces them from the arguments, the callee is made after them
    // and the deduction is returned
    [[nodiscard]] auto resolve_callee(parse_toc& tc, tokenizer& tz,
                                      const std::string_view name,
                                      const type* const expected_type)
        -> std::optional<generic_call> {

        if (not tc.generics().has_func(name)) {
            func_ = &tc.get_func_or_throw(tok(), name);
            return std::nullopt;
        }

        // e.g. not the '<=' of 'p.get <= 3', which the '(' expected reports
        if (not tz.is_type_args_next()) {
            return generic_call{tc, tok(), call_begin_token(), name,
                                expected_type};
        }

        generic_call::written instance{
            generic_call::written_instance(tc, tz, tok(), call_begin_token(),
                                           name),
        };

        generic_tks_ = std::move(instance.generic_tks);

        func_ = instance.func;

        return std::nullopt;
    }

    // e.g. 'f', 'lst.add' or 'point.at'
    auto source_callee_to(std::ostream& os) const -> void {
        if (constructor_) {
            statement::source_to(os);
            constructor_->dot_tk.source_to(os);
            constructor_->name_tk.source_to(os);
            return;
        }

        if (not is_method()) {
            statement::source_to(os);
            source_generic_to(os);
            return;
        }

        get_unary_ops().source_to(os);
        args_.front().source_to(os);
        token::source_to(os, method_dot_tk_);
        tok().source_to(os);
        source_generic_to(os);
    }

    auto source_generic_to(std::ostream& os) const -> void {
        for (const token& t : generic_tks_) {
            t.source_to(os);
        }
    }

    // the callee is known: it is rejected unless its body is parsed, the
    // call takes its result type
    auto take_callee(const toc& tc) -> void {
        assert_callee_body_parsed(tc);
        set_type(callee().result_type());
    }

    // 'what' names the argument at 'index', 'hint' says how to make it
    // writable
    [[noreturn]] auto throw_not_writable(const size_t index,
                                         const std::string_view what,
                                         const std::string_view hint) const
        -> void {

        const expr_any& arg{args_.at(index)};

        if (is_method() and index == 0) {
            throw compile_error{
                arg.tok(),
                std::format("{} cannot be the receiver of 'mut' method {}{}",
                            what, in_quotes(callee().name()), hint)};
        }

        throw compile_error{
            arg.tok(), std::format("{} cannot be passed to a 'mut' parameter{}",
                                   what, hint)};
    }

    // the globals the callee uses and what its body reaches of each argument
    // through its parameter ('visit_effects_of')
    auto
    visit_callee_effects(const toc& tc,
                         const std::span<const std::optional<place>> places,
                         const call_effect_visitor visitor) const -> void {

        const body_uses& callee_uses{callee().uses()};

        for (const body_uses::global_use& u : callee_uses.globals()) {
            visitor({
                .call_tk{tok()},
                .name{u.storage.root.name},
                .storage{u.storage},
                .is_write{u.is_written},
            });
        }

        for (size_t i{}; i < places.size(); ++i) {
            const std::optional<place>& passed{places.at(i)};

            // a value or a constant is passed as a copy
            if (not passed) {
                continue;
            }

            const stmt_identifier& ident{*passed->ident};
            const storage_path target{place_storage(tc, *passed)};
            const std::string name{ident.path_text()};

            visit_effects_of(tc, i, name, target, visitor);
        }
    }

    // what the body reaches of 'target', the argument of the parameter at
    // 'param_index' or the result when 'param_index' is none, by its record;
    // a call of the function it is in, whose record the parse is still
    // making, reaches it whole, written unless the parameter is read-only
    // note: only a function that calls itself has an incomplete record
    //       ('assert_callee_body_parsed')
    auto visit_effects_of(const toc& tc,
                          const std::optional<size_t> param_index,
                          const std::string_view name,
                          const storage_path& target,
                          const call_effect_visitor visitor) const -> void {

        if (is_call_in_own_body(tc)) {
            visitor({
                .call_tk{tok()},
                .name{name},
                .storage{target},
                .is_write{
                    not param_index or
                        not callee().params().at(*param_index).is_read_only(),
                },
            });

            return;
        }

        for (const body_uses::binding_use& u : callee().uses().bindings()) {
            if (u.param_index != param_index) {
                continue;
            }

            visitor({
                .call_tk{tok()},
                .name{name},
                .storage{target.extended_by(u.path)},
                .is_write{u.is_written},
            });
        }
    }

    //
    // statics
    //

    [[nodiscard]] static auto is_widened_integer(const type& result_type,
                                                 const type& dst_type) -> bool {

        return result_type.is_integer() and dst_type.is_integer() and
               result_type.is_narrower_than(dst_type);
    }

    // the storage of the variable an argument names
    [[nodiscard]] static auto place_storage(const toc& tc, const place& passed)
        -> storage_path {

        std::optional<storage_path> target{passed.ident->storage(tc)};

        // note: a variable has storage
        assert(target);

        return std::move(*target);
    }

    // the '.' and the name after a type, e.g. '.at' of 'point.at(1, 2)'
    [[nodiscard]] static auto read_constructor_tokens(tokenizer& tz)
        -> constructor_tokens {

        // note: the parse saw the '.' after the type
        const token dot_tk{tz.seen_char_token('.')};

        return {
            .dot_tk{dot_tk},
            .name_tk{tz.next_token()},
        };
    }

    [[noreturn]] static auto
    throw_param_type_mismatch(const expr_any& arg,
                              const stmt_def_func_param& param,
                              const type& arg_type) -> void {

        const type& param_type{param.get_type()};

        // e.g. an 'i64' or an 'i8' variable for an 'i32' parameter, a
        // converted value is passed like 'a + 1'
        const bool is_convertible{
            param.is_value() and param_type.is_integer() and
                arg_type.is_integer(),
        };

        const std::string hint{
            is_convertible ? std::format(", use '{}(...)'", param_type.name())
                           : "",
        };

        throw compile_error{
            arg.tok(),
            std::format("expected type {} for parameter {}, got {}{}",
                        in_quotes(param_type.name()), in_quotes(param.name()),
                        in_quotes(arg_type.name()), hint)};
    }

    // the type as written, with the type it is bound to when that differs,
    // e.g. 'T (point)'
    [[nodiscard]] static auto type_description(const parse_toc& tc,
                                               const token& type_tk)
        -> std::string {

        const std::string_view bound{tc.get_type_or_throw(type_tk).name()};

        if (bound == type_tk.text()) {
            return std::string{bound};
        }

        return std::format("{} ({})", type_tk.text(), bound);
    }
};
