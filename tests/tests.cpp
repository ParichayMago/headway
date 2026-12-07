#include "checks.hpp"
#include "clashes.hpp"
#include "crossings.hpp"
#include "pdf.hpp"
#include "platforms.hpp"
#include "print.hpp"
#include "render.hpp"
#include "table.hpp"
#include "timetable.hpp"
#include "turnrounds.hpp"

#include <cctype>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <map>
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
    CHECK(s[0].platforms == 1 && s[1].platforms == 1 && s[2].platforms == 2 && s[3].platforms == 1);
    CHECK(result.timetable.railway == "Test Railway");
    CHECK(result.timetable.day == "Saturday");

    CHECK(parse("station 0m40ch A\nstation 0m 20ch B\nstation 0m10c C\n").problems.empty());
    CHECK(parse("station 4.5 A\nstation 5m B\nstation 9m C\n").problems.size() == 1);
    CHECK(parse("station 0m 80ch A\nstation 5m B\nstation 9m C\n").problems.size() == 1);
    CHECK(parse("station 0m A\nstation 5m B\nstation 2m C\n").problems.size() == 1);
    CHECK(parse("station 0m A\nstation 5m a\n").problems.size() == 2);  // duplicate, then too few stations
    CHECK(parse("station 0m A\n").problems.size() == 1);

    auto platforms = parse("station 0m A platforms 3\nstation 1m B platforms 1 loop stand 2\nstation 2m C\n");
    CHECK(platforms.problems.empty());
    if (platforms.problems.empty()) {
        const auto& p = platforms.timetable.stations;
        CHECK(p[0].name == "A" && p[0].platforms == 3);
        CHECK(p[1].name == "B" && p[1].platforms == 1 && p[1].loop && p[1].stand == 2);
    }
    CHECK_EQUAL(problems_with("station 6m Epsilon platforms 0\nstation 7m Zeta platforms two\n"),
                "7: 'platforms' needs the number of platforms after it, e.g. platforms 2\n"
                "8: 'platforms' needs the number of platforms after it, e.g. platforms 2\n");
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
                "                       dep   10:06  11/05\n"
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

void test_passing_times() {
    // Passing times go in the dep row with a stroke, and a station only ever
    // passed has no arr row.
    auto result = parse(line_text +
                        "train 1 down\n Alpha dep 09:55\n Beta Halt pass 10:01\n Gamma pass 10:08\n Delta arr 10:15\n");
    CHECK(result.problems.empty());
    CHECK_EQUAL(render_working_timetable(result.timetable),
                "Test Railway\n"
                "Working timetable: Saturday\n"
                "\n"
                "DOWN TRAINS  Alpha to Delta\n"
                "\n"
                "Mileage  Station                 1\n"
                "----------------------------------\n"
                "0m 00ch  Alpha         dep   09:55\n"
                "1m 40ch  Beta Halt     dep   10/01\n"
                "3m 05ch  Gamma (loop)  dep   10/08\n"
                "5m 00ch  Delta         arr   10:15\n"
                "\n"
                "UP TRAINS  Delta to Alpha\n"
                "\n"
                "No up trains.\n");
    CHECK(format_passing_time(8 * 60 + 35) == "08/35");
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
                "7: train 1 needs at least the station where it starts and the one where it terminates\n");
    CHECK_EQUAL(problems_with("train 1 down\n Alpha dep 10:00\n Beta Halt arr 10:05\n"
                              "train 1 up\n Beta Halt dep 10:30\n Alpha arr 10:35\n"),
                "10: train 1 is already used on line 7\n");
    CHECK_EQUAL(problems_with("train 1 sideways\n"), "7: a train starts with: train <code> down or up, then the name of its running times if they "
                "are to be worked out, then label and a label if it has one, e.g. train 5Z01 down steam "
                "label ECS\n");
    CHECK_EQUAL(problems_with("train 1 down\n Alpha 10:00\n"),
                "8: expected a station name followed by arr, dep or pass times, e.g. Millford arr 10:18 dep 10:20\n");
    CHECK_EQUAL(problems_with("train 1 down\n Alpha dep 25:00\n Beta Halt arr 10:05\n"),
                "8: '25:00' is not a time; write times as HH:MM on the 24-hour clock, e.g. 09:45\n");
    CHECK_EQUAL(problems_with("train 1 down\n Alpha dep 10:00\n Beta Halt arr 10:05 pass 10:05\n Gamma arr 10:10\n"),
                "9: a train can't both pass and stop at Beta Halt; give it either pass or its stop times, not both\n");
    CHECK_EQUAL(problems_with("train 1 down\n Alpha dep 10:00 dep 10:01\n Beta Halt arr 10:05\n"),
                "8: 'dep' is given twice\n");
    CHECK_EQUAL(problems_with("train 1 down\n Alpha dep\n"), "8: 'dep' needs a time after it; to have times worked out, put the name of the running times "
                "after the train's direction, e.g. train 2T01 down steam\n");
    CHECK_EQUAL(problems_with("Alpha dep 10:00\n"),
                "7: don't understand this line; expected it to start with railway, day, include, station, running, handover, turnround or train\n");
    CHECK_EQUAL(problems_with("day Sunday\n"), "7: day is already given on line 2\n");
    // Problems in one train don't hide problems in the next.
    CHECK_EQUAL(problems_with("train 1 down\n Alpha dep 10:00\n Beta arr 10:05\n"
                              "train 2 down\n Alpha dep 11:00\n Gamma arr 11:10\n"),
                "9: there is no station called Beta; the stations are Alpha, Beta Halt, Gamma and Delta\n"
                "12: train 2 has no time at Beta Halt, which it runs through between Alpha and Gamma; "
                "give it a pass time if it doesn't stop there\n");
}

// A line with running times; trains added after it start on line 8.
const std::string timed_line =
    "station 0m Alpha\n"
    "station 2m Beta Halt stand 1\n"
    "station 4m Gamma loop stand 2\n"
    "station 6m Delta\n"
    "running steam down 7 6 8\n"
    "running steam up 8 6 7\n"
    "running railcar down 6 5 7\n";

// The times of each train, one train per line, e.g. "A: Alpha dep 10:00, Beta Halt arr 10:07 dep 10:08".
std::string times_of(const ParseResult& result) {
    std::string text;
    for (const auto& p : result.problems) text += "problem " + std::to_string(p.line) + ": " + p.message + "\n";
    for (const Train& train : result.timetable.trains) {
        text += train.code + ":";
        for (std::size_t i = 0; i < train.calls.size(); ++i) {
            const Call& call = train.calls[i];
            text += (i == 0 ? " " : ", ") + result.timetable.stations[call.station].name;
            if (call.arrive) text += " arr " + format_time(*call.arrive);
            if (call.depart) text += " dep " + format_time(*call.depart);
            if (call.pass) text += " pass " + format_time(*call.pass);
        }
        text += "\n";
    }
    return text;
}

std::string worked_out(const std::string& trains) { return times_of(parse(timed_line + trains)); }

std::string problems_with_timed(const std::string& trains) {
    auto result = parse(timed_line + trains);
    std::string text;
    for (const auto& p : result.problems) text += std::to_string(p.line) + ": " + p.message + "\n";
    return text;
}

void test_worked_out_times() {
    auto result = parse(timed_line);
    CHECK(result.problems.empty());
    CHECK(result.timetable.stations[1].stand == 1);
    CHECK(result.timetable.stations[2].stand == 2 && result.timetable.stations[2].loop);
    CHECK(!result.timetable.stations[3].stand);

    CHECK_EQUAL(worked_out("train A down steam\n Alpha dep 10:00\n Delta\n"),
                "A: Alpha dep 10:00, Beta Halt arr 10:07 dep 10:08, Gamma arr 10:14 dep 10:16, Delta arr 10:24\n");
    CHECK_EQUAL(worked_out("train B up steam\n Delta dep 10:00\n Alpha arr\n"),
                "B: Delta dep 10:00, Gamma arr 10:08 dep 10:10, Beta Halt arr 10:16 dep 10:17, Alpha arr 10:24\n");
    // Names of running times and stations match regardless of case.
    CHECK_EQUAL(worked_out("train C down Railcar\n alpha dep 12:00\n beta halt pass\n Gamma stand 5\n Delta\n"),
                "C: Alpha dep 12:00, Beta Halt pass 12:06, Gamma arr 12:11 dep 12:16, Delta arr 12:23\n");
    // A given time replaces the worked-out one, and later times follow from it.
    CHECK_EQUAL(worked_out("train D down steam\n Alpha dep 10:00\n Gamma dep 10:20\n Delta arr 10:30\n"),
                "D: Alpha dep 10:00, Beta Halt arr 10:07 dep 10:08, Gamma arr 10:14 dep 10:20, Delta arr 10:30\n");
    CHECK_EQUAL(worked_out("train E down steam\n Alpha dep 10:00\n Beta Halt arr 10:09\n Delta\n"),
                "E: Alpha dep 10:00, Beta Halt arr 10:09 dep 10:10, Gamma arr 10:16 dep 10:18, Delta arr 10:26\n");
    CHECK_EQUAL(worked_out("train F down steam\n Beta Halt dep 13:00\n Gamma\n"),
                "F: Beta Halt dep 13:00, Gamma arr 13:06\n");
    CHECK_EQUAL(worked_out("train G up steam\n Gamma dep 13:00\n Beta Halt pass 13:10\n Alpha\n"),
                "G: Gamma dep 13:00, Beta Halt pass 13:10, Alpha arr 13:17\n");
    // A train typed out in full can sit alongside worked-out ones, and can use stand too.
    CHECK_EQUAL(worked_out("train H down\n Alpha dep 10:00\n Beta Halt arr 10:05 stand 3\n Gamma arr 10:15\n"),
                "H: Alpha dep 10:00, Beta Halt arr 10:05 dep 10:08, Gamma arr 10:15\n");
}

