#pragma once

// the source files of a program and where a token is in them

#include <algorithm>
#include <array>
#include <cassert>
#include <cstddef>
#include <deque>
#include <filesystem>
#include <format>
#include <fstream>
#include <functional>
#include <ios>
#include <iterator>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

#include "compile_error.hpp"
#include "token.hpp"

// the source files of a program, the first is the main file; it resolves the
// path of an 'include' and loads each file once; the text stays where it is
// when files are added, tokens refer to it
class source_files final {
    // a file that was read: the path it was opened by and its text, with
    // what the messages need to place a token in it
    struct file {
        // the main file as given, an included one from the directory of its
        // includer ('include_path'), e.g. 'lib/b.baz' of 'include "b.baz"' in
        // 'lib/a.baz'
        std::string name;
        std::string text;
        // see 'relative_name'
        std::string relative_name;
        // the index where each line begins, the first is 0
        std::vector<size_t> line_begins;
        // the file name in the 'include' that loaded the file, none for the
        // main file
        std::optional<source_span> included_at;
    };

    std::deque<file> files_;
    // the directory of the main file, the relative names start there
    std::filesystem::path main_dir_;

  public:
    // the column is 1-based and counts bytes, at a line end the one after its
    // last character
    [[nodiscard]] auto column(const size_t file_ix, const size_t char_ix) const
        -> size_t {

        return char_ix - line_span(file_ix, char_ix).start_index + 1;
        // note: +1 because the columns start at 1
    }

    // 'path' names one of the files, also through another path; a path that
    // does not exist names none of them
    [[nodiscard]] auto contains(const std::filesystem::path& path) const
        -> bool {

        for (const file& loaded : files_) {
            std::error_code error;

            if (std::filesystem::equivalent(path, loaded.name, error)) {
                return true;
            }
        }

        return false;
    }

    [[nodiscard]] auto count() const -> size_t { return files_.size(); }

    // the file named in an 'include' of the file 'includer_ix', at
    // 'included_at', relative to the directory of that file; a file is loaded
    // once, a later 'include' of it, also from a file it includes, changes
    // nothing; the loaded file, none when it was loaded before
    [[nodiscard]] auto include(const size_t includer_ix,
                               const std::string_view file_name,
                               const source_span& included_at)
        -> std::optional<size_t> {

        const std::filesystem::path includer{name(includer_ix)};

        const std::filesystem::path joined{
            includer.parent_path() / file_name,
        };

        const std::filesystem::path path{include_path(joined)};

        if (contains(path)) {
            return std::nullopt;
        }

        return load(path.string(), included_at);
    }

    // the file name in the 'include' that loaded the file, none for the main
    // file
    [[nodiscard]] auto included_at(const size_t file_ix) const
        -> const std::optional<source_span>& {

        return files_.at(file_ix).included_at;
    }

    // the line is 1-based, a line end is on the line it ends
    [[nodiscard]] auto line(const size_t file_ix, const size_t char_ix) const
        -> size_t {

        const file& src{files_.at(file_ix)};

        assert(char_ix <= src.text.size());

        // note: the first line begins at 0, so the count of the line begins at
        //       or before any index is at least 1

        const auto after{std::ranges::upper_bound(src.line_begins, char_ix)};

        return static_cast<size_t>(
            std::distance(src.line_begins.begin(), after));
    }

    // the line of the character without its line feed, which the character can
    // be itself
    [[nodiscard]] auto line_span(const size_t file_ix,
                                 const size_t char_ix) const -> source_span {

        const file& src{files_.at(file_ix)};

        // the 1-based number is the index of the next line
        const size_t next_line{line(file_ix, char_ix)};

        const bool is_last{next_line == src.line_begins.size()};

        return {
            .file_ix{file_ix},
            .start_index{src.line_begins.at(next_line - 1)},
            .end_index{
                is_last ? src.text.size() : src.line_begins.at(next_line) - 1,
            },
            // note: -1 for the line feed
        };
    }

