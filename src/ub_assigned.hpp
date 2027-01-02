#pragma once

#include <algorithm>
#include <cassert>
#include <cstddef>
#include <format>
#include <functional>
#include <optional>
#include <utility>
#include <vector>

#include "compile_error.hpp"
#include "token.hpp"
#include "type.hpp"

// definite assignment: which bytes of the result of a function are set before
// they are read and before the function returns; a variable is set where it is
// declared (README 3.10)

// the bytes of a result that are definitely assigned, as byte ranges so that
// the cost follows the assignments, not the size of the result
class assigned_bytes final {
    size_t size_bytes_{};
    // sorted by offset, none empty, overlapping or adjacent
    std::vector<byte_range> ranges_;

  public:
    explicit assigned_bytes(const size_t size_bytes)
        : size_bytes_{size_bytes} {}

    auto add(const byte_range assigned) -> void {
        // note: an array or an instance is never empty, nor is an element or a
        //       field of it

        assert(assigned.size_bytes != 0);
        assert(assigned.end() <= size_bytes_);

        std::vector<byte_range> result;
        byte_range joined{assigned};

        for (const byte_range& range : ranges_) {
            if (range.end() < joined.offset) {
                result.push_back(range);
                continue;
            }

            if (joined.end() < range.offset) {
                result.push_back(joined);
                joined = range;
                continue;
            }

            const size_t first{std::min(range.offset, joined.offset)};
            const size_t end{std::max(range.end(), joined.end())};

            joined = {
                .offset{first},
                .size_bytes{end - first},
            };
        }

        result.push_back(joined);
        ranges_ = std::move(result);
    }

    // note: one range suffices, 'add' joins adjacent ranges
    [[nodiscard]] auto covers(const byte_range accessed) const -> bool {
        if (accessed.size_bytes == 0) {
            return true;
        }

        return std::ranges::any_of(
            ranges_, [&accessed](const byte_range& range) -> bool {
                return range.offset <= accessed.offset and
                       accessed.end() <= range.end();
            });
    }

    // keeps only the bytes assigned on both paths
    // note: the pieces keep the order and the gaps of both lists, so
    //       'ranges_' stays sorted and none are adjacent
    auto intersect(const assigned_bytes& other) -> void {
        assert(size_bytes_ == other.size_bytes_);

        std::vector<byte_range> result;

        for (const byte_range& lhs : ranges_) {
            for (const byte_range& rhs : other.ranges_) {
                const size_t first{std::max(lhs.offset, rhs.offset)};
                const size_t end{std::min(lhs.end(), rhs.end())};

                if (first < end) {
                    result.push_back({
                        .offset{first},
                        .size_bytes{end - first},
                    });
                }
            }
        }

        ranges_ = std::move(result);
    }

    [[nodiscard]] auto is_full() const -> bool {
        return covers({
            .offset{},
            .size_bytes{size_bytes_},
        });
    }
};

// definite-assignment walk of the result through a function body, which also
// finds the statements that are not reached; a function without a result has
// no bytes to assign. the statements report what they do ('assign',
// 'end_path', 'record_break'), a path that names the result writes or reads
// its bytes ('stmt_identifier::record_assignment', 'assert_set_before_read'),
// and the rule that joins paths is here ('join'): 'trace_loop' joins the jumps
// to the end of a loop, 'path_merge' the paths of an 'if'
class assignment_flow final {
    // the name of the result as declared, e.g. 'res', reported when a 'return'
    // may leave it unset
    token src_loc_tk_;

    // bytes assigned on every path that reaches a point, none when no path
    // does
    using coverage = std::optional<assigned_bytes>;

    // at the current statement
    coverage assigned_;

    // at the end of the innermost loop, by the jumps to it so far
    coverage at_loop_end_;

  public:
    // every path of an 'if' starts at the 'if', its end joins the paths that
    // reach it; the flow continues from the merge when it ends
    class path_merge final {
        assignment_flow& flow_;
        coverage entry_;
        coverage merged_;

