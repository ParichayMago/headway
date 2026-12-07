#pragma once

#include "timetable.hpp"

#include <functional>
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
    std::string kind;         // "arr", "dep" or "crosses"; empty for a further crosses row, or if no
                              // train has a time there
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

// The table for just the columns from first to end, without the rows those
// trains have no times in. Every station keeps at least one row.
// Under a station's times come its crosses rows, giving the number of each
// train a train crosses there, one to a row.
DirectionTable select_columns(const DirectionTable& table, std::size_t first, std::size_t end);

// A passing time as written in a working timetable, in the dep row with a
// stroke: 08/35.
std::string format_passing_time(Time time);

// True for the first row of each station, which carries its mileage and name.
bool starts_station(const DirectionTable& table, std::size_t row);

// Splits text into lines no wider than width, breaking between words. A word
// wider than width gets a line to itself. measure gives the width of a piece
// of text, in the same units as width.
using Measure = std::function<double(const std::string&)>;
std::vector<std::string> wrap_words(const std::string& text, double width, const Measure& measure);

// The width of the widest word in text.
double widest_word(const std::string& text, const Measure& measure);

std::string direction_heading(Direction direction);  // "Down trains" or "Up trains"
std::string no_trains_text(Direction direction);     // "No down trains."
std::string timetable_subtitle(const Timetable& timetable);

}  // namespace headway
