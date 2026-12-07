#include "crossings.hpp"

#include <algorithm>
#include <optional>
#include <tuple>

namespace headway {

namespace {

struct Visit {
    Time reach = 0;
    Time leave = 0;
};

// When the train is at the station, if it runs through it.
std::optional<Visit> through(const Train& train, std::size_t station) {
    for (std::size_t i = 1; i + 1 < train.calls.size(); ++i) {
        const Call& call = train.calls[i];
        if (call.station != station) continue;
        Visit visit;
        visit.reach = call.arrive ? *call.arrive : call.pass ? *call.pass : call.depart.value_or(0);
        visit.leave = call.depart ? *call.depart : call.pass ? *call.pass : call.arrive.value_or(0);
        return visit;
    }
    return std::nullopt;
}

}  // namespace

std::vector<Crossing> find_crossings(const Timetable& timetable) {
    struct Found {
        Crossing crossing;
        Time down_reach;
        Time up_reach;
    };
    std::vector<Found> found;
    for (std::size_t s = 0; s < timetable.stations.size(); ++s) {
        for (std::size_t d = 0; d < timetable.trains.size(); ++d) {
            if (timetable.trains[d].direction != Direction::Down) continue;
            const std::optional<Visit> down = through(timetable.trains[d], s);
            if (!down) continue;
            for (std::size_t u = 0; u < timetable.trains.size(); ++u) {
                if (timetable.trains[u].direction != Direction::Up) continue;
                const std::optional<Visit> up = through(timetable.trains[u], s);
                if (!up || up->reach > down->leave || down->reach > up->leave) continue;
                found.push_back({{s, d, u}, down->reach, up->reach});
            }
        }
    }
    std::stable_sort(found.begin(), found.end(), [](const Found& a, const Found& b) {
        return std::tie(a.crossing.station, a.down_reach, a.up_reach) <
               std::tie(b.crossing.station, b.down_reach, b.up_reach);
    });
    std::vector<Crossing> crossings;
    for (const Found& f : found) crossings.push_back(f.crossing);
    return crossings;
}

}  // namespace headway
