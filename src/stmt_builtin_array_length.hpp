#pragma once

#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <format>
#include <optional>
#include <ostream>
#include <utility>

#include "compile_error.hpp"
#include "constant_arith.hpp"
#include "ident_info.hpp"
#include "parse_lookahead.hpp"
#include "statement.hpp"
#include "stmt_call.hpp"
#include "stmt_identifier.hpp"
#include "token.hpp"
#include "ub_reads.hpp"
#include "unary_ops.hpp"

// 'array_length(a)' is the length of the array 'a' in the default type, a
// constant whenever the length is known, see 'fold'
class stmt_builtin_array_length final : public statement {
    // the one argument is an array
    static constexpr std::array<size_t, 1> array_indexes_{0};

    builtin_arguments args_;

  public:
    stmt_builtin_array_length(parse_toc& tc, unary_ops uops,
                              const token& src_loc_tk, tokenizer& tz)
        : statement{src_loc_tk, std::move(uops)},
          args_{tc, tz, src_loc_tk, array_indexes_, 1, 1} {

        array().assert_array();

        // the length is folded, so an index would be neither computed nor
        // checked at run time
        array().assert_constant_indexes(tc, tok().text());

        set_type(builtin_function_type(tc, src_loc_tk));
    }

    //
    // overridden methods
    //

    auto source_to(std::ostream& os) const -> void override {
        statement::source_to(os);
        args_.source_to(os);
    }

    auto compile(compile_toc& tc, const destination& dst) const
        -> void override {

        comment_source(tc);

        // note: a narrower destination is rejected by 'assert_not_narrowed',
        //       a conversion computes the length in a register of its type
        //       (it does not keep its low bits), a 'bool' is rejected by its
        //       boolean check, and no type is wider

        assert(dst.type_ref().is_same(tc.builtins().default_type()));

        const ident_info src_info{array_info(tc)};

        // note: the destination has the default type, so a known length
        //       folds and the 'expr_arith' holding it compiles the constant,
        //       this compile emits nothing; the length is unknown
        //       only in a function checked without a call or a body it
        //       checks, whose code is discarded, e.g. the left side of
        //       'array_length(a) * i', which an operation with a run-time
        //       right side compiles without folding

        assert(src_info.is_length_unknown());
    }

    // a typed constant, wrapped at the width of its use like one, see
    // 'statement::fold'; 'assert_not_narrowed' rejects a narrower use, so a
    // 'dat' reports it as narrowed on every target
    [[nodiscard]] auto fold(const toc& tc, const value_use& use) const
        -> std::optional<folded_value> override {

        // the parse checked the indexes against the lengths it knows, a call
        // gives an unsized array parameter its length
        if (not use.is_probe) {
            array().assert_constant_indexes_in_bounds(tc);
        }

        const ident_info src_info{array_info(tc)};

        const std::optional<size_t> array_len{src_info.array_len()};

        // an unsized array parameter has no length before its call
        if (not array_len) {
            return std::nullopt;
        }

        const int64_t length{static_cast<int64_t>(*array_len)};

        // e.g. 'i8[0x80000000]' on rv32i, an array size is not limited to the
        // default type, like the 'n' of a 'foo' over it; the message gives no
        // conversion hint, a conversion folds its argument here too
        if (not use.is_probe and
            not constant_arith::fits_width(length, get_type())) {

            throw compile_error{tok(),
                                std::format("constant {} does not fit {}",
                                            in_quotes(trimmed_source(*this)),
                                            in_quotes(get_type().name()))};
        }

        // typed, so a comparison gets the verdict it gets where the length is
        // unknown, e.g. in a function checked without a call
        return folded_value{
            .value{
                get_unary_ops().evaluate_at(length, use.width_ref(),
                                            use.checks_overflow),
            },
            .own_type{&get_type()},
        };
    }

    // the length is known at compile time so the value of an array is not
    // read, only its indexes are
    auto visit_operands(const operand_visitor visitor) const -> void override {
        args_.visit_operands(visitor, 0);
    }

  private:
    [[nodiscard]] auto array() const -> const stmt_identifier& {
        return args_.array_at(0);
    }

    [[nodiscard]] auto array_info(const toc& tc) const -> ident_info {
        const ident_info info{make_ident_info(tc, array())};

        // note: the parse rejected an argument that is not an array
        assert(info.is_var() and info.is_array());

        return info;
    }
};
