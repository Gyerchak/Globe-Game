#include "atmosphere.hpp"
#include <iostream>

using globe::observe;
using globe::Planet;
void require(bool ok, const char* message) {
    if (!ok)
        throw std::runtime_error(message);
}
int main() {
    Planet p(417);
    using Weather = Planet::Weather;
    int center = Planet::index(255, 127); // Odd row, zero longitude.
    auto snapshot = p.cells;
    auto first = observe(p, center);
    require(first == observe(p, center) && p.cells == snapshot && p.ticks == 0, "Read-only conditions");
    for (int id : {-1, Planet::size}) {
        bool rejected = false;
        try {
            observe(p, id);
        } catch (const std::out_of_range&) {
            rejected = true;
        }
        require(rejected, "Invalid cell accepted");
    }
    int north = Planet::index(255, 0), south = Planet::index(255, 255);
    auto winter = observe(p, north), summer = observe(p, south);
    require(winter.season == "Winter" && !winter.daylight && winter.phase == "Polar night", "January north");
    require(summer.season == "Summer" && summer.daylight && summer.phase == "Polar day", "January south");
    p.advance(Planet::year / 2);
    auto july = observe(p, north);
    require(july.season == "Summer" && july.phase == "Polar day" && july.temperature > winter.temperature,
            "July north");
    require(observe(p, south).phase == "Polar night", "July south");
    p.advance(Planet::year / 2);

    // Keep weather and terrain fixed to isolate the diurnal effect.
    Planet::Cell base;
    base.biome = Planet::Biome::Grassland;
    base.elevation = p.seaLevel + 5;
    base.soil = 80;
    base.pressure = 995;
    base.temperature = 0;
    base.windX = 8;
    base.weather = Weather::Rain;
    std::fill(p.cells.begin(), p.cells.end(), base);
    auto midnight = observe(p, center);
    require(midnight.hour == 0 && midnight.minute == 0 && !midnight.daylight && midnight.windFrom == "W" &&
                midnight.weather == Weather::Snow,
            "Local midnight");
    p.ticks += Planet::day / 2;
    auto noon = observe(p, center);
    require(noon.hour == 12 && noon.daylight && noon.weather == Weather::Rain && noon.terrain == "Plains" &&
                noon.altitude == 5,
            "Local noon");
    require(noon.temperature > midnight.temperature && noon.humidity < midnight.humidity &&
                noon.pressure < midnight.pressure && noon.windSpeed > midnight.windSpeed,
            "Diurnal change");
    int east = Planet::index(511, 127), west = Planet::index(0, 127);
    require(observe(p, east).hour == 0 && observe(p, east).minute == 0 && observe(p, west).minute == 3,
            "Staggered longitude wrap");
    p.ticks = Planet::month * 2 - Planet::day / 2;
    require(observe(p, east).season == "Spring" && observe(p, west).season == "Winter",
            "Local date boundary");
    p.cells[east] = {};
    auto sea = observe(p, east);
    require(sea.terrain == "Ocean" && sea.altitude <= 0 && sea.windFrom == "Calm", "Ocean and calm");
    require(observe(p, west).terrain == "Coast", "Dateline coast");
    p.cells[south] = {};
    require(observe(p, north).terrain == "Plains", "No polar wrap");
    p.cells[center + 1].elevation += 20;
    require(observe(p, center).terrain == "Hills", "Neighboring relief");
    p.cells[center].elevation = 255;
    p.cells[center].cloud = p.cells[center].rain = 100;
    require(observe(p, center).terrain == "Mountains" && observe(p, center).humidity == 100, "Saturation");
    std::cout << "Local conditions, seasons, polar daylight, terrain and longitude wrap passed\n";
}
