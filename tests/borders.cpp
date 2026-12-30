#include "sandbox.hpp"
#include <cassert>
#include <fstream>
#include <iostream>
#include <thread>

using namespace globe;
namespace {
const std::filesystem::path file = ".obj/borders.sav";
void same(const Sandbox& a, const Sandbox& b) {
    assert(a.planet.cells == b.planet.cells && a.planet.centers == b.planet.centers);
    assert(a.planet.countries == b.planet.countries && a.planet.routes == b.planet.routes);
    assert(a.provinces == b.provinces && a.society == b.society && a.stats == b.stats);
    assert(a.progress == b.progress && a.dynasty == b.dynasty && a.treasury == b.treasury);
    assert(a.changedProvinces() == b.changedProvinces() && a.crown == b.crown && a.original == b.original);
}
void invalid(std::string suffix) {
    std::ofstream(file) << "GLOBE-WORLD-4 0 417 126 50 50 50 0 0 9 1 0 1444 0 " << suffix;
    try {
        Sandbox::restore(file);
        assert(false);
    } catch (const std::runtime_error&) {
    }
}
int alternate(const Planet& p, int cell) {
    for (int i = 0; i < Planet::size; ++i)
        if (i != cell && p.cells[i].region == p.cells[cell].region)
            return i;
    return -1;
}
void activity() {
    Sandbox a(false, 417, 126, 50, 50, 50, {}, 1444);
    auto& p = a.planet;
    int capital = a.selected;
    int town = -1, land = -1, sea = -1;
    for (int i = 0; i < Planet::size; ++i) {
        auto& c = p.cells[i];
        if (c.settled && c.owner > 0 && c.region != p.cells[p.countries[c.owner].capital].region)
            town = i;
        if (!c.land() && p.centers[c.region] != i)
            sea = i;
        if (c.land() && c.owner < 0 && p.centers[c.region] != i)
            land = i;
    }
    assert(town >= 0 && land >= 0 && sea >= 0);
    assert(!a.paintProvince(capital, -1).empty() && !a.setCenter(alternate(p, capital)).empty());
    assert(!a.paintProvince(town, -1).empty() && !a.paintProvince(sea, 1).empty());
    assert(!a.paintProvince(land, -2).empty() && !a.paintProvince(land, int(p.countries.size())).empty());
    assert(!a.setCenter(-1).empty() && !a.paintProvince(Planet::size, 0).empty());
    p.speed = 2;
    assert(!a.paintProvince(land, 1).empty() && !a.setCenter(sea).empty());
    p.speed = 15;
    auto baseline = a;
    int center = p.centers[p.cells[land].region];
    assert(a.paintProvince(land, 0).empty());
    assert(a.setCenter(land).empty() && a.changedProvinces() == 1);
    assert(a.stats[0].regions == baseline.stats[0].regions + 1 && !a.provinces.overextension);
    assert(a.provinces.regions[p.cells[land].region].core == 100);
    assert(a.paintProvince(land, -1).empty() && a.changedProvinces() == 1);
    assert(a.setCenter(center).empty() && a.changedProvinces() == 0);
    same(a, baseline);
    assert(a.paintProvince(town, 0).empty());
    assert(a.stats[0].towns > baseline.stats[0].towns &&
           p.countries[0].population > baseline.planet.countries[0].population);
    assert(a.setCenter(sea).empty());
    a.choose(2);
    assert(p.emblem(p.cells[town].owner) == 0);
    assert(a.paintProvince(land, 0).empty() && a.setCenter(land).empty());
    a.choose(3);
    assert(p.emblem(p.cells[land].owner) == 2 && a.changedProvinces() == 3 && a.moves.empty());
    assert(a.save(file));
    auto restored = Sandbox::restore(file);
    same(a, *restored);
    assert(restored->paintProvince(land, -1).empty());
    assert(restored->setCenter(center).empty() && restored->changedProvinces() == 2);
    assert(a.apply(Planet::Action::School).empty());
    assert(!a.paintProvince(land, -1).empty());
    a.step(3 * Planet::month);
    assert(!a.setCenter(sea).empty());
    assert(a.save(file));
    same(a, *Sandbox::restore(file));
    std::jthread first([&] {
        for (int i = 0; i < 6; ++i)
            assert(a.save(file));
    });
    std::jthread second([&] {
        for (int i = 0; i < 6; ++i)
            assert(baseline.save(file));
    });
    first.join();
    second.join();
    auto last = Sandbox::restore(file);
    same(last->changedProvinces() ? a : baseline, *last);

    auto row = [](int id, int owner) { return std::to_string(id) + " " + std::to_string(owner) + "\n"; };
    invalid("-1\nEND");
    invalid("131073\nEND");
    invalid("1\n-1 0\nEND");
    invalid("1\n" + row(town, -1) + "END");
    invalid("1\n" + row(capital, 1) + "END");
    invalid("1\n" + row(sea, 1) + "END");
    invalid("1\n" + row(center, -1) + "END");
    invalid("1\n" + row(land, 99) + "END");
    invalid("2\n" + row(land, 1) + row(center, 2) + "END");
    invalid("1\n" + row(land, 1) + "END EXTRA");
    invalid("2\n" + row(land, 1) + "END");
    // All unowned centres in one journal exercise the linear batch path.
    std::vector<int> free;
    auto& original = baseline.planet;
    for (int i : original.centers)
        if (original.cells[i].land() && original.cells[i].owner == -1)
            free.push_back(i);
    std::ofstream batch(file);
    batch << "GLOBE-WORLD-4 0 417 126 50 50 50 0 0 9 1 0 1444 0 " << free.size() << "\n";
    for (int i : free)
        batch << row(i, 0);
    batch << "END\n";
    batch.close();
    auto many = Sandbox::restore(file);
    assert(many->changedProvinces() == int(free.size()) && !many->provinces.overextension);
}
void legacy() {
    for (int v : {1, 2, 3}) {
        Sandbox s(false, 417, 126, 50, 50, 50, {}, v == 3 ? 1444 : 0);
        int id = s.selected;
        assert(s.apply(Planet::Action::School).empty());
        s.step(Planet::month);
        std::ofstream(file) << "GLOBE-WORLD-" << v << " 0 417 126 50 50 50 " << Planet::month << " " << id
                            << " 9 1 1" << (v == 3 ? " 1444 0" : "") << "\n0 " << id << " 4\nEND\n";
        same(s, *Sandbox::restore(file));
    }
    std::vector<uint8_t> terrain(Planet::size, 160);
    terrain[0] = 0;
    Sandbox s(false, 417, 126, 50, 50, 50, terrain, 1936);
    int id = -1;
    for (int i : s.planet.centers)
        if (s.planet.cells[i].owner == -1 && s.planet.cells[i].land()) {
            id = i;
            break;
        }
    assert(id >= 0 && s.paintProvince(id, 0).empty() && s.save(file));
    same(s, *Sandbox::restore(file));
}
} // namespace
int main() {
    std::filesystem::create_directories(file.parent_path());
    activity();
    legacy();
    std::cout << "Founding border tests passed\n";
}
