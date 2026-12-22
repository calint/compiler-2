#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <ostream>
#include <vector>

#include "compile_error.hpp"
#include "decouple.hpp"
#include "ident_info.hpp"
#include "statement.hpp"
#include "toc.hpp"
#include "token.hpp"
#include "tokenizer.hpp"
#include "ub_assigned.hpp"

// whether a block may be one statement without braces, a function body may not
enum class block_braces : uint8_t { optional, required };

// a function body without its '{', e.g. 'func f() -> int {' or
// 'func f(): int {' is told how a result is named
[[noreturn]] inline auto throw_no_body_brace(const tokenizer& tz) -> void {
    const char next{tz.peek_char_after_whitespace()};

    if (next == '-' or next == ':') {
        throw compile_error{tz, "expected '{' to begin block, a result is "
                                "named after the ')', e.g. 'func f() res "
                                "i32 {'"};
    }

    throw compile_error{tz, "expected '{' to begin block"};
}

// a scope of statements, '{...}' or one statement without braces; its
// declarations end with it, and each block is one level of the parse nesting
// limit
class stmt_block final : public statement {
    // none for one statement without braces
    std::optional<token> open_brace_tk_;
    std::vector<std::unique_ptr<statement>> statements_;
    std::optional<token> close_brace_tk_;

  public:
    // without '{' the block is one statement, an error when braces are
    // required, e.g. the 'exit(1)' of 'if a == 1 exit(1)'
    stmt_block(parse_toc& tc, tokenizer& tz, const block_braces braces = {})
        : statement{tz.peek_token_position()},
          open_brace_tk_{tz.accept_char_token('{')} {

        // note: 'tok' is at the '{' or at the one statement
        const parse_toc::parse_nesting_scope nesting{tc, tok()};

        // note: only the body of a function requires them
        if (is_one_statement() and braces == block_braces::required) {
            throw_no_body_brace(tz);
        }

        const parse_toc::scope_entry block{tc, scope::block()};

        if (is_one_statement()) {
            parse_single_statement(tc, tz);
        } else {
            parse_statements(tc, tz);
        }
    }

    // note: the body of a 'stmt_def_func' parses after its signature has
    //       registered the function and declared its names, in the
    //       constructor's body, so it starts empty; every other node is made
    //       whole by its constructor

    stmt_block() = default;

    //
    // overridden methods
    //

    auto source_to(std::ostream& os) const -> void override {
        token::source_to(os, open_brace_tk_);

        for (const std::unique_ptr<statement>& s : statements_) {
            s->source_to(os);
        }

        token::source_to(os, close_brace_tk_);
    }

    // a statement in a block has no destination, its value is not used
    auto compile(compile_toc& tc, [[maybe_unused]] const destination& dst) const
        -> void override {

        const compile_toc::scope_entry block{tc, scope::block()};

        compile_from(tc, 0);
    }

    // also rejects a statement that no path reaches
    auto trace_assignment(assignment_flow& flow) const -> void override {
        for (const std::unique_ptr<statement>& s : statements_) {
            // e.g. a statement after 'return', 'break', 'continue', 'exit'
            // or a 'loop' without 'break'
            if (not flow.is_reachable()) {
                throw compile_error{s->tok(),
                                    "statement is not reached, the path "
                                    "before it does not continue"};
            }

            s->trace_assignment(flow);
        }
    }

    //
    // class methods
    //

    [[nodiscard]] auto is_empty() const -> bool { return statements_.empty(); }

  private:
    // the parse rejects a statement after a path that does not continue; the
    // compile stops after what it folds and the parse could not, e.g. an 'if'
    // on a constant argument of an inlined call, and the code after it holds
    // the compile rules too, see 'compile_toc::check_skipped'
    auto compile_from(compile_toc& tc, const size_t first) const -> void {
        for (size_t i{first}; i < statements_.size(); ++i) {
            // e.g. the code after an 'if' whose folded branch returns, or of
            // a branch whose condition never returns, as 'stop() == 1' with
            // 'stop' an inlined 'exit'; 'check_skipped' compiles it as reached
            if (not tc.is_reachable()) {
                tc.check_skipped([&] -> void { compile_from(tc, i); });
                return;
            }

            const statement& stmt{*statements_.at(i)};

            const compile_toc::indent_scope nested{tc, tc.indent() + 1};

            stmt.compile(tc, destination{});
        }
    }

    [[nodiscard]] auto is_one_statement() const -> bool {
        return not open_brace_tk_;
    }

    // a block without braces is one statement
    auto parse_single_statement(parse_toc& tc, tokenizer& tz) -> void {
        if (const std::optional<token> close_brace_tk{
                tz.accept_char_token('}'),
            }) {

            throw compile_error{*close_brace_tk,
                                "unexpected '}' in single statement block"};
        }

        const token tk{tz.next_token()};

        // e.g. the source ended after 'loop', inside the braces of a function
        // body
        if (tk.is_none()) {
            tz.throw_unclosed_block();
        }

        // e.g. the 'else' of 'if a == 1 else {...}', a branch without code
        if (tk.is_text("else")) {
            throw compile_error{tk,
                                "unexpected 'else' in single statement block"};
        }

        statements_.emplace_back(parse_statement(tc, tz, tk));
    }

    // the statements up to the '}', e.g. 'var a = 1 exit(a)' of
    // '{ var a = 1 exit(a) }'
    auto parse_statements(parse_toc& tc, tokenizer& tz) -> void {
        while (true) {
            close_brace_tk_ = tz.accept_char_token('}');

            if (close_brace_tk_) {
                return;
            }

            // a '{' starts a subblock, e.g. '{ { a = 1 } b = 2 }'
            if (tz.peek_char_after_whitespace() == '{') {
                statements_.emplace_back(std::make_unique<stmt_block>(tc, tz));
                continue;
            }

            const token tk{tz.next_token()};

            // e.g. the source ended before the '}'
            if (tk.is_none()) {
                tz.throw_unclosed_block();
            }

            statements_.emplace_back(parse_statement(tc, tz, tk));
        }
    }
};
