#pragma once

#include <cassert>
#include <cstddef>
#include <cstdint>
#include <format>
#include <functional>
#include <memory>
#include <optional>
#include <ostream>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include "access_path.hpp"
#include "compile_error.hpp"
#include "constant_arith.hpp"
#include "decouple.hpp"
#include "expr_arith.hpp"
#include "ident_info.hpp"
#include "machine.hpp"
#include "operand.hpp"
#include "parse_lookahead.hpp"
#include "statement.hpp"
#include "stmt_identifier.hpp"
#include "toc.hpp"
#include "token.hpp"
#include "tokenizer.hpp"
#include "type.hpp"
#include "ub_reads.hpp"

//
// a value of a user type or an array and how it is written in parts, the
// types below in reading order:
//
//   'literal_typing'         whether a literal names its type
//   'value_kind'             an instance or an array, named in the messages
//   'throw_known_type', 'assert_names_type', 'assert_value_ends',
//   'throw_known_literal_type', 'assert_not_array_literal'
//                            the messages of a value its destination does
//                            not take
//   'full_list', 'close_full_list', 'parse_braced_items'
//                            the items of a list in braces
//   'bytes_of', 'constants_of'
//                            constants packed into bytes and back
//   'part_location'          a part of a destination, a field or an element
//   'value_write', 'bytes_write', 'zero_fill', 'write_comment', 'write_step',
//   'write_plan', 'emit_bytes_write', 'emit_write_plan'
//                            the steps that write a value in parts, read by
//                            the compile, by the aliasing check and by a 'dat'
//   'expr_path'              a path taken whole, copied as bytes
//   'expr_call_result'       the result of a call taken whole
//   'expr_type'              an instance literal or a type name alone
//

// whether a literal names its type, e.g. 'point{1, 2}': only where the name
// decides the type, elsewhere the destination gives it, e.g. '{1, 2}'
enum class literal_typing : uint8_t { written, from_destination };

// a value that is no number, named in the messages of 'assert_value_ends'
enum class value_kind : uint8_t { instance, array };

// a type written where the destination, the index or the parameter gives it,
// 'value' is how to write the value without it, e.g. '{...}' or the zero value
// '{}'
[[noreturn]] inline auto throw_known_type(const token& type_tk,
                                          const std::string_view type_name,
                                          const std::string_view value)
    -> void {

    throw compile_error{type_tk,
                        std::format("the type {} is known here, write {}",
                                    in_quotes(type_name), in_quotes(value))};
}

// the type named at 'type_tk' is 'tp', the type of the destination
// note: compared by type, a type parameter names the type of its argument
inline auto assert_names_type(const parse_toc& tc, const token& type_tk,
                              const type& tp) -> void {

    const type& named_type{tc.get_type_or_throw(type_tk)};

    if (named_type.is_same(tp)) {
        return;
    }

    throw_type_mismatch(type_tk, tp.name(), named_type.name());
}

// 'kind' of 'tp' written at 'value_tk' is not continued nor reached into,
// e.g. the '+' of 'p + 1' or of 'i8[2]{1, 2} + 1' and the '.x' of
// 'point{1, 2}.x'; an equality gets the message of a number destination, it
// makes a condition
inline auto assert_value_ends(const tokenizer& tz, const token& value_tk,
                              const value_kind kind, const type& tp) -> void {

    const bool is_array{kind == value_kind::array};

    if (is_reached_into(tz)) {
        if (is_array) {
            throw_literal_not_operand(value_tk, "an array literal");
        }

        throw_instance_literal_not_operand(value_tk, tp.name());
    }

    if (not continues_expression(tz)) {
        return;
    }

    const std::optional<comparison_operator> op{
        comparison_of(tz.peek_operator()),
    };

    // note: instances and arrays compare only by '==' and '!='
    if (op and is_equality(*op)) {
        expr_arith::assert_no_condition_next(tz);
    }

    throw_not_a_number(value_tk, is_array ? "an array" : "an instance",
                       tp.name());
}

