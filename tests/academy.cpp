#include "academy.hpp"
#include <cassert>
#include <iostream>

using namespace globe;
int main() {
    Planet p(29);
    Strategy s;
    s.grand = s.active = true;
    Society society;
    society.initialise(p);
    Provinces provinces;
    provinces.initialise(p);
    Academy a;
    a.initialise(1936);
    assert(a.level[0] == 3 && a.level[1] == 3 && a.level[2] == 3);
    a.initialise(1836);
    assert(a.level[0] == 2 && a.level[1] == 2 && a.level[2] == 2);
    a.initialise(1444);
    assert(a.level[0] == 0 && a.lines(p, s, provinces, 1444).size() == 5);
    assert(!a.act(p, s, provinces, -1, 1444).empty());
    assert(!a.act(p, s, provinces, 3, 1444).empty());
    assert(!a.act(p, s, provinces, 0, 1444).empty());
    s.inventions = 3;
    auto& home = p.countries[0];
    auto& capital = p.cells[home.capital];
    capital.knowledge = 19;
    assert(!a.act(p, s, provinces, 0, 1444).empty());
    capital.knowledge = 20;
    provinces.power[0] = 29;
    assert(!a.act(p, s, provinces, 0, 1444).empty());
    provinces.power[0] = 30;
    assert(a.act(p, s, provinces, 0, 1444).empty() && provinces.power[0] == 0);
    int before = provinces.power[1];
    assert(!a.act(p, s, provinces, 1, 1444).empty() && provinces.power[1] == before);
    s.studying = true;
    a.month(p, s, society, provinces, 1444);
    assert(!a.progress);
    s.studying = false;
    for (int t = 0; t < 100 && a.project >= 0; ++t)
        a.month(p, s, society, provinces, 1444);
    assert(a.project == -1 && a.level[0] == 1 && !a.event.empty());
    provinces.power[0] = 100;
    capital.knowledge = 60;
    home.trade = 0;
    assert(!a.act(p, s, provinces, 0, 1620).empty());
    capital.school = true;
    assert(!a.act(p, s, provinces, 0, 1620).empty());
    s.pact = 1;
    assert(!a.act(p, s, provinces, 0, 1619).empty());
    assert(a.act(p, s, provinces, 0, 1620).empty() && provinces.power[0] == 55);
    a.month(p, s, society, provinces, 1620);
    before = a.progress;
    assert(before > 0);
    s.pact = -1;
    a.month(p, s, society, provinces, 1620);
    assert(a.progress == before && a.lines(p, s, provinces, 1620)[1].starts_with("Paused"));
    home.trade = 10;
    a.month(p, s, society, provinces, 1620);
    assert(a.progress > before && provinces.power[0] == 55);
    capital.school = false;
    before = a.progress;
    a.month(p, s, society, provinces, 1620);
    assert(a.progress == before);
    capital.school = true;
    capital.knowledge = 100;
    s.era = 2;
    s.works = 2;
    a.initialise(1444);
    for (int i = 0; i < 3; ++i) {
        for (int step = 0; step < 5; ++step) {
            provinces.power[i] = 200;
            assert(a.label(i).size() <= 21 && a.hint(i).size() <= 56);
            assert(a.act(p, s, provinces, i, 2000).empty());
            for (int t = 0; t < 100 && a.project >= 0; ++t) {
                // Simulate fresh monthly market and administration snapshots.
                society.month(p);
                provinces.month(p, 70, -1, -1);
                auto copy = a;
                auto world = p;
                auto forces = s;
                auto households = society;
                auto districts = provinces;
                a.month(p, s, society, provinces, 2000);
                copy.month(world, forces, households, districts, 2000);
                assert(a == copy && p.countries == world.countries && p.cells == world.cells);
                assert(s == forces && households == society && districts == provinces);
            }
            assert(a.level[i] == step + 1 && a.project == -1);
        }
        assert(!a.act(p, s, provinces, i, 2000).empty());
    }
    auto& people = society.states[0];
    people.unrest = 10;
    people.grainPrice = people.toolsPrice = 100;
    home.gold = 999999;
    s.materiel = 239;
    s.army.strength = 24;
    s.army.organization = 80;
    auto& region = provinces.regions[capital.region];
    region.safety = 50;
    region.control = 60;
    a.month(p, s, society, provinces, 2000);
    assert(home.gold == 1000000 && capital.knowledge == 100);
    assert(people.grainPrice == 95 && people.toolsPrice == 80 && people.unrest == 7);
    assert(region.safety == 58 && region.control == 62);
    assert(s.materiel == 240 && s.army.organization == 84);
    std::cout << "Academy tests passed\n";
}
