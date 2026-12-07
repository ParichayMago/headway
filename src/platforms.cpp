#include "platforms.hpp"

#include <algorithm>
#include <tuple>

namespace headway {

namespace {

constexpr Time minutes_in_day = 24 * 60;

struct Stay {
    std::size_t train = 0;
    Time from = 0;
    Time to = 0;
};

}  // namespace

std::vector<Crowding> find_crowded_platforms(const Timetable& timetable) {
    std::vector<bool> formed(timetable.trains.size(), false);
    for (const Train& train : timetable.trains) {
        if (train.forms) formed[*train.forms] = true;
    }

    std::vector<std::vector<Stay>> stays(timetable.stations.size());
    for (std::size_t t = 0; t < timetable.trains.size(); ++t) {
        const Train& train = timetable.trains[t];
        for (std::size_t i = 0; i < train.calls.size(); ++i) {
            const Call& call = train.calls[i];
            if (call.pass) continue;
            if (i == 0 && formed[t]) continue;  // counted with the train forming it
            Stay stay;
            stay.train = t;
            stay.from = call.arrive ? *call.arrive : call.depart.value_or(0);
            stay.to = call.depart ? *call.depart : stay.from;
            if (i + 1 == train.calls.size() && train.forms) {
                stay.to = std::max(stay.from, timetable.trains[*train.forms].calls.front().depart.value_or(0));
            }
            stays[call.station].push_back(stay);
        }
    }

    std::vector<Crowding> found;
    for (std::size_t s = 0; s < timetable.stations.size(); ++s) {
        std::vector<int> standing(minutes_in_day, 0);
        for (const Stay& stay : stays[s]) {
            for (Time m = stay.from; m <= stay.to && m < minutes_in_day; ++m) ++standing[static_cast<std::size_t>(m)];
        }
        const int platforms = timetable.stations[s].platforms;
        for (Time m = 0; m < minutes_in_day; ++m) {
            if (standing[static_cast<std::size_t>(m)] <= platforms) continue;
            Crowding crowding;
            crowding.station = s;
            crowding.from = m;
            while (m + 1 < minutes_in_day && standing[static_cast<std::size_t>(m + 1)] > platforms) ++m;
            crowding.to = m;
            std::vector<Stay> involved;
            for (const Stay& stay : stays[s]) {
                if (stay.from <= crowding.to && stay.to >= crowding.from) involved.push_back(stay);
            }
            std::stable_sort(involved.begin(), involved.end(),
                             [](const Stay& a, const Stay& b) { return a.from < b.from; });
            for (const Stay& stay : involved) crowding.trains.push_back(stay.train);
            found.push_back(std::move(crowding));
        }
    }
    std::stable_sort(found.begin(), found.end(), [](const Crowding& a, const Crowding& b) {
        return std::tie(a.from, a.station) < std::tie(b.from, b.station);
    });
    return found;
}

std::string describe_crowding(const Timetable& timetable, const Crowding& crowding) {
    const Station& station = timetable.stations[crowding.station];
    std::string text = station.name + " has " + std::to_string(station.platforms) +
                       (station.platforms == 1 ? " platform" : " platforms") + ", but ";
    for (std::size_t i = 0; i < crowding.trains.size(); ++i) {
        if (i > 0) text += i + 1 == crowding.trains.size() ? " and " : ", ";
        const Train& train = timetable.trains[crowding.trains[i]];
        text += train.code;
        // Standing there to turn round as another train.
        if (train.forms && train.calls.back().station == crowding.station) {
            text += " (forming " + timetable.trains[*train.forms].code + ")";
        }
    }
    text += " are standing there ";
    if (crowding.from == crowding.to) return text + "at " + format_time(crowding.from);
    return text + "from " + format_time(crowding.from) + " to " + format_time(crowding.to);
}

}  // namespace headway
