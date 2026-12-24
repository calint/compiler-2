#pragma once

#include <algorithm>
#include <array>
#include <bit>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <expected>
#include <format>
#include <functional>
#include <limits>
#include <map>
#include <optional>
#include <ostream>
#include <ranges>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

#include "assembler.hpp"
#include "compile_error.hpp"
#include "operand.hpp"
#include "register_pool.hpp"
#include "source_files.hpp"
#include "token.hpp"
#include "type.hpp"

// what '--checks' turns on, one record for the program: the machine holds it
// with the checks its target cannot honor off ('machine::checks'), it emits
// 'check_bounds', 'check_frame_capacity' and 'check_stack_capacity' by it and
// reports the line by 'reports_line'; the front end reads it through
// 'toc::checks' for an operation that takes a 'runtime_check' and for the
// compile-time rules that follow a check, e.g. a constant that overflows
struct check_options {
    bool bounds_upper{};
    bool bounds_lower{};
    bool reports_line{};
    bool frame{};
    bool division{};
    bool shift{};
    bool overlap{};
    bool stack{};
    bool overflow{};

    // either bound
    [[nodiscard]] auto is_bounds() const -> bool {
        return bounds_upper or bounds_lower;
    }
};

// where an emitted instruction comes from: the source token the listing
// attributes it to and the indent it is written at
//
// note: passed by value for one emit call, or held by a record of one call
//       ('machine_rv32i::runtime_walk'); 'src_loc_tk' refers to a token of
//       the parsed program or of the caller, so a holder that outlives the
//       caller copies the token instead ('register_pool::allocation')
struct emit_site {
    // note: a constructor, so a temporary token binds, e.g. '{token{}, 0}'
    emit_site(const token& src_loc_tk_in, const size_t indent_in)
        : src_loc_tk{src_loc_tk_in}, indent{indent_in} {}

    std::reference_wrapper<const token> src_loc_tk;
    size_t indent{};
};

// the registers of the calls the target provides, see 'call_target'
struct target_call_names {
    // the descriptor or sector, the address and the count or size; 'exit'
    // takes the first
    std::array<std::string_view, 3> arguments{};
    // the count that 'read' and 'write' return
    std::string_view result;
};

// the facts of a target that the shared code and the front end read, one
// table per backend; a target that differs passes a copy with its change,
// e.g. the stack limit of a bare-metal machine
struct target_description {
    size_t address_size_bytes{};
    // the size of the address space; the data and variables, a type and
    // '--vars' stay below it
    size_t address_space_bytes{};
    // whether an access can add an index register to a base register, else
    // an indexed address is computed into a register by separate instructions
    bool has_indexed_addressing{};
    // the largest element size an indexed address scales by, a power of two
    size_t max_index_scale_bytes{};
    // above this count 'zero_padding' zeroes the whole instance, which is
    // then smaller than a zero per gap
    size_t max_padding_gaps_zeroed_one_by_one{};
    // the live scratch values from which the counter of an array loop is
    // kept in memory, none where it stays in a register
    std::optional<size_t> memory_counter_pressure_count;
    // of 'str.L.C' and 'init.L.C', e.g. a word lets copies to aligned
    // destinations use words
    size_t read_only_constant_alignment{};
    // the lowest address the stack may reach where no operating system stops
    // a program that overflows the stack: calls check that the stack has room
    // and a failure has a handler
    std::optional<size_t> stack_limit_address;
    std::string_view frame_base_register;
    std::string_view variables_base_register;
    // the register that carries the address of the receiver of a method call
    std::string_view receiver_register;
    // how far past the 'vars' label the variables base register points
    size_t variables_base_past_vars_bytes{};
    // the registers 'alloc_scratch_register' picks from, in the order it
    // tries them
    std::span<const std::string_view> scratch_registers;
    // the registers of the arguments and the result of 'read', 'write', the
    // sector functions and 'exit'
    target_call_names target_calls{};
    // the registers a failure that reports its line passes the line and the
    // exit code to 'machine::report_line_label_' in
    std::string_view report_line_register;
    std::string_view report_exit_code_register;
};

// what the front end emits through, and what every target shares: the
// registers with the variables and frame bases, the trace of their use and
// the routines, helpers and failure stubs the code uses; a backend supplies
// the instructions, the names of its registers and the order it picks scratch
// registers in; the public interface by group:
//
//   lifecycle      in the order of a compile: 'start', 'begin_noinline_body'
//                  and 'end_noinline_body' for each body
//                  ('stmt_def_func'; 'begin_dry_run_body' for one that is
//                  only checked), 'emit_runtime',
//                  'emit_read_only_constants', 'begin_data',
//                  'reserve_variables', 'finish', 'write_assembly', and
//                  'remove_image' when the output fails after it
//   data           'data_alignment', 'define_constant', 'emit_data_array',
//                  'emit_string_data', 'emit_zero_data'
//   registers      'held_registers' (the registers a front-end step
//                  holds, scratch or named), 'receiver_register',
//                  'register_view'
//   operations     'add_subtract', 'multiply', 'divide', 'shift', 'bitwise',
//                  'unary', 'zero', 'zero_padding', 'copy_value',
//                  'store_bytes', 'address_of', 'scale_index';
//                  bulk by a constant size
//                  'copy_block', 'memory_equal', by a run-time count
//                  'copy_elements', 'equal_elements'
//   control        'label', 'branch', 'compare_and_branch', 'call_function',
//                  'call_target', 'return_function', 'exit'
//   checks         'checks' (what '--checks' turns on, each check emits
//                  nothing when its option is off), 'check_bounds',
//                  'check_frame_capacity'; 'call_function' checks the stack
//   versions       'emit_most_efficient', 'dry_run', 'is_dry_run'
//   comments       'comment'
//   target         'builtins', 'default_type', 'address_size_bytes',
//                  'has_indexed_addressing', 'can_lower_index_scale',
//                  'address_space_bytes', 'sector_size_bytes',
//                  'foo_counter_in_memory', 'frame_base_register',
//                  'variables_base_register', 'variables_base_past_vars_bytes',
//                  'exit_code_register'
//   reports        'register_peak_report', 'register_trace_scope',
//                  'separate_report', 'statistics';
//                  the queries of the register report are private, for
//                  'register_reporter'
class machine {
  public:
    // which of two versions of the same code 'emit_most_efficient' keeps: the
    // smaller, also inside a version with 'nested', or to test the other
    // version too, the first or the last; 'last' also inside a version
    enum class kept_version : uint8_t { smaller, nested, first, last };

    // a built-in the target provides as a routine
    enum class target_call : uint8_t {
        read,
        write,
        sector_read,
        sector_write,
    };

    // receives an address while the registers that built it are allocated
    using address_use = std::function_ref<void(const operand& address)>;

    // emits one address of a bulk operation: 'preferred' a register the
    // address may be built in, none when the backend has none to offer
    using address_emitter = std::function<void(
        const std::optional<operand>& preferred, address_use use)>;

    // whether an operation may overwrite a register operand, e.g. a scratch
    // register that holds a factor and is freed after the operation; a factor
    // it may overwrite is a register of the type of the product
    enum class factor_use : uint8_t { read_only, may_overwrite };

    using frame_kind = register_trace::frame_kind;

    // the arrays of an operation on elements by a run-time count: 'first' and
    // 'second' emit the addresses, then 'emit_count' compiles the element
    // count into the register it is given, in the order of the arguments;
    // 'alignment' is the alignment known for both
    struct elements_request {
        size_t element_size_bytes{};
        size_t alignment{};
        address_emitter first;
        address_emitter second;
        std::function<void(const operand& count_register)> emit_count;
    };

    // a check of an operation at run time: enabled, a failure jumps to the
    // failure handler of the check, which reports the line when
    // 'check_options::reports_line'; the operation that takes it tells what
    // fails
    struct runtime_check {
        bool enabled{};
    };

    // what the command line chooses for the target, a target reads what it
    // has, e.g. only the bare-metal ones a stack
    struct target_options {
        // the jump optimizations of 'assembler::optimize', off with '--nopt'
        bool optimize_jumps{};
        kept_version kept{kept_version::smaller};
        // the use of registers is kept for 'register_peak_report'
        bool register_report{};
        // the image of the sd card on targets with an operating system
        std::string sd_card_file_name;
        // the image that the rv32i targets write
        std::string binary_file_name;
        // the stack of the bare-metal targets
        size_t stack_size_bytes{};
        // the memory of 'rv32i-fpga'
        size_t memory_size_bytes{};
        // '--checks', see 'machine::checks'
        check_options checks{};
    };

    // what the output measured, see 'statistics'
    struct output_statistics {
        assembler::optimization_counts optimizations{};
        std::vector<assembler::function_summary> noinline_functions;
        size_t max_scratch_registers{};
        size_t instruction_count{};
    };

    // what 'compare_and_branch' does with 'lhs operation rhs'; a negated
    // condition passes the negated operator, e.g. 'not a < b' is 'a >= b'
    struct comparison_action {
        comparison_operator operation{comparison_operator::equal};

        // a 'bool' that receives 0 or 1, empty skips storing
        operand destination;

        // branch label, empty skips branching
        std::string_view target;

        // branch when the comparison holds, otherwise when it does not
        bool branch_on_true{};

        // the comparison the branch is taken on
        [[nodiscard]] auto branched_operation() const -> comparison_operator {
            return branch_on_true ? operation : negated(operation);
        }
    };

    // what a bounds check compares with 'array_count' elements: an index, a
    // range 'start + count', or one value of a range whose other part is
    // constant; a range and its value may end at the end of the array, an
    // index may not
    struct bounds_range {
        // the index, the count alone or the start of the range
        operand checked;
        // the count of a range, none otherwise
        std::optional<operand> count;
        // 'checked' is known not to be negative, e.g. a start checked by the
        // walk of its address
        bool checked_lower_checked{};
        // the count, if any, is known not to be negative, e.g. checked for the
        // first array of a copy
        bool count_lower_checked{};
        // the limit of the value tested: the array length, less the constant
        // part of a range ('up_to')
        size_t array_count{};
        // the value tested may equal the limit: a count, a start or the end
        // 'checked + count' of a range, unlike an index
        bool allow_end{};

        //
        // statics
        //

        [[nodiscard]] static auto index(const operand& index,
                                        const size_t array_count)
            -> bounds_range {

            return {
                .checked{index},
                .count{},
                .checked_lower_checked{},
                .count_lower_checked{},
                .array_count{array_count},
                .allow_end{},
            };
        }

        // the check of 'count' elements from 'start', each a register or an
        // immediate when constant, none when both are constant
        [[nodiscard]] static auto of_range(const operand& start,
                                           const operand& count,
                                           const size_t array_count)
            -> std::optional<bounds_range> {

            if (start.is_immediate() and count.is_immediate()) {
                return std::nullopt;
            }

            if (count.is_immediate()) {
                return up_to(start, remaining_count(count, array_count));
            }

            if (start.is_immediate()) {
                return up_to(count, remaining_count(start, array_count));
            }

            return range(start, count, array_count);
        }