    // reads the file and returns its index; the first file loaded is the main
    // file, 'included_at' is none for it; 'include' loads a file once
    auto load(std::string name, const std::optional<source_span> included_at)
        -> size_t {

        std::string text{read_file(name)};

        std::error_code error;

        const std::filesystem::path unresolved{
            std::filesystem::absolute(std::filesystem::path{name}, error),
        };

        // e.g. a working directory that was removed, where '../x.baz' still
        // opens
        if (error) {
            throw unlocated_error{
                std::format("cannot resolve file {}, the working directory "
                            "is not found",
                            in_quotes(name))};
        }

        // the absolute path, its directory resolved ('resolved_path'), e.g.
        // '/w/include/x.baz' of 'lib/../include/x.baz' run from '/w'
        const std::filesystem::path resolved{resolved_path(unresolved)};

        if (files_.empty()) {
            main_dir_ = resolved.parent_path();
        }

        std::string relative_name{
            resolved.lexically_relative(main_dir_).string(),
        };

        std::vector<size_t> line_begins{line_begins_of(text)};

        files_.push_back({
            .name{std::move(name)},
            .text{std::move(text)},
            .relative_name{std::move(relative_name)},
            .line_begins{std::move(line_begins)},
            .included_at{included_at},
        });

        return files_.size() - 1;
    }

    [[nodiscard]] auto name(const size_t file_ix) const -> std::string_view {
        return files_.at(file_ix).name;
    }

    // the file relative to the directory of the main file, e.g.
    // 'include/x.baz', so the text does not depend on where the compiler was
    // run from or how the main file was named
    [[nodiscard]] auto relative_name(const size_t file_ix) const
        -> std::string_view {

        return files_.at(file_ix).relative_name;
    }

    [[nodiscard]] auto text(const size_t file_ix) const -> std::string_view {
        return files_.at(file_ix).text;
    }

    [[nodiscard]] auto text_at(const source_span& where) const
        -> std::string_view {

        return text(where.file_ix)
            .substr(where.start_index, where.end_index - where.start_index);
    }

  private:
    //
    // statics
    //

    // the directory as the file system resolves it ('resolved_path'), so
    // that a chain of includes does not grow its paths and the includes of
    // the file are relative to the directory it was opened from; a path that
    // does not name a file stays as it is, its open tells why
    [[nodiscard]] static auto include_path(const std::filesystem::path& joined)
        -> std::filesystem::path {

        std::error_code error;

        if (not std::filesystem::exists(joined, error)) {
            return joined;
        }

        // note: relative stays relative, as the other names of the files; a
        //       relative path that was not resolved is returned as it is

        if (joined.is_absolute()) {
            return resolved_path(joined);
        }

        const std::filesystem::path resolved{resolved_path(joined)};

        return resolved.lexically_proximate(std::filesystem::current_path());
    }

    // the index where each line of 'text' begins
    [[nodiscard]] static auto line_begins_of(const std::string_view text)
        -> std::vector<size_t> {

        std::vector<size_t> begins{0};

        size_t line_end{text.find('\n')};

        while (line_end != std::string_view::npos) {
            begins.push_back(line_end + 1);
            line_end = text.find('\n', line_end + 1);
        }

        return begins;
    }

    [[nodiscard]] static auto read_file(const std::string_view file_name)
        -> std::string {

        // a source is far smaller, the limit stops a file that never ends, e.g.
        // a device, from using all the memory
        constexpr size_t max_source_size_bytes{size_t{256} * 1024 * 1024};
        constexpr size_t read_chunk_size_bytes{0x10000};

        std::ifstream fs{std::string{file_name}};

        if (not fs.is_open()) {
            throw unlocated_error{
                std::format("cannot open file {}", in_quotes(file_name))};
        }

        std::string contents;
        std::array<char, read_chunk_size_bytes> chunk{};

        while (
            fs.read(chunk.data(), static_cast<std::streamsize>(chunk.size())) or
            fs.gcount() > 0) {

            contents.append(chunk.data(), static_cast<size_t>(fs.gcount()));

            if (contents.size() > max_source_size_bytes) {
                throw unlocated_error{std::format("file {} is larger than {} B",
                                                  in_quotes(file_name),
                                                  max_source_size_bytes)};
            }
        }

        // a directory opens but cannot be read
        if (fs.bad()) {
            throw unlocated_error{
                std::format("cannot read file {}", in_quotes(file_name))};
        }

        return contents;
    }

