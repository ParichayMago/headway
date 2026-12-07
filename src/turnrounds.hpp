#pragma once

#include "timetable.hpp"

#include <cstddef>
#include <string>
#include <vector>

namespace headway {

// A train that leaves too soon after the train forming it arrives: before it
// arrives at all or, when it goes back the other way, sooner than the
// turnround time for the arriving train's running times (or, if it has none
// named, the formed train's).
struct ShortTurnround {
    std::size_t arriving = 0;  // index into Timetable::trains
    std::size_t formed = 0;
    Time arrives = 0;
    Time leaves = 0;
    std::string running;  // whose turnround applies; empty if none does
    int needed = 0;       // minutes the turnround takes; 0 if none applies
};

// Expects a timetable that parse_timetable accepted without problems. The
// results come in order of when the formed train leaves.
std::vector<ShortTurnround> find_short_turnrounds(const Timetable& timetable);

// e.g. "1T06 leaves Highmoor at 12:32, only 2 minutes after 1T05 arrives there
// at 12:30 to form it, but railcar trains take 4 minutes to turn round"
std::string describe_turnround(const Timetable& timetable, const ShortTurnround& turnround);

}  // namespace headway
