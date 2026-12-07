#include "clashes.hpp"
#include "pdf.hpp"
#include "platforms.hpp"
#include "print.hpp"
#include "render.hpp"
#include "timetable.hpp"
#include "turnrounds.hpp"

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
    "Afterwards it lists any times two trains would be in the same single line\n"
    "section at once, or one would enter a section too soon after another left\n"
    "it to have been handed the token, and any train that leaves too soon after\n"
    "the train forming it arrives, and any time more trains are standing at a\n"
    "station than it has platforms.\n"
    "\n"
    "  --pdf OUTPUT.pdf  write the working timetable to OUTPUT.pdf on landscape A4\n"
    "                    pages instead of printing it\n";

// Things that would stop the day being worked as planned, though the
// timetable can still be printed.
void report_warnings(const headway::Timetable& timetable, const std::string& path) {
    const std::vector<headway::ShortTurnround> turnrounds = headway::find_short_turnrounds(timetable);
    for (const auto& turnround : turnrounds) {
        std::cerr << path << ": " << headway::describe_turnround(timetable, turnround) << '\n';
    }
    if (!turnrounds.empty()) {
        const auto count = turnrounds.size();
        std::cerr << count
                  << (count == 1 ? " train leaves too soon after the train forming it arrives\n"
                                 : " trains leave too soon after the trains forming them arrive\n");
    }
    const std::vector<headway::Crowding> crowdings = headway::find_crowded_platforms(timetable);
    for (const auto& crowding : crowdings) {
        std::cerr << path << ": " << headway::describe_crowding(timetable, crowding) << '\n';
    }
    if (!crowdings.empty()) {
        const auto count = crowdings.size();
        std::cerr << count << (count == 1 ? " time" : " times")
                  << " when more trains are standing at a station than it has platforms\n";
    }
    const std::vector<headway::Clash> clashes = headway::find_clashes(timetable);
    for (const auto& clash : clashes) std::cerr << path << ": " << headway::describe_clash(timetable, clash) << '\n';
    if (!clashes.empty()) {
        const auto count = clashes.size();
        std::cerr << count << (count == 1 ? " clash" : " clashes") << " found on the single line\n";
    }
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
    if (pdf_path.empty()) {
        std::cout << headway::render_working_timetable(result.timetable) << std::flush;
        report_warnings(result.timetable, name);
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
    std::cout << "Wrote " << pdf_path << " (" << pages << (pages == 1 ? " page" : " pages") << ")\n" << std::flush;
    report_warnings(result.timetable, name);
    return 0;
}
