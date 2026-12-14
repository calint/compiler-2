#pragma once

#include <algorithm>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <format>
#include <functional>
#include <memory>
#include <optional>
#include <ostream>
#include <span>
#include <sstream>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <variant>
#include <vector>

#include "compile_error.hpp"
#include "constant_arith.hpp"
#include "ident_info.hpp"
#include "operand.hpp"
#include "parse_lookahead.hpp"
#include "statement.hpp"
#include "toc.hpp"
#include "token.hpp"
#include "ub_assigned.hpp"
#include "ub_reads.hpp"
#include "unary_ops.hpp"

//
// a path of names, fields and indexes, or a literal; the types and functions
// below in reading order:
//
//   'longest_array_len', 'is_constant_index_in_bounds',
//   'throw_constant_index_out_of_bounds', 'constant_range',
//   'assert_constant_range'  the constant checks of an index and a range
//   'throw_call_not_array'   a call where an array is expected
//   'lea_request'            what a caller asks of the address of a path
//   'stmt_identifier'        the path node; its members that use 'expr_any'
//                            are in 'stmt_identifier_impl.hpp'
//   'place', 'make_ident_info', 'is_whole_array',
//   'assert_not_whole_array', 'as_place'
//                            what a value names when it is a place
//   'statement::visit_call_effects', 'visit_operand_reads',
//   'statement::visit_reads', 'statement::assert_result_set_before_read',
//   'statement::bare_path'
//                            the operand walks of 'statement', defined here
//                            because they need 'stmt_identifier'
//

// the most elements an array of 'array_info' holds: its length, or for an
// unsized array parameter the most that fit below the storage the target
// addresses, 'address_space_bytes', which no array reaches
[[nodiscard]] inline auto longest_array_len(const ident_info& array_info,
                                            const size_t address_space_bytes)
    -> size_t {

    const std::optional<size_t> array_len{array_info.array_len()};

    if (array_len) {
        return *array_len;
    }

    return (address_space_bytes - 1) / array_info.type_ref().size_bytes();
}

// a constant index out of bounds is always a bug; an unsized array parameter
// rejects a negative index and one past the longest array of its elements;
// 'allow_end' accepts the end, where a range of a zero count starts
[[nodiscard]] inline auto
is_constant_index_in_bounds(const ident_info& array_info, const int64_t index,
                            const bool allow_end,
                            const size_t address_space_bytes) -> bool {

    const size_t longest_len{
        longest_array_len(array_info, address_space_bytes),
    };

    const bool is_past_end{
        allow_end ? std::cmp_greater(index, longest_len)
                  : std::cmp_greater_equal(index, longest_len),
    };

    return index >= 0 and not is_past_end;
}

// the error of an index 'is_constant_index_in_bounds' rejected; the caller
// builds 'array_name' only then, it is the text of the path up to the array
[[noreturn]] inline auto throw_constant_index_out_of_bounds(
    const ident_info& array_info, const token& index_tk,
    const std::string_view array_name, const int64_t index) -> void {

    if (index < 0) {
        throw compile_error{index_tk,
                            std::format("index {} is negative", index)};
    }

    const std::optional<size_t> array_len{array_info.array_len()};

    if (array_len) {
        throw compile_error{
            index_tk,
            std::format("index {} is out of bounds for array {} of size {}",
                        index, in_quotes(array_name), *array_len)};
    }

    throw compile_error{index_tk,
                        std::format("index {} is out of bounds for array {} of "
                                    "any size",
                                    index, in_quotes(array_name))};
}

// the constant range of a bulk operation, 'count' elements from 'start', e.g.
// 'array_copy(a[1], b, 5)' or 'write(1, a, 5, 1)'
struct constant_range {
    // empty when computed at run time, then a count is known to pass the end
    // only when it is larger than the array
    std::optional<int64_t> start;
    int64_t count{};
    // the written start, empty when the range starts at the array
    std::optional<token> start_tk;
    // where an error about the count points
    token count_tk;
    // e.g. 'count 5' or 'a sector of 4 elements'
    std::string count_text;
    // the path of the array, e.g. 'a.b' of 'a.b[1]'
    std::string_view array_name;
};

// a constant range is not negative and does not pass the end of the array,
// unlike the 5 of 'array_copy(a, b, 5)' of 'a = i8[4]'; a run-time one is
// left to the bounds check at run time; 'address_space_bytes' is the target's
inline auto assert_constant_range(const ident_info& array_info,
                                  const constant_range& range,
                                  const size_t address_space_bytes) -> void {

    if (range.count < 0) {
        throw compile_error{range.count_tk,
                            std::format("count {} is negative", range.count)};
    }

    const bool has_constant_start{range.start and range.start_tk};

    // a start at the end is the empty range of a zero count
    if (has_constant_start and
        not is_constant_index_in_bounds(array_info, *range.start, true,
                                        address_space_bytes)) {

        throw_constant_index_out_of_bounds(array_info, *range.start_tk,
                                           range.array_name, *range.start);
    }

    const size_t longest_len{
        longest_array_len(array_info, address_space_bytes),
    };

    // note: a start computed at run time that passes its bounds check is not
    //       negative, so at most the whole array remains

    const size_t remaining{
        range.start ? longest_len - static_cast<size_t>(*range.start)
                    : longest_len,
    };

    if (std::cmp_less_equal(range.count, remaining)) {
        return;
    }

    const std::string from_index{
        has_constant_start ? std::format(" from index {}", *range.start)
                           : std::string{},
    };

    const std::optional<size_t> array_len{array_info.array_len()};

    const std::string array_size{
        array_len ? std::format("size {}", *array_len)
                  : std::string{"any size"},
    };

    throw compile_error{range.count_tk,
                        std::format("{}{} is past the end of array {} of {}",
                                    range.count_text, from_index,
                                    in_quotes(range.array_name), array_size)};
}

