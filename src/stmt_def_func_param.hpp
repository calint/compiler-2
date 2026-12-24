#pragma once

#include <format>
#include <optional>
#include <ostream>
#include <string>
#include <string_view>
#include <vector>

#include "compile_error.hpp"
#include "statement.hpp"
#include "toc.hpp"
#include "token.hpp"

// a parameter 'name [mut] [type][[]]', or the implicit 'self' of a method,
// which has no source
class stmt_def_func_param final : public statement {
    // the '[]' of 'arr i32[]'
    struct bracket_tokens {
        token open_bracket_tk;
        token close_bracket_tk;
    };

  public:
    // the tokens of a parameter 'name [mut] [type][[]]', before the type is
    // resolved
    struct syntax {
        token name_tk;
        std::optional<token> mut_tk;
        // none for the default type
        std::optional<token> type_tk;
        // none when not an array
        std::optional<bracket_tokens> brackets;

        [[nodiscard]] auto is_array() const -> bool {
            return brackets.has_value();
        }

        //
        // statics
        //

        // e.g. 'v', 'v i32', 'arr[]' and 'arr i32[]' have the default type or
        // an explicit one, brackets follow the type
        [[nodiscard]] static auto read(const parse_toc& tc, tokenizer& tz)
            -> syntax {

            const token name_tk{tz.next_token()};

            if (not name_tk.is_word()) {
                throw compile_error{name_tk, "expected a parameter name"};
            }

            // e.g. 'mut a i8[]', a method has its 'mut' before the name
            if (name_tk.is_text("mut")) {
                throw compile_error{
                    name_tk,
                    "'mut' follows the name of a parameter, e.g. 'a mut i8[]'",
                };
            }

            // where it is read, also in a generic definition that no instance
            // parses, e.g. the 'if' of 'func f<T type>(a, if b T)'
            tc.assert_name_before_type(name_tk);
            tc.assert_valid_unqualified_name(name_tk);

            // 'mut' after the name allows the body to write the parameter
            const std::optional<token> mut_tk{tz.accept_word_token("mut")};

            const std::optional<token> type_tk{read_declared_type(tc, tz)};

            syntax param{
                .name_tk{name_tk},
                .mut_tk{mut_tk},
                .type_tk{type_tk},
                .brackets{},
            };

            param.brackets = read_brackets(tz, param);

            return param;
        }

      private:
        //
        // statics
        //

        // 'param', read up to its type, is written in the message
        [[nodiscard]] static auto read_brackets(tokenizer& tz,
                                                const syntax& param)
            -> std::optional<bracket_tokens> {

            const std::optional<token> open_bracket_tk{
                tz.accept_char_token('['),
            };

            if (not open_bracket_tk) {
                return std::nullopt;
            }

            const std::optional<token> close_bracket_tk{
                tz.accept_char_token(']'),
            };

            // e.g. the '4' of 'a i8[4]', each size gets a body of its own
            if (not close_bracket_tk) {
                std::string written{param.name_tk.text()};

                if (param.mut_tk) {
                    written += " mut";
                }

                if (param.type_tk) {
                    written += std::format(" {}", param.type_tk->text());
                }

                throw compile_error{
                    tz, std::format("an array parameter takes arrays of any "
                                    "size, write '{}[]'",
                                    written)};
            }

            return bracket_tokens{
                .open_bracket_tk{*open_bracket_tk},
                .close_bracket_tk{*close_bracket_tk},
            };
        }
    };

    // the parameters of a signature up to its ')', e.g. 'a i32, b i32)'
    struct syntax_list {
        std::vector<syntax> params;
        // the ',' between the parameters
        std::vector<token> delimiter_tks;
        token close_paren_tk;

