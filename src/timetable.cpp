#include "timetable.hpp"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <istream>
#include <iterator>
#include <map>
#include <regex>
#include <set>
#include <sstream>

namespace headway {

namespace {

constexpr Time midnight = 24 * 60;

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

// Names match regardless of case; spacing is already normalised by words_of.
std::string fold(const std::string& name) {
    std::string folded = name;
    for (char& c : folded) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return folded;
}

bool all_digits(const std::string& text) {
    return !text.empty() &&
           std::all_of(text.begin(), text.end(), [](unsigned char c) { return std::isdigit(c) != 0; });
}

// A whole number of minutes, kept small enough that sums can't overflow.
std::optional<int> parse_minutes(const std::string& text) {
    if (!all_digits(text) || text.size() > 3) return std::nullopt;
    return std::stoi(text);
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

bool is_call_keyword(const std::string& word) {
    return word == "arr" || word == "dep" || word == "pass" || word == "stand" || word == "forms";
}

const char* direction_name(Direction d) { return d == Direction::Down ? "down" : "up"; }

const char* train_kind(Direction d) { return d == Direction::Down ? "a down train" : "an up train"; }

std::string minutes_text(int minutes) { return std::to_string(minutes) + (minutes == 1 ? " minute" : " minutes"); }

std::string list_text(const std::vector<std::string>& items) {
    std::string list;
    for (std::size_t i = 0; i < items.size(); ++i) {
        if (i > 0) list += i + 1 == items.size() ? " and " : ", ";
        list += items[i];
    }
    return list;
}

// A station line in a train, as written.
struct WrittenCall {
    std::string name;
    std::size_t station = 0;
    bool arr = false;
    bool dep = false;
    bool pass = false;
    std::optional<Time> arr_time;
    std::optional<Time> dep_time;
    std::optional<Time> pass_time;
    std::optional<int> stand;
    std::string forms;  // the code of the train it goes on to work, if given
    int line = 0;
};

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
    explicit Parser(const FileReader& read) : read_(read) {}

    ParseResult run(std::istream& in, const std::string& name) {
        const std::string text{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
        read_source(text, name);
        check_stations();
        check_running();
        check_turnrounds();
        resolve_and_build_trains();
        resolve_forms();

        // Problems are gathered with lines numbered across all the files; give
        // each its own file and line.
        std::stable_sort(result_.problems.begin(), result_.problems.end(),
                         [](const Problem& a, const Problem& b) { return a.line < b.line; });
        for (Problem& p : result_.problems) {
            if (p.line == 0) {
                p.file = files_.front();
            } else {
                const SourceLine& at = lines_[static_cast<std::size_t>(p.line - 1)];
                p.file = files_[at.file];
                p.line = at.line;
            }
        }
        return std::move(result_);
    }

private:
    struct SourceLine {
        std::size_t file;
        int line;
    };

    const FileReader& read_;
    std::vector<std::string> files_;     // every file read, the main one first
    std::vector<SourceLine> lines_;      // where each line came from; line n is lines_[n - 1]
    std::vector<std::string> reading_;   // the files being read, each included by the one before
    ParseResult result_;
    Timetable& tt_ = result_.timetable;
    bool in_train_ = false;
    int railway_line_ = 0;
    int day_line_ = 0;
    std::vector<std::vector<WrittenCall>> written_;  // one list per train
    std::vector<bool> train_ok_;
    bool skip_calls_ = false;  // the train line couldn't be read, so neither can its stations
    std::set<std::string> bad_running_;  // folded names of running times with problems
    std::set<std::size_t> missing_stand_reported_;
    struct WrittenTurnround {
        std::string running;
        int minutes;
        int line;
    };
    std::vector<WrittenTurnround> turnrounds_;
    std::set<std::string> missing_turnround_reported_;  // folded names of running times

    void problem(int line, std::string message) { result_.problems.push_back({"", line, std::move(message)}); }

    void read_source(const std::string& text, const std::string& name) {
        const std::size_t file = files_.size();
        files_.push_back(name);
        reading_.push_back(std::filesystem::path(name).lexically_normal().string());
        in_train_ = false;
        std::istringstream in(text);
        std::string raw;
        int line_no = 0;
        while (std::getline(in, raw)) {
            lines_.push_back({file, ++line_no});
            auto hash = raw.find('#');
            if (hash != std::string::npos) raw.erase(hash);
            auto words = words_of(raw);
            if (words.empty()) continue;
            parse_line(words, static_cast<int>(lines_.size()));
        }
        reading_.pop_back();
        in_train_ = false;
    }

    // How to refer to the given line in a problem about the line `from`.
    std::string line_ref(int line, int from) const {
        const SourceLine& at = lines_[static_cast<std::size_t>(line - 1)];
        std::string ref = "line " + std::to_string(at.line);
        if (lines_[static_cast<std::size_t>(from - 1)].file != at.file) {
            ref += " of " + (files_[at.file].empty() ? std::string("the timetable") : files_[at.file]);
        }
        return ref;
    }

    void parse_include(const std::vector<std::string>& words, int line) {
        if (words.size() < 2) {
            problem(line, "include needs the name of a file after it, e.g. include wellsbridge-line.txt");
            return;
        }
        std::string target = join_words(words, 1, words.size());
        if (target.size() >= 2 && target.front() == '"' && target.back() == '"') {
            target = target.substr(1, target.size() - 2);
        }
        namespace fs = std::filesystem;
        fs::path path(target);
        if (path.is_relative()) {
            const std::string& including = files_[lines_[static_cast<std::size_t>(line - 1)].file];
            path = fs::path(including).parent_path() / path;
        }
        const std::string name = path.lexically_normal().string();
        if (std::find(reading_.begin(), reading_.end(), name) != reading_.end()) {
            problem(line, "can't include " + target +
                              " here, because it is already being read and would go round in a loop");
            return;
        }
        const std::optional<std::string> text = read_(name);
        if (!text) {
            problem(line, "can't open " + name);
            return;
        }
        read_source(*text, name);
    }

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
        } else if (keyword == "running") {
            in_train_ = false;
            parse_running(words, line);
        } else if (keyword == "include") {
            in_train_ = false;
            parse_include(words, line);
        } else if (keyword == "handover") {
            in_train_ = false;
            parse_handover(words, line);
        } else if (keyword == "turnround") {
            in_train_ = false;
            parse_turnround(words, line);
        } else if (keyword == "train") {
            parse_train(words, line);
        } else if (in_train_) {
            parse_call(words, line);
        } else {
            problem(line,
                    "don't understand this line; expected it to start with railway, day, include, station, running, "
                    "handover, turnround or train");
        }
    }

