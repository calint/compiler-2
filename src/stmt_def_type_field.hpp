#pragma once

#include <format>
#include <optional>
#include <ostream>
#include <string_view>

#include "compile_error.hpp"
#include "expr_any.hpp"
#include "statement.hpp"
#include "toc.hpp"
#include "token.hpp"
#include "type.hpp"

// a field 'name [type][[size]]' of a type, its type resolved when parsed like
// a parameter's, the default type when none is written
class stmt_def_type_field final : public statement {
    // none for the default type
    std::optional<token> type_tk_;
    // e.g. the '[4]' of 'tags[4]', none when not an array
    std::optional<stmt_array_size> size_;

  public:
    // 'type_name_tk' names the type the field is in
    stmt_def_type_field(parse_toc& tc, const token& tk, tokenizer& tz,
                        const token& type_name_tk)
        : statement{tk} {

        if (not tk.is_word()) {
            throw compile_error{tk, "expected a field name"};
        }

        // note: checked where it is read, before the errors of later fields
        parse_toc::assert_valid_name(tk);

        type_tk_ = read_declared_type(tc, tz);

        // the type being defined is added after its fields, so a field of it
        // would be reported not found; a type parameter of that name names
        // its argument, e.g. the 'T' of 'type box<T type> {x T}' in
        // 'type T = box<i8>'
        if (type_tk_ and type_tk_->text() == type_name_tk.text() and
            not tc.types().has(type_tk_->text())) {

            throw compile_error{*type_tk_,
                                std::format("type {} cannot contain itself",
                                            in_quotes(type_name_tk.text()))};
        }

        set_type(type_tk_ ? tc.get_type_or_throw(*type_tk_)
                          : tc.builtins().default_type());

        const std::optional<token> open_bracket_tk{tz.accept_char_token('[')};

        if (not open_bracket_tk) {
            return;
        }

        size_.emplace(tc, tz, *open_bracket_tk);

        // a field has no initializer to give an unsized array its length
        if (not size_->has_value()) {
            throw compile_error{
                size_->tok(), "expected a constant array size greater than 0"};
        }
    }

    //
    // overridden methods
    //

    auto source_to(std::ostream& os) const -> void override {
        statement::source_to(os);

        token::source_to(os, type_tk_);

        if (size_) {
            size_->source_to(os);
        }
    }

    //
    // class methods
    //

    [[nodiscard]] auto name() const -> std::string_view { return tok().text(); }

    // an array of the written size, or not an array
    [[nodiscard]] auto shape() const -> array_shape {
        if (not size_) {
            return {};
        }

        return array_shape::array(size_->array_size());
    }
};
