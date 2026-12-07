#include "render.hpp"
#include "timetable.hpp"

#include <fstream>
#include <iostream>
#include <string>

namespace {

const char* const usage =
    "usage: headway FILE\n"
    "\n"
    "Reads a description of the line and one day's trains from FILE (or from\n"
    "standard input if FILE is -) and prints the working timetable for that day,\n"
    "down trains first and then up. See README.md for the file format.\n";

}  // namespace

int main(int argc, char** argv) {
    if (argc == 2 && (std::string(argv[1]) == "-h" || std::string(argv[1]) == "--help")) {
        std::cout << usage;
        return 0;
    }
    if (argc != 2) {
        std::cerr << usage;
        return 2;
    }

    const std::string path = argv[1];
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

    std::cout << headway::render_working_timetable(result.timetable);
    return 0;
}
