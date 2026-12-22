#pragma once

#include <optional>
#include <ostream>

#include "ident_info.hpp"
#include "statement.hpp"
#include "toc.hpp"
#include "token.hpp"
#include "type.hpp"

// '{}' where a built-in is expected is its zero value, 0 or 'false', as '{}'
// is the zero value of an instance or an array, e.g. 'n = {}' and 'res = {}'
// of 'func zero<T type>() res T' for any 'T'; it folds untyped like a
// number literal; the type, bare or with '{}', is the zero value of that
// type and keeps its type like a typed constant
class expr_zero final : public statement {
    // the braces after the type, none for the bare type
    std::optional<token> open_brace_tk_;
    std::optional<token> close_brace_tk_;
    bool is_typed_{};

  public:
    expr_zero(const type& tp, const token& open_brace_tk,
              const token& close_brace_tk)
        : statement{open_brace_tk}, close_brace_tk_{close_brace_tk} {

        set_type(tp);
    }

    // e.g. the 'i8' of 'var x = i8' or of 'var x = i8{}'
    expr_zero(const type& tp, const token& type_tk,
              const std::optional<token>& open_brace_tk,
              const std::optional<token>& close_brace_tk)
        : statement{type_tk}, open_brace_tk_{open_brace_tk},
          close_brace_tk_{close_brace_tk}, is_typed_{true} {

        set_type(tp);
    }

    //
    // overridden methods
    //

    auto source_to(std::ostream& os) const -> void override {
        statement::source_to(os);
        token::source_to(os, open_brace_tk_);
        token::source_to(os, close_brace_tk_);
    }

    [[nodiscard]] auto fold([[maybe_unused]] const toc& tc,
                            [[maybe_unused]] const value_use& use) const
        -> std::optional<folded_value> override {

        return folded_value{
            .value{},
            .own_type{is_typed_ ? &get_type() : nullptr},
        };
    }

    // a leaf
    auto visit_operands([[maybe_unused]] const operand_visitor visitor) const
        -> void override {}
};