void test_worked_out_problems() {
    CHECK_EQUAL(problems_with_timed("train 1 down diesel\n Alpha dep 10:00\n Delta\n"),
                "8: there are no running times called diesel; the running times are steam and railcar\n");
    CHECK_EQUAL(problems_with_timed("train 1 up railcar\n Delta dep 10:00\n Alpha\n"),
                "8: train 1 is an up train, but there are no up running times for railcar\n");
    CHECK_EQUAL(problems_with_timed("train 1 down steam\n Alpha dep 10:00\n Beta Halt arr 10:06\n Delta\n"),
                "10: train 1 would arrive at Beta Halt at 10:06, but steam trains take 7 minutes from Alpha, "
                "so 10:07 is the earliest\n");
    CHECK_EQUAL(problems_with_timed("train 1 down railcar\n Alpha dep 10:00\n Beta Halt pass 10:05\n Delta\n"),
                "10: train 1 would pass Beta Halt at 10:05, but railcar trains take 6 minutes from Alpha, "
                "so 10:06 is the earliest\n");
    CHECK_EQUAL(problems_with_timed("train 1 down steam\n Alpha dep 10:00\n Gamma dep 10:12\n Delta\n"),
                "10: train 1 would depart Gamma at 10:12, before it arrives at Gamma at 10:14\n");
    CHECK_EQUAL(problems_with_timed("train 1 down steam\n Alpha dep 10:00\n Gamma dep 10:20 stand 3\n Delta\n"),
                "10: give either a dep time or a stand at Gamma, not both\n");
    CHECK_EQUAL(problems_with_timed("train 1 down steam\n Alpha dep 10:00\n Delta stand 2\n"),
                "10: train 1 terminates at Delta, so give it only an arr time there\n");
    CHECK_EQUAL(problems_with_timed("train 1 down steam\n Alpha\n Delta\n"),
                "9: train 1 starts at Alpha, so give it only a dep time there\n");
    CHECK_EQUAL(problems_with_timed("train 1 down steam\n Alpha dep 10:00\n Beta Halt 10:07\n Delta\n"),
                "10: expected a station name followed by arr, dep or pass times, e.g. Millford arr 10:18 dep 10:20\n");
    CHECK_EQUAL(problems_with_timed("train 1 down steam\n Alpha dep 23:50\n Delta\n"),
                "8: train 1 would run past midnight at Gamma\n");
    CHECK_EQUAL(problems_with_timed("train 1 down steam\n Alpha dep 10:00\n Gamma stand\n Delta\n"),
                "10: 'stand' needs a number of minutes after it, e.g. stand 5\n");

    CHECK_EQUAL(problems_with("train 1 down\n Alpha dep 10:00\n Beta Halt arr\n"),
                "9: 'arr' needs a time after it; to have times worked out, put the name of the running times "
                "after the train's direction, e.g. train 2T01 down steam\n");
    CHECK_EQUAL(problems_with("train 1 down\n Alpha dep 10:00\n Beta Halt stand 2\n Gamma arr 10:12\n"),
                "9: train 1 needs an arr time at Beta Halt to work out when it leaves after its stand\n");

    auto problems = [](const std::string& text) {
        auto result = parse(text);
        std::string out;
        for (const auto& p : result.problems) out += std::to_string(p.line) + ": " + p.message + "\n";
        return out;
    };
    const std::string three = "station 0m A\nstation 1m B\nstation 2m C\n";
    // Reported once against the station, however many trains stop there.
    CHECK_EQUAL(problems(three + "running steam down 3 3\n"
                                 "train 2T01 down steam\n A dep 10:00\n C\n"
                                 "train 2T03 down steam\n A dep 11:00\n C\n"
                                 "train 2T05 down steam\n A dep 12:00\n B stand 4\n C\n"),
                "2: B needs a usual stand, e.g. stand 1 at the end of its station line, for trains such as 2T01 "
                "that stop there without a dep time or stand of their own\n");
    // Problems with running times aren't repeated for each train that uses them.
    CHECK_EQUAL(problems(three + "running steam down 3\ntrain 2T01 down steam\n A dep 10:00\n C\n"),
                "4: steam down has 1 running time, but there are 2 stretches between the 3 stations\n");
    CHECK_EQUAL(problems(three + "running steam down 3 x\ntrain 2T01 down steam\n A dep 10:00\n C\n"),
                "4: 'x' is not a running time; give each stretch a whole number of minutes\n");
    CHECK_EQUAL(problems(three + "running steam down 3 3\nrunning steam down 4 4\n"),
                "5: steam down running times are already given on line 4\n");
    CHECK_EQUAL(problems(three + "running steam 3 3\n"),
                "4: running times are given as: running <name> down or up, then the minutes for each stretch "
                "in the order the train runs over them, e.g. running steam down 7 6 8 9\n");
    CHECK_EQUAL(problems("station 0m A stand 1\nstation 1m B\n"),
                "1: A is at the end of the line, so no train stands there on its way through; remove its stand\n");
    CHECK_EQUAL(problems(three + "train 2T01 down steam\n A dep 10:00\n C\n"),
                "4: there are no running times called steam; give them with lines such as: "
                "running steam down 7 6 8 9\n");
}

void test_render_running_and_labels() {
    auto result = parse(timed_line +
                        "train 2T01 down STEAM\n Alpha dep 10:00\n Delta\n"
                        "train 1T03 down railcar label Shuttle\n Alpha dep 11:00\n Gamma\n"
                        "train 0Z05 down label LE\n Alpha dep 12:00\n Beta Halt pass 12:05\n Gamma arr 12:10\n");
    CHECK(result.problems.empty());
    CHECK(result.timetable.trains[0].running == "steam");
    CHECK(result.timetable.trains[1].label == "Shuttle");
    CHECK_EQUAL(render_working_timetable(result.timetable),
                "Working timetable\n"
                "\n"
                "DOWN TRAINS  Alpha to Delta\n"
                "\n"
                "Mileage  Station              2T01     1T03   0Z05\n"
                "                             steam  railcar\n"
                "                                    Shuttle     LE\n"
                "--------------------------------------------------\n"
                "0m 00ch  Alpha         dep   10:00    11:00  12:00\n"
                "2m 00ch  Beta Halt     arr   10:07    11:06\n"
                "                       dep   10:08    11:07  12/05\n"
                "4m 00ch  Gamma (loop)  arr   10:14    11:12  12:10\n"
                "                       dep   10:16\n"
                "6m 00ch  Delta         arr   10:24\n"
                "\n"
                "UP TRAINS  Delta to Alpha\n"
                "\n"
                "No up trains.\n");
    // A long label wraps between words onto extra lines, keeping its column
    // only as wide as its widest word.
    auto wide = parse(timed_line + "train 1D01 down steam label ECS\n Alpha dep 10:00\n Delta\n"
                                   "train 1D03 down railcar label Last train, connects with 18:40 bus\n"
                                   " Alpha dep 18:00\n Delta\n");
    CHECK(wide.problems.empty());
    CHECK(wide.timetable.trains[1].label == "Last train, connects with 18:40 bus");
    CHECK_EQUAL(render_working_timetable(wide.timetable),
                "Working timetable\n"
                "\n"
                "DOWN TRAINS  Alpha to Delta\n"
                "\n"
                "Mileage  Station              1D01      1D03\n"
                "                             steam   railcar\n"
                "                               ECS      Last\n"
                "                                      train,\n"
                "                                    connects\n"
                "                                        with\n"
                "                                       18:40\n"
                "                                         bus\n"
                "--------------------------------------------\n"
                "0m 00ch  Alpha         dep   10:00     18:00\n"
                "2m 00ch  Beta Halt     arr   10:07     18:06\n"
                "                       dep   10:08     18:07\n"
                "4m 00ch  Gamma (loop)  arr   10:14     18:12\n"
                "                       dep   10:16     18:14\n"
                "6m 00ch  Delta         arr   10:24     18:21\n"
                "\n"
                "UP TRAINS  Delta to Alpha\n"
                "\n"
                "No up trains.\n");
    CHECK_EQUAL(problems_with_timed("train 1 down steam label\n Alpha dep 10:00\n Delta\n"),
                "8: 'label' needs a label after it, e.g. label ECS\n");
    CHECK_EQUAL(problems_with_timed("train 1 label ECS\n Alpha dep 10:00\n Delta\n"),
                "8: a train starts with: train <code> down or up, then the name of its running times if they "
                "are to be worked out, then label and a label if it has one, e.g. train 5Z01 down steam "
                "label ECS\n");
}

