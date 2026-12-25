#pragma once

#include <cassert>
#include <cstdint>
#include <optional>
#include <ostream>
#include <utility>

#include "compile_error.hpp"
#include "constant_arith.hpp"
#include "expr_arith.hpp"
#include "ident_info.hpp"
#include "operand.hpp"
#include "parse_lookahead.hpp"
#include "statement.hpp"
#include "toc.hpp"
#include "token.hpp"
#include "ub_reads.hpp"

// e.g. 'i8(x)' converts 'x' to the type, a narrowing store truncates on
// purpose; 'int(x)' converts to the default type of the target
//
// 'T(arg)' behaves like a temporary of type T that holds 'arg' computed at W
// and wrapped to T. W is the wider of T and the type of the argument, which is
// that of its first element. the argument follows the rule of a list at W: a
// wider element is rejected as narrowed, '+', '-' and '*' wrap (it is
// compiled into a wrapping destination, a call in it is checked as anywhere
// else) and its own unary ops apply at W. the conversion's own '-' and '~'
// apply where the value is used, at the width D of the destination
//
// a conversion with unary ops of its own, or with D > T, is made at T in a
// register, then widened to D before the ops apply
// ('compile_at_type_register'); any other is its argument; every register
// below is that of the destination, a scratch one for memory
// ('value_register')
//
// a list, or an operand with unary ops, is computed at W, e.g. 'i16(a * a)'
// of an 'i8' 'a' at 'i16', a plain operand at its own type, e.g. the call of
// 'i16(g())' ('computed_type'): in the destination when that has the type or
// the argument keeps its low bits, else in a register that is then copied
//
// wider and narrower compare the widths as the checks see them
// ('type::is_wider_than'): where the value is made decides which storage a
// call in the argument writes, so no plan depends on the size of 'int'
class stmt_builtin_convert final : public statement {
    // e.g. the '(a + 1)' of 'i8(a + 1)'
    struct argument_part {
        token open_paren_tk;
        expr_arith arg;
        token close_paren_tk;
    };

    argument_part argument_;

  public:
    // note: 'converted' is an integer type, see 'conversion_type'
    stmt_builtin_convert(parse_toc& tc, const type& converted,
                         const token& src_loc_tk, tokenizer& tz)
        : statement{src_loc_tk}, argument_{parse_argument(tc, tz, src_loc_tk)} {

        set_type(converted);
    }

    //
    // overridden methods
    //

    auto source_to(std::ostream& os) const -> void override {
        statement::source_to(os);
        argument_.open_paren_tk.source_to(os);
        argument_.arg.source_to(os);
        argument_.close_paren_tk.source_to(os);
    }

    auto compile(compile_toc& tc, const destination& dst) const
        -> void override {

        // note: a list copies a constant itself, it folds each element before
        //       it compiles one ('expr_arith::make_steps'), so 'fold' checked
        //       the narrowing in the argument

        assert(not fold(tc, tc.use_of(dst)));

        // note: widths as the checks see them, so a call in 'v = i32(f(v))'
        //       of an 'int' 'v' gets a register for its result on rv32i too
        //       and no target rejects it for sharing storage with 'v'

        // a wider destination would compute the argument at its own width and
        // keep the bits that the conversion drops
        if (dst.type_ref().is_wider_than(get_type()) or
            not get_unary_ops().is_empty()) {

            compile_at_type_register(tc, dst);
            return;
        }

        compile_argument(tc, dst);
    }

    // a constant of the type, which wraps at the width of its use: the
    // argument folded like a list at W, where it wraps, narrowed to the type,
    // then the conversion's own unary ops apply at the width it is used at,
    // e.g. 'i16' for '-i8(-128)' in an 'i16' list, where under the overflow
    // check a result that does not fit is an error
    [[nodiscard]] auto fold(const toc& tc, const value_use& use) const
        -> std::optional<folded_value> override {

        // the argument follows the rule of a list at the width it is computed
        // at, e.g. the 'i16' 'b' of 'i8(a + b)' is narrowed to 'i8'
        // note: a single operand is not narrowed: W is at least its type, and
        //       an untyped constant converts whole, e.g. 'i32(0xfedc1234)' on
        //       a target whose default type has 32 bits; a list is a list at W

        if (not use.is_probe and not argument().is_single_operand()) {
            argument().assert_not_narrowed(tc, width_type());
        }

        const value_use arg_use{
            .width{&width_type()},
            .checks_overflow{false},
            .is_probe{use.is_probe},
        };

        const std::optional<folded_value> arg{argument().fold(tc, arg_use)};

        if (not arg) {
            return std::nullopt;
        }

        const int64_t converted{
            constant_arith::wrap_to_width(arg->value, get_type()),
        };

        // the ops wrap at the width of the use, e.g. -128 for the
        // '-i8(-128)' of 'i8(-i8(-128))'
        return folded_value{
            .value{get_unary_ops().evaluate_at(converted, use)},
            .own_type{&get_type()},
        };
    }