    void set_heading(std::string& field, int& seen_on, const char* keyword, const std::vector<std::string>& words,
                     int line) {
        if (seen_on != 0) {
            problem(line, std::string(keyword) + " is already given on " + line_ref(seen_on, line));
            return;
        }
        if (words.size() < 2) {
            problem(line, std::string(keyword) + " needs some text after it");
            return;
        }
        seen_on = line;
        field = join_words(words, 1, words.size());
    }

    void parse_handover(const std::vector<std::string>& words, int line) {
        if (tt_.handover_line != 0) {
            problem(line, "handover is already given on " + line_ref(tt_.handover_line, line));
            return;
        }
        std::optional<int> minutes = words.size() == 2 ? parse_minutes(words[1]) : std::nullopt;
        if (!minutes) {
            problem(line,
                    "handover needs the minutes it takes to hand a section's token from one train to the next, "
                    "e.g. handover 2");
            return;
        }
        tt_.handover = *minutes;
        tt_.handover_line = line;
    }

    void parse_turnround(const std::vector<std::string>& words, int line) {
        std::optional<int> minutes = words.size() == 3 ? parse_minutes(words[2]) : std::nullopt;
        if (!minutes) {
            problem(line,
                    "turnround needs the name of the running times and the minutes a train takes to be ready to "
                    "go back the other way, e.g. turnround steam 10");
            return;
        }
        turnrounds_.push_back({words[1], *minutes, line});
    }

