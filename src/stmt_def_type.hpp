#pragma once

#include <cassert>
#include <format>
#include <memory>
#include <optional>
#include <ostream>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <variant>
#include <vector>

#include "generics.hpp"
#include "ident_info.hpp"
#include "machine.hpp"
#include "statement.hpp"
#include "stmt_def_func.hpp"
#include "stmt_def_type_field.hpp"
#include "toc.hpp"
#include "token.hpp"
#include "tokenizer.hpp"
#include "type.hpp"

//
// a type definition, e.g. 'type point { x, y }', is the classes below, in
// reading order:
//
//   'type_fields'            the braces, fields and delimiters of a body
//   'generic_type_use'       the generic type named after an '='
//   'stmt_def_type_generic'  a generic definition, kept as text
//   'type_instantiator'      makes the instance of a generic type
//   'stmt_def_type'          a plain type, 'type point { x, y }', or an
//                            alias, 'type str = text<8>', an instance
//   'make_stmt_def_type'     reads the name and picks the statement (last in
//                            the file, it uses the others)
//

// the braces, fields and delimiters of 'type point { x, y }'
class type_fields final {
    token open_brace_tk_;
    std::vector<stmt_def_type_field> fields_;
    std::vector<token> field_delims_tk_;
    token close_brace_tk_;

  public:
    // 'type_name_tk' names the type the fields make, 'definition_tk' the
    // definition they are read from, e.g. 'str' and 'list' of
    // 'type str = text<8>' with 'type text<size> = list<i8, size>'
    // note: the callers dispatch on the '{'
    type_fields(parse_toc& tc, tokenizer& tz, const token& type_name_tk,
                const token& definition_tk)
        : open_brace_tk_{tz.seen_char_token('{')} {

        // the index in 'fields_' of each name
        std::unordered_map<std::string_view, size_t> field_indexes;

        while (true) {
            // a field starts with its name
            // e.g. 'items point[4]'
            const token field_tk{tz.next_token()};

            // note: checked where it is read, before the errors of later fields
            const auto [existing, is_new]{
                field_indexes.try_emplace(field_tk.text(), fields_.size()),
            };

            if (not is_new) {
                const stmt_def_type_field& first{fields_.at(existing->second)};

                throw_already_defined(field_tk, "field", field_tk.text(),
                                      tc.where(first.tok()));
            }

            fields_.emplace_back(tc, field_tk, tz, type_name_tk);

            if (accept_close_brace(tz)) {
                break;
            }

            const token delimiter_tk{
                tz.expect_char_token(
                    ',', std::format("expected ',' followed by another field "
                                     "in type {}",
                                     in_quotes(definition_tk.text()))),
            };

            field_delims_tk_.emplace_back(delimiter_tk);

            // a trailing ',' lets each field end its line the same way
            // e.g. 'type point { x, y, }'
            if (accept_close_brace(tz)) {
                break;
            }
        }
    }

    auto add_to(type& tp) const -> void {
        // note: the constructor checked the names

        for (const stmt_def_type_field& fld : fields_) {
            tp.add_field(fld.tok(), fld.name(), fld.get_type(), fld.shape());
        }
    }

    auto source_to(std::ostream& os) const -> void {
        open_brace_tk_.source_to(os);

        // note: a type has at least one field
        assert(not fields_.empty());

        statement::source_delimited_to(os, fields_, field_delims_tk_);

        close_brace_tk_.source_to(os);
    }

  private:
    // e.g. the '}' of 'type point { x, y }', kept for 'source_to'
    [[nodiscard]] auto accept_close_brace(tokenizer& tz) -> bool {
        const std::optional<token> close_brace_tk{tz.accept_char_token('}')};

        if (not close_brace_tk) {
            return false;
        }

        close_brace_tk_ = *close_brace_tk;

        return true;
    }
};

// the generic type a definition names after its '=', e.g. '= list<i8, size>'
// of 'type text<size> = list<i8, size>' or '= text<8>' of 'type str =
// text<8>'
struct generic_type_use {
    token equals_tk;
    token name_tk;
    generic_arg_tokens args{};

    auto source_to(std::ostream& os) const -> void {
        equals_tk.source_to(os);
        name_tk.source_to(os);

        for (const token& t : args.list_tks) {
            t.source_to(os);
        }
    }

    //
    // statics
    //