        // a count or a start that may reach 'limit', the array count less
        // the constant other part of its range, e.g. a count alone
        [[nodiscard]] static auto up_to(const operand& value,
                                        const size_t limit) -> bounds_range {

            return {
                .checked{value},
                .count{},
                .checked_lower_checked{},
                .count_lower_checked{},
                .array_count{limit},
                .allow_end{true},
            };
        }

      private:
        //
        // statics
        //

        // a run-time start and a run-time count
        [[nodiscard]] static auto range(const operand& start,
                                        const operand& count,
                                        const size_t array_count)
            -> bounds_range {

            return {
                .checked{start},
                .count{count},
                .checked_lower_checked{},
                .count_lower_checked{},
                .array_count{array_count},
                .allow_end{true},
            };
        }

        // the elements past the constant part of a range
        [[nodiscard]] static auto remaining_count(const operand& constant_part,
                                                  const size_t array_count)
            -> size_t {

            const int64_t value{constant_part.immediate()};

            // note: a constant start or count is at most the length, rejected
            //       at compile time otherwise

            assert(value >= 0 and std::cmp_less_equal(value, array_count));

            return array_count - static_cast<size_t>(value);
        }
    };

    // read-only bytes at 'label'
    struct read_only_constant {
        std::string label;
        std::string bytes;
    };

  private:
    // what compiling a version of code changes in the machine, and the mode
    // of a dry run, which 'version_scope' puts back with it
    struct version_state {
        // the indexes are those of the names of the backend, see
        // 'register_index_of'
        register_pool registers;
        // the inlined calls being compiled and what the registers held
        register_trace trace;
        // the most registers allocated as scratch at once, without those an
        // instruction names, which the register report counts
        size_t max_scratch_registers{};
        // the routines, helpers and failure handlers the code uses, by label;
        // emitted after the code, see 'mark_used'; a handler that reports the
        // line is in 'failure_locations_' instead
        std::set<std::string, std::less<>> used_routines;
        // inside 'dry_run': nothing is kept, so no comment is built
        bool is_dry_run{};
        // the local labels of the backend numbered so far, see
        // 'next_local_label_number'
        size_t local_label_count{};
    };

    // saved before a version and put back after it, see 'version_scope'
    version_state state_{};
    // for the register report; not in 'version_state', which would copy an
    // entry per callee for each version
    register_call_log call_log_;

  public:
    // the registers allocated while it lives belong to the call it names in
    // the register trace, see 'register_peak_report'; it ends the frame of
    // the trace when it goes out of scope, an error leaves it too
    class register_trace_scope final {
        machine& machine_;

      public:
        register_trace_scope(machine& backend, const token& call_site_tk,
                             std::string name, const frame_kind kind)
            : machine_{backend} {

            backend.state_.trace.begin_frame(call_site_tk, std::move(name),
                                             kind);
        }

        register_trace_scope(const register_trace_scope&) = delete;
        register_trace_scope(register_trace_scope&&) = delete;
        auto operator=(const register_trace_scope&)
            -> register_trace_scope& = delete;
        auto operator=(register_trace_scope&&)
            -> register_trace_scope& = delete;

        ~register_trace_scope() {
            register_trace::frame ended{machine_.state_.trace.end_frame()};

            if (machine_.options().register_report) {
                machine_.call_log_.add_frame(std::move(ended));
            }
        }
    };

    // the registers a front-end step allocates and holds until it ends: the
    // scratch registers of its operands, e.g. the address registers of a
    // path, and a register it needs by name, e.g. that of the exit code; it
    // frees them in reverse when it goes out of scope, each at the site of
    // its allocation, and what was allocated after them is freed by then; like
    // 'operation_scope' for the backend, but it frees only what was added to
    // it
    //
    // note: an error leaves the registers allocated: a version or a dry run
    //       that catches it puts the state back, any other error stops the
    //       compile
    class held_registers final {
        machine& machine_;
        int uncaught_at_start_{};
        std::vector<operand> registers_;

      public:
        explicit held_registers(machine& backend)
            : machine_{backend},
              uncaught_at_start_{std::uncaught_exceptions()} {}

        held_registers(const held_registers&) = delete;
        held_registers(held_registers&&) = delete;
        auto operator=(const held_registers&) -> held_registers& = delete;
        auto operator=(held_registers&&) -> held_registers& = delete;

        ~held_registers() {
            // note: an error unwinds through scopes that already put the pool
            //       back, e.g. the 'operation_scope' of a bulk operation frees
            //       the start register that 'held_start::holder' of
            //       'bulk_operands.hpp' still holds

            if (std::uncaught_exceptions() > uncaught_at_start_) {
                return;
            }

            free();
        }

        // a register that the calling convention fixes, held until the scope
        // ends or 'free'
        [[nodiscard]] auto
        alloc_named_register(const emit_site site,
                             const std::string_view register_name,
                             const type& type_ref) -> operand {

            const operand reg{
                machine_.alloc_named_register(site, register_name, type_ref),
            };

            registers_.push_back(reg);

            return reg;
        }

        // a scratch register held until the scope ends or 'free'
        [[nodiscard]] auto alloc_scratch_register(const emit_site site,
                                                  const type& type_ref)
            -> operand {

            const operand reg{
                machine_.alloc_scratch_register(site, type_ref),
            };

            registers_.push_back(reg);

            return reg;
        }

        // frees the registers in reverse, they are the top of the pool; also
        // before the scope ends, e.g. before a call that would save them as
        // live
        auto free() -> void {
            for (const operand& reg : registers_ | std::views::reverse) {
                const register_pool::allocation& entry{
                    machine_.state_.registers.top(),
                };

                // note: the backend frees its own registers by name, the
                //       registers are the top of the pool

                assert(entry.holder != register_pool::holder_kind::backend);
                assert(entry.index == machine_.pool_index(reg.register_name()));

                machine_.pop_allocation();
            }

            registers_.clear();
        }

        [[nodiscard]] auto registers() const -> std::span<const operand> {
            return registers_;
        }
    };

  private:
    // a failure that reports its line, see 'failure_target'
    struct failure_location {
        // 'failure_handler::label' of the handler of the check
        std::string_view handler_label;
        size_t file_ix{};
        size_t line{};
    };

    // in the order they are marked; not in 'version_state', which each version
    // copies: 'version_scope' drops those its version added
    std::vector<failure_location> failure_locations_;

    target_description target_{};
    source_locations locations_;
    builtin_type_set builtins_;
    // the assembler member of the backend
    std::reference_wrapper<assembler> output_;
    target_options options_;

    // the state before a version, put back when the scope ends, also when an
    // error unwinds; a version that is kept is given its end state again
    // ('emit_most_efficient'), a dry run is not ('dry_run')
    class version_scope final {
        machine& machine_;
        version_state start_{};
        size_t failures_start_{};
        register_call_log::position calls_start_{};

      public:
        explicit version_scope(machine& backend)
            : machine_{backend}, start_{backend.state_},
              failures_start_{backend.failure_locations_.size()},
              calls_start_{backend.call_log_.length()} {}

        version_scope(const version_scope&) = delete;
        version_scope(version_scope&&) = delete;
        auto operator=(const version_scope&) -> version_scope& = delete;
        auto operator=(version_scope&&) -> version_scope& = delete;

        ~version_scope() {
            machine_.state_ = std::move(start_);
            machine_.failure_locations_.resize(failures_start_);
            machine_.call_log_.truncate(calls_start_);
        }

        // the calls logged since the scope began, given back by a kept
        // version
        [[nodiscard]] auto added_calls() const -> register_call_log {
            return machine_.call_log_.added_since(calls_start_);
        }

        // the failures marked since the scope began, given back by a kept
        // version
        [[nodiscard]] auto added_failures() const
            -> std::vector<failure_location> {

            const std::span<const failure_location> added{
                std::span{machine_.failure_locations_}.subspan(failures_start_),
            };

            return {added.begin(), added.end()};
        }
    };

    // the lines of a compiled version with the state it ended in
    struct compiled_version {
        assembler::captured_lines lines;
        version_state end_state{};
        std::vector<failure_location> failures;
        register_call_log calls;
    };

    // a version, or when it fails with an error that depends on the code
    // compiled what it ran out of, e.g. "registers", for the comment of the
    // choice
    using version_result = std::expected<compiled_version, std::string_view>;

    // the version 'emit_most_efficient' keeps and the comment of why
    struct version_choice {
        bool keeps_first{};
        std::string comment;
    };

    // how a constant factor multiplies, decided at its width
    enum class factor_kind : uint8_t {
        one,
        // all low bits set
        minus_one,
        power_of_two,
        other,
    };

    // the lines of the failures in each file, with '--checks=line'
    using failure_lines = std::map<size_t, std::set<size_t>>;

  protected:
    using section = assembler::section;

    // the result of a comparison of two arrays or two instances, 'alignment'
    // is the alignment known for both
    struct equality_request {
        size_t alignment{};
        operand dst;
        // 'dst' receives 1 when they differ, else when they are equal
        bool inverted{};
    };

    // keeps the registers of its operands, and the base and index registers
    // of memory operands, from being picked for scratch while an operation is
    // lowered. on exit, also while an exception unwinds, it frees the
    // registers allocated within the scope and restores what was protected.
    // it restores allocator bookkeeping only, not register values, and what
    // was allocated before the scope must not be freed within it
    //
    // note: the front end holds the registers of its operands, but not those
    //       of the source of 'copy_value' and of the receiver address of
    //       'call_function'; protecting keeps these, and the registers the
    //       backend writes by name, e.g. 'a0' of a helper call, so an
    //       operation of held operands may leave it out, e.g. 'copy_block'
    //       of x86_64
    class operation_scope final {
        machine& machine_;
        uint32_t saved_mask_{};
        size_t saved_count_{};

      public:
        // protects nothing, only frees what is allocated while it lives
        explicit operation_scope(machine& backend)
            : machine_{backend},
              saved_mask_{backend.state_.registers.unavailable_mask()},
              saved_count_{backend.state_.registers.allocations().size()} {}

        operation_scope(machine& backend, const operand& value)
            : operation_scope{backend} {

            protect(value);
        }

        operation_scope(machine& backend, const operand& dst,
                        const operand& src)
            : operation_scope{backend} {

            protect(dst);
            protect(src);
        }

        operation_scope(const operation_scope&) = delete;
        operation_scope(operation_scope&&) = delete;
        auto operator=(const operation_scope&) -> operation_scope& = delete;
        auto operator=(operation_scope&&) -> operation_scope& = delete;

        ~operation_scope() {
            register_pool& pool{machine_.state_.registers};

            assert(pool.allocations().size() >= saved_count_);

            while (pool.allocations().size() > saved_count_) {
                machine_.pop_allocation();
            }

            pool.restore_unavailable(saved_mask_);
        }

        // a register for the value of 'src': the first in the scratch order
        // that is free or a register of the address 'src' that was free when
        // the scope began; the caller has given those up, so they are dead
        // once 'src' is read, e.g. the index of 'b[j]' in 'a[i] = b[j]'
        //
        // note: the registers of the destination are held by the caller, it
        //       writes the destination after the scope reads 'src'
        [[nodiscard]] auto alloc_load_register(const emit_site site,
                                               const type& type_ref,
                                               const operand& src) const
            -> operand {

            assert(src.is_memory());

            const uint32_t address{machine_.registers_mask(src)};

            return machine_.alloc_scratch_register(site, type_ref,
                                                   address & ~saved_mask_);
        }