    void parse_station(const std::vector<std::string>& words, int line) {
        std::size_t i = 1;
        auto chains = read_mileage(words, i);
        if (!chains) {
            problem(line, "station needs a mileage in miles and chains before the name, e.g. station 4m 40ch Millford");
            return;
        }
        Station station;
        station.chains = *chains;
        station.line = line;
        std::size_t end = words.size();
        std::optional<int> platforms;
        while (end > i) {
            if (end - i >= 2 && words[end - 2] == "platforms" && !platforms) {
                platforms = parse_minutes(words[end - 1]);
                if (!platforms || *platforms == 0) {
                    problem(line, "'platforms' needs the number of platforms after it, e.g. platforms 2");
                    return;
                }
                end -= 2;
            } else if (words[end - 1] == "loop" && !station.loop) {
                station.loop = true;
                end -= 1;
            } else if (end - i >= 2 && words[end - 2] == "stand" && !station.stand) {
                station.stand = parse_minutes(words[end - 1]);
                if (!station.stand) {
                    problem(line, "'stand' needs a number of minutes after it, e.g. stand 2");
                    return;
                }
                end -= 2;
            } else {
                break;
            }
        }
        if (end == i) {
            problem(line, "station needs a name after the mileage");
            return;
        }
        station.name = join_words(words, i, end);
        station.platforms = platforms ? *platforms : station.loop ? 2 : 1;
        for (const auto& other : tt_.stations) {
            if (fold(other.name) == fold(station.name)) {
                problem(line, "station " + station.name + " is already listed on " + line_ref(other.line, line));
                return;
            }
        }
        tt_.stations.push_back(station);
    }

    void parse_running(const std::vector<std::string>& words, int line) {
        if (words.size() < 4 || (words[2] != "down" && words[2] != "up")) {
            problem(line,
                    "running times are given as: running <name> down or up, then the minutes for each stretch "
                    "in the order the train runs over them, e.g. running steam down 7 6 8 9");
            return;
        }
        std::vector<int> minutes;
        for (std::size_t i = 3; i < words.size(); ++i) {
            auto m = parse_minutes(words[i]);
            if (!m || *m == 0) {
                problem(line, "'" + words[i] + "' is not a running time; give each stretch a whole number of minutes");
                bad_running_.insert(fold(words[1]));
                return;
            }
            minutes.push_back(*m);
        }
        auto found = std::find_if(tt_.running.begin(), tt_.running.end(),
                                  [&](const RunningTimes& r) { return fold(r.name) == fold(words[1]); });
        if (found == tt_.running.end()) {
            tt_.running.push_back({});
            found = tt_.running.end() - 1;
            found->name = words[1];
        }
        const bool down = words[2] == "down";
        int& seen_on = down ? found->down_line : found->up_line;
        if (seen_on != 0) {
            problem(line, found->name + " " + words[2] + " running times are already given on " +
                              line_ref(seen_on, line));
            return;
        }
        seen_on = line;
        (down ? found->down : found->up) = minutes;
    }

    void parse_train(const std::vector<std::string>& words, int line) {
        in_train_ = true;
        Train train;
        train.line = line;
        bool ok = true;
        auto label_at = std::find(words.begin(), words.end(), "label");
        const std::size_t header_size = static_cast<std::size_t>(label_at - words.begin());
        if ((header_size != 3 && header_size != 4) || (words[2] != "down" && words[2] != "up")) {
            problem(line,
                    "a train starts with: train <code> down or up, then the name of its running times if they "
                    "are to be worked out, then label and a label if it has one, e.g. train 5Z01 down steam "
                    "label ECS");
            ok = false;
            skip_calls_ = true;
        } else if (label_at != words.end() && label_at + 1 == words.end()) {
            problem(line, "'label' needs a label after it, e.g. label ECS");
            ok = false;
            skip_calls_ = true;
        } else {
            skip_calls_ = false;
            train.code = words[1];
            train.direction = words[2] == "down" ? Direction::Down : Direction::Up;
            if (header_size == 4) train.running = words[3];
            if (label_at != words.end()) train.label = join_words(words, header_size + 1, words.size());
            for (const auto& other : tt_.trains) {
                if (other.code == train.code) {
                    problem(line, "train " + train.code + " is already used on " + line_ref(other.line, line));
                    ok = false;
                    break;
                }
            }
        }
        tt_.trains.push_back(train);
        written_.emplace_back();
        train_ok_.push_back(ok);
    }

