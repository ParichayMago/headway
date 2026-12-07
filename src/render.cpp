#include "render.hpp"

#include "table.hpp"

#include <algorithm>
#include <cctype>
#include <sstream>

namespace headway {

namespace {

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

std::string upper(std::string text) {
    for (char& c : text) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    return text;
}

double characters(const std::string& text) { return static_cast<double>(text.size()); }

std::string station_label(const Station& station) {
    return station.loop ? station.name + " (loop)" : station.name;
}

void render_direction(std::ostringstream& out, const Timetable& tt, Direction direction) {
    const DirectionTable table = build_direction_table(tt, direction);

    out << upper(direction_heading(direction)) << "  " << table.from << " to " << table.to << "\n\n";
    if (table.columns.empty()) {
        out << no_trains_text(direction) << '\n';
        return;
    }

    const std::string mileage_heading = "Mileage";
    const std::string station_heading = "Station";
    std::size_t mileage_width = mileage_heading.size();
    std::size_t station_width = station_heading.size();
    for (const TableRow& row : table.rows) {
        const Station& station = tt.stations[row.station];
        mileage_width = std::max(mileage_width, format_mileage(station.chains).size());
        station_width = std::max(station_width, station_label(station).size());
    }
    std::size_t kind_width = 4;
    for (const TableRow& row : table.rows) kind_width = std::max(kind_width, row.kind.size());
    std::vector<std::size_t> cell_widths;
    for (const TableColumn& column : table.columns) {
        cell_widths.push_back(
            std::max({std::size_t{5}, column.code.size(), column.running.size(),
                      static_cast<std::size_t>(widest_word(column.label, characters))}));
    }
    for (const TableRow& row : table.rows) {
        for (std::size_t t = 0; t < row.cells.size(); ++t) {
            cell_widths[t] = std::max(cell_widths[t], row.cells[t].size());
        }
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
    std::vector<std::vector<std::string>> labels;
    std::size_t label_lines = 0;
    for (const TableColumn& column : table.columns) {
        codes.push_back(column.code);
        runnings.push_back(column.running);
        labels.push_back(wrap_words(column.label, static_cast<double>(cell_widths[labels.size()]), characters));
        label_lines = std::max(label_lines, labels.back().size());
    }
    auto any = [](const std::vector<std::string>& cells) {
        return std::any_of(cells.begin(), cells.end(), [](const std::string& c) { return !c.empty(); });
    };
    const std::string heading = line(mileage_heading, station_heading, "", codes);
    out << heading << '\n';
    if (any(runnings)) out << line("", "", "", runnings) << '\n';
    for (std::size_t l = 0; l < label_lines; ++l) {
        std::vector<std::string> cells;
        for (const auto& label : labels) cells.push_back(l < label.size() ? label[l] : "");
        out << line("", "", "", cells) << '\n';
    }
    out << std::string(heading.size(), '-') << '\n';
    for (std::size_t r = 0; r < table.rows.size(); ++r) {
        const TableRow& row = table.rows[r];
        const Station& station = tt.stations[row.station];
        const bool first = starts_station(table, r);
        out << line(first ? format_mileage(station.chains) : "", first ? station_label(station) : "", row.kind,
                    row.cells)
            << '\n';
    }
}

}  // namespace

std::string render_working_timetable(const Timetable& tt) {
    std::ostringstream out;
    if (!tt.railway.empty()) out << tt.railway << '\n';
    out << timetable_subtitle(tt) << "\n\n";
    render_direction(out, tt, Direction::Down);
    out << '\n';
    render_direction(out, tt, Direction::Up);
    return out.str();
}

}  // namespace headway