// a literal that names the type its destination gives, at 'type_tk' with
// 'tz' after the type; an operator after the literal is reported instead, as
// after '{...}', e.g. the '+' of 'p = point{1, 2} + 1'
[[noreturn]] inline auto
throw_known_literal_type(const tokenizer& tz, const token& type_tk,
                         const value_kind kind, const type& tp,
                         const std::string_view type_name) -> void {

    tokenizer after_literal{tz};

    const bool has_values{after_literal.peek_char_after_whitespace() == '{'};

    // note: a literal that does not end is reported by its type
    if (not has_values or after_literal.skip_enclosed()) {
        assert_value_ends(after_literal, type_tk, kind, tp);
    }

    const bool is_zero{not has_values or is_zero_value(tz)};

    throw_known_type(type_tk, type_name, is_zero ? "{}" : "{...}");
}

// an array literal at 'tk' of kind 'tm' where a single value of 'tp' is
// expected, also one reached into, e.g. 'p = [2]{1, 2}' or
// 'p = point[2]{}[0]'; a condition may compare one, which the comparison
// rejects as an operand
inline auto assert_not_array_literal(const parse_toc& tc, const tokenizer& tz,
                                     const token& tk, const term_kind tm,
                                     const type& tp) -> void {

    if (tm != term_kind::array_literal) {
        return;
    }

    if (is_literal_reached_into(tz)) {
        throw_literal_not_operand(tk, "an array literal");
    }

    if (tp.is_bool() and not is_literal_value(tz)) {
        return;
    }

    const type& element_type{array_literal_type(tc, tk)};

    throw_type_mismatch(tk, tp.name(),
                        std::format("{}[]", element_type.name()));
}

// a list in braces that holds at most 'capacity' items and the messages when
// it is full: a value after a trailing ',' is 'too_many', anything else
// 'unclosed', e.g. the '3' of '{1, 2, 3}' or the ')' of '{1, 2)'
struct full_list {
    size_t capacity{};
    std::string too_many;
    std::string unclosed;
};

// the '}' after the last item of a full list, after a trailing ',' too,
// which is appended to 'delims_tk'
[[nodiscard]] inline auto close_full_list(tokenizer& tz,
                                          std::vector<token>& delims_tk,
                                          const full_list& full) -> token {

    const std::optional<token> delimiter_tk{tz.accept_char_token(',')};

    if (delimiter_tk) {
        delims_tk.emplace_back(*delimiter_tk);
    }

    if (const std::optional<token> close_brace_tk{
            tz.accept_char_token('}'),
        }) {

        return *close_brace_tk;
    }

    // the error is at the value that is too much
    if (delimiter_tk and starts_value(tz)) {
        throw compile_error{tz, full.too_many};
    }

    throw compile_error{tz, full.unclosed};
}

// the items of a list in braces after its '{' and the delimiters between
// them, appended to 'delims_tk', up to the '}' it returns; 'full' is none
// when the length is not known; 'parse_item' parses the item at an index
// and 'delimiter_error' is the message of a missing ',' before it; a
// trailing ',' lets each item end its line the same way
[[nodiscard]] inline auto
parse_braced_items(tokenizer& tz, std::vector<token>& delims_tk,
                   const std::optional<full_list>& full,
                   const std::function_ref<std::string(size_t)> delimiter_error,
                   const std::function_ref<void(size_t)> parse_item) -> token {

    for (size_t index{}; not full or index < full->capacity; ++index) {
        // an item after the first follows a ',', a '}' ends the list without
        // one
        const bool has_delimiter{
            index > 0 and tz.peek_char_after_whitespace() != '}',
        };

        if (has_delimiter) {
            delims_tk.emplace_back(
                tz.expect_char_token(',', delimiter_error(index)));
        }

        if (const std::optional<token> close_brace_tk{
                tz.accept_char_token('}'),
            }) {

            return *close_brace_tk;
        }

        parse_item(index);
    }

    // note: only a full list leaves the loop
    assert(full);

    return close_full_list(tz, delims_tk, *full);
}

// the little endian bytes of the constant 'value' at the type 'tp', e.g. of an
// element
[[nodiscard]] inline auto bytes_of(const int64_t value, const type& tp)
    -> std::string {

    const uint64_t bits{static_cast<uint64_t>(value)};

    std::string bytes;

    for (size_t i{}; i < tp.size_bytes(); ++i) {
        bytes += static_cast<char>(bits >> (machine::bits_per_byte * i));
    }

    return bytes;
}

