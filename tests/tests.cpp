#include "render.hpp"
#include "timetable.hpp"

#include <fstream>
#include <functional>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

using namespace headway;

namespace {

int failures = 0;

void check(bool ok, const std::string& what, int line) {
    if (!ok) {
        ++failures;
        std::cerr << "tests.cpp:" << line << ": failed: " << what << '\n';
    }
}

#define CHECK(expr) check((expr), #expr, __LINE__)

void check_equal(const std::string& actual, const std::string& expected, int line) {
    if (actual != expected) {
        ++failures;
        std::cerr << "tests.cpp:" << line << ": failed: strings differ\n--- expected\n"
                  << expected << "--- actual\n"
                  << actual << "---\n";
    }
}

#define CHECK_EQUAL(actual, expected) check_equal((actual), (expected), __LINE__)

ParseResult parse(const std::string& text) {
    std::istringstream in(text);
    return parse_timetable(in);
}

const std::string line_text =
    "railway Test Railway\n"
    "day Saturday\n"
    "station 0m 00ch Alpha\n"
    "station 1m 40ch Beta Halt\n"
    "station 3m 05ch Gamma loop\n"
    "station 5m Delta\n";

// Parses line_text plus the given trains and returns the problems, one per line.
std::string problems_with(const std::string& trains) {
    auto result = parse(line_text + trains);
    std::string text;
    for (const auto& p : result.problems) text += std::to_string(p.line) + ": " + p.message + "\n";
    return text;
}

void test_times() {
    CHECK(parse_time("10:05") == 605);
    CHECK(parse_time("9:05") == 545);
    CHECK(parse_time("09.05") == 545);
    CHECK(parse_time("1005") == 605);
    CHECK(parse_time("00:00") == 0);
    CHECK(parse_time("23:59") == 23 * 60 + 59);
    CHECK(!parse_time("24:00"));
    CHECK(!parse_time("10:60"));
    CHECK(!parse_time("10:5"));
    CHECK(!parse_time("10"));
    CHECK(!parse_time("ten"));
    CHECK(!parse_time("-1:00"));
    CHECK(format_time(545) == "09:05");
    CHECK(format_mileage(0) == "0m 00ch");
    CHECK(format_mileage(9 * 80 + 5) == "9m 05ch");
}

void test_stations() {
    auto result = parse(line_text);
    CHECK(result.problems.empty());
    const auto& s = result.timetable.stations;
    CHECK(s.size() == 4);
    CHECK(s[1].name == "Beta Halt" && s[1].chains == 120 && !s[1].loop);
    CHECK(s[2].name == "Gamma" && s[2].chains == 245 && s[2].loop);
    CHECK(s[3].name == "Delta" && s[3].chains == 400);
    CHECK(result.timetable.railway == "Test Railway");
    CHECK(result.timetable.day == "Saturday");

    CHECK(parse("station 0m40ch A\nstation 0m 20ch B\nstation 0m10c C\n").problems.empty());
    CHECK(parse("station 4.5 A\nstation 5m B\nstation 9m C\n").problems.size() == 1);
    CHECK(parse("station 0m 80ch A\nstation 5m B\nstation 9m C\n").problems.size() == 1);
    CHECK(parse("station 0m A\nstation 5m B\nstation 2m C\n").problems.size() == 1);
    CHECK(parse("station 0m A\nstation 5m a\n").problems.size() == 2);  // duplicate, then too few stations
    CHECK(parse("station 0m A\n").problems.size() == 1);
}

void test_render() {
    auto result = parse(line_text +
                        "train 1D03 down\n"
                        "  Alpha dep 11:00\n"
                        "  beta halt pass 11:05\n"
                        "  Gamma arr 11:10 dep 11:12\n"
                        "  Delta arr 11:20\n"
                        "train 1D01 down\n"
                        "  Alpha dep 10:00\n"
                        "  Beta Halt arr 10:05 dep 10:06\n"
                        "  Gamma arr 10:11\n"
                        "train 1U02 up   # comment\n"
                        "  Gamma dep 10:30\n"
                        "  Beta Halt dep 10:36\n"
                        "  Alpha arr 10:41\n");
    CHECK(result.problems.empty());
    CHECK_EQUAL(render_working_timetable(result.timetable),
                "Test Railway\n"
                "Working timetable: Saturday\n"
                "\n"
                "DOWN TRAINS  Alpha to Delta\n"
                "\n"
                "Mileage  Station              1D01   1D03\n"
                "-----------------------------------------\n"
                "0m 00ch  Alpha         dep   10:00  11:00\n"
                "1m 40ch  Beta Halt     arr   10:05\n"
                "                       dep   10:06\n"
                "                       pass         11:05\n"
                "3m 05ch  Gamma (loop)  arr   10:11  11:10\n"
                "                       dep          11:12\n"
                "5m 00ch  Delta         arr          11:20\n"
                "\n"
                "UP TRAINS  Delta to Alpha\n"
                "\n"
                "Mileage  Station              1U02\n"
                "----------------------------------\n"
                "5m 00ch  Delta\n"
                "3m 05ch  Gamma (loop)  dep   10:30\n"
                "1m 40ch  Beta Halt     dep   10:36\n"
                "0m 00ch  Alpha         arr   10:41\n");
}

void test_no_trains() {
    auto result = parse(line_text);
    CHECK_EQUAL(render_working_timetable(result.timetable),
                "Test Railway\n"
                "Working timetable: Saturday\n"
                "\n"
                "DOWN TRAINS  Alpha to Delta\n"
                "\n"
                "No down trains.\n"
                "\n"
                "UP TRAINS  Delta to Alpha\n"
                "\n"
                "No up trains.\n");
}

void test_problems() {
    // Train lines start at line 7, after the six lines of line_text.
    CHECK_EQUAL(problems_with("train 1 down\n Alpha dep 10:00\n Beta arr 10:05\n"),
                "9: there is no station called Beta; the stations are Alpha, Beta Halt, Gamma and Delta\n");
    CHECK_EQUAL(problems_with("train 1 down\n Alpha dep 10:00\n Gamma arr 10:10\n"),
                "9: train 1 has no time at Beta Halt, which it runs through between Alpha and Gamma; "
                "give it a pass time if it doesn't stop there\n");
    CHECK_EQUAL(problems_with("train 1 up\n Gamma dep 10:00\n Delta arr 10:05\n"),
                "9: train 1 is an up train, so after Gamma it must head towards Alpha, but Delta is the other way\n");
    CHECK_EQUAL(problems_with("train 1 down\n Alpha dep 10:00\n Beta Halt arr 09:59\n"),
                "9: train 1 would arrive at Beta Halt at 09:59, before it departs Alpha at 10:00\n");
    CHECK_EQUAL(problems_with("train 1 down\n Alpha dep 10:00\n Beta Halt arr 10:06 dep 10:05\n Gamma arr 10:10\n"),
                "9: train 1 would depart Beta Halt at 10:05, before it arrives at Beta Halt at 10:06\n");
    CHECK_EQUAL(problems_with("train 1 down\n Alpha arr 9:58 dep 10:00\n Beta Halt arr 10:05 dep 10:06\n"),
                "8: train 1 starts at Alpha, so give it only a dep time there\n"
                "9: train 1 terminates at Beta Halt, so give it only an arr time there\n");
    CHECK_EQUAL(problems_with("train 1 down\n Alpha dep 10:00\n"),
                "7: train 1 needs times at two or more stations\n");
    CHECK_EQUAL(problems_with("train 1 down\n Alpha dep 10:00\n Beta Halt arr 10:05\n"
                              "train 1 up\n Beta Halt dep 10:30\n Alpha arr 10:35\n"),
                "10: train 1 is already used on line 7\n");
    CHECK_EQUAL(problems_with("train 1 sideways\n"), "7: a train starts with: train <code> down, or train <code> up\n");
    CHECK_EQUAL(problems_with("train 1 down\n Alpha 10:00\n"),
                "8: expected a station name followed by arr, dep or pass times, e.g. Millford arr 10:18 dep 10:20\n");
    CHECK_EQUAL(problems_with("train 1 down\n Alpha dep 25:00\n Beta Halt arr 10:05\n"),
                "8: '25:00' is not a time; write times as HH:MM on the 24-hour clock, e.g. 09:45\n");
    CHECK_EQUAL(problems_with("train 1 down\n Alpha dep 10:00\n Beta Halt arr 10:05 pass 10:05\n Gamma arr 10:10\n"),
                "9: a train can't both pass and stop at Beta Halt; use pass on its own, or arr/dep\n");
    CHECK_EQUAL(problems_with("train 1 down\n Alpha dep 10:00 dep 10:01\n Beta Halt arr 10:05\n"),
                "8: 'dep' is given twice\n");
    CHECK_EQUAL(problems_with("train 1 down\n Alpha dep\n"), "8: 'dep' needs a time after it\n");
    CHECK_EQUAL(problems_with("Alpha dep 10:00\n"),
                "7: don't understand this line; expected it to start with railway, day, station or train\n");
    CHECK_EQUAL(problems_with("day Sunday\n"), "7: day is already given on line 2\n");
    // Problems in one train don't hide problems in the next.
    CHECK_EQUAL(problems_with("train 1 down\n Alpha dep 10:00\n Beta arr 10:05\n"
                              "train 2 down\n Alpha dep 11:00\n Gamma arr 11:10\n"),
                "9: there is no station called Beta; the stations are Alpha, Beta Halt, Gamma and Delta\n"
                "12: train 2 has no time at Beta Halt, which it runs through between Alpha and Gamma; "
                "give it a pass time if it doesn't stop there\n");
}

void test_example_file() {
    std::ifstream in(HEADWAY_EXAMPLES_DIR "/sample-day.txt");
    CHECK(in.good());
    auto result = parse_timetable(in);
    for (const auto& p : result.problems) std::cerr << "sample-day.txt:" << p.line << ": " << p.message << '\n';
    CHECK(result.problems.empty());
    CHECK(result.timetable.stations.size() == 5);
    CHECK(result.timetable.trains.size() == 8);
}

}  // namespace

int main() {
    test_times();
    test_stations();
    test_render();
    test_no_trains();
    test_problems();
    test_example_file();
    if (failures > 0) {
        std::cerr << failures << " check(s) failed\n";
        return 1;
    }
    std::cout << "all tests passed\n";
    return 0;
}
