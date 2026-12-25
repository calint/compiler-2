#pragma once

#include <cassert>
#include <cstddef>
#include <cstdint>
#include <format>
#include <optional>
#include <ostream>
#include <string>
#include <string_view>

#include "compile_error.hpp"
#include "expr_any.hpp"
#include "ident_info.hpp"
#include "statement.hpp"
#include "stmt_block.hpp"
#include "stmt_identifier.hpp"
#include "toc.hpp"
#include "token.hpp"
#include "ub_assigned.hpp"

// 'foo arr' or 'foo arr, count': the body runs once per element of the array,
// or of its first 'count' elements, with 'e' the element, 'i' its index and
// 'n' the length of the array; the body may run zero times
class stmt_builtin_foo final : public statement {
    // e.g. the ', len' of 'foo arr, len'
    struct count_part {
        token delim_tk;
        expr_any count;
    };

    stmt_identifier ident_;
    // none when every element is visited
    std::optional<count_part> count_;
    stmt_block code_;

  public:
    stmt_builtin_foo(parse_toc& tc, const token& src_loc_tk, tokenizer& tz)
        : statement{src_loc_tk}, ident_{parse_array(tc, tz)},
          count_{parse_count(tc, tz)}, code_{parse_code(tc, tz)} {}

    //
    // overridden methods
    //

    auto source_to(std::ostream& os) const -> void override {
        statement::source_to(os);
        ident_.source_to(os);

        if (count_) {
            count_->delim_tk.source_to(os);
            count_->count.source_to(os);
        }

        code_.source_to(os);
    }

    auto compile(compile_toc& tc, [[maybe_unused]] const destination& dst) const
        -> void override {

        comment_header(tc);

        const std::string loop_label{tc.unique_label(tok(), "foo")};
        const std::string end_label{compile_toc::end_label(loop_label)};

        const std::string continue_label{
            compile_toc::continue_label(loop_label),
        };

        // the array and the count are resolved before 'e', 'i' and 'n' can
        // hide names they use
        const ident_info array_info{make_ident_info(tc, ident_)};

        machine& x{tc.machine()};

        machine::held_registers held{x};

        const operand reg_iter{
            held.alloc_scratch_register({ident_.tok(), tc.indent()},
                                        tc.builtins().address()),
        };

        x.comment({ident_.tok(), tc.indent()}, "initialize iterator e");

        ident_.load_address(tc, tok(), reg_iter);

        const operand limit{
            compile_limit(tc, array_info.element_count(), held),
        };

        const compile_toc::scope_entry foo{
            tc,
            scope::loop(end_label, continue_label),
        };

        const operand counter{
            declare_loop_names(tc, array_info, reg_iter, held),
        };

        x.comment({tok(), tc.indent()}, "initialize counter i");

        x.copy_value({tok(), tc.indent()}, counter,
                     operand::imm(0, tc.builtins().default_type()));

        // a limit of 0, a count that folds to 0 or the 'discarded_array_len'
        // of an unknown length, skips the body like a branch that folds to
        // false, see 'compile_toc::check_skipped'
        if (limit.is_immediate() and limit.immediate() == 0) {
            tc.check_skipped([&] -> void { code_.compile(tc, destination{}); });
            tc.record_jump_to_loop_end();
        } else {
            // note: a constant limit is the length or a constant count, which
            //       is not negative, see 'compile_limit'

            if (not limit.is_immediate()) {
                skip_empty_loop(tc, limit, end_label);
            }

            x.label(tc.indent(), loop_label);
            code_.compile(tc, destination{});
            tc.join_continue();
            x.label(tc.indent() + 1, continue_label);

            advance_iteration(tc, reg_iter, counter,
                              array_info.type_ref().size_bytes(), limit,
                              loop_label);

            // the counter step runs out into the end
            tc.record_jump_to_loop_end();
            x.label(tc.indent(), end_label);
        }

        // note: the scope of the loop ends here, a 'break', the skip of a
        //       body that runs zero times or the counter step reaches the
        //       code after it, e.g. not after 'foo a, 2 { stop() }'
    }

    auto trace_assignment(assignment_flow& flow) const -> void override {
        ident_.assert_result_set_before_read(flow);

        if (count_) {
            count_->count.assert_result_set_before_read(flow);
        }

        flow.trace_loop([&] -> void {
            // note: neither the count nor the length is folded here, so the
            //       body may be skipped, also over an 'i32[4]'; the counter
            //       step reaches the end with at least what the skip
            //       assigned, a path only adds bytes

            flow.record_jump_to_loop_end();
            code_.trace_assignment(flow);
        });
    }

