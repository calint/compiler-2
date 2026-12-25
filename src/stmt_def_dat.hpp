#pragma once

#include <cstddef>
#include <format>
#include <optional>
#include <ostream>
#include <string>
#include <variant>

#include "compile_error.hpp"
#include "expr_any.hpp"
#include "expr_type.hpp"
#include "ident_info.hpp"
#include "statement.hpp"
#include "stmt_def_var.hpp"
#include "toc.hpp"
#include "token.hpp"
#include "tokenizer.hpp"
#include "type.hpp"

// e.g. 'dat x = i32(0)': the initializer is parsed like the one of a 'var' and
// written by the same 'write_plan', made at the parse with each value folded, a
// value that is not constant is rejected; the plan is emitted as typed data
// lines such as 'dd 2, 3, 5, 7'; the data ends below the variables, so a 'dat'
// is addressed from their base like a global ('storage_layout::place_dat')
class stmt_def_dat final : public statement {
    // the name, the '=' and the type and size the initializer gives
    initializer_declaration declaration_;
    expr_any initializer_;
    // the steps lie one after the other, no byte of the dat is left out, a
    // 'value_write' is folded to a 'bytes_write'
    write_plan plan_;
    // past the start of the dats, given by the parse
    size_t offset_bytes_{};

  public:
    stmt_def_dat(parse_toc& tc, const token& src_loc_tk, tokenizer& tz)
        : statement{src_loc_tk}, declaration_{tc, tz, "dat"},
          initializer_{declaration_.parse_value(tc, tz)},
          plan_{plan_data(tc, declaration_.type_ref(), initializer_)} {

        set_type(declaration_.type_ref());

        // placed and named at the parse, so the variables start at a fixed
        // point after every dat ('data_table::vars_start_bytes'), see
        // README 6.6
        offset_bytes_ = tc.add_dat(*this, declaration_.declared_var());
    }

    // 'data_table' keeps the address of the definition
    stmt_def_dat(const stmt_def_dat&) = delete;
    stmt_def_dat(stmt_def_dat&&) = delete;
    auto operator=(const stmt_def_dat&) -> stmt_def_dat& = delete;
    auto operator=(stmt_def_dat&&) -> stmt_def_dat& = delete;

    ~stmt_def_dat() override = default;

    //
    // overridden methods
    //

    auto source_to(std::ostream& os) const -> void override {
        statement::source_to(os);
        declaration_.name_tk().source_to(os);
        declaration_.equals_tk().source_to(os);
        initializer_.source_to(os);
    }

    auto compile(compile_toc& tc, [[maybe_unused]] const destination& dst) const
        -> void override {

        comment_source(tc);

        tc.add_dat(declaration_.declared_var(), offset_bytes_);

        // note: the compile of a 'var' checks the elements of a condition
        //       after the one that decides it, so does this

        initializer_.check_folded_conditions(tc);
    }

    //
    // class methods
    //

    // the initial values, in the data section after the code; 'compile' only
    // declares the name
    auto compile_data(compile_toc& tc) const -> void {
        const token& name_tk{declaration_.name_tk()};
        const array_shape shape{declaration_.declared_var().shape};

        const std::string size_text{
            shape.is_array() ? std::format("[{}]", shape.element_count()) : "",
        };

        machine& x{tc.machine()};

        x.comment({name_tk, 0}, "{}: {}{}", name_tk.text(), get_type().name(),
                  size_text);

        for (const write_step& step : plan_) {
            compile_data_step(x, step, step.at.type_in(get_type()));
        }
    }

  private:
    //
    // statics
    //

    // 'part_type' is the type of the part, of an array that of its elements
    static auto compile_data_step(machine& x, const write_step& step,
                                  const type& part_type) -> void {

        if (const write_comment* const comment{
                std::get_if<write_comment>(&step.action),
            }) {

            x.comment({comment->src_loc_tk, 0}, comment->text);
            return;
        }

        if (const zero_fill* const zero{std::get_if<zero_fill>(&step.action)}) {
            x.comment({zero->src_loc_tk, 0}, zero->comment);
            x.emit_zero_data(zero->size_bytes);
            return;
        }

        // note: 'plan_data' folded every 'value_write'
        const bytes_write& data{std::get<bytes_write>(step.action)};

        x.comment({data.src_loc_tk, 0}, part_type.name());

        // a string is emitted as it is written
        if (data.src_loc_tk.is_string()) {
            x.emit_string_data(data.bytes);
            return;
        }

        x.emit_data_array(part_type.size_bytes(),
                          constants_of(data.bytes, part_type));
    }

    // the steps that write 'value' at the type 'tp', the element type of an
    // array, each value folded
    [[nodiscard]] static auto plan_data(const toc& tc, const type& tp,
                                        const expr_any& value) -> write_plan {

        write_plan plan;
        value.plan_writes(tc, part_location{}, value.array_count(), plan);

        for (write_step& step : plan) {
            const value_write* const write{
                std::get_if<value_write>(&step.action),
            };

            if (write == nullptr) {
                continue;
            }

            const statement& item{*write->item};
            const type& part_type{step.at.type_in(tp)};

            const std::optional<folded_value> folded{
                item.fold_checked(tc, tc.use_at(part_type)),
            };

            // e.g. 'dat p = q', a copy, which only the run time makes
            if (not folded) {
                throw_not_constant(item);
            }

            step.action = bytes_write{
                .src_loc_tk{item.tok()},
                .bytes{bytes_of(folded->value, part_type)},
            };
        }

        return plan;
    }

    [[noreturn]] static auto throw_not_constant(const statement& value)
        -> void {

        throw compile_error{
            value.tok(),
            std::format("{} is not a constant, a 'dat' holds constants",
                        in_quotes(trimmed_source(value)))};
    }
};