    // 'user' names the definition that uses the generic type, for the error
    // when it is not defined yet
    // note: the callers dispatch on the '='
    [[nodiscard]] static auto parse(const parse_toc& tc, tokenizer& tz,
                                    const std::string_view user)
        -> generic_type_use {

        const token equals_tk{tz.seen_char_token('=')};
        const token name_tk{tz.next_token()};

        // note: a keyword names no generic type, e.g. the 'func' of the next
        //       definition after 'type str ='

        if (not name_tk.is_word() or
            reserved_names::is_keyword(name_tk.text())) {

            throw compile_error{name_tk, "expected a generic type after '='"};
        }

        assert_generic_type(tc, tz, name_tk, user);

        generic_arg_tokens args{read_generic_args(tz, name_tk)};

        const generic_type_info& generic{
            tc.generics().get_type(name_tk.text()),
        };

        assert_arg_count(name_tk, generic, args.arg_tks);

        return {
            .equals_tk{equals_tk},
            .name_tk{name_tk},
            .args{std::move(args)},
        };
    }

  private:
    //
    // statics
    //

    // a generic type is given one argument for each of its parameters
    static auto assert_arg_count(const token& generic_tk,
                                 const generic_type_info& generic,
                                 const std::span<const token> arg_tks) -> void {

        if (arg_tks.size() == generic.params.size()) {
            return;
        }

        throw compile_error{
            generic_tk, std::format("generic type {} takes {}, got {}",
                                    in_quotes(generic_tk.text()),
                                    counted(generic.params.size(), "argument"),
                                    arg_tks.size())};
    }

    // e.g. 'text' of 'type str = text<8>', 'user' as in 'parse'; 'tz' is
    // after 'generic_tk'
    static auto assert_generic_type(const parse_toc& tc, const tokenizer& tz,
                                    const token& generic_tk,
                                    const std::string_view user) -> void {

        if (tc.types().has(generic_tk.text())) {
            // e.g. 'type p = point', an alias of a type that is not generic
            if (tz.peek_char_after_whitespace() != '<') {
                throw compile_error{
                    generic_tk,
                    std::format(
                        "expected a generic type after '=', {} is not generic",
                        in_quotes(generic_tk.text()))};
            }

            throw_not_generic(generic_tk, "type", generic_tk.text());
        }

        if (not tc.generics().has_type(generic_tk.text())) {
            throw compile_error{
                generic_tk,
                std::format("{} is not a generic type, a generic type is "
                            "defined before {}",
                            in_quotes(generic_tk.text()), user)};
        }
    }

    // e.g. '<8>' after 'text'
    [[nodiscard]] static auto read_generic_args(tokenizer& tz,
                                                const token& generic_tk)
        -> generic_arg_tokens {

        const std::optional<token> open_tk{tz.accept_char_token('<')};

        if (not open_tk) {
            throw compile_error{
                generic_tk,
                std::format("generic type {} needs arguments, e.g. '{}<...>'",
                            in_quotes(generic_tk.text()), generic_tk.text())};
        }

        return generic_arg_tokens::parse(tz, *open_tk, true);
    }
};

// a generic type definition, kept as text for the aliases that make its
// instances ('type_instantiator'), e.g. 'type list<T type, capacity> {...}' or
// one based on another, 'type text<size> = list<i8, size>'
class stmt_def_type_generic final : public statement {
    // the text after 'type' of a generic definition, kept for 'source_to'
    std::string_view generic_text_;

  public:
    // errors in the fields are found when an alias parses them
    stmt_def_type_generic(parse_toc& tc, const token& src_loc_tk,
                          const token& name_tk, tokenizer& tz)
        : statement{src_loc_tk} {

        generic_type_info generic{
            .src_loc_tk{name_tk},
            // e.g. 'capacity' of '<capacity>'
            .params{generic_param::parse(tz)},
            .fields_tk{std::nullopt},
            .base_tk{std::nullopt},
            .base_arg_tks{},
            .definition{tc.current_definition()},
        };

        for (const generic_param& param : generic.params) {
            tc.assert_valid_unqualified_name(param.name_tk);

            tc.definitions().assert_generic_param_apart(param.name_tk, name_tk,
                                                        "generic type");
        }

        // e.g. 'type text<size> = list<i8, size>': the fields and the methods
        // are those of the base, the arguments of the base are resolved when
        // an alias names this type
        if (tz.is_lone_equals_next()) {
            generic_type_use base{
                generic_type_use::parse(tc, tz, "the type based on it"),
            };

            // a parameter hides the generic type of its name, so it cannot
            // name the base, e.g. 'l' of 'type m<l type> = l<l>'
            for (const generic_param& param : generic.params) {
                tc.definitions().assert_generic_param_apart(
                    param.name_tk, base.name_tk, "base type");
            }

            generic.base_tk = base.name_tk;
            generic.base_arg_tks = std::move(base.args.arg_tks);

            tc.add_generic_type(std::move(generic));

            // e.g. 'text<size> = list<i8, size>'
            generic_text_ = tz.text_after(tok());

            return;
        }

        // the fields follow the parameters
        if (tz.peek_char_after_whitespace() != '{') {
            throw compile_error{
                tz,
                "expected '{' or '=' after the type parameters, e.g. 'type "
                "box<n> { a i8[n] }' or 'type text<n> = list<i8, n>'",
            };
        }

        generic.fields_tk = tz.cur_position_token();

        tc.add_generic_type(std::move(generic));

        // e.g. 'text<capacity> { items i8[capacity] }'
        generic_text_ = tz.skip_braced_block_after(tok());
    }