    // the builtin computes its own width before the destination narrows it
    [[nodiscard]] auto keeps_low_bits() const -> bool override { return true; }

    auto visit_operands(const operand_visitor visitor) const -> void override {
        visitor(node_operand::read(argument_.arg));
    }

  private:
    [[nodiscard]] auto argument() const -> const expr_arith& {
        return argument_.arg;
    }

    // the argument converted into 'target', which is at most as wide as the
    // type; its arithmetic wraps; the argument is an operand, so a narrower
    // call result widens into a wider register, e.g. 'i16(g())'
    auto compile_argument(compile_toc& tc, const destination& target) const
        -> void {

        const type& computed{computed_type()};

        // the store at the width of the target does the truncation when the
        // low bits are right at any width
        if (argument().keeps_low_bits() or
            target.type_ref().is_same(computed)) {

            argument().compile(tc, target.as_wrapping());
            return;
        }

        machine& x{tc.machine()};

        machine::held_registers held{x};

        const operand reg{value_register(tc, held, target, computed)};

        argument().compile(tc, destination::of_register(reg).as_wrapping());

        x.copy_value({tok(), tc.indent()}, target.operand(), reg);
    }

    // the value is made in a register at the width of the type and widened in
    // place to a wider 'dst', whose width is that of the unary ops, e.g.
    // 'w + -i8(v)' of a 'v' of -128 adds 128
    auto compile_at_type_register(compile_toc& tc, const destination& dst) const
        -> void {

        machine& x{tc.machine()};

        machine::held_registers held{x};

        const operand converted{value_register(tc, held, dst, get_type())};

        compile_argument(tc, destination::of_register(converted));

        // note: a narrower 'dst' is the argument of an outer conversion, whose
        //       arithmetic wraps: '-' and '~' give the same low bits at any
        //       width and the last copy narrows their result

        const operand value{
            x.register_view(converted, *wider(dst.type_ref(), get_type())),
        };

        // note: a copy of a register to itself at the same width emits nothing

        x.copy_value({tok(), tc.indent()}, value, converted);

        get_unary_ops().compile(x, tc.indent(), value, tc.overflow_check(dst));

        x.copy_value({tok(), tc.indent()}, dst.operand(), value);
    }

    // the type the argument is computed at, see the class comment
    [[nodiscard]] auto computed_type() const -> const type& {
        const bool is_plain_operand{
            argument().is_single_operand() and
                argument().single_operand().get_unary_ops().is_empty(),
        };

        return is_plain_operand ? argument().get_type() : width_type();
    }

    // the register that a value on its way to 'dst' is made in: that of 'dst'
    // at the type of the value, wider or narrower; a scratch one for memory,
    // so a call in the argument never writes 'dst', e.g. not 'x' for the
    // 'g(x)' of 'x = -i8(g(x))'
    [[nodiscard]] auto value_register(compile_toc& tc,
                                      machine::held_registers& held,
                                      const destination& dst,
                                      const type& value_type) const -> operand {

        const machine& x{tc.machine()};

        if (dst.is_register()) {
            return x.register_view(dst.operand(), value_type);
        }

        return held.alloc_scratch_register({tok(), tc.indent()}, value_type);
    }

    // the wider of the type and the argument's type, which is that of its
    // first element; on a tie, e.g. a 'bool' and 'i8', either serves
    [[nodiscard]] auto width_type() const -> const type& {
        return *wider(argument().get_type(), get_type());
    }

    //
    // statics
    //

    // note: the parse takes a type name followed by '(' as a conversion
    [[nodiscard]] static auto parse_argument(parse_toc& tc, tokenizer& tz,
                                             const token& type_tk)
        -> argument_part {

        const token open_paren_tk{tz.seen_char_token('(')};

        // e.g. 'int()', at the name like a built-in with too few arguments
        if (tz.peek_char_after_whitespace() == ')') {
            throw compile_error{type_tk,
                                argument_count_text(type_tk.text(), 1, 1)};
        }

        expr_arith arg{tc, tz};

        // e.g. the '>' of 'int(a > 2)', a 'bool' converts but a condition
        // is stored first, also of arrays and instances
        expr_arith::assert_no_condition_next(tz);

        // e.g. the 'ps' of 'int(ps)', reported as an array, not by its type
        assert_not_whole_array(arg);

        if (not arg.get_type().is_builtin()) {
            throw_not_a_number(arg.tok(), "an instance", arg.get_type().name());
        }

        assert_no_surplus_argument(tz, type_tk.text(), 1);

        const token close_paren_tk{
            tz.expect_char_token(')', missing_close_paren_text),
        };

        return {
            .open_paren_tk{open_paren_tk},
            .arg{std::move(arg)},
            .close_paren_tk{close_paren_tk},
        };
    }

    // 'a' on a width tie; a type lives in the type table, so the pointer
    // stays valid
    [[nodiscard]] static auto wider(const type& a, const type& b)
        -> const type* {

        return b.is_wider_than(a) ? &b : &a;
    }
};
