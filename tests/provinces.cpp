#include "provinces.hpp"
#include <cassert>
#include <iostream>

using namespace globe;
int main() {
    Planet p(29);
    assert(p.countries.size() >= 2);
    Provinces a;
    a.initialise(p);
    int capital = p.countries[0].capital;
    auto& home = a.regions[p.cells[capital].region];
    assert(home.core == 100 && a.overextension == 0 && home.owner == 0);
    assert(!a.act(p, 0, capital).empty());
    assert(!a.act(p, 1, p.countries[1].capital).empty());
    assert(!a.act(p, 6, capital).empty());
    assert(!a.act(p, 0, -1).empty());
    assert(a.lines(p, capital).size() == 8);
    for (int i = 0; i < Provinces::actionCount; ++i)
        assert(!a.label(i).empty() && !a.hint(i).empty());
    int initial = home.control;
    assert(a.act(p, 1, capital).empty());
    assert(home.autonomy == 40 && home.control == initial + 15);
    assert(a.act(p, 2, capital).empty());
    assert(home.autonomy == 20 && home.control == initial && a.power[0] == 33);
    int gold = p.countries[0].gold;
    int capacity = home.capacity;
    int know = p.cells[capital].knowledge;
    assert(a.act(p, 3, capital).empty());
    assert(p.countries[0].gold == gold - 12 && p.cells[capital].knowledge == know + 8);
    assert(home.development == 1 && home.capacity == capacity + 24);
    assert(!a.act(p, 3, capital).empty());
    int trade = home.influence;
    auto unchartered = a;
    auto comparison = p;
    assert(a.act(p, 4, capital).empty() && home.influence > trade && a.power[1] == 15);
    auto chartered = a;
    auto withMarket = p;
    chartered.month(withMarket, 72, -1, -1);
    unchartered.month(comparison, 72, -1, -1);
    assert(chartered.revenue > unchartered.revenue);
    int safety = home.safety;
    assert(a.act(p, 5, capital).empty() && home.safety > safety && home.patrol == 12 && a.power[2] == 16);
    assert(!a.act(p, 5, capital).empty());
    for (int i = 0; i < 12; ++i)
        a.month(p, 72, 1, -1);
    assert(!home.patrol && a.gain[1] >= 3);
    int colony = -1;
    for (int id : p.centers)
        if (p.cells[id].land() && p.cells[id].owner < 0) {
            colony = id;
            break;
        }
    assert(colony >= 0);
    assert(p.act(Planet::Action::Settle, colony).empty());
    a.sync(p);
    auto& territory = a.regions[p.cells[colony].region];
    assert(territory.owner == 0 && !territory.core && a.overextension == 20);
    assert(!a.act(p, 2, colony).empty());
    assert(a.act(p, 0, colony).empty());
    assert(!a.act(p, 0, colony).empty());
    auto copy = p;
    auto b = a;
    for (int i = 0; i < 30 && territory.core < 100; ++i) {
        a.month(p, 72, -1, -1);
        b.month(copy, 72, -1, -1);
        assert(a == b && p.countries == copy.countries);
    }
    assert(territory.core == 100 && a.overextension == 0 && !a.event.empty());
    // Reproduce the whole-region transfer performed on annexation.
    int region = -1;
    for (int id : p.centers)
        if (p.cells[id].owner == 1 && p.cells[id].region != p.cells[p.countries[1].capital].region) {
            region = p.cells[id].region;
            break;
        }
    assert(region >= 0);
    for (auto& c : p.cells)
        if (c.region == region)
            c.owner = 0;
    a.sync(p);
    auto& conquered = a.regions[region];
    assert(conquered.autonomy == 60 && conquered.control == 15 && !conquered.core);
    p.countries[0].gold = 1000000;
    for (int i = 0; i < 150; ++i)
        a.month(p, 100, -1, 1);
    assert(a.overextension == 20 && a.gain[2] == 3 && p.countries[0].gold <= 1000000);
    for (auto power : a.power)
        assert(power == 200);
    a.initialise(p);
    assert(a.overextension == 0 && a.power[0] == 48 && a.regions[region].core == 100);
    std::cout << "Province tests passed\n";
}