// the constants at the type 'tp' that 'bytes_of' packed one after the other
[[nodiscard]] inline auto constants_of(const std::string_view bytes,
                                       const type& tp) -> std::vector<int64_t> {

    std::vector<int64_t> values;

    for (size_t start{}; start < bytes.size(); start += tp.size_bytes()) {
        uint64_t bits{};

        for (size_t i{}; i < tp.size_bytes(); ++i) {
            const uint64_t byte{
                static_cast<unsigned char>(bytes.at(start + i)),
            };

            bits |= byte << (machine::bits_per_byte * i);
        }

        values.push_back(
            constant_arith::wrap_to_width(static_cast<int64_t>(bits), tp));
    }

    return values;
}

// where a part of a value is in its destination, e.g. the field 'a' and the
// element 3 for 'q.a[3]' of 'q'
class part_location final {
    // a step from a destination to a part of it: the field 'field', or the
    // element 'element_index' when 'field' is null
    struct part_step {
        const type_field* field{};
        size_t element_index{};
    };

    std::vector<part_step> steps_;

  public:
    [[nodiscard]] auto element(const size_t index) const -> part_location {
        part_location result{*this};

        result.steps_.push_back({
            .field{},
            .element_index{index},
        });

        return result;
    }

    // the path of the elements from 'first' to before 'end' of the array
    // here, e.g. the elements a zero fill writes
    [[nodiscard]] auto elements_path(const size_t first, const size_t end) const
        -> access_path {

        access_path result{path()};
        result.add_index_range(first, end);
        return result;
    }

    [[nodiscard]] auto field(const type_field& fld) const -> part_location {
        part_location result{*this};

        result.steps_.push_back({
            .field{&fld},
            .element_index{},
        });

        return result;
    }

    // the path from the destination, as the aliasing check names storage
    [[nodiscard]] auto path() const -> access_path {
        access_path result{};

        for (const part_step& step : steps_) {
            if (step.field != nullptr) {
                result.add_field(step.field->offset);
            } else {
                result.add_fixed_index(step.element_index);
            }
        }

        return result;
    }

    // the type of the part inside a destination of 'dst_type', of an array the
    // type of its elements
    [[nodiscard]] auto type_in(const type& dst_type) const -> const type& {
        const type* result{&dst_type};

        // note: an index keeps the type, that of an array is the element type
        for (const part_step& step : steps_) {
            if (step.field != nullptr) {
                result = &step.field->type_ref();
            }
        }

        return *result;
    }

    // the destination of the part inside 'dst'
    [[nodiscard]] auto within(const destination& dst) const -> destination {
        destination result{dst};

        for (const part_step& step : steps_) {
            if (step.field != nullptr) {
                result = result.field(*step.field);
            } else {
                result = result.element(step.element_index);
            }
        }

        return result;
    }
};

// 'item' compiled at the part writes all of it, e.g. a scalar, a call or a
// copy, never a literal with parts of its own
struct value_write {
    const statement* item{};
};

// constant bytes stored at the part, e.g. the elements of '{1, 2}' or the
// characters of a string
struct bytes_write {
    // the string literal, else the constant or the '{' of the list
    token src_loc_tk;
    std::string bytes;
};

// bytes that no listed value writes are zeroed, e.g. padding, unlisted fields
// and elements, the rest of an array after a string
struct zero_fill {
    token src_loc_tk;
    std::string comment;
    // from the start of the part
    size_t offset{};
    size_t size_bytes{};
};

// a comment line written before the steps it describes, e.g. "copy field
// 'x'"
struct write_comment {
    token src_loc_tk;
    std::string text;
};

// one step of writing a value in parts, see 'write_plan'
struct write_step {
    part_location at;
    std::variant<value_write, bytes_write, zero_fill, write_comment> action;
    // the paths from the destination that are written once the step is done
    std::vector<access_path> covered;
};

// the steps that write a value, in the order they are emitted, e.g. 'q =
// {{x}, y}' with 'q' of 'type st {a i8[4], b i8}': 'x' at 'a[0]', zero
// 'a[1]' to 'a[3]', then 'y' at 'b'; the compile emits it and the aliasing
// check of an assignment reads it, so what is checked is what is emitted; a
// 'dat' emits it as data
using write_plan = std::vector<write_step>;

