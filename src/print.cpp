#include "print.hpp"

#include "table.hpp"

#include <algorithm>
#include <deque>

namespace headway {

namespace {

using pdf::Font;

constexpr double page_width = 841.89;  // A4 landscape, in points
constexpr double page_height = 595.28;
constexpr double margin = 36;

constexpr double title_size = 14;
constexpr double subtitle_size = 10;
constexpr double heading_size = 11;
constexpr double body_size = 11;
constexpr double small_size = 8.5;

constexpr double row_height = 15;
constexpr double small_row_height = 11;
constexpr double label_line_height = 10;
constexpr double cell_padding = 5;
constexpr double block_heading_height = 20;
constexpr double block_gap = 18;
constexpr double footer_height = 14;

constexpr double heavy_rule = 0.8;
constexpr double light_rule = 0.3;
constexpr double light_rule_gray = 0.55;
constexpr double shading_gray = 0.92;

const std::string mileage_heading = "Mileage";
const std::string station_heading = "Station";
const std::string loop_suffix = " (loop)";

const std::string draft_stamp = "DRAFT \xE2\x80\x93 NOT FOR USE";  // with an en dash
constexpr double stamp_size = 12;
constexpr double stamp_padding = 3;
constexpr double stamp_rule = 1.5;
constexpr double problem_size = 10;
constexpr double problem_line_height = 13;
constexpr double problem_gap = 4;
constexpr double problem_indent = 20;

// Baseline for text in a row of the given height starting at top.
double baseline(double top, double height, double size) { return top + (height + size * 0.72) / 2; }

// A part of one direction's table: the trains in a DirectionTable made for
// the part, and some or all of its rows.
struct Block {
    const DirectionTable* table = nullptr;
    std::size_t first_row = 0;
    std::size_t end_row = 0;
    bool continued = false;
};

class Printer {
public:
    Printer(const Timetable& tt, const std::vector<std::string>& problems) : tt_(tt), problems_(problems) {}

    pdf::Document run() {
        doc_.width = page_width;
        doc_.height = page_height;
        doc_.title = tt_.railway.empty() ? timetable_subtitle(tt_) : tt_.railway + " - " + timetable_subtitle(tt_);
        if (draft()) doc_.title = "DRAFT - " + doc_.title;

        tables_.push_back(build_direction_table(tt_, Direction::Down));
        tables_.push_back(build_direction_table(tt_, Direction::Up));
        measure_stub();

        std::vector<Block> blocks;
        for (const DirectionTable& table : tables_) split(table, blocks);

        double y = 0;
        for (const Block& block : blocks) {
            const double height = block_height(block);
            if (doc_.pages.empty() || (y + height > content_bottom() && y > content_top())) {
                start_page();
                y = content_top();
            }
            draw_block(block, y);
            y += height + block_gap;
        }
        if (draft()) draw_problems(y);
        add_footers();
        return std::move(doc_);
    }

private:
    const Timetable& tt_;
    const std::vector<std::string>& problems_;
    std::size_t problems_page_ = 0;  // where the list of problems starts
    pdf::Document doc_;
    std::vector<DirectionTable> tables_;
    std::deque<DirectionTable> parts_;  // each part's trains, with only the rows they use
    double mileage_width_ = 0;
    double station_width_ = 0;
    double kind_width_ = 0;

    pdf::Page& page() { return doc_.pages.back(); }
    bool draft() const { return !problems_.empty(); }

    void text(double x, double y, Font font, double size, const std::string& s) {
        if (!s.empty()) page().texts.push_back({x, y, font, size, s});
    }
    void text_right(double right, double y, Font font, double size, const std::string& s) {
        text(right - pdf::text_width(font, size, s), y, font, size, s);
    }
    void text_centred(double left, double width, double y, Font font, double size, const std::string& s) {
        text(left + (width - pdf::text_width(font, size, s)) / 2, y, font, size, s);
    }
    void line(double x1, double y1, double x2, double y2, double width, double gray = 0) {
        page().lines.push_back({x1, y1, x2, y2, width, gray});
    }

    double header_height() const { return (tt_.railway.empty() ? 0 : 18) + 22; }
    double content_top() const { return margin + header_height(); }
    double content_bottom() const { return page_height - margin - footer_height; }
    double stub_width() const { return mileage_width_ + station_width_ + kind_width_; }

    double station_name_width(const Station& station) const {
        return pdf::text_width(Font::Bold, body_size, station.name) +
               (station.loop ? pdf::text_width(Font::Regular, small_size, loop_suffix) : 0);
    }

