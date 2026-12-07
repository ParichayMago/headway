#pragma once

#include "pdf.hpp"
#include "timetable.hpp"

#include <string>
#include <vector>

namespace headway {

// Lays the working timetable out on landscape A4 pages. When a direction has
// more trains than fit across a page, its table is split into parts that
// each repeat the station columns.
// Expects a timetable that parse_timetable accepted without problems.
//
// problems are those found by the checks that the day can be worked, each
// a sentence. While there are any, every page is marked as a draft not for
// use, and the problems are listed under the tables.
pdf::Document print_working_timetable(const Timetable& timetable, const std::vector<std::string>& problems = {});

}  // namespace headway