// Checks the parts of a PDF file that readers rely on to find things: the
// cross-reference table, the page count and the stream lengths.
void check_pdf_structure(const std::string& file, std::size_t pages, int line) {
    check(file.rfind("%PDF-1.4\n", 0) == 0, "starts with a PDF header", line);
    check(file.size() > 6 && file.compare(file.size() - 6, 6, "%%EOF\n") == 0, "ends with %%EOF", line);
    const auto startxref = file.rfind("startxref\n");
    check(startxref != std::string::npos, "has startxref", line);
    if (startxref == std::string::npos) return;
    const std::size_t xref = std::stoul(file.substr(startxref + 10));
    check(file.compare(xref, 7, "xref\n0 ") == 0, "startxref points at the xref table", line);
    const std::size_t count = std::stoul(file.substr(xref + 7));
    const std::size_t entries = file.find('\n', xref + 5) + 1;
    for (std::size_t i = 1; i < count; ++i) {
        const std::string entry = file.substr(entries + 20 * i, 20);
        const std::size_t offset = std::stoul(entry.substr(0, 10));
        const std::string header = std::to_string(i) + " 0 obj\n";
        check(entry.compare(10, 10, " 00000 n \n") == 0 && file.compare(offset, header.size(), header) == 0,
              "xref entry " + std::to_string(i) + " points at its object", line);
    }
    check(file.find("/Count " + std::to_string(pages) + " ") != std::string::npos, "page count", line);
    std::size_t streams = 0;
    for (std::size_t at = file.find("/Length "); at != std::string::npos; at = file.find("/Length ", at + 1)) {
        const std::size_t length = std::stoul(file.substr(at + 8));
        const std::size_t start = file.find("stream\n", at) + 7;
        check(file.compare(start + length, 10, "\nendstream") == 0, "stream length", line);
        ++streams;
    }
    check(streams == pages, "one content stream per page", line);
}

#define CHECK_PDF_STRUCTURE(file, pages) check_pdf_structure((file), (pages), __LINE__)

void check_on_page(const pdf::Document& doc, int line) {
    for (const pdf::Page& page : doc.pages) {
        for (const pdf::Text& t : page.texts) {
            const double right = t.x + pdf::text_width(t.font, t.size, t.text);
            check(t.x >= 36 - 0.01 && right <= doc.width - 36 + 0.01 && t.y - t.size >= 36 - 0.01 &&
                      t.y <= doc.height - 36 + 0.01,
                  "'" + t.text + "' is inside the margins", line);
        }
        for (const pdf::Line& l : page.lines) {
            check(std::min(l.x1, l.x2) >= 36 - 0.01 && std::max(l.x1, l.x2) <= doc.width - 36 + 0.01 &&
                      std::min(l.y1, l.y2) >= 36 - 0.01 && std::max(l.y1, l.y2) <= doc.height - 36 + 0.01,
                  "rule is inside the margins", line);
        }
    }
}

#define CHECK_ON_PAGE(doc) check_on_page((doc), __LINE__)

// How many times each text appears in the document.
std::map<std::string, int> text_counts(const pdf::Document& doc) {
    std::map<std::string, int> counts;
    for (const pdf::Page& page : doc.pages) {
        for (const pdf::Text& t : page.texts) ++counts[t.text];
    }
    return counts;
}

void test_pdf_writer() {
    CHECK(std::fabs(pdf::text_width(pdf::Font::Regular, 10, "00:00") - 25.02) < 1e-9);
    CHECK(std::fabs(pdf::text_width(pdf::Font::Bold, 10, "Wi") - 12.22) < 1e-9);
    CHECK(pdf::text_width(pdf::Font::Regular, 10, "Caf\xc3\xa9") == pdf::text_width(pdf::Font::Regular, 10, "Cafe") -
                                                                      5.56 + 5.56);

    pdf::Document doc;
    doc.width = 595.28;
    doc.height = 841.89;
    doc.title = "Test";
    doc.pages.emplace_back();
    doc.pages[0].texts.push_back({100, 100, pdf::Font::Bold, 12, "Hall (Road) \\ Caf\xc3\xa9 \xe2\x80\x93 \xc5\xb5"});
    doc.pages[0].lines.push_back({10, 20, 30, 20, 0.5, 0});
    doc.pages[0].rects.push_back({10, 20, 30, 40, 0.9});
    doc.pages.emplace_back();
    const std::string file = pdf::write(doc);
    CHECK_PDF_STRUCTURE(file, 2);
    CHECK(file.find("BT /F2 12 Tf 100 741.89 Td (Hall \\(Road\\) \\\\ Caf\xe9 \x96 ?) Tj ET") != std::string::npos);
    CHECK(file.find("0 G 0.5 w 10 821.89 m 30 821.89 l S") != std::string::npos);
    CHECK(file.find("0.9 g 10 781.89 30 40 re f") != std::string::npos);
    CHECK(file.find("/MediaBox [0 0 595.28 841.89]") != std::string::npos);
}

// D1 stands at Gamma while U1 stands there too and U2 passes, so it crosses
// them both. U3 terminates at Gamma, so it doesn't cross anything there.
const std::string crossing_trains = "train D1 down\n  Alpha dep 10:00\n  Beta Halt pass 10:05\n"
                                    "  Gamma arr 10:10 dep 10:25\n  Delta arr 10:35\n"
                                    "train U1 up\n  Delta dep 10:00\n  Gamma arr 10:08 dep 10:12\n"
                                    "  Beta Halt pass 10:17\n  Alpha arr 10:22\n"
                                    "train U2 up\n  Delta dep 10:10\n  Gamma pass 10:18\n  Beta Halt pass 10:23\n"
                                    "  Alpha arr 10:28\n"
                                    "train U3 up\n  Delta dep 10:05\n  Gamma arr 10:12\n";

void test_crossings() {
    auto result = parse(line_text + crossing_trains);
    CHECK(result.problems.empty());
    std::string found;
    for (const Crossing& c : find_crossings(result.timetable)) {
        found += result.timetable.stations[c.station].name + ": " + result.timetable.trains[c.down].code + " " +
                 result.timetable.trains[c.up].code + "\n";
    }
    CHECK_EQUAL(found, "Gamma: D1 U1\nGamma: D1 U2\n");

    CHECK_EQUAL(render_working_timetable(result.timetable),
                "Test Railway\n"
                "Working timetable: Saturday\n"
                "\n"
                "DOWN TRAINS  Alpha to Delta\n"
                "\n"
                "Mileage  Station                   D1\n"
                "-------------------------------------\n"
                "0m 00ch  Alpha         dep      10:00\n"
                "1m 40ch  Beta Halt     dep      10/05\n"
                "3m 05ch  Gamma (loop)  arr      10:10\n"
                "                       dep      10:25\n"
                "                       crosses     U1\n"
                "                                   U2\n"
                "5m 00ch  Delta         arr      10:35\n"
                "\n"
                "UP TRAINS  Delta to Alpha\n"
                "\n"
                "Mileage  Station                   U1     U3     U2\n"
                "---------------------------------------------------\n"
                "5m 00ch  Delta         dep      10:00  10:05  10:10\n"
                "3m 05ch  Gamma (loop)  arr      10:08  10:12\n"
                "                       dep      10:12         10/18\n"
                "                       crosses     D1            D1\n"
                "1m 40ch  Beta Halt     dep      10/17         10/23\n"
                "0m 00ch  Alpha         arr      10:22         10:28\n");

    // Trains there in different minutes don't cross, nor do trains that
    // start or terminate at the station.
    auto none = parse(line_text +
                      "train D1 down\n  Alpha dep 10:00\n  Beta Halt pass 10:05\n  Gamma arr 10:10 dep 10:12\n"
                      "  Delta arr 10:20\n"
                      "train U1 up\n  Delta dep 10:05\n  Gamma arr 10:13 dep 10:14\n  Beta Halt pass 10:18\n"
                      "  Alpha arr 10:22\n"
                      "train U2 up\n  Gamma dep 10:11\n  Beta Halt pass 10:15\n  Alpha arr 10:19\n"
                      "train D2 down\n  Alpha dep 10:00\n  Beta Halt pass 10:05\n  Gamma arr 10:11\n");
    CHECK(none.problems.empty());
    CHECK(find_crossings(none.timetable).empty());

    // A part of a table keeps only the crosses rows its own trains use.
    const DirectionTable up = build_direction_table(result.timetable, Direction::Up);
    const DirectionTable u3 = select_columns(up, 1, 2);
    std::string kinds;
    for (const TableRow& row : u3.rows) kinds += row.kind + ",";
    CHECK_EQUAL(kinds, "dep,arr,,,");

    // In the PDF a crossed train's code widens the column it is in.
    auto wide = parse(line_text +
                      "train D1 down\n  Alpha dep 10:00\n  Beta Halt pass 10:05\n  Gamma arr 10:10 dep 10:25\n"
                      "  Delta arr 10:35\n"
                      "train D2 down\n  Alpha dep 11:00\n  Beta Halt pass 11:05\n  Gamma pass 11:10\n"
                      "  Delta arr 11:20\n"
                      "train RELIEF-RAILCAR up\n  Delta dep 10:00\n  Gamma pass 10:15\n  Beta Halt pass 10:30\n"
                      "  Alpha arr 10:40\n");
    CHECK(wide.problems.empty());
    const pdf::Document doc = print_working_timetable(wide.timetable);
    CHECK_ON_PAGE(doc);
    const pdf::Text* crossed = nullptr;
    const pdf::Text* d2 = nullptr;
    for (const pdf::Text& t : doc.pages[0].texts) {
        if (t.text == "RELIEF-RAILCAR" && t.font == pdf::Font::Regular) crossed = &t;
        if (t.text == "D2") d2 = &t;
    }
    CHECK(crossed != nullptr && d2 != nullptr);
    if (crossed && d2) {
        const double d2_width = pdf::text_width(pdf::Font::Regular, 11, "00:00") + 10;
        const double d2_left = d2->x + pdf::text_width(d2->font, d2->size, d2->text) / 2 - d2_width / 2;
        CHECK(crossed->x + pdf::text_width(crossed->font, crossed->size, crossed->text) + 5 <= d2_left + 0.01);
    }
}

