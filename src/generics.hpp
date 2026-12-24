#pragma once

#include <algorithm>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <format>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <variant>
#include <vector>

#include "compile_error.hpp"
#include "lut.hpp"
#include "token.hpp"
#include "tokenizer.hpp"
#include "type.hpp"

//
// generics: a generic definition is kept as text with its parameters, an
// instance is that text parsed again in a 'parse_toc::generic_scope' where each
// parameter names its argument, see 'generic_reparse'; the instantiators
// are 'type_instantiator' ('stmt_def_type.hpp') and 'func_instantiator'
// ('stmt_def_func.hpp'), the type arguments of a call are read or deduced by
// 'generic_call' ('stmt_call.hpp'), README 2.11
//
// e.g. 'type list<T type, capacity> {...}' is a 'generic_type_info', the alias
// 'type str = list<i8, 8>' makes the 'generic_type_instance' 'list<i8, 8>'
// with the 'generic_arg's 'T' 'i8' and 'capacity' 8, it parses the fields of
// 'list' again as those of 'str'
//
// e.g. 'func list.add(x)' is a 'generic_func_info' kept as a method of
// 'list', every instance of 'list' parses it again as its own method, e.g.
// 'str.add'
//
// e.g. 'func f<T type>(x T)' is a 'generic_func_info', a call 'f<i8>(x)' or
// 'f(x)' parses it again as 'f<i8>'
//
// an error in the text of an instance gets the 'generic_trace' that led to it
//

// a parameter of a generic definition, e.g. 'T type' is a type and 'capacity'
// is a constant
struct generic_param {
    token name_tk;
    bool is_type{};

    //
    // statics
    //

    // e.g. '<T type, capacity>', the '<' is next
    [[nodiscard]] static auto read(tokenizer& tz)
        -> std::vector<generic_param> {

        std::ignore = tz.seen_char_token('<');

        std::vector<generic_param> params;

        bool is_last{};

        while (not is_last) {
            params.push_back(read_param(tz, params));
            is_last = ends_params(tz, params.back());
        }

        return params;
    }

  private:
    //
    // statics
    //

    // the '>' ends the parameters, a ',' goes on with the next, e.g. the ','
    // after 'T type' of '<T type, capacity>'
    [[nodiscard]] static auto ends_params(tokenizer& tz,
                                          const generic_param& param) -> bool {

        if (tz.accept_char_token('>')) {
            return true;
        }

        const token delimiter_tk{
            tz.expect_char_token(',',
                                 std::format("expected ',' or '>' after "
                                             "generic parameter {}",
                                             in_quotes(param.name_tk.text()))),
        };

        tz.assert_no_trailing_delimiter(delimiter_tk, '>',
                                        "generic parameters");

        return false;
    }

    // e.g. 'T type' or 'capacity', a name is declared once
    [[nodiscard]] static auto
    read_param(tokenizer& tz, const std::span<const generic_param> declared)
        -> generic_param {

        const token name_tk{tz.next_token()};

        if (not name_tk.is_word()) {
            throw compile_error{name_tk,
                                "expected a name for the generic parameter"};
        }

        for (const generic_param& param : declared) {
            if (param.name_tk.text() == name_tk.text()) {
                throw compile_error{
                    name_tk, std::format("generic parameter {} is declared "
                                         "twice",
                                         in_quotes(name_tk.text()))};
            }
        }

        return {
            .name_tk{name_tk},
            .is_type{reads_type_kind(tz, name_tk)},
        };
    }

    // 'type' after the name makes the parameter a type, none makes it a
    // constant, e.g. 'T type' and 'capacity' of '<T type, capacity>'
    [[nodiscard]] static auto reads_type_kind(tokenizer& tz,
                                              const token& name_tk) -> bool {

        const char next{tz.peek_char_after_whitespace()};

        if (next == ',' or next == '>') {
            return false;
        }

        const token kind_tk{tz.next_token()};

        if (not kind_tk.is_text("type")) {
            throw compile_error{
                kind_tk,
                std::format("expected 'type', ',' or '>' after generic "
                            "parameter {}",
                            in_quotes(name_tk.text()))};
        }

        return true;
    }
};

// the tokens of '<127, name>' of 'text<127, name>' as written
struct generic_arg_tokens {
    std::vector<token> arg_tks;
    // the '<', the arguments, the delimiters and the '>' in source order
    std::vector<token> list_tks;

    //
    // statics
    //