  private:
    // 'e' is the element, 'i' the counter and 'n' the array length, declared
    // at the array and placed as 'element' and 'counter' say (the parse
    // declares the names only); 'n' is a constant when the length is known,
    // else a read-only variable that is never read at run time, see
    // 'ident_info::is_length_unknown'
    auto add_loop_names(toc& tc, const ident_info& array_info,
                        const var_placement& element,
                        const var_placement& counter) const -> void {

        // the root of the iterated array and the bytes of it that 'e' ranges
        // over, found before this 'foo' adds its own 'e' so that a name that is
        // the 'e' of an outer 'foo' is that one
        const std::optional<storage_path> array{ident_.storage(tc)};

        const token& src_loc_tk{ident_.tok()};

        tc.add_var(
            {
                .name{std::string{reserved_names::foo_element}},
                .type_ptr{&array_info.type_ref()},
                .src_loc_tk{src_loc_tk},
                .shape{},
                .read_only_why{
                    array_info.is_read_only() ? read_only_cause::foo_element
                                              : read_only_cause::none,
                },
                .placement{element},
                .foo_array{array},
            },
            var_kind::var);

        tc.add_var(
            {
                .name{std::string{reserved_names::foo_counter}},
                .type_ptr{&tc.builtins().default_type()},
                .src_loc_tk{src_loc_tk},
                .shape{},
                .read_only_why{read_only_cause::foo_counter},
                .placement{counter},
                .foo_array{},
            },
            var_kind::var);

        const std::optional<size_t> array_len{array_info.array_len()};

        // note: 'n' is a variable here, a constant 'discarded_array_len' would
        //       fold into code that is kept, e.g. 'let m = n'

        if (not array_len) {
            tc.add_var(
                {
                    .name{std::string{reserved_names::foo_length}},
                    .type_ptr{&tc.builtins().default_type()},
                    .src_loc_tk{src_loc_tk},
                    .shape{},
                    .read_only_why{read_only_cause::foo_length},
                    .placement{},
                    .foo_array{},
                },
                var_kind::var);

            return;
        }

        tc.add_const(src_loc_tk, reserved_names::foo_length,
                     folded_value::untyped(static_cast<int64_t>(*array_len)));
    }

    // the iterator steps to the next element and the counter by one, the loop
    // repeats until the counter is 'limit', a constant or a register
    auto advance_iteration(compile_toc& tc, const operand& iterator,
                           const operand& counter,
                           const size_t element_size_bytes,
                           const operand& limit,
                           const std::string_view loop_label) const -> void {

        // the step is listed below the continue label of the loop
        const size_t indent{tc.indent() + 2};

        machine& x{tc.machine()};

        // note: element sizes are limited by the variables that hold the arrays
        assert(element_size_bytes <= x.address_space_bytes());

        const type& default_type{tc.builtins().default_type()};

        x.add_subtract({tok(), indent}, arithmetic_operator::add, iterator,
                       operand::imm(element_size_bytes, default_type), {});

        x.add_subtract({tok(), indent}, arithmetic_operator::add, counter,
                       operand::imm(1, default_type), {});

        x.compare_and_branch({tok(), indent}, counter, limit,
                             {
                                 .operation{comparison_operator::not_equal},
                                 .destination{},
                                 .target{loop_label},
                                 .branch_on_true{true},
                             });
    }

    // the 'foo' header as one comment line, e.g. 'foo a, 2'
    auto comment_header(compile_toc& tc) const -> void {
        std::string header{trimmed_source(ident_)};

        if (count_) {
            header += ", " + trimmed_source(count_->count);
        }

        machine& x{tc.machine()};

        x.comment({tok(), tc.indent()}, "foo {}", header);
    }

    // what the counter runs up to: the array length without a count; a
    // constant count is checked against the length at compile time, another
    // count is held in a register and checked at run time like the count of
    // 'array_copy'
    [[nodiscard]] auto compile_limit(compile_toc& tc,
                                     const size_t element_count,
                                     machine::held_registers& held) const
        -> operand {

        const type& counter_type{tc.builtins().default_type()};

        if (not count_) {
            // e.g. 'i8[0x80000001]' on rv32i, whose last 'i' is 2^31
            // note: 'discarded_array_len' (0) wraps to -1, which fits
            if (not constant_arith::fits_width(
                    static_cast<int64_t>(element_count - 1), counter_type)) {

                const std::string message{
                    std::format("index 'i' of 'foo' over {} elements does "
                                "not fit {}, give a count",
                                element_count, in_quotes(counter_type.name())),
                };

                throw compile_error{ident_.tok(), message};
            }

            return operand::imm(element_count, counter_type);
        }

        const expr_any& count{count_->count};

        if (const std::optional<int64_t> value{count.constant_value(tc)}) {
            ident_.assert_count_in_bounds(tc, count.tok(), *value);
            return operand::imm(*value, counter_type);
        }

        const operand reg_count{
            held.alloc_scratch_register({count.tok(), tc.indent()},
                                        counter_type),
        };

        machine& x{tc.machine()};

        x.comment({count.tok(), tc.indent()}, "count {}",
                  trimmed_source(count));

        count.compile(tc, destination::of_register(reg_count));

        x.check_bounds({count.tok(), tc.indent()},
                       machine::bounds_range::up_to(reg_count, element_count));

        return reg_count;
    }