    void parse_call(const std::vector<std::string>& words, int line) {
        if (skip_calls_) return;
        const bool worked_out = !tt_.trains.back().running.empty();
        auto fail = [&](std::string message) {
            problem(line, std::move(message));
            train_ok_.back() = false;
        };

        std::size_t k = 0;
        while (k < words.size() && !is_call_keyword(words[k])) ++k;
        if (k == 0) {
            fail("the station name is missing before '" + words[0] + "'");
            return;
        }
        if (k == words.size() && (!worked_out || parse_time(words.back()))) {
            fail("expected a station name followed by arr, dep or pass times, e.g. Millford arr 10:18 dep 10:20");
            return;
        }
        WrittenCall call;
        call.name = join_words(words, 0, k);
        call.line = line;
        while (k < words.size()) {
            const std::string& keyword = words[k++];
            if (!is_call_keyword(keyword)) {
                fail("expected arr, dep, pass, stand or forms but found '" + keyword + "'");
                return;
            }
            const bool has_value = k < words.size() && !is_call_keyword(words[k]);
            if (keyword == "forms") {
                if (!has_value) {
                    fail("'forms' needs the code of the train it goes on to work after it, e.g. forms 2T02");
                    return;
                }
                if (!call.forms.empty()) {
                    fail("'forms' is given twice");
                    return;
                }
                call.forms = words[k++];
                continue;
            }
            if (keyword == "stand") {
                std::optional<int> minutes = has_value ? parse_minutes(words[k]) : std::nullopt;
                if (!minutes) {
                    fail("'stand' needs a number of minutes after it, e.g. stand 5");
                    return;
                }
                if (call.stand) {
                    fail("'stand' is given twice");
                    return;
                }
                call.stand = minutes;
                ++k;
                continue;
            }
            bool& given = keyword == "arr" ? call.arr : keyword == "dep" ? call.dep : call.pass;
            std::optional<Time>& slot = keyword == "arr" ? call.arr_time : keyword == "dep" ? call.dep_time
                                                                                            : call.pass_time;
            if (given) {
                fail("'" + keyword + "' is given twice");
                return;
            }
            given = true;
            if (has_value) {
                slot = parse_time(words[k]);
                if (!slot) {
                    fail("'" + words[k] + "' is not a time; write times as HH:MM on the 24-hour clock, e.g. 09:45");
                    return;
                }
                ++k;
            } else if (!worked_out) {
                fail("'" + keyword +
                     "' needs a time after it; to have times worked out, put the name of the running times "
                     "after the train's direction, e.g. train 2T01 down steam");
                return;
            }
        }
        if (call.pass && (call.arr || call.dep || call.stand)) {
            fail("a train can't both pass and stop at " + call.name + "; give it either pass or its stop times, not both");
            return;
        }
        if (call.dep && call.stand) {
            fail("give either a dep time or a stand at " + call.name + ", not both");
            return;
        }
        written_.back().push_back(call);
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
        for (const Station* end : {&tt_.stations.front(), &tt_.stations.back()}) {
            if (end->stand) {
                problem(end->line, end->name +
                                       " is at the end of the line, so no train stands there on its way through; "
                                       "remove its stand");
            }
        }
    }