        // the registers of 'value' are not picked for scratch until the scope
        // ends
        auto protect(const operand& value) -> void {
            machine_.state_.registers.protect(machine_.registers_mask(value));
        }
    };

    // what a backend emits for a bounds check, decided by 'check_bounds' from
    // its options and operands
    struct bounds_plan {
        // the values tested for a negative sign, in order
        std::vector<operand> sign_tested;
        // the range is compared with the array count, unless every index is
        // below it
        bool upper{};
        // the lower bound is checked or covered, so the upper compare is
        // unsigned
        bool lower_checked{};
    };

    // a constant factor of 'multiply' at its width, see 'classify_factor'
    struct constant_factor {
        factor_kind kind{};
        // the factor with the bits above the width cleared
        uint64_t multiplier{};
        // the shift count of a power of two
        int shift{};
    };

    // the handler of a failed check prints 'panic: NAME' and exits; one that
    // 'takes_line' prints the line of the failure with '--checks=line'
    struct failure_handler {
        std::string_view label;
        std::string_view name;
        // the comment above it in the listing
        std::string_view comment;
        bool takes_line{};
        // the status the program exits with, one per handler, the same on
        // every target
        int exit_code{};
    };

  public:
    // 'files' locate the tokens of comments; 'output' is not used here, the
    // backend constructs it after the base
    machine(const source_files& files, const target_options& options,
            const target_description& target, assembler& output)
        : target_{target}, locations_{files}, output_{output},
          options_{options} {

        // a check the target cannot honor is off, e.g. x86_64 has no stack
        // bound
        options_.checks.stack = options.checks.stack and is_stack_bounded();
    }

    machine(const machine&) = delete;
    machine(machine&&) = delete;
    auto operator=(const machine&) -> machine& = delete;
    auto operator=(machine&&) -> machine& = delete;

    virtual ~machine() = default;

    // the unit of the shifts that take a byte out of a value
    static constexpr size_t bits_per_byte{
        std::numeric_limits<unsigned char>::digits,
    };

  protected:
    // 'read' serves only standard input and 'write' standard output and
    // standard error, see 'emit_io_routines'
    static constexpr int stdin_descriptor_{0};
    static constexpr int stdout_descriptor_{1};
    // a failed check prints its message, the 'panic: ...' of its handler, to
    // this descriptor and exits with the code of its handler
    static constexpr int stderr_descriptor_{2};
    // what 'read' and 'write' return for a descriptor they do not serve, the
    // negated 'EBADF' of linux
    static constexpr int bad_descriptor_{-9};

    // the descriptors that 'write' serves
    static constexpr int write_served_count_{2};

    // note: the check of 'write' is one unsigned comparison of the descriptor
    //       less 'stdout_descriptor_' with 'write_served_count_'

    static_assert(stderr_descriptor_ == stdout_descriptor_ + 1);

    // the sector size of the sd card of every target
    static constexpr size_t card_sector_size_bytes_{512};

    // the alignment of the data section and of the variables after it, the
    // same on every target
    static constexpr size_t data_alignment_{16};

    // the labels of the sections of the program's data and variables
    static constexpr std::string_view data_label_{"dat"};
    static constexpr std::string_view data_end_label_{"dat.end"};
    static constexpr std::string_view variables_label_{"vars"};
    static constexpr std::string_view variables_end_label_{"vars.end"};

    // the routines of every target, emitted after the code when it uses them,
    // see 'emit_used_routines'

    // ends the program with the code in 'exit_code_register'
    static constexpr std::string_view exit_label_{"baz_exit"};
    // prints the line in 'report_line_register' and exits with the code in
    // 'report_exit_code_register', see 'emit_failure_handler'
    static constexpr std::string_view report_line_label_{"baz_report_line"};
    // 'read' and 'write', which serve only the descriptors of
    // 'emit_io_routines'
    static constexpr std::string_view read_label_{"baz_read"};
    static constexpr std::string_view write_label_{"baz_write"};
    static constexpr std::string_view sector_read_label_{"baz_sector_read"};
    static constexpr std::string_view sector_write_label_{"baz_sector_write"};

    // the handlers of the failed checks, a check site passes its entry, so
    // the label, the name and whether it takes the line come together
    static constexpr failure_handler bounds_failure_{
        .label{"baz_bounds_panic"},
        .name{"bounds"},
        .comment{"bounds failure handler (--checks=upper or --checks=lower)"},
        .takes_line{true},
        .exit_code{255},
    };
    static constexpr failure_handler division_failure_{
        .label{"baz_division_panic"},
        .name{"division"},
        .comment{"division failure handler (--checks=division)"},
        .takes_line{true},
        .exit_code{253},
    };
    static constexpr failure_handler frame_overflow_failure_{
        .label{"baz_frame_overflow"},
        .name{"frame overflow"},
        .comment{"frame overflow handler (--checks=frame)"},
        .takes_line{false},
        .exit_code{254},
    };
    static constexpr failure_handler overflow_failure_{
        .label{"baz_overflow_panic"},
        .name{"overflow"},
        .comment{"overflow failure handler (--checks=overflow)"},
        .takes_line{true},
        .exit_code{249},
    };
    static constexpr failure_handler overlap_failure_{
        .label{"baz_overlap_panic"},
        .name{"overlap"},
        .comment{"overlap failure handler (--checks=overlap)"},
        .takes_line{true},
        .exit_code{251},
    };
    static constexpr failure_handler shift_failure_{
        .label{"baz_shift_panic"},
        .name{"shift"},
        .comment{"shift failure handler (--checks=shift)"},
        .takes_line{true},
        .exit_code{252},
    };
    static constexpr failure_handler stack_overflow_failure_{
        .label{"baz_stack_overflow"},
        .name{"stack overflow"},
        .comment{"stack overflow handler (--checks=stack)"},
        .takes_line{false},
        .exit_code{250},
    };

    // in the order they are emitted after the code
    static constexpr std::array<failure_handler, 7> failure_handlers_{
        frame_overflow_failure_, division_failure_,       overlap_failure_,
        overflow_failure_,       stack_overflow_failure_, shift_failure_,
        bounds_failure_,
    };

    // a failed sector read or write jumps to it, the sector routines emit it,
    // see 'emit_sector_routines'
    static constexpr failure_handler sd_card_failure_{
        .label{"baz_sd_card_panic"},
        .name{"sd card"},
        .comment{"sd card failure handler (sector_read or sector_write)"},
        .takes_line{false},
        .exit_code{248},
    };

    // a panic is told by its exit code alone, e.g. by a script
    static_assert([] -> bool {
        std::array<int, failure_handlers_.size() + 1> codes{
            sd_card_failure_.exit_code,
        };

        for (size_t i{}; i < failure_handlers_.size(); ++i) {
            codes.at(i + 1) = failure_handlers_.at(i).exit_code;
        }

        std::ranges::sort(codes);

        return std::ranges::adjacent_find(codes) == codes.end();
    }());

  public:
    //
    // virtual methods
    //

    // an enabled check makes a signed result that does not fit the width of
    // 'dst' jump to the overflow failure handler, also in 'multiply' and
    // 'unary'; a constant 'src' that keeps 'dst', e.g. an added 0, is folded
    // away by the front end, also for 'bitwise'
    virtual auto add_subtract(const emit_site site,
                              const arithmetic_operator operation,
                              const operand& dst, const operand& src,
                              const runtime_check& check) -> void = 0;

    // 'dst', a register or memory, receives the address of the memory operand
    // 'address', e.g. a frame slot receives the address of an argument
    virtual auto address_of(const emit_site site, const operand& dst,
                            const operand& address) -> void = 0;

    // 'dst' becomes 'dst' and, or, xor 'src', neither a 'bool'; 'src' may be
    // an immediate or wider, from the argument of a conversion
    virtual auto bitwise(const emit_site site,
                         const arithmetic_operator operation,
                         const operand& dst, const operand& src) -> void = 0;

    // an unconditional jump to the label 'target'
    virtual auto branch(const size_t indent, const std::string_view target)
        -> void = 0;

    // compares at the width of 'lhs', which is not an immediate; 'rhs' is not
    // wider, a constant fits that width
    virtual auto compare_and_branch(const emit_site site, const operand& lhs,
                                    const operand& rhs,
                                    const comparison_action& action)
        -> void = 0;

    // 'size_bytes' is not 0, 'alignment' is the alignment known for both
    // addresses, whose registers the caller holds; the copy goes up from the
    // lowest address, so the blocks may be the same, apart or overlap with
    // 'dst' below 'src', e.g. 'array_copy(a[1], a, n)'; without the 'overlap'
    // check 'dst' may start inside 'src', e.g. 'array_copy(a, a[1], n)', and
    // the result follows the part widths of the target (README chapter 8)
    virtual auto copy_block(const emit_site site, const operand& dst,
                            const operand& src, const size_t size_bytes,
                            const size_t alignment) -> void = 0;

    // the elements of the first array of the request are copied to the
    // second; an enabled 'overlap' check makes a copy where the destination
    // starts inside the source jump to the overlap failure handler
    virtual auto copy_elements(const emit_site site,
                               const elements_request& request,
                               const runtime_check& overlap) -> void = 0;

    // a 'src' narrower than 'dst' is sign extended, a wider one loses its
    // high bits; the source of an arithmetic operation is read the same way;
    // the caller may have freed the registers of the address 'src', not those
    // of 'dst'
    virtual auto copy_value(const emit_site site, const operand& dst,
                            const operand& src) -> void = 0;

    // 'dst' holds the dividend and receives the quotient or the remainder;
    // an enabled check makes a zero divisor, and the minimum of the type of
    // 'dst' divided by -1, jump to the division failure handler
    virtual auto divide(const emit_site site,
                        const arithmetic_operator operation, const operand& dst,
                        const operand& divisor, const runtime_check& check)
        -> void = 0;

    // the elements of the two arrays of the request are compared at the
    // width their alignment allows and the result, 1 when they are equal,
    // goes to 'dst'
    virtual auto equal_elements(const emit_site site,
                                const elements_request& request,
                                const operand& dst) -> void = 0;

    // compares 'size_bytes', not 0, at the addresses 'lhs' and 'rhs', whose
    // registers the caller holds, and puts 1 into the destination of the
    // request when they are equal, when they differ if it is 'inverted'
    virtual auto memory_equal(const emit_site site, const size_t size_bytes,
                              const operand& lhs, const operand& rhs,
                              const equality_request& request) -> void = 0;

    // removes the image that 'write_assembly' wrote, so a compile that fails
    // after it leaves none; a backend without an image has nothing to remove
    virtual auto remove_image() const -> void {}

    // the return of a noinline body to its caller, at a 'return' or the end
    // of the body; the caller restores the registers it saved, a backend that
    // saved the return address restores it here
    virtual auto return_function(const size_t indent) -> void = 0;