// stores the bytes of 'bytes' at 'part_dst'
inline auto emit_bytes_write(compile_toc& tc, const bytes_write& bytes,
                             const destination& part_dst) -> void {

    const std::string_view label_kind{
        bytes.src_loc_tk.is_string() ? "str" : "init",
    };

    const auto add_constant{
        [&](const std::string_view laid_out) -> std::string {
            return tc.add_read_only_constant(label_kind, bytes.src_loc_tk,
                                             std::string{laid_out});
        },
    };

    machine& x{tc.machine()};

    x.store_bytes({bytes.src_loc_tk, tc.indent()}, bytes.bytes,
                  part_dst.operand(), part_dst.type_ref().alignment(),
                  add_constant);
}

// writes the steps of 'plan' at 'dst'
inline auto emit_write_plan(compile_toc& tc, const write_plan& plan,
                            const destination& dst) -> void {

    machine& x{tc.machine()};

    for (const write_step& step : plan) {
        const destination part_dst{step.at.within(dst)};

        if (const value_write* const value{
                std::get_if<value_write>(&step.action),
            }) {

            // the narrowing first, as in 'statement::fold_checked'
            value->item->assert_not_narrowed(tc, part_dst.type_ref());
            value->item->compile(tc, part_dst);
            continue;
        }

        if (const bytes_write* const bytes{
                std::get_if<bytes_write>(&step.action),
            }) {

            emit_bytes_write(tc, *bytes, part_dst);
            continue;
        }

        if (const zero_fill* const zero{std::get_if<zero_fill>(&step.action)}) {
            // the instance or the element type of the array at the part
            const type& part_type{part_dst.type_ref()};

            x.comment({zero->src_loc_tk, tc.indent()}, zero->comment);

            x.zero({zero->src_loc_tk, tc.indent()},
                   part_dst.operand_at(zero->offset, part_type),
                   zero->size_bytes,
                   offset_alignment(zero->offset, part_type.alignment()));

            continue;
        }

        const write_comment& comment{std::get<write_comment>(step.action)};

        x.comment({comment.src_loc_tk, tc.indent()}, comment.text);
    }
}

// a path taken whole: the copy of an instance, e.g. the 'p' of 'q = p', the
// source of a whole array copy, e.g. the 'a' of 'var b = a', or a path a call
// reads as a place, a method receiver or the array of a built-in; compiled, it
// copies the bytes of its value
class expr_path final : public statement {
    stmt_identifier path_;

  public:
    explicit expr_path(stmt_identifier path)
        : statement{path.tok()}, path_{std::move(path)} {

        set_type(path_.get_type());
    }

    //
    // overridden methods
    //

    auto source_to(std::ostream& os) const -> void override {
        path_.source_to(os);
    }

    // e.g. 'pt1 = pt2' or 'var b = a'
    auto compile(compile_toc& tc, const destination& dst) const
        -> void override {

        const type& dst_type{dst.type_ref()};

        const ident_info src_info{make_ident_info(tc, path_)};

        // note: the parse checked the type of the source
        assert(dst_type.is_same(src_info.type_ref()));

        machine& x{tc.machine()};

        machine::held_registers held{x};

        const operand src_op{path_.operand_of(tc, held)};

        const size_t size_bytes{src_info.value_size_bytes(tok())};

        // note: 0 only for an array of unknown length ('discarded_array_len'),
        //       whose code is discarded; 'copy_block' takes no size of 0

        if (size_bytes == 0) {
            return;
        }

        x.copy_block({tok(), tc.indent()}, dst.operand(), src_op, size_bytes,
                     dst_type.alignment());
    }

    [[nodiscard]] auto operand_path() const -> const stmt_identifier* override {
        return &path_;
    }

    auto visit_operands(const operand_visitor visitor) const -> void override {
        visitor(node_operand::read(path_));
    }

    //
    // statics
    //

    // the source of a whole array copy, an array of 'element_type', e.g. the
    // 'a' of 'var b = a'
    [[nodiscard]] static auto parse_whole_array(parse_toc& tc, tokenizer& tz,
                                                const type& element_type)
        -> expr_path {

        expr_path source{stmt_identifier::parse_whole_array(tc, tz)};

        const type& src_type{source.get_type()};

        if (not element_type.is_same(src_type)) {
            throw_type_mismatch(source.path_.last_token(), element_type.name(),
                                src_type.name());
        }

        return source;
    }
};