    // 'open_tk' is the '<' that has been read; a generic type takes
    // constants, a generic function only types
    [[nodiscard]] static auto read(tokenizer& tz, const token& open_tk,
                                   const bool takes_constants)
        -> generic_arg_tokens {

        generic_arg_tokens args{};
        args.list_tks.emplace_back(open_tk);

        while (true) {
            const token arg_tk{read_arg(tz, takes_constants)};

            args.arg_tks.emplace_back(arg_tk);
            args.list_tks.emplace_back(arg_tk);

            const std::optional<token> close_tk{tz.accept_char_token('>')};

            if (close_tk) {
                args.list_tks.emplace_back(*close_tk);
                return args;
            }

            assert_arg_ends(tz, arg_tk, takes_constants);

            const token delim_tk{
                tz.expect_char_token(
                    ',', std::format("expected ',' or '>' after generic "
                                     "argument {}",
                                     in_quotes(arg_tk.text()))),
            };

            tz.assert_no_trailing_delimiter(delim_tk, '>', "generic arguments");

            args.list_tks.emplace_back(delim_tk);
        }
    }

  private:
    //
    // statics
    //

    // an argument not followed by '>' is not followed by an array or the
    // arguments of a generic; 'read' expects the ','
    static auto assert_arg_ends(tokenizer& tz, const token& arg_tk,
                                const bool takes_constants) -> void {

        // e.g. the '[' of 'f<i32[]>(a)', 'a T[]' takes an array of 'T'
        if (const std::optional<token> bracket_tk{
                tz.accept_char_token('['),
            }) {

            // e.g. the '[' of 'buf<4[2]>', a field 'x T[n]' makes one
            if (takes_constants) {
                throw compile_error{*bracket_tk,
                                    "a generic argument is one name or "
                                    "constant, not an array"};
            }

            throw compile_error{*bracket_tk,
                                "a type argument is a type name, not an "
                                "array, an array parameter is written "
                                "'a T[]'"};
        }

        // e.g. the inner 'list' of 'box<list<i8>>', as for a field type;
        // the '<<' of 'list<i8, 1 << 4>' is an operator
        if (tz.is_type_args_next()) {
            const std::string instance{
                std::format("{}<...>", arg_tk.text()),
            };

            throw compile_error{arg_tk,
                                std::format("{} is not a generic argument, {}",
                                            in_quotes(instance),
                                            instance_hint(arg_tk.text()))};
        }
    }

    // an argument is one token
    [[nodiscard]] static auto read_arg(tokenizer& tz,
                                       const bool takes_constants) -> token {

        const token arg_tk{tz.next_token()};

        // e.g. the '-' of 'b<-3>'
        if (arg_tk.is_none() and takes_constants and
            tz.peek_char_after_whitespace() == '-') {

            throw compile_error{tz, "expected a generic argument, name a "
                                    "negative constant with 'let'"};
        }

        if (arg_tk.is_none()) {
            throw compile_error{tz, "expected a generic argument"};
        }

        return arg_tk;
    }
};

// what a parameter is in one instance, a type or a constant, e.g. 'T' is 'i8'
// and 'capacity' is 8 in 'list<i8, 8>'
struct generic_arg {
    // e.g. 'T' of 'type list<T type, capacity>'
    token param_tk;
    // the type, or the value of a constant
    std::variant<const type*, int64_t> value;

    [[nodiscard]] auto constant() const -> int64_t {
        return std::get<int64_t>(value);
    }

    [[nodiscard]] auto is_type() const -> bool {
        return std::holds_alternative<const type*>(value);
    }

    [[nodiscard]] auto type_ref() const -> const type& {
        return *std::get<const type*>(value);
    }
};

// the spelling of an instance, e.g. 'list<i8, 8>' in the errors of a type
// instance, which is a type named by its alias, and 'tokenizer.to<name>', the
// name of a function instance
[[nodiscard]] inline auto
generic_instance_text(const std::string_view generic_name,
                      const std::span<const generic_arg> args) -> std::string {

    std::string text{std::format("{}<", generic_name)};

    for (const generic_arg& arg : args) {
        if (text.back() != '<') {
            text += ", ";
        }

        text += arg.is_type() ? std::string{arg.type_ref().name()}
                              : std::format("{}", arg.constant());
    }

    text += '>';

    return text;
}

// the order of the top-level definitions: a generic body sees, like a plain
// body, only what is defined before its generic, so while an instance is
// parsed the globals, types, functions and generics defined after it are
// hidden; the built-ins come before every definition, and a method, a
// constructor and an instance have no place in the order: they are reached
// through their type or their generic, e.g. the methods of a type argument
class definition_order final {
    // the definition being parsed, 0 before the first
    size_t current_{};
    // set while an instance is parsed, the last definition it sees
    std::optional<size_t> visible_until_;