    void measure_stub() {
        mileage_width_ = pdf::text_width(Font::Regular, small_size, mileage_heading);
        station_width_ = pdf::text_width(Font::Regular, small_size, station_heading);
        for (const Station& station : tt_.stations) {
            mileage_width_ =
                std::max(mileage_width_, pdf::text_width(Font::Regular, small_size, format_mileage(station.chains)));
            station_width_ = std::max(station_width_, station_name_width(station));
        }
        kind_width_ = std::max(pdf::text_width(Font::Regular, small_size, "arr"),
                               pdf::text_width(Font::Regular, small_size, "dep"));
        for (const DirectionTable& table : tables_) {
            for (const TableRow& row : table.rows) {
                kind_width_ = std::max(kind_width_, pdf::text_width(Font::Regular, small_size, row.kind));
            }
        }
        mileage_width_ += 2 * cell_padding;
        station_width_ += 2 * cell_padding + 4;
        kind_width_ += 2 * cell_padding;
    }

    static double column_width(const DirectionTable& table, std::size_t c) {
        const TableColumn& column = table.columns[c];
        double width = pdf::text_width(Font::Regular, body_size, "00:00");
        width = std::max(width, pdf::text_width(Font::Bold, body_size, column.code));
        width = std::max(width, pdf::text_width(Font::Regular, small_size, column.running));
        width = std::max(width, widest_word(column.label, measure_label));
        for (const TableRow& row : table.rows) {
            width = std::max(width, pdf::text_width(Font::Regular, body_size, row.cells[c]));
        }
        return width + 2 * cell_padding;
    }

    static double measure_label(const std::string& text) { return pdf::text_width(Font::Bold, small_size, text); }

    static std::vector<std::string> label_lines(const DirectionTable& table, std::size_t c) {
        return wrap_words(table.columns[c].label, column_width(table, c) - 2 * cell_padding, measure_label);
    }

    static bool any_running(const Block& b) {
        return std::any_of(b.table->columns.begin(), b.table->columns.end(),
                           [](const TableColumn& c) { return !c.running.empty(); });
    }
    // The most lines any train's label in the block wraps onto.
    static std::size_t label_line_count(const Block& b) {
        std::size_t lines = 0;
        for (std::size_t c = 0; c < b.table->columns.size(); ++c) {
            lines = std::max(lines, label_lines(*b.table, c).size());
        }
        return lines;
    }

    static double table_header_height(const Block& b) {
        const std::size_t label = label_line_count(b);
        return row_height + (any_running(b) ? small_row_height : 0) +
               (label > 0 ? label_line_height * static_cast<double>(label) + 2 : 0);
    }

    static double block_height(const Block& b) {
        if (b.table->columns.empty()) return block_heading_height + row_height;
        return block_heading_height + table_header_height(b) + row_height * static_cast<double>(b.end_row - b.first_row);
    }

    // Splits a direction's trains into as few parts as fit across the page,
    // sharing them out evenly, and its stations into as few parts as fit
    // down an empty page.
    void split(const DirectionTable& table, std::vector<Block>& blocks) {
        const std::size_t n = table.columns.size();
        if (n == 0) {
            blocks.push_back({&table, 0, 0, false});
            return;
        }
        std::vector<double> widths;
        for (std::size_t c = 0; c < n; ++c) widths.push_back(column_width(table, c));
        const double available = page_width - 2 * margin - stub_width();

        auto greedy = [&]() {
            std::vector<std::size_t> starts{0};
            double used = 0;
            for (std::size_t c = 0; c < n; ++c) {
                if (used + widths[c] > available && c > starts.back()) {
                    starts.push_back(c);
                    used = 0;
                }
                used += widths[c];
            }
            return starts;
        };
        std::vector<std::size_t> starts = greedy();
        const std::size_t parts = starts.size();
        std::vector<std::size_t> even;
        bool fits = true;
        for (std::size_t p = 0; p < parts; ++p) {
            even.push_back(p * n / parts);
            const std::size_t end = (p + 1) * n / parts;
            double used = 0;
            for (std::size_t c = p * n / parts; c < end; ++c) used += widths[c];
            if (used > available && end - p * n / parts > 1) fits = false;
        }
        if (fits) starts = even;

        // Rows are split only between stations, and only if the table won't fit down an empty page.
        for (std::size_t p = 0; p < starts.size(); ++p) {
            const DirectionTable& part =
                parts_.emplace_back(select_columns(table, starts[p], p + 1 < starts.size() ? starts[p + 1] : n));
            const Block probe{&part, 0, 0, p > 0};
            const double room = content_bottom() - content_top() - block_heading_height - table_header_height(probe);
            const auto max_rows = std::max<std::size_t>(1, static_cast<std::size_t>(room / row_height));
            std::size_t first_row = 0;
            bool continued = p > 0;
            while (first_row < part.rows.size()) {
                std::size_t end_row = first_row;
                std::size_t last_station_end = first_row;
                while (end_row < part.rows.size() && end_row - first_row < max_rows) {
                    ++end_row;
                    if (end_row == part.rows.size() || starts_station(part, end_row)) last_station_end = end_row;
                }
                if (end_row < part.rows.size() && last_station_end > first_row) end_row = last_station_end;
                blocks.push_back({&part, first_row, end_row, continued});
                first_row = end_row;
                continued = true;
            }
        }
    }