class expr_any;
class stmt_identifier;

[[nodiscard]] inline auto make_ident_info(const toc& tc,
                                          const stmt_identifier& ident)
    -> ident_info;

// a call where an array is expected, e.g. the 'f()' of 'array_length(f())',
// 'callee' names the function; a result is never an array
[[noreturn]] inline auto throw_call_not_array(const token& src_loc_tk,
                                              const std::string_view callee)
    -> void {

    throw compile_error{src_loc_tk, std::format("a call of {} is not an array",
                                                in_quotes(callee))};
}

// what a caller asks of the address of an identifier
struct lea_request {
    // the run-time index where the range of a bulk operand starts is copied
    // here, the caller checks it with the count after the later arguments
    std::optional<operand> start_register;

    // the register the caller prefers the address to start in, none without
    // a preference
    std::optional<operand> address_register;
};

// a path of names, fields and indexes, e.g. 'w.rooms[i].items[j].x', also the
// receiver of a method call, or a literal, e.g. '3' or 'true'; it is a place
// ('as_place') when it reaches storage: a variable, a field or an element; the
// parse resolves the type and the bytes of the root variable that the path
// reaches ('accessed_bytes_', the whole array after a run-time index), the
// compile resolves the root again in the current scopes and steps the fields;
// a path with an index or an address held in a slot is then walked into one
// memory operand ('compile_lea', see README chapter 6); a path that names a
// constant has no storage
class stmt_identifier final : public statement {
    // what an indexed path reaches: the element, or from it to the end of
    // the array, e.g. the 'g[1]' of 'array_copy(s, g[1], 3)'
    enum class path_reach : uint8_t { element, to_end };

    // e.g. the '[i]' of 'rooms[i]'
    struct index_part {
        token open_bracket_tk;
        std::unique_ptr<expr_any> expr; // never null
        token close_bracket_tk;
    };

    // an element of the path: a name, the field it names and its index, e.g.
    // the 'rooms[i]' of 'w.rooms[i].x'
    struct ident_elem {
        token name_tk;
        // the field it names in the instance before it, null for the root
        const type_field* field{};
        // none without an index, e.g. 'name'
        std::optional<index_part> index;

        // the index of an indexed element
        [[nodiscard]] auto index_expr() const -> const expr_any& {
            if (not index) {
                std::unreachable();
            }

            return *index->expr;
        }

        auto source_to(std::ostream& os) const -> void;
    };

    // one element of a walk of the path from its root, see 'for_each_prefix'
    struct prefix_step {
        const ident_elem* elem{};
        // the position of 'elem' in the path, which 'array_text' takes
        size_t elem_pos{};
        // what the path up to the element resolves to
        const ident_info* info{};
        bool is_last{};
    };

    // the start and the run-time indexes of the memory operand that
    // 'compile_lea' builds, with the scratch registers they allocate; field
    // offsets and constant indexes go into the displacement in 'compile_lea';
    // the registers from 'owned_from_' on are the path's own and may be
    // overwritten, the earlier ones are the caller's
    class path_address final {
        std::reference_wrapper<compile_toc> tc_;
        token src_loc_tk_;
        std::reference_wrapper<machine::held_registers> held_;
        size_t owned_from_{};
        // where the caller prefers the address, none without a preference
        std::optional<operand> address_register_;
        // the register of the last run-time index, reused by the next one
        // unless a fold made it the base ('fold_register')
        std::optional<operand> index_register_;

      public:
        path_address(compile_toc& tc, const token& src_loc_tk,
                     machine::held_registers& held,
                     std::optional<operand> address_register)
            : tc_{tc}, src_loc_tk_{src_loc_tk}, held_{held},
              owned_from_{held.registers().size()},
              address_register_{std::move(address_register)} {}

        // the address after the run-time index of 'cur_elem', which goes into
        // an index register, after an earlier index of 'address' is folded
        // into a base; a constant the index leaves out goes into the
        // displacement; 'is_range' when the index starts a range,
        // 'start_register' then receives the index
        [[nodiscard]] auto
        indexed_element(const ident_elem& cur_elem, const ident_info& cur_info,
                        bool is_range,
                        const std::optional<operand>& start_register,
                        const operand& address) -> operand;

        // where the resolved 'root' starts the address: the address a call
        // computed, the address a slot holds or the storage
        [[nodiscard]] auto start(const ident_info& root) -> operand {
            if (root.holds_address()) {
                return load_held_address(root.operand());
            }

            return root.operand();
        }

      private:
        // the index goes into 'index_register'; without bounds and overflow
        // checks a trailing '+ c' or '- c' is left out and returned for the
        // displacement, e.g. 'ix + 1' compiles 'ix' and returns 1; otherwise
        // the whole index is compiled, checked when bounds checks are on, and
        // 0 returned
        [[nodiscard]] auto compile_index(const expr_any& index_expr,
                                         const operand& index_register,
                                         const array_shape& shape,
                                         bool is_range) -> int64_t;

        // computes 'address' into a register so another index can be added
        [[nodiscard]] auto fold_indexed_address(const operand& address)
            -> operand {

            compile_toc& tc{tc_.get()};

            std::optional<operand> target{fold_register(address)};

            if (not target) {
                target = held_.get().alloc_scratch_register(
                    {src_loc_tk_, tc.indent()}, tc.builtins().address());
            }

            machine& x{tc.machine()};

            x.address_of({src_loc_tk_, tc.indent()}, *target, address);

            return *target;
        }

