#pragma once

#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <format>
#include <functional>
#include <optional>
#include <ostream>
#include <string_view>

#include "compile_error.hpp"
#include "expr_any.hpp"
#include "ident_info.hpp"
#include "operand.hpp"
#include "stmt_call.hpp"
#include "stmt_identifier.hpp"
#include "toc.hpp"
#include "token.hpp"
#include "type.hpp"
#include "ub_order.hpp"
#include "ub_reads.hpp"

// the arguments '(first, second, count)' of a built-in function that works on
// 'count' elements of two arrays, e.g. 'array_copy(a, b, 4)' and
// 'arrays_equal(a[1], b, 3)'; the messages name the arrays by the roles the
// built-in gives them, e.g. 'source' and 'destination'
// invariants: after parsing, each array is an array or an element of one where
// the operation starts; the element types match and a constant count is in the
// bounds of both once 'check' has run, at compile time, where a call gives an
// unsized array parameter its length
class bulk_operands final {
    // the two arrays and the count
    static constexpr size_t argument_count_{3};
    static constexpr std::array<size_t, 2> array_indexes_{0, 1};

    builtin_arguments args_;
    // how the messages name the arrays, e.g. 'source' and 'destination'
    std::string_view first_role_;
    std::string_view second_role_;
    // the destination of a copy is written, only its indexes are read
    bool is_second_written_{};

  public:
    // what the operation does to the second array
    enum class second_use : uint8_t { read, written };

    // the addresses of the two arrays and the count, emitted in the order of
    // the arguments: 'copy_elements' and 'equal_elements' of the machine call
    // them through 'elements', a known size gets both addresses from
    // 'both_addresses' before 'copy_block' or 'memory_equal'; the ranges are
    // checked after the last argument emitted, so the later arguments run
    // before it, e.g. the call of 'array_copy(a[k], b[f()], 4)'
    class argument_emitters final {
        const bulk_operands& operands_;
        compile_toc& tc_;
        // none for a run-time count
        std::optional<int64_t> constant_count_;
        // the run-time start of each array in a register, from before the walk
        // of its address until the ranges are checked, freed after the walk;
        // none for a constant start and without a range check
        std::array<std::optional<machine::held_registers>, 2> starts_{};

      public:
        argument_emitters(const bulk_operands& operands, compile_toc& tc)
            : operands_{operands}, tc_{tc},
              constant_count_{operands.constant_count(tc)} {}

        argument_emitters(const argument_emitters&) = delete;
        argument_emitters(argument_emitters&&) = delete;
        auto operator=(const argument_emitters&) -> argument_emitters& = delete;
        auto operator=(argument_emitters&&) -> argument_emitters& = delete;
        ~argument_emitters() = default;

        // a known size: 'use' gets the two addresses, built in the order of
        // the arguments, e.g. for 'copy_block' or 'memory_equal'
        auto both_addresses(
            const std::function_ref<void(const operand& first_address,
                                         const operand& second_address)>
                use) -> void {

            // note: the second walk nests in the first, so each start is freed
            //       after the registers of its own walk

            walk_address(0, std::nullopt, [&](const operand& first) -> void {
                walk_address(1, std::nullopt,
                             [&](const operand& second) -> void {
                                 check_ranges(constant_count());
                                 use(first, second);
                             });

                starts_.at(1).reset();
            });

            starts_.at(0).reset();
        }

        // the request of 'copy_elements' and 'equal_elements' on the
        // elements of 'element_type'
        [[nodiscard]] auto elements(const type& element_type)
            -> machine::elements_request {

            return {
                .element_size_bytes{element_type.size_bytes()},
                .alignment{element_type.alignment()},
                .first{address_emitter_of(0)},
                .second{address_emitter_of(1)},
                .emit_count{count()},
            };
        }

