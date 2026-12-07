#include "checks.hpp"
#include "pdf.hpp"
#include "print.hpp"
#include "render.hpp"
#include "timetable.hpp"

#include <fstream>
#include <iostream>
#include <string>
#include <vector>

namespace {

const char* const usage =
    "usage: headway [--pdf OUTPUT.pdf] FILE\n"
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
    "                    and the problems are listed under the tables.\n";

// Lists anything that would stop the day being worked as planned, then what
// each check looked at and found.
void report_checks(const headway::Timetable& timetable, const headway::Checks& checks, const std::string& path) {
    for (const auto& problem : headway::describe_problems(timetable, checks)) {
        std::cerr << path << ": " << problem << '\n';
    }
    for (const auto& line : headway::summarise_checks(timetable, checks)) std::cerr << line << '\n';
}

}  // namespace

int main(int argc, char** argv) {
    std::string path;
    std::string pdf_path;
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
        } else if (path.empty() && (arg == "-" || arg.rfind("-", 0) != 0)) {
            path = arg;
        } else {
            std::cerr << usage;
            return 2;
        }
    }
    if (path.empty()) {
        std::cerr << usage;
        return 2;
    }

    std::ifstream file;
    if (path != "-") {
        file.open(path, std::ios::binary);
        if (!file) {
            std::cerr << "headway: can't open " << path << '\n';
            return 2;
        }
    }
    const headway::ParseResult result =
        path == "-" ? headway::parse_timetable(std::cin, "<stdin>") : headway::parse_timetable(file, path);
    if (!result.problems.empty()) {
        for (const auto& problem : result.problems) {
            std::cerr << problem.file;
            if (problem.line > 0) std::cerr << ':' << problem.line;
            std::cerr << ": " << problem.message << '\n';
        }
        const auto count = result.problems.size();
        std::cerr << count << (count == 1 ? " problem" : " problems") << " found; no timetable printed\n";
        return 1;
    }

    const std::string name = path == "-" ? "<stdin>" : path;
    const headway::Checks checks = headway::run_checks(result.timetable);
    if (pdf_path.empty()) {
        std::cout << headway::render_working_timetable(result.timetable) << std::flush;
        report_checks(result.timetable, checks, name);
        return 0;
    }

    const headway::pdf::Document document =
        headway::print_working_timetable(result.timetable, headway::describe_problems(result.timetable, checks));
    std::ofstream out(pdf_path, std::ios::binary);
    out << headway::pdf::write(document);
    out.close();
    if (!out) {
        std::cerr << "headway: can't write " << pdf_path << '\n';
        return 2;
    }
    const auto pages = document.pages.size();
    std::cout << "Wrote " << pdf_path << " (" << pages << (pages == 1 ? " page" : " pages") << ")\n" << std::flush;
    report_checks(result.timetable, checks, name);
    return 0;
}
