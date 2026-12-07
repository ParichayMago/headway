#pragma once

#include "clashes.hpp"
#include "platforms.hpp"
#include "timetable.hpp"
#include "turnrounds.hpp"

#include <string>
#include <vector>

namespace headway {

// What the checks that the day can be worked found. None of these stop the
// timetable being printed.
struct Checks {
    std::vector<ShortTurnround> turnrounds;
    std::vector<Crowding> crowdings;
    std::vector<Clash> clashes;

    bool any() const { return !turnrounds.empty() || !crowdings.empty() || !clashes.empty(); }
};

// Expects a timetable that parse_timetable accepted without problems.
Checks run_checks(const Timetable& timetable);

// A sentence for each problem found: turnrounds first, then platforms, then
// the single line.
std::vector<std::string> describe_problems(const Timetable& timetable, const Checks& checks);

// A line for each check saying what it looked at and what it found, e.g.
// "Platforms: checked 5 stations, and none ever has more trains standing than platforms".
std::vector<std::string> summarise_checks(const Timetable& timetable, const Checks& checks);

}  // namespace headway