    void check_running() {
        if (tt_.stations.size() < 2) return;
        const std::size_t stretches = tt_.stations.size() - 1;
        for (const RunningTimes& running : tt_.running) {
            for (Direction d : {Direction::Down, Direction::Up}) {
                const auto& minutes = d == Direction::Down ? running.down : running.up;
                const int line = d == Direction::Down ? running.down_line : running.up_line;
                if (line != 0 && minutes.size() != stretches) {
                    problem(line, running.name + " " + direction_name(d) + " has " + std::to_string(minutes.size()) +
                                      (minutes.size() == 1 ? " running time" : " running times") +
                                      ", but there are " + std::to_string(stretches) +
                                      " stretches between the " + std::to_string(tt_.stations.size()) +
                                      " stations");
                    bad_running_.insert(fold(running.name));
                }
            }
        }
    }

    void check_turnrounds() {
        for (const WrittenTurnround& given : turnrounds_) {
            auto found = std::find_if(tt_.running.begin(), tt_.running.end(),
                                      [&](const RunningTimes& r) { return fold(r.name) == fold(given.running); });
            if (found == tt_.running.end()) {
                if (bad_running_.count(fold(given.running)) != 0) continue;
                std::vector<std::string> names;
                for (const RunningTimes& r : tt_.running) names.push_back(r.name);
                problem(given.line, "there are no running times called " + given.running +
                                        (names.empty() ? "; give them with lines such as: running steam down 7 6 8 9"
                                                       : "; the running times are " + list_text(names)));
            } else if (found->turnround_line != 0) {
                problem(given.line, "the turnround for " + found->name + " is already given on " +
                                        line_ref(found->turnround_line, given.line));
            } else {
                found->turnround = given.minutes;
                found->turnround_line = given.line;
            }
        }
    }

    void resolve_and_build_trains() {
        std::map<std::string, std::size_t> index;
        for (std::size_t i = 0; i < tt_.stations.size(); ++i) index[fold(tt_.stations[i].name)] = i;
        std::vector<std::string> names;
        for (const Station& station : tt_.stations) names.push_back(station.name);

        for (std::size_t t = 0; t < tt_.trains.size(); ++t) {
            if (!train_ok_[t]) continue;
            bool ok = true;
            for (WrittenCall& call : written_[t]) {
                auto found = index.find(fold(call.name));
                if (found == index.end()) {
                    problem(call.line,
                            "there is no station called " + call.name + "; the stations are " + list_text(names));
                    ok = false;
                } else {
                    call.station = found->second;
                    call.name = tt_.stations[found->second].name;
                }
            }
            if (ok) build_train(tt_.trains[t], written_[t]);
        }
    }

    const RunningTimes* find_running(const Train& train) {
        auto found = std::find_if(tt_.running.begin(), tt_.running.end(),
                                  [&](const RunningTimes& r) { return fold(r.name) == fold(train.running); });
        if (found == tt_.running.end()) {
            if (bad_running_.count(fold(train.running)) != 0) return nullptr;
            std::vector<std::string> names;
            for (const RunningTimes& r : tt_.running) names.push_back(r.name);
            problem(train.line, "there are no running times called " + train.running +
                                    (names.empty() ? "; give them with lines such as: running steam down 7 6 8 9"
                                                   : "; the running times are " + list_text(names)));
            return nullptr;
        }
        if (bad_running_.count(fold(found->name)) != 0) return nullptr;
        const auto& minutes = train.direction == Direction::Down ? found->down : found->up;
        if (minutes.empty()) {
            problem(train.line, "train " + train.code + " is " + train_kind(train.direction) +
                                    ", but there are no " + direction_name(train.direction) + " running times for " +
                                    found->name);
            return nullptr;
        }
        return &*found;
    }

