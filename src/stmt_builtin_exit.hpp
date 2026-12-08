#pragma once

#include <cstdint>
#include <format>
#include <optional>
#include <ostream>

#include "ident_info.hpp"
#include "machine.hpp"
#include "operand.hpp"
#include "statement.hpp"
#include "stmt_call.hpp"
#include "token.hpp"
#include "ub_assigned.hpp"

// 'exit(code)' ends the program with 'code', the path after it is not
// reached
class stmt_builtin_exit final : public statement {
    // the operating system keeps the low 8 bits of the code
    static constexpr int64_t max_code_{255};

    builtin_arguments args_;

  public:
    stmt_builtin_exit(parse_toc& tc, const token& src_loc_tk, tokenizer& tz)
        : statement{src_loc_tk}, args_{tc, tz, src_loc_tk, {}, 1, 1} {

        assert_constant_code_fits(tc);
    }

    //
    // overridden methods
    //

    auto source_to(std::ostream& os) const -> void override {
        statement::source_to(os);
        args_.source_to(os);
    }

    auto compile(compile_toc& tc, [[maybe_unused]] const destination& dst) const
        -> void override {

        comment_source(tc);

        machine& x{tc.machine()};

        // note: the code is compiled into the register of the exit, without a
        //       scratch register, so an argument that needs that register is
        //       rejected, e.g. 'arrays_equal' on x86_64 (README chapter 8)

        machine::held_registers held{x};

        const operand exit_code{
            held.alloc_named_register({tok(), tc.indent()},
                                      x.exit_code_register(),
                                      tc.builtins().default_type()),
        };

        args_.at(0).compile(tc, destination::of_register(exit_code));

        x.exit({tok(), tc.indent()}, exit_code);

        tc.end_path();
    }

    // the program ends here, so this path never returns and cannot leave the
    // result unset
    auto trace_assignment(assignment_flow& flow) const -> void override {
        assert_result_set_before_read(flow);
        flow.end_path();
    }

    auto visit_operands(const operand_visitor visitor) const -> void override {
        args_.visit_operands(visitor, std::nullopt);
    }

  private:
    // a constant code outside the low 8 bits would end with another code,
    // e.g. 'exit(-1)' with 255, that of a 'bounds' panic; a run-time code
    // keeps its low 8 bits (README chapter 8)
    auto assert_constant_code_fits(const toc& tc) const -> void {
        const expr_any& code_arg{args_.at(0)};

        // note: a constant that does not fit the default type is rejected
        //       as narrowed, not reported by its wrapped value

        const std::optional<int64_t> code{code_arg.constant_value(tc)};

        if (not code or (*code >= 0 and *code <= max_code_)) {
            return;
        }

        throw compile_error{
            code_arg.tok(),
            std::format("exit code {} is outside 0 to {}, the operating "
                        "system keeps only the low 8 bits",
                        *code, max_code_)};
    }
};
