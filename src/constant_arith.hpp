#pragma once

// the integer semantics of constants: what the registers of the targets
// compute, so that a constant folded at compile time has the value the
// program would have computed; signed values of 8, 16, 32 and 64 bits, sign
// extended in an 'int64_t', arithmetic that wraps like two's complement

#include <cassert>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <utility>

#include "operand.hpp"
#include "type.hpp"

class constant_arith final {
  public:
    //
    // statics
    //

    // the caller rejects a zero divisor, the 64-bit minimum divided by -1 and
    // a shift count outside the width, which the targets treat differently at
    // run time
    [[nodiscard]] static auto
    apply_operation(const int64_t lhs, const arithmetic_operator op,
                    const int64_t rhs, const type& width_type) -> int64_t {

        const operator_family family{traits_of(op).family};

        if (family == operator_family::divide) {
            return apply_division(lhs, op, rhs, width_type);
        }

        if (family == operator_family::shift) {
            assert(is_count_in_width(rhs, width_type));

            return shift_constant(lhs, op, static_cast<uint64_t>(rhs),
                                  width_type);
        }

        return combine(lhs, op, rhs, width_type);
    }

    // '+', '-', '*' and the bitwise operators wrapped to the width: their low
    // bits do not depend on higher bits
    [[nodiscard]] static auto combine(const int64_t lhs,
                                      const arithmetic_operator op,
                                      const int64_t rhs, const type& width_type)
        -> int64_t {

        // unsigned arithmetic wraps like the registers
        const uint64_t lhs_bits{static_cast<uint64_t>(lhs)};
        const uint64_t rhs_bits{static_cast<uint64_t>(rhs)};

        uint64_t bits{};

        if (op == arithmetic_operator::add) {
            bits = lhs_bits + rhs_bits;
        } else if (op == arithmetic_operator::subtract) {
            bits = lhs_bits - rhs_bits;
        } else if (op == arithmetic_operator::multiply) {
            bits = lhs_bits * rhs_bits;
        } else if (op == arithmetic_operator::bit_and) {
            bits = lhs_bits & rhs_bits;
        } else if (op == arithmetic_operator::bit_or) {
            bits = lhs_bits | rhs_bits;
        } else {
            assert(op == arithmetic_operator::bit_xor);

            bits = lhs_bits ^ rhs_bits;
        }

        return wrap_to_width(static_cast<int64_t>(bits), width_type);
    }

    // the comparison of two constants
    [[nodiscard]] static auto compare(const int64_t lhs,
                                      const comparison_operator op,
                                      const int64_t rhs) -> bool {

        if (op == comparison_operator::equal) {
            return lhs == rhs;
        }

        if (op == comparison_operator::not_equal) {
            return lhs != rhs;
        }

        if (op == comparison_operator::less) {
            return lhs < rhs;
        }

        if (op == comparison_operator::less_equal) {
            return lhs <= rhs;
        }

        if (op == comparison_operator::greater) {
            return lhs > rhs;
        }

        assert(op == comparison_operator::greater_equal);

        return lhs >= rhs;
    }

    // true when the quotient is outside the width, e.g. -128 / -1 of an 'i8'
    [[nodiscard]] static auto division_overflows(const int64_t lhs,
                                                 const int64_t rhs,
                                                 const type& width_type)
        -> bool {

        return rhs == -1 and lhs == signed_minimum(width_type.size_bits());
    }

    // 'value' is in the range of a signed integer of the width of
    // 'width_type', a register of that width holds it unchanged
    [[nodiscard]] static auto fits_width(const int64_t value,
                                         const type& width_type) -> bool {

        return wrap_to_width(value, width_type) == value;
    }

    // a shift count that every target shifts the same: 0 to the width - 1
    [[nodiscard]] static auto is_count_in_width(const int64_t count,
                                                const type& width_type)
        -> bool {

        return count >= 0 and std::cmp_less(count, width_type.size_bits());
    }

    // true when the sum, difference or product is outside the width, e.g.
    // '100 + 100' of an 'i8'; false for the other operators
    [[nodiscard]] static auto overflows_width(const int64_t lhs,
                                              const arithmetic_operator op,
                                              const int64_t rhs,
                                              const type& width_type) -> bool {

        int64_t result{};
        bool wide_overflow{};

        if (op == arithmetic_operator::add) {
            wide_overflow = __builtin_add_overflow(lhs, rhs, &result);
        } else if (op == arithmetic_operator::subtract) {
            wide_overflow = __builtin_sub_overflow(lhs, rhs, &result);
        } else if (op == arithmetic_operator::multiply) {
            wide_overflow = __builtin_mul_overflow(lhs, rhs, &result);
        } else {
            return false;
        }

        return wide_overflow or not fits_width(result, width_type);
    }

    // the most negative value of a signed integer of 'size_bits', e.g. -128 for
    // 8, which has no positive counterpart; the sign bit of the width and all
    // bits above it set give it
    [[nodiscard]] static auto signed_minimum(const size_t size_bits)
        -> int64_t {

        assert(size_bits != 0 and
               size_bits <= std::numeric_limits<uint64_t>::digits);

        return static_cast<int64_t>(~uint64_t{} << (size_bits - 1));
    }

    // the value a register of 'width_type' holds, sign extended
    [[nodiscard]] static auto wrap_to_width(const int64_t value,
                                            const type& width_type) -> int64_t {

        const size_t bits{width_type.size_bits()};

        if (bits >= std::numeric_limits<uint64_t>::digits) {
            return value;
        }

        const uint64_t sign_bit{uint64_t{1} << (bits - 1)};

        const uint64_t low{
            static_cast<uint64_t>(value) & ((sign_bit << 1U) - 1U),
        };

        // flipping and subtracting the sign bit extends it
        return static_cast<int64_t>((low ^ sign_bit) - sign_bit);
    }

  private:
    //
    // statics
    //

    // a narrower minimum is divided in a wider register and wraps, e.g.
    // -128 / -1 of an 'i8' is -128
    [[nodiscard]] static auto
    apply_division(const int64_t lhs, const arithmetic_operator op,
                   const int64_t rhs, const type& width_type) -> int64_t {

        assert(rhs != 0);
        assert(rhs != -1 or lhs != std::numeric_limits<int64_t>::min());

        if (op == arithmetic_operator::divide) {
            return wrap_to_width(lhs / rhs, width_type);
        }

        assert(op == arithmetic_operator::remainder);

        return wrap_to_width(lhs % rhs, width_type);
    }

    // a count within the width shifts the same on every target
    [[nodiscard]] static auto
    shift_constant(const int64_t lhs, const arithmetic_operator op,
                   const uint64_t count, const type& width_type) -> int64_t {

        const uint64_t bits{static_cast<uint64_t>(lhs)};

        if (op == arithmetic_operator::shift_left) {
            return wrap_to_width(static_cast<int64_t>(bits << count),
                                 width_type);
        }

        assert(op == arithmetic_operator::shift_right);

        // 'lhs' is sign extended so shifting in its sign bit keeps the width
        if (lhs < 0) {
            return static_cast<int64_t>(~(~bits >> count));
        }

        return static_cast<int64_t>(bits >> count);
    }
};