  public:
    // an instance parse sees the definitions up to 'last'
    class instance_scope final {
        definition_order& order_;
        std::optional<size_t> saved_;

      public:
        instance_scope(definition_order& order, const size_t last)
            : order_{order}, saved_{order.visible_until_} {

            order_.visible_until_ = last;
        }

        instance_scope(const instance_scope&) = delete;
        instance_scope(instance_scope&&) = delete;
        auto operator=(const instance_scope&) -> instance_scope& = delete;
        auto operator=(instance_scope&&) -> instance_scope& = delete;

        ~instance_scope() { order_.visible_until_ = saved_; }
    };

    auto begin_definition() -> void { ++current_; }

    [[nodiscard]] auto current() const -> size_t { return current_; }

    // what definition 'definition' made is seen where the name is used
    // note: outside an instance parse a later definition is not made yet
    [[nodiscard]] auto is_visible(const size_t definition) const -> bool {
        return not visible_until_ or definition <= *visible_until_;
    }
};

// the instances of generic definitions that led to an error in generic code,
// innermost first, e.g. 'list<i8, 8>' at the 'list' of 'type text<size> =
// list<i8, size>', then 'type str = text<8>' at 'str'
class generic_trace final {
    std::vector<compile_error::call_frame> frames_;

  public:
    // 'text' names what was made at 'src_loc_tk', e.g. 'make<i8>' at a call
    // or 'type str = text<8>' at an alias
    generic_trace(const token& src_loc_tk, std::string text)
        : frames_{
              compile_error::call_frame::at(src_loc_tk, std::move(text),
                                            "instantiated by"),
          } {}

    // the frames that 'e' does not have yet, e.g. a method that calls
    // another of its receiver adds the trace of the receiver once
    auto add_to(compile_error& e) const -> void {
        for (const compile_error::call_frame& frame : frames_) {
            const bool is_known{
                std::ranges::any_of(
                    e.call_frames,
                    [&frame](const compile_error::call_frame& known) -> bool {
                        return compile_error::call_frame::is_same(known, frame);
                    }),
            };

            if (not is_known) {
                e.call_frames.push_back(frame);
            }
        }
    }

    // this instance made inside the instances of 'outer'
    [[nodiscard]] auto inside(const generic_trace& outer) const
        -> generic_trace {

        generic_trace trace{*this};
        trace.frames_.append_range(outer.frames_);
        return trace;
    }
};

// a type with parameters, e.g. 'type list<T type, capacity> {...}'. an alias
// 'type str = list<i8, 8>' parses the fields again from 'fields_tk' with the
// parameters naming the arguments
struct generic_type_info {
    // e.g. 'list'
    token src_loc_tk;
    std::vector<generic_param> params;
    // where the fields begin, before their '{', none for a type with a base,
    // whose fields are those of its base
    std::optional<token> fields_tk;
    // e.g. 'list' of 'type text<size> = list<i8, size>', none when
    // the fields follow the parameters
    std::optional<token> base_tk;
    // e.g. 'i8' and 'size' of 'list<i8, size>'
    std::vector<token> base_arg_tks;
    // its place in 'definition_order', also the last definition its fields
    // and the arguments of its base see
    size_t definition{};
};

// the instance of a generic type that an alias names, or a base of it, e.g.
// 'type str = text<8>' makes 'text<8>' and its base 'list<i8, 8>', both are
// the type 'str'
struct generic_type_instance {
    // e.g. 'text'
    std::string generic_name;
    // e.g. the type 'str'
    const type* type_ptr{};
    // e.g. 'size' is 8
    std::vector<generic_arg> args;
    // e.g. 'list<i8, 8>' then 'type str = text<8>' for the base 'list', the
    // alias last
    generic_trace trace;
};

// the result 'name [type]' of a function as written after the parameters,
// e.g. 'res i8', read by 'read_func_result' ('stmt_def_func.hpp'); the type is
// the node's ('stmt_def_func::result_type'), resolved by each instance of a
// generic definition
struct func_result {
    // e.g. 'res', or 'self' of a constructor
    token name_tk;
    // none for the default type
    std::optional<token> type_tk;

    // e.g. 'func point.at(x, y) self'
    [[nodiscard]] auto is_self() const -> bool {
        return name_tk.is_text(reserved_names::self);
    }
};

// a parameter of a generic function as written, e.g. 'x' of type 'U' in
// '(x U)'
struct generic_signature_param {
    token name_tk;
    // the type as written, of an array its element type; empty for the
    // default type
    std::string type_name;
    bool is_array{};
    bool is_mut{};
};

