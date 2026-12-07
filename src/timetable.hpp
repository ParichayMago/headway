#pragma once

#include <cstddef>
#include <functional>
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
    int platforms = 1;         // as given, or 2 with a loop and 1 without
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
    std::optional<int> turnround;  // minutes for a train to be ready to go back the other way
    int turnround_line = 0;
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
    std::optional<std::size_t> forms;  // index into Timetable::trains of the train it goes on to work
    int forms_line = 0;
};

struct Timetable {
    std::string railway;
    std::string day;
    std::vector<Station> stations;  // in down order
    std::vector<RunningTimes> running;
    std::vector<Train> trains;  // in file order
    int handover = 2;           // minutes to hand a section's token from one train to the next
    int handover_line = 0;      // where handover was given; 0 if it wasn't
};

struct Problem {
    std::string file;  // the file it's in, as passed to parse_timetable or written after include
    int line = 0;      // 0 if it isn't about any one line
    std::string message;
};

struct ParseResult {
    Timetable timetable;
    std::vector<Problem> problems;  // in the order the lines were read; empty if the timetable is usable
};

// Returns the contents of the file at path, or nothing if it can't be read.
using FileReader = std::function<std::optional<std::string>(const std::string& path)>;
std::optional<std::string> read_file(const std::string& path);

// Reads a timetable from in. name is the file it came from: it is used in
// problems, and files named by include lines are looked for relative to its
// folder. The line numbers kept in the timetable itself count across all the
// files read, in the order they were read.
ParseResult parse_timetable(std::istream& in, const std::string& name = "", const FileReader& read = read_file);

}  // namespace headway
