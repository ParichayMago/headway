#include "table.hpp"

#include "crossings.hpp"

#include <algorithm>
#include <numeric>
#include <sstream>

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

    // crosses[t][s] is the trains train t crosses at station s, in the order they get there.
    std::vector<std::vector<std::vector<std::string>>> crosses(
        trains.size(), std::vector<std::vector<std::string>>(tt.stations.size()));
    for (const Crossing& crossing : find_crossings(tt)) {
        const std::size_t ours = direction == Direction::Down ? crossing.down : crossing.up;
        const std::size_t theirs = direction == Direction::Down ? crossing.up : crossing.down;
        auto column = std::find(trains.begin(), trains.end(), &tt.trains[ours]);
        if (column == trains.end()) continue;
        crosses[static_cast<std::size_t>(column - trains.begin())][crossing.station].push_back(tt.trains[theirs].code);
    }

    for (std::size_t s : order) {
        std::vector<std::string> arrive(trains.size());
        std::vector<std::string> depart(trains.size());
        for (std::size_t t = 0; t < trains.size(); ++t) {
            const Call* call = calls[t][s];
            if (!call) continue;
            if (call->arrive) arrive[t] = format_time(*call->arrive);
            if (call->depart) depart[t] = format_time(*call->depart);
            if (call->pass) depart[t] = format_passing_time(*call->pass);
        }
        table.rows.push_back({s, "arr", arrive});
        table.rows.push_back({s, "dep", depart});
        // One row for each train crossed, for the train that crosses the most there.
        for (std::size_t k = 0;; ++k) {
            std::vector<std::string> crossed(trains.size());
            bool any = false;
            for (std::size_t t = 0; t < trains.size(); ++t) {
                if (k < crosses[t][s].size()) {
                    crossed[t] = crosses[t][s][k];
                    any = true;
                }
            }
            if (!any) break;
            table.rows.push_back({s, k == 0 ? "crosses" : "", crossed});
        }
    }
    return select_columns(table, 0, table.columns.size());
}

DirectionTable select_columns(const DirectionTable& table, std::size_t first, std::size_t end) {
    DirectionTable selected;
    selected.direction = table.direction;
    selected.from = table.from;
    selected.to = table.to;
    selected.columns.assign(table.columns.begin() + static_cast<std::ptrdiff_t>(first),
                            table.columns.begin() + static_cast<std::ptrdiff_t>(end));
    for (std::size_t r = 0; r < table.rows.size();) {
        const std::size_t station = table.rows[r].station;
        bool kept = false;
        for (; r < table.rows.size() && table.rows[r].station == station; ++r) {
            const auto& cells = table.rows[r].cells;
            std::vector<std::string> part(cells.begin() + static_cast<std::ptrdiff_t>(first),
                                          cells.begin() + static_cast<std::ptrdiff_t>(end));
            if (std::all_of(part.begin(), part.end(), [](const std::string& c) { return c.empty(); })) continue;
            selected.rows.push_back({station, table.rows[r].kind, std::move(part)});
            kept = true;
        }
        if (!kept) selected.rows.push_back({station, "", std::vector<std::string>(end - first)});
    }
    return selected;
}

std::string format_passing_time(Time time) {
    std::string text = format_time(time);
    text[2] = '/';
    return text;
}

bool starts_station(const DirectionTable& table, std::size_t row) {
    return row == 0 || table.rows[row - 1].station != table.rows[row].station;
}

std::vector<std::string> wrap_words(const std::string& text, double width, const Measure& measure) {
    std::vector<std::string> lines;
    std::istringstream in(text);
    std::string word;
    while (in >> word) {
        if (!lines.empty() && measure(lines.back() + " " + word) <= width) {
            lines.back() += " " + word;
        } else {
            lines.push_back(word);
        }
    }
    return lines;
}

double widest_word(const std::string& text, const Measure& measure) {
    double widest = 0;
    std::istringstream in(text);
    std::string word;
    while (in >> word) widest = std::max(widest, measure(word));
    return widest;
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
