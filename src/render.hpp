#pragma once

#include "timetable.hpp"

#include <string>

namespace headway {

// Expects a timetable that parse_timetable accepted without problems.
std::string render_working_timetable(const Timetable& timetable);

}  // namespace headway