    void start_page() {
        doc_.pages.emplace_back();
        double y = margin;
        if (!tt_.railway.empty()) {
            text(margin, y + title_size, Font::Bold, title_size, tt_.railway);
            y += 18;
        }
        text(margin, y + subtitle_size + 2, Font::Regular, subtitle_size, timetable_subtitle(tt_));
        line(margin, y + 18, page_width - margin, y + 18, heavy_rule);
        if (draft()) draw_stamp();
    }

    // A boxed stamp at the top right of the page, above the rule under the
    // header even when there is no railway name to make the header taller.
    void draw_stamp() {
        const double width = pdf::text_width(Font::Bold, stamp_size, draft_stamp) + 2 * stamp_padding;
        const double right = page_width - margin;
        const double left = right - width;
        const double top = margin;
        const double text_baseline = top + stamp_size;
        const double bottom = text_baseline + stamp_padding;
        text(left + stamp_padding, text_baseline, Font::Bold, stamp_size, draft_stamp);
        line(left, top, right, top, stamp_rule);
        line(left, bottom, right, bottom, stamp_rule);
        line(left, top, left, bottom, stamp_rule);
        line(right, top, right, bottom, stamp_rule);
    }

    static std::vector<std::string> problem_lines(const std::string& problem) {
        return wrap_words(problem, page_width - 2 * margin - problem_indent,
                          [](const std::string& s) { return pdf::text_width(Font::Regular, problem_size, s); });
    }

    // Lists the problems under the tables, starting at y, numbered so the
    // footer can point to them, and going on to further pages as needed.
    void draw_problems(double y) {
        bool started = false;
        for (std::size_t i = 0; i < problems_.size(); ++i) {
            const std::vector<std::string> lines = problem_lines(problems_[i]);
            const double height = problem_line_height * static_cast<double>(lines.size()) + problem_gap;
            const double heading = started ? 0 : block_heading_height;
            if (y + heading + height > content_bottom() && y > content_top()) {
                start_page();
                y = content_top();
                if (started) {
                    problems_heading(y, true);
                    y += block_heading_height;
                }
            }
            if (!started) {
                problems_page_ = doc_.pages.size() - 1;
                problems_heading(y, false);
                y += block_heading_height;
                started = true;
            }
            const double first_baseline = baseline(y, problem_line_height, problem_size);
            text(margin, first_baseline, Font::Bold, problem_size, std::to_string(i + 1) + ".");
            for (std::size_t l = 0; l < lines.size(); ++l) {
                text(margin + problem_indent, first_baseline + problem_line_height * static_cast<double>(l),
                     Font::Regular, problem_size, lines[l]);
            }
            y += height;
        }
    }

    void problems_heading(double top, bool continued) {
        const std::string heading = "Problems to put right before this timetable is used";
        text(margin, top + heading_size + 2, Font::Bold, heading_size, heading);
        if (continued) {
            text(margin + pdf::text_width(Font::Bold, heading_size, heading), top + heading_size + 2, Font::Regular,
                 heading_size, "  (continued)");
        }
    }

    void add_footers() {
        const std::size_t count = doc_.pages.size();
        for (std::size_t p = 0; p < count; ++p) {
            const std::string label = "Page " + std::to_string(p + 1) + " of " + std::to_string(count);
            const double width = pdf::text_width(Font::Regular, small_size, label);
            doc_.pages[p].texts.push_back(
                {page_width - margin - width, page_height - margin, Font::Regular, small_size, label});
            if (draft()) {
                const std::size_t n = problems_.size();
                const std::string problems = n == 1 ? "problem" : std::to_string(n) + " problems";
                const std::string draft = "Draft: not for use until the " + problems + " listed on page " +
                                          std::to_string(problems_page_ + 1) + (n == 1 ? " is" : " are") +
                                          " put right";
                doc_.pages[p].texts.push_back({margin, page_height - margin, Font::Bold, small_size, draft});
            }
        }
    }

