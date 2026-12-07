#include "checks.hpp"
#include "pdf.hpp"
#include "print.hpp"
#include "render.hpp"
#include "timetable.hpp"

#include <algorithm>
#include <fstream>
#include <iostream>
#include <optional>
#include <string>
#include <vector>

namespace {

const char* const usage =
    "usage: headway [--pdf OUTPUT.pdf] FILE\n"
    "       headway --check FILE...\n"
    "\n"
    "Reads a description of the line and one day's trains from FILE (or from\n"
    "standard input if FILE is -) and prints the working timetable for that day,\n"
    "down trains first and then up. See README.md for the file format.\n"
    "\n"
    "Afterwards it lists any train that leaves too soon after the train forming\n"
    "it arrives, any time more trains are standing at a station than it has\n"
    "platforms, and any time two trains would be in the same single line section\n"
    "at once or one would enter a section too soon after another left it to have\n"
    "been handed the token. It ends with a line for each of these checks saying\n"
    "what it looked at and what it found.\n"
    "\n"
    "  --pdf OUTPUT.pdf  write the working timetable to OUTPUT.pdf on landscape A4\n"
    "                    pages instead of printing it. While the checks find any\n"
    "                    problems, every page is marked as a draft not for use,\n"
    "                    and the problems are listed under the tables.\n"
    "  --check           print no timetable, only the problems in each FILE, or\n"
    "                    that it has none. Exits with 0 if no FILE has any\n"
    "                    problems, 1 if any does, and 2 if any can't be read.\n";

// Reads and parses the file at path, or standard input if it is -. Returns
// nothing, having said so, if the file can't be opened.
std::optional<headway::ParseResult> load(const std::string& path) {
    if (path == "-") return headway::parse_timetable(std::cin, "<stdin>");
    std::ifstream file(path, std::ios::binary);
    if (!file) {
        std::cerr << "headway: can't open " << path << '\n';
        return std::nullopt;
    }
    return headway::parse_timetable(file, path);
}

std::string display_name(const std::string& path) { return path == "-" ? "<stdin>" : path; }

// Mistakes in the file itself, which stop it being read as a timetable.
void list_mistakes(const headway::ParseResult& result, std::ostream& out) {
    for (const auto& problem : result.problems) {
        out << problem.file;
        if (problem.line > 0) out << ':' << problem.line;
        out << ": " << problem.message << '\n';
    }
}

std::string count_text(std::size_t count, const std::string& one, const std::string& many) {
    return std::to_string(count) + " " + (count == 1 ? one : many);
}

// Lists anything that would stop the day being worked as planned, then what
// each check looked at and found.
void report_checks(const headway::Timetable& timetable, const headway::Checks& checks, const std::string& path) {
    for (const auto& problem : headway::describe_problems(timetable, checks)) {
        std::cerr << path << ": " << problem << '\n';
    }
    for (const auto& line : headway::summarise_checks(timetable, checks)) std::cerr << line << '\n';
}

// Prints only the problems in each file, or that it has none.
int check_files(const std::vector<std::string>& paths) {
    std::size_t clean = 0;
    std::size_t with_problems = 0;
    std::size_t unreadable = 0;
    for (const std::string& path : paths) {
        const std::string name = display_name(path);
        const std::optional<headway::ParseResult> result = load(path);
        if (!result) {
            ++unreadable;
            continue;
        }
        if (!result->problems.empty()) {
            list_mistakes(*result, std::cout);
            const std::size_t count = result->problems.size();
            std::cout << name << ": can't check the day until the "
                      << (count == 1 ? std::string("mistake") : count_text(count, "mistake", "mistakes"))
                      << " in the file " << (count == 1 ? "is" : "are") << " put right\n";
            ++with_problems;
            continue;
        }
        const headway::Timetable& timetable = result->timetable;
        if (timetable.trains.empty()) {
            std::cout << name << ": no trains, so there is nothing to check\n";
            ++clean;
            continue;
        }
        const std::vector<std::string> problems =
            headway::describe_problems(timetable, headway::run_checks(timetable));
        for (const std::string& problem : problems) std::cout << name << ": " << problem << '\n';
        if (problems.empty()) {
            std::cout << name << ": no problems found\n";
            ++clean;
        } else {
            std::cout << name << ": " << count_text(problems.size(), "problem", "problems") << " found\n";
            ++with_problems;
        }
    }
    if (paths.size() > 1) {
        std::vector<std::string> parts;
        if (clean > 0) parts.push_back(std::to_string(clean) + " with no problems");
        if (with_problems > 0) parts.push_back(std::to_string(with_problems) + " with problems");
        if (unreadable > 0) parts.push_back(std::to_string(unreadable) + " that couldn't be opened");
        std::cout << "Checked " << paths.size() << " files: ";
        for (std::size_t i = 0; i < parts.size(); ++i) {
            if (i > 0) std::cout << (i + 1 == parts.size() ? " and " : ", ");
            std::cout << parts[i];
        }
        std::cout << '\n';
    }
    if (unreadable > 0) return 2;
    return with_problems > 0 ? 1 : 0;
}

}  // namespace

int main(int argc, char** argv) {
    std::vector<std::string> paths;
    std::string pdf_path;
    bool check = false;
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "-h" || arg == "--help") {
            std::cout << usage;
            return 0;
        }
        if (arg == "--pdf") {
            if (i + 1 == argc || !pdf_path.empty()) {
                std::cerr << usage;
                return 2;
            }
            pdf_path = argv[++i];
        } else if (arg == "--check") {
            check = true;
        } else if (arg == "-" || arg.rfind("-", 0) != 0) {
            paths.push_back(arg);
        } else {
            std::cerr << usage;
            return 2;
        }
    }
    const bool stdin_twice = std::count(paths.begin(), paths.end(), "-") > 1;
    if (paths.empty() || stdin_twice || (check && !pdf_path.empty()) || (!check && paths.size() > 1)) {
        std::cerr << usage;
        return 2;
    }
    if (check) return check_files(paths);

    const std::string& path = paths.front();
    const std::optional<headway::ParseResult> result = load(path);
    if (!result) return 2;
    if (!result->problems.empty()) {
        list_mistakes(*result, std::cerr);
        const auto count = result->problems.size();
        std::cerr << count << (count == 1 ? " problem" : " problems") << " found; no timetable printed\n";
        return 1;
    }

    const std::string name = display_name(path);
    const headway::Checks checks = headway::run_checks(result->timetable);
    if (pdf_path.empty()) {
        std::cout << headway::render_working_timetable(result->timetable) << std::flush;
        report_checks(result->timetable, checks, name);
        return 0;
    }

    const headway::pdf::Document document =
        headway::print_working_timetable(result->timetable, headway::describe_problems(result->timetable, checks));
    std::ofstream out(pdf_path, std::ios::binary);
    out << headway::pdf::write(document);
    out.close();
    if (!out) {
        std::cerr << "headway: can't write " << pdf_path << '\n';
        return 2;
    }
    const auto pages = document.pages.size();
    std::cout << "Wrote " << pdf_path << " (" << pages << (pages == 1 ? " page" : " pages") << ")\n" << std::flush;
    report_checks(result->timetable, checks, name);
    return 0;
}