        // picks a register that 'lea target, [address]' may overwrite, none
        // when a new one must be allocated
        // note: only 'address' refers to an owned register and the fold
        //       replaces 'address', so an owned base is dead once 'lea' has
        //       read it
        [[nodiscard]] auto fold_register(const operand& address)
            -> std::optional<operand> {

            // the caller loads the final address into it anyway, so it is free
            // until then and folding there may save the final move
            if (address_register_) {
                return address_register_;
            }

            // an owned base is a loaded held address or an earlier fold
            // target, reusing it keeps 'index_register_' for the next index
            for (const operand& r : owned()) {
                // the frame register and the caller's registers are never
                // owned, so a match proves the base is private to this path
                if (r.register_name() == address.base_register()) {
                    return r;
                }
            }

            // the base must survive, so without an index register a new one is
            // needed
            if (not index_register_) {
                return std::nullopt;
            }

            // 'lea' may write the index register it reads, the next index then
            // gets its own register so it never overwrites the new base
            const std::optional<operand> folded_into{index_register_};
            index_register_.reset();

            return folded_into;
        }

        // the memory at the address that 'address_slot' holds; the address
        // is loaded into a new owned register
        [[nodiscard]] auto load_held_address(const operand& address_slot)
            -> operand {

            compile_toc& tc{tc_.get()};

            const operand address_register{
                held_.get().alloc_scratch_register({src_loc_tk_, tc.indent()},
                                                   tc.builtins().address()),
            };

            machine& x{tc.machine()};

            x.copy_value({src_loc_tk_, tc.indent()}, address_register,
                         operand::mem(address_slot, tc.builtins().address()));

            return operand::mem(address_register, tc.builtins().address());
        }

        [[nodiscard]] auto owned() const -> std::span<const operand> {
            return held_.get().registers().subspan(owned_from_);
        }
    };

    std::vector<ident_elem> elems_;
    std::vector<token> elem_delims_tk_;
    // what the last index reaches; the parse and the compile check and
    // address the index by it
    path_reach reach_{};
    // of what the path names, not an array after an index
    array_shape shape_;

    // bytes of the root variable accessed by this path, after a run-time index
    // the whole array
    byte_range accessed_bytes_{};

    // the fields and indexes from the root variable to what this path names,
    // e.g. 'es[1].items[i]'
    access_path access_path_{};

    // the root is the result of the function being parsed, which the
    // definite assignment traces
    bool names_result_{};

    // e.g. '.add' in 'lst.add(x)', the path is the receiver
    struct method_tokens {
        token dot_tk;
        token name_tk;
    };

    // none when the path is not the receiver of a method call
    std::optional<method_tokens> method_;

    // e.g. the '.x' of 'p.x'
    struct path_field {
        token dot_tk;
        token name_tk;
    };

    // nothing follows the element, the path ends
    struct path_end {};

    // what follows an element of the path, see 'read_continuation'
    using path_continuation = std::variant<path_end, path_field, method_tokens>;

  public:
    // a path of names, fields and indexes from 'tk', which is read
    stmt_identifier(parse_toc& tc, token tk, tokenizer& tz);

    // note: 'expr_any' is incomplete here, the special members are defined in
    //       'stmt_identifier_impl.hpp', where a 'unique_ptr' of it is complete

    stmt_identifier(stmt_identifier&&) noexcept;

    stmt_identifier(const stmt_identifier&) = delete;
    auto operator=(const stmt_identifier&) -> stmt_identifier& = delete;
    auto operator=(stmt_identifier&&) -> stmt_identifier& = delete;

    ~stmt_identifier() override;

    //
    // overridden methods
    //

    auto source_to(std::ostream& os) const -> void override {
        get_unary_ops().source_to(os);
        source_path_to(os);
    }

    auto compile(compile_toc& tc, const destination& dst) const
        -> void override {

        comment_source(tc);

        // note: the parse rejected a whole array ('assert_not_whole_array')
        assert(not shape_.is_array());

        machine& x{tc.machine()};

        // e.g. the first 'x' of 'x = x * y' with 'x' a 'mut' parameter: the
        // value is in place, a copy would load the address again to store it
        // to itself
        if (is_destination_itself(tc, dst)) {
            get_unary_ops().compile(x, {tok(), tc.indent()}, dst.operand(),
                                    tc.overflow_check(dst));

            return;
        }

        machine::held_registers held{x};

        // note: a list copies a constant itself
        const operand op{operand_of(tc, held)};

        // the copy protects the address registers until it reads them, then
        // may load the value into one of them
        held.free();

        x.copy_value({tok(), tc.indent()}, dst.operand(), op);

        get_unary_ops().compile(x, {tok(), tc.indent()}, dst.operand(),
                                tc.overflow_check(dst));
    }

    auto assert_not_narrowed(const toc& tc, const type& dst_type) const
        -> void override {

        // note: instances are copied whole and cannot narrow
        assert(dst_type.is_builtin());

        const ident_info info{make_ident_info(tc, *this)};

        // note: the parse rejected a whole array ('assert_not_whole_array')
        assert(not info.is_array());

        if (info.is_untyped_const()) {
            assert_constant_fits(info, dst_type);
            return;
        }

        // note: the parse rejected an instance in a built-in destination,
        //       e.g. the 'a' of 'y = a' ('expr_any::assert_number_kind')

        assert(get_type().is_builtin());

        // note: the parse typed the name by what it resolves to, a binding
        //       has the type of its parameter

        assert(info.type_ref().is_same(get_type()));

        statement::assert_not_narrowed(tc, dst_type);
    }