void test_print_sample() {
    std::ifstream in(HEADWAY_EXAMPLES_DIR "/sample-day.txt");
    auto result = parse_timetable(in, HEADWAY_EXAMPLES_DIR "/sample-day.txt");
    CHECK(result.problems.empty());
    const pdf::Document doc = print_working_timetable(result.timetable);
    CHECK(doc.pages.size() == 1);
    CHECK(std::fabs(doc.width - 841.89) < 0.01 && std::fabs(doc.height - 595.28) < 0.01);
    CHECK_ON_PAGE(doc);
    CHECK_PDF_STRUCTURE(pdf::write(doc), 1);
    auto counts = text_counts(doc);
    // Each train's code heads its column, and the trains crossing at Millford
    // also appear in each other's crosses rows.
    for (const Train& train : result.timetable.trains) {
        const bool crosses = train.code == "2T01" || train.code == "2T02" || train.code == "2T03" || train.code == "2T04";
        CHECK(counts[train.code] == (crosses ? 2 : 1));
    }
    CHECK(counts["crosses"] == 2);
    for (const Station& station : result.timetable.stations) CHECK(counts[station.name] == 2);
    CHECK(counts["Down trains"] == 1 && counts["Up trains"] == 1);
    CHECK(counts["Page 1 of 1"] == 1);
    CHECK(counts["ECS"] == 1 && counts["Dining"] == 2 && counts["railcar"] == 2);
}

// A gala day with more trains than fit across a page.
std::string gala_day(int trains_each_way) {
    std::string text = timed_line + "running railcar up 6 5 7\nrailway Gala Railway\nday Gala day\n";
    for (int i = 0; i < trains_each_way; ++i) {
        const Time start = 8 * 60 + 20 * i;
        text += "train D" + std::to_string(i) + " down steam" + (i % 4 == 0 ? " label ECS" : "") + "\n Alpha dep " +
                format_time(start) + "\n Delta\n";
        text += "train U" + std::to_string(i) + " up railcar\n Delta dep " + format_time(start) + "\n Alpha\n";
    }
    return text;
}

// All the texts on a page, as one string per text.
std::vector<const pdf::Text*> texts_on(const pdf::Page& page, const std::string& text) {
    std::vector<const pdf::Text*> found;
    for (const pdf::Text& t : page.texts) {
        if (t.text == text) found.push_back(&t);
    }
    return found;
}

void test_print_draft() {
    const std::string stamp = "DRAFT \xE2\x80\x93 NOT FOR USE";

    // Without problems, nothing says draft.
    std::ifstream in(HEADWAY_EXAMPLES_DIR "/sample-day.txt");
    auto sample = parse_timetable(in, HEADWAY_EXAMPLES_DIR "/sample-day.txt");
    CHECK(sample.problems.empty());
    const pdf::Document clean = print_working_timetable(sample.timetable);
    CHECK(clean.title.find("DRAFT") == std::string::npos);
    for (const pdf::Page& page : clean.pages) {
        for (const pdf::Text& t : page.texts) {
            CHECK(t.text.find("DRAFT") == std::string::npos && t.text.find("Draft") == std::string::npos);
        }
    }

    // With one, every page is stamped, its footer points to the list, and
    // the problem is listed under the tables.
    const std::string problem = "Delta has 1 platform, but R1 (forming R2) and 9 are standing there at 13:36";
    const pdf::Document one = print_working_timetable(sample.timetable, {problem});
    CHECK(one.title.rfind("DRAFT - ", 0) == 0);
    CHECK(one.pages.size() == 1);
    CHECK_ON_PAGE(one);
    CHECK_PDF_STRUCTURE(pdf::write(one), 1);
    auto counts = text_counts(one);
    CHECK(counts[stamp] == 1);
    CHECK(counts["Problems to put right before this timetable is used"] == 1);
    CHECK(counts["1."] == 1 && counts[problem] == 1);
    CHECK(counts["Draft: not for use until the problem listed on page 1 is put right"] == 1);
    // The list comes below the last table.
    double lowest_table_text = 0;
    for (const pdf::Text& t : one.pages[0].texts) {
        if (t.text == "Wellsbridge") lowest_table_text = std::max(lowest_table_text, t.y);
    }
    CHECK(texts_on(one.pages[0], problem).size() == 1 && texts_on(one.pages[0], problem)[0]->y > lowest_table_text);

    // Enough problems run on to further pages, each stamped, and long ones
    // wrap without leaving the page.
    std::vector<std::string> problems;
    for (int i = 0; i < 40; ++i) {
        std::string text = "Problem " + std::to_string(i + 1) + ":";
        for (int w = 0; w < (i % 3 == 0 ? 40 : 5); ++w) text += " word" + std::to_string(w);
        problems.push_back(text);
    }
    const pdf::Document many = print_working_timetable(sample.timetable, problems);
    CHECK(many.pages.size() >= 2);
    CHECK_ON_PAGE(many);
    CHECK_PDF_STRUCTURE(pdf::write(many), many.pages.size());
    counts = text_counts(many);
    CHECK(counts[stamp] == static_cast<int>(many.pages.size()));
    // The list starts on the page with problem 1, and each page it runs on to
    // repeats its heading.
    std::size_t list_page = many.pages.size();
    for (std::size_t p = 0; p < many.pages.size() && list_page == many.pages.size(); ++p) {
        if (!texts_on(many.pages[p], "1.").empty()) list_page = p;
    }
    CHECK(list_page < many.pages.size());
    const int list_pages = static_cast<int>(many.pages.size() - list_page);
    CHECK(counts["Draft: not for use until the 40 problems listed on page " + std::to_string(list_page + 1) +
                 " are put right"] == static_cast<int>(many.pages.size()));
    CHECK(counts["Problems to put right before this timetable is used"] == list_pages);
    CHECK(counts["  (continued)"] == list_pages - 1);
    // Each problem's lines, joined back up, are the problem.
    std::size_t next = 0;
    std::string joined;
    for (const pdf::Page& page : many.pages) {
        for (const pdf::Text& t : page.texts) {
            if (t.text == std::to_string(next + 1) + ".") {
                if (next > 0) CHECK_EQUAL(joined, problems[next - 1]);
                joined.clear();
                ++next;
            } else if (next > 0 && t.font == pdf::Font::Regular && t.size == 10 && t.y > 36 + 40) {
                joined += (joined.empty() ? "" : " ") + t.text;
            }
            CHECK(t.y <= many.height - 36 - 14 + 0.01 || t.size == 8.5);  // clear of the footer
        }
    }
    CHECK(next == problems.size());
    CHECK_EQUAL(joined, problems.back());

    // The stamp sits clear of the header's own text, with or without a railway name.
    for (const pdf::Document* doc : {&one, &many}) {
        for (const pdf::Page& page : doc->pages) {
            const auto stamps = texts_on(page, stamp);
            CHECK(stamps.size() == 1);
            for (const pdf::Text& t : page.texts) {
                if (&t == stamps[0] || t.y > 36 + 40) continue;
                CHECK(t.x + pdf::text_width(t.font, t.size, t.text) < stamps[0]->x);
            }
        }
    }
    Timetable unnamed = sample.timetable;
    unnamed.railway.clear();
    const pdf::Document plain = print_working_timetable(unnamed, {problem});
    CHECK_ON_PAGE(plain);
    double rule_y = 0;
    for (const pdf::Line& l : plain.pages[0].lines) {
        if (l.y1 == l.y2 && l.x1 == 36 && l.x2 == plain.width - 36) {
            rule_y = l.y1;
            break;
        }
    }
    for (const pdf::Line& l : plain.pages[0].lines) {
        if (l.width == 1.5) CHECK(std::max(l.y1, l.y2) < rule_y);
    }
}