    // Checks the stations a train was given, then fills in every station from
    // where it starts to where it terminates, working out any missing times.
    void build_train(Train& train, const std::vector<WrittenCall>& written) {
        const std::string who = "train " + train.code;
        const bool down = train.direction == Direction::Down;

        const RunningTimes* running = nullptr;
        const std::vector<int>* minutes = nullptr;
        if (!train.running.empty()) {
            running = find_running(train);
            if (!running) return;
            train.running = running->name;
            minutes = down ? &running->down : &running->up;
        }

        if (written.size() < 2) {
            problem(train.line, who + " needs at least the station where it starts and the one where it terminates");
            return;
        }

        const WrittenCall& first = written.front();
        const WrittenCall& last = written.back();
        bool ends_ok = true;
        if (!first.dep_time || first.arr || first.pass || first.stand) {
            problem(first.line, who + " starts at " + first.name + ", so give it only a dep time there");
            ends_ok = false;
        }
        if (last.dep || last.pass || last.stand || (!running && !last.arr_time)) {
            problem(last.line, who + " terminates at " + last.name + ", so give it only an arr time there");
            ends_ok = false;
        }

        const long step = down ? 1 : -1;
        auto next = [down](std::size_t s) { return down ? s + 1 : s - 1; };
        auto before = [down](std::size_t s) { return down ? s - 1 : s + 1; };
        const std::string towards = down ? tt_.stations.back().name : tt_.stations.front().name;
        for (std::size_t i = 1; i < written.size(); ++i) {
            const WrittenCall& prev = written[i - 1];
            const WrittenCall& here = written[i];
            long moved = static_cast<long>(here.station) - static_cast<long>(prev.station);
            if (moved == 0) {
                problem(here.line, who + " lists " + here.name + " twice in a row");
                return;
            }
            if (moved * step < 0) {
                problem(here.line, who + " is " + train_kind(train.direction) + ", so after " + prev.name +
                                       " it must head towards " + towards + ", but " + here.name +
                                       " is the other way");
                return;
            }
            if (moved != step && !running) {
                const Station& skipped = tt_.stations[next(prev.station)];
                problem(here.line, who + " has no time at " + skipped.name + ", which it runs through between " +
                                       prev.name + " and " + here.name +
                                       "; give it a pass time if it doesn't stop there");
                return;
            }
        }
        if (!ends_ok) return;
        for (std::size_t i = 0; i + 1 < written.size(); ++i) {
            if (!written[i].forms.empty()) {
                problem(written[i].line, who + " can only form another train where it terminates, at " + last.name);
                return;
            }
        }

        std::vector<const WrittenCall*> at(tt_.stations.size(), nullptr);
        for (const WrittenCall& call : written) at[call.station] = &call;

        std::vector<Call> calls;
        calls.push_back({first.station, std::nullopt, first.dep_time, std::nullopt, first.line});
        Time last_time = *first.dep_time;
        for (std::size_t s = next(first.station);; s = next(s)) {
            const Station& station = tt_.stations[s];
            const Station& previous = tt_.stations[before(s)];
            const WrittenCall* given = at[s];
            const bool terminates = s == last.station;
            Call call;
            call.station = s;
            call.line = given ? given->line : train.line;

            std::optional<Time> earliest;
            int run = 0;
            if (minutes) {
                const std::size_t stretch = down ? s - 1 : s;  // stretch i joins stations i and i + 1
                run = (*minutes)[down ? stretch : minutes->size() - 1 - stretch];
                earliest = last_time + run;
            }
            auto too_soon = [&](const char* verb, Time time) {
                problem(call.line, who + " would " + verb + station.name + " at " + format_time(time) + ", but " +
                                       running->name + " trains take " + minutes_text(run) + " from " +
                                       previous.name + ", so " + format_time(*earliest) + " is the earliest");
            };

            if (given && given->pass) {
                if (given->pass_time && earliest && *given->pass_time < *earliest) {
                    too_soon("pass ", *given->pass_time);
                    return;
                }
                call.pass = given->pass_time ? given->pass_time : earliest;
            } else {
                if (given && given->arr_time && earliest && *given->arr_time < *earliest) {
                    too_soon("arrive at ", *given->arr_time);
                    return;
                }
                call.arrive = given && given->arr_time ? given->arr_time : earliest;
                if (!terminates) {
                    std::optional<int> stand = given ? given->stand : std::nullopt;
                    if (given && given->dep_time) {
                        call.depart = given->dep_time;
                    } else if (stand || running) {
                        if (!stand && !station.stand) {
                            report_missing_stand(s, train);
                            return;
                        }
                        if (!call.arrive) {
                            problem(call.line, who + " needs an arr time at " + station.name +
                                                   " to work out when it leaves after its stand");
                            return;
                        }
                        call.depart = *call.arrive + (stand ? *stand : *station.stand);
                    }
                }
            }

            for (const Event& event : events_of(call)) {
                if (event.time >= midnight) {
                    problem(call.line, who + " would run past midnight at " + station.name);
                    return;
                }
                last_time = std::max(last_time, event.time);
            }
            calls.push_back(call);
            if (terminates) break;
        }

        if (!check_times_in_order(who, calls)) return;
        train.calls = std::move(calls);
    }

