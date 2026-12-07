#include "clashes.hpp"

#include <algorithm>
#include <optional>
#include <tuple>

namespace headway {

namespace {

struct Occupation {
    std::size_t train = 0;
    std::size_t section = 0;  // index of the section's up end in the list of passing places
    Time enter = 0;
    Time leave = 0;
};

// When the train is last at the station, as it leaves for the next.
Time leaves(const Call& call) {
    if (call.depart) return *call.depart;
    if (call.pass) return *call.pass;
    return call.arrive.value_or(0);
}

// When the train is first at the station, as it comes off the stretch before.
Time reaches(const Call& call) {
    if (call.arrive) return *call.arrive;
    if (call.pass) return *call.pass;
    return call.depart.value_or(0);
}

}  // namespace

std::vector<Clash> find_clashes(const Timetable& timetable) {
    const std::vector<Station>& stations = timetable.stations;
    if (stations.size() < 2) return {};

    // The stations trains can pass at, in down order.
    std::vector<std::size_t> places;
    for (std::size_t s = 0; s < stations.size(); ++s) {
        if (stations[s].loop || s == 0 || s + 1 == stations.size()) places.push_back(s);
    }
    // The section each stretch is in; stretch s joins stations s and s + 1.
    std::vector<std::size_t> section_of(stations.size() - 1);
    for (std::size_t k = 0; k + 1 < places.size(); ++k) {
        for (std::size_t s = places[k]; s < places[k + 1]; ++s) section_of[s] = k;
    }
    auto is_place = [&](std::size_t s) { return std::binary_search(places.begin(), places.end(), s); };

    std::vector<Occupation> occupations;
    for (std::size_t t = 0; t < timetable.trains.size(); ++t) {
        const Train& train = timetable.trains[t];
        const std::vector<Call>& calls = train.calls;
        std::optional<Occupation> in;
        for (std::size_t i = 0; i < calls.size(); ++i) {
            const Call& call = calls[i];
            const bool last = i + 1 == calls.size();
            if (in && (is_place(call.station) || last)) {
                in->leave = reaches(call);
                // Terminating between passing places, it stays in the section
                // until it goes on as the train it forms.
                if (last && !is_place(call.station) && train.forms) {
                    in->leave = std::max(in->leave, leaves(timetable.trains[*train.forms].calls.front()));
                }
                occupations.push_back(*in);
                in.reset();
            }
            if (!in && !last) {
                const std::size_t stretch = std::min(call.station, calls[i + 1].station);
                in = Occupation{t, section_of[stretch], leaves(call), 0};
            }
        }
    }

    std::vector<Clash> clashes;
    for (std::size_t i = 0; i < occupations.size(); ++i) {
        for (std::size_t j = i + 1; j < occupations.size(); ++j) {
            const Occupation* a = &occupations[i];
            const Occupation* b = &occupations[j];
            if (a->section != b->section || a->train == b->train) continue;
            const Train& ta = timetable.trains[a->train];
            const Train& tb = timetable.trains[b->train];
            if (ta.forms == b->train || tb.forms == a->train) continue;
            Clash clash;
            // A train that is only in the section for an instant, as when
            // typed-out times have it pass the next station the minute it
            // leaves, still clashes with one that is there either side of it.
            if (a->enter < b->leave && b->enter < a->leave) {
                if (std::tie(b->enter, b->train) < std::tie(a->enter, a->train)) std::swap(a, b);
                clash.kind = Clash::Kind::Together;
                clash.from = std::max(a->enter, b->enter);
                clash.to = std::min(a->leave, b->leave);
            } else {
                if (a->leave > b->enter) std::swap(a, b);
                if (b->enter - a->leave >= timetable.handover) continue;
                clash.kind = Clash::Kind::TooSoonAfter;
                clash.from = a->leave;
                clash.to = b->enter;
            }
            clash.first = a->train;
            clash.second = b->train;
            clash.from_station = places[a->section];
            clash.to_station = places[a->section + 1];
            clashes.push_back(clash);
        }
    }
    auto entered = [](const Clash& c) { return c.kind == Clash::Kind::Together ? c.from : c.to; };
    std::sort(clashes.begin(), clashes.end(), [&](const Clash& a, const Clash& b) {
        return std::make_tuple(entered(a), a.from_station, a.from, a.first, a.second) <
               std::make_tuple(entered(b), b.from_station, b.from, b.first, b.second);
    });
    return clashes;
}

std::size_t count_sections(const Timetable& timetable) {
    std::size_t sections = 0;
    for (std::size_t s = 1; s < timetable.stations.size(); ++s) {
        if (timetable.stations[s].loop || s + 1 == timetable.stations.size()) ++sections;
    }
    return sections;
}

std::string describe_clash(const Timetable& timetable, const Clash& clash) {
    const std::string& first = timetable.trains[clash.first].code;
    const std::string& second = timetable.trains[clash.second].code;
    const std::string section =
        timetable.stations[clash.from_station].name + " and " + timetable.stations[clash.to_station].name;
    if (clash.kind == Clash::Kind::Together) {
        const std::string text = first + " and " + second + " are both between " + section;
        if (clash.from == clash.to) return text + " at " + format_time(clash.from);
        return text + " from " + format_time(clash.from) + " to " + format_time(clash.to);
    }
    const int gap = clash.to - clash.from;
    const std::string after = gap == 0 ? "the same minute " + first + " leaves it"
                                       : "only " + std::to_string(gap) + (gap == 1 ? " minute" : " minutes") +
                                             " after " + first + " leaves it at " + format_time(clash.from);
    return second + " enters the section between " + section + " at " + format_time(clash.to) + ", " + after +
           ", but the token takes " + std::to_string(timetable.handover) +
           (timetable.handover == 1 ? " minute" : " minutes") + " to hand over";
}

}  // namespace headway