    // an enabled check makes a count below zero or not below the width of the
    // type of 'dst' jump to the shift failure handler; a constant count is
    // above 0 and below that width
    virtual auto shift(const emit_site site,
                       const arithmetic_operator operation, const operand& dst,
                       const operand& count, const runtime_check& check)
        -> void = 0;

    // stores constant 'bytes', 'add_constant' adds the read-only data the
    // backend lays them out in and returns its label; it is called only when
    // the bytes are not stored with immediates
    virtual auto store_bytes(
        const emit_site site, const std::string_view bytes, const operand& dst,
        const size_t alignment,
        const std::function_ref<std::string(std::string_view)> add_constant)
        -> void = 0;

    // negates or complements 'dst' in place; 'check' tests a negation of the
    // minimum of the width
    virtual auto unary(const emit_site site,
                       const arithmetic_operator operation, const operand& dst,
                       const runtime_check& check) -> void = 0;

    // writes the lines buffered from 'start', and the image of a target that
    // has one; an image that cannot be written is an error
    virtual auto write_assembly(std::ostream& os) -> void = 0;

    // 'size_bytes' is not 0, 'alignment' is the alignment known for 'dst'
    virtual auto zero(const emit_site site, const operand& dst,
                      const size_t size_bytes, const size_t alignment)
        -> void = 0;

    //
    // class methods
    //

    [[nodiscard]] auto address_size_bytes() const -> size_t {
        return target_.address_size_bytes;
    }

    [[nodiscard]] auto address_space_bytes() const -> size_t {
        return target_.address_space_bytes;
    }

    // starts the data section, after the code and every routine it uses
    auto begin_data() -> void {
        assembler& output{output_.get()};

        output.add_separator_newline();
        output.switch_section(section::data);
        output.align(data_alignment_);
        output.label(0, data_label_);
    }

    // the body of a function that a dry run checks starts from the registers
    // of a 'noinline' body, the backend's own: the variables base, held from
    // 'start', and the frame base, held by 'begin_noinline_body'; so the
    // registers that the code around the dry run holds do not make it run
    // out; the dry run puts them back
    auto begin_dry_run_body() -> void {
        assert(state_.is_dry_run);

        state_.registers = {};
        reserve_backend_register(variables_base_register());
        reserve_backend_register(frame_base_register());
    }

    // the code emitted up to 'end_noinline_body' is a body of 'function':
    // its 'body_label', the frame base held and the entry code
    // ('emit_frame_entry'), whose exit is 'return_function'
    auto begin_noinline_body(std::string function,
                             const std::string& body_label) -> void {

        assembler& output{output_.get()};

        output.begin_body(std::move(function), body_label);
        output.label(0, body_label);

        // note: a body starts and ends with no scratch register held
        assert(state_.registers.scratch_count() == 0);

        reserve_backend_register(frame_base_register());
        emit_frame_entry();
    }

    // the types of the language, also of the front end
    [[nodiscard]] auto builtins() const -> const builtin_type_set& {
        return builtins_;
    }

    // 'receiver_address' is the address the callee finds in
    // 'receiver_register', none when the register is not used; 'name' is the
    // callee's for the register report; the stack capacity is checked for
    // the registers the call saves
    auto call_function(const emit_site site, const std::string_view name,
                       const std::string_view label,
                       const operand& frame_address,
                       const std::optional<operand>& receiver_address) -> void {

        assert(frame_address.is_memory());
        assert(frame_address.index_register().empty());

        assert(frame_address.base_register() == frame_base_register() or
               frame_address.base_register() == variables_base_register());

        // the callee may use every register but the variables base, so every
        // other register allocated at the call is saved, e.g. the frame base
        // of a noinline caller
        // todo: a register held only for the result is saved too, e.g. the
        //       one the load of the result overwrites after the call
        const std::vector<std::string_view> saved{registers_saved_by_call()};

        if (options_.register_report) {
            call_log_.add_noinline_call({
                .call_site_tk{site.src_loc_tk},
                .name{std::string{name}},
                .saved{saved.size()},
            });
        }

        check_stack_capacity(site, saved.size(), receiver_address);

        if (not saved.empty()) {
            comment(site, "before call: save allocated registers");
        }

        save_call_registers(site.indent, saved);
        load_receiver_address(site, receiver_address);

        comment(site, "set function frame base");

        // a far frame address is lowered through a scratch register, which
        // must not be the loaded receiver register
        const operation_scope receiver_kept{
            *this,
            make_register_operand(receiver_register(), default_type()),
        };

        address_of(site,
                   make_register_operand(frame_base_register(), default_type()),
                   frame_address);

        emit_call(site.indent, label);

        if (not saved.empty()) {
            comment(site, "after call: restore saved registers");
        }

        restore_call_registers(site.indent, saved);
    }

    // a call of 'read', 'write', 'sector_read' or 'sector_write':
    // 'emit_arguments' compiles the arguments into the registers it is given,
    // in their order, and 'use_result' takes the count that 'read' and
    // 'write' return, it is not called for a sector function; the registers
    // are held for the call only; a sector is its value modulo 2^32 (x86_64
    // panics outside -2^31 to 2^32 - 1), the size of a sector transfer is
    // 'sector_size_bytes', a sector past the end of the card panics where the
    // target can tell
    auto
    call_target(const emit_site site, const target_call function,
                const std::function_ref<void(std::span<const operand> args)>
                    emit_arguments,
                const std::function_ref<void(const operand& result)> use_result)
        -> void {

        const operation_scope call{*this};

        std::vector<operand> args;
        args.reserve(target_.target_calls.arguments.size());
        for (const std::string_view name : target_.target_calls.arguments) {
            args.push_back(alloc_named_register(site, name, default_type()));
        }

        emit_arguments(args);

        const bool is_sector{
            function == target_call::sector_read or
                function == target_call::sector_write,
        };

        if (is_sector) {
            emit_target_call(site, function);
            return;
        }

        const operand result{alloc_target_call_result(site)};

        emit_target_call(site, function);

        use_result(result);
    }

    // whether a memory operand may scale its index by 'size_bytes', which the
    // addressing mode encodes or the lowering of the address shifts by
    [[nodiscard]] auto can_lower_index_scale(const size_t size_bytes) const
        -> bool {

        return std::has_single_bit(size_bytes) and
               size_bytes <= target_.max_index_scale_bytes;
    }

    // jumps to the bounds failure handler when 'range' is outside its array,
    // by the bounds that '--checks' turns on
    auto check_bounds(const emit_site site, const bounds_range& range) -> void {
        const check_options& checks{options_.checks};

        if (not checks.is_bounds()) {
            return;
        }

        // note: an index and a count are values of the default type in
        //       registers

        assert(range.checked.is_register() and
               range.checked.type_ref().size_bytes() ==
                   default_type().size_bytes());

        assert(not range.count or (range.count->is_register() and
                                   range.count->type_ref().size_bytes() ==
                                       default_type().size_bytes()));

        comment(site, "bounds check begin");

        // an index is at most the largest value of the default type, so it is
        // below a larger count; a negative one is left to the lower check
        const bool upper_compared{
            checks.bounds_upper and
                (range.count or range.array_count <= default_signed_max()),
        };

        const bounds_plan plan{
            .sign_tested{lower_bound_tests(site, range, upper_compared)},
            .upper{upper_compared},
            .lower_checked{checks.bounds_lower},
        };

        // note: the scratch registers of the check are freed after the end
        //       comment

        const operation_scope scope{*this};

        emit_bounds_check(site, range, plan);

        if (checks.bounds_upper and not upper_compared) {
            comment(site, "upper bound: a {}-bit index is below the count",
                    default_type().size_bits());
        }

        comment(site, "bounds check end");
    }

    // jumps to the frame overflow handler when the callee frame at
    // 'frame_address' does not fit in the variables; 'frame_size_label' is the
    // assembler constant of its size, defined after the body
    auto check_frame_capacity(const emit_site site,
                              const operand& frame_address,
                              const std::string_view frame_size_label) -> void {

        if (not options_.checks.frame) {
            return;
        }

        assert(frame_address.is_memory());
        assert(frame_address.index_register().empty());

        comment(site, "frame capacity check begin");

        comment(site, "callee storage starts after the caller's storage ({})",
                frame_address.address_text());

        // note: the scratch registers of the check are freed after the end
        //       comment

        const operation_scope scope{*this};

        emit_frame_capacity_check(site, frame_address, frame_size_label);

        comment(site, "frame capacity check end");
    }

    // what '--checks' turns on, with the checks the target cannot honor off
    [[nodiscard]] auto checks() const -> const check_options& {
        return options_.checks;
    }

    // a comment line after the source location of 'site', without one for a
    // token with no place ('token{}'); the text is made printable, it may
    // quote the source, e.g. a raw NUL that would end the line for nasm
    auto comment(const emit_site site, const std::string_view text) -> void {
        if (state_.is_dry_run) {
            return;
        }

        const std::string line{printable(text)};

        assembler& output{output_.get()};

        if (not site.src_loc_tk.get().has_place()) {
            output.comment(site.indent, line);
            return;
        }

        const std::string location{locations_.for_comment(site.src_loc_tk)};

        output.comment(site.indent, std::format("[{}] {}", location, line));
    }

    template <typename... args_t>
    auto comment(const emit_site site,
                 const std::format_string<args_t...> format, args_t&&... args)
        -> void {

        if (state_.is_dry_run) {
            return;
        }

        const std::string text{
            std::format(format, std::forward<args_t>(args)...),
        };

        comment(site, std::string_view{text});
    }

    // the integer of the width of an address, also the type of an address in
    // a register
    [[nodiscard]] auto default_type() const -> const type& {
        // note: the targets have 4 or 8 byte addresses ('target_description')
        assert(address_size_bytes() == sizeof(int32_t) or
               address_size_bytes() == sizeof(int64_t));

        return address_size_bytes() == sizeof(int32_t) ? builtins_.int32
                                                       : builtins_.i64;
    }

    // a frame size, limited by the variables that hold the frames
    auto define_constant(const std::string_view name, const size_t value)
        -> void {

        assert(value <= target_.address_space_bytes);

        assembler& output{output_.get()};

        output.define_constant(name, static_cast<int64_t>(value));
    }

    // runs 'emit' for its checks, nothing it emits is kept and the registers
    // it used are not counted. it starts with the registers held where it
    // stands, as code skipped there does; the body of a function starts from
    // its own ('begin_dry_run_body')
    auto dry_run(const std::function_ref<void()> emit) -> void {
        const version_scope run{*this};

        state_.is_dry_run = true;

        assembler& output{output_.get()};

        std::ignore = output.capture(emit);
    }

    // the elements on one line, e.g. '.word 1, 2, 3'
    auto emit_data_array(const size_t element_size_bytes,
                         const std::span<const int64_t> values) -> void {

        assembler& output{output_.get()};

        output.data(element_size_bytes, values);
    }

