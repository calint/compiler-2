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
        assert(assigned.end() <= size_bytes_);

        if (assigned.size_bytes == 0) {
            return;
        }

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

    [[nodiscard]] auto size_bytes() const -> size_t { return size_bytes_; }

    //
    // statics
    //

    [[nodiscard]] static auto full(const size_t size_bytes) -> assigned_bytes {
        assigned_bytes coverage{size_bytes};

        coverage.add({
            .offset{},
            .size_bytes{size_bytes},
        });

        return coverage;
    }
};

// definite-assignment walk of the result through a function body, which also
// finds the statements that are not reached; a function without a result has
// no bytes to assign. the statements report what they do ('assign',
// 'end_path', 'record_break'), a path that names the result writes or reads
// its bytes ('stmt_identifier::record_assignment', 'assert_set_before_read'),
// and the rules that join paths are here: 'trace_loop' joins the jumps to the
// end of a loop, 'path_merge' joins the paths of an 'if'
class assignment_flow final {
    // the name of the result as declared, e.g. 'res', reported when a 'return'
    // may leave it unset
    token src_loc_tk_;

    // bytes assigned on every path reaching the current statement
    assigned_bytes assigned_;

    // bytes assigned at every jump to the end of the innermost loop, none
    // before the first
    std::optional<assigned_bytes> at_loop_end_;

    bool is_reachable_{true};

  public:
    // every path of an 'if' starts at the 'if', after it only what every path
    // that reaches its end assigned remains, and its end is reached when one
    // path reaches it; the flow continues from the merge when it ends
    class path_merge final {
        assignment_flow& flow_;
        assigned_bytes entry_;
        assigned_bytes merged_;
        bool is_reachable_{};

      public:
        explicit path_merge(assignment_flow& flow)
            : flow_{flow}, entry_{flow.assigned_},
              merged_{assigned_bytes::full(flow.assigned_.size_bytes())} {}

        path_merge(const path_merge&) = delete;
        path_merge(path_merge&&) = delete;
        auto operator=(const path_merge&) -> path_merge& = delete;
        auto operator=(path_merge&&) -> path_merge& = delete;

        ~path_merge() {
            flow_.assigned_ = std::move(merged_);
            flow_.is_reachable_ = is_reachable_;
        }

        // 'path' has 'trace_assignment(assignment_flow&)'
        auto trace(const auto& path) -> void {
            begin_path();
            path.trace_assignment(flow_);
            join_path();
        }

        // a path without statements, e.g. that of an 'if' without 'else'
        auto trace_empty() -> void {
            begin_path();
            join_path();
        }

        // a path that never runs, e.g. a branch false at the parse, is still
        // checked as if it ran from the 'if', as in the compile
        // ('compile_toc::check_skipped'); it leaves the merge and the jumps to
        // the loop end as they were
        auto trace_skipped(const auto& path) -> void {
            const std::optional<assigned_bytes> saved_at_loop_end{
                flow_.at_loop_end_,
            };

            begin_path();
            path.trace_assignment(flow_);
            flow_.at_loop_end_ = saved_at_loop_end;
        }

      private:
        // every path starts at the 'if', which is reached: a statement that is
        // not is rejected ('stmt_block::trace_assignment'); the conditions
        // before a path assign nothing, so it starts with what the 'if' has
        auto begin_path() -> void {
            flow_.assigned_ = entry_;
            flow_.is_reachable_ = true;
        }

        // the path that ran ends here, like 'compile_toc::path_merge'
        // note: an unreached path has every byte set ('end_path')
        auto join_path() -> void {
            merged_.intersect(flow_.assigned_);
            is_reachable_ = is_reachable_ or flow_.is_reachable_;
        }
    };

    assignment_flow(const token& src_loc_tk, const size_t size_bytes)
        : src_loc_tk_{src_loc_tk}, assigned_{size_bytes} {}

    // note: an unreached end has every byte set ('end_path')
    auto assert_set_at_return() const -> void {
        if (assigned_.is_full()) {
            return;
        }

        throw compile_error{
            src_loc_tk_,
            std::format("function may return without setting its result {}",
                        in_quotes(src_loc_tk_.text()))};
    }

    // the result is assigned these bytes
    auto assign(const byte_range bytes) -> void { assigned_.add(bytes); }

    // a path that never reaches the next statement cannot narrow a merge
    auto end_path() -> void {
        assigned_ = assigned_bytes::full(assigned_.size_bytes());
        is_reachable_ = false;
    }

    [[nodiscard]] auto is_reachable() const -> bool { return is_reachable_; }

    // the result has these bytes assigned on every path reaching here
    [[nodiscard]] auto is_set(const byte_range bytes) const -> bool {
        return assigned_.covers(bytes);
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
        assert(is_reachable_);

        // the first jump sets the coverage, later ones narrow it
        if (not at_loop_end_) {
            at_loop_end_ = assigned_;
        } else {
            at_loop_end_->intersect(assigned_);
        }
    }

    // the end of the loop that 'body' traces is reached only at its jumps to
    // the end and has what all of them assigned, like 'compile_toc::pop_scope';
    // a loop without one is left only by 'return' or 'exit'
    auto trace_loop(const std::function_ref<void()> body) -> void {
        // every iteration starts with at least the coverage at the loop, the
        // jumps of the body are its own
        std::optional<assigned_bytes> outer_at_loop_end{
            std::exchange(at_loop_end_, std::nullopt),
        };

        body();

        const std::optional<assigned_bytes> body_at_loop_end{
            std::exchange(at_loop_end_, std::move(outer_at_loop_end)),
        };

        end_path();

        if (body_at_loop_end) {
            assigned_ = *body_at_loop_end;
            is_reachable_ = true;
        }
    }
};