// what a generic function or a method of a generic type declares, read once
// at its definition, e.g. '<U type>(x U) res U' of 'func box.f<U type>(x U)
// res U'; the types are resolved by each instance
struct generic_signature {
    // its own, all types, e.g. 'U', not the parameters of the generic type
    // 'box'
    std::vector<generic_param> type_params;
    std::vector<generic_signature_param> params;
    // none without a result
    std::optional<func_result> result;

    // the type parameter that the argument of the parameter at 'index' tells
    // a call without type arguments: the parameter is the first declared with
    // exactly that type or with arrays of it, e.g. 's T' in 'func
    // text.append<T type>(s T)' or 'a T[]' in 'func sum<T type>(a T[])'; none
    // for another parameter
    [[nodiscard]] auto deduced_type_param(const size_t index) const
        -> std::optional<size_t> {

        const std::string_view name{params.at(index).type_name};

        for (size_t i{}; i < index; ++i) {
            if (params.at(i).type_name == name) {
                return std::nullopt;
            }
        }

        return type_param_index(name);
    }

    // the result 'self' builds an instance of the receiver type
    [[nodiscard]] auto is_constructor() const -> bool {
        return result and result->is_self();
    }

    // the result is declared with exactly the type 'type_param', e.g. 'res T',
    // the destination of a call tells it
    [[nodiscard]] auto is_result_type(const std::string_view type_param) const
        -> bool {

        return result and result->type_tk and
               result->type_tk->is_text(type_param);
    }

    // the index of the type parameter named 'name', none when no type
    // parameter has that name
    [[nodiscard]] auto type_param_index(const std::string_view name) const
        -> std::optional<size_t> {

        for (size_t i{}; i < type_params.size(); ++i) {
            if (type_params.at(i).name_tk.is_text(name)) {
                return i;
            }
        }

        return std::nullopt;
    }
};

// a function with type parameters, e.g. 'func tokenizer.to<T type>()'. every
// distinct list of type arguments is the definition parsed again from
// 'start_tk' as an instance. a method of a generic type, e.g. 'func
// text.print()', is kept the same way, every instance of the type parses it
// again as its own method; one with type parameters of its own is one generic
// function per instance of the type
struct generic_func_info {
    // the name, or the receiver of a method, e.g. 'max', 'tokenizer' of
    // 'tokenizer.to' or the generic type 'text' of 'text.print'
    token src_loc_tk;
    // e.g. 'func'
    token func_tk;
    // where the definition continues after 'func', e.g. at 'tokenizer'
    token start_tk;
    // the name in the report, a method is one generic function for all the
    // instances of its type, e.g. 'text.append' for 'str.append' and
    // 'name.append'
    std::string report_name;
    // e.g. '<T type>()'
    generic_signature signature{};
    // the instance of the generic type of a method, e.g. 'text<8>' for
    // 'str.append'; none for a method of a plain type, e.g. 'tokenizer.to'
    std::optional<generic_type_instance> receiver;
    // its place in 'definition_order', also the last definition its body sees
    size_t definition{};
    // the name after the '.' of a method, e.g. 'append' of 'text.append'
    std::optional<token> method_tk;

    // e.g. 'text.append', empty unless a method of a generic type, see
    // 'func_instance::generic_method'
    [[nodiscard]] auto generic_method() const -> std::string_view {
        if (not receiver) {
            return {};
        }

        return report_name;
    }

    // reached through its type wherever it is defined
    [[nodiscard]] auto is_type_member() const -> bool {
        return method_tk.has_value();
    }
};

// what a function made from a generic definition keeps of it
// e.g. 'tokenizer.to<name>' of 'func tokenizer.to<T type>()'
// e.g. 'str.print' of 'func text.print()' with 'size' 8 for 'text<8>'
struct func_instance {
    // e.g. 'tokenizer.to<name>' or 'str.print'
    std::string name;
    // e.g. 'text.print' for 'str.print', empty unless a method of a generic
    // type, e.g. for 'tokenizer.to<name>'
    std::string generic_method;
    // the instance of the generic type of a method, e.g. 'text<8>' for
    // 'str.print', its constants are in the scope of the body
    std::optional<generic_type_instance> receiver;
    // the call that made a generic function, e.g. 'make<i8>', none for a
    // method made with its type instance, one without type parameters
    std::optional<generic_trace> call_trace;

    // what made the type of the receiver, once ('generic_trace::add_to')
    auto add_receiver_trace_to(compile_error& e) const -> void {
        if (receiver) {
            receiver->trace.add_to(e);
        }
    }

