#pragma once

#include <cstddef>
#include <format>
#include <memory>
#include <optional>
#include <ostream>
#include <string>
#include <utility>
#include <vector>

#include "assembler.hpp"
#include "compile_error.hpp"
#include "ident_info.hpp"
#include "machine.hpp"
#include "parse_statement.hpp"
#include "source_files.hpp"
#include "statement.hpp"
#include "stmt_def_dat.hpp"
#include "stmt_def_func.hpp"
#include "stmt_include.hpp"
#include "toc.hpp"
#include "token.hpp"
#include "tokenizer.hpp"

//
// the compile of a program, the types below in reading order:
//
//   'report_entry', 'report_section', 'report_renderer'
//                            the report after the code
//   'program'                parses the source, compiles the globals,
//                            'main', the noinline bodies it reaches, checks
//                            every function but 'main' without its calls
//                            ('check_body') and the noinline bodies that
//                            only the checks ask for, writes the output
//

// a line of a report section, e.g. 'removed unreachable jumps: 0', without a
// value only the name is written
struct report_entry {
    std::string name;
    std::string value;
};

// lines of the report after the code: an optional title, the entries aligned
// and a separator after a titled section
struct report_section {
    std::string title;
    std::vector<report_entry> entries;

    // written as comments, nothing for a section without entries
    auto write_to(machine& x) const -> void {
        if (entries.empty()) {
            return;
        }

        if (not title.empty()) {
            x.comment({token{}, 0}, "{:>28}:", title);

            // note: 28 is the length of the longest name, 'removed same target
            //       branches', the entries below align with it
        }

        for (const report_entry& entry : entries) {
            if (entry.value.empty()) {
                x.comment({token{}, 0}, "{:>28}", entry.name);
                continue;
            }

            x.comment({token{}, 0}, "{:>28}: {}", entry.name, entry.value);
        }

        if (not title.empty()) {
            x.comment({token{}, 0}, "");
        }
    }
};

// the statistics after the code, then the register report when asked for, as
// comment lines
class report_renderer final {
  public:
    //
    // statics
    //

    static auto write(compile_toc& tc) -> void {
        machine& x{tc.machine()};

        const machine::output_statistics stats{x.statistics()};

        x.separate_report();

        noinline_report(stats).write_to(x);
        generics_report(tc).write_to(x);
        optimization_report(stats).write_to(x);

        usage_report(stats, tc).write_to(x);

        const std::vector<std::string> register_lines{x.register_peak_report()};

        // set apart from the reports above
        if (not register_lines.empty()) {
            x.comment({token{}, 0}, "");
        }

        for (const std::string& line : register_lines) {
            x.comment({token{}, 0}, "{}", line);
        }
    }

  private:
    //
    // statics
    //

    [[nodiscard]] static auto generics_report(const compile_toc& tc)
        -> report_section {

        report_section section{
            .title{"uninstantiated generics"},
            .entries{},
        };

        for (const std::string& name : tc.uninstantiated_generic_funcs()) {
            section.entries.push_back({
                .name{name},
                .value{},
            });
        }

        return section;
    }

    // the calls are the call instructions of the code; 'no reuse' when there
    // are no more calls than bodies, each body serves one call, so inlining
    // the function would not repeat its code
    [[nodiscard]] static auto
    noinline_report(const machine::output_statistics& stats) -> report_section {

        report_section section{
            .title{"noinline functions"},
            .entries{},
        };

        for (const assembler::function_summary& f : stats.noinline_functions) {
            section.entries.push_back({
                .name{f.function},
                .value{
                    std::format("{} {}, {}, {}{}", f.body_count,
                                f.body_count == 1 ? "body" : "bodies",
                                counted(f.call_count, "call"),
                                counted(f.instruction_count, "instruction"),
                                f.call_count <= f.body_count ? ", no reuse"
                                                             : ""),
                },
            });
        }

        return section;
    }

    [[nodiscard]] static auto
    optimization_report(const machine::output_statistics& stats)
        -> report_section {

        const assembler::optimization_counts& counts{stats.optimizations};

        return {
            .title{},
            .entries{
                {
                    .name{"removed jumps to next code"},
                    .value{std::format("{}", counts.jumps_to_next)},
                },
                {
                    .name{"removed unreachable jumps"},
                    .value{std::format("{}", counts.unreachable_jumps)},
                },
                {
                    .name{"removed same target branches"},
                    .value{std::format("{}", counts.same_target_branches)},
                },
                {
                    .name{"inverted branches over jumps"},
                    .value{std::format("{}", counts.inverted_branches)},
                },
                {
                    .name{"removed reloads after stores"},
                    .value{std::format("{}", counts.removed_reloads)},
                },
                {
                    .name{"removed register copies"},
                    .value{std::format("{}", counts.removed_copies)},
                },
                {
                    .name{"removed tests after setcc"},
                    .value{std::format("{}", counts.removed_retests)},
                },
            },
        };
    }