    //
    // overridden methods
    //

    auto source_to(std::ostream& os) const -> void override {
        statement::source_to(os);
        std::print(os, "{}", generic_text_);
    }

    // only its aliases are types
    auto compile([[maybe_unused]] compile_toc& tc,
                 [[maybe_unused]] const destination& dst) const
        -> void override {}
};

// makes the type that an alias names, an instance of a generic type, e.g.
// 'type str = text<8>' is the type 'str' with the fields of 'text' for the
// arguments; with 'type text<size> = list<i8, size>' and
// 'type list<T type, capacity> { array T[capacity], len }' the steps of
// 'instantiate' are:
//
//   1. resolve the arguments of '= text<8>', 'size' of 'text' is 8
//   2. follow the bases ('base_instance'), 'text<8>' then 'list<i8, 8>'
//   3. parse the fields of 'list' as those of 'str' ('parse_root_fields')
//   4. add 'str' and make the methods of 'list<i8, 8>' and 'text<8>', see
//      'func_instantiator'
class type_instantiator final {
  public:
    //
    // statics
    //

    // 'tp' becomes the type of the alias 'alias_tk', 'type_table' keeps its
    // address
    static auto instantiate(parse_toc& tc, const token& alias_tk,
                            const generic_type_use& use, type& tp) -> void {

        const generic_type_info& generic{
            tc.generics().get_type(use.name_tk.text()),
        };

        // step 1, an error here is in the alias itself, so it gets no frame
        std::vector<generic_arg> args{
            resolve_generic_args(tc, use.name_tk.text(), generic.params,
                                 use.args.arg_tks),
        };

        // an error in the generic code names the alias, e.g. 'type str =
        // text<8>' at 'str'
        const generic_trace alias_trace{
            alias_tk,
            std::format("type {} = {}", alias_tk.text(),
                        generic_instance_text(use.name_tk.text(), args)),
        };

        // step 2, the instance then its bases
        std::vector<generic_type_instance> instances{
            {
                .generic_name{use.name_tk.text()},
                .type_ptr{&tp},
                .args{std::move(args)},
                .trace{alias_trace},
            },
        };

        try {
            while (std::optional<generic_type_instance> base{
                base_instance(tc, instances.back()),
            }) {

                instances.push_back(std::move(*base));
            }

            // step 3
            parse_root_fields(tc, instances.back(), alias_tk, tp);
        } catch (compile_error& e) {
            // the frames name the instances that led to the error, the alias
            // last
            instances.back().trace.add_to(e);
            throw;
        }

        // step 4, the methods of each generic type see the arguments of its
        // instance
        tc.add_type(alias_tk, tp);

        for (const generic_type_instance& instance : instances) {
            tc.add_generic_type_instance(instance);
        }

        func_instantiator::instantiate_methods(tc, tc.generics().methods(),
                                               instances);
    }

  private:
    //
    // statics
    //

    // the base of 'instance', its argument tokens naming the parameters of
    // 'instance', e.g. 'list<i8, 8>' for 'text<8>' with
    // 'type text<size> = list<i8, size>'; none for the root 'list'
    [[nodiscard]] static auto
    base_instance(parse_toc& tc, const generic_type_instance& instance)
        -> std::optional<generic_type_instance> {

        const generic_type_info& generic{
            tc.generics().get_type(instance.generic_name),
        };

        if (not generic.base_tk) {
            return std::nullopt;
        }

        const token& base_tk{*generic.base_tk};

        const generic_type_info& base{tc.generics().get_type(base_tk.text())};

        // the scope ends with the return, before the base binds its own
        // parameters, which may have the same names
        parse_toc::generic_scope scope{tc, generic.definition};
        scope.add_args(instance.args);

        std::vector<generic_arg> base_args{
            resolve_generic_args(tc, base_tk.text(), base.params,
                                 generic.base_arg_tks),
        };

        // an error in the base is reported with the arguments it got
        // e.g. 'list<i8, 8>' at the 'list' of 'list<i8, size>'
        // followed by the frames that lead to it, the alias last
        const generic_trace trace{
            generic_trace{
                base_tk,
                generic_instance_text(base_tk.text(), base_args),
            }
                .inside(instance.trace),
        };

        return generic_type_instance{
            .generic_name{base_tk.text()},
            .type_ptr{instance.type_ptr},
            .args{std::move(base_args)},
            .trace{trace},
        };
    }