void test_print_carries_over() {
    auto result = parse(gala_day(40));
    CHECK(result.problems.empty());
    const pdf::Document doc = print_working_timetable(result.timetable);
    CHECK_ON_PAGE(doc);
    CHECK_PDF_STRUCTURE(pdf::write(doc), doc.pages.size());
    auto counts = text_counts(doc);
    for (const Train& train : result.timetable.trains) CHECK(counts[train.code] == 1);

    // Each part of a table repeats the station names and the column headings.
    const int parts = counts["Down trains"] + counts["Up trains"];
    CHECK(counts["Down trains"] >= 3 && counts["Down trains"] == counts["Up trains"]);
    for (const Station& station : result.timetable.stations) CHECK(counts[station.name] == parts);
    CHECK(counts["Mileage"] == parts && counts["Station"] == parts);
    CHECK(counts["   Alpha to Delta  (continued)"] == counts["Down trains"] - 1);
    CHECK(counts["   Alpha to Delta"] == 1);

    // Every page has the headings and its page number, and the trains are
    // shared out evenly between the parts.
    CHECK(doc.pages.size() >= 2);
    for (std::size_t p = 0; p < doc.pages.size(); ++p) {
        const std::string number = "Page " + std::to_string(p + 1) + " of " + std::to_string(doc.pages.size());
        CHECK(counts[number] == 1);
    }
    CHECK(counts["Gala Railway"] == static_cast<int>(doc.pages.size()));
    std::vector<int> per_part;
    for (const pdf::Page& page : doc.pages) {
        for (const pdf::Text& t : page.texts) {
            if (t.text == "Down trains") per_part.push_back(0);
            if (!per_part.empty() && t.text.size() > 1 && t.text[0] == 'D' && std::isdigit(t.text[1])) ++per_part.back();
        }
    }
    CHECK(per_part.size() == static_cast<std::size_t>(counts["Down trains"]));
    for (int n : per_part) CHECK(n == 40 / static_cast<int>(per_part.size()) || n == 40 / static_cast<int>(per_part.size()) + 1);
}

void test_print_long_line() {
    // More stations than fit down a page: the rows split between stations.
    std::string text;
    for (int s = 0; s < 40; ++s) text += "station " + std::to_string(s) + "m Station " + std::to_string(s) + "\n";
    text += "train 1 down\n";
    for (int s = 0; s < 40; ++s) {
        text += " Station " + std::to_string(s) + (s == 0 ? " dep " : s == 39 ? " arr " : " pass ") +
                format_time(10 * 60 + s) + "\n";
    }
    auto result = parse(text);
    CHECK(result.problems.empty());
    const pdf::Document doc = print_working_timetable(result.timetable);
    CHECK_ON_PAGE(doc);
    CHECK(doc.pages.size() >= 2);
    auto counts = text_counts(doc);
    for (int s = 0; s < 40; ++s) CHECK(counts["Station " + std::to_string(s)] == 1);
    CHECK(counts["1"] == counts["Down trains"] && counts["Down trains"] >= 2);
}

// Parses the file called main_name, with include reading from the given files
// instead of the disk.
ParseResult parse_files(const std::string& main_name, const std::map<std::string, std::string>& files) {
    const FileReader read = [&files](const std::string& path) -> std::optional<std::string> {
        auto found = files.find(path);
        if (found == files.end()) return std::nullopt;
        return found->second;
    };
    std::istringstream in(files.at(main_name));
    return parse_timetable(in, main_name, read);
}

std::string problems_in(const ParseResult& result) {
    std::string text;
    for (const auto& p : result.problems) text += p.file + ":" + std::to_string(p.line) + ": " + p.message + "\n";
    return text;
}

const std::string line_file =
    "railway Test Railway\n"
    "station 0m Alpha\n"
    "station 2m Beta Halt stand 1\n"
    "station 4m Delta\n"
    "running steam down 7 6\n"
    "running steam up 8 6\n";

void test_include() {
    auto result = parse_files("days/red.txt", {{"days/red.txt", "include line.txt\nday Red\n"
                                                                "train 1 down steam\n Alpha dep 10:00\n Delta\n"},
                                               {"days/line.txt", line_file}});
    CHECK_EQUAL(problems_in(result), "");
    CHECK(result.timetable.railway == "Test Railway" && result.timetable.day == "Red");
    CHECK(result.timetable.stations.size() == 3);
    CHECK_EQUAL(times_of(result), "1: Alpha dep 10:00, Beta Halt arr 10:07 dep 10:08, Delta arr 10:14\n");

    // Paths are relative to the including file's folder, can go up a level,
    // and can be quoted if they have spaces in them.
    CHECK_EQUAL(problems_in(parse_files("days/red.txt", {{"days/red.txt", "include ../shared/line.txt\n"},
                                                         {"shared/line.txt", line_file}})),
                "");
    CHECK_EQUAL(problems_in(parse_files("red.txt", {{"red.txt", "include \"our  line.txt\"\n"},
                                                    {"our line.txt", line_file}})),
                "");
    // Included files can include others, relative to their own folder.
    CHECK_EQUAL(problems_in(parse_files("red.txt", {{"red.txt", "include line/main.txt\n"},
                                                    {"line/main.txt", "include stations.txt\n"},
                                                    {"line/stations.txt", line_file}})),
                "");
}

void test_include_problems() {
    // Problems give the file they're in and the line within it.
    CHECK_EQUAL(problems_in(parse_files("days/red.txt",
                                        {{"days/red.txt", "include line.txt\ntrain 1 down steam\n Alpha dep 10:00\n"
                                                          " Gamma\n"},
                                         {"days/line.txt", "station 0m Alpha\nstation 2m Beta Halt stand x\n"
                                                           "station 4m Delta\n"}})),
                "days/line.txt:2: 'stand' needs a number of minutes after it, e.g. stand 2\n"
                "days/red.txt:4: there is no station called Gamma; the stations are Alpha and Delta\n");
    CHECK_EQUAL(problems_in(parse_files("red.txt", {{"red.txt", "railway Other\ninclude line.txt\n"},
                                                    {"line.txt", line_file}})),
                "line.txt:1: railway is already given on line 1 of red.txt\n");
    CHECK_EQUAL(problems_in(parse_files("red.txt", {{"red.txt", "include line.txt\nstation 1m Beta halt\n"},
                                                    {"line.txt", line_file}})),
                "red.txt:2: station Beta halt is already listed on line 3 of line.txt\n");
    CHECK_EQUAL(problems_in(parse_files("days/red.txt", {{"days/red.txt", line_file + "include nothere.txt\n"}})),
                "days/red.txt:7: can't open days/nothere.txt\n");
    CHECK_EQUAL(problems_in(parse_files("days/red.txt", {{"days/red.txt", "include\n" + line_file}})),
                "days/red.txt:1: include needs the name of a file after it, e.g. include wellsbridge-line.txt\n");
    CHECK_EQUAL(problems_in(parse_files("a.txt", {{"a.txt", line_file + "include b.txt\n"},
                                                  {"b.txt", "include ./a.txt\n"}})),
                "b.txt:1: can't include ./a.txt here, because it is already being read and would go round in a "
                "loop\n");
    // A train at the end of an included file ends with it.
    CHECK_EQUAL(problems_in(parse_files("red.txt", {{"red.txt", "include line.txt\n Delta\n"},
                                                    {"line.txt", line_file + "train 1 down steam\n Alpha dep 10:00\n"}})),
                "line.txt:7: train 1 needs at least the station where it starts and the one where it terminates\n"
                "red.txt:2: don't understand this line; expected it to start with railway, day, include, station, "
                "running, handover, turnround or train\n");
    // Problems not about any one line are given against the main file.
    CHECK_EQUAL(problems_in(parse_files("red.txt", {{"red.txt", "day Red\n"}})),
                "red.txt:0: the line needs at least two stations\n");
}