    void draw_block(const Block& b, double top) {
        const DirectionTable& table = *b.table;
        const double x0 = margin;

        // Heading, e.g. "Down trains  Wellsbridge to Highmoor (continued)".
        const double heading_y = top + heading_size + 2;
        const std::string heading = direction_heading(table.direction);
        text(x0, heading_y, Font::Bold, heading_size, heading);
        std::string route = "   " + table.from + " to " + table.to + (b.continued ? "  (continued)" : "");
        text(x0 + pdf::text_width(Font::Bold, heading_size, heading), heading_y, Font::Regular, heading_size, route);

        const double table_top = top + block_heading_height;
        if (table.columns.empty()) {
            text(x0, baseline(table_top, row_height, body_size), Font::Regular, body_size,
                 no_trains_text(table.direction));
            return;
        }

        const double mileage_x = x0;
        const double station_x = mileage_x + mileage_width_;
        const double kind_x = station_x + station_width_;
        std::vector<double> column_x;
        std::vector<double> column_w;
        double x = kind_x + kind_width_;
        for (std::size_t c = 0; c < table.columns.size(); ++c) {
            column_x.push_back(x);
            column_w.push_back(column_width(table, c));
            x += column_w.back();
        }
        const double x1 = x;
        const double header_bottom = table_top + table_header_height(b);
        const double table_bottom = header_bottom + row_height * static_cast<double>(b.end_row - b.first_row);

        // Shade alternate stations, counting from the start of the line so the
        // shading matches between parts of the same table.
        double y = header_bottom;
        for (std::size_t r = b.first_row; r < b.end_row;) {
            std::size_t end = r + 1;
            while (end < b.end_row && !starts_station(table, end)) ++end;
            const double height = row_height * static_cast<double>(end - r);
            if (table.rows[r].station % 2 == 1) page().rects.push_back({x0, y, x1 - x0, height, shading_gray});
            if (r > b.first_row) line(x0, y, x1, y, light_rule, light_rule_gray);
            y += height;
            r = end;
        }

        // Header.
        const double code_y = baseline(table_top, row_height, body_size);
        text_right(station_x - cell_padding, code_y, Font::Regular, small_size, mileage_heading);
        text(station_x + cell_padding, code_y, Font::Regular, small_size, station_heading);
        double sub_top = table_top + row_height;
        const bool running = any_running(b);
        for (std::size_t i = 0; i < column_x.size(); ++i) {
            const TableColumn& column = table.columns[i];
            text_centred(column_x[i], column_w[i], code_y, Font::Bold, body_size, column.code);
            double t = sub_top;
            if (running) {
                text_centred(column_x[i], column_w[i], baseline(t, small_row_height, small_size) - 1, Font::Regular,
                             small_size, column.running);
                t += small_row_height;
            }
            for (const std::string& line : label_lines(table, i)) {
                text_centred(column_x[i], column_w[i], baseline(t, label_line_height, small_size), Font::Bold,
                             small_size, line);
                t += label_line_height;
            }
        }

        // Rows.
        y = header_bottom;
        for (std::size_t r = b.first_row; r < b.end_row; ++r, y += row_height) {
            const TableRow& row = table.rows[r];
            const Station& station = tt_.stations[row.station];
            const double body_y = baseline(y, row_height, body_size);
            if (r == b.first_row || starts_station(table, r)) {
                text_right(station_x - cell_padding, body_y, Font::Regular, small_size, format_mileage(station.chains));
                text(station_x + cell_padding, body_y, Font::Bold, body_size, station.name);
                if (station.loop) {
                    text(station_x + cell_padding + pdf::text_width(Font::Bold, body_size, station.name), body_y,
                         Font::Regular, small_size, loop_suffix);
                }
            }
            text(kind_x + cell_padding, body_y, Font::Regular, small_size, row.kind);
            for (std::size_t i = 0; i < column_x.size(); ++i) {
                text_centred(column_x[i], column_w[i], body_y, Font::Regular, body_size,
                             row.cells[i]);
            }
        }

        // Rules: a box round the table, a heavy rule under the header and
        // after the station columns, and light rules between trains.
        line(x0, table_top, x1, table_top, heavy_rule);
        line(x0, header_bottom, x1, header_bottom, heavy_rule);
        line(x0, table_bottom, x1, table_bottom, heavy_rule);
        line(x0, table_top, x0, table_bottom, heavy_rule);
        line(x1, table_top, x1, table_bottom, heavy_rule);
        line(kind_x + kind_width_, table_top, kind_x + kind_width_, table_bottom, heavy_rule);
        for (std::size_t i = 1; i < column_x.size(); ++i) {
            line(column_x[i], table_top, column_x[i], table_bottom, light_rule, light_rule_gray);
        }
    }
};

}  // namespace

pdf::Document print_working_timetable(const Timetable& timetable, const std::vector<std::string>& problems) {
    return Printer(timetable, problems).run();
}

}  // namespace headway
