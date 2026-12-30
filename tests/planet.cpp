#include "planet.hpp"
#include "sandbox.hpp"
#include "world_map.hpp"
#include <fstream>
#include <initializer_list>
#include <algorithm>
#include <chrono>
#include <iostream>
#include <stdexcept>
using globe::Planet;
using Action = Planet::Action;
namespace {
void require(bool ok, const char* message) {
    if (!ok)
        throw std::runtime_error(message);
}
void equal(const Planet& a, const Planet& b) {
    require(a.ticks == b.ticks && a.migrants == b.migrants && a.cells == b.cells && a.centers == b.centers &&
                a.countries == b.countries && a.routes == b.routes,
            "The same world diverged");
}
void validate(const Planet& planet) {
    int land = 0, rivers = 0;
    std::vector<int> population(planet.countries.size());
    std::uint64_t digest = 0;
    for (int i = 0; i < Planet::size; ++i) {
        auto& c = planet.cells[i];
        int elevation = c.elevation;
        require(elevation >= 0 && elevation <= 255 && c.land() == (elevation > planet.seaLevel),
                "Height or coast");
        require(c.owner >= -1 && c.owner < int(population.size()), "Invalid country");
        require(c.region >= 0 && c.region < int(planet.centers.size()), "Invalid province");
        auto& center = planet.cells.at(planet.centers.at(c.region));
        require(center.region == c.region && center.land() == c.land() && center.owner == c.owner,
                "Province crossed a coast or national border");
        for (int n : std::initializer_list<int>{c.soil, c.river, c.forest, c.knowledge, c.cloud, c.rain})
            require(n >= 0 && n <= 100, "Invalid percentage");
        require(c.population >= 0, "Negative population");
        if (c.owner >= 0)
            population[c.owner] += c.population;
        if (!c.land())
            require(!c.population && !c.settled && !c.river && c.owner == -1, "Ocean settlement");
        else
            ++land;
        if (c.river) {
            ++rivers;
            int j = i;
            for (int steps = 0; j >= 0 && planet.cells.at(j).land(); ++steps) {
                require(steps < Planet::size, "Cycle in drainage");
                j = planet.cells[j].downstream;
            }
        }
        for (int n : std::initializer_list<int>{c.elevation, c.temperature, c.pressure, c.population,
                                                c.knowledge, c.river, c.owner, c.region})
            digest = digest * 31 + std::uint32_t(n);
    }
    for (int p = 0; p < int(population.size()); ++p) {
        const auto& country = planet.countries[p];
        require(country.population == population[p] && planet.cells.at(country.capital).owner == p,
                "Country totals or capital");
    }
    for (const auto& r : planet.routes) {
        require(r.volume > 0 && r.path.front() == r.from && r.path.back() == r.to, "Invalid route");
        int prev = r.from;
        for (int i : r.path) {
            require(planet.cells.at(i).road && planet.cells[i].land(), "Road crossed the ocean");
            int dx = std::abs(i % Planet::w - prev % Planet::w);
            require((dx < 2 || dx == Planet::w - 1) && std::abs(i / Planet::w - prev / Planet::w) < 2,
                    "Road gap");
            prev = i;
        }
    }
    std::cout << "digest " << digest << ", land " << land << ", rivers " << rivers << ", regions "
              << planet.centers.size() << ", nations " << population.size() << ", routes "
              << planet.routes.size() << ", moved " << planet.migrants << '\n';
}
void calendar() {
    Planet a(311), b(311);
    equal(a, b);
    require(!a.update(1000) && !a.ticks, "Paused clock advanced");
    a.speed = 0;
    require(!a.update(999) && a.update(1) && a.date().minute == 10, "Fractional tick");
    a.advance(Planet::day - 2);
    require(a.date().hour == 23 && a.date().minute == 50, "End of day");
    a.advance(1);
    require(a.date().day == 2 && !a.date().hour, "Next day");
    require(b.nextTickMs() == -1, "Paused deadline");
    for (int speed = 0; speed <= 14; ++speed) {
        auto clock = a;
        clock.speed = speed;
        auto left = clock.nextTickMs();
        require(left >= 1 && left <= 1000 && !clock.elapsedTicks(left - 1) && clock.nextTickMs() == 1 &&
                    clock.elapsedTicks(1) > 0,
                "Tick deadline");
    }
    a.speed = 14;
    for (int i = 0; i < 62; ++i)
        a.update(16);
    a.update(8);
    require(a.ticks == Planet::day + Planet::month, "Fast clock");
    b.advance(a.ticks);
    equal(a, b);
    int north = Planet::index(200, 39), south = Planet::index(200, 218);
    int winter = a.cells[north].temperature, summer = a.cells[south].temperature;
    a.advance(Planet::year / 2);
    require(a.cells[north].temperature > winter && a.cells[south].temperature < summer, "Opposite seasons");
    a.advance(Planet::year - a.ticks);
    b.advance(Planet::year - b.ticks);
    equal(a, b);
    require(a.date().year == 2 && a.date().month == 1 && a.date().day == 1, "New year");
    validate(a);
}
void actions() {
    Planet planet(9);
    auto& country = planet.countries.at(0);
    int i = country.capital, gold = country.gold;
    require(!planet.act(Action::Settle, i).empty() && !planet.act(Action::Farm, -1).empty() &&
                !planet.act(Action::Claim, Planet::size).empty() &&
                !planet.act(Action::Farm, i, 1000).empty() &&
                !planet.act(static_cast<Action>(999), i).empty() && country.gold == gold,
            "Invalid action");
    require(planet.act(Action::Farm, i).empty() && planet.act(Action::School, i).empty(), "Construction");
    int knowledge = planet.cells[i].knowledge;
    planet.advance(Planet::month);
    require(planet.cells[i].knowledge > knowledge && country.trade > 0 && planet.migrants > 0,
            "School, trade and migration");
    int border = -1;
    for (int j = 0; j < Planet::size; ++j) {
        if (planet.cells[j].owner == 0 &&
            planet.cells[Planet::index(j % Planet::w + 1, j / Planet::w)].land() &&
            planet.cells[Planet::index(j % Planet::w + 1, j / Planet::w)].owner < 0) {
            border = Planet::index(j % Planet::w + 1, j / Planet::w);
            break;
        }
    }
    require(border >= 0 && planet.act(Action::Claim, border).empty(), "Border expansion");
    for (auto action : {Action::Settle, Action::Road, Action::Market, Action::Capital})
        require(planet.act(action, border).empty(), "Colony development");
    require(country.capital == border && planet.cells[border].road, "Move capital");
    validate(planet);
    // Replay the same journal with no intermediate display updates.
    Planet journal(9);
    journal.act(Action::Farm, i);
    journal.act(Action::School, i);
    journal.advance(Planet::month);
    for (auto action : {Action::Claim, Action::Settle, Action::Road, Action::Market, Action::Capital})
        journal.act(action, border);
    planet.advance(17 * Planet::day + 90);
    planet.advance(Planet::year);
    journal.advance(Planet::year + 17 * Planet::day + 90);
    equal(planet, journal);
}
void settings() {
    Planet base(88);
    equal(base, Planet(88, 126, {}, 50, 50, 50));
    auto different = [&](const Planet& other) {
        return !std::equal(base.cells.begin(), base.cells.end(), other.cells.begin(),
                           [](const auto& a, const auto& b) { return a.elevation == b.elevation; });
    };
    require(different(Planet(89)), "Seed ignored");
    require(different(Planet(88, 126, {}, 100, 50, 50)), "Age ignored");
    require(different(Planet(88, 126, {}, 50, 0, 50)), "Core activity ignored");
    require(different(Planet(88, 126, {}, 50, 50, 0)), "Radius ignored");
    bool rejected = false;
    try {
        Planet bad(88, 126, {}, 101);
    } catch (const std::invalid_argument&) {
        rejected = true;
    }
    require(rejected, "Invalid age accepted");
}
void imported() {
    std::vector<std::uint8_t> heights(Planet::size);
    int west = Planet::index(0, 100), east = Planet::index(-1, 100);
    require(east == west + Planet::w - 1 && Planet::index(512, 100) == west, "Date line");
    heights[west] = heights[east] = 20;
    Planet p(3, 0, heights);
    require(p.cells[west].land() && p.cells[east].land() && p.countries.size() == 1, "Imported island");
    require(p.act(Action::Settle, p.countries[0].capital == east ? west : east).empty() &&
                p.act(Action::Road, west).empty() && p.routes.back().path.size() == 2,
            "Wrapped road");
    require(p.routes.front().volume > 0, "No cross-seam trade");
    p.act(Action::School, west);
    int before = p.cells[east].knowledge;
    p.advance(6 * Planet::month);
    require(p.cells[east].knowledge > before, "Knowledge failed to travel by road");
    validate(p);
    Planet water(3, 20, heights);
    require(water.countries.empty() && water.routes.empty(), "Water world");
    validate(water);
    std::fill(heights.begin(), heights.end(), 60);
    Planet dry(9, 0, heights);
    validate(dry);
    bool rejected = false;
    try {
        Planet bad(1, 0, std::span(heights).first(50));
    } catch (const std::invalid_argument&) {
        rejected = true;
    }
    require(rejected, "Short height grid accepted");
}
void play(bool earth) {
    globe::Sandbox game(earth, 417, 126, 60, 30, 70);
    int id = game.selected;
    require(game.apply(Action::School).empty(), "School");
    game.planet.advance(Planet::month + 9);
    require(game.apply(Action::Farm).empty(), "Farm");
    game.planet.advance(Planet::month * 14);
    game.layer = 3;
    auto& p = game.planet;
    require(p.cells[id].knowledge > 0 && game.progress[0] == 1, "School progress");
    auto file = std::filesystem::path(".obj") / (earth ? "earth.sav" : "planet.sav");
    require(game.save(file), "Save world");
    auto other = globe::Sandbox::restore(file);
    equal(other->planet, p);
    require(other->planet.speed == 15 && other->selected == id && other->earth == earth && other->layer == 3,
            "World view");
    for (int layer = 0; layer < 5; layer++) {
        globe::paintWorld(p, layer, game.pixels, id);
        globe::paintWorld(other->planet, layer, other->pixels, id);
        require(game.pixels == other->pixels, "Map changed on load");
    }
    if (!earth) {
        std::ofstream(file) << "GLOBE-WORLD-1 0 417 126 60 30 70 " << p.ticks << " " << id << " 9 3 2\n0 "
                            << id << " 4\n"
                            << (Planet::month + 9) << " " << id << " 2\nEND\n";
        auto legacy = globe::Sandbox::restore(file);
        equal(legacy->planet, p);
    }
    std::ofstream(file) << "GLOBE-WORLD-1 0 1 126 50 50 50 0 -4567 0 0 0";
    bool rejected = false;
    try {
        globe::Sandbox::restore(file);
    } catch (const std::exception&) {
        rejected = true;
    }
    require(rejected, "Invalid world accepted");
}
} // namespace
int main() {
    using namespace std::chrono;
    auto start = steady_clock::now();
    Planet p(1);
    auto ready = steady_clock::now();
    p.advance(Planet::year);
    auto end = steady_clock::now();
    std::cout << duration_cast<milliseconds>(ready - start).count() << " ms generation, "
              << duration_cast<milliseconds>(end - ready).count() << " ms year\n";
    validate(p);
    calendar();
    actions();
    settings();
    imported();
    play(false);
    play(true);
    std::vector<uint8_t> terrain;
    for (const auto& item : p.cells)
        terrain.push_back(uint8_t(item.elevation));
    globe::Sandbox custom(false, 23, 126, 60, 35, 60, terrain);
    require(custom.command(globe::Strategy::Command::Recruit).empty(), "Recruit");
    custom.step(998);
    require(custom.command(globe::Strategy::Command::Research).empty(), "Research");
    for (int k = 0; k < 51; k++)
        custom.step(1491);
    require(custom.save(".obj/strategy.sav"), "World save");
    auto restored = globe::Sandbox::restore(".obj/strategy.sav");
    equal(custom.planet, restored->planet);
    require(custom.strategy == restored->strategy && custom.original == restored->original,
            "Custom world replay");
    std::cout << "World simulation, renderer and replay checks passed\n";
}