    // emits both versions and keeps the one with less code, the first on ties,
    // or the one that '--versions' names; a version that fails with an error
    // other than 'source', e.g. running out of registers, is not kept, when
    // the first does its error is thrown. each version starts from the
    // state before it, the state of the kept one remains; true when the first
    // is kept, by which 'compile_toc::emit_most_efficient' keeps its
    // 'compile_state' and constants.
    // inside a version or a dry run only the first is emitted, so nested
    // choices compile code twice, not twice per level, unless
    // '--versions=nested' or 'last', which runs the code of every second
    // version
    [[nodiscard]] auto
    emit_most_efficient(const emit_site site,
                        const std::function_ref<void()> emit_first,
                        const std::function_ref<void()> emit_second) -> bool {

        assembler& output{output_.get()};

        if (output.is_capturing() and options_.kept != kept_version::nested and
            options_.kept != kept_version::last) {

            comment(site, "kept the first of two versions, inside a version");

            emit_first();

            return true;
        }

        // note: the second version of each caller holds the registers of the
        //       first and more ('expr_arith' a scratch register, 'stmt_call'
        //       an address register per indexed argument), so it fails where
        //       the first fails and the error of the first ends the choice;
        //       in 'expr_arith' the temporary of a noinline call result adds
        //       storage and a scope, a limit only they reach drops the second

        compiled_version first{compile_version(emit_first)};
        version_result second{compile_available_version(emit_second)};

        const version_choice choice{choose_version(first, second)};

        comment(site, choice.comment);

        compiled_version& kept{choice.keeps_first ? first : *second};

        state_ = std::move(kept.end_state);
        failure_locations_.append_range(kept.failures);
        call_log_.append(std::move(kept.calls));

        output.append(std::move(kept.lines));

        return choice.keeps_first;
    }

    // after the runtime, leaves the read-only data section current; no
    // section switch without constants
    auto emit_read_only_constants(
        const std::span<const read_only_constant> constants) -> void {

        if (constants.empty()) {
            return;
        }

        assembler& output{output_.get()};

        output.comment(0, "");
        output.switch_section(section::rodata);
        for (const read_only_constant& constant : constants) {
            // note: a byte alignment needs no directive
            if (target_.read_only_constant_alignment > 1) {
                output.align(target_.read_only_constant_alignment);
            }

            output.label(0, constant.label);
            output.string_data(constant.bytes);
        }
    }

    // the code after the program: the handlers its checks branch to, then the
    // routines that the code and the handlers call; the variables base is
    // freed after the last code, the comment of the free stays in the code
    auto emit_runtime() -> void {
        emit_used_failure_handlers();
        emit_used_routines();
        assert_used_routines_emitted();
        free_backend_register(variables_base_register());
    }

    auto emit_string_data(const std::string_view bytes) -> void {
        assembler& output{output_.get()};

        output.string_data(bytes);
    }

    auto emit_zero_data(const size_t size_bytes) -> void {
        assembler& output{output_.get()};

        output.zero_data(size_bytes);
    }

    // frees the frame base and ends the body
    auto end_noinline_body() -> void {
        assert(state_.registers.scratch_count() == 0);

        free_backend_register(frame_base_register());

        assembler& output{output_.get()};

        output.end_body();
    }

    // the exit routine is shared, an exit is a jump to it
    auto exit(const emit_site site, const operand& exit_code) -> void {
        const operand code{
            make_register_operand(exit_code_register(), default_type()),
        };

        copy_value(site, code, exit_code);

        emit_no_return_jump(site.indent, exit_label_);
        mark_used(exit_label_);
    }

    // the register 'exit' takes its code in, where the front end computes it
    [[nodiscard]] auto exit_code_register() const -> std::string_view {
        return target_.target_calls.arguments.front();
    }

    // asserts that the registers are balanced, runs the passes of
    // 'assembler::optimize' over the output, then the target's last steps;
    // called once at the end of the compile pass
    auto finish() -> void {
        // every operation freed what it allocated
        assert(state_.registers.is_empty());
        assert(state_.registers.unavailable_mask() == 0);

        assembler& output{output_.get()};

        output.optimize(options_.optimize_jumps);

        finish_target();
    }

    // whether the counter of an array loop is better kept in memory than in a
    // register, decided when the loop starts
    [[nodiscard]] auto foo_counter_in_memory() const -> bool {
        return target_.memory_counter_pressure_count and
               state_.registers.scratch_count() >=
                   *target_.memory_counter_pressure_count;
    }

    [[nodiscard]] auto frame_base_register() const -> std::string_view {
        return target_.frame_base_register;
    }

    [[nodiscard]] auto has_indexed_addressing() const -> bool {
        return target_.has_indexed_addressing;
    }

    // inside 'dry_run', also in a version inside it: what the code emits is
    // not kept ('compile_toc::is_dry_run')
    [[nodiscard]] auto is_dry_run() const -> bool { return state_.is_dry_run; }

    auto label(const size_t indent, const std::string_view name) -> void {
        assembler& output{output_.get()};

        output.label(indent, name);
    }

    // a constant factor is resolved at the width of 'product': one needs no
    // code, minus one negates and an unchecked power of two is a shift, the
    // other factors go to 'emit_multiply'
    auto multiply(const emit_site site, const operand& product,
                  const operand& factor, const factor_use use,
                  const runtime_check& check) -> void {

        const std::optional<uint64_t> bits{immediate_bits(factor)};

        if (not bits) {
            emit_multiply(site, product, factor, use, check);
            return;
        }

        const constant_factor factor_info{
            classify_factor(*bits, product.type_ref().size_bits()),
        };

        // note: the front end folds a factor of 0 ('absorbing') and an
        //       element size is not 0

        assert(factor_info.multiplier != 0);

        if (factor_info.kind == factor_kind::one) {
            return;
        }

        if (factor_info.kind == factor_kind::minus_one) {
            unary(site, arithmetic_operator::negate, product, check);
            return;
        }

        // a shift does not report the bits it loses, a multiplication does
        if (factor_info.kind == factor_kind::other or check.enabled) {
            emit_multiply(site, product, factor, use, check);
            return;
        }

        shift(site, arithmetic_operator::shift_left, product,
              operand::imm(factor_info.shift, default_type()), runtime_check{});
    }

    [[nodiscard]] auto receiver_register() const -> std::string_view {
        return target_.receiver_register;
    }

    // the use of registers at the busiest point of the build and per callee,
    // as lines after the code when asked for, else none; defined in
    // 'register_report.hpp'
    [[nodiscard]] auto register_peak_report() const -> std::vector<std::string>;

    // the register of 'reg' at the width of 'type_ref', freed as 'reg' is,
    // e.g. 'al' of 'rax' on x86_64
    [[nodiscard]] auto register_view(const operand& reg,
                                     const type& type_ref) const -> operand {

        return make_register_operand(reg.register_name(), type_ref);
    }

    // ends the data at 'dat.end', then the variables from 'vars' to
    // 'vars.end'
    auto reserve_variables(const size_t size_bytes) -> void {
        assembler& output{output_.get()};

        output.label(0, data_end_label_);
        output.add_separator_newline();
        output.switch_section(section::variables);
        output.align(data_alignment_);
        output.label(0, variables_label_);
        output.reserve(size_bytes);
        output.label(0, variables_end_label_);
    }

    // an index or a count of elements becomes a byte offset in place; not
    // checked for overflow: the bounds checks keep it within its array,
    // without them it wraps as the address does
    auto scale_index(const emit_site site, const operand& index,
                     const size_t element_size_bytes) -> void {

        // note: element sizes are limited by the variables that hold the
        //       arrays

        assert(index.type_ref().size_bytes() == address_size_bytes());
        assert(element_size_bytes <= address_space_bytes());

        multiply(site, index, operand::imm(element_size_bytes, default_type()),
                 factor_use::read_only, {});
    }

    // a blank line that separates the code from the report
    auto separate_report() -> void {
        assembler& output{output_.get()};

        output.add_separator_newline();
    }

    // the header, the entry of the program and the variables base, held until
    // the end of 'emit_runtime', then the target's own setup
    auto start() -> void {
        assembler& output{output_.get()};

        // note: the parse declares names without emitting
        assert(output.is_empty());

        // note: the parse emits no code, so it allocates no register and uses
        //       no routine

        assert(state_.max_scratch_registers == 0);
        assert(state_.used_routines.empty());

        output.comment(0, "");
        output.comment(0, "generated by baz");
        output.comment(0, "");
        output.add_separator_newline();

        emit_entry();
        reserve_backend_register(variables_base_register());
        emit_variables_base_load();
        output.add_separator_newline();

        emit_target_setup();
    }

    // what the output measured, for the report of the front end, valid after
    // 'finish'
    [[nodiscard]] auto statistics() const -> output_statistics {
        const assembler& output{output_.get()};

        return {
            .optimizations{output.optimizations()},
            .noinline_functions{output.noinline_summaries()},
            .max_scratch_registers{state_.max_scratch_registers},
            .instruction_count{output.instruction_count()},
        };
    }

    [[nodiscard]] auto variables_base_past_vars_bytes() const -> size_t {
        return target_.variables_base_past_vars_bytes;
    }

    [[nodiscard]] auto variables_base_register() const -> std::string_view {
        return target_.variables_base_register;
    }

    // the padding of the instance 'dst', zeroed gap by gap or, above the count
    // of gaps of the target, as the whole instance; the fields are written
    // over the zeroes after
    auto zero_padding(const emit_site site, const operand& dst) -> void {
        const type& dst_type{dst.type_ref()};
        const size_t max_gap_count{target_.max_padding_gaps_zeroed_one_by_one};

        const std::vector<padding_gap> gaps{
            dst_type.padding_gaps(max_gap_count),
        };

        // note: a measured threshold, not 'emit_most_efficient': an instance
        //       with thousands of gaps would cost compile time

        if (gaps.size() > max_gap_count) {
            comment(site, "zero instance for its padding: {} B",
                    dst_type.size_bytes());

            zero(site, dst, dst_type.size_bytes(), dst_type.alignment());

            return;
        }

        for (const padding_gap& gap : gaps) {
            const operand gap_dst{offset_by(dst, gap.offset)};

            comment(site, "zero padding: {} B", gap.size_bytes);
            zero(site, gap_dst, gap.size_bytes, gap.alignment);
        }
    }

    //
    // statics
    //

    [[nodiscard]] static auto data_alignment() -> size_t {
        return data_alignment_;
    }

    [[nodiscard]] static auto sector_size_bytes() -> size_t {
        return card_sector_size_bytes_;
    }

  protected:
    //
    // virtual methods
    //

    // the compares and branches of 'check_bounds' after its plan, between the
    // begin and end comments: the sign tests, then the upper compare; none
    // for an empty plan, e.g. a start that the walk of its address checked,
    // under '--checks=lower' alone
    virtual auto emit_bounds_check(const emit_site site,
                                   const bounds_range& range,
                                   const bounds_plan& plan) -> void = 0;

    // the call instruction of 'call_function'
    virtual auto emit_call(const size_t indent, const std::string_view label)
        -> void = 0;

    // the entry of the program, e.g. its section and '_start'
    virtual auto emit_entry() -> void = 0;

    // the routine at 'exit_label_', after its label
    virtual auto emit_exit_routine() -> void = 0;

