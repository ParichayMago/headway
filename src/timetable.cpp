#include "timetable.hpp"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <istream>
#include <map>
#include <regex>
#include <sstream>

namespace headway {

namespace {

std::vector<std::string> words_of(const std::string& line) {
    std::istringstream in(line);
    std::vector<std::string> words;
    std::string word;
    while (in >> word) words.push_back(word);
    return words;
}

std::string join_words(const std::vector<std::string>& words, std::size_t from, std::size_t to) {
    std::string joined;
    for (std::size_t i = from; i < to; ++i) {
        if (!joined.empty()) joined += ' ';
        joined += words[i];
    }
    return joined;
}

// Station names match regardless of case; spacing is already normalised by words_of.
std::string fold(const std::string& name) {
    std::string folded = name;
    for (char& c : folded) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return folded;
}

bool all_digits(const std::string& text) {
    return !text.empty() &&
           std::all_of(text.begin(), text.end(), [](unsigned char c) { return std::isdigit(c) != 0; });
}

// Reads a mileage such as "4m40ch", "4m 40ch" or "9m" starting at words[i],
// advancing i past it.
std::optional<int> read_mileage(const std::vector<std::string>& words, std::size_t& i) {
    static const std::regex miles_and_chains(R"(^(\d+)m(?:(\d{1,2})ch?)?$)");
    static const std::regex chains_only(R"(^(\d{1,2})ch?$)");
    std::smatch m;
    if (i >= words.size() || !std::regex_match(words[i], m, miles_and_chains)) return std::nullopt;
    int miles = std::stoi(m[1].str());
    int chains = 0;
    ++i;
    if (m[2].matched) {
        chains = std::stoi(m[2].str());
    } else if (i < words.size() && std::regex_match(words[i], m, chains_only)) {
        chains = std::stoi(m[1].str());
        ++i;
    }
    if (chains >= 80) return std::nullopt;
    return miles * 80 + chains;
}

bool is_time_keyword(const std::string& word) {
    return word == "arr" || word == "dep" || word == "pass";
}

const char* direction_name(Direction d) { return d == Direction::Down ? "down" : "up"; }

struct Event {
    const char* kind;
    Time time;
};

std::vector<Event> events_of(const Call& call) {
    std::vector<Event> events;
    if (call.arrive) events.push_back({"arr", *call.arrive});
    if (call.pass) events.push_back({"pass", *call.pass});
    if (call.depart) events.push_back({"dep", *call.depart});
    return events;
}

std::string describe(const Event& e, const std::string& station, bool conditional) {
    std::string kind = e.kind;
    std::string verb;
    if (kind == "arr") verb = conditional ? "arrive at " : "arrives at ";
    else if (kind == "dep") verb = conditional ? "depart " : "departs ";
    else verb = conditional ? "pass " : "passes ";
    return verb + station + " at " + format_time(e.time);
}

class Parser {
public:
    ParseResult run(std::istream& in) {
        std::string raw;
        int line_no = 0;
        while (std::getline(in, raw)) {
            ++line_no;
            auto hash = raw.find('#');
            if (hash != std::string::npos) raw.erase(hash);
            auto words = words_of(raw);
            if (words.empty()) continue;
            parse_line(words, line_no);
        }
        check_stations();
        resolve_and_check_trains();
        std::stable_sort(result_.problems.begin(), result_.problems.end(),
                         [](const Problem& a, const Problem& b) { return a.line < b.line; });
        return std::move(result_);
    }

private:
    ParseResult result_;
    Timetable& tt_ = result_.timetable;
    bool in_train_ = false;
    int railway_line_ = 0;
    int day_line_ = 0;
    std::vector<bool> train_ok_;

    void problem(int line, std::string message) { result_.problems.push_back({line, std::move(message)}); }

    void parse_line(const std::vector<std::string>& words, int line) {
        const std::string& keyword = words[0];
        if (keyword == "railway") {
            in_train_ = false;
            set_heading(tt_.railway, railway_line_, "railway", words, line);
        } else if (keyword == "day") {
            in_train_ = false;
            set_heading(tt_.day, day_line_, "day", words, line);
        } else if (keyword == "station") {
            in_train_ = false;
            parse_station(words, line);
        } else if (keyword == "train") {
            parse_train(words, line);
        } else if (in_train_) {
            parse_call(words, line);
        } else {
            problem(line, "don't understand this line; expected it to start with railway, day, station or train");
        }
    }