    // what made the instance: the call, then what made the type of the
    // receiver, e.g. the alias 'type str = text<8>'
    auto add_trace_to(compile_error& e) const -> void {
        if (call_trace) {
            call_trace->add_to(e);
        }

        add_receiver_trace_to(e);
    }
};

// the generic functions and types of the program, kept as text, the methods
// of the generic types and the instances of the types; an instance of a
// function is a function of 'function_table'
class generic_registry final {
    // a generic function that a call can instantiate
    struct instantiable_func {
        // see 'generic_func_info::report_name'
        std::string report_name;
        bool is_instantiated{};
    };

    lut<generic_func_info> funcs_;
    lut<generic_type_info> types_;
    // the methods of the generic types, see 'add_method'
    std::vector<generic_func_info> methods_;
    std::vector<generic_type_instance> type_instances_;
    // by report name, in the order of definition, see
    // 'uninstantiated_func_names'
    lut<instantiable_func> instantiable_funcs_;

    std::reference_wrapper<const definition_order> order_;

  public:
    explicit generic_registry(const definition_order& order) : order_{order} {}

    // note: a function or a method of a plain type is added at its
    //       definition, a method of a generic type when its type instance and
    //       its definition both exist, so 'add_method' lists it at its
    //       definition

    // e.g. 'make', or 'str.append' for the method 'text.append' of the
    // instance 'str', whose report name is 'text.append'
    auto add_func(std::string name, generic_func_info info) -> void {
        if (not info.receiver) {
            add_instantiable(info.report_name);
        }

        funcs_.put(std::move(name), std::move(info));
    }

    // e.g. 'text.print' of 'func text.print()', for no instance of 'text' yet
    auto add_method(const generic_func_info& info) -> void {
        assert(not info.receiver);

        if (not info.signature.type_params.empty()) {
            add_instantiable(info.report_name);
        }

        methods_.push_back(info);
    }

    // under the name of its 'src_loc_tk'
    auto add_type(generic_type_info info) -> void {
        std::string name{info.src_loc_tk.text()};
        types_.put(std::move(name), std::move(info));
    }

    auto add_type_instance(generic_type_instance instance) -> void {
        type_instances_.emplace_back(std::move(instance));
    }

    // also a generic that the current instance parse does not see, for the
    // checks of a name defined twice
    [[nodiscard]] auto exists_func(const std::string_view name) const -> bool {
        return funcs_.has(name);
    }

    [[nodiscard]] auto exists_type(const std::string_view name) const -> bool {
        return types_.has(name);
    }

    [[nodiscard]] auto get_func(const std::string_view name) const
        -> const generic_func_info& {

        return funcs_.get_const_ref(name);
    }

    [[nodiscard]] auto get_type(const std::string_view name) const
        -> const generic_type_info& {

        return types_.get_const_ref(name);
    }

    // a generic the current instance parse sees, see 'definition_order'
    [[nodiscard]] auto has_func(const std::string_view name) const -> bool {
        const generic_func_info* const info{funcs_.find(name)};

        return info != nullptr and (info->is_type_member() or
                                    order_.get().is_visible(info->definition));
    }

    [[nodiscard]] auto has_type(const std::string_view name) const -> bool {
        const generic_type_info* const info{types_.find(name)};
        return info != nullptr and order_.get().is_visible(info->definition);
    }

    // the methods of all the instances of a generic type count as one, see
    // 'generic_func_info::report_name'
    auto mark_func_instantiated(const std::string_view name) -> void {
        const std::string_view report_name{
            funcs_.get_const_ref(name).report_name,
        };

        instantiable_funcs_.get_ref(report_name).is_instantiated = true;
    }

    // in the order they are defined
    [[nodiscard]] auto methods() const
        -> const std::vector<generic_func_info>& {

        return methods_;
    }

    // in the order the aliases are defined, each alias then its bases
    [[nodiscard]] auto type_instances() const
        -> const std::vector<generic_type_instance>& {

        return type_instances_;
    }

    // the names of the generic functions without an instance, in the order of
    // definition; a method of a generic type with type parameters of its own
    // is one, also without an instance of its type, e.g. 'box.f' of 'func
    // box.f<U type>()'
    [[nodiscard]] auto uninstantiated_func_names() const
        -> std::vector<std::string> {

        std::vector<std::string> names;

        for (const instantiable_func& func : instantiable_funcs_.values()) {
            if (not func.is_instantiated) {
                names.push_back(func.report_name);
            }
        }

        return names;
    }

  private:
    auto add_instantiable(const std::string& report_name) -> void {
        instantiable_funcs_.put(report_name, {
                                                 .report_name{report_name},
                                                 .is_instantiated{},
                                             });
    }
};