    // a typed constant is a value of its type, so it wraps at the width of
    // its use like a variable, e.g. '-p' of an 'i8' 'p' bound to -128 is -128
    // at 'i8', an error under the overflow check
    [[nodiscard]] auto fold(const toc& tc, const value_use& use) const
        -> std::optional<folded_value> override {

        const ident_info info{make_ident_info(tc, *this)};

        if (not info.is_const()) {
            return std::nullopt;
        }

        const folded_value& constant{info.constant()};

        return folded_value{
            .value{
                get_unary_ops().evaluate_at(constant.value, use.width_ref(),
                                            use.checks_overflow),
            },
            .own_type{constant.own_type},
        };
    }

    // the low bytes are at the start address of the storage
    [[nodiscard]] auto keeps_low_bits() const -> bool override { return true; }

    [[nodiscard]] auto operand_path() const -> const stmt_identifier* override {
        return this;
    }

    // the indexes in their order, e.g. the 'h(i)' of 'a[h(i)]'
    auto visit_operands(const operand_visitor visitor) const -> void override;

    auto visit_reads(const read_visitor reader) const -> void override {
        reader(*this);
        visit_index_reads(reader);
    }

    //
    // class methods
    //

    // a whole array, e.g. the 'a' of 'array_length(a)' or of 'foo a'
    auto assert_array() const -> void {
        if (shape_.is_array()) {
            return;
        }

        throw compile_error{tok(),
                            std::format("{} is not an array",
                                        in_quotes(trimmed_source(*this)))};
    }

    // every index is a constant, e.g. the '1' of 'array_length(hs[1].v)',
    // whose result no index changes; 'what' names the built-in in the message
    auto assert_constant_indexes(const toc& tc, std::string_view what) const
        -> void;

    // every index, a constant ('assert_constant_indexes'), is within its
    // array as the compile resolves it, e.g. the '5' of 'array_length(x[5].a)'
    // with 'x' an unsized array parameter, whose length only its call gives
    auto assert_constant_indexes_in_bounds(const toc& tc) const -> void;

    // a constant count of a bulk operation that starts at this path, see
    // 'assert_constant_range'
    auto assert_count_in_bounds(const toc& tc, const token& count_tk,
                                const int64_t count) const -> void;

    // a read of the result needs the bytes it reaches assigned, the whole
    // array after a run-time index
    auto assert_set_before_read(const assignment_flow& flow) const -> void {
        if (not names_result_ or flow.is_set(accessed_bytes_)) {
            return;
        }

        throw compile_error{tok(),
                            std::format("result {} is read before it is set",
                                        in_quotes(tok().text()))};
    }

    // the memory operand of this identifier, e.g. '[rbp + r15 * 4 + 248]',
    // 'held' receives the scratch registers of the indexes and of an address
    // loaded from a slot; named after 'lea', which would compute the address
    // of the operand
    [[nodiscard]] auto compile_lea(compile_toc& tc,
                                   machine::held_registers& held,
                                   const lea_request& request) const
        -> operand {

        path_address builder{tc, tok(), held, request.address_register};

        operand address;

        for_each_prefix(tc, [&](const prefix_step& step) -> void {
            const ident_info& cur_info{*step.info};

            const type_field* const fld{step.elem->field};

            if (fld == nullptr) {
                address = builder.start(cur_info);
            } else {
                // field offsets stay in the operand, not in the base register
                address.increment_offset(address_offset(fld->offset));
            }

            // a name without an index adds no register, the range of a whole
            // array is checked by the caller
            if (not step.elem->index) {
                return;
            }

            const bool is_range{starts_range(step.is_last)};

            const std::optional<int64_t> constant_index{
                checked_constant_index(tc, step.elem_pos, cur_info, is_range),
            };

            const std::optional<operand> start_register{
                step.is_last ? request.start_register : std::nullopt,
            };

            // a constant index stays in the operand like a field offset
            if (constant_index) {
                // note: the caller checks the range from a constant start
                assert(not start_register);

                address.increment_offset(
                    address_offset(static_cast<size_t>(*constant_index) *
                                   cur_info.type_ref().size_bytes()));

                return;
            }

            address = builder.indexed_element(*step.elem, cur_info, is_range,
                                              start_register, address);
        });

        // note: the type the parse resolved is that of the last element
        return operand::mem(address, get_type());
    }

    // the value of this path, which names a variable: its storage or
    // computed address, with unary ops a scratch register of 'register_type'
    // that holds the result; the registers go to 'held'
    [[nodiscard]] auto
    compile_value_operand(compile_toc& tc, const token& src_loc_tk,
                          const type& register_type,
                          const machine::runtime_check& overflow_check,
                          machine::held_registers& held) const -> operand {

        if (get_unary_ops().is_empty()) {
            return operand_of(tc, held);
        }

        const operand storage{operand_of(tc, held)};

        const operand reg{
            held.alloc_scratch_register({src_loc_tk, tc.indent()},
                                        register_type),
        };

        machine& x{tc.machine()};

        x.copy_value({src_loc_tk, tc.indent()}, reg, storage);

        get_unary_ops().compile(x, {src_loc_tk, tc.indent()}, reg,
                                overflow_check);

        return reg;
    }

    // the index where a bulk operation starts, 0 for a whole array, empty when
    // computed at run time
    [[nodiscard]] auto constant_start_index(const toc& tc) const
        -> std::optional<int64_t>;

    // what this path names; when 'needs_compile_lea', moved to the address
    // 'compile_lea' computes ('ident_info::at_address'), e.g.
    // '[rbp + r14 * 4 + 205]', whose registers go into 'held'
    [[nodiscard]] auto info_at_address(compile_toc& tc,
                                       machine::held_registers& held) const
        -> ident_info {

        ident_info info{make_ident_info(tc, *this)};

        if (needs_compile_lea(info)) {
            const operand address{compile_lea(tc, held, {})};
            info = info.at_address(address);
        }

        return info;
    }