    // 'e', 'i' and 'n' are declared and the counter 'i' is returned, a
    // register or a variable in memory, as the machine prefers
    [[nodiscard]] auto declare_loop_names(compile_toc& tc,
                                          const ident_info& array_info,
                                          const operand& reg_iter,
                                          machine::held_registers& held) const
        -> operand {

        const machine& x{tc.machine()};

        const bool counter_in_memory{x.foo_counter_in_memory()};

        if (counter_in_memory) {
            add_loop_names(tc, array_info, at_address_register{reg_iter},
                           var_placement{});

            return tc.resolve_declared(tok(), reserved_names::foo_counter)
                .operand();
        }

        const operand reg_counter{
            held.alloc_scratch_register({tok(), tc.indent()},
                                        tc.builtins().default_type()),
        };

        add_loop_names(tc, array_info, at_address_register{reg_iter},
                       in_value_register{reg_counter});

        return reg_counter;
    }

    // 'e', 'i' and 'n' are declared during the parse so the block can name
    // them, the labels are made at the compile
    // note: called by the constructor after 'ident_' is made
    [[nodiscard]] auto parse_code(parse_toc& tc, tokenizer& tz) const
        -> stmt_block {

        const ident_info array_info{make_ident_info(tc, ident_)};

        // note: only a type parameter is in the way, a variable is hidden
        tc.assert_foo_names_not_type_params(tok());

        const parse_toc::scope_entry foo{
            tc,
            scope::loop({}, {}),
        };

        add_loop_names(tc, array_info, var_placement{}, var_placement{});

        return {tc, tz};
    }

    // the loop is tested at the end, so a run-time count of zero or less
    // skips it
    auto skip_empty_loop(compile_toc& tc, const operand& limit,
                         const std::string_view end_label) const -> void {

        // note: a limit in a register is a run-time count
        assert(count_);

        machine& x{tc.machine()};

        x.compare_and_branch({count_->count.tok(), tc.indent()}, limit,
                             operand::imm(0, tc.builtins().default_type()),
                             {
                                 .operation{comparison_operator::less_equal},
                                 .destination{},
                                 .target{end_label},
                                 .branch_on_true{true},
                             });

        tc.record_jump_to_loop_end();
    }

    //
    // statics
    //

    // the array after 'foo'; 'foo e in arr' is rejected, 'foo' names the
    // element 'e', while 'foo arr in = e' is a body that assigns 'in'
    [[nodiscard]] static auto parse_array(parse_toc& tc, tokenizer& tz)
        -> stmt_identifier {

        tokenizer probe{tz};

        const token first_tk{probe.next_token()};

        const bool is_element_named{
            first_tk.is_word() and probe.accept_word_token("in") and
                probe.next_token().is_word(),
        };

        if (is_element_named) {
            throw compile_error{first_tk,
                                "'foo' takes an array, e.g. 'foo arr {...}', "
                                "and names the element 'e', the index 'i' and "
                                "the length 'n'"};
        }

        return stmt_identifier::parse_whole_array(tc, tz);
    }

    // e.g. 'foo arr, len' visits the first 'len' elements
    [[nodiscard]] static auto parse_count(parse_toc& tc, tokenizer& tz)
        -> std::optional<count_part> {

        const std::optional<token> delim_tk{tz.accept_char_token(',')};

        if (not delim_tk) {
            return std::nullopt;
        }

        // e.g. 'foo a, { e = 1 }', like an 'if' without a condition
        if (tz.peek_char_after_whitespace() == '{') {
            throw compile_error{tz, "expected a count before '{'"};
        }

        return count_part{
            .delim_tk{*delim_tk},
            .count{
                tc,
                tz,
                tc.builtins().default_type(),
                literal_typing::from_destination,
            },
        };
    }
};
