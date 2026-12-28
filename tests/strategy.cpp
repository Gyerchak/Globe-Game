#include "strategy.hpp"
#include <algorithm>
#include <utility>
#include <iostream>
#include <stdexcept>

namespace {
using globe::Planet;
using globe::Strategy;
using Command = Strategy::Command;
void require(bool ok, const char* message) {
    if (!ok)
        throw std::runtime_error(message);
}
int tile(int x) {
    return Planet::index(x, 100);
}
Planet strait() {
    // Two states on either side of the date line, one sea crossing and a
    // road connecting the landing site to an enemy border town.
    Planet p(1, 0, std::vector<std::uint8_t>(Planet::size));
    for (int x = -6; x <= 7; ++x) {
        if (x == -1)
            continue;
        int i = tile(x);
        auto& c = p.cells[i];
        c.biome = Planet::Biome::Grassland;
        c.elevation = 10;
        c.road = true;
        c.region = int(p.centers.size());
        p.centers.push_back(i);
        c.owner = x < -1 ? 0 : 1;
        if (x == -6 || x == 4 || x == 7) {
            c.population = 500;
            c.knowledge = x == -6 ? 75 : 30;
            c.settled = true;
        }
    }
    p.countries = {{"West", tile(-6), 300}, {"East", tile(7), 220}};
    p.routes.push_back({tile(4), tile(7), 0, {tile(4), tile(5), tile(6), tile(7)}});
    p.totals();
    return p;
}
void step(Planet& p, Strategy& s, int count = 1) {
    for (int i = 0; i < count; ++i) {
        p.advance(Planet::month);
        s.month(p);
    }
}
void order(Planet& p, Strategy& s, Command cmd, int id) {
    auto before = s.reason(p, cmd, id);
    if (!before.empty())
        throw std::runtime_error(std::string(Strategy::name(cmd)) + " rejected: " + before);
    require(s.act(p, cmd, id).empty(), "Failed order despite availability");
}
void compatible() {
    Planet p(19);
    Strategy s;
    auto expected = p;
    int i = p.countries.front().capital;
    for (auto cmd : {Command(-1), Command(100), Command::March, Command::Train, Command::War, Command::Pact,
                     Command::Peace, Command::Annex}) {
        require(!s.act(p, cmd, i).empty(), "Invalid order accepted");
    }
    require(!s.act(p, Command::Recruit, -1).empty() && !s.act(p, Command::Recruit, Planet::size).empty(),
            "Invalid cell accepted");
    require(!s.active, "Rejected command activated strategy");
    step(p, s, 12);
    expected.advance(Planet::year);
    require(p.cells == expected.cells && p.countries == expected.countries && p.routes == expected.routes &&
                s == Strategy{},
            "Inactive extension changed old save");
}
void research() {
    auto p = strait();
    Strategy s;
    int capital = tile(-6);
    order(p, s, Command::Pact, tile(4));
    require(s.pact == 1, "Pact missing");
    int gold = p.countries.front().gold;
    int foreign = p.cells[tile(7)].knowledge;
    step(p, s);
    require(p.countries.front().gold > gold + 2 && p.cells[tile(7)].knowledge > foreign,
            "No trade or knowledge exchange");
    order(p, s, Command::Pact, tile(4));
    require(s.pact < 0, "Cancellation failed");
    auto slow = p;
    slow.cells[capital].knowledge = 0;
    Strategy lag;
    order(slow, lag, Command::Research, capital);
    step(slow, lag);
    for (int n = 0; n < 3; ++n) {
        order(p, s, Command::Research, capital);
        require(!s.reason(p, Command::Research, capital).empty(), "Concurrent research");
        step(p, s);
        require(s.research > lag.research, "Research ignored knowledge");
        for (int j = 0; j < 20 && s.studying; ++j)
            step(p, s);
        require(s.inventions == n + 1 && !s.research, "Missing invention");
    }
    require(!s.act(p, Command::Research, capital).empty(), "Unlimited inventions");
}
void war() {
    auto p = strait();
    Strategy s;
    int start = tile(-6), target = tile(4), capital = tile(7);
    int population = p.countries.front().population;
    for (int n = 0; n < 3; ++n) {
        order(p, s, Command::Recruit, start);
        order(p, s, Command::Train, start);
    }
    require(p.countries.front().population == population - 72, "Recruits created from nothing");
    require(!s.act(p, Command::Train, start).empty(), "Unlimited training");
    require(!s.act(p, Command::March, target).empty(), "Entered another country without access");
    order(p, s, Command::War, target);
    require(!s.act(p, Command::Peace, target).empty(), "No resistance to immediate peace");
    order(p, s, Command::March, target);
    require(s.army.cell == start && s.army.path.size() == 10 && s.army.path.back() == target,
            "West-to-east route failed");
    require(std::find(s.army.path.begin(), s.army.path.end(), tile(-1)) != s.army.path.end(),
            "Strait not crossed");
    step(p, s, 2);
    require(s.army.cell == target && s.score >= 10 && !s.rival.strength, "Army failed to occupy the border");
    auto occupied = p;
    Strategy invader = s;
    order(occupied, invader, Command::March, capital);
    step(occupied, invader);
    require(invader.army.cell == capital && !invader.act(occupied, Command::Annex, capital).empty(),
            "Capital province ceded");
    auto white = p;
    Strategy peace = s;
    int gold = white.countries.front().gold;
    order(white, peace, Command::Peace, target);
    require(white.countries.front().gold > gold && white.cells[target].owner == 1, "Gold settlement failed");
    order(p, s, Command::Annex, target);
    require(p.cells[target].owner == 0 && p.cells[capital].owner == 1 && p.countries[1].capital == capital &&
                p.countries.front().trade > 0 && s.enemy == -1 && s.truce == 12,
            "Invalid province transfer");
    require(!s.act(p, Command::War, capital).empty(), "Truce broken");
    step(p, s, 12);
    order(p, s, Command::War, capital);
}
void defeat() {
    auto p = strait();
    Strategy s;
    order(p, s, Command::Recruit, tile(-6));
    order(p, s, Command::War, tile(4));
    order(p, s, Command::March, tile(4));
    step(p, s);
    require(!s.army.strength && s.score < 0, "Outnumbered invader won");
    step(p, s, 4);
    require(s.enemy == -1 && s.truce > 0, "AI did not enforce peace");
}
void logistics() {
    // At sea, cartography reduces sailing costs and logistics raises the
    // monthly movement budget. Medicine halves storm losses.
    auto source = strait();
    int start = tile(-6), end = tile(-42);
    auto& colony = source.cells[end];
    colony.biome = Planet::Biome::Grassland;
    colony.elevation = 10;
    colony.owner = 0;
    for (int tech = 0; tech <= 3; ++tech) {
        auto p = source;
        Strategy s;
        s.inventions = tech;
        order(p, s, Command::Recruit, start);
        order(p, s, Command::March, end);
        p.advance(Planet::month);
        for (auto& c : p.cells)
            c.weather = Planet::Weather::Clear;
        s.month(p);
        int expected = tech == 0 ? 4 : tech == 1 ? 8 : 12;
        require(s.army.cell == tile(-6 - expected) && !s.army.path.empty(), "Navigation research ignored");
        p.advance(Planet::month);
        for (auto& c : p.cells)
            c.weather = Planet::Weather::Storm;
        s.month(p);
        require(s.army.strength == (tech == 3 ? 23 : 22), "Medicine or storm attrition ignored");
    }
}
void replay() {
    Planet a(14), b(14);
    Strategy s, t;
    int home = a.countries[0].capital, target = a.countries[1].capital;
    for (auto& sim : {std::pair{&a, &s}, std::pair{&b, &t}}) {
        auto [p, state] = sim;
        for (auto command :
             {Command::Recruit, Command::Recruit, Command::Research, Command::War, Command::March})
            order(*p, *state, command, command >= Command::War || command == Command::March ? target : home);
    }
    for (int n = 0; n < 12; ++n) {
        a.advance(17 * Planet::day + 3);
        a.advance(Planet::month - 17 * Planet::day - 3);
        s.month(a);
    }
    step(b, t, 12);
    require(s == t && a.cells == b.cells && a.countries == b.countries && a.routes == b.routes,
            "Replay diverged across tick partitions");
    std::cout << s.army.cell << " " << s.army.strength << " " << s.score << " " << s.inventions << " "
              << a.countries[0].gold << " " << s.event << '\n';
}
} // namespace
int main() {
    compatible();
    research();
    war();
    defeat();
    logistics();
    replay();
}