    [[nodiscard]] static auto
    usage_report(const machine::output_statistics& stats, const compile_toc& tc)
        -> report_section {

        const data_table& data{tc.data()};
        const storage_layout& layout{tc.layout()};

        return {
            .title{},
            .entries{
                {
                    .name{"max scratch registers in use"},
                    .value{std::format("{}", stats.max_scratch_registers)},
                },
                {
                    .name{"max scopes in use"},
                    .value{std::format("{}", tc.max_scope_count())},
                },
                {
                    .name{"dat size"},
                    .value{std::format("{} B", data.total_size_bytes())},
                },
                {
                    .name{"dat var padding"},
                    .value{std::format("{} B", data.dat_var_padding_bytes())},
                },
                {
                    .name{"max body vars size"},
                    .value{
                        std::format("{} B", layout.max_body_vars_size_bytes()),
                    },
                },
                {
                    .name{"instructions"},
                    .value{std::format("{}", stats.instruction_count)},
                },
            },
        };
    }
};

// the whole program: the constructor parses the main file and the files it
// includes into 'parsed_files_' through a 'parse_toc', an included file before
// the file that includes it; 'build' compiles from the parsed statements
// through a 'compile_toc', the globals then 'main', see README 1.2
class program final {
    // the statements of one file: its includes, then its definitions
    struct parsed_file {
        size_t file_ix{};
        std::vector<std::unique_ptr<statement>> statements;
        // the end of the file; its whitespace is the whole text of a file
        // without a token, e.g. one of comments only, else empty: the last
        // token holds what follows it ('tokenizer::next_trailing_whitespace')
        token end_tk;
    };

    // a file whose includes are being parsed, see 'parsed_files'
    struct open_file {
        tokenizer tz;
        parsed_file parsed;
    };

    std::vector<parsed_file> parsed_files_;
    // the names and the storage of the program, see 'toc_tables'
    toc_tables tables_;
    // the function the program starts at; never null after the constructor
    const stmt_def_func* main_{};

  public:
    // the main file is the first of 'files', the included ones are added
    program(machine& backend, source_files& files, const size_t vars_size_bytes)
        : tables_{backend, files, vars_size_bytes} {

        parse_toc tc{tables_};

        // note: the scopes are in 'tables_', so the root of the parse is popped
        //       before 'build' pushes the root of the compile

        {
            const parse_toc::scope_entry root{tc, scope::block()};

            parsed_files_ = parsed_files(tc, files);
        }

        main_ = &parsed_main(tc);
    }

    // the output in its order: the code, the runtime it uses, the read-only
    // constants, the data and the variables, then the report
    auto build(std::ostream& os) -> void {
        compile_toc tc{tables_};

        machine& x{tc.machine()};

        x.start();
        compile_code(tc);
        x.emit_runtime();
        x.emit_read_only_constants(tc.data().constants());
        emit_data_section(tc);
        x.finish();
        report_renderer::write(tc);

        x.write_assembly(os);
    }

    // writes a file back from its statements and its end, equal to its text
    auto source_to(const size_t file_ix, std::ostream& os) const -> void {
        for (const parsed_file& parsed : parsed_files_) {
            if (parsed.file_ix != file_ix) {
                continue;
            }

            for (const std::unique_ptr<statement>& s : parsed.statements) {
                s->source_to(os);
            }

            parsed.end_tk.source_to(os);
        }
    }

  private:
    // the rules checked while compiling, e.g. a constant index in bounds,
    // hold in every function without its calls too, also where a call folds
    // the code away, so whether a program is accepted does not depend on its
    // calls; this includes the instances that an alias of a generic type
    // makes of its methods; 'main' takes nothing from a call and was
    // compiled whole
    auto check_function_bodies(compile_toc& tc) const -> void {
        for (const stmt_def_func* const f : tc.funcs().defs()) {
            // a noinline body without array lengths was checked as emitted
            if (f != main_ and not tc.emitted_bodies().contains(*f, {})) {
                f->check_body(tc);
            }
        }
    }

    // in the root scope: the globals, 'main' and the noinline bodies, then
    // the checks that emit nothing
    auto compile_code(compile_toc& tc) -> void {
        const compile_toc::scope_entry root{tc, scope::block()};

        // a global 'var' or 'dat' is declared again with its storage, a 'let'
        // that folds with its value, a type writes its layout comment, a
        // function emits nothing here; the initializer of a global 'var' is
        // emitted here, an included file before the file that includes it, so
        // it runs before 'main'
        for (const parsed_file& parsed : parsed_files_) {
            for (const std::unique_ptr<statement>& s : parsed.statements) {
                s->compile(tc, destination{});
            }
        }

        main_->compile_main(tc);
        emit_noinline_bodies(tc);
        check_function_bodies(tc);
        check_noinline_bodies(tc);
    }

    //
    // statics
    //

