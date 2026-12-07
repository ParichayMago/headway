#pragma once

#include "timetable.hpp"

#include <cstddef>
#include <string>
#include <vector>

namespace headway {

// Trains can pass one another only at stations with a loop and at the two
// ends of the line. Between those places the line is a single section worked
// by one token, so only one train may be in it at a time, whichever way it is
// heading. A train is in a section from when it leaves the station at one end
// (or where it starts, if that is in the section) until it reaches the other
// end (or where it terminates). A train handing over at a station in the same
// minute another leaves it is not a clash.
struct Clash {
    std::size_t first = 0;   // index into Timetable::trains of the train that entered the section first
    std::size_t second = 0;  // and of the one that entered it while the first was still there
    std::size_t from_station = 0;  // the section's ends, as indexes into Timetable::stations, in down order
    std::size_t to_station = 0;
    Time from = 0;  // when both trains are in the section
    Time to = 0;
};

// Expects a timetable that parse_timetable accepted without problems. The
// clashes come in order of when they begin, then down the line.
std::vector<Clash> find_clashes(const Timetable& timetable);

// e.g. "2T01 and 2T02 are both between Millford and Kings Barton from 10:20 to 10:24"
std::string describe_clash(const Timetable& timetable, const Clash& clash);

}  // namespace headway