      public:
        explicit path_merge(assignment_flow& flow)
            : flow_{flow}, entry_{flow.assigned_} {

            // note: a block traces only a reached statement
            assert(entry_);
        }

        path_merge(const path_merge&) = delete;
        path_merge(path_merge&&) = delete;
        auto operator=(const path_merge&) -> path_merge& = delete;
        auto operator=(path_merge&&) -> path_merge& = delete;

        ~path_merge() { flow_.assigned_ = std::move(merged_); }

        // 'path' has 'trace_assignment(assignment_flow&)'
        auto trace(const auto& path) -> void {
            flow_.assigned_ = entry_;
            path.trace_assignment(flow_);
            join(merged_, flow_.assigned_);
        }

        // a path without statements, e.g. that of an 'if' without 'else'
        auto trace_empty() -> void { join(merged_, entry_); }

        // a path that never runs, e.g. a branch false at the parse, is still
        // checked as if it ran from the 'if', as in the compile
        // ('compile_toc::check_skipped'); it leaves the merge and the jumps to
        // the loop end as they were
        auto trace_skipped(const auto& path) -> void {
            const coverage saved_at_loop_end{flow_.at_loop_end_};

            flow_.assigned_ = entry_;
            path.trace_assignment(flow_);
            flow_.at_loop_end_ = saved_at_loop_end;
        }
    };

    assignment_flow(const token& src_loc_tk, const size_t size_bytes)
        : src_loc_tk_{src_loc_tk}, assigned_{assigned_bytes{size_bytes}} {}

    auto assert_set_at_return() const -> void {
        if (not assigned_ or assigned_->is_full()) {
            return;
        }

        throw compile_error{
            src_loc_tk_,
            std::format("function may return without setting its result {}",
                        in_quotes(src_loc_tk_.text()))};
    }

    // the result is assigned these bytes
    auto assign(const byte_range bytes) -> void {
        // note: a block traces only a reached statement
        assert(assigned_);

        assigned_->add(bytes);
    }

    // the path never reaches the next statement
    auto end_path() -> void { assigned_.reset(); }

    [[nodiscard]] auto is_reachable() const -> bool {
        return assigned_.has_value();
    }

    // the result has these bytes assigned on every path reaching here
    [[nodiscard]] auto is_set(const byte_range bytes) const -> bool {
        // note: a block traces only a reached statement
        assert(assigned_);

        return assigned_->covers(bytes);
    }

    // a 'break' leaves the innermost loop, whose end is then reached, and the
    // code after it unreached, like 'compile_toc::record_break'
    auto record_break() -> void {
        record_jump_to_loop_end();
        end_path();
    }

    // a jump to the end of the innermost loop that does not end the path,
    // e.g. the skip of a 'foo' body that runs zero times
    auto record_jump_to_loop_end() -> void {
        // note: a block traces only a reached statement
        assert(assigned_);

        join(at_loop_end_, assigned_);
    }

    // the end of the loop that 'body' traces is reached only at its jumps to
    // the end and has what all of them assigned, like 'compile_toc::pop_scope';
    // a loop without one is left only by 'return' or 'exit'
    auto trace_loop(const std::function_ref<void()> body) -> void {
        // every iteration starts with at least the coverage at the loop, the
        // jumps of the body are its own
        coverage outer_at_loop_end{std::exchange(at_loop_end_, std::nullopt)};

        body();

        assigned_ = std::exchange(at_loop_end_, std::move(outer_at_loop_end));
    }

  private:
    //
    // statics
    //

    // 'path' reaches the point of 'joined' too, where only what both assigned
    // remains; a path that does not reach it changes nothing
    static auto join(coverage& joined, const coverage& path) -> void {
        if (not path) {
            return;
        }

        if (not joined) {
            joined = path;
            return;
        }

        joined->intersect(*path);
    }
};