    // a noinline body that was not emitted, asked for only by skipped code
    // or by 'check_function_bodies', is checked with its array lengths, as
    // an inlined call there is
    static auto check_noinline_bodies(compile_toc& tc) -> void {

        // note: the calls in a body can request more bodies, so the count
        //       is read on every pass

        for (size_t i{}; i < tc.checked_bodies().count(); ++i) {
            const noinline_body body{tc.checked_bodies().at(i)};

            if (tc.emitted_bodies().contains(*body.func, body.array_lengths)) {
                continue;
            }

            body.func->check_noinline_body(tc, body);
        }
    }

    // the dats at the offsets the data table gave them, then the storage of
    // the variables
    static auto emit_data_section(compile_toc& tc) -> void {
        machine& x{tc.machine()};

        x.begin_data();

        for (const placed_dat& dat : tc.data().dats()) {
            if (dat.padding_bytes != 0) {
                x.comment({token{}, 0}, "padding: {} B", dat.padding_bytes);
                x.emit_zero_data(dat.padding_bytes);
            }

            dat.def->compile_data(tc);
        }

        x.reserve_variables(tc.layout().vars_capacity_bytes());
    }

    // each noinline function that the emitted code calls has one body per
    // array lengths, after 'main'; a function called only in skipped code or
    // not at all leaves no code
    static auto emit_noinline_bodies(compile_toc& tc) -> void {

        // note: the calls in a body can request more bodies, so the count
        //       is read on every pass

        for (size_t i{}; i < tc.emitted_bodies().count(); ++i) {
            const noinline_body body{tc.emitted_bodies().at(i)};

            body.func->emit_noinline_body(tc, body);
        }
    }

    [[nodiscard]] static auto opened_file(const source_files& files,
                                          const size_t file_ix) -> open_file {

        return {
            .tz{file_ix, files.text(file_ix)},
            .parsed{
                .file_ix{file_ix},
                .statements{},
                .end_tk{},
            },
        };
    }

    // the definitions after the includes, from 'tk', then the end of the file
    static auto parse_definitions(parse_toc& tc, open_file& file, token tk)
        -> void {

        while (not tk.is_none()) {
            // a name is seen only after its definition, see
            // 'definition_order'
            tc.begin_definition();

            file.parsed.statements.emplace_back(
                parse_definition(tc, file.tz, tk));

            tk = file.tz.next_token();
        }

        // a delimiter is not a token, only the end of the source ends the
        // definitions, e.g. a '{' is no definition
        if (const std::optional<std::string> delimiter{
                file.tz.quoted_delimiter_next(),
            }) {

            throw_expected_definition(file.tz.peek_token_position(),
                                      *delimiter);
        }

        file.parsed.end_tk = tk;
    }

    // the file loaded, none when it was loaded before, see
    // 'source_files::include'
    [[nodiscard]] static auto
    parse_include(source_files& files, open_file& file, const token& include_tk)
        -> std::optional<size_t> {

        std::unique_ptr<stmt_include> include{
            std::make_unique<stmt_include>(include_tk, file.tz),
        };

        const std::string file_name{include->file_name()};
        const token path_tk{include->path_token()};

        file.parsed.statements.emplace_back(std::move(include));

        try {
            return files.include(file.parsed.file_ix, file_name,
                                 source_span::at(path_tk));
        } catch (const unlocated_error& e) {
            throw compile_error{path_tk, e.what()};
        }
    }

    // the includes of a file come before its definitions, so an included
    // file is parsed before the definitions of the file that includes it:
    // the last open file reads on, an include of a new file opens it, a
    // file without more includes parses its definitions and is closed; the
    // files are a stack, not nested calls, so an include is no level of the
    // nesting limit ('parse_toc::parse_nesting_scope')
    [[nodiscard]] static auto parsed_files(parse_toc& tc, source_files& files)
        -> std::vector<parsed_file> {

        std::vector<parsed_file> closed_files;
        std::vector<open_file> open_files;
        open_files.push_back(opened_file(files, 0));

        while (not open_files.empty()) {
            open_file& file{open_files.back()};
            const token tk{file.tz.next_token()};

            if (not tk.is_text("include")) {
                parse_definitions(tc, file, tk);
                closed_files.push_back(std::move(file.parsed));
                open_files.pop_back();
                continue;
            }

            const std::optional<size_t> loaded_ix{
                parse_include(files, file, tk),
            };

            if (loaded_ix) {
                open_files.push_back(opened_file(files, *loaded_ix));
            }
        }

        return closed_files;
    }

    // the program starts at 'main', its signature is checked where it is
    // defined; no token names a missing one
    [[nodiscard]] static auto parsed_main(const parse_toc& tc)
        -> const stmt_def_func& {

        const function_table& table{tc.funcs()};

        if (not table.has(reserved_names::main)) {
            throw compile_error::file_level("function 'main' not found");
        }

        return *table.get(reserved_names::main).def;
    }
};
