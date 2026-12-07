#pragma once

#include "timetable.hpp"

#include <cstddef>
#include <string>
#include <vector>

namespace headway {

// Trains can pass one another only at stations with a loop and at the two
// ends of the line. Between those places the line is a single section worked
// by one token, so only one train may be in it at a time, whichever way it is
// heading, and the token takes Timetable::handover minutes to pass from one
// train to the next. A train is in a section from when it leaves the station
// at one end (or where it starts, if that is in the section) until it reaches
// the other end (or where it terminates, or, if it forms another train
// there, until that train leaves). A train and the one it forms are never
// counted as clashing with each other.
struct Clash {
    enum class Kind {
        Together,      // both trains are in the section from `from` to `to`
        TooSoonAfter,  // first leaves the section at `from` and second enters it at `to`, too soon after
    };
    Kind kind = Kind::Together;
    std::size_t first = 0;   // index into Timetable::trains of the train in the section first
    std::size_t second = 0;  // and of the one that entered it after
    std::size_t from_station = 0;  // the section's ends, as indexes into Timetable::stations, in down order
    std::size_t to_station = 0;
    Time from = 0;
    Time to = 0;
};

// Expects a timetable that parse_timetable accepted without problems. The
// clashes come in order of when the second train enters the section, then
// down the line.
std::vector<Clash> find_clashes(const Timetable& timetable);

// The number of sections the line is divided into.
std::size_t count_sections(const Timetable& timetable);

// e.g. "2T01 and 2T02 are both between Millford and Kings Barton from 10:20 to 10:24"
std::string describe_clash(const Timetable& timetable, const Clash& clash);

}  // namespace headway