    // the compare and branch of 'check_frame_capacity', between its begin and
    // end comments
    virtual auto emit_frame_capacity_check(
        const emit_site site, const operand& frame_address,
        const std::string_view frame_size_label) -> void = 0;

    // the code at the start of a 'noinline' body after the frame base is
    // reserved, none by default; 'return_function' is its exit
    virtual auto emit_frame_entry() -> void {}

    // the routines at 'read_label_' and 'write_label_', each only when it is
    // used: 'read' serves only 'stdin_descriptor_' and 'write' only
    // 'stdout_descriptor_' and 'stderr_descriptor_', compared at the full
    // width of the register, any other descriptor returns 'bad_descriptor_'
    // without a system call, so the result does not depend on the target
    virtual auto emit_io_routines(const bool read_used, const bool write_used)
        -> void = 0;

    // a multiplication that 'multiply' did not resolve: a run-time factor, a
    // constant one that is not one, minus one or a power of two, or a checked
    // power of two
    virtual auto emit_multiply(const emit_site site, const operand& product,
                               const operand& factor, const factor_use use,
                               const runtime_check& check) -> void = 0;

    // a jump to a handler or a routine that does not return, so the registers
    // are dead at the target but the ones that pass it the exit code and the
    // line; a 'branch' by default
    virtual auto emit_no_return_jump(const size_t indent,
                                     const std::string_view target) -> void {

        branch(indent, target);
    }

    // writes 'message' at 'message_label' to stderr, for the failure handlers,
    // which hold no register: it may change any but 'report_line_register',
    // which the stub of a line loaded before it
    virtual auto emit_panic_message(const std::string_view message_label,
                                    const std::string_view message) -> void = 0;

    // writes the line in 'report_line_register' to stderr, after the label
    // 'report_line_label_'; it may change any register but
    // 'report_exit_code_register', which the exit after it reads
    virtual auto emit_report_line_routine() -> void = 0;

    // the routines at 'sector_read_label_' and 'sector_write_label_', each
    // only when it is used
    virtual auto emit_sector_routines(const bool read_used,
                                      const bool write_used) -> void = 0;

    // the compare and branch of 'check_stack_capacity', between its begin and
    // end comments; only a target that 'is_stack_bounded' has a stack limit
    virtual auto
    emit_stack_capacity_check([[maybe_unused]] const emit_site site,
                              [[maybe_unused]] const size_t saved_count)
        -> void {

        std::unreachable();
    }

    // the call of 'call_target', its arguments in their registers and the
    // result register of 'read' and 'write' allocated; it keeps every other
    // register that holds a value, e.g. saves those the routine changes
    virtual auto emit_target_call(const emit_site site,
                                  const target_call function) -> void = 0;

    // the routines that only this target has, e.g. a division, that the code
    // marked used, before the sector routines and 'exit', which they may use,
    // none by default
    virtual auto emit_target_routines() -> void {}

    // the setup a target needs before 'main', none by default
    virtual auto emit_target_setup() -> void {}

    // the variables base register gets its address, after it is reserved
    virtual auto emit_variables_base_load() -> void = 0;

    // the checks and fixups of the output after the jumps are optimized, none
    // by default
    virtual auto finish_target() -> void {}

    // the register 'name' as an operand of the scalar 'value_type', e.g.
    // 'eax' for 'rax' and an 'i32' on x86_64
    [[nodiscard]] virtual auto
    make_register_operand(const std::string_view name,
                          const type& value_type) const -> operand = 0;

    // the index of the register 'name' in any of its sizes, below the 32 bits
    // of a mask of 'register_pool', empty for text that names no register,
    // e.g. the empty index name of a memory operand without an index
    [[nodiscard]] virtual auto
    register_index_of(const std::string_view name) const
        -> std::optional<size_t> = 0;

    // puts back the registers 'save_call_registers' saved
    virtual auto
    restore_call_registers(const size_t indent,
                           const std::span<const std::string_view> saved)
        -> void = 0;

    // saves the registers 'saved' before a call
    virtual auto
    save_call_registers(const size_t indent,
                        const std::span<const std::string_view> saved)
        -> void = 0;

    //
    // class methods
    //

    // a register that an instruction or the calling convention fixes, freed
    // by the 'operation_scope' it is allocated in; the front end allocates
    // through 'held_registers'
    [[nodiscard]] auto
    alloc_named_register(const emit_site site,
                         const std::string_view register_name,
                         const type& type_ref) -> operand {

        reserve_named_register(site, register_name);
        return make_register_operand(register_name, type_ref);
    }

    // the first register in the scratch order of the backend that is free or
    // in 'reusable', registers an operation protects but no one holds (see
    // 'operation_scope::alloc_load_register'); freed by its 'operation_scope'
    // too
    [[nodiscard]] auto alloc_scratch_register(const emit_site site,
                                              const type& type_ref,
                                              const uint32_t reusable = 0)
        -> operand {

        const std::optional<std::string_view> register_name{
            first_free_scratch_register(reusable),
        };

        if (not register_name) {
            throw out_of_registers_error(site.src_loc_tk);
        }

        push_allocation(site, *register_name,
                        register_pool::holder_kind::scratch);

        state_.max_scratch_registers = std::max(
            state_.max_scratch_registers, state_.registers.scratch_count());

        return make_register_operand(*register_name, type_ref);
    }

    // the handler of a check, or of the sd card for the sector routines:
    // without the line it prints 'panic: NAME' and exits, with it each file
    // of its failures has an entry ('emit_failure_entry'); its comment above
    // it
    auto emit_failure_handler(const failure_handler& handler) -> void {
        comment({token{}, 0}, handler.comment);

        if (not reports_line(handler)) {
            const std::string message{
                std::format("{}\n", panic_message(handler.name)),
            };

            emit_panic(handler.label, message, handler.exit_code,
                       exit_code_register(), exit_label_);

            return;
        }

        for (const auto& [file_ix, lines] : failure_lines_of(handler.label)) {
            emit_failure_entry(handler, file_ix, lines);
        }
    }

    // the label a failed check at 'src_loc_tk' jumps to: the handler, marked
    // used, or with the line the stub of the line, recorded, which loads the
    // line for the entry of the handler for the file
    [[nodiscard]] auto failure_target(const failure_handler& handler,
                                      const token& src_loc_tk) -> std::string {

        if (not reports_line(handler)) {
            mark_used(handler.label);
            return std::string{handler.label};
        }

        const size_t line{locations_.line(src_loc_tk)};

        failure_locations_.push_back({
            .handler_label{handler.label},
            .file_ix{src_loc_tk.file_index()},
            .line{line},
        });

        return line_failure_label(handler, src_loc_tk.file_index(), line);
    }

    // the first register in the scratch order of the backend that is free or
    // in 'reusable', none when there is no such register
    [[nodiscard]] auto
    first_free_scratch_register(const uint32_t reusable = 0) const
        -> std::optional<std::string_view> {

        for (const std::string_view register_name : scratch_registers()) {
            const uint32_t mask{register_mask(register_name)};

            if ((reusable & mask) != 0 or
                not state_.registers.is_unavailable(mask)) {

                return register_name;
            }
        }

        return std::nullopt;
    }

    // the number of scratch registers of the backend that are free
    [[nodiscard]] auto free_scratch_register_count() const -> size_t {
        const std::ptrdiff_t count{
            std::ranges::count_if(scratch_registers(),
                                  [&](const std::string_view name) -> bool {
                                      return not is_register_unavailable(name);
                                  }),
        };

        return static_cast<size_t>(count);
    }

    // one of the registers 'named' is allocated or protected
    [[nodiscard]] auto
    is_any_unavailable(const std::span<const std::string_view> named) const
        -> bool {

        return std::ranges::any_of(named,
                                   [&](const std::string_view name) -> bool {
                                       return is_register_unavailable(name);
                                   });
    }

    // the backend holds 'register_name' itself, e.g. the frame base while a
    // noinline body is compiled
    [[nodiscard]] auto
    is_backend_register(const std::string_view register_name) const -> bool {

        const size_t index{pool_index(register_name)};

        return std::ranges::any_of(
            state_.registers.allocations(),
            [&](const register_pool::allocation& allocated) -> bool {
                return allocated.index == index and
                       allocated.holder == register_pool::holder_kind::backend;
            });
    }

    [[nodiscard]] auto is_used(const std::string_view routine) const -> bool {
        return state_.used_routines.contains(routine);
    }

    // the registers of 'named' that may hold a live value, allocated or
    // protected, in the order of 'named'; a call that changes them saves these
    [[nodiscard]] auto
    live_registers(const std::span<const std::string_view> named) const
        -> std::vector<std::string_view> {

        std::vector<std::string_view> live;

        for (const std::string_view name : named) {
            if (is_register_unavailable(name)) {
                live.push_back(name);
            }
        }

        return live;
    }

    // the routine is emitted after the code; the use is version state, so a
    // version that is not kept and a dry run use nothing
    auto mark_used(const std::string_view routine) -> void {
        state_.used_routines.emplace(routine);
    }

    // numbers a local label of the backend; a dropped version gives back its
    // numbers, so the kept labels do not depend on '--versions'
    [[nodiscard]] auto next_local_label_number() -> size_t {
        return state_.local_label_count++;
    }

    [[nodiscard]] auto options() const -> const target_options& {
        return options_;
    }

    [[nodiscard]] auto out_of_registers_error(const token& src_loc_tk) const
        -> compile_error {

        return register_error(
            src_loc_tk, "out of scratch registers, simplify the expression",
            compile_error::error_kind::out_of_registers);
    }

    // the registers 'value' names, its base and index when it is in memory
    [[nodiscard]] auto registers_mask(const operand& value) const -> uint32_t {
        if (value.is_register()) {
            return register_mask(value.register_name());
        }

        if (value.is_memory()) {
            return register_mask(value.base_register()) |
                   register_mask(value.index_register());
        }

        return 0;
    }

    // 'alloc_named_register' without an operand, for a register that the
    // backend uses by name
    auto reserve_named_register(const emit_site site,
                                const std::string_view register_name) -> void {

        if (is_register_unavailable(register_name)) {
            throw register_in_use_error(site.src_loc_tk, register_name);
        }

        push_allocation(site, register_name, register_pool::holder_kind::named);
    }

    // only a target that 'is_stack_bounded' is asked
    [[nodiscard]] auto stack_limit_address() const -> size_t {
        assert(target_.stack_limit_address);

        return *target_.stack_limit_address;
    }

    //
    // statics
    //

    // the kind of the factor 'bits' at 'width_bits', see 'multiply'
    [[nodiscard]] static auto classify_factor(const uint64_t bits,
                                              const size_t width_bits)
        -> constant_factor {

        const uint64_t mask{
            width_bits >= std::numeric_limits<uint64_t>::digits
                ? std::numeric_limits<uint64_t>::max()
                : (uint64_t{1} << width_bits) - 1,
        };

        const uint64_t multiplier{bits & mask};

        factor_kind kind{factor_kind::other};

        if (multiplier == 1) {
            kind = factor_kind::one;
        } else if (multiplier == mask) {
            kind = factor_kind::minus_one;
        } else if (std::has_single_bit(multiplier)) {
            kind = factor_kind::power_of_two;
        }

        return {
            .kind{kind},
            .multiplier{multiplier},
            .shift{
                kind == factor_kind::power_of_two ? std::countr_zero(multiplier)
                                                  : 0,
            },
        };
    }