      private:
        [[nodiscard]] auto address_emitter_of(const size_t array_index)
            -> machine::address_emitter {

            return [this,
                    array_index](const std::optional<operand>& address_register,
                                 const machine::address_use use) -> void {
                walk_address(array_index, address_register, use);
            };
        }

        // the ranges of both arrays, 'count' is an immediate when constant
        auto check_ranges(const operand& count) -> void {
            if (not tc_.checks().is_bounds()) {
                return;
            }

            const std::optional<machine::bounds_range> first{
                range_to_check(0, count),
            };

            std::optional<machine::bounds_range> second{
                range_to_check(1, count),
            };

            // a range past the end names the count, as the check of a
            // constant count does ('assert_count_in_bounds')
            const token& count_tk{operands_.count().tok()};

            machine& x{tc_.machine()};

            if (first) {
                x.check_bounds({count_tk, tc_.indent()}, *first);
            }

            // e.g. 'array_copy(a, b, n)' of two arrays of one length tests
            // 'n' once
            if (not second or (first and tests_alike(*first, *second))) {
                return;
            }

            // the check of the first range tested the sign of the count
            if (count.is_register()) {
                second->lower_checked_register = count.register_name();
            }

            x.check_bounds({count_tk, tc_.indent()}, *second);
        }

        [[nodiscard]] auto constant_count() const -> operand {
            assert(constant_count_);

            return operand::imm(*constant_count_,
                                tc_.builtins().default_type());
        }

        // compiles the count into the register the machine asks for, then
        // checks the ranges
        // note: the compile of the count comments its source, as the
        //       arguments of 'read' and 'exit' do
        [[nodiscard]] auto count() -> std::function<void(const operand&)> {
            return [this](const operand& count_register) -> void {
                operands_.count().compile(
                    tc_, destination::of_register(count_register));

                // note: only 'array_copy' with the overlap check emits a
                //       constant count here

                check_ranges(constant_count_ ? constant_count()
                                             : count_register);

                // note: the last allocated is freed first
                starts_.at(1).reset();
                starts_.at(0).reset();
            };
        }

        // the range of an array, from its start, that a run-time check tests,
        // none without one
        [[nodiscard]] auto range_to_check(const size_t array_index,
                                          const operand& count) const
            -> std::optional<machine::bounds_range> {

            const stmt_identifier& array{operands_.args_.array_at(array_index)};

            const array_shape shape{array.resolve_path(tc_).shape()};

            // note: an unknown length is the check of a function without its
            //       calls or a body it checks, its code is discarded

            if (shape.is_length_unknown()) {
                return std::nullopt;
            }

            const std::optional<int64_t> constant_start{
                array.constant_start_index(tc_),
            };

            const std::optional<machine::held_registers>& held{
                starts_.at(array_index),
            };

            // note: a start is held unless it is constant ('walk_address')
            assert(held or constant_start);

            const operand start{
                held ? held->registers().front()
                     : operand::imm(*constant_start,
                                    tc_.builtins().default_type()),
            };

            return machine::bounds_range::of_range(start, count,
                                                   shape.element_count());
        }

        // the address of an array passed to 'use' while the registers of its
        // walk are held, then they are freed; a run-time start of a checked
        // range gets its register before them and keeps it
        auto walk_address(const size_t array_index,
                          const std::optional<operand>& address_register,
                          const machine::address_use use) -> void {

            const stmt_identifier& array{operands_.args_.array_at(array_index)};

            machine& x{tc_.machine()};

            std::optional<operand> start;

            if (tc_.checks().is_bounds() and
                not array.constant_start_index(tc_)) {

                start =
                    starts_.at(array_index)
                        .emplace(x)
                        .alloc_scratch_register({array.tok(), tc_.indent()},
                                                tc_.builtins().default_type());
            }

            array.comment_source(tc_);

            machine::held_registers walk{x};

            const operand address{
                array.compile_lea(tc_, walk,
                                  {
                                      .start_register{start},
                                      .address_register{address_register},
                                  }),
            };

            use(address);
        }