    // the fields are those of the generic definition, parsed again with its
    // parameters naming the arguments
    // e.g. 'array T[capacity], len' of 'type list<T type, capacity> {...}'
    // with 'T' 'i8' and 'capacity' 8
    static auto parse_root_fields(parse_toc& tc,
                                  const generic_type_instance& instance,
                                  const token& alias_tk, type& tp) -> void {

        const generic_type_info& generic{
            tc.generics().get_type(instance.generic_name),
        };

        // note: only the root of the bases, a type without a base, asks
        assert(generic.fields_tk);

        // the parameters name the arguments until the return
        generic_reparse reparse{tc, generic.definition, *generic.fields_tk};
        reparse.scope().add_args(instance.args);

        // only read to fill 'tp', not printed by 'source_to'
        const type_fields fields{tc, reparse.tz(), alias_tk,
                                 generic.src_loc_tk};

        fields.add_to(tp);
    }
};

// e.g. 'type point { x, y }', or the alias 'type str = text<127>', an
// instance of a generic type
class stmt_def_type final : public statement {
    token name_tk_;
    // the fields of a plain type, or the '= text<127>' of an alias
    std::variant<type_fields, generic_type_use> definition_;
    type type_;

  public:
    stmt_def_type(parse_toc& tc, const token& src_loc_tk, const token& name_tk,
                  std::variant<type_fields, generic_type_use> definition)
        : statement{src_loc_tk}, name_tk_{name_tk},
          definition_{std::move(definition)}, type_{name_tk.text()} {

        if (const generic_type_use* const generic{
                std::get_if<generic_type_use>(&definition_),
            }) {

            type_instantiator::instantiate(tc, name_tk_, *generic, type_);
            return;
        }

        std::get<type_fields>(definition_).add_to(type_);

        tc.add_type(name_tk_, type_);
    }

    // 'type_table' keeps the address of the type
    stmt_def_type(const stmt_def_type&) = delete;
    stmt_def_type(stmt_def_type&&) = delete;
    auto operator=(const stmt_def_type&) -> stmt_def_type& = delete;
    auto operator=(stmt_def_type&&) -> stmt_def_type& = delete;

    ~stmt_def_type() override = default;

    //
    // overridden methods
    //

    auto source_to(std::ostream& os) const -> void override {
        statement::source_to(os);
        name_tk_.source_to(os);

        std::visit(
            [&os](const auto& definition) -> void { definition.source_to(os); },
            definition_);
    }

    // the field layout of the type as comments
    auto compile(compile_toc& tc, [[maybe_unused]] const destination& dst) const
        -> void override {

        machine& x{tc.machine()};

        x.comment({tok(), tc.indent()}, "{} : {} B    fields:", type_.name(),
                  type_.size_bytes());

        x.comment({tok(), tc.indent()},
                  "{:>10} : {:>7} : {:>7} : {:>7} : {:>10}", "name", "offset",
                  "size", "array?", "array size");

        for (const type_field& f : type_.fields()) {
            const std::string array_size{
                f.shape.length() ? std::format("{}", *f.shape.length()) : "",
            };

            x.comment({tok(), tc.indent()},
                      "{:>10} : {:>7} : {:>7} : {:>7} : {:>10}", f.name,
                      f.offset, f.size_bytes, f.shape.is_array() ? "yes" : "no",
                      array_size);
        }

        x.comment({token{}, 0}, "");
    }
};

// reads the name and makes the statement of the kind that follows it
[[nodiscard]] inline auto
make_stmt_def_type(parse_toc& tc, const token& src_loc_tk, tokenizer& tz)
    -> std::unique_ptr<statement> {

    const token name_tk{tz.next_token()};

    // a built-in function name is rejected, e.g. 'type read {x}' could have
    // no method, 'read.get' reads as the built-in
    tc.assert_valid_unqualified_name(name_tk);

    tc.definitions().assert_type_not_defined(name_tk);

    const char next{tz.peek_char_after_whitespace()};

    // e.g. 'type point { x, y }'
    if (next == '{') {
        return std::make_unique<stmt_def_type>(
            tc, src_loc_tk, name_tk, type_fields{tc, tz, name_tk, name_tk});
    }

    // e.g. 'type text<size> = list<i8, size>'
    if (next == '<') {
        return std::make_unique<stmt_def_type_generic>(tc, src_loc_tk, name_tk,
                                                       tz);
    }

    // e.g. 'type str = text<127>'
    if (tz.is_lone_equals_next()) {
        return std::make_unique<stmt_def_type>(
            tc, src_loc_tk, name_tk,
            generic_type_use::parse(tc, tz, "the alias that names it"));
    }

    throw compile_error{
        tz,
        "expected '{' or '=' after the type name, e.g. 'type point { x, y }' "
        "or 'type str = text<8>'",
    };
}
