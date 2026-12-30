#pragma once
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace globe {
struct Planet {
    static constexpr int w = 512, h = 256, size = w * h;
    static constexpr int day = 144, month = 30 * day, year = 12 * month;
    enum class Biome { Ocean, Ice, Tundra, Desert, Grassland, Woodland, Rainforest, Alpine };
    enum class Resource { None, Fish, Grain, Timber, Iron, Copper, Salt };
    enum class Weather { Clear, Cloudy, Rain, Snow, Storm };
    enum class Action { Settle, Road, Farm, Market, School, Claim, Capital };
    static std::string_view name(Biome);
    static std::string_view name(Resource);
    static std::string_view name(Weather);
    static std::string_view name(Action);
    static int cost(Action);
    struct Cell {
        int elevation = 0, temperature = 0, pressure = 0;
        int windX = 0, windY = 0, currentX = 0, currentY = 0; // east and south
        int cloud = 0, rain = 0, soil = 0, forest = 0;
        int population = 0, knowledge = 0, owner = -1, region = -1;
        int river = 0, downstream = -1;
        bool road = false, settled = false, farm = false, market = false, school = false;
        Biome biome = Biome::Ocean;
        Resource resource = Resource::None;
        Weather weather = Weather::Clear;
        bool land() const { return biome != Biome::Ocean; }
        bool operator==(const Cell&) const = default;
    };
    struct Country {
        std::string name;
        int capital, gold, population = 0, trade = 0;
        int emblem = -1;
        bool operator==(const Country&) const = default;
    };
    struct Route {
        int from, to, volume;
        std::vector<int> path;
        bool operator==(const Route&) const = default;
    };
    struct Date {
        int year, month, day, hour, minute;
    };
    std::vector<Cell> cells;
    std::vector<Country> countries;
    std::vector<Route> routes;
    std::vector<int> centers; // indexed by region
    std::uint32_t seed;
    int seaLevel;
    int age, core, radius; // 0..100 procedural terrain controls
    int speed = 15;        // 0..14 slow to fast, 15 paused
    std::uint64_t ticks = 0;
    bool managedMigration = false; // Historical replays use route-only migration.
    int migrants = 0;              // people relocated in the last month
    explicit Planet(std::uint32_t seed = 1, int seaLevel = 126, std::span<const std::uint8_t> heights = {},
                    int age = 50, int core = 50, int radius = 50, bool grand = false);
    static int index(int x, int y);
    int emblem(int owner) const {
        return owner >= 0 && owner < int(countries.size()) && countries[owner].emblem >= 0
                   ? countries[owner].emblem
                   : owner;
    }
    Date date() const;
    void advance(std::uint64_t ticks);
    void totals();
    std::uint64_t elapsedTicks(int elapsedMs);
    bool update(int elapsedMs);
    std::string act(Action action, int cell, int country = 0);

  private:
    struct Climate {
        int mean, moisture, coast, altitude;
    };
    std::vector<Climate> climate;
    std::vector<std::int8_t> fronts;
    std::uint32_t frontSeed = 0;
    int remainder = 0;
    void terrain(std::span<const std::uint8_t>);
    void drain();
    void environment();
    void provinces();
    void found(bool grand);
    void weather();
    void economy();

    bool connect(int origin);
    void claim(int center, int country);
};
} // namespace globe