void test_select_columns() {
    auto result = parse(timed_line + "train A down steam\n Alpha dep 10:00\n Delta\n"
                                     "train B down steam\n Alpha dep 11:00\n Beta Halt pass\n Gamma\n");
    CHECK(result.problems.empty());
    const DirectionTable table = build_direction_table(result.timetable, Direction::Down);
    CHECK(table.rows.size() == 6);  // Alpha dep, Beta Halt arr and dep, Gamma arr and dep, Delta arr
    const DirectionTable part = select_columns(table, 1, 2);
    CHECK(part.columns.size() == 1 && part.columns[0].code == "B");
    std::string rows;
    for (const TableRow& row : part.rows) {
        rows += result.timetable.stations[row.station].name + " " + row.kind + " " + row.cells[0] + "\n";
    }
    CHECK_EQUAL(rows, "Alpha dep 11:00\nBeta Halt dep 11/07\nGamma arr 11:13\nDelta  \n");
}

void test_print_parts_drop_empty_rows() {
    // The last part of the down table has only trains that run through
    // without stopping, so it has no arr rows except where they terminate.
    std::string text = timed_line;
    for (int i = 0; i < 40; ++i) {
        const bool passing = i >= 26;  // the trains in the last of three parts
        text += "train D" + std::to_string(i) + " down steam" + (passing ? " label LE" : "") + "\n Alpha dep " +
                format_time(8 * 60 + 15 * i) + "\n" + (passing ? " Beta Halt pass\n Gamma pass\n" : "") + " Delta\n";
    }
    auto result = parse(text);
    CHECK(result.problems.empty());
    const pdf::Document doc = print_working_timetable(result.timetable);
    std::vector<int> arr_rows;
    for (const pdf::Page& page : doc.pages) {
        for (const pdf::Text& t : page.texts) {
            if (t.text == "Down trains" || t.text == "Up trains") arr_rows.push_back(0);
            if (t.text == "arr") ++arr_rows.back();
        }
    }
    CHECK(arr_rows.size() == 4);  // three parts of down trains, then "No up trains."
    if (arr_rows.size() == 4) {
        CHECK(arr_rows[0] == 3 && arr_rows[1] == 3);
        CHECK(arr_rows[2] == 1);
    }
}

void test_wrap_words() {
    auto chars = [](const std::string& t) { return static_cast<double>(t.size()); };
    using Lines = std::vector<std::string>;
    CHECK(wrap_words("Last train, connects with 18:40 bus", 12, chars) ==
          Lines({"Last train,", "connects", "with 18:40", "bus"}));
    CHECK(wrap_words("ECS", 5, chars) == Lines({"ECS"}));
    CHECK(wrap_words("Unaccompanied", 5, chars) == Lines({"Unaccompanied"}));
    CHECK(wrap_words("", 5, chars).empty());
    CHECK(wrap_words("  a   b  ", 3, chars) == Lines({"a b"}));
    CHECK(widest_word("Last train, connects", chars) == 8);
}

void test_print_wraps_labels() {
    // Thirteen trains each way fit across one page even when one has a long label.
    std::string text = timed_line + "running railcar up 6 5 7\n";
    for (int i = 0; i < 13; ++i) {
        const std::string start = format_time(8 * 60 + 40 * i);
        text += "train D" + std::to_string(i) + " down steam\n Alpha dep " + start + "\n Delta\n";
        text += "train U" + std::to_string(i) + " up railcar" +
                (i == 12 ? " label Last train, connects with 18:40 bus" : "") + "\n Delta dep " + start + "\n Alpha\n";
    }
    auto result = parse(text);
    CHECK(result.problems.empty());
    const pdf::Document doc = print_working_timetable(result.timetable);
    CHECK_ON_PAGE(doc);
    auto counts = text_counts(doc);
    CHECK(doc.pages.size() == 1);
    CHECK(counts["Down trains"] == 1 && counts["Up trains"] == 1);
    CHECK(counts["Last"] == 1 && counts["connects"] == 1 && counts["bus"] == 1);

    // The label's lines sit in its column, one under another.
    std::vector<const pdf::Text*> lines;
    const pdf::Text* code = nullptr;
    for (const pdf::Text& t : doc.pages[0].texts) {
        if (t.text == "U12") code = &t;
        if (t.text == "Last" || t.text == "train," || t.text == "connects" || t.text == "with" || t.text == "18:40" ||
            t.text == "bus") {
            lines.push_back(&t);
        }
    }
    CHECK(code != nullptr && lines.size() == 6);
    if (code && lines.size() == 6) {
        const double centre = code->x + pdf::text_width(code->font, code->size, code->text) / 2;
        for (std::size_t i = 0; i < lines.size(); ++i) {
            const pdf::Text& t = *lines[i];
            CHECK(std::fabs(t.x + pdf::text_width(t.font, t.size, t.text) / 2 - centre) < 0.01);
            if (i > 0) CHECK(t.y > lines[i - 1]->y);
        }
    }
}

// Parses line_text plus the given trains and describes the clashes, one per line.
std::string clashes_in(const std::string& trains) {
    auto result = parse(line_text + trains);
    std::string text;
    for (const auto& p : result.problems) text += "problem: " + p.message + "\n";
    if (!result.problems.empty()) return text;
    for (const Clash& clash : find_clashes(result.timetable)) text += describe_clash(result.timetable, clash) + "\n";
    return text;
}

