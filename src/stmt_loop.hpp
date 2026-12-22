#pragma once

#include <ostream>
#include <string>

#include "ident_info.hpp"
#include "machine.hpp"
#include "statement.hpp"
#include "stmt_block.hpp"
#include "toc.hpp"
#include "token.hpp"
#include "tokenizer.hpp"
#include "ub_assigned.hpp"

// 'loop' repeats its block until a 'break', a 'return' or an 'exit' leaves
// it, e.g. 'loop { x = x + 1 if x == 9 break }'
class stmt_loop final : public statement {
    stmt_block code_;

  public:
    stmt_loop(parse_toc& tc, const token& src_loc_tk, tokenizer& tz)
        : statement{src_loc_tk}, code_{parse_code(tc, tz)} {}

    //
    // overridden methods
    //

    auto source_to(std::ostream& os) const -> void override {
        statement::source_to(os);
        code_.source_to(os);
    }

    auto compile(compile_toc& tc, [[maybe_unused]] const destination& dst) const
        -> void override {

        machine& x{tc.machine()};

        x.comment({tok(), tc.indent()}, "loop");

        const std::string label{tc.unique_label(tok(), "loop")};
        const std::string end_label{compile_toc::end_label(label)};

        x.label(tc.indent(), label);

        // a 'continue' jumps back to the head
        const compile_toc::scope_entry loop{
            tc,
            scope::loop(end_label, label),
        };

        code_.compile(tc, destination{});

        // note: emitted also after a body whose end is unreached; the jump
        //       optimization 'unreachable_jumps' drops it then

        x.branch(tc.indent(), label);
        x.label(tc.indent(), end_label);

        // the end is reached only by a 'break' that is compiled, the parse
        // rejects code after a loop without one
        tc.join_loop();
    }

    auto trace_assignment(assignment_flow& flow) const -> void override {
        flow.trace_loop([&] -> void { code_.trace_assignment(flow); });
    }

  private:
    //
    // statics
    //

    // the block parses in the scope of the loop, where 'break' and
    // 'continue' find it; the labels are made at the compile
    [[nodiscard]] static auto parse_code(parse_toc& tc, tokenizer& tz)
        -> stmt_block {

        const parse_toc::scope_entry loop{
            tc,
            scope::loop({}, {}),
        };

        return {tc, tz};
    }
};
