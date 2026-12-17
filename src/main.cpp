// the driver: reads the options, makes the backend that '--target' names,
// compiles the program and writes the output, or prints the first error with
// its source line; it reads from 'main' at the end upwards: 'parse_options',
// 'compile_file', 'compile_to_stdout', which makes the 'program'; 'README N'
// in the comments of the sources is a section of 'etc/docs/README.md'
#include <algorithm>
#include <array>
#include <cassert>
#include <charconv>
#include <csignal>
#include <cstddef>
#include <cstdio>
#include <exception>
#include <filesystem>
#include <format>
#include <fstream>
#include <iostream>
#include <memory>
#include <optional>
#include <print>
#include <ranges>
#include <span>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

// note: the headers kept without a use here hold the definitions that close
//       the include cycles (README 7.7)

#include "compile_error.hpp"
#include "expr_type_impl.hpp" // IWYU pragma: keep
#include "machine.hpp"
#include "machine_rv32i.hpp"
#include "machine_rv32i_fpga.hpp"
#include "machine_rv32i_linux.hpp"
#include "machine_rv32i_qemu.hpp"
#include "machine_x86_64.hpp"
#include "parse_statement.hpp" // IWYU pragma: keep
#include "program.hpp"
#include "register_report.hpp" // IWYU pragma: keep
#include "source_files.hpp"
#include "stmt_identifier_impl.hpp" // IWYU pragma: keep

// the version '--version' prints; 'make.sh' defines 'BAZ_VERSION' from 'git
// describe', other builds do not
#ifdef BAZ_VERSION
constexpr std::string_view baz_version{BAZ_VERSION};
#else
constexpr std::string_view baz_version{"unknown"};
#endif