void test_clashes() {
    // Alpha and Delta are the ends of the line and Gamma has a loop, so the
    // sections are Alpha to Gamma and Gamma to Delta. Beta Halt has no loop.
    const std::string down_d1 =
        "train D1 down\n"
        "  Alpha dep 10:00\n  Beta Halt pass 10:05\n  Gamma arr 10:10 dep 10:12\n  Delta arr 10:20\n";

    // Crossing at Gamma. The token takes 2 minutes to hand over unless the
    // line says otherwise, so the up train can't leave until 10:12.
    auto crossing = [&](const std::string& up_leaves) {
        return down_d1 + "train U1 up\n  Delta dep 09:55\n  Gamma arr 10:03 dep " + up_leaves +
               "\n  Beta Halt pass 10:16\n  Alpha arr 10:22\n";
    };
    CHECK_EQUAL(clashes_in(crossing("10:12")), "");
    CHECK_EQUAL(clashes_in(crossing("10:10")),
                "U1 enters the section between Alpha and Gamma at 10:10, the same minute D1 leaves it, but the "
                "token takes 2 minutes to hand over\n");
    CHECK_EQUAL(clashes_in(crossing("10:11")),
                "U1 enters the section between Alpha and Gamma at 10:11, only 1 minute after D1 leaves it at 10:10, "
                "but the token takes 2 minutes to hand over\n");
    CHECK_EQUAL(clashes_in("handover 0\n" + crossing("10:10")), "");
    CHECK_EQUAL(clashes_in("handover 5\n" + crossing("10:12")),
                "U1 enters the section between Alpha and Gamma at 10:12, only 2 minutes after D1 leaves it at 10:10, "
                "but the token takes 5 minutes to hand over\n");
    CHECK_EQUAL(clashes_in("handover 1\n" + crossing("10:10")),
                "U1 enters the section between Alpha and Gamma at 10:10, the same minute D1 leaves it, but the "
                "token takes 1 minute to hand over\n");
    // The same goes for a train following another in the same direction,
    // which takes the token after the one ahead has come out at the far end.
    CHECK_EQUAL(clashes_in(down_d1 + "train D8 down\n  Alpha dep 10:11\n  Beta Halt pass 10:16\n  Gamma arr 10:21\n"),
                "D8 enters the section between Alpha and Gamma at 10:11, only 1 minute after D1 leaves it at 10:10, "
                "but the token takes 2 minutes to hand over\n");
    CHECK_EQUAL(problems_with("handover 2\nhandover 3\nhandover\nhandover two\nhandover 2 minutes\n"),
                "8: handover is already given on line 7\n"
                "9: handover is already given on line 7\n"
                "10: handover is already given on line 7\n"
                "11: handover is already given on line 7\n");
    CHECK_EQUAL(problems_with("handover two\nhandover\n"),
                "7: handover needs the minutes it takes to hand a section's token from one train to the next, "
                "e.g. handover 2\n"
                "8: handover needs the minutes it takes to hand a section's token from one train to the next, "
                "e.g. handover 2\n");

    // Meeting head on between Alpha and Gamma.
    CHECK_EQUAL(clashes_in(down_d1 + "train U2 up\n"
                                     "  Delta dep 09:50\n  Gamma pass 10:02\n"
                                     "  Beta Halt arr 10:06 dep 10:07\n  Alpha arr 10:12\n"),
                "D1 and U2 are both between Alpha and Gamma from 10:02 to 10:10\n");

    // One train catching up with another going the same way; the one that
    // entered first is named first, whatever the order in the file.
    CHECK_EQUAL(clashes_in("train D2 down\n  Alpha dep 10:08\n  Beta Halt pass 10:11\n  Gamma arr 10:15\n" + down_d1),
                "D1 and D2 are both between Alpha and Gamma from 10:08 to 10:10\n");

    // A train passing Gamma leaves one section and enters the next in the
    // same minute, so it doesn't clash with a train that has just left the
    // section ahead of it, nor with one entering the section behind it.
    CHECK_EQUAL(clashes_in("train D3 down\n  Alpha dep 09:30\n  Beta Halt pass 09:35\n  Gamma pass 10:12\n"
                           "  Delta arr 10:30\n"
                           "train U3 up\n  Delta dep 09:40\n  Gamma arr 09:50 dep 09:51\n  Beta Halt pass 09:56\n"
                           "  Alpha arr 10:00\n"),
                "D3 and U3 are both between Alpha and Gamma from 09:51 to 10:00\n");
    CHECK_EQUAL(clashes_in(down_d1 + "train U4 up\n  Gamma dep 10:12\n  Beta Halt pass 10:16\n  Alpha arr 10:20\n"),
                "");

    // A train starting or terminating at Beta Halt is still in the section
    // between Alpha and Gamma.
    CHECK_EQUAL(clashes_in(down_d1 + "train U5 up\n  Beta Halt dep 10:04\n  Alpha arr 10:09\n"),
                "D1 and U5 are both between Alpha and Gamma from 10:04 to 10:09\n");
    CHECK_EQUAL(clashes_in(down_d1 + "train U6 up\n  Gamma dep 10:06\n  Beta Halt arr 10:09\n"),
                "D1 and U6 are both between Alpha and Gamma from 10:06 to 10:09\n");

    // A train that is in the section for no time at all still clashes with
    // one that is there either side of it.
    CHECK_EQUAL(clashes_in("train S1 down\n  Gamma dep 10:14\n  Delta arr 10:14\n" + down_d1),
                "D1 and S1 are both between Gamma and Delta at 10:14\n");

    // Several clashes come in order of when they begin, then down the line.
    CHECK_EQUAL(clashes_in(down_d1 + "train U7 up\n  Delta dep 10:00\n  Gamma arr 10:08 dep 10:09\n"
                                     "  Beta Halt pass 10:13\n  Alpha arr 10:18\n"
                                     "train D7 down\n  Gamma dep 09:00\n  Delta arr 10:01\n"),
                "D7 and U7 are both between Gamma and Delta from 10:00 to 10:01\n"
                "D1 and U7 are both between Alpha and Gamma from 10:09 to 10:10\n");

    // A train terminating at Beta Halt stays in the section until it goes
    // back as the train it forms, and the two don't clash with each other.
    const std::string halt_turn = "train T1 down\n  Alpha dep 10:00\n  Beta Halt arr 10:05 forms T2\n"
                                  "train T2 up\n  Beta Halt dep 10:20\n  Alpha arr 10:25\n"
                                  "train T3 up\n  Gamma dep 10:10\n  Beta Halt pass 10:13\n  Alpha arr 10:16\n";
    CHECK_EQUAL(clashes_in(halt_turn), "T1 and T3 are both between Alpha and Gamma from 10:10 to 10:16\n");
    std::string unlinked = halt_turn;
    unlinked.replace(unlinked.find(" forms T2"), 9, "");
    CHECK_EQUAL(clashes_in(unlinked), "");
}

const std::string turnround_line = timed_line + "running railcar up 6 5 7\nturnround steam 10\nturnround railcar 4\n";

// Parses turnround_line plus the given trains and describes the trains that
// leave too soon, or the problems, one per line.
std::string turnrounds_in(const std::string& trains) {
    auto result = parse(turnround_line + trains);
    std::string text;
    for (const auto& p : result.problems) text += std::to_string(p.line) + ": " + p.message + "\n";
    if (!result.problems.empty()) return text;
    for (const ShortTurnround& t : find_short_turnrounds(result.timetable)) {
        text += describe_turnround(result.timetable, t) + "\n";
    }
    return text;
}

void test_turnrounds() {
    // The railcar arrives at Delta at 09:48 and needs 4 minutes to change ends.
    auto railcar = [](const std::string& leaves) {
        return "train 1 down railcar\n  Alpha dep 09:30\n  Beta Halt pass\n  Gamma pass\n  Delta forms 2\n"
               "train 2 up railcar\n  Delta dep " + leaves + "\n  Alpha\n";
    };
    CHECK_EQUAL(turnrounds_in(railcar("09:52")), "");
    CHECK_EQUAL(turnrounds_in(railcar("09:50")),
                "2 leaves Delta at 09:50, only 2 minutes after 1 arrives there at 09:48 to form it, but railcar "
                "trains take 4 minutes to turn round\n");
    CHECK_EQUAL(turnrounds_in(railcar("09:48")),
                "2 leaves Delta at 09:48, the same minute 1 arrives there to form it, but railcar trains take 4 "
                "minutes to turn round\n");
    CHECK_EQUAL(turnrounds_in(railcar("09:40")), "2 leaves Delta at 09:40, before 1 arrives there at 09:48 to form it\n");

    // A steam train arriving at 09:21 needs 10 minutes to run round, whether
    // or not the train it forms has running times of its own.
    auto steam = [](const std::string& leaves) {
        return "train S1 down steam\n  Alpha dep 09:00\n  Beta Halt pass\n  Gamma pass\n  Delta forms S2\n"
               "train S2 up\n  Delta dep " + leaves + "\n  Gamma pass 09:45\n  Beta Halt pass 09:50\n"
               "  Alpha arr 09:55\n";
    };
    CHECK_EQUAL(turnrounds_in(steam("09:31")), "");
    CHECK_EQUAL(turnrounds_in(steam("09:30")),
                "S2 leaves Delta at 09:30, only 9 minutes after S1 arrives there at 09:21 to form it, but steam "
                "trains take 10 minutes to turn round\n");

    // Going on the same way needs no turnround, only for the train to be there.
    auto onward = [](const std::string& leaves) {
        return "train B1 down steam\n  Alpha dep 10:00\n  Beta Halt pass\n  Gamma arr 10:13 forms B2\n"
               "train B2 down steam\n  Gamma dep " + leaves + "\n  Delta\n";
    };
    CHECK_EQUAL(turnrounds_in(onward("10:13")), "");
    CHECK_EQUAL(turnrounds_in(onward("10:12")), "B2 leaves Gamma at 10:12, before B1 arrives there at 10:13 to form it\n");

    // Neither train has running times, so there is no turnround to allow.
    CHECK_EQUAL(turnrounds_in("train X1 down\n  Alpha dep 10:00\n  Beta Halt pass 10:05\n  Gamma pass 10:10\n"
                              "  Delta arr 10:15 forms X2\n"
                              "train X2 up\n  Delta dep 10:15\n  Gamma pass 10:20\n  Beta Halt pass 10:25\n"
                              "  Alpha arr 10:30\n"),
                "");

    // Lines 1 to 10 are turnround_line, so the trains start on line 11.
    CHECK_EQUAL(turnrounds_in("train 1 down steam\n Alpha dep 09:00\n Delta forms 9\n"),
                "13: there is no train 9 for train 1 to form\n");
    CHECK_EQUAL(turnrounds_in("train 1 down steam\n Alpha dep 09:00\n Delta forms 1\n"),
                "13: train 1 can't form itself\n");
    CHECK_EQUAL(turnrounds_in("train 1 down steam\n Alpha dep 09:00\n Delta forms 2\n"
                              "train 2 up steam\n Gamma dep 10:00\n Alpha\n"),
                "13: train 1 terminates at Delta, but 2, which it forms, starts at Gamma\n");
    CHECK_EQUAL(turnrounds_in("train 1 down steam\n Alpha dep 09:00\n Delta forms 3\n"
                              "train 2 down steam\n Alpha dep 09:30\n Delta forms 3\n"
                              "train 3 up steam\n Delta dep 11:00\n Alpha\n"),
                "16: train 3 is already formed by 1 on line 13\n");
    CHECK_EQUAL(turnrounds_in("train 1 down steam\n Alpha dep 09:00\n Gamma forms 2\n Delta\n"
                              "train 2 up steam\n Gamma dep 10:00\n Alpha\n"),
                "13: train 1 can only form another train where it terminates, at Delta\n");
    CHECK_EQUAL(turnrounds_in("train 1 down steam\n Alpha dep 09:00\n Delta forms\n"
                              "train 2 down steam\n Alpha dep 10:00\n Delta forms 3 forms 4\n"),
                "13: 'forms' needs the code of the train it goes on to work after it, e.g. forms 2T02\n"
                "16: 'forms' is given twice\n");
    CHECK_EQUAL(turnrounds_in("turnround diesel 5\nturnround Steam 5\nturnround steam\nturnround railcar four\n"),
                "11: there are no running times called diesel; the running times are steam and railcar\n"
                "12: the turnround for steam is already given on line 9\n"
                "13: turnround needs the name of the running times and the minutes a train takes to be ready to go "
                "back the other way, e.g. turnround steam 10\n"
                "14: turnround needs the name of the running times and the minutes a train takes to be ready to go "
                "back the other way, e.g. turnround steam 10\n");
    // Running times without a turnround are only a problem for a train that
    // goes back the other way, and only reported once.
    CHECK_EQUAL(problems_with_timed("train 1 down steam\n Alpha dep 09:00\n Delta forms 2\n"
                                    "train 2 up steam\n Delta dep 10:00\n Alpha forms 3\n"
                                    "train 3 down steam\n Alpha dep 11:00\n Gamma forms 4\n"
                                    "train 4 down steam\n Gamma dep 12:00\n Delta\n"),
                "10: steam needs a turnround time, e.g. turnround steam 10, for trains such as 1 that go back the "
                "other way as another train\n");
}