    // the two's complement bits of an immediate, empty for an operand that is
    // not one
    [[nodiscard]] static auto immediate_bits(const operand& value)
        -> std::optional<uint64_t> {

        if (not value.is_immediate()) {
            return std::nullopt;
        }

        return static_cast<uint64_t>(value.immediate());
    }

    // a constant 'src' that leaves the destination of 'operation' as it is,
    // e.g. an added 0, which the front end folds away
    [[nodiscard]] static auto
    keeps_destination(const arithmetic_operator operation, const operand& src)
        -> bool {

        return src.is_immediate() and
               traits_of(operation).identity == src.immediate();
    }

    // 4 and 8 bytes are read as signed so a value that fits a signed 32-bit
    // immediate is recognized
    [[nodiscard]] static auto little_endian_value(const std::string_view bytes)
        -> int64_t {

        uint64_t bits{};
        for (size_t i{}; i < bytes.size(); ++i) {
            bits |= uint64_t{static_cast<unsigned char>(bytes.at(i))}
                    << (bits_per_byte * i);
        }

        if (bytes.size() == sizeof(int32_t)) {
            return std::bit_cast<int32_t>(static_cast<uint32_t>(bits));
        }

        return std::bit_cast<int64_t>(bits);
    }

    // the memory operand 'offset' bytes past 'address'
    [[nodiscard]] static auto offset_by(const operand& address,
                                        const size_t offset) -> operand {

        operand moved{address};
        moved.increment_offset(address_offset(offset));
        return moved;
    }

    // the routine that a call of 'function' calls
    [[nodiscard]] static auto routine_label(const target_call function)
        -> std::string_view {

        if (function == target_call::read) {
            return read_label_;
        }

        if (function == target_call::write) {
            return write_label_;
        }

        if (function == target_call::sector_read) {
            return sector_read_label_;
        }

        assert(function == target_call::sector_write);

        return sector_write_label_;
    }

  public:
    // the queries and the register state that the register report reads
    friend class register_reporter;

  private:
    //
    // virtual methods
    //

    // the name of a register in the output, for the use of registers
    [[nodiscard]] virtual auto register_display_name(const size_t index) const
        -> std::string_view = 0;

    //
    // class methods
    //

    // the register of the count that 'read' and 'write' return, not allocated
    // again when an argument register holds it
    [[nodiscard]] auto alloc_target_call_result(const emit_site site)
        -> operand {

        const target_call_names& registers{target_.target_calls};

        if (std::ranges::contains(registers.arguments, registers.result)) {
            return make_register_operand(registers.result, default_type());
        }

        return alloc_named_register(site, registers.result, default_type());
    }

    // a routine marked while another one is emitted is emitted only if a
    // later step of 'emit_runtime' asks for it
    auto assert_used_routines_emitted() const -> void {
        const assembler& output{output_.get()};

        for (const std::string& routine : state_.used_routines) {
            assert(output.defines_label(routine));
        }
    }

    // jumps to the stack overflow handler when a noinline call that saves
    // 'saved_count' registers does not fit in the stack; nothing when the
    // check is off, which it is on a target that is not 'is_stack_bounded';
    // the registers of 'receiver_address', free once the frame is written,
    // are kept for 'load_receiver_address'
    auto check_stack_capacity(const emit_site site, const size_t saved_count,
                              const std::optional<operand>& receiver_address)
        -> void {

        if (not options_.checks.stack) {
            return;
        }

        assert(is_stack_bounded());

        comment(site, "stack capacity check begin");

        // note: the scratch registers of the check are freed after the end
        //       comment

        operation_scope scope{*this};

        if (receiver_address) {
            scope.protect(*receiver_address);
        }

        emit_stack_capacity_check(site, saved_count);

        comment(site, "stack capacity check end");
    }

    // of two versions, the one to keep and why, e.g. 'kept the second of two
    // versions of 4 and 3 instructions, the smaller'
    [[nodiscard]] auto choose_version(const compiled_version& first,
                                      const version_result& second) const
        -> version_choice {

        if (not second) {
            return {
                .keeps_first{true},
                .comment{
                    std::format("kept the first of two versions, the second "
                                "runs out of {}",
                                second.error()),
                },
            };
        }

        const assembler& output{output_.get()};

        // note: counted before 'assembler::optimize' and the far jumps of
        //       rv32i, so a jump or reload those passes remove still counts

        const size_t first_count{output.instruction_count_of(first.lines)};
        const size_t second_count{output.instruction_count_of(second->lines)};

        bool keeps_first{first_count <= second_count};
        std::string_view reason{"the smaller"};

        if (options_.kept == kept_version::first) {
            keeps_first = true;
            reason = "as '--versions=first' asks";
        } else if (options_.kept == kept_version::last) {
            keeps_first = false;
            reason = "as '--versions=last' asks";
        } else if (first_count == second_count) {
            reason = "the first of equal sizes";
        }

        return {
            .keeps_first{keeps_first},
            .comment{
                std::format("kept the {} of two versions of {} and {} "
                            "instructions, {}",
                            keeps_first ? "first" : "second", first_count,
                            second_count, reason),
            },
        };
    }

    // 'compile_version', or what it ran out of when it fails with an error
    // that depends on the code compiled
    [[nodiscard]] auto
    compile_available_version(const std::function_ref<void()> emit)
        -> version_result {

        try {
            return compile_version(emit);
        } catch (const compile_error& e) {
            // note: an error of the source is raised by code the versions
            //       share, so the first version, compiled before, raised it;
            //       a limit depends on the code compiled

            assert(e.is_limit());

            return std::unexpected{exhausted_resource(e.kind)};
        }
    }

    // the lines of 'emit' with the state they end in, compiled from the
    // current state, which is put back
    [[nodiscard]] auto compile_version(const std::function_ref<void()> emit)
        -> compiled_version {

        const version_scope version{*this};

        assembler& output{output_.get()};

        assembler::captured_lines lines{output.capture(emit)};

        return {
            .lines{std::move(lines)},
            .end_state{state_},
            .failures{version.added_failures()},
            .calls{version.added_calls()},
        };
    }

    // the largest value of the default type, the type of an index and a count
    [[nodiscard]] auto default_signed_max() const -> uint64_t {
        return (uint64_t{1} << (default_type().size_bits() - 1)) - 1;
    }

    // the failures of 'handler' at 'lines' of the file 'file_ix': a stub per
    // line loads the line and enters the entry of the file, which prints
    // 'panic: NAME at FILE:', loads the exit code and enters the shared line
    // report
    auto emit_failure_entry(const failure_handler& handler,
                            const size_t file_ix, const std::set<size_t>& lines)
        -> void {

        const std::string entry_label{
            failure_entry_label(handler.label, file_ix),
        };

        const operand line_register{
            make_register_operand(target_.report_line_register, default_type()),
        };

        assembler& output{output_.get()};

        for (const size_t line : lines) {
            const std::string line_label{
                line_failure_label(handler, file_ix, line),
            };

            output.label(0, line_label);

            const operand line_value{
                operand::imm(static_cast<int64_t>(line), default_type()),
            };

            copy_value({token{}, 1}, line_register, line_value);
            emit_no_return_jump(1, entry_label);
        }

        emit_panic(entry_label, failure_message(handler.name, file_ix),
                   handler.exit_code, target_.report_exit_code_register,
                   report_line_label_);
    }

    // the text of a message in read-only data, then back to the code
    auto emit_message_data(const std::string_view message_label,
                           const std::string_view message) -> void {

        assembler& output{output_.get()};

        output.switch_section(section::rodata);
        output.label(0, message_label);

        // note: a backslash or a control byte of a path is written as an
        //       escape of the target's string directive

        output.string_data(message);
        output.switch_section(section::text);
    }

    // the code at 'label' that prints 'message' and jumps to the routine
    // 'routine' with 'exit_code' in 'code_register', then the text of the
    // message
    auto emit_panic(const std::string_view label,
                    const std::string_view message, const int exit_code,
                    const std::string_view code_register,
                    const std::string_view routine) -> void {

        const std::string message_label{std::format("{}_message", label)};

        const operand code{
            make_register_operand(code_register, default_type()),
        };

        assembler& output{output_.get()};

        output.label(0, label);
        emit_panic_message(message_label, message);
        copy_value({token{}, 1}, code, operand::imm(exit_code, default_type()));
        emit_no_return_jump(1, routine);
        mark_used(routine);

        emit_message_data(message_label, message);
    }

    // the handlers that the code branches to, see 'failure_target'; before
    // 'emit_used_routines', a handler marks the routines it calls
    auto emit_used_failure_handlers() -> void {
        for (const failure_handler& handler : failure_handlers_) {
            const bool has_failures{
                is_used(handler.label) or
                    std::ranges::contains(failure_locations_, handler.label,
                                          &failure_location::handler_label),
            };

            if (not has_failures) {
                continue;
            }

            // note: only a bounded stack is checked, see 'is_stack_bounded'
            assert(handler.label != stack_overflow_failure_.label or
                   is_stack_bounded());

            emit_failure_handler(handler);
        }
    }

    // the routines that the code marked used; a routine may mark another one
    // it calls, see 'emit_runtime'
    auto emit_used_routines() -> void {
        if (is_used(report_line_label_)) {
            const operand code{
                make_register_operand(target_.report_exit_code_register,
                                      default_type()),
            };

            label(0, report_line_label_);
            emit_report_line_routine();
            exit({token{}, 1}, code);
        }

        emit_target_routines();

        const bool is_sector_read_used{is_used(sector_read_label_)};
        const bool is_sector_write_used{is_used(sector_write_label_)};

        if (is_sector_read_used or is_sector_write_used) {
            emit_sector_routines(is_sector_read_used, is_sector_write_used);
        }

        // note: after the routines that may mark 'exit' used, e.g. the report
        //       of a line

        if (is_used(exit_label_)) {
            label(0, exit_label_);
            emit_exit_routine();
        }

        // note: the io routines come after 'exit', so that the jump of the
        //       report of a line to 'exit' is removed as a jump to next code,
        //       unless a helper or a sector routine comes between them, and
        //       after what calls 'write', e.g. a panic on a bare-metal target

        const bool is_read_used{is_used(read_label_)};
        const bool is_write_used{is_used(write_label_)};

        if (is_read_used or is_write_used) {
            emit_io_routines(is_read_used, is_write_used);
        }
    }

    // the lines of the failures of the handler 'handler_label' by the file
    // they are in
    [[nodiscard]] auto
    failure_lines_of(const std::string_view handler_label) const
        -> failure_lines {

        failure_lines lines;

        for (const failure_location& failure : failure_locations_) {
            if (failure.handler_label == handler_label) {
                lines[failure.file_ix].insert(failure.line);
            }
        }

        return lines;
    }

