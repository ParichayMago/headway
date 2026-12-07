#pragma once

#include "timetable.hpp"

#include <cstddef>
#include <vector>

namespace headway {

// A down train and an up train passing each other at a station: both run
// through it, neither starting nor terminating there, and both are there in
// the same minute, whether standing or passing.
struct Crossing {
    std::size_t station = 0;  // index into Timetable::stations
    std::size_t down = 0;     // indexes into Timetable::trains
    std::size_t up = 0;
};

// Expects a timetable that parse_timetable accepted without problems. The
// crossings come in order down the line, then of when the down train gets
// to the station, then of when the up train does.
std::vector<Crossing> find_crossings(const Timetable& timetable);

}  // namespace headway
