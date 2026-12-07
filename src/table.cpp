#include "table.hpp"

#include <algorithm>
#include <numeric>

namespace headway {

DirectionTable build_direction_table(const Timetable& tt, Direction direction) {
    DirectionTable table;
    table.direction = direction;

    std::vector<const Train*> trains;
    for (const Train& train : tt.trains) {
        if (train.direction == direction) trains.push_back(&train);
    }
    std::stable_sort(trains.begin(), trains.end(), [](const Train* a, const Train* b) {
        return a->calls.front().depart < b->calls.front().depart;
    });

    std::vector<std::size_t> order(tt.stations.size());
    std::iota(order.begin(), order.end(), std::size_t{0});
    if (direction == Direction::Up) std::reverse(order.begin(), order.end());
    table.from = tt.stations[order.front()].name;
    table.to = tt.stations[order.back()].name;

    for (const Train* train : trains) table.columns.push_back({train->code, train->running, train->label});
    if (trains.empty()) return table;

    // calls[t][s] is train t's call at station s, if it has one.
    std::vector<std::vector<const Call*>> calls(trains.size(), std::vector<const Call*>(tt.stations.size()));
    for (std::size_t t = 0; t < trains.size(); ++t) {
        for (const Call& call : trains[t]->calls) calls[t][call.station] = &call;
    }

    for (std::size_t s : order) {
        bool any_row = false;
        for (const char* kind : {"arr", "dep", "pass"}) {
            const std::string k = kind;
            std::vector<std::string> cells(trains.size());
            bool any = false;
            for (std::size_t t = 0; t < trains.size(); ++t) {
                const Call* call = calls[t][s];
                if (!call) continue;
                const std::optional<Time>& time = k == "arr" ? call->arrive : k == "dep" ? call->depart : call->pass;
                if (time) {
                    cells[t] = format_time(*time);
                    any = true;
                }
            }
            if (!any) continue;
            table.rows.push_back({s, k, cells});
            any_row = true;
        }
        if (!any_row) table.rows.push_back({s, "", std::vector<std::string>(trains.size())});
    }
    return table;
}

bool starts_station(const DirectionTable& table, std::size_t row) {
    return row == 0 || table.rows[row - 1].station != table.rows[row].station;
}

std::string direction_heading(Direction direction) {
    return direction == Direction::Down ? "Down trains" : "Up trains";
}

std::string no_trains_text(Direction direction) {
    return direction == Direction::Down ? "No down trains." : "No up trains.";
}

std::string timetable_subtitle(const Timetable& tt) {
    return tt.day.empty() ? "Working timetable" : "Working timetable: " + tt.day;
}

}  // namespace headway
