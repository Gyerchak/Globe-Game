#include "society.hpp"
#include <cassert>
#include <numeric>
#include <iostream>

using namespace globe;
namespace {
void census(const Society& society) {
    for (auto& s : society.states) {
        assert(std::accumulate(s.clout.begin(), s.clout.end(), 0) == 100);
        for (int i = 0; i < 4; ++i) {
            assert(s.jobs[i] >= 0);
            assert(s.approval[i] >= 0 && s.approval[i] <= 100);
        }
        assert(s.legitimacy >= 0 && s.legitimacy <= 100);
        assert(s.unrest >= 0 && s.unrest <= 100);
        assert(s.progress >= 0 && s.progress < 100);
    }
}
void fixture(Planet& p) {
    p.cells.assign(Planet::size, {});
    p.routes.clear();
    p.countries = {{"Coast", 0, 100}, {"Hills", 1, 100}};
    for (int id : {0, 1}) {
        auto& c = p.cells[id];
        c.biome = Planet::Biome::Grassland;
        c.population = 600;
        c.settled = c.market = true;
        c.owner = id;
    }
    p.cells[0].farm = p.cells[0].school = p.cells[0].road = true;
    p.cells[0].soil = 100;
    p.cells[0].resource = Planet::Resource::Grain;
    p.cells[1].knowledge = 35;
    p.cells[1].resource = Planet::Resource::Iron;
    p.totals();
}
void migration(Planet& p) {
    fixture(p);
    Society s;
    s.initialise(p);
    assert(s.states[0].grainPrice < s.states[1].grainPrice);
    assert(s.states[1].toolsPrice < s.states[0].toolsPrice);
    s.month(p);
    assert(p.migrants == 0 && s.movement.empty());
    s.states[0].laws[2] = true;
    s.month(p, -1, 1);
    assert(p.migrants == 0 && s.movement.empty());
    s.month(p);
    assert(p.migrants > 0 && p.cells[0].knowledge == 1);
    assert(s.movement.size() == 1 && s.movement.front().international && s.movement.front().from == 1 &&
           s.movement.front().to == 0 && s.movement.front().count == p.migrants);
    assert(s.states[0].arrivals == s.states[1].departures && s.states[0].arrivals == p.migrants);
    assert(p.cells[0].population + p.cells[1].population == 1200);
    assert(p.countries[0].population == p.cells[0].population);
    assert(p.countries[1].population == p.cells[1].population);
    s.states[0].laws[2] = false;
    s.month(p, 1);
    assert(p.migrants > 0);
    p.cells[1].owner = 0;
    p.totals();
    s.month(p);
    assert(p.migrants > 0 && !s.states[0].arrivals && !s.movement.front().international);
    assert(p.countries[0].population == 1200);
}
void policy(Planet& p) {
    fixture(p);
    Society s;
    s.initialise(p);
    auto& home = s.states.front();
    assert(!s.act(p, -1, -1).empty() && !s.act(p, 9, 0).empty());
    assert(!s.act(p, 8, 1).empty() && !s.act(p, 8, -1).empty());
    assert(s.act(p, 8, 0).empty() && p.countries[0].gold == 82);
    assert(!s.act(p, 8, 0).empty());
    int initial = home.legitimacy;
    assert(s.act(p, 0, -1).empty() && initial != home.legitimacy);
    assert(!s.act(p, 1, -1).empty());
    assert(s.act(p, 0, -1).empty());
    assert(s.act(p, 4, -1).empty());
    assert(!s.act(p, 5, -1).empty());
    s.month(p);
    assert(home.progress > 0 && !home.laws[0]);
    assert(s.act(p, 4, -1).empty() && home.progress == 0 && home.bill == -1);
    for (int i = 0; i < 2; ++i) {
        assert(s.act(p, 7, -1).empty());
        int duration = 0;
        while (home.bill >= 0 && duration < 36) {
            s.month(p);
            ++duration;
            census(s);
        }
        assert(duration >= 5 && duration <= 34 && !s.event.empty());
        assert(home.laws[3] == (i == 0));
        int before = p.cells[0].knowledge;
        p.countries[0].gold = 100;
        s.month(p);
        assert(p.cells[0].knowledge == before + (i == 0));
        assert(p.countries[0].gold == 100 + home.revenue);
    }
    assert(home.months == 0 && home.grant == -1);
    home.laws = {true, true, false, true}; // Exclude knowledge arriving through immigration.
    p.countries[0].gold = 0;
    int before = p.cells[0].knowledge;
    s.month(p);
    assert(p.cells[0].knowledge == before && p.countries[0].gold >= 0);
    home.laws = {false, true, false, false};
    p.countries[0].gold = 1000000;
    s.month(p);
    assert(p.countries[0].gold == 1000000);
    assert(s.lines().size() == 9);
    for (int i = 0; i < Society::actionCount; ++i)
        assert(!s.label(i).empty() && !s.hint(i).empty());
    p.countries.clear();
    p.cells.assign(Planet::size, {});
    s.initialise(p);
    s.month(p);
    assert(!s.act(p, 0, 0).empty());
}
} // namespace
int main() {
    Planet p(29);
    p.managedMigration = true;
    Society first;
    first.initialise(p);
    assert(!first.states.empty());
    auto second = first;
    auto copy = p;
    for (int i = 0; i < 36; ++i) {
        p.advance(Planet::month);
        copy.advance(Planet::month);
        assert(!p.migrants);
        first.month(p);
        second.month(copy);
        assert(first == second && copy.cells == p.cells && copy.countries == p.countries);
        census(first);
        int total = 0;
        for (auto trip : first.movement) {
            assert(trip.from != trip.to && trip.count > 0 && p.cells[trip.from].settled &&
                   p.cells[trip.to].settled);
            total += trip.count;
        }
        assert(total == p.migrants);
        int delta = 0;
        for (auto& s : first.states)
            delta += s.arrivals - s.departures;
        assert(delta == 0);
    }
    migration(p);
    policy(p);
    std::cout << "Society tests passed\n";
}
