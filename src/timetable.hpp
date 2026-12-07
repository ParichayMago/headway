#pragma once

#include <cstddef>
#include <iosfwd>
#include <optional>
#include <string>
#include <vector>

namespace headway {

// Minutes after midnight.
using Time = int;

// Accepts "10:05", "9:05", "10.05" and "1005".
std::optional<Time> parse_time(const std::string& text);
std::string format_time(Time time);

// Mileages are held in chains (80 to the mile).
std::string format_mileage(int chains);

struct Station {
    std::string name;
    int chains = 0;
    bool loop = false;
    std::optional<int> stand;  // usual minutes a train stands here
    int line = 0;
};

enum class Direction { Down, Up };

// Minutes for each stretch of the line, in the order a train in that
// direction runs over them.
struct RunningTimes {
    std::string name;
    std::vector<int> down;
    std::vector<int> up;
    int down_line = 0;
    int up_line = 0;
};

struct Call {
    std::size_t station = 0;  // index into Timetable::stations
    std::optional<Time> arrive;
    std::optional<Time> depart;
    std::optional<Time> pass;
    int line = 0;
};

struct Train {
    std::string code;
    Direction direction = Direction::Down;
    std::string running;      // name of its RunningTimes; empty if typed out in full
    std::string label;        // the timetabler's own note for the column, such as ECS
    std::vector<Call> calls;  // every station from start to finish, with all times filled in
    int line = 0;
};

struct Timetable {
    std::string railway;
    std::string day;
    std::vector<Station> stations;  // in down order
    std::vector<RunningTimes> running;
    std::vector<Train> trains;  // in file order
};

struct Problem {
    int line = 0;
    std::string message;
};

struct ParseResult {
    Timetable timetable;
    std::vector<Problem> problems;  // sorted by line; empty if the timetable is usable
};

ParseResult parse_timetable(std::istream& in);

}  // namespace headway