    // e.g. 'panic: bounds at prog.baz:', the line follows; the file name is
    // escaped as in the compiler's messages, so the message stays one line
    [[nodiscard]] auto failure_message(const std::string_view name,
                                       const size_t file_ix) const
        -> std::string {

        return std::format("{} at {}:", panic_message(name),
                           printable(locations_.relative_name(file_ix)));
    }

    // frees a register of 'reserve_backend_register'
    auto free_backend_register(const std::string_view register_name) -> void {
        assert(state_.registers.top().holder ==
               register_pool::holder_kind::backend);

        assert(state_.registers.top().index == pool_index(register_name));

        pop_allocation();
    }

    // the register 'name' is allocated or protected, it may hold a live value
    [[nodiscard]] auto
    is_register_unavailable(const std::string_view name) const -> bool {

        return state_.registers.is_unavailable(register_mask(name));
    }

    [[nodiscard]] auto is_scratch_register(const size_t index) const -> bool {
        return std::ranges::any_of(scratch_registers(),
                                   [&](const std::string_view name) -> bool {
                                       return register_index_of(name) == index;
                                   });
    }

    [[nodiscard]] auto is_stack_bounded() const -> bool {
        return target_.stack_limit_address.has_value();
    }

    // loaded before the frame base is set, the address may be relative to the
    // caller's; the receiver already in the register is passed as is
    auto load_receiver_address(const emit_site site,
                               const std::optional<operand>& receiver_address)
        -> void {

        if (not receiver_address or
            receiver_address->is_address_in_register(receiver_register())) {

            return;
        }

        comment(site, "address of the receiver in a register");

        address_of(site,
                   make_register_operand(receiver_register(), default_type()),
                   *receiver_address);
    }

    [[nodiscard]] auto location_text(const token& src_loc_tk) const
        -> std::string {

        // note: only the registers the backend holds, which the report does
        //       not list, and the first frame, which it names without a call
        //       site, have no source location

        assert(src_loc_tk.has_place());

        return locations_.for_listing(src_loc_tk);
    }

    // the values of 'range' that a lower bound check tests for a sign, with
    // the comments of what it leaves out; 'upper_compared' when the upper
    // bound is compared
    [[nodiscard]] auto lower_bound_tests(const emit_site site,
                                         const bounds_range& range,
                                         const bool upper_compared)
        -> std::vector<operand> {

        const check_options& checks{options_.checks};

        if (not checks.bounds_lower) {
            return {};
        }

        comment(site, "lower bound");

        // note: the unsigned upper compare already fails a negative index or
        //       count as long as the limit is below 2^(width - 1), only a sum
        //       'index + count' needs both signs checked

        if (upper_compared and not range.count) {
            comment(site, "{} lower bound covered by the unsigned upper bound",
                    range.checked.register_name());

            return {};
        }

        std::vector<operand> tested;

        if (range.checked_lower_checked) {
            comment(site, "{} lower bound already checked",
                    range.checked.register_name());
        } else {
            tested.push_back(range.checked);
        }

        if (not range.count) {
            return tested;
        }

        if (range.count_lower_checked) {
            comment(site, "count {} lower bound already checked",
                    range.count->register_name());

            return tested;
        }

        // a negative count passes 'start + count' but spans the address space
        tested.push_back(*range.count);

        return tested;
    }

    // the number of scratch registers a 'noinline' body can use, which holds
    // the variables base and the frame base from its start
    [[nodiscard]] auto noinline_body_register_count() const -> size_t {
        size_t count{scratch_registers().size()};

        for (const std::string_view name :
             {variables_base_register(), frame_base_register()}) {

            if (is_scratch_register(pool_index(name))) {
                --count;
            }
        }

        return count;
    }

    // the index of 'register_name', which names a register
    [[nodiscard]] auto pool_index(const std::string_view register_name) const
        -> size_t {

        const std::optional<size_t> index{register_index_of(register_name)};

        assert(index.has_value());

        return *index;
    }

    // registers are freed in reverse order of allocation, the comment is at
    // the site of the allocation and names the register as the report does
    auto pop_allocation() -> void {
        const register_pool::allocation entry{state_.registers.top()};

        comment({entry.src_loc_tk, entry.indent}, "free {} register {}",
                holder_text(entry.holder), register_display_name(entry.index));

        state_.registers.pop();
    }

    // scratch, named and backend allocations share one stack, each is
    // recorded for the report of the use of registers when it is asked for
    auto push_allocation(const emit_site site,
                         const std::string_view register_name,
                         const register_pool::holder_kind holder) -> void {

        if (holder == register_pool::holder_kind::scratch) {
            comment(site, "allocate scratch register -> {}", register_name);
        } else {
            comment(site, "allocate {} register {}", holder_text(holder),
                    register_name);
        }

        state_.registers.push({
            .index{pool_index(register_name)},
            .src_loc_tk{site.src_loc_tk},
            .indent{site.indent},
            .holder{holder},
            .frame{state_.trace.current_frame_index()},
        });

        if (options_.register_report) {
            state_.trace.record_allocation(state_.registers);
        }
    }

    // an error that the registers ran out or are held by a value, with how the
    // registers are used by each frame and what a 'noinline' frame would give;
    // defined in 'register_report.hpp'
    [[nodiscard]] auto
    register_error(const token& src_loc_tk, std::string message,
                   compile_error::error_kind kind =
                       compile_error::error_kind::source) const
        -> compile_error;

    // an error that the register 'name', which an instruction or a built-in
    // needs, is held: by a scratch value of the expression, or by an operation
    // whose operands are being computed, which a value computed with 'let'
    // before the operation does not clash with
    [[nodiscard]] auto register_in_use_error(const token& src_loc_tk,
                                             const std::string_view name) const
        -> compile_error {

        const register_pool::allocation& allocated{
            state_.registers.holder_of(pool_index(name)),
        };

        // note: the registers that the backend holds itself, e.g. the
        //       variables base, are needed by no instruction

        assert(allocated.holder != register_pool::holder_kind::backend);

        // note: a message names the file as the error header does, the
        //       register report as the listing does ('location_text'); only
        //       a register the backend holds has no source location

        assert(allocated.src_loc_tk.has_place());

        const std::string holder_location{
            locations_.for_message(allocated.src_loc_tk),
        };

        if (allocated.holder == register_pool::holder_kind::scratch) {
            // note: of the kind 'out_of_registers', which another version may
            //       avoid: which register a scratch value takes depends on how
            //       many are live, as running out of them does

            return register_error(
                src_loc_tk,
                std::format("register {} holds a value computed at {} and is "
                            "needed here too, compute a part of the "
                            "expression with 'let' before it",
                            name, holder_location),
                compile_error::error_kind::out_of_registers);
        }

        return register_error(
            src_loc_tk,
            std::format("register {} is always used by the operation at {} and "
                        "is needed here too, compute the operand that needs "
                        "it with 'let' before that operation",
                        name, holder_location));
    }

    // the mask of the register 'name' in the pool, 0 for text that names no
    // register
    [[nodiscard]] auto register_mask(const std::string_view name) const
        -> uint32_t {

        const std::optional<size_t> index{register_index_of(name)};

        // note: the pool keeps the registers in a mask of 32 bits
        assert(not index or *index < std::numeric_limits<uint32_t>::digits);

        return index ? uint32_t{1} << *index : 0;
    }

    // the registers a 'noinline' call saves: the allocated ones but the
    // variables base, which the callee uses too; by their names in the
    // output
    [[nodiscard]] auto registers_saved_by_call() const
        -> std::vector<std::string_view> {

        const size_t variables_base{pool_index(variables_base_register())};

        std::vector<std::string_view> saved;
        for (const register_pool::allocation& allocated :
             state_.registers.allocations()) {

            if (allocated.index != variables_base) {
                saved.push_back(register_display_name(allocated.index));
            }
        }

        return saved;
    }

    // with '--checks=line', the failure of 'handler' reports its line when it
    // 'takes_line', e.g. not a frame or a stack overflow
    [[nodiscard]] auto reports_line(const failure_handler& handler) const
        -> bool {

        return options_.checks.reports_line and handler.takes_line;
    }

    // a register the backend holds itself, which no source location asked
    // for, e.g. the variables base from 'start' to the end of 'emit_runtime'
    auto reserve_backend_register(const std::string_view register_name)
        -> void {

        push_allocation({token{}, 0}, register_name,
                        register_pool::holder_kind::backend);
    }

    // the scratch registers that can hold values beside the ones the backend
    // holds itself in 'allocations', e.g. the frame base 's1' on rv32i in a
    // 'noinline' body
    [[nodiscard]] auto scratch_register_count(
        const std::span<const register_pool::allocation> allocations) const
        -> size_t {

        size_t count{scratch_registers().size()};

        for (const register_pool::allocation& allocated : allocations) {
            if (allocated.holder == register_pool::holder_kind::backend and
                is_scratch_register(allocated.index)) {

                --count;
            }
        }

        return count;
    }

    // see 'target_description::scratch_registers'
    [[nodiscard]] auto scratch_registers() const
        -> std::span<const std::string_view> {

        return target_.scratch_registers;
    }

    //
    // statics
    //

    // what a version that fails with 'kind' ran out of, for the comment of
    // the choice
    [[nodiscard]] static auto
    exhausted_resource(const compile_error::error_kind kind)
        -> std::string_view {

        if (kind == compile_error::error_kind::out_of_registers) {
            return "registers";
        }

        if (kind == compile_error::error_kind::out_of_storage) {
            return "variable storage";
        }

        // note: 'compile_available_version' passes only a limit
        assert(kind == compile_error::error_kind::inlining_limit);

        return "inlined call levels";
    }

    // the entry of the handler 'handler_label' for the failures in a file,
    // which names the file before the line
    [[nodiscard]] static auto
    failure_entry_label(const std::string_view handler_label,
                        const size_t file_ix) -> std::string {

        return std::format("{}_file_{}", handler_label, file_ix);
    }

    // the word of the allocate and free comments, e.g. 'backend' for the
    // variables base
    [[nodiscard]] static auto
    holder_text(const register_pool::holder_kind holder) -> std::string_view {

        if (holder == register_pool::holder_kind::scratch) {
            return "scratch";
        }

        if (holder == register_pool::holder_kind::named) {
            return "named";
        }

        assert(holder == register_pool::holder_kind::backend);

        return "backend";
    }

    // a location in the main file has no file index, so the label stays the
    // same for a program of one file
    [[nodiscard]] static auto line_failure_label(const failure_handler& handler,
                                                 const size_t file_ix,
                                                 const size_t line)
        -> std::string {

        // note: a label has no space, the handlers that take the line have
        //       names of one word

        assert(not handler.name.contains(' '));

        if (file_ix == 0) {
            return std::format("baz_{}_line_{}", handler.name, line);
        }

        return std::format("baz_{}_f{}_line_{}", handler.name, file_ix, line);
    }

    // e.g. 'panic: bounds'; the newline in front separates it from the output
    // of the program, which may not end with one
    [[nodiscard]] static auto panic_message(const std::string_view name)
        -> std::string {

        return std::format("\npanic: {}", name);
    }
};
