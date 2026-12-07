#include "checks.hpp"

#include "crossings.hpp"

namespace headway {

namespace {

std::string count_text(std::size_t count, const std::string& one, const std::string& many) {
    return std::to_string(count) + " " + (count == 1 ? one : many);
}

}  // namespace

Checks run_checks(const Timetable& timetable) {
    Checks checks;
    checks.turnrounds = find_short_turnrounds(timetable);
    checks.crowdings = find_crowded_platforms(timetable);
    checks.clashes = find_clashes(timetable);
    return checks;
}

std::vector<std::string> describe_problems(const Timetable& timetable, const Checks& checks) {
    std::vector<std::string> problems;
    for (const auto& turnround : checks.turnrounds) problems.push_back(describe_turnround(timetable, turnround));
    for (const auto& crowding : checks.crowdings) problems.push_back(describe_crowding(timetable, crowding));
    for (const auto& clash : checks.clashes) problems.push_back(describe_clash(timetable, clash));
    return problems;
}

std::vector<std::string> summarise_checks(const Timetable& timetable, const Checks& checks) {
    std::vector<std::string> lines;

    std::size_t formed = 0;
    for (const auto& train : timetable.trains) formed += train.forms ? 1 : 0;
    if (formed == 0) {
        lines.push_back("Turnrounds: none checked, as no train says what it forms");
    } else {
        const std::string found = checks.turnrounds.empty()
                                      ? (formed == 1 ? "it doesn't leave" : "none leaves")
                                      : count_text(checks.turnrounds.size(), "leaves", "leave");
        lines.push_back("Turnrounds: checked " + count_text(formed, "train", "trains") + " formed by another, and " +
                        found + " too soon");
    }

    lines.push_back("Platforms: checked " + count_text(timetable.stations.size(), "station", "stations") + ", and " +
                    (checks.crowdings.empty() ? std::string("none ever has more trains standing than platforms")
                                              : "found " + count_text(checks.crowdings.size(), "time", "times") +
                                                    " with more trains standing than platforms"));

    const std::size_t crossings = find_crossings(timetable).size();
    lines.push_back("Single line: checked " + count_text(count_sections(timetable), "section", "sections") +
                    (crossings == 0 ? std::string(", where no trains cross")
                                    : ", where trains cross " + count_text(crossings, "time", "times")) +
                    ", and found " +
                    (checks.clashes.empty() ? std::string("no clashes")
                                            : count_text(checks.clashes.size(), "clash", "clashes")));
    return lines;
}

}  // namespace headway