        // reported at the result, also in a generic definition that no
        // instance parses, e.g. the second 'a' of 'func f<T type>(a T) a'
        auto
        assert_result_not_named_like_param(const token& result_name_tk) const
            -> void {

            if (find(result_name_tk) == nullptr) {
                return;
            }

            throw compile_error{
                result_name_tk,
                std::format("result {} is also the name of a parameter, use "
                            "another name",
                            in_quotes(result_name_tk.text())),
            };
        }

        //
        // statics
        //

        // 'tz' is after the '('
        [[nodiscard]] static auto read(const parse_toc& tc, tokenizer& tz)
            -> syntax_list {

            syntax_list list{};

            std::optional<token> close_paren_tk{tz.accept_char_token(')')};

            while (not close_paren_tk) {
                if (not list.params.empty()) {
                    list.delimiter_tks.push_back(
                        read_delimiter(tz, list.params.back()));
                }

                const syntax param{syntax::read(tc, tz)};

                // where it is read, also in a generic definition that no
                // instance parses, e.g. the second 'a' of 'func f<T type>(a,
                // a T)'
                if (const syntax* const existing{list.find(param.name_tk)}) {
                    throw_already_defined(param.name_tk, "parameter",
                                          param.name_tk.text(),
                                          tc.where(existing->name_tk));
                }

                list.params.push_back(param);

                close_paren_tk = tz.accept_char_token(')');
            }

            list.close_paren_tk = *close_paren_tk;

            return list;
        }

      private:
        // the parameter named like 'name_tk', null when none is
        [[nodiscard]] auto find(const token& name_tk) const -> const syntax* {
            for (const syntax& param : params) {
                if (param.name_tk.text() == name_tk.text()) {
                    return &param;
                }
            }

            return nullptr;
        }

        //
        // statics
        //

        [[nodiscard]] static auto read_delimiter(tokenizer& tz,
                                                 const syntax& previous)
            -> token {

            const token delimiter_tk{
                tz.expect_char_token(
                    ',', std::format("expected ',' or ')' after parameter {}, "
                                     "a parameter is a name, then 'mut' or "
                                     "not, then its type, e.g. 'a mut i8[]'",
                                     in_quotes(previous.name_tk.text()))),
            };

            tz.assert_no_trailing_delimiter(delimiter_tk, ')', "parameters");

            return delimiter_tk;
        }
    };

  private:
    syntax syntax_;

  public:
    stmt_def_func_param(const parse_toc& tc, const syntax& tokens)
        : statement{tokens.name_tk}, syntax_{tokens} {

        set_type(tc.get_type_or_default(syntax_.type_tk));
    }

    // the implicit 'self' ('stmt_def_func::add_self_param'), 'mut_tk' that of
    // the head, e.g. 'func mut point.move(dx)'
    stmt_def_func_param(const token& tk, const type& tp,
                        const std::optional<token>& mut_tk)
        : statement{tk}, syntax_{
                             .name_tk{tk},
                             .mut_tk{mut_tk},
                             .type_tk{},
                             .brackets{},
                         } {

        set_type(tp);
    }

    //
    // overridden methods
    //

    auto source_to(std::ostream& os) const -> void override {
        statement::source_to(os);
        token::source_to(os, syntax_.mut_tk);
        token::source_to(os, syntax_.type_tk);

        if (syntax_.brackets) {
            syntax_.brackets->open_bracket_tk.source_to(os);
            syntax_.brackets->close_bracket_tk.source_to(os);
        }
    }

    //
    // class methods
    //

    [[nodiscard]] auto is_array() const -> bool { return syntax_.is_array(); }

    // not declared 'mut', so the body cannot write it and two read-only
    // arguments may share storage
    [[nodiscard]] auto is_read_only() const -> bool {
        return not syntax_.mut_tk;
    }

    // an argument may be a constant or a converted value, a variable is
    // passed as a place too: read-only, built-in and not an array
    [[nodiscard]] auto is_value() const -> bool {
        return is_read_only() and not is_array() and get_type().is_builtin();
    }

    [[nodiscard]] auto name() const -> std::string_view { return tok().text(); }
};