// Parses the line plus the given trains and describes the times there are
// too many trains at a station, or the problems, one per line.
std::string crowding_in(const std::string& line, const std::string& trains) {
    auto result = parse(line + trains);
    std::string text;
    for (const auto& p : result.problems) text += std::to_string(p.line) + ": " + p.message + "\n";
    if (!result.problems.empty()) return text;
    for (const Crowding& c : find_crowded_platforms(result.timetable)) {
        text += describe_crowding(result.timetable, c) + "\n";
    }
    return text;
}

void test_platforms() {
    // Without platforms given, Gamma has a loop and so 2, and the others 1.
    // A relief railcar arrives at Delta at 12:53 and stands there until it
    // goes back at 13:40, but train 9 arrives at 13:36.
    const std::string relief = "train R1 down railcar\n  Alpha dep 12:35\n  Beta Halt pass\n  Gamma pass\n"
                               "  Delta forms R2\n"
                               "train R2 up railcar\n  Delta dep 13:40\n  Alpha\n"
                               "train 9 down steam\n  Alpha dep 13:15\n  Beta Halt pass\n  Gamma pass\n  Delta";
    CHECK_EQUAL(crowding_in(turnround_line, relief + "\n"),
                "Delta has 1 platform, but R1 (forming R2) and 9 are standing there at 13:36\n");
    CHECK_EQUAL(crowding_in(turnround_line, relief + " forms 10\ntrain 10 up steam\n  Delta dep 13:50\n  Alpha\n"),
                "Delta has 1 platform, but R1 (forming R2) and 9 (forming 10) are standing there from 13:36 to "
                "13:40\n");
    std::string two_platforms = turnround_line;
    two_platforms.replace(two_platforms.find("station 6m Delta"), 16, "station 6m Delta platforms 2");
    CHECK_EQUAL(crowding_in(two_platforms, relief + "\n"), "");
    // Without forms, nothing says the railcar is still there.
    std::string unlinked = relief;
    unlinked.replace(unlinked.find("Delta forms R2"), 14, "Delta");
    CHECK_EQUAL(crowding_in(turnround_line, unlinked + "\n"), "");

    // Two trains can stand at Gamma, but not three. A train passing isn't
    // standing there.
    const std::string crossing = "train G1 down\n  Alpha dep 10:00\n  Beta Halt pass 10:05\n"
                                 "  Gamma arr 10:10 dep 10:30\n  Delta arr 10:40\n"
                                 "train G2 up\n  Delta dep 10:00\n  Gamma arr 10:10 dep 10:20\n"
                                 "  Beta Halt pass 10:25\n  Alpha arr 10:30\n";
    CHECK_EQUAL(crowding_in(line_text, crossing), "");
    CHECK_EQUAL(crowding_in(line_text, crossing + "train G3 down\n  Gamma dep 10:15\n  Delta arr 10:25\n"),
                "Gamma has 2 platforms, but G1, G2 and G3 are standing there at 10:15\n");
    CHECK_EQUAL(crowding_in(line_text, crossing + "train P3 down\n  Alpha dep 10:05\n  Beta Halt pass 10:10\n"
                                                  "  Gamma pass 10:15\n  Delta arr 10:25\n"),
                "");

    // A train leaving in the minute another arrives is still there with it.
    CHECK_EQUAL(crowding_in(line_text, "train E1 down\n  Gamma dep 10:00\n  Delta arr 10:10\n"
                                       "train E2 up\n  Delta dep 10:10\n  Gamma arr 10:20\n"),
                "Delta has 1 platform, but E1 and E2 are standing there at 10:10\n");
}

void test_checks() {
    std::ifstream in(HEADWAY_EXAMPLES_DIR "/sample-day.txt");
    auto sample = parse_timetable(in, HEADWAY_EXAMPLES_DIR "/sample-day.txt");
    const Checks clean = run_checks(sample.timetable);
    CHECK(!clean.any());
    CHECK(describe_problems(sample.timetable, clean).empty());
    std::string summary;
    for (const std::string& line : summarise_checks(sample.timetable, clean)) summary += line + "\n";
    CHECK_EQUAL(summary,
                "Turnrounds: checked 8 trains formed by another, and none leaves too soon\n"
                "Platforms: checked 5 stations, and none ever has more trains standing than platforms\n"
                "Single line: checked 3 sections, where trains cross 2 times, and found no clashes\n");

    // One of each, listed turnrounds first, then platforms, then the single line.
    auto result = parse(turnround_line +
                        "train 1 down railcar\n  Alpha dep 09:30\n  Beta Halt pass\n  Gamma pass\n  Delta forms 2\n"
                        "train 2 up railcar\n  Delta dep 09:50\n  Alpha\n"
                        "train 3 down steam\n  Alpha dep 09:28\n  Beta Halt pass\n  Gamma pass\n  Delta\n");
    CHECK(result.problems.empty());
    const Checks found = run_checks(result.timetable);
    CHECK(found.any());
    std::string problems;
    for (const std::string& p : describe_problems(result.timetable, found)) problems += p + "\n";
    CHECK_EQUAL(problems,
                "2 leaves Delta at 09:50, only 2 minutes after 1 arrives there at 09:48 to form it, but railcar "
                "trains take 4 minutes to turn round\n"
                "Delta has 1 platform, but 1 (forming 2) and 3 are standing there at 09:49\n"
                "3 and 1 are both between Alpha and Gamma from 09:30 to 09:41\n"
                "1 and 3 are both between Gamma and Delta from 09:41 to 09:48\n"
                "2 enters the section between Gamma and Delta at 09:50, only 1 minute after 3 leaves it at 09:49, "
                "but the token takes 2 minutes to hand over\n");
    summary.clear();
    for (const std::string& line : summarise_checks(result.timetable, found)) summary += line + "\n";
    CHECK_EQUAL(summary,
                "Turnrounds: checked 1 train formed by another, and 1 leaves too soon\n"
                "Platforms: checked 4 stations, and found 1 time with more trains standing than platforms\n"
                "Single line: checked 2 sections, where no trains cross, and found 3 clashes\n");
}

void test_example_file() {
    std::ifstream in(HEADWAY_EXAMPLES_DIR "/sample-day.txt");
    CHECK(in.good());
    auto result = parse_timetable(in, HEADWAY_EXAMPLES_DIR "/sample-day.txt");
    for (const auto& p : result.problems) std::cerr << "sample-day.txt:" << p.line << ": " << p.message << '\n';
    CHECK(result.problems.empty());
    CHECK(result.timetable.stations.size() == 5);
    CHECK(result.timetable.trains.size() == 11);
    CHECK(find_clashes(result.timetable).empty());
    CHECK(find_short_turnrounds(result.timetable).empty());
    CHECK(find_crowded_platforms(result.timetable).empty());
}

}  // namespace

int main() {
    test_times();
    test_stations();
    test_render();
    test_crossings();
    test_passing_times();
    test_no_trains();
    test_problems();
    test_worked_out_times();
    test_worked_out_problems();
    test_render_running_and_labels();
    test_include();
    test_include_problems();
    test_select_columns();
    test_print_parts_drop_empty_rows();
    test_wrap_words();
    test_print_wraps_labels();
    test_clashes();
    test_turnrounds();
    test_platforms();
    test_example_file();
    test_pdf_writer();
    test_print_sample();
    test_print_draft();
    test_checks();
    test_print_carries_over();
    test_print_long_line();
    if (failures > 0) {
        std::cerr << failures << " check(s) failed\n";
        return 1;
    }
    std::cout << "all tests passed\n";
    return 0;
}
