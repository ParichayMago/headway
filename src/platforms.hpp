#pragma once

#include "timetable.hpp"

#include <cstddef>
#include <string>
#include <vector>

namespace headway {

// A time when more trains are standing at a station than it has platforms.
// A train stands at a station from when it arrives until it leaves. One that
// terminates and forms another train stands there until that train leaves;
// one that terminates without, or starts without being formed by another, is
// only counted for the minute it arrives or leaves. Trains passing aren't
// counted.
struct Crowding {
    std::size_t station = 0;  // index into Timetable::stations
    Time from = 0;            // the first and last minutes there are too many trains
    Time to = 0;
    std::vector<std::size_t> trains;  // indexes into Timetable::trains, in the order they arrive
};

// Expects a timetable that parse_timetable accepted without problems. The
// results come in order of when they begin, then down the line.
std::vector<Crowding> find_crowded_platforms(const Timetable& timetable);

// e.g. "Tarn Head has 1 platform, but 2R01 (forming 2R02) and 9 are standing
// there from 13:36 to 13:40"
std::string describe_crowding(const Timetable& timetable, const Crowding& crowding);

}  // namespace headway