// the result of a call of a user type taken whole, e.g. the 'f()' of
// 'q = f()'; compiled, the call writes its result at the destination and
// zeroes its padding ('call_site::zero_result_padding')
// note: the call is held as a 'statement', 'stmt_call.hpp' includes this
//       header
class expr_call_result final : public statement {
    std::unique_ptr<statement> call_;

  public:
    // 'first_tk' is the first token of the call
    expr_call_result(const token& first_tk, std::unique_ptr<statement> call)
        : statement{first_tk}, call_{std::move(call)} {

        set_type(call_->get_type());
    }

    //
    // overridden methods
    //

    auto source_to(std::ostream& os) const -> void override {
        call_->source_to(os);
    }

    auto compile(compile_toc& tc, const destination& dst) const
        -> void override {

        call_->compile(tc, dst);
    }

    auto visit_operands(const operand_visitor visitor) const -> void override {
        visitor(node_operand::read(*call_));
    }
};

// note: the members that use 'expr_any' are implemented in
//       'expr_type_impl.hpp', which includes its header; 'expr_any.hpp'
//       includes this one

// an instance literal: a list of fields '{...}', or the type name alone as
// its zero value, e.g. 'point{1, 2}', '{1, 2}' or 'var p = point'
class expr_type final : public statement {
    // none for the type name alone
    token open_brace_tk_;
    // each a single value or an array at the type of its field
    std::vector<expr_any> exprs_;
    std::vector<token> delims_tk_;
    token close_brace_tk_;

  public:
    // the type name alone at 'type_tk', e.g. 'var p = point' is 'point{}'
    expr_type(const token& type_tk, const type& tp);

    // parses an 'expr_any' for each listed field after 'first_tk', the type
    // name or none at '{', e.g. 'point' of 'point{1, 2}'
    expr_type(parse_toc& tc, tokenizer& tz, const token& first_tk,
              const type& tp);

    // a vector of a class that is incomplete here needs the constructors
    // and the special members where 'expr_any' is complete

    expr_type(expr_type&&) noexcept;

    expr_type(const expr_type&) = delete;
    auto operator=(const expr_type&) -> expr_type& = delete;
    auto operator=(expr_type&&) -> expr_type& = delete;

    ~expr_type() override;

    //
    // overridden methods
    //

    auto source_to(std::ostream& os) const -> void override;

    auto visit_operands(const operand_visitor visitor) const -> void override;

    //
    // class methods
    //

    // the values of the listed fields, e.g. '1' and '2' of 'point{1, 2}'
    [[nodiscard]] auto field_values() const -> std::span<const expr_any>;

    // appends the steps that write the value at 'at'
    auto plan_writes(const toc& tc, const part_location& at,
                     write_plan& plan) const -> void;

  private:
    // appends a step that zeroes 'size_bytes' bytes, none for 0, that no
    // listed field writes, 'offset' bytes into the instance at 'at'; padding
    // too, so that instances compare equal byte by byte; 'what' names the
    // bytes in the comment line; 'covered' are the unlisted fields among the
    // bytes, none for padding
    auto plan_unwritten(const part_location& at, const std::string_view what,
                        const size_t offset, const size_t size_bytes,
                        std::vector<access_path> covered,
                        write_plan& plan) const -> void {

        if (size_bytes == 0) {
            return;
        }

        plan.push_back({
            .at{at},
            .action{
                zero_fill{
                    .src_loc_tk{tok()},
                    .comment{std::format("zero {}: {} B", what, size_bytes)},
                    .offset{offset},
                    .size_bytes{size_bytes},
                },
            },
            .covered{std::move(covered)},
        });
    }

    //
    // statics
    //

    // a field value names no field, e.g. the 'x:' of 'point{x: 1, y: 2}'
    static auto assert_field_unnamed(const tokenizer& tz) -> void {
        tokenizer probe{tz};

        const token name_tk{probe.next_token()};

        if (not name_tk.is_word() or not probe.accept_char_token(':')) {
            return;
        }

        throw compile_error{
            name_tk,
            "fields are given in order, without names, e.g. 'point{1, 2}'"};
    }
};
