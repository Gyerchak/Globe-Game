#include "academy.hpp"
#include <algorithm>

namespace globe {
namespace {
using std::to_string;
struct Finding {
    std::string_view title, benefit;
};
constexpr Finding discoveries[3][5]{
    {{"Printing presses", "Capital gains 1 knowledge each month."},
     {"Public libraries", "All later studies gain 1% progress each month."},
     {"Civil registry", "Reduce unrest by 1 each month."},
     {"School radio", "Teachers add another 1% monthly progress."},
     {"Civic networks", "Reduce unrest by 2 more each month."}},
    {{"Bills of exchange", "Trade routes earn up to 2 gold per month."},
     {"Crop rotation", "Reduce grain prices by 5 points."},
     {"Steam mills", "Reduce tool prices by 8 points."},
     {"Freight terminals", "Double income from bills of exchange."},
     {"Automation", "Reduce tool prices by another 12 points."}},
    {{"Town watch", "Raise safety and control in the capital."},
     {"Staff colleges", "Deployed corps recover 2 organisation monthly."},
     {"Machine tooling", "An active arsenal adds 1 equipment monthly."},
     {"Field radio", "Corps gain 2 more organisation monthly."},
     {"Precision tooling", "An active arsenal adds 2 more equipment monthly."}}};
constexpr std::string_view powerName[]{"ADM", "DIP", "MIL"};
constexpr int dates[]{1444, 1620, 1836, 1936, 1970};
constexpr int knowledge[]{20, 40, 55, 70, 85};
constexpr int volume[]{0, 1, 3, 5, 8};
int price(int step) {
    return 30 + step * 15;
}
bool valid(int choice) {
    return choice >= 0 && choice < Academy::actionCount;
}
std::string requirement(const Planet& p, const Strategy& s, int step, int year) {
    if (p.countries.empty())
        return "Choose a country first";
    if (s.studying || s.inventions < 3)
        return "Finish the three founding inventions";
    if (year < dates[step])
        return "Available in " + to_string(dates[step]);
    auto& home = p.countries[0];
    auto& capital = p.cells[home.capital];
    if (step > 0 && !capital.school)
        return "Build a school in the capital";
    if (capital.knowledge < knowledge[step])
        return "Need capital knowledge " + to_string(knowledge[step]);
    if (home.trade < volume[step] && s.pact < 0)
        return "Need trade " + to_string(volume[step]) + " or a pact";
    return {};
}
void apply(const std::array<int, 3>& levels, Planet& p, Strategy& strategy, Society::State& society,
           Provinces& provinces) {
    auto& home = p.countries[0];
    auto& capital = p.cells[home.capital];
    int civic = levels[0], industry = levels[1], service = levels[2];
    if (civic >= 1)
        capital.knowledge = std::min(100, capital.knowledge + 1);
    if (civic >= 3)
        society.unrest = std::max(0, society.unrest - 1 - 2 * (civic >= 5));
    // Society resets prices each month before arsenals and supply use them.
    if (industry >= 1) {
        int income = std::min(2, (home.trade + 4) / 5) * (1 + (industry >= 4));
        home.gold = std::min(1000000, home.gold + income);
    }
    if (industry >= 2)
        society.grainPrice = std::max(30, society.grainPrice - 5);
    if (industry >= 3)
        society.toolsPrice = std::max(30, society.toolsPrice - 8 - 12 * (industry >= 5));
    if (service >= 1 && capital.region >= 0 && capital.region < int(provinces.regions.size())) {
        auto& district = provinces.regions[capital.region];
        district.safety = std::min(100, district.safety + 8);
        district.control = std::min(100, district.control + 2);
    }
    if (service >= 2) {
        for (int i = 0; i < strategy.slots(); ++i) {
            auto& unit = strategy.formation(i);
            if (unit.strength)
                unit.organization = std::min(100, unit.organization + 2 + 2 * (service >= 4));
        }
    }
    if (service >= 3 && strategy.era && strategy.works && home.gold >= std::max(1, society.toolsPrice / 70))
        strategy.materiel = std::min(240, strategy.materiel + 1 + 2 * (service >= 5));
}
} // namespace
void Academy::initialise(int year) {
    *this = Academy{};
    level.fill(year >= 1936 ? 3 : year >= 1836 ? 2 : 0);
}
std::string Academy::act(Planet& p, Strategy& s, Provinces& provinces, int choice, int year) {
    if (!valid(choice))
        return "Unknown research branch";
    if (project >= 0)
        return "A study is already in progress";
    int step = level[choice];
    if (step == 5)
        return "Branch complete";
    if (auto error = requirement(p, s, step, year); !error.empty())
        return error;
    if (provinces.power[choice] < price(step))
        return "Need " + to_string(price(step)) + " " + std::string(powerName[choice]);
    provinces.power[choice] -= price(step);
    project = choice;
    progress = 0;
    event = "Studying " + label(choice);
    return {};
}
void Academy::month(Planet& p, Strategy& s, Society& society, Provinces& provinces, int year) {
    event.clear();
    if (s.studying || s.inventions < 3 || p.countries.empty() || society.states.empty())
        return;
    auto& people = society.states[0];
    apply(level, p, s, people, provinces);
    if (project < 0)
        return;
    int step = level[project];
    // A broken pact or a moved capital pauses the project without losing funds.
    if (!requirement(p, s, step, year).empty())
        return;
    auto& home = p.countries[0];
    auto& capital = p.cells[home.capital];
    int teachers = people.jobs[3];
    int rate = 1 + capital.school + capital.knowledge / 50 + std::min(2, teachers / 250) + (level[0] >= 2) +
               (level[0] >= 4 && teachers > 0) + (home.trade >= 10);
    progress += rate;
    if (progress >= 100) {
        event = "Discovered " + label(project);
        ++level[project];
        project = -1;
        progress = 0;
    }
}
std::string Academy::label(int choice) const {
    if (!valid(choice))
        return {};
    return level[choice] == 5 ? std::string(powerName[choice]) + " complete"
                              : std::string(discoveries[choice][level[choice]].title);
}
std::string Academy::hint(int choice) const {
    if (!valid(choice))
        return {};
    if (level[choice] == 5)
        return "All five discoveries active.";
    return std::string(discoveries[choice][level[choice]].benefit);
}
std::vector<std::string> Academy::lines(const Planet& p, const Strategy& s, const Provinces& provinces,
                                        int year) const {
    std::vector<std::string> out;
    out.push_back("ADM " + to_string(provinces.power[0]) + "  DIP " + to_string(provinces.power[1]) +
                  "  MIL " + to_string(provinces.power[2]));
    if (project >= 0) {
        auto error = requirement(p, s, level[project], year);
        out.push_back(error.empty() ? label(project) + " " + to_string(progress) + "%" : "Paused. " + error);
    } else
        out.push_back(s.inventions < 3 ? "Complete the three founding inventions" : "Choose a study");
    for (int i = 0; i < 3; ++i) {
        int step = level[i];
        std::string line = std::string(powerName[i]) + " " + to_string(step) + "/5";
        if (step < 5)
            line += "  " + to_string(price(step)) + " pts  " + to_string(dates[step]) + " Know " +
                    to_string(knowledge[step]) + (step ? " School Trade " + to_string(volume[step]) : "");
        out.push_back(line);
    }
    return out;
}
} // namespace globe