    [[nodiscard]] auto is_array() const -> bool { return shape_.is_array(); }

    [[nodiscard]] auto is_array_element() const -> bool {
        return elems_.back().index.has_value();
    }

    [[nodiscard]] auto is_indexed() const -> bool {
        return std::ranges::any_of(elems_, [](const ident_elem& e) -> bool {
            return e.index.has_value();
        });
    }

    [[nodiscard]] auto is_method_receiver() const -> bool {
        return method_.has_value();
    }

    // the name at the end of the path, e.g. 'data' of 'q1.data'
    [[nodiscard]] auto last_token() const -> const token& {
        return elems_.back().name_tk;
    }

    // 'reg' receives the address of what this path names; 'src_loc_tk' is
    // the statement that asks for it, e.g. a 'foo'
    auto load_address(compile_toc& tc, const token& src_loc_tk,
                      const operand& reg) const -> void {

        machine& x{tc.machine()};

        machine::held_registers held{x};

        const operand address{operand_of(tc, held)};

        x.address_of({src_loc_tk, tc.indent()}, reg, address);
    }

    // this path may reach bytes of 'target', e.g. 'e.x' in a 'foo ps' reaches
    // the field 'x' of any element of 'ps'; a constant or a value in a register
    // reaches none
    [[nodiscard]] auto may_reach(const toc& tc,
                                 const storage_path& target) const -> bool {

        const std::optional<storage_path> reached{storage(tc)};
        return reached and reached->may_overlap(target);
    }

    [[nodiscard]] auto method_dot_token() const -> const token& {
        assert(method_);

        return method_->dot_tk;
    }

    [[nodiscard]] auto method_name_token() const -> const token& {
        assert(method_);

        return method_->name_tk;
    }

    // the root is the result of the function the path was parsed in
    [[nodiscard]] auto names_result() const -> bool { return names_result_; }

    // the operand of what this path names, a variable; the registers of a
    // computed address go into 'held'
    [[nodiscard]] auto operand_of(compile_toc& tc,
                                  machine::held_registers& held) const
        -> operand {

        const ident_info info{info_at_address(tc, held)};

        // note: a constant is folded by the caller, each by its own policy
        assert(not info.is_const());

        return info.operand();
    }

    // the path as written, with indexes but without unary operators
    [[nodiscard]] auto path_text() const -> std::string {
        std::stringstream ss;
        source_path_to(ss);
        return one_line_source::of(ss.view());
    }

    // only a path from the result is tracked, and a run-time index does not
    // prove which element is written
    auto record_assignment(assignment_flow& flow) const -> void {
        if (not names_result_ or not is_exact_access()) {
            return;
        }

        flow.assign(accessed_bytes_);
    }

    // this path is written by 'action', e.g. "assign to" or "read into":
    // a read-only name or a constant is rejected, the write is recorded in the
    // uses of the function
    auto record_write(parse_toc& tc, const std::string_view action) const
        -> void {

        const ident_info info{make_ident_info(tc, *this)};

        // read-only-ness is fixed where the name is declared, so one check at
        // parse suffices
        if (info.is_read_only()) {
            throw compile_error{
                tok(), std::format("cannot {} read-only {}{}", action,
                                   in_quotes(path_text()),
                                   read_only_hint(tok().text(), info))};
        }

        // note: a parameter that would name a constant argument is read-only
        //       or 'mut', which takes no constant, so this is the only check

        if (info.is_const()) {
            throw compile_error{tok(),
                                std::format("cannot assign to constant {}",
                                            in_quotes(path_text()))};
        }

        tc.record_use(storage(tc), use_kind::write);
    }

    // what the path resolves to at its last name, an indexed last name as the
    // array, e.g. 'w.rooms' of 'w.rooms[i]'
    [[nodiscard]] auto resolve_path(const toc& tc) const -> ident_info {
        ident_info last;

        for_each_prefix(tc, [&](const prefix_step& step) -> void {
            if (step.is_last) {
                last = *step.info;
            }
        });

        return last;
    }

    [[nodiscard]] auto shape() const -> array_shape { return shape_; }

    // the root variable and the path inside it that this names, see
    // 'toc::storage_of'; empty when it holds no storage, e.g. a constant
    [[nodiscard]] auto storage(const toc& tc) const
        -> std::optional<storage_path> {

        return tc.storage_of(tok().text(), access_path_);
    }

    // index expressions are read even when the path is written
    auto visit_index_reads(const read_visitor reader) const -> void {
        statement::visit_reads(reader);
    }

    //
    // statics
    //

    // the path where an array is expected, e.g. the 'a' of 'array_length(a)',
    // 'foo a' or 'f(a)', not a value made of it; anything else, a call, a
    // literal, a type or a function, is rejected at its first token without
    // parsing it; the caller checks that it names an array or an element
    [[nodiscard]] static auto parse_array_argument(parse_toc& tc, tokenizer& tz)
        -> stmt_identifier {

        // e.g. the '-' of 'array_length(-a)'
        assert_no_value_operator(tz, "an array");

        assert_not_string_argument(tz);

        const token tk{tz.next_token()};

        // e.g. '{1, 2}'; not '{}', the zero value: the caller rejected it
        // for an array parameter, a built-in expects an array below
        if (tk.is_none() and tz.peek_char_after_whitespace() == '{' and
            not is_zero_value(tz)) {

            throw_literal_not_operand(tk, "an array literal");
        }

        const term_kind tm{classify_term(tc, tk, tz)};

        assert_term_starts_path(tc, tz, tk, tm);

        // note: the operand of a bulk operation reaches from the element it
        //       names on

        stmt_identifier array{tc, tk, tz, path_reach::to_end};

        array.assert_not_method(tc, tz);

        assert_no_operator_after_array(tz);

        return array;
    }