        //
        // statics
        //

        // the second test would repeat the first: one value in one register,
        // the count alone, against one limit
        [[nodiscard]] static auto
        tests_alike(const machine::bounds_range& first,
                    const machine::bounds_range& second) -> bool {

            return not first.count and not second.count and
                   first.checked.register_name() ==
                       second.checked.register_name() and
                   first.array_count == second.array_count;
        }
    };

    // 'name_tk' is the name of the built-in, e.g. 'array_copy'; a written
    // second array is recorded as the destination of a copy
    bulk_operands(parse_toc& tc, tokenizer& tz, const token& name_tk,
                  const std::string_view first_role,
                  const std::string_view second_role, const second_use use)
        : args_{tc,
                tz,
                name_tk,
                array_indexes_,
                argument_count_,
                argument_count_},
          first_role_{first_role}, second_role_{second_role},
          is_second_written_{use == second_use::written} {

        if (not is_second_written_) {
            return;
        }

        second().record_write(tc, "copy into");
    }

    // the checks of the arguments in the order the statement reads: nothing
    // an argument reads is written by a later one, the element types match, a
    // constant count is in bounds; returns the element type of both arrays
    [[nodiscard]] auto check(const toc& tc) const -> const type& {
        // e.g. the 'a' of 'array_copy(a, b, f())' with 'f' writing 'a'
        assert_not_written_later(tc, *this, "argument");

        const type& element_type{resolve_element_type(tc)};

        assert_constant_count_in_bounds(tc);

        return element_type;
    }

    // the count when it is constant, none for a run-time count
    [[nodiscard]] auto constant_count(const toc& tc) const
        -> std::optional<int64_t> {

        return count().constant_value(tc);
    }

    // the bytes of the elements a constant count covers, none for a run-time
    // count; 'check' put a constant count in the bounds of both arrays
    [[nodiscard]] auto constant_size_bytes(const toc& tc,
                                           const type& element_type) const
        -> std::optional<size_t> {

        const std::optional<int64_t> elements{constant_count(tc)};

        if (not elements) {
            return std::nullopt;
        }

        return product_storage_size(element_type.size_bytes(),
                                    static_cast<size_t>(*elements));
    }

    [[nodiscard]] auto first() const -> const stmt_identifier& {
        return args_.array_at(0);
    }

    [[nodiscard]] auto second() const -> const stmt_identifier& {
        return args_.array_at(1);
    }

    auto source_to(std::ostream& os) const -> void { args_.source_to(os); }

    // the arrays and the count in their order; a copy reads only the indexes
    // of the second array, which it writes
    auto visit_operands(const operand_visitor visitor) const -> void {
        args_.visit_operands(visitor, is_second_written_ ? std::optional{1UZ}
                                                         : std::nullopt);
    }

  private:
    // a run-time count is left to the bounds check at run time
    auto assert_constant_count_in_bounds(const toc& tc) const -> void {
        const std::optional<int64_t> elements{constant_count(tc)};

        if (not elements) {
            return;
        }

        first().assert_count_in_bounds(tc, count().tok(), *elements);
        second().assert_count_in_bounds(tc, count().tok(), *elements);
    }

    [[nodiscard]] auto count() const -> const expr_any& { return args_.at(2); }

    // the elements are compared or copied as a whole, so their types match
    [[nodiscard]] auto resolve_element_type(const toc& tc) const
        -> const type& {

        const ident_info first_info{make_ident_info(tc, first())};
        const ident_info second_info{make_ident_info(tc, second())};

        if (not first_info.type_ref().is_same(second_info.type_ref())) {
            throw compile_error{
                second().tok(),
                std::format("{} type {} does not match {} type {}", first_role_,
                            in_quotes(first_info.type_ref().name()),
                            second_role_,
                            in_quotes(second_info.type_ref().name()))};
        }

        return first_info.type_ref();
    }
};
