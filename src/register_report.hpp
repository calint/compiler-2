#pragma once

// the texts of the report of the use of registers, after the code with
// '--report=registers' and in an error about registers, e.g. that they ran out

#include <algorithm>
#include <cassert>
#include <cstddef>
#include <format>
#include <functional>
#include <map>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "compile_error.hpp"
#include "machine.hpp"
#include "register_pool.hpp"
#include "token.hpp"

// the registers each frame holds, as the text of the report of the use of
// registers: who holds what and what a 'noinline' frame would give
struct register_use_report final {
  private:
    // a frame that the registers held above it make worth making 'noinline'
    struct candidate {
        std::string name;
        // the registers held by the frame and the frames it inlines
        size_t inside{};
        // the registers held by its callers
        size_t saved{};
    };

    // the column of the registers held by a frame, its number is right aligned
    // under the heading
    static constexpr std::string_view held_heading_{"held"};
    static constexpr size_t held_width_{held_heading_.size() + 2};
    // note: +2 because the heading is indented by two

  public:
    // a frame and the registers it holds, each as 'name location'
    struct frame_use {
        // the name of the frame, e.g. 'sum (noinline body)'
        std::string callee;

        // the name and, but for the outermost frame, where it was called
        std::string label;

        std::vector<std::string> registers;
    };

    std::string heading;
    // the scratch registers that can be live, less the ones the backend holds
    size_t register_total{};
    // the scratch registers that a 'noinline' body starts with
    size_t noinline_register_total{};
    // the live registers fixed by an instruction or the calling convention
    size_t named_count{};
    // at a failure, the scratch registers that an operation keeps from being
    // picked without holding them, e.g. those a helper call changes
    size_t kept_count{};
    std::vector<frame_use> frames;

    [[nodiscard]] auto lines() const -> std::vector<std::string> {
        std::vector<std::string> text{heading_lines()};
        text.append_range(frame_lines());
        text.append_range(noinline_lines());
        return text;
    }

  private:
    [[nodiscard]] auto
    candidate_lines(const std::vector<candidate>& found) const
        -> std::vector<std::string> {

        // the name is last so that a long one does not push the numbers apart,
        // the numbers are right aligned under their headings
        constexpr std::string_view inside_heading{"held inside"};
        constexpr std::string_view saved_heading{"saved at the call"};
        constexpr size_t column_gap{2};
        constexpr size_t inside_width{inside_heading.size() + column_gap};
        constexpr size_t saved_width{saved_heading.size() + column_gap};

        std::vector<std::string> text{
            "",
            std::format("these frames are not noinline, making one noinline "
                        "starts its body with all {} registers free and "
                        "saves the registers held above it around the call, "
                        "as estimated from the inlined code:",
                        noinline_register_total),
            "",
            std::format("  {}  {}  candidate frame", inside_heading,
                        saved_heading),
        };

        for (const candidate& entry : found) {
            text.push_back(std::format(
                "{}{}  {}", right_aligned(entry.inside, inside_width),
                right_aligned(entry.saved, saved_width), entry.name));
        }

        return text;
    }

    // the frames whose callers hold registers, 'frames' is outermost first
    [[nodiscard]] auto candidates() const -> std::vector<candidate> {
        std::vector<candidate> found;
        size_t saved{};
        size_t inside{live_count()};

        for (const frame_use& use : frames) {
            if (saved > 0) {
                found.push_back({
                    .name{use.callee},
                    .inside{inside},
                    .saved{saved},
                });
            }

            saved += use.registers.size();
            inside -= use.registers.size();
        }

        return found;
    }

    [[nodiscard]] auto frame_lines() const -> std::vector<std::string> {
        // the label of a frame follows the number and two spaces, its
        // registers are indented two more
        const std::string register_indent(held_width_ + 4, ' ');

        std::vector<std::string> text;

        for (const frame_use& use : frames) {
            text.push_back(std::format(
                "{}  {}", right_aligned(use.registers.size(), held_width_),
                use.label));

            for (const std::string& held : use.registers) {
                text.push_back(std::format("{}{}", register_indent, held));
            }
        }

        return text;
    }

    [[nodiscard]] auto heading_lines() const -> std::vector<std::string> {
        const std::string named_note{
            named_count == 0
                ? std::string{}
                : std::format(", {} named by instructions", named_count),
        };

        const std::string kept_note{
            kept_count == 0
                ? std::string{}
                : std::format(", {} kept by the operation", kept_count),
        };

        return {
            std::format("{}: {} of {} registers live{}{}", heading,
                        live_count(), register_total, named_note, kept_note),
            "",
            std::format("{}  frame, registers (allocated at)",
                        right_aligned(held_heading_, held_width_)),
        };
    }

    [[nodiscard]] auto live_count() const -> size_t {
        size_t live{};

        for (const frame_use& use : frames) {
            live += use.registers.size();
        }

        return live;
    }

    [[nodiscard]] auto noinline_lines() const -> std::vector<std::string> {
        // a lone frame makes no call that 'noinline' could change
        if (frames.size() < 2) {
            return {};
        }

        const std::vector<candidate> found{candidates()};

        if (found.empty()) {
            return {
                "",
                "no noinline frame helps, the registers are held by the "
                "innermost frame, simplify its expression",
            };
        }

        return candidate_lines(found);
    }