    // the directory as the file system resolves it, as the file was opened:
    // a '..' after a symbolic link to a directory is the parent of the link's
    // target; the file keeps its own name; a directory that cannot be
    // resolved, e.g. below one that cannot be searched, stays as it is, a
    // lexical '..' could name another file
    [[nodiscard]] static auto resolved_path(const std::filesystem::path& path)
        -> std::filesystem::path {

        std::error_code error;

        const std::filesystem::path dir{
            std::filesystem::weakly_canonical(path.parent_path(), error),
        };

        if (error) {
            return path;
        }

        return dir / path.filename();
    }
};

// where a token is in the source, as the text of an error, a label, a
// comment, a listing or a message
class source_locations final {
    std::reference_wrapper<const source_files> files_;

  public:
    explicit source_locations(const source_files& files) : files_{files} {}

    // 'file:line:column' with the relative name, so the listing does not
    // depend on where the compiler was run from
    [[nodiscard]] auto for_comment(const token& src_loc_tk) const
        -> std::string {

        // note: a line end in a file name would end the comment
        return std::format("{}:{}",
                           printable(relative_name(src_loc_tk.file_index())),
                           line_column(src_loc_tk, ':'));
    }

    // where an error is, 'file:line:column', with the path the file was
    // opened by ('source_files::name'), not the relative name
    [[nodiscard]] auto for_error(const source_span& where) const
        -> std::string {

        const source_files& files{files_.get()};

        return std::format("{}:{}:{}", printable(files.name(where.file_ix)),
                           files.line(where.file_ix, where.start_index),
                           files.column(where.file_ix, where.start_index));
    }

    // the location in the main file has no file name, a label stays the same
    // for a program of one file
    [[nodiscard]] auto for_label(const token& src_loc_tk) const -> std::string {
        if (src_loc_tk.file_index() == 0) {
            return line_column(src_loc_tk, '.');
        }

        return std::format("f{}.{}", src_loc_tk.file_index(),
                           line_column(src_loc_tk, '.'));
    }

    // like 'for_comment', without the file name for a program of one file,
    // e.g. in the register report
    [[nodiscard]] auto for_listing(const token& src_loc_tk) const
        -> std::string {

        if (files_.get().count() == 1) {
            return line_column(src_loc_tk, ':');
        }

        return for_comment(src_loc_tk);
    }

    // a source location for a message, as 'for_error' when the program has
    // more than one file
    [[nodiscard]] auto for_message(const token& src_loc_tk) const
        -> std::string {

        if (files_.get().count() == 1) {
            return line_column(src_loc_tk, ':');
        }

        return for_error(source_span::at(src_loc_tk));
    }

    // the 1-based line of the token
    [[nodiscard]] auto line(const token& src_loc_tk) const -> size_t {
        return files_.get().line(src_loc_tk.file_index(),
                                 src_loc_tk.start_index());
    }

    // see 'source_files::relative_name'
    [[nodiscard]] auto relative_name(const size_t file_ix) const
        -> std::string_view {

        return files_.get().relative_name(file_ix);
    }

    // the text of the file of the token
    [[nodiscard]] auto source_of(const token& src_loc_tk) const
        -> std::string_view {

        return files_.get().text(src_loc_tk.file_index());
    }

  private:
    // 'line' and 'column' of the token, 'separator' between them
    [[nodiscard]] auto line_column(const token& src_loc_tk,
                                   const char separator) const -> std::string {

        const size_t column{
            files_.get().column(src_loc_tk.file_index(),
                                src_loc_tk.start_index()),
        };

        return std::format("{}{}{}", line(src_loc_tk), separator, column);
    }
};