    // a whole array, e.g. the 'a' of 'foo a' or of 'var b = a', not the 'a[1]'
    // of 'foo a[1]'
    [[nodiscard]] static auto parse_whole_array(parse_toc& tc, tokenizer& tz)
        -> stmt_identifier {

        stmt_identifier array{parse_array_argument(tc, tz)};

        array.assert_array();

        return array;
    }

  private:
    stmt_identifier(parse_toc& tc, token tk, tokenizer& tz, path_reach reach);

    // the path as written up to the element at 'elem_pos', without its
    // index, as the messages about that index name the array, e.g. 'hs[1].v'
    // of 'hs[1].v[2]'
    [[nodiscard]] auto array_text(const size_t elem_pos) const -> std::string {
        std::stringstream ss;

        for (size_t i{}; i < elem_pos; ++i) {
            elems_.at(i).source_to(ss);
            elem_delims_tk_.at(i).source_to(ss);
        }

        elems_.at(elem_pos).name_tk.source_to(ss);

        return one_line_source::of(ss.view());
    }

    // only signed types exist so a constant must fit the signed range
    auto assert_constant_fits(const ident_info& info,
                              const type& dst_type) const -> void {

        const int64_t value{
            get_unary_ops().evaluate_constant(info.constant().value),
        };

        if (constant_arith::fits_width(value, dst_type)) {
            return;
        }

        const std::string source{trimmed_source(*this)};

        const int64_t minimum{
            constant_arith::signed_minimum(dst_type.size_bits()),
        };

        const int64_t maximum{-(minimum + 1)};

        throw compile_error{
            tok(), std::format("constant {} does not fit {} ({} to {}), "
                               "'{}(...)' wraps it",
                               in_quotes(source), in_quotes(dst_type.name()),
                               minimum, maximum, dst_type.name())};
    }

    // a field after the path 'prefix' needs it indexed when it is an array,
    // 'ps.x' does not mean 'ps[0].x'; a name that is no field of the element,
    // e.g. the 'length' of 'a.length', likely asks for the size
    auto assert_element_selected(const ident_info& prefix,
                                 const token& src_loc_tk,
                                 const token& field_tk) const -> void {

        // note: 'prefix' resolves an indexed last name as its array, only
        //       'elems_' tells that it is indexed

        if (is_array_element()) {
            return;
        }

        if (not prefix.is_array()) {
            return;
        }

        if (prefix.type_ref().has_field(field_tk.text())) {
            throw_unindexed_array(src_loc_tk, path_text());
        }

        const std::string length_call{
            std::format("array_length({})", path_text()),
        };

        throw compile_error{src_loc_tk,
                            std::format("array {} must be indexed, or use {}",
                                        in_quotes(path_text()),
                                        in_quotes(length_call))};
    }

    // where only an array is expected, the path does not end at a method,
    // e.g. the 'a.m' of 'array_length(a.m)'; a call 'a.m()' is reported like
    // other calls, naming the method as its callee 'T.m'
    auto assert_not_method(const parse_toc& tc, const tokenizer& tz) const
        -> void {

        if (not method_) {
            return;
        }

        const token& name_tk{method_->name_tk};

        const std::string callee{
            method_name_of(get_type().name(), name_tk.text()),
        };

        const char next{tz.peek_char_after_whitespace()};

        if (next == '(' or
            (tz.is_type_args_next() and tc.generics().has_func(callee))) {

            throw_call_not_array(name_tk, callee);
        }

        const std::string method_path{
            std::format("{}.{}", path_text(), name_tk.text()),
        };

        throw compile_error{name_tk, std::format("{} is a method, not an array",
                                                 in_quotes(method_path))};
    }

    // the constant index of the element at 'elem_pos' of the path, empty when
    // computed at run time; one out of 'array_info' is rejected
    // ('is_constant_index_in_bounds'), 'allow_end' accepts the end
    [[nodiscard]] auto checked_constant_index(const toc& tc, size_t elem_pos,
                                              const ident_info& array_info,
                                              bool allow_end) const
        -> std::optional<int64_t>;

    // walks the elements from the root: the root resolved, then each field
    // stepped, e.g. 'w', 'w.rooms' and 'w.rooms.items' of 'w.rooms[i].items',
    // the indexes are left to the visitor
    auto for_each_prefix(
        const toc& tc,
        const std::function_ref<void(const prefix_step&)> visit) const -> void {

        const token& root_tk{tok()};

        ident_info info{
            tc.resolve_declared(root_tk, root_tk.text()),
        };

        for (size_t i{}; i < elems_.size(); ++i) {
            const ident_elem& elem{elems_.at(i)};

            if (elem.field != nullptr) {
                info = info.field(*elem.field);
            }

            visit({
                .elem{&elem},
                .elem_pos{i},
                .info{&info},
                .is_last{i == elems_.size() - 1},
            });
        }
    }

    // names the same bytes as 'dst', which no run-time index leaves unknown
    [[nodiscard]] auto is_destination_itself(const toc& tc,
                                             const destination& dst) const
        -> bool {

        const std::optional<storage_path> written{dst.storage()};
        const std::optional<storage_path> read{storage(tc)};

        if (not written or not read or not is_exact_access()) {
            return false;
        }

        return not written->path.has_run_time_index() and
               read->is_same(*written);
    }

    // false when a run-time index leaves the element unknown
    [[nodiscard]] auto is_exact_access() const -> bool {
        return not access_path_.has_run_time_index();
    }

    // note: after a run-time index the range stays the whole array
    auto narrow_accessed_bytes(const size_t offset, const size_t size_bytes)
        -> void {

        if (not is_exact_access()) {
            return;
        }

        accessed_bytes_ = {
            .offset{accessed_bytes_.offset + offset},
            .size_bytes{size_bytes},
        };
    }