    void set_heading(std::string& field, int& seen_on, const char* keyword, const std::vector<std::string>& words,
                     int line) {
        if (seen_on != 0) {
            problem(line, std::string(keyword) + " is already given on line " + std::to_string(seen_on));
            return;
        }
        if (words.size() < 2) {
            problem(line, std::string(keyword) + " needs some text after it");
            return;
        }
        seen_on = line;
        field = join_words(words, 1, words.size());
    }

    void parse_station(const std::vector<std::string>& words, int line) {
        std::size_t i = 1;
        auto chains = read_mileage(words, i);
        if (!chains) {
            problem(line, "station needs a mileage in miles and chains before the name, e.g. station 4m 40ch Millford");
            return;
        }
        std::size_t end = words.size();
        bool loop = false;
        if (end > i && words[end - 1] == "loop") {
            loop = true;
            --end;
        }
        if (end == i) {
            problem(line, "station needs a name after the mileage");
            return;
        }
        Station station;
        station.name = join_words(words, i, end);
        station.chains = *chains;
        station.loop = loop;
        station.line = line;
        for (const auto& other : tt_.stations) {
            if (fold(other.name) == fold(station.name)) {
                problem(line, "station " + station.name + " is already listed on line " + std::to_string(other.line));
                return;
            }
        }
        tt_.stations.push_back(station);
    }

    void parse_train(const std::vector<std::string>& words, int line) {
        in_train_ = true;
        Train train;
        train.line = line;
        bool ok = true;
        if (words.size() != 3 || (words[2] != "down" && words[2] != "up")) {
            problem(line, "a train starts with: train <code> down, or train <code> up");
            ok = false;
        } else {
            train.code = words[1];
            train.direction = words[2] == "down" ? Direction::Down : Direction::Up;
            for (const auto& other : tt_.trains) {
                if (other.code == train.code) {
                    problem(line, "train " + train.code + " is already used on line " + std::to_string(other.line));
                    ok = false;
                    break;
                }
            }
        }
        tt_.trains.push_back(train);
        train_ok_.push_back(ok);
    }

    void parse_call(const std::vector<std::string>& words, int line) {
        Train& train = tt_.trains.back();
        auto fail = [&](std::string message) {
            problem(line, std::move(message));
            train_ok_.back() = false;
        };

        std::size_t k = 0;
        while (k < words.size() && !is_time_keyword(words[k])) ++k;
        if (k == words.size()) {
            fail("expected a station name followed by arr, dep or pass times, e.g. Millford arr 10:18 dep 10:20");
            return;
        }
        if (k == 0) {
            fail("the station name is missing before '" + words[0] + "'");
            return;
        }
        Call call;
        call.station_name = join_words(words, 0, k);
        call.line = line;
        for (; k < words.size(); k += 2) {
            const std::string& keyword = words[k];
            if (!is_time_keyword(keyword)) {
                fail("expected arr, dep or pass but found '" + keyword + "'");
                return;
            }
            if (k + 1 >= words.size()) {
                fail("'" + keyword + "' needs a time after it");
                return;
            }
            auto time = parse_time(words[k + 1]);
            if (!time) {
                fail("'" + words[k + 1] + "' is not a time; write times as HH:MM on the 24-hour clock, e.g. 09:45");
                return;
            }
            std::optional<Time>& slot =
                keyword == "arr" ? call.arrive : keyword == "dep" ? call.depart : call.pass;
            if (slot) {
                fail("'" + keyword + "' is given twice");
                return;
            }
            slot = time;
        }
        if (call.pass && (call.arrive || call.depart)) {
            fail("a train can't both pass and stop at " + call.station_name + "; use pass on its own, or arr/dep");
            return;
        }
        train.calls.push_back(call);
    }

    void check_stations() {
        if (tt_.stations.size() < 2) {
            problem(0, "the line needs at least two stations");
            return;
        }
        bool rising = tt_.stations[1].chains > tt_.stations[0].chains;
        for (std::size_t i = 1; i < tt_.stations.size(); ++i) {
            const Station& prev = tt_.stations[i - 1];
            const Station& here = tt_.stations[i];
            bool ok = rising ? here.chains > prev.chains : here.chains < prev.chains;
            if (!ok) {
                problem(here.line, here.name + " is at " + format_mileage(here.chains) + " but " + prev.name +
                                       " before it is at " + format_mileage(prev.chains) +
                                       "; list the stations in order along the line");
            }
        }
    }

