#include "turnrounds.hpp"

#include <algorithm>
#include <tuple>

namespace headway {

std::vector<ShortTurnround> find_short_turnrounds(const Timetable& timetable) {
    std::vector<ShortTurnround> found;
    for (std::size_t t = 0; t < timetable.trains.size(); ++t) {
        const Train& train = timetable.trains[t];
        if (!train.forms) continue;
        const Train& next = timetable.trains[*train.forms];
        ShortTurnround turnround;
        turnround.arriving = t;
        turnround.formed = *train.forms;
        turnround.arrives = train.calls.back().arrive.value_or(0);
        turnround.leaves = next.calls.front().depart.value_or(0);
        if (next.direction != train.direction) {
            const std::string& name = train.running.empty() ? next.running : train.running;
            for (const RunningTimes& running : timetable.running) {
                if (running.name == name && running.turnround) {
                    turnround.running = running.name;
                    turnround.needed = *running.turnround;
                }
            }
        }
        if (turnround.leaves - turnround.arrives < turnround.needed || turnround.leaves < turnround.arrives) {
            found.push_back(turnround);
        }
    }
    std::sort(found.begin(), found.end(), [](const ShortTurnround& a, const ShortTurnround& b) {
        return std::tie(a.leaves, a.formed) < std::tie(b.leaves, b.formed);
    });
    return found;
}

std::string describe_turnround(const Timetable& timetable, const ShortTurnround& turnround) {
    const Train& arriving = timetable.trains[turnround.arriving];
    const Train& formed = timetable.trains[turnround.formed];
    const std::string& station = timetable.stations[formed.calls.front().station].name;
    std::string text = formed.code + " leaves " + station + " at " + format_time(turnround.leaves) + ", ";
    const int gap = turnround.leaves - turnround.arrives;
    if (gap < 0) {
        return text + "before " + arriving.code + " arrives there at " + format_time(turnround.arrives) +
               " to form it";
    }
    if (gap == 0) {
        text += "the same minute " + arriving.code + " arrives there to form it";
    } else {
        text += "only " + std::to_string(gap) + (gap == 1 ? " minute" : " minutes") + " after " + arriving.code +
                " arrives there at " + format_time(turnround.arrives) + " to form it";
    }
    return text + ", but " + turnround.running + " trains take " + std::to_string(turnround.needed) +
           (turnround.needed == 1 ? " minute" : " minutes") + " to turn round";
}

}  // namespace headway
