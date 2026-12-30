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
    enum class Biome : std::uint8_t { Ocean, Ice, Tundra, Desert, Grassland, Woodland, Rainforest, Alpine };
    enum class Resource : std::uint8_t { None, Fish, Grain, Timber, Iron, Copper, Salt };
    enum class Weather : std::uint8_t { Clear, Cloudy, Rain, Snow, Storm };
    enum class Action { Settle, Road, Farm, Market, School, Claim, Capital };
    static std::string_view name(Biome);
    static std::string_view name(Resource);
    static std::string_view name(Weather);
    static std::string_view name(Action);
    static int cost(Action);
    struct Cell {
        // Keep identifiers and economic totals wide. Cell indices can exceed 65535.
        int population = 0, knowledge = 0, owner = -1, region = -1, downstream = -1;
        // Daily weather writes stay together. Mean (-93..34), season (±17) and gust (±5) fit a signed byte.
        std::int16_t pressure = 0;
        std::int8_t temperature = 0, windX = 0, windY = 0;
        std::uint8_t cloud = 0, rain = 0;
        Weather weather = Weather::Clear;
        std::int8_t currentX = 0, currentY = 0; // east and south
        Biome biome = Biome::Ocean;
        Resource resource = Resource::None;
        std::uint8_t elevation = 0, soil = 0, forest = 0, river = 0;
        bool road : 1 = false, settled : 1 = false, farm : 1 = false, market : 1 = false, school : 1 = false;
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
    int nextTickMs() const;
    bool update(int elapsedMs);
    std::string act(Action action, int cell, int country = 0);

  private:
    struct Climate {
        std::int8_t mean;
        std::uint8_t moisture, altitude;
    };
    std::vector<Climate> climate;
    std::vector<std::int8_t> fronts;
    std::uint32_t frontSeed = 0;
    int remainder = 0;
    void terrain(std::span<const std::uint8_t>);
    void drain(std::span<int> coastDistance);
    void environment(std::span<const int> coastDistance);
    void provinces();
    void found(bool grand);
    void weather();
    void economy();

    bool connect(int origin);
    void claim(int center, int country);
};
} // namespace globe
