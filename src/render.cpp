#include "render.hpp"

#include <algorithm>
#include <numeric>
#include <sstream>

namespace headway {

namespace {

struct Row {
    std::string mileage;
    std::string station;
    std::string kind;
    std::vector<std::string> cells;
};

std::string pad_right(const std::string& text, std::size_t width) {
    return text.size() >= width ? text : text + std::string(width - text.size(), ' ');
}

std::string pad_left(const std::string& text, std::size_t width) {
    return text.size() >= width ? text : std::string(width - text.size(), ' ') + text;
}

std::string trim_right(std::string text) {
    text.erase(text.find_last_not_of(' ') + 1);
    return text;
}

std::string station_label(const Station& station) {
    return station.loop ? station.name + " (loop)" : station.name;
}

void render_direction(std::ostringstream& out, const Timetable& tt, Direction direction) {
    const bool down = direction == Direction::Down;

    std::vector<const Train*> trains;
    for (const Train& train : tt.trains) {
        if (train.direction == direction) trains.push_back(&train);
    }
    std::stable_sort(trains.begin(), trains.end(), [](const Train* a, const Train* b) {
        return a->calls.front().depart < b->calls.front().depart;
    });

    std::vector<std::size_t> order(tt.stations.size());
    std::iota(order.begin(), order.end(), std::size_t{0});
    if (!down) std::reverse(order.begin(), order.end());

    out << (down ? "DOWN TRAINS" : "UP TRAINS") << "  " << tt.stations[order.front()].name << " to "
        << tt.stations[order.back()].name << "\n\n";
    if (trains.empty()) {
        out << (down ? "No down trains.\n" : "No up trains.\n");
        return;
    }

    // calls[t][s] is train t's call at station s, if it has one.
    std::vector<std::vector<const Call*>> calls(trains.size(), std::vector<const Call*>(tt.stations.size()));
    for (std::size_t t = 0; t < trains.size(); ++t) {
        for (const Call& call : trains[t]->calls) calls[t][call.station] = &call;
    }

    std::vector<Row> rows;
    for (std::size_t s : order) {
        const Station& station = tt.stations[s];
        bool first = true;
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
            rows.push_back({first ? format_mileage(station.chains) : "", first ? station_label(station) : "", k,
                            cells});
            first = false;
        }
        if (first) {
            rows.push_back({format_mileage(station.chains), station_label(station), "",
                            std::vector<std::string>(trains.size())});
        }
    }

    const std::string mileage_heading = "Mileage";
    const std::string station_heading = "Station";
    std::size_t mileage_width = mileage_heading.size();
    std::size_t station_width = station_heading.size();
    for (const Row& row : rows) {
        mileage_width = std::max(mileage_width, row.mileage.size());
        station_width = std::max(station_width, row.station.size());
    }
    const std::size_t kind_width = 4;
    std::vector<std::size_t> cell_widths;
    for (const Train* train : trains) {
        cell_widths.push_back(std::max({std::size_t{5}, train->code.size(), train->running.size(), train->label.size()}));
    }

    auto line = [&](const std::string& mileage, const std::string& station, const std::string& kind,
                    const std::vector<std::string>& cells) {
        std::string text = pad_left(mileage, mileage_width) + "  " + pad_right(station, station_width) + "  " +
                           pad_right(kind, kind_width);
        for (std::size_t t = 0; t < cells.size(); ++t) text += "  " + pad_left(cells[t], cell_widths[t]);
        return trim_right(text);
    };

    std::vector<std::string> codes;
    std::vector<std::string> runnings;
    std::vector<std::string> labels;
    for (const Train* train : trains) {
        codes.push_back(train->code);
        runnings.push_back(train->running);
        labels.push_back(train->label);
    }
    auto any = [](const std::vector<std::string>& cells) {
        return std::any_of(cells.begin(), cells.end(), [](const std::string& c) { return !c.empty(); });
    };
    const std::string heading = line(mileage_heading, station_heading, "", codes);
    out << heading << '\n';
    if (any(runnings)) out << line("", "", "", runnings) << '\n';
    if (any(labels)) out << line("", "", "", labels) << '\n';
    out << std::string(heading.size(), '-') << '\n';
    for (const Row& row : rows) out << line(row.mileage, row.station, row.kind, row.cells) << '\n';
}

}  // namespace

std::string render_working_timetable(const Timetable& tt) {
    std::ostringstream out;
    if (!tt.railway.empty()) out << tt.railway << '\n';
    out << "Working timetable";
    if (!tt.day.empty()) out << ": " << tt.day;
    out << "\n\n";
    render_direction(out, tt, Direction::Down);
    out << '\n';
    render_direction(out, tt, Direction::Up);
    return out.str();
}

}  // namespace headway
