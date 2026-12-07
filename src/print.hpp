#pragma once

#include "pdf.hpp"
#include "timetable.hpp"

namespace headway {

// Lays the working timetable out on landscape A4 pages. When a direction has
// more trains than fit across a page, its table is split into parts that
// each repeat the station columns.
// Expects a timetable that parse_timetable accepted without problems.
pdf::Document print_working_timetable(const Timetable& timetable);

}  // namespace headway