    //
    // statics
    //

    // 'std::format' takes a dynamic width of 'int' but not of 'size_t'
    [[nodiscard]] static auto right_aligned(const std::string_view text,
                                            const size_t width) -> std::string {

        // note: the texts are register counts and the fixed headings
        assert(text.size() <= width);

        return std::string(width - text.size(), ' ') + std::string{text};
    }

    [[nodiscard]] static auto right_aligned(const size_t number,
                                            const size_t width) -> std::string {

        return right_aligned(std::format("{}", number), width);
    }
};

// the texts of the report of the use of registers, from what the trace of a
// machine recorded and how the machine names its registers
class register_reporter final {
    std::reference_wrapper<const machine> machine_;

  public:
    explicit register_reporter(const machine& backend) : machine_{backend} {}

    // see 'machine::register_error', the registers held now
    [[nodiscard]] auto make_error(const token& src_loc_tk, std::string message,
                                  const compile_error::error_kind kind) const
        -> compile_error {

        compile_error error{src_loc_tk, std::move(message), kind};

        // the lines of text of the message of an error are not longer than
        // this, the rows of its tables may be
        constexpr size_t max_detail_width{80};

        const machine& x{machine_.get()};

        const register_pool& pool{x.state_.registers};

        const std::vector<std::string> lines{
            report_lines("register use at the failure", pool.allocations(),
                         x.state_.trace.frames(), kept_register_count()),
        };

        for (const std::string& part : wrapped_lines(lines, max_detail_width)) {
            error.detail += error.detail.empty() ? "" : "\n";
            error.detail += part;
        }

        return error;
    }

    // the use of registers at the busiest point of the build, then over the
    // whole build per callee and per call of a body of its own, as lines
    // after the code when asked for, else none
    [[nodiscard]] auto peak_report() const -> std::vector<std::string> {
        const machine& x{machine_.get()};

        const register_trace& trace{x.state_.trace};

        if (not trace.is_enabled()) {
            return {};
        }

        const register_trace::peak_use& peak{trace.peak()};

        std::vector<std::string> lines{
            report_lines("register use at the peak", peak.allocations,
                         peak.frames, 0),
        };

        lines.append_range(peak_note_lines(peak.frames));
        lines.append_range(callee_lines());
        lines.append_range(noinline_call_lines());

        // room for the comment marker and a space of the assembly output
        constexpr size_t max_line_width{78};

        return wrapped_lines(lines, max_line_width);
    }

  private:
    // e.g. 'top called at 36:33'
    [[nodiscard]] auto called_at(const register_trace::frame& frame) const
        -> std::string {

        const machine& x{machine_.get()};

        return std::format("{} called at {}", frame.name,
                           x.location_text(frame.call_site_tk));
    }

    // the most registers one call of each callee holds itself
    [[nodiscard]] auto callee_lines() const -> std::vector<std::string> {
        std::vector<std::string> lines{
            "",
            "per callee, the most registers one call holds itself",
            "",
            "  own  calls  callee",
        };

        const machine& x{machine_.get()};

        const register_call_log& calls{x.call_log_};

        const std::map<std::string, register_call_log::callee_use> uses{
            calls.callees(),
        };

        for (const auto& [name, use] :
             descending(uses, &register_call_log::callee_use::own_peak)) {

            lines.push_back(
                std::format("{:>5}{:>7}  {}", use.own_peak, use.calls, name));
        }

        return lines;
    }

    // an entry per frame, its registers still empty: the first is the
    // function being compiled, the others are the calls inlined in it
    [[nodiscard]] auto
    frame_uses(const std::vector<register_trace::frame>& frames) const
        -> std::vector<register_use_report::frame_use> {

        // note: only the global initializers compile outside a function
        if (frames.empty()) {
            return {
                {
                    .callee{"global initializers"},
                    .label{"global initializers"},
                    .registers{},
                },
            };
        }

        std::vector<register_use_report::frame_use> uses;

        for (const auto [index, frame] : std::views::enumerate(frames)) {
            uses.push_back({
                .callee{frame.name},
                .label{index == 0 ? frame.name : called_at(frame)},
                .registers{},
            });
        }

        return uses;
    }

    // the scratch registers that are unavailable but not allocated: an
    // operation keeps them for its operands or the registers it changes
    [[nodiscard]] auto kept_register_count() const -> size_t {
        const machine& x{machine_.get()};

        const register_pool& pool{x.state_.registers};

        size_t kept{};

        for (const std::string_view name : x.scratch_registers()) {
            const bool is_allocated{
                std::ranges::contains(pool.allocations(), x.pool_index(name),
                                      &register_pool::allocation::index),
            };

            if (x.is_register_unavailable(name) and not is_allocated) {
                ++kept;
            }
        }

        return kept;
    }