    void resolve_and_check_trains() {
        std::map<std::string, std::size_t> index;
        for (std::size_t i = 0; i < tt_.stations.size(); ++i) index[fold(tt_.stations[i].name)] = i;

        for (std::size_t t = 0; t < tt_.trains.size(); ++t) {
            if (!train_ok_[t]) continue;
            Train& train = tt_.trains[t];
            bool ok = true;
            for (Call& call : train.calls) {
                auto found = index.find(fold(call.station_name));
                if (found == index.end()) {
                    problem(call.line, "there is no station called " + call.station_name + "; the stations are " +
                                           station_list());
                    ok = false;
                } else {
                    call.station = found->second;
                    call.station_name = tt_.stations[found->second].name;
                }
            }
            if (ok) check_train(train);
        }
    }

    std::string station_list() const {
        std::string list;
        for (std::size_t i = 0; i < tt_.stations.size(); ++i) {
            if (i > 0) list += i + 1 == tt_.stations.size() ? " and " : ", ";
            list += tt_.stations[i].name;
        }
        return list;
    }

    void check_train(const Train& train) {
        const std::string who = "train " + train.code;
        if (train.calls.size() < 2) {
            problem(train.line, who + " needs times at two or more stations");
            return;
        }

        const Call& first = train.calls.front();
        const Call& last = train.calls.back();
        bool ends_ok = true;
        if (!first.depart || first.arrive || first.pass) {
            problem(first.line, who + " starts at " + first.station_name + ", so give it only a dep time there");
            ends_ok = false;
        }
        if (!last.arrive || last.depart || last.pass) {
            problem(last.line, who + " terminates at " + last.station_name + ", so give it only an arr time there");
            ends_ok = false;
        }

        const long step = train.direction == Direction::Down ? 1 : -1;
        const std::string towards =
            train.direction == Direction::Down ? tt_.stations.back().name : tt_.stations.front().name;
        for (std::size_t i = 1; i < train.calls.size(); ++i) {
            const Call& prev = train.calls[i - 1];
            const Call& here = train.calls[i];
            long moved = static_cast<long>(here.station) - static_cast<long>(prev.station);
            if (moved == 0) {
                problem(here.line, who + " lists " + here.station_name + " twice in a row");
                return;
            }
            if (moved * step < 0) {
                problem(here.line, who + (train.direction == Direction::Down ? " is a " : " is an ") +
                                       direction_name(train.direction) + " train, so after " +
                                       prev.station_name + " it must head towards " + towards + ", but " +
                                       here.station_name + " is the other way");
                return;
            }
            if (moved != step) {
                const Station& skipped = tt_.stations[static_cast<std::size_t>(static_cast<long>(prev.station) + step)];
                problem(here.line, who + " has no time at " + skipped.name + ", which it runs through between " +
                                       prev.station_name + " and " + here.station_name +
                                       "; give it a pass time if it doesn't stop there");
                return;
            }
        }
        if (!ends_ok) return;

        std::optional<Event> prev_event;
        std::string prev_station;
        for (const Call& call : train.calls) {
            for (const Event& event : events_of(call)) {
                if (prev_event && event.time < prev_event->time) {
                    problem(call.line, who + " would " + describe(event, call.station_name, true) + ", before it " +
                                           describe(*prev_event, prev_station, false));
                    return;
                }
                prev_event = event;
                prev_station = call.station_name;
            }
        }
    }
};

}  // namespace

std::optional<Time> parse_time(const std::string& text) {
    std::string hours;
    std::string minutes;
    auto sep = text.find_first_of(":.");
    if (sep != std::string::npos) {
        hours = text.substr(0, sep);
        minutes = text.substr(sep + 1);
    } else if (text.size() == 4) {
        hours = text.substr(0, 2);
        minutes = text.substr(2);
    } else {
        return std::nullopt;
    }
    if (!all_digits(hours) || hours.size() > 2 || !all_digits(minutes) || minutes.size() != 2) return std::nullopt;
    int h = std::stoi(hours);
    int m = std::stoi(minutes);
    if (h > 23 || m > 59) return std::nullopt;
    return h * 60 + m;
}

std::string format_time(Time time) {
    char buffer[8];
    std::snprintf(buffer, sizeof buffer, "%02d:%02d", (time / 60) % 100, time % 60);
    return buffer;
}

std::string format_mileage(int chains) {
    char buffer[24];
    std::snprintf(buffer, sizeof buffer, "%dm %02dch", chains / 80, chains % 80);
    return buffer;
}

ParseResult parse_timetable(std::istream& in) { return Parser().run(in); }

}  // namespace headway