    // the index of the last path element parsed, nothing when it has none,
    // 'array_info' its array, 'is_range' when it starts a range; an array
    // element that is not known leaves the whole array as the accessed range
    // and adds a run-time index to 'access_path_'
    auto narrow_to_element(const toc& tc, const ident_info& array_info,
                           bool is_range) -> void;

    // a field covers its trailing padding so that assigning every field
    // assigns the whole instance; the last field keeps the padding after the
    // instance that holds it, like the last element
    auto narrow_to_field(const type& parent_type, const type_field& fld)
        -> void {

        access_path_.add_field(fld.offset);

        const size_t field_end{
            parent_type.next_field_offset(fld).value_or(
                accessed_bytes_.size_bytes),
        };

        narrow_accessed_bytes(fld.offset, field_end - fld.offset);
    }

    // the operand of what 'info' resolves this statement to is walked by
    // 'compile_lea': an index (a constant one takes no register) or an
    // address held in a slot; otherwise it is the operand of 'info', whose
    // fields the resolve stepped, also from an address a call computed
    [[nodiscard]] auto needs_compile_lea(const ident_info& info) const -> bool {
        return is_indexed() or info.holds_address();
    }

    // a path element with an optional '[index]', 'fld' the field it names
    // and 'prefix' what the path up to it resolves to
    auto parse_element(parse_toc& tc, tokenizer& tz, const token& tk,
                       const type_field* fld, const ident_info& prefix) -> void;

    // the path is an array only while its last element is not indexed
    auto resolve_type(const ident_info& info) -> void {
        set_type(info.type_ref());

        if (is_array_element()) {
            return;
        }

        shape_ = info.shape();
    }

    auto source_path_to(std::ostream& os) const -> void;

    // only the index of the last element starts a range, e.g. the '1' of
    // 'g[1]' in 'array_copy(s, g[1], 3)', not the '0' of 'g[0].v'
    [[nodiscard]] auto starts_range(const bool is_last) const -> bool {
        return is_last and reach_ == path_reach::to_end;
    }

    //
    // statics
    //

    // without a method 'T.m' a following '(' would otherwise be reported as a
    // missing field
    static auto assert_not_method_call(const ident_info& prefix,
                                       const tokenizer& tz,
                                       const token& name_tk) -> void {

        if (tz.peek_char_after_whitespace() != '(') {
            return;
        }

        throw compile_error{name_tk,
                            std::format("method {} not found in type {}",
                                        in_quotes(name_tk.text()),
                                        in_quotes(prefix.type_ref().name()))};
    }

    // the term 'tk', classified as 'tm' with 'tz' after it, starts a path
    // where an array is expected: a name or a constant, which the path
    // resolves; an array or instance literal, a call, a type or a function
    // is rejected at 'tk', e.g. the 'point' of 'point.at(1, 2)' or the 'f'
    // of 'f(1).a'
    static auto assert_term_starts_path(const parse_toc& tc,
                                        const tokenizer& tz, const token& tk,
                                        const term_kind tm) -> void {

        // e.g. the ',' of 'array_copy(, b, 1)'
        if (tm == term_kind::none) {
            throw compile_error{tk, "expected an array"};
        }

        if (tm == term_kind::keyword) {
            throw_unexpected_keyword(tk);
        }

        // e.g. 'i8[2]{1, 2}'
        if (tm == term_kind::array_literal) {
            throw_literal_not_operand(tk, "an array literal");
        }

        // e.g. the 'pt{1, a}.a' of 'array_length(pt{1, a}.a)', not the type
        if (tm == term_kind::instance_literal and is_literal_reached_into(tz)) {
            throw_instance_literal_not_operand(tk, tk.text());
        }

        // a call names a function, e.g. not the value 'a' of 'a(1)', as for a
        // call elsewhere
        if (tm == term_kind::call) {
            std::ignore = tc.get_func_or_throw(tk, tk.text());
        }

        if (tm == term_kind::call or tm == term_kind::generic_call or
            is_builtin_term(tm)) {

            throw_call_not_array(tk, tk.text());
        }

        // e.g. the 'point' of 'point', 'point(5)' or 'point.at(1, 2)'; a
        // type parameter names the type of its argument
        if (names_type(tm) or tm == term_kind::type_called or
            tm == term_kind::constructor_call) {

            throw compile_error{
                tk, std::format("{} is a type, not an array",
                                in_quotes(tc.get_type_or_throw(tk).name()))};
        }

        if (tm == term_kind::function_name) {
            throw compile_error{tk, std::format("{} is a function, not an "
                                                "array",
                                                in_quotes(tk.text()))};
        }
    }

    // the field 'name_tk' of what the path up to it resolved to, a constant
    // named 'root' has none
    [[nodiscard]] static auto field_of(const ident_info& prefix,
                                       const std::string_view root,
                                       const token& name_tk)
        -> const type_field& {

        if (not prefix.is_const()) {
            return prefix.type_ref().field(name_tk, name_tk.text());
        }

        // e.g. '1.5'
        if (starts_number(root) and starts_number(name_tk.text())) {
            throw compile_error{
                name_tk, std::format("'{}.{}' has a fraction, there is no "
                                     "floating point type",
                                     root, name_tk.text())};
        }

        // e.g. '1.x', ''a'.x' or 'k.x' of 'let k = 3'
        throw compile_error{
            name_tk, std::format("{} is a constant, it has no field {}",
                                 in_quotes(root), in_quotes(name_tk.text()))};
    }

