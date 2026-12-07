#include "pdf.hpp"
#include "print.hpp"
#include "render.hpp"
#include "timetable.hpp"

#include <fstream>
#include <iostream>
#include <string>

namespace {

const char* const usage =
    "usage: headway [--pdf OUTPUT.pdf] FILE\n"
    "\n"
    "Reads a description of the line and one day's trains from FILE (or from\n"
    "standard input if FILE is -) and prints the working timetable for that day,\n"
    "down trains first and then up. See README.md for the file format.\n"
    "\n"
    "  --pdf OUTPUT.pdf  write the working timetable to OUTPUT.pdf on landscape A4\n"
    "                    pages instead of printing it\n";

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
        file.open(path);
        if (!file) {
            std::cerr << "headway: can't open " << path << '\n';
            return 2;
        }
    }
    std::istream& in = path == "-" ? std::cin : file;

    const headway::ParseResult result = headway::parse_timetable(in);
    if (!result.problems.empty()) {
        const std::string name = path == "-" ? "<stdin>" : path;
        for (const auto& problem : result.problems) {
            std::cerr << name;
            if (problem.line > 0) std::cerr << ':' << problem.line;
            std::cerr << ": " << problem.message << '\n';
        }
        const auto count = result.problems.size();
        std::cerr << count << (count == 1 ? " problem" : " problems") << " found; no timetable printed\n";
        return 1;
    }

    if (pdf_path.empty()) {
        std::cout << headway::render_working_timetable(result.timetable);
        return 0;
    }

    const headway::pdf::Document document = headway::print_working_timetable(result.timetable);
    std::ofstream out(pdf_path, std::ios::binary);
    out << headway::pdf::write(document);
    out.close();
    if (!out) {
        std::cerr << "headway: can't write " << pdf_path << '\n';
        return 2;
    }
    const auto pages = document.pages.size();
    std::cout << "Wrote " << pdf_path << " (" << pages << (pages == 1 ? " page" : " pages") << ")\n";
    return 0;
}
