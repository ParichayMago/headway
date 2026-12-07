#pragma once

#include "timetable.hpp"

#include <string>
#include <vector>

namespace headway {

// One direction of the working timetable, laid out as rows and columns but
// not yet formatted for any particular output.

struct TableColumn {
    std::string code;
    std::string running;
    std::string label;
};

struct TableRow {
    std::size_t station = 0;  // index into Timetable::stations
    std::string kind;         // "arr", "dep", "pass", or empty if no train has a time there
    std::vector<std::string> cells;
};

struct DirectionTable {
    Direction direction = Direction::Down;
    std::string from;
    std::string to;
    std::vector<TableColumn> columns;  // in the order the trains are printed
    std::vector<TableRow> rows;        // a station's rows are together, in the order trains reach them
};

DirectionTable build_direction_table(const Timetable& timetable, Direction direction);

// True for the first row of each station, which carries its mileage and name.
bool starts_station(const DirectionTable& table, std::size_t row);

std::string direction_heading(Direction direction);  // "Down trains" or "Up trains"
std::string no_trains_text(Direction direction);     // "No down trains."
std::string timetable_subtitle(const Timetable& timetable);

}  // namespace headway