namespace {
// the sizes of '--vars', '--stack' and '--memory' are multiples of their
// alignment, the stack one is 'machine_rv32i::stack_alignment' and the memory
// one is what a 'lui' loads, so the stack top is one 'lui'
constexpr size_t default_vars_size_bytes{0x10000};
constexpr size_t vars_alignment{16};
constexpr size_t default_stack_size_bytes{0x10000};
constexpr size_t default_memory_size_bytes{0x800000};
constexpr size_t memory_alignment{size_t{1} << assembler_rv32i::lui_shift};
constexpr std::string_view default_sd_card_file_name{"sdcard.img"};
constexpr std::string_view default_src_file_name{"prog.baz"};

// a target of '--target': its name, the backend it makes, whether it writes
// a binary image beside the assembly and the options only some targets read,
// the others reject them
struct target_name {
    std::string_view text;
    std::unique_ptr<machine> (*make)(const source_files& files,
                                     const machine::target_options& options){};
    bool writes_image{};
    bool reads_stack{};
    bool reads_memory{};
    bool reads_sd_card{};
};

// the backend 'machine_t' of a target
template <class machine_t>
[[nodiscard]] auto make_machine(const source_files& files,
                                const machine::target_options& options)
    -> std::unique_ptr<machine> {

    return std::make_unique<machine_t>(files, options);
}

// the targets of '--target', in the order of the usage text
// todo: x86_64 writes no binary, see etc/todo.txt
constexpr std::array<target_name, 4> target_names{
    target_name{
        .text{"x86_64"},
        .make{&make_machine<machine_x86_64>},
        .writes_image{},
        .reads_stack{},
        .reads_memory{},
        .reads_sd_card{true},
    },
    target_name{
        .text{"rv32i"},
        .make{&make_machine<machine_rv32i_linux>},
        .writes_image{true},
        .reads_stack{},
        .reads_memory{},
        .reads_sd_card{true},
    },
    target_name{
        .text{"rv32i-qemu"},
        .make{&make_machine<machine_rv32i_qemu>},
        .writes_image{true},
        .reads_stack{true},
        .reads_memory{},
        .reads_sd_card{},
    },
    target_name{
        .text{"rv32i-fpga"},
        .make{&make_machine<machine_rv32i_fpga>},
        .writes_image{true},
        .reads_stack{true},
        .reads_memory{true},
        .reads_sd_card{},
    },
};

// a value of '--versions'
struct kept_version_name {
    machine::kept_version kind{};
    std::string_view text;
};

// the values of '--versions', in the order of the usage text
constexpr std::array<kept_version_name, 4> kept_version_names{
    kept_version_name{.kind{machine::kept_version::smaller}, .text{"smaller"}},
    kept_version_name{.kind{machine::kept_version::nested}, .text{"nested"}},
    kept_version_name{.kind{machine::kept_version::first}, .text{"first"}},
    kept_version_name{.kind{machine::kept_version::last}, .text{"last"}},
};

// what the compiler reports after the code, besides the usual statistics
struct report_options {
    bool registers{};
};

// a value of '--report' and the flag of 'report_options' it sets
struct report_name {
    std::string_view text;
    bool report_options::* member{};
};

// the names of '--report', in the order of the usage text
constexpr std::array<report_name, 1> report_names{
    report_name{.text{"registers"}, .member{&report_options::registers}},
};

// the command line as parsed, an empty option takes its default where it is
// read, e.g. in 'make_target_options'
struct options {
    // the default is 'default_src_file_name'
    std::optional<std::string_view> src_file_name;
    // a row of 'target_names'; never null
    const target_name* target{&target_names.front()};
    size_t vars_size_bytes{default_vars_size_bytes};
    // the options only some targets read are empty until given
    std::optional<size_t> stack_size_bytes;
    std::optional<size_t> memory_size_bytes;
    check_options checks{};
    bool optimize_jumps{true};
    bool reproduce_source{};
    report_options reports{};
    machine::kept_version kept_version{machine::kept_version::smaller};
    // the default depends on the source and target
    std::optional<std::string_view> binary_file_name;
    // read and written by the sector functions on x86_64 and rv32i
    std::optional<std::string_view> sd_card_file_name;
    // '--help' or '--version' stops the parse, the text is written instead
    // of compiling
    bool shows_help{};
    bool shows_version{};
};

// an option of the command line, e.g. '--nopt'; one that 'takes_value' is
// given as '--name=value', e.g. '--vars=0x40000', a flag without '='
struct command_option {
    std::string_view name;
    bool takes_value{};
    void (*apply)(std::string_view value, options& opts){};
};

// the text of '--help', which the readme usage section pastes; the format
// arguments are listed in 'help_text'
constexpr std::string_view usage_format{
    R"(usage: {0} [options] [file]
compiles file (default: {9}) to assembly on stdout, rv32i targets also
write a binary image; exits with 0 when compiled, 1 on any error

options:
  --target=MACHINE    x86_64 (default): linux, nasm
                      rv32i: linux, llvm assembler, qemu user mode
                      rv32i-qemu: bare-metal image for the qemu virt machine,
                        fails when code, data, variables and stack exceed its
                        126 MiB
                      rv32i-fpga: bare-metal image for the fpga soft core,
                        stack grows down from the end of the memory (see
                        --memory), fails when code, data, variables and stack
                        do not fit
  --vars=SIZE         variable storage in bytes, decimal or 0x hex, must be a
                      nonzero multiple of {1} below the address space of the
                      target (default: {2})
  --stack=SIZE        rv32i-qemu and rv32i-fpga stack in bytes, decimal or 0x
                      hex, must be a multiple of {3}, at least {7} and at
                      most the memory of the target (default: {4})
  --memory=SIZE       rv32i-fpga memory in bytes, decimal or 0x hex, must be a
                      nonzero multiple of {5} at most {10}, below the
                      device addresses (default: {6}), the emulator is built
                      for the default
  --checks=LIST       comma separated checks, replaces earlier --checks
  --report=LIST       comma separated reports after the code, replaces earlier
                      --report
  --bin=FILE          rv32i targets binary image (default: file without
                      extension followed by -MACHINE.bin)
  --sdcard=FILE       x86_64 and rv32i sd card image that 'sector_read' and
                      'sector_write' open at run time, relative to the working
                      directory of the program, it must exist, be writable
                      and hold the sector (default: {8})
  --nopt              no jump optimizations
  --versions=KEPT     of two versions of the same code keep the smaller,
                      nested choices taking the first ('smaller', default),
                      the smaller also of nested choices ('nested', compile
                      time doubles per level), or for testing 'first' or
                      'last' ('last' also of nested choices, compile time
                      doubles per level)
  --reproduce-source  check that the source written back from the parse
                      matches the input, else write it to diff.baz
  --version           the version of the compiler
  --help, -h          this help

reports:
  registers  how the scratch registers are used: at the busiest point what
             each call frame holds and what a noinline frame would save, over
             the whole program the most one call of each callee holds and the
             most a call of each noinline function saves

checks:
  upper    runtime upper array bounds only, a negative index passes
  lower    runtime lower array bounds, catches negative indexes
  line     report line number on failed bounds, division, shift, overlap or
           overflow check
  frame    runtime noinline function frame capacity
  division runtime division by zero and 'MIN / -1', also of '%'; a constant
           'MIN / -1' is rejected at compile time
  shift    runtime shift count below zero or not below the width of the type
  overlap  runtime 'array_copy' whose destination starts inside the source
  stack    runtime stack capacity at noinline calls on rv32i-qemu and
           rv32i-fpga, the other targets have an operating system that stops
           a program that overflows the stack
  overflow runtime signed overflow of '+', '-', '*' and unary '-', a constant
           expression that overflows is rejected at compile time
  noub     all checks against undefined behavior: upper, lower, frame,
           division, shift, overlap, stack and overflow; a program accepted
           with 'noub' has no undefined behavior, by default none is on;
           arguments, a result and globals that may share storage are
           rejected at compile time always
  -NAME    turns a check off after the others are applied, e.g.
           noub,-division, +NAME is NAME

examples:
  {0} prog.baz > prog.s
  {0} --vars=0x40000 --checks=upper prog.baz > prog.s
  {0} --checks=upper,lower,line,frame prog.baz > prog.s
  {0} --target=rv32i-qemu --stack=0x20000 prog.baz > prog.s
  {0} --target=rv32i-fpga --checks=upper,lower prog.baz > prog.s
  {0} --target=rv32i-fpga --memory=0x100000 prog.baz > prog.s
  {0} --target=rv32i-qemu --bin=image.bin prog.baz > prog.s
)"};

[[nodiscard]] auto help_text(const char* const program_name) -> std::string {
    return std::format(
        usage_format, program_name, vars_alignment, default_vars_size_bytes,
        machine_rv32i::stack_alignment(), default_stack_size_bytes,
        memory_alignment, default_memory_size_bytes,
        machine_rv32i::leaf_stack_bytes(), default_sd_card_file_name,
        default_src_file_name, machine_rv32i_fpga::max_memory_size_bytes());
}

// the 'text' of each row of a table joined by ', ', e.g. 'upper, lower, line'
// note: by value, a filtered view is not iterated through a const reference
template <std::ranges::input_range Names>
[[nodiscard]] auto joined_texts(Names names) -> std::string {
    std::string texts;

    for (const auto& name : names) {
        if (not texts.empty()) {
            texts += ", ";
        }

        texts += name.text;
    }

    return texts;
}

// the row of 'rows' whose 'text' is 'value'; the message of an unknown one
// names 'option' and lists the rows as the supported 'kind'
template <class Row, size_t row_count>
[[nodiscard]] auto named_row(const std::array<Row, row_count>& rows,
                             const std::string_view value,
                             const std::string_view option,
                             const std::string_view kind) -> const Row& {

    const auto found{std::ranges::find(rows, value, &Row::text)};

    if (found == rows.end()) {
        throw option_error{
            std::format("invalid {}: {}, supported {} are: {}", option,
                        in_quotes(value), kind, joined_texts(rows)),
        };
    }

    return *found;
}

// an option that only some targets read, e.g. '--stack' and 'reads_stack'
struct target_specific_option {
    std::string_view name;
    bool target_name::* reads{};
    bool given{};
};

// an option that the chosen target does not read is an error, e.g. '--stack'
// with 'x86_64'
auto check_target_reads(const options& opts) -> void {
    const std::array<target_specific_option, 4> specific_options{
        target_specific_option{
            .name{"--stack"},
            .reads{&target_name::reads_stack},
            .given{opts.stack_size_bytes.has_value()},
        },
        target_specific_option{
            .name{"--memory"},
            .reads{&target_name::reads_memory},
            .given{opts.memory_size_bytes.has_value()},
        },
        target_specific_option{
            .name{"--sdcard"},
            .reads{&target_name::reads_sd_card},
            .given{opts.sd_card_file_name.has_value()},
        },
        target_specific_option{
            .name{"--bin"},
            .reads{&target_name::writes_image},
            .given{opts.binary_file_name.has_value()},
        },
    };

    const target_name& chosen{*opts.target};

    for (const target_specific_option& option : specific_options) {
        if (not option.given or chosen.*option.reads) {
            continue;
        }

        const auto reads{
            [&option](const target_name& name) -> bool {
                return name.*option.reads;
            },
        };

        const std::string readers{
            joined_texts(target_names | std::views::filter(reads)),
        };

        throw option_error{
            std::format("invalid {}: target {} does not use it, the targets "
                        "that do are: {}",
                        option.name, in_quotes(chosen.text), readers)};
    }
}

// the backend checks the stack against the memory without knowing which was
// given, a default stack that does not fit is the memory's error
// note: after 'check_target_reads', so a given memory is that of 'rv32i-fpga'
auto check_default_stack_fits(const options& opts) -> void {
    if (not opts.memory_size_bytes or opts.stack_size_bytes or
        *opts.memory_size_bytes >= default_stack_size_bytes) {

        return;
    }

    throw option_error{
        std::format("invalid --memory: {} B is smaller than the default stack "
                    "of {} B, give a smaller --stack",
                    *opts.memory_size_bytes, default_stack_size_bytes)};
}

// decimal or 0x hexadecimal, a nonzero multiple of 'alignment'; 'option' is
// named in the error messages
[[nodiscard]] auto parse_size_bytes(const std::string_view text,
                                    const std::string_view option,
                                    const size_t alignment) -> size_t {

    constexpr int decimal_base{10};
    constexpr int hex_base{16};

    std::string_view digits{text};
    int base{decimal_base};

    if (digits.starts_with("0x") or digits.starts_with("0X")) {
        base = hex_base;
        digits.remove_prefix(std::string_view{"0x"}.size());
    }

    size_t parsed_size_bytes{};
    const char* const digits_end{std::to_address(digits.end())};

    const std::from_chars_result parsed{
        std::from_chars(std::to_address(digits.begin()), digits_end,
                        parsed_size_bytes, base),
    };

    if (parsed.ec == std::errc::result_out_of_range) {
        throw option_error{std::format("invalid {}: {} is out of range", option,
                                       in_quotes(text))};
    }

    if (parsed.ec != std::errc{} or parsed.ptr != digits_end) {
        throw option_error{std::format("invalid {}: {} is not a number", option,
                                       in_quotes(text))};
    }

    if (parsed_size_bytes == 0) {
        throw option_error{
            std::format("invalid {}: {} is zero", option, in_quotes(text))};
    }

    if (parsed_size_bytes % alignment != 0) {
        throw option_error{std::format("invalid {}: {} is not a multiple of {}",
                                       option, in_quotes(text), alignment)};
    }

    return parsed_size_bytes;
}

// an empty name is an error, its message names 'option'
[[nodiscard]] auto parse_file_name(const std::string_view text,
                                   const std::string_view option)
    -> std::string_view {

    if (text.empty()) {
        throw option_error{std::format("invalid {}: empty file name", option)};
    }

    return text;
}

// each '--report' replaces the earlier ones, empty parts are ignored like
// those of '--checks', so '--report=' turns the reports off
[[nodiscard]] auto parse_reports(const std::string_view reports)
    -> report_options {

    report_options parsed{};

    for (const auto part : reports | std::views::split(',')) {
        const std::string_view report{part};

        if (report.empty()) {
            continue;
        }

        const report_name& row{
            named_row(report_names, report, "--report", "reports"),
        };

        parsed.*row.member = true;
    }

    return parsed;
}

// one named check, 'is_ub' tells that 'noub' includes it
struct check_name {
    std::string_view text;
    bool check_options::* member{};
    bool is_ub{};
};

// the values of '--checks' but 'noub', in the order of the usage text
constexpr std::array<check_name, 9> check_names{
    {
        {.text{"upper"}, .member{&check_options::bounds_upper}, .is_ub{true}},
        {.text{"lower"}, .member{&check_options::bounds_lower}, .is_ub{true}},
        {.text{"line"}, .member{&check_options::reports_line}, .is_ub{false}},
        {.text{"frame"}, .member{&check_options::frame}, .is_ub{true}},
        {.text{"division"}, .member{&check_options::division}, .is_ub{true}},
        {.text{"shift"}, .member{&check_options::shift}, .is_ub{true}},
        {.text{"overlap"}, .member{&check_options::overlap}, .is_ub{true}},
        {.text{"stack"}, .member{&check_options::stack}, .is_ub{true}},
        {.text{"overflow"}, .member{&check_options::overflow}, .is_ub{true}},
    },
};

// the help lists every check as a line of its own, and its 'noub' entry
// names every check that 'noub' turns on, so the text follows the table
static_assert([] -> bool {
    const std::string_view checks{
        usage_format.substr(usage_format.find("\nchecks:\n")),
    };

    const std::string_view noub{
        checks.substr(checks.find("\n  noub "),
                      checks.find("\n  -NAME") - checks.find("\n  noub ")),
    };

    return std::ranges::all_of(
        check_names, [&](const check_name& name) -> bool {
            const std::string line_start{
                std::string{"\n  "} + std::string{name.text} + " ",
            };

            return checks.contains(line_start) and
                   (not name.is_ub or noub.contains(name.text));
        });
}());

// the checks 'name' turns on, e.g. every no-UB check for 'noub';
// 'written' is the option as given, for the error
[[nodiscard]] auto checks_named(const std::string_view name,
                                const std::string_view written)
    -> std::vector<bool check_options::*> {

    if (name == "noub") {
        std::vector<bool check_options::*> members;

        for (const check_name& check : check_names) {
            if (check.is_ub) {
                members.push_back(check.member);
            }
        }

        return members;
    }

    const auto* const found{
        std::ranges::find(check_names, name, &check_name::text),
    };

    if (found == check_names.end()) {
        throw option_error{
            std::format("invalid --checks: {}, supported checks are: {}, "
                        "noub, each with a '+' or '-' prefix",
                        in_quotes(written), joined_texts(check_names))};
    }

    return {found->member};
}

// each '--checks' replaces the earlier ones, empty parts are ignored, 'name'
// and '+name' enable a check, '-name' disables it after all enables, so the
// order in the list does not matter
[[nodiscard]] auto parse_checks(const std::string_view checks)
    -> check_options {

    check_options parsed{};
    std::vector<bool check_options::*> enabled;
    std::vector<bool check_options::*> disabled;

    for (const auto part : checks | std::views::split(',')) {
        std::string_view name{part};

        if (name.empty()) {
            continue;
        }

        const std::string_view written{name};
        const bool is_disable{name.starts_with('-')};

        if (is_disable or name.starts_with('+')) {
            name.remove_prefix(1);
            // note: 1 because the sign is not part of the name
        }

        // e.g. '-noub' disables every check that 'noub' enables
        const std::vector<bool check_options::*> members{
            checks_named(name, written),
        };

        if (is_disable) {
            disabled.append_range(members);
        } else {
            enabled.append_range(members);
        }
    }

    for (bool check_options::* const member : enabled) {
        parsed.*member = true;
    }

    for (bool check_options::* const member : disabled) {
        parsed.*member = false;
    }

    return parsed;
}

// the appliers of the options store the value in 'opts', a flag has none
auto apply_vars(const std::string_view value, options& opts) -> void {
    opts.vars_size_bytes = parse_size_bytes(value, "--vars", vars_alignment);
}

auto apply_stack(const std::string_view value, options& opts) -> void {
    opts.stack_size_bytes =
        parse_size_bytes(value, "--stack", machine_rv32i::stack_alignment());
}

auto apply_memory(const std::string_view value, options& opts) -> void {
    opts.memory_size_bytes =
        parse_size_bytes(value, "--memory", memory_alignment);
}

auto apply_target(const std::string_view value, options& opts) -> void {
    opts.target = &named_row(target_names, value, "--target", "targets");
}

auto apply_checks(const std::string_view value, options& opts) -> void {
    opts.checks = parse_checks(value);
}

auto apply_report(const std::string_view value, options& opts) -> void {
    opts.reports = parse_reports(value);
}

auto apply_bin(const std::string_view value, options& opts) -> void {
    opts.binary_file_name = parse_file_name(value, "--bin");
}

auto apply_sdcard(const std::string_view value, options& opts) -> void {
    opts.sd_card_file_name = parse_file_name(value, "--sdcard");
}

auto apply_versions(const std::string_view value, options& opts) -> void {
    const kept_version_name& row{
        named_row(kept_version_names, value, "--versions", "values"),
    };

    opts.kept_version = row.kind;
}

auto apply_nopt([[maybe_unused]] const std::string_view value, options& opts)
    -> void {

    assert(value.empty());

    opts.optimize_jumps = false;
}

auto apply_reproduce_source([[maybe_unused]] const std::string_view value,
                            options& opts) -> void {

    assert(value.empty());

    opts.reproduce_source = true;
}

auto apply_help([[maybe_unused]] const std::string_view value, options& opts)
    -> void {

    assert(value.empty());

    opts.shows_help = true;
}

auto apply_version([[maybe_unused]] const std::string_view value, options& opts)
    -> void {

    assert(value.empty());

    opts.shows_version = true;
}

// one argument of the command line: an option or the source file
auto parse_option(const std::string_view arg, options& opts) -> void {
    constexpr std::array<command_option, 14> command_options{
        {
            {.name{"--vars"}, .takes_value{true}, .apply{apply_vars}},
            {.name{"--stack"}, .takes_value{true}, .apply{apply_stack}},
            {.name{"--memory"}, .takes_value{true}, .apply{apply_memory}},
            {.name{"--target"}, .takes_value{true}, .apply{apply_target}},
            {.name{"--checks"}, .takes_value{true}, .apply{apply_checks}},
            {.name{"--report"}, .takes_value{true}, .apply{apply_report}},
            {.name{"--bin"}, .takes_value{true}, .apply{apply_bin}},
            {.name{"--sdcard"}, .takes_value{true}, .apply{apply_sdcard}},
            {.name{"--versions"}, .takes_value{true}, .apply{apply_versions}},
            {.name{"--nopt"}, .takes_value{false}, .apply{apply_nopt}},
            {
                .name{"--reproduce-source"},
                .takes_value{false},
                .apply{apply_reproduce_source},
            },
            {.name{"--version"}, .takes_value{false}, .apply{apply_version}},
            {.name{"--help"}, .takes_value{false}, .apply{apply_help}},
            {.name{"-h"}, .takes_value{false}, .apply{apply_help}},
        },
    };

    // e.g. '--vars' and '0x40000' of '--vars=0x40000'
    const size_t equals{arg.find('=')};
    const bool has_value{equals != std::string_view::npos};
    const std::string_view name{arg.substr(0, equals)};

    const command_option* const option{
        std::ranges::find(command_options, name, &command_option::name),
    };

    if (option == command_options.end() and arg.starts_with('-')) {
        throw option_error{std::format("unknown option: {}", in_quotes(arg))};
    }

    if (option == command_options.end() and opts.src_file_name) {
        throw option_error{std::format("more than one source file: {} and {}",
                                       in_quotes(*opts.src_file_name),
                                       in_quotes(arg))};
    }

    if (option == command_options.end()) {
        opts.src_file_name = arg;
        return;
    }

    // e.g. '--target rv32i'
    if (option->takes_value and not has_value) {
        throw option_error{std::format("option {} needs a value: '{}=...'",
                                       in_quotes(name), name)};
    }

    // e.g. '--nopt=1'
    if (not option->takes_value and has_value) {
        throw option_error{
            std::format("option {} takes no value", in_quotes(name))};
    }

    // note: empty for a flag
    const std::string_view value{has_value ? arg.substr(equals + 1) : ""};

    option->apply(value, opts);
}

// a user error without a place in the source, e.g. a file that cannot be read
auto print_unlocated_error(const std::string_view message) -> void {
    std::println(stderr, "error: {}", printable(message));
}

// every command line error ends with the same hint
auto print_option_error(const std::string_view message) -> void {
    print_unlocated_error(message);
    std::println(stderr, "use --help for usage information");
}

// whether what was written to 'std::cout' reached stdout, e.g. not a full disk
// note: the flush reports a write that stdio buffered, e.g. to a closed stdout
[[nodiscard]] auto is_stdout_written() -> bool {
    std::cout.flush();
    return static_cast<bool>(std::cout);
}

// writes 'text' to stdout; 0 when it reached it, else 1 after a message that
// names it 'what'
[[nodiscard]] auto exit_code_after_writing(const std::string_view text,
                                           const std::string_view what) -> int {

    std::cout << text;

    if (is_stdout_written()) {
        return 0;
    }

    print_unlocated_error(std::format("cannot write {} to stdout", what));

    return 1;
}

// the exit code when the program should stop instead of compiling
[[nodiscard]] auto parse_options(const std::span<const char*> args,
                                 options& opts) -> std::optional<int> {

    try {
        for (const char* const argument : args | std::views::drop(1)) {
            parse_option(argument, opts);

            // note: the options after it are not read

            if (opts.shows_help) {
                return exit_code_after_writing(help_text(args.at(0)),
                                               "the help");
            }

            if (opts.shows_version) {
                return exit_code_after_writing(
                    std::format("baz {}\n", baz_version), "the version");
            }
        }

        // note: after the loop because '--target' may follow the options
        check_target_reads(opts);
        check_default_stack_fits(opts);
    } catch (const option_error& e) {
        print_option_error(e.what());
        return 1;
    }

    return std::nullopt;
}

// a line of the source, 'begin' is the index of its first character
struct source_line {
    size_t begin{};
    std::string_view text;
};

// the line of the character at 'index' without its line end, the character can
// be the line end itself
[[nodiscard]] auto line_at(const std::string_view src, const size_t index)
    -> source_line {

    const size_t before_index{
        index == 0 ? std::string_view::npos : src.rfind('\n', index - 1),
    };

    const size_t begin{
        before_index == std::string_view::npos ? 0 : before_index + 1,
    };
    // note: +1 because the line starts after the line end

    const size_t end{std::min(src.find('\n', index), src.size())};

    return {
        .begin{begin},
        .text{src.substr(begin, end - begin)},
    };
}

// an error at the end of the source is shown after its last character that
// is not a space, a tab or a line end, e.g. after the last token or comment of
// an unclosed block
[[nodiscard]] auto located_in_text(const std::string_view src,
                                   const source_span& where) -> source_span {

    if (where.start_index != src.size()) {
        return where;
    }

    const size_t last{src.find_last_not_of(whitespace_chars)};

    // note: an error at the end follows a token of the file, so the file is
    //       not only whitespace

    assert(last != std::string_view::npos);

    const size_t end{last + 1};

    return {
        .file_ix{where.file_ix},
        .start_index{end},
        .end_index{end},
    };
}

// the line as 'printable' shows it, with its tabs so that the mark lines up
[[nodiscard]] auto printable_line(std::string_view line) -> std::string {
    std::string result;

    for (size_t tab{line.find('\t')}; tab != std::string_view::npos;
         tab = line.find('\t')) {

        result += printable(line.substr(0, tab));
        result += '\t';
        line.remove_prefix(tab + 1);
    }

    result += printable(line);

    return result;
}

// 'fill' under each character of 'text' as 'printable_line' shows it, a tab
// stays a tab so that what follows lines up
[[nodiscard]] auto aligned_fill(const std::string_view text, const char fill)
    -> std::string {

    std::string result;

    for (const char ch : printable_line(text)) {
        if (ch == '\t') {
            result += '\t';
        } else if (not token::is_utf8_continuation(ch)) {
            result += fill;
        }
    }

    return result;
}

// the source line of the error with a '^' under its first character and a '~'
// under the rest of the token, a position without a token has only the '^'
auto print_source_line(const std::string_view src, const size_t start_index,
                       const size_t end_index) -> void {

    assert(start_index <= src.size());

    const source_line located{line_at(src, start_index)};
    const size_t line_bgn{located.begin};
    std::string_view line{located.text};

    // a carriage return without a line feed after it is the lone one of the
    // error, 'assert_source_well_formed', and stays shown
    const bool has_line_feed{line_bgn + line.size() < src.size()};

    if (has_line_feed and line.ends_with('\r')) {
        line.remove_suffix(1);
        // note: 1 for the carriage return of a crlf line end
    }

    // note: an error at the end of the source is placed after its last
    //       character, 'located_in_text'

    assert(not line.empty());

    const std::string padding{
        aligned_fill(src.substr(line_bgn, start_index - line_bgn), ' '),
    };

    const size_t mark_end{std::min(end_index, line_bgn + line.size())};

    std::string mark{
        mark_end > start_index
            ? aligned_fill(src.substr(start_index, mark_end - start_index), '~')
            : "",
    };

    // a position without a token still has the caret
    if (mark.empty()) {
        mark = "^";
    } else {
        mark.front() = '^';
    }

    std::println(stderr, "{}\n{}{}", printable_line(line), padding, mark);
}

// 'text' after the location of 'where', then its source line
auto print_located(const source_files& files, const source_span& where,
                   const std::string_view text) -> void {

    const source_locations locations{files};
    const std::string_view src{files.text(where.file_ix)};
    const source_span shown{located_in_text(src, where)};

    std::println(stderr, "{}: {}", locations.for_error(shown), text);

    print_source_line(src, shown.start_index, shown.end_index);
}

// the calls and generic instances the error was found through,
// innermost first; the equal frames of each level of an inlined recursion
// print once with their count
auto print_call_frames(const source_files& files,
                       const std::span<const compile_error::call_frame> frames)
    -> void {

    for (const auto run :
         frames | std::views::chunk_by(&compile_error::call_frame::is_same)) {

        const compile_error::call_frame& frame{run.front()};
        const size_t count{std::ranges::size(run)};
        const source_span& where{frame.where};
        const std::string_view src{files.text(where.file_ix)};

        std::string text{frame.relation};

        // the source line shows a call or an alias that is the whole line,
        // read like the frame text: its spacing and comment do not count
        const std::string line{
            one_line_source::of(line_at(src, where.start_index).text),
        };

        if (frame.text != line) {
            text = std::format("{} {}", frame.relation,
                               in_quotes(printable(frame.text)));
        }

        if (count > 1) {
            text = std::format("{}, {} times", text, count);
        }

        print_located(files, where, text);
    }
}

// the includes that loaded the file 'file_ix', the last one in the main file
auto print_include_chain(const source_files& files, size_t file_ix) -> void {
    while (const std::optional<source_span>& at{files.included_at(file_ix)}) {
        print_located(files, *at, "included from");

        file_ix = at->file_ix;
    }
}

// an error without a place is a problem of the whole program, reported at the
// main file
auto print_source_error(const source_files& files,
                        const std::optional<source_span>& where,
                        const std::string_view message) -> void {

    // sets the error apart from the output before it, e.g. of 'run.sh'
    std::println(stderr);

    if (not where) {
        std::println(stderr, "{}: {}", printable(files.name(0)),
                     printable(message));

        return;
    }

    print_located(files, *where, printable(message));
}

// the message of the error at its source line, the calls and generic
// instances it was found through and what else is known about it
auto print_compiler_error(const source_files& files, const compile_error& error)
    -> void {

    print_source_error(files, error.where, error.message);

    print_call_frames(files, error.call_frames);

    // after the calls, so that a call frame does not read as an include
    if (error.where) {
        print_include_chain(files, error.where->file_ix);
    }

    if (not error.detail.empty()) {
        std::println(stderr, "\n{}", error.detail);
    }
}

// '--bin' or by default in the directory of the source so the image lands
// next to it
[[nodiscard]] auto
resolved_binary_file_name(const options& opts,
                          const std::string_view src_file_name) -> std::string {

    if (opts.binary_file_name) {
        return std::string{*opts.binary_file_name};
    }

    std::filesystem::path path{src_file_name};
    path.replace_extension();

    return std::format("{}-{}.bin", path.string(), opts.target->text);
}

// the options of the backend, each default filled in; the checks of the output
// files read the names from here
[[nodiscard]] auto make_target_options(const options& opts,
                                       const std::string_view src_file_name)
    -> machine::target_options {

    return {
        .optimize_jumps{opts.optimize_jumps},
        .kept{opts.kept_version},
        .register_report{opts.reports.registers},
        .sd_card_file_name{
            std::string{
                opts.sd_card_file_name.value_or(default_sd_card_file_name),
            },
        },
        .binary_file_name{resolved_binary_file_name(opts, src_file_name)},
        .stack_size_bytes{
            opts.stack_size_bytes.value_or(default_stack_size_bytes),
        },
        .memory_size_bytes{
            opts.memory_size_bytes.value_or(default_memory_size_bytes),
        },
        .checks{opts.checks},
    };
}

// the source written back from the parsed program equals the input, file by
// file; a difference is a defect of the compiler, the source written back of
// the first file that differs goes to 'diff.baz' to compare with the input
auto check_reproduced_source(const program& prg, const source_files& files)
    -> void {

    for (size_t file_ix{}; file_ix < files.count(); ++file_ix) {
        std::ostringstream reproduced_source;
        prg.source_to(file_ix, reproduced_source);

        if (files.text(file_ix) == reproduced_source.view()) {
            continue;
        }

        std::ofstream diff_file{"diff.baz"};
        diff_file << reproduced_source.view();

        throw std::logic_error{
            std::format("generated source differs, see 'diff {} diff.baz'",
                        files.name(file_ix))};
    }
}

// the same file, or the same path for a file that does not exist yet
[[nodiscard]] auto names_same_file(const std::string_view lhs,
                                   const std::string_view rhs) -> bool {

    std::error_code error;

    if (std::filesystem::equivalent(lhs, rhs, error)) {
        return true;
    }

    // note: the absolute path is empty when it cannot be resolved

    const std::filesystem::path lhs_path{
        std::filesystem::weakly_canonical(std::filesystem::absolute(lhs, error),
                                          error),
    };

    const std::filesystem::path rhs_path{
        std::filesystem::weakly_canonical(std::filesystem::absolute(rhs, error),
                                          error),
    };

    return not lhs_path.empty() and lhs_path == rhs_path;
}

// the files the compile and the program write replace none they read: the
// image no source file and not the sd card, the sd card no source file; the
// image is not the listing on stdout either
// note: after the parse, which read the includes into 'files'
auto check_output_files(const target_name& target, const source_files& files,
                        const machine::target_options& resolved) -> void {

    const std::string& binary{resolved.binary_file_name};
    const std::string& sd_card{resolved.sd_card_file_name};

    if (target.writes_image and files.contains(binary)) {
        throw option_error{std::format("the binary image {} is a source file",
                                       in_quotes(binary))};
    }

    // note: '/dev/stdout' names the file that stdout writes to, e.g. the one
    //       of '> prog.s'

    if (target.writes_image and names_same_file(binary, "/dev/stdout")) {
        throw option_error{
            std::format("the binary image {} is stdout", in_quotes(binary))};
    }

    if (target.writes_image and target.reads_sd_card and
        names_same_file(binary, sd_card)) {

        throw option_error{std::format(
            "the binary image {} is the sd card image", in_quotes(binary))};
    }

    if (target.reads_sd_card and files.contains(sd_card)) {
        throw option_error{std::format("the sd card image {} is a source file",
                                       in_quotes(sd_card))};
    }
}

// a listing cut short, e.g. by a full disk, removes the image written with it;
// an error before the output leaves an earlier image as it is
auto check_listing_written(const machine& backend) -> void {
    if (is_stdout_written()) {
        return;
    }

    backend.remove_image();

    throw unlocated_error{"cannot write the assembly to stdout"};
}

// the variables stay below what the target addresses, checked like the
// options of the backend before the source is read
auto check_vars_fit_target(const machine& backend, const size_t vars_size_bytes)
    -> void {

    if (vars_size_bytes < backend.address_space_bytes()) {
        return;
    }

    throw option_error{
        std::format("invalid --vars: {} B reaches the {} B that the target "
                    "addresses",
                    vars_size_bytes, backend.address_space_bytes())};
}

// the source file compiled for the target, the listing written to stdout;
// 'files' holds the sources read, for the report of an error
auto compile_to_stdout(const options& opts, source_files& files) -> void {
    const std::string_view src_file_name{
        opts.src_file_name.value_or(default_src_file_name),
    };

    const target_name& target{*opts.target};

    const machine::target_options resolved{
        make_target_options(opts, src_file_name),
    };

    // note: the backend checks its options and keeps 'files' unread, so an
    //       option error comes before an error of reading the source

    const std::unique_ptr<machine> backend{
        target.make(files, resolved),
    };

    check_vars_fit_target(*backend, opts.vars_size_bytes);

    files.load(std::string{src_file_name}, std::nullopt);

    program prg{*backend, files, opts.vars_size_bytes};

    check_output_files(target, files, resolved);

    if (opts.reproduce_source) {
        check_reproduced_source(prg, files);
    }

    prg.build(std::cout);

    check_listing_written(*backend);
}

[[nodiscard]] auto compile_file(const options& opts) -> int {
    source_files files;

    try {
        compile_to_stdout(opts, files);
    } catch (const compile_error& e) {
        print_compiler_error(files, e);
        return 1;
    } catch (const unlocated_error& e) {
        print_unlocated_error(e.what());
        return 1;
    } catch (const option_error& e) {
        print_option_error(e.what());
        return 1;
    } catch (const std::exception& e) {
        // a defect of the compiler, the input is not at fault
        // note: the text may hold a file name, e.g. that of
        //       'check_reproduced_source'
        std::println(stderr, "\ninternal error: {}", printable(e.what()));
        return 1;
    }

    return 0;
}
} // namespace

auto main(const int argc, const char** const argv) -> int {
    // a counted view of a pointer is a span that the compiler accepts as safe
    const std::span<const char*> args{std::views::counted(argv, argc)};

    // a reader that closes the pipe early makes a write fail instead of
    // stopping the compiler, so the listing that is cut short removes its
    // image and exits with 1 like one to a full disk
    [[maybe_unused]] const auto previous_handler{std::signal(SIGPIPE, SIG_IGN)};

    // note: 'SIGPIPE' is a valid signal, so the handler is set

    assert(previous_handler != SIG_ERR);

    // a message that cannot be written, e.g. to a full or closed stderr,
    // throws from 'std::print'; the exit code still tells the failure
    try {
        options opts{};

        if (const std::optional<int> exit_code{parse_options(args, opts)}) {
            return *exit_code;
        }

        return compile_file(opts);
    } catch (const std::system_error&) {
        return 1;
    }
}