    // Links each train given with forms to the train it goes on to work.
    void resolve_forms() {
        std::map<std::size_t, std::size_t> formed_by;
        for (std::size_t t = 0; t < tt_.trains.size(); ++t) {
            Train& train = tt_.trains[t];
            if (written_[t].empty() || written_[t].back().forms.empty() || train.calls.empty()) continue;
            const WrittenCall& last = written_[t].back();
            const std::string who = "train " + train.code;
            auto found = std::find_if(tt_.trains.begin(), tt_.trains.end(),
                                      [&](const Train& other) { return other.code == last.forms; });
            if (found == tt_.trains.end()) {
                problem(last.line, "there is no train " + last.forms + " for " + who + " to form");
                continue;
            }
            const std::size_t f = static_cast<std::size_t>(found - tt_.trains.begin());
            if (f == t) {
                problem(last.line, who + " can't form itself");
                continue;
            }
            const Train& next = *found;
            if (next.calls.empty()) continue;
            if (next.calls.front().station != train.calls.back().station) {
                problem(last.line, who + " terminates at " + tt_.stations[train.calls.back().station].name +
                                       ", but " + next.code + ", which it forms, starts at " +
                                       tt_.stations[next.calls.front().station].name);
                continue;
            }
            const auto formed = formed_by.emplace(f, t);
            if (!formed.second) {
                const Train& other = tt_.trains[formed.first->second];
                problem(last.line, "train " + next.code + " is already formed by " + other.code + " on " +
                                       line_ref(other.forms_line, last.line));
                continue;
            }
            train.forms = f;
            train.forms_line = last.line;
            if (next.direction == train.direction) continue;
            const std::string& name = train.running.empty() ? next.running : train.running;
            auto running = std::find_if(tt_.running.begin(), tt_.running.end(),
                                        [&](const RunningTimes& r) { return fold(r.name) == fold(name); });
            if (running != tt_.running.end() && !running->turnround &&
                missing_turnround_reported_.insert(fold(running->name)).second) {
                problem(last.line, running->name + " needs a turnround time, e.g. turnround " + running->name +
                                       " 10, for trains such as " + train.code +
                                       " that go back the other way as another train");
            }
        }
    }

    void report_missing_stand(std::size_t s, const Train& train) {
        if (!missing_stand_reported_.insert(s).second) return;
        const Station& station = tt_.stations[s];
        problem(station.line, station.name + " needs a usual stand, e.g. stand 1 at the end of its station line, " +
                                  "for trains such as " + train.code + " that stop there without a dep time or stand " +
                                  "of their own");
    }

    bool check_times_in_order(const std::string& who, const std::vector<Call>& calls) {
        std::optional<Event> prev_event;
        std::string prev_station;
        for (const Call& call : calls) {
            const std::string& name = tt_.stations[call.station].name;
            for (const Event& event : events_of(call)) {
                if (prev_event && event.time < prev_event->time) {
                    problem(call.line, who + " would " + describe(event, name, true) + ", before it " +
                                           describe(*prev_event, prev_station, false));
                    return false;
                }
                prev_event = event;
                prev_station = name;
            }
        }
        return true;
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

std::optional<std::string> read_file(const std::string& path) {
    std::ifstream file(path, std::ios::binary);
    if (!file) return std::nullopt;
    std::string text{std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
    if (file.bad()) return std::nullopt;
    return text;
}

ParseResult parse_timetable(std::istream& in, const std::string& name, const FileReader& read) {
    return Parser(read).run(in, name);
}

}  // namespace headway