    // the registers that the calls of each function with a body of its own save
    // note: a call made in a body of its own also saves its frame base, which
    //       the other counts of the report leave out, see
    //       'machine::registers_saved_by_call'
    [[nodiscard]] auto noinline_call_lines() const -> std::vector<std::string> {
        const machine& x{machine_.get()};

        const register_call_log& calls{x.call_log_};

        const std::map<std::string, register_call_log::noinline_use> uses{
            calls.noinline_uses(),
        };

        if (uses.empty()) {
            return {};
        }

        std::vector<std::string> lines{
            "",
            "calls of functions with a body of their own save the registers "
            "held at the call, in a noinline body also its frame base",
            "",
            "  saved  calls  callee, most saved at",
        };

        for (const auto& [name, use] :
             descending(uses, &register_call_log::noinline_use::saved_peak)) {

            lines.push_back(std::format("{:>7}{:>7}  {} {}", use.saved_peak,
                                        use.calls, name,
                                        x.location_text(use.peak_site_tk)));
        }

        return lines;
    }

    // what to know when the peak is in a function with a body of its own
    [[nodiscard]] auto
    peak_note_lines(const std::vector<register_trace::frame>& frames) const
        -> std::vector<std::string> {

        if (frames.empty() or
            frames.front().kind != register_trace::frame_kind::noinline_body) {

            return {};
        }

        const machine& x{machine_.get()};

        return {
            "",
            std::format("the peak is in a function with a body of its own, "
                        "compiled with all {} registers free, its callers are "
                        "not on this stack",
                        x.noinline_body_register_count()),
        };
    }

    // e.g. 'rax 153:31 (named)'
    [[nodiscard]] auto
    register_text(const register_pool::allocation& allocated) const
        -> std::string {

        const machine& x{machine_.get()};

        return std::format("{} {}{}", x.register_display_name(allocated.index),
                           x.location_text(allocated.src_loc_tk),
                           allocated.holder == register_pool::holder_kind::named
                               ? " (named)"
                               : "");
    }

    // what each frame of 'frames' holds of the 'allocations', as lines of
    // text; 'kept' counts the registers an operation keeps at a failure
    [[nodiscard]] auto
    report_lines(const std::string_view heading,
                 const std::span<const register_pool::allocation> allocations,
                 const std::vector<register_trace::frame>& frames,
                 const size_t kept) const -> std::vector<std::string> {

        std::vector<register_use_report::frame_use> uses{frame_uses(frames)};
        size_t named{};

        for (const register_pool::allocation& allocated : allocations) {
            if (not register_trace::is_listed(allocated)) {
                continue;
            }

            assert(allocated.frame < uses.size());

            uses.at(allocated.frame)
                .registers.push_back(register_text(allocated));

            if (allocated.holder == register_pool::holder_kind::named) {
                ++named;
            }
        }

        const machine& x{machine_.get()};

        const register_use_report report{
            .heading{heading},
            .register_total{x.scratch_register_count(allocations)},
            .noinline_register_total{x.noinline_body_register_count()},
            .named_count{named},
            .kept_count{kept},
            .frames{std::move(uses)},
        };

        return report.lines();
    }

    //
    // statics
    //

    // the entries ordered by the member 'peak', the highest first, ties in
    // the order of their names
    template <typename use_t>
    [[nodiscard]] static auto
    descending(const std::map<std::string, use_t>& entries,
               size_t use_t::* const peak)
        -> std::vector<std::pair<std::string, use_t>> {

        std::vector<std::pair<std::string, use_t>> ordered{
            entries.begin(),
            entries.end(),
        };

        std::ranges::stable_sort(
            ordered, [peak](const auto& lhs, const auto& rhs) -> bool {
                return lhs.second.*peak > rhs.second.*peak;
            });

        return ordered;
    }

    // breaks a line of text that is too long at its spaces; an indented line,
    // a row of a table, stays whole so that its columns stay in place
    [[nodiscard]] static auto wrapped(const std::string& line,
                                      const size_t width)
        -> std::vector<std::string> {

        if (line.starts_with(' ')) {
            return {line};
        }

        std::vector<std::string> parts;
        std::string rest{line};

        while (rest.size() > width) {
            const size_t space{rest.rfind(' ', width)};

            // note: the lines of text have no word longer than the width
            assert(space != std::string::npos);

            parts.push_back(rest.substr(0, space));
            rest = rest.substr(space + 1);
            // note: +1 because the space that the line broke at is dropped
        }

        parts.push_back(std::move(rest));

        return parts;
    }

    [[nodiscard]] static auto
    wrapped_lines(const std::vector<std::string>& lines, const size_t width)
        -> std::vector<std::string> {

        std::vector<std::string> parts;

        for (const std::string& line : lines) {
            parts.append_range(wrapped(line, width));
        }

        return parts;
    }
};

// declared in 'machine'
inline auto machine::register_error(const token& src_loc_tk,
                                    std::string message,
                                    const compile_error::error_kind kind) const
    -> compile_error {

    return register_reporter{*this}.make_error(src_loc_tk, std::move(message),
                                               kind);
}

// declared in 'machine'
inline auto machine::register_peak_report() const -> std::vector<std::string> {
    return register_reporter{*this}.peak_report();
}