    // 'name_tk' after the path so far names a method of the path's type
    [[nodiscard]] static auto is_method_name(const parse_toc& tc,
                                             const tokenizer& tz,
                                             const ident_info& prefix,
                                             const token& name_tk) -> bool {

        const type& path_type{prefix.type_ref()};

        const std::string method_name{
            method_name_of(path_type.name(), name_tk.text()),
        };

        if (not tc.is_func(method_name)) {
            return false;
        }

        // a method and a field may share a name, only the call has '('; a
        // field hides the type arguments of a generic method like a value
        // hides a generic function, e.g. the comparison 'p.x < 3'
        if (tz.peek_char_after_whitespace() == '(') {
            return true;
        }

        // without a field 'lst.clear = 1' is a method without its '('
        return not path_type.has_field(name_tk.text());
    }

    // what follows the path read so far, resolved as 'prefix': nothing, a '.'
    // and a field, or a '.' and a method name, which ends the path as its
    // receiver; reads the '.' and the name
    [[nodiscard]] static auto read_continuation(const parse_toc& tc,
                                                tokenizer& tz,
                                                const ident_info& prefix)
        -> path_continuation {

        // e.g. the '.entities' of 'rooms[i].entities[j]'
        const std::optional<token> dot_tk{tz.accept_char_token('.')};

        if (not dot_tk) {
            return path_end{};
        }

        const token next_tk{tz.next_token()};

        // e.g. 'p..x', a path may go on after whitespace and line ends
        if (not next_tk.is_word()) {
            throw compile_error{next_tk, "expected a field name after '.'"};
        }

        // e.g. the '$' of 'p.$', which names no field or method; a constant
        // has no field of any name ('field_of')
        if (not prefix.is_const()) {
            parse_toc::assert_valid_name(next_tk);
        }

        // e.g. the '.add' of 'lst.add(1)'
        if (is_method_name(tc, tz, prefix, next_tk)) {
            return method_tokens{
                .dot_tk{*dot_tk},
                .name_tk{next_tk},
            };
        }

        return path_field{
            .dot_tk{*dot_tk},
            .name_tk{next_tk},
        };
    }

    // a '[' after 'path', which is not an array
    [[noreturn]] static auto throw_not_indexable(const token& src_loc_tk,
                                                 const std::string_view path)
        -> void {

        throw compile_error{
            src_loc_tk, std::format("{} is not an array, it cannot be indexed",
                                    in_quotes(path))};
    }
};

// storage that a node names and that is read or passed in place, e.g. the
// buffer 'b' of 'read(0, b)'; 'ident' is the bare path of the node, 'info'
// resolves it to a variable, without its indexes ('make_ident_info')
struct place {
    const stmt_identifier* ident{};
    ident_info info;
};

// what the path names, e.g. the element of 'ps[1]', where 'resolve_path'
// gives the array 'ps'; the indexes do not count, 'ps[i]' and 'ps[1]' give
// the same info, an address is computed only at the compile
[[nodiscard]] inline auto make_ident_info(const toc& tc,
                                          const stmt_identifier& ident)
    -> ident_info {

    // the name refers to the declared array, 'ps[1]' accesses one element
    const ident_info declared{ident.resolve_path(tc)};
    return ident.is_array_element() ? declared.as_element() : declared;
}

// the path of a whole array, e.g. the 'a' of 'a + 1', not the 'a[1]' of
// 'a[1] + 1'
[[nodiscard]] inline auto is_whole_array(const statement& value) -> bool {
    const stmt_identifier* const path{value.operand_path()};
    return path != nullptr and path->is_array();
}

// a whole array is not a value of its element type, whatever that type is,
// e.g. the 'a' of 'a + 1', '-a', 'x = a' or 'a < 1'; checked at the parse
// (README 7.13)
inline auto assert_not_whole_array(const statement& value) -> void {
    if (not is_whole_array(value)) {
        return;
    }

    const stmt_identifier& path{*value.operand_path()};

    throw_unindexed_array(path.tok(), path.path_text());
}

// the storage 'st' names in place, empty for a value: a node with operators
// or unary ops, a call, a method path, a literal, a constant or a name bound
// to a register
[[nodiscard]] inline auto as_place(const toc& tc, const statement& st)
    -> std::optional<place> {

    const stmt_identifier* const ident{st.bare_path()};

    if (ident == nullptr) {
        return std::nullopt;
    }

    ident_info info{make_ident_info(tc, *ident)};

    if (not info.is_var()) {
        return std::nullopt;
    }

    return place{
        .ident{ident},
        .info{std::move(info)},
    };
}

// see the declaration in 'statement.hpp'
inline auto
statement::visit_call_effects(const toc& tc,
                              const call_effect_visitor visitor) const -> void {

    visit_operands([&tc, &visitor](const node_operand& operand) -> void {
        operand.node->visit_call_effects(tc, visitor);
    });
}

// the reads of 'operand', of an 'index_only_place' only its indexes
inline auto visit_operand_reads(const node_operand& operand,
                                const read_visitor reader) -> void {

    if (operand.index_only_place != nullptr) {
        operand.index_only_place->visit_index_reads(reader);
        return;
    }

    operand.node->visit_reads(reader);
}

inline auto statement::visit_reads(const read_visitor reader) const -> void {
    visit_operands([&reader](const node_operand& operand) -> void {
        visit_operand_reads(operand, reader);
    });
}

inline auto
statement::assert_result_set_before_read(const assignment_flow& flow) const
    -> void {

    visit_reads([&flow](const stmt_identifier& read) -> void {
        read.assert_set_before_read(flow);
    });
}

inline auto statement::bare_path() const -> const stmt_identifier* {
    const stmt_identifier* const ident{operand_path()};

    if (ident == nullptr or not ident->get_unary_ops().is_empty()) {
        return nullptr;
    }

    return ident;
}
