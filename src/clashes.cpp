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
        const std::vector<Call>& calls = timetable.trains[t].calls;
        std::optional<Occupation> in;
        for (std::size_t i = 0; i < calls.size(); ++i) {
            const Call& call = calls[i];
            const bool last = i + 1 == calls.size();
            if (in && (is_place(call.station) || last)) {
                in->leave = reaches(call);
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
            // A train that is only in the section for an instant, as when
            // typed-out times have it pass the next station the minute it
            // leaves, still clashes with one that is there either side of it.
            if (!(a->enter < b->leave && b->enter < a->leave)) continue;
            if (std::tie(b->enter, b->train) < std::tie(a->enter, a->train)) std::swap(a, b);
            Clash clash;
            clash.first = a->train;
            clash.second = b->train;
            clash.from_station = places[a->section];
            clash.to_station = places[a->section + 1];
            clash.from = std::max(a->enter, b->enter);
            clash.to = std::min(a->leave, b->leave);
            clashes.push_back(clash);
        }
    }
    std::sort(clashes.begin(), clashes.end(), [](const Clash& a, const Clash& b) {
        return std::tie(a.from, a.from_station, a.to, a.first, a.second) <
               std::tie(b.from, b.from_station, b.to, b.first, b.second);
    });
    return clashes;
}

std::string describe_clash(const Timetable& timetable, const Clash& clash) {
    std::string text = timetable.trains[clash.first].code + " and " + timetable.trains[clash.second].code +
                       " are both between " + timetable.stations[clash.from_station].name + " and " +
                       timetable.stations[clash.to_station].name;
    if (clash.from == clash.to) return text + " at " + format_time(clash.from);
    return text + " from " + format_time(clash.from) + " to " + format_time(clash.to);
}

}  // namespace headway
