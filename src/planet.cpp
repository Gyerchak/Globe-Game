#include "planet.hpp"
#include <algorithm>
#include <array>
#include <cstdlib>
#include <limits>
#include <utility>
#include <stdexcept>

namespace globe {
namespace {
using U = std::uint32_t;
using Cell = Planet::Cell;
constexpr int w = Planet::w, h = Planet::h;
int percent(int n) {
    return std::clamp(n, 0, 100);
}
// Integer-only sampling keeps worlds stable across standard libraries and CPUs.
U mix(U n) {
    n ^= n >> 16;
    n *= 0x7feb352du;
    n ^= n >> 15;
    n *= 0x846ca68bu;
    return n ^ (n >> 16);
}
int noise(U seed, int x, int y, int scale) {
    int u = x / scale, v = y / scale, a = x % scale, b = y % scale;
    auto sample = [&](int i, int j) { return int(mix(seed + U(i % (w / scale) + w * j)) >> 24) - 128; };
    auto row = [&](int j) { return sample(u, j) * (scale - a) + sample(u + 1, j) * a; };
    return (row(v) * (scale - b) + row(v + 1) * b) / (scale * scale);
}
int latitude(int y) {
    return (h - 2 * y - 1) * 90 / h;
}
int dx(int a, int b) {
    int d = std::abs(a % w - b % w);
    return std::min(d, w - d);
}
int distance(int a, int b) {
    int x = dx(a, b), y = a / w - b / w;
    return x * x + y * y;
}
// Odd rows shift east by half a cell. Poles have no links beyond the grid.
template <class F> void adjacent(int i, F visit) {
    int x = i % w, y = i / w;
    visit(y * w + (x + w - 1) % w);
    visit(y * w + (x + 1) % w);
    int left = (x + w - 1 + (y & 1)) % w, right = (left + 1) % w;
    for (int j : {y - 1, y + 1})
        if (j >= 0 && j < h) {
            visit(j * w + left);
            visit(j * w + right);
        }
}
void settle(Cell& c) {
    c.settled = true;
    c.population += 220;
    c.knowledge = std::max(c.knowledge, 10);
}
} // namespace

std::string_view Planet::name(Biome b) {
    static constexpr std::string_view names[]{"Ocean",     "Ice",      "Tundra",     "Desert",
                                              "Grassland", "Woodland", "Rainforest", "Alpine"};
    return names[int(b)];
}
std::string_view Planet::name(Resource r) {
    static constexpr std::string_view names[]{"None", "Fish", "Grain", "Timber", "Iron", "Copper", "Salt"};
    return names[int(r)];
}
std::string_view Planet::name(Weather weather) {
    static constexpr std::string_view names[]{"Clear", "Cloudy", "Rain", "Snow", "Storm"};
    return names[int(weather)];
}
std::string_view Planet::name(Action a) {
    static constexpr std::string_view names[]{"Settle", "Road",  "Farm",   "Market",
                                              "School", "Claim", "Capital"};
    return a >= Action::Settle && a <= Action::Capital ? names[int(a)] : "Unknown";
}
int Planet::cost(Action a) {
    static constexpr int costs[]{24, 12, 8, 14, 16, 10, 20};
    return a >= Action::Settle && a <= Action::Capital ? costs[int(a)] : 0;
}
int Planet::index(int x, int y) {
    return std::clamp(y, 0, h - 1) * w + (x % w + w) % w;
}
Planet::Planet(U value, int level, std::span<const std::uint8_t> heights, int planetAge, int coreActivity,
               int planetRadius, bool grand)
    : cells(size), seed(value), seaLevel(level), age(planetAge), core(coreActivity), radius(planetRadius),
      climate(size) {
    if (age != percent(age) || core != percent(core) || radius != percent(radius))
        throw std::invalid_argument("Expected age, core activity and radius in 0..100");
    if (level < 0 || level > 255 || (!heights.empty() && heights.size() != size))
        throw std::invalid_argument("Expected sea level 0..255 and a 512 x 256 terrain grid");
    terrain(heights);
    {
        // After initialization only moisture, mean temperature and altitude drive weather.
        std::vector<int> coastDistance(size, w);
        drain(coastDistance);
        environment(coastDistance);
    }
    provinces();
    found(grand);
    weather();
    totals();
}
void Planet::terrain(std::span<const std::uint8_t> heights) {
    // Plate boundaries add uplift where relative motion converges. Perturb
    // coordinates before comparing plates to avoid straight Voronoi ridges.
    struct Plate {
        int center, east, south, base;
    };
    // A larger planet fits more plates at the same map resolution.
    std::vector<Plate> plates(14 + 28 * radius / 100);
    for (U j = 0; j < plates.size(); ++j) {
        U key = mix(seed + j);
        plates[j] = {int(key % size), int((key >> 18) % 17) - 8, int((key >> 24) % 17) - 8,
                     (j % 5 < 2) ? 144 : 88};
    }
    for (int i = 0; i < size; ++i) {
        int x = i % w, y = i / w;
        auto& c = cells[i];
        if (!heights.empty()) {
            c.elevation = heights[i];
        } else {
            int p = index(x + noise(seed + 47, x, y, 32) / 6, y + noise(seed + 79, x, y, 16) / 8);
            int best = size, next = size, a = 0, b = 0;
            for (int j = 0; j < int(plates.size()); ++j) {
                int d = distance(p, plates[j].center);
                if (d < best) {
                    next = best;
                    b = a;
                    best = d;
                    a = j;
                } else if (d < next) {
                    next = d;
                    b = j;
                }
            }
            auto l = plates[a], r = plates[b];
            int vx = ((r.center % w - l.center % w + w + w / 2) % w) - w / 2;
            int vy = r.center / w - l.center / w;
            int push = (l.east - r.east) * vx + (l.south - r.south) * vy;
            int edge = std::max(0, 1600 - (next - best));
            int ridge = edge * std::clamp(push / 12, -30, 65) / 1600;
            ridge = ridge * core / 50;
            int base = l.base + (r.base - l.base) * edge / 3200;
            int relief = noise(seed + 93, x, y, 64) / 3 + noise(seed + 94, x, y, 16) / 5 +
                         noise(seed + 95, x, y, 8) / 8 + noise(seed + 96, x, y, 2) / 16;
            // Older terrain is more worn down. The midpoint leaves relief unchanged.
            c.elevation = std::clamp(base + (ridge + relief) * (150 - age) / 100, 0, 255);
        }
        if (c.elevation > seaLevel)
            c.biome = Biome::Grassland;
    }
}
void Planet::drain(std::span<int> coastDistance) {
    // Priority flood from the sea. Each cell drains into an earlier cell,
    // even on flat ground or in a closed basin. Bucket keys are byte heights.
    std::array<std::vector<int>, 256> buckets;
    std::vector<int> order, coast, flow(size);
    for (int i = 0; i < size; ++i) {
        if (cells[i].land())
            continue;
        adjacent(i, [&](int j) {
            if (cells[j].land() && coastDistance[i]) {
                coastDistance[i] = 0;
                buckets[seaLevel].push_back(i);
                coast.push_back(i);
            }
        });
    }
    // A waterless planet has no ocean to supply the evaporation cycle.
    if (coast.empty())
        return;
    for (std::size_t k = 0; k < coast.size(); ++k) {
        int i = coast[k];
        adjacent(i, [&](int j) {
            if (coastDistance[j] == w) {
                coastDistance[j] = coastDistance[i] + 1;
                coast.push_back(j);
            }
        });
    }
    for (int level = seaLevel; level < 256; ++level) {
        auto& pool = buckets[level];
        for (std::size_t k = 0; k < pool.size(); ++k) {
            int i = pool[k];
            if (cells[i].land()) {
                order.push_back(i);
                flow[i] = 1 + (std::abs(latitude(i / w)) < 18);
            }
            adjacent(i, [&](int j) {
                auto& c = cells[j];
                if (!c.land() || c.downstream >= 0)
                    return;
                c.downstream = i;
                buckets[std::max<int>(level, c.elevation)].push_back(j);
            });
        }
    }
    for (auto it = order.rbegin(); it != order.rend(); ++it) {
        int i = *it;
        auto& c = cells[i];
        if (c.downstream >= 0)
            flow[c.downstream] += flow[i];
        if (flow[i] >= 22) {
            c.river = std::min(100, 8 + flow[i] / 3);
            c.elevation = std::max(seaLevel + 1, c.elevation - 1 - c.river / 25);
        }
    }
}
void Planet::environment(std::span<const int> coastDistance) {
    for (int i = 0; i < size; ++i) {
        auto& c = cells[i];
        auto& air = climate[i];
        int x = i % w, y = i / w;
        int lat = latitude(y), band = std::abs(lat);
        int east = (band > 30 && band < 65) ? 1 : -1;
        if (!c.land()) {
            int north = lat >= 0 ? 1 : -1;
            c.currentX = east * 5;
            c.currentY = -north * east * 2;
            if (cells[index(x + east, y)].land()) {
                c.currentX = 0;
                c.currentY = north * east * 6;
            }
            if (cells[index(x, y + c.currentY / std::abs(c.currentY))].land())
                c.currentY = 0;
            air.moisture = 82;
            air.mean = 28 - band * band / 220 + c.currentY * north;
            c.resource = coastDistance[i] < 8 ? Resource::Fish : Resource::None;
            continue;
        }
        // Elevation codes in the imported atlas are unitless.
        int altitude = air.altitude = c.elevation - seaLevel;
        int upwind = cells[index(x - east * 4, y)].elevation;
        int shadow = std::max(0, upwind - c.elevation);
        int aridity = std::max(0, 34 - std::abs(band - 27) * 3);
        air.moisture = percent(73 + noise(seed + 500, x, y, 16) / 5 - std::min(42, coastDistance[i]) -
                               aridity - shadow / 2 + (c.river ? 20 : 0));
        if (coastDistance[i] == w)
            air.moisture = 0;
        air.mean = 30 - band * band / 130 - altitude / 4;
        int warmth = percent(100 - std::abs(air.mean - 18) * 3);
        c.soil = percent((warmth * 2 + air.moisture * 3) / 5 - altitude / 3 + (c.river ? 16 : 0) +
                         noise(seed + 501, x, y, 8) / 8);
        c.forest = percent((air.moisture - 22) * warmth / 55);
        if (air.mean <= -9)
            c.biome = Biome::Ice;
        else if (altitude > 72)
            c.biome = Biome::Alpine;
        else if (air.mean <= 2)
            c.biome = Biome::Tundra;
        else if (air.moisture < 24)
            c.biome = Biome::Desert;
        else if (air.moisture >= 68 && air.mean >= 21)
            c.biome = Biome::Rainforest;
        else if (c.forest >= 45)
            c.biome = Biome::Woodland;
        U ore = mix(seed + U(i)) % 100;
        if (ore < U(altitude / 5))
            c.resource = ore % 3 ? Resource::Iron : Resource::Copper;
        else if (coastDistance[i] == 1)
            c.resource = Resource::Fish;
        else if (c.forest > 45)
            c.resource = Resource::Timber;
        else if (c.soil > 42)
            c.resource = Resource::Grain;
        else if (c.biome == Biome::Desert && ore < 40)
            c.resource = Resource::Salt;
        int carrying = c.soil + (c.river ? 25 : 0) + (coastDistance[i] == 1 ? 12 : 0);
        if (carrying > 35 && warmth > 10) {
            c.population = (carrying - 35) * (1 + int(mix(U(i) ^ seed) % 4));
            c.knowledge = 2 + carrying / 15;
        }
    }
}
void Planet::weather() {
    // Each latitude translates the same noise row by two cells per day.
    // Samples are in [-128, 127], so one 128 KiB grid covers every phase.
    if (fronts.empty() || frontSeed != seed) {
        fronts.resize(size);
        for (int i = 0; i < size; ++i)
            fronts[i] = std::int8_t(noise(seed + 510, i % w, i / w, 16));
        frontSeed = seed;
    }
    int date = int((ticks / day) % 360);
    // Seasonal cycle interpolated between monthly insolation factors.
    constexpr int sun[]{-100, -87, -50, 0, 50, 87, 100, 87, 50, 0, -50, -87, -100};
    int j = date / 30;
    int season = (sun[j] * (30 - date % 30) + sun[j + 1] * (date % 30)) / 30;
    int drift = int((ticks / day) % w);
    for (int y = 0; y < h; ++y) {
        int lat = latitude(y), band = std::abs(lat);
        int east = (band > 30 && band < 65) ? 1 : -1;
        int heat = season * lat / 500;
        int offset = (2 * w - east * drift * 2) % w;
        const auto* row = fronts.data() + y * w;
        for (int x = 0; x < w; ++x) {
            int i = y * w + x;
            auto& c = cells[i];
            auto& air = climate[i];
            int front = row[(x + offset) % w];
            int gust = front / 12;
            c.temperature = air.mean + (c.land() ? heat : heat / 2) + gust / 2;
            c.pressure = 1013 - air.altitude * 3 - gust * 2 - (c.temperature - 15) / 3;
            c.windX = east * (6 + std::abs(gust) / 2) + c.currentX / 2;
            c.windY = (lat > 0 ? -east : east) * 3 + gust / 2;
            c.cloud = percent(air.moisture + front / 2 - 6);
            c.rain = percent(2 * (c.cloud - 52) + gust);
            c.weather = c.rain > 75 && gust > 5 ? Weather::Storm
                        : c.rain > 10           ? (c.temperature <= 0 ? Weather::Snow : Weather::Rain)
                        : c.cloud > 40          ? Weather::Cloudy
                                                : Weather::Clear;
        }
    }
}
void Planet::provinces() {
    // Multi-source growth never crosses a coast. Give disconnected islands
    // and lakes their own center even if the sampling grid missed them.
    std::vector<int> queue;
    queue.reserve(size);
    auto add = [&](int i) {
        cells[i].region = int(centers.size());
        centers.push_back(i);
        queue.push_back(i);
    };
    int land = int(std::count_if(cells.begin(), cells.end(), [](const auto& c) { return c.land(); }));
    int stride = 6 + 4 * land / size;
    for (int y = 0; y < h; y += stride) {
        int band = std::abs(latitude(y));
        int width = stride * (1 + band * band / 2800);
        for (int x = 0; x < w; x += width) {
            U key = mix(seed ^ U(y * w + x));
            int i =
                index(std::min(w - 1, x + int(key % width)), std::min(h - 1, y + int((key >> 16) % stride)));
            if (cells[i].region < 0)
                add(i);
        }
    }
    auto grow = [&] {
        for (std::size_t k = 0; k < queue.size(); ++k) {
            int i = queue[k];
            adjacent(i, [&](int j) {
                if (cells[j].region < 0 && cells[j].land() == cells[i].land()) {
                    cells[j].region = cells[i].region;
                    queue.push_back(j);
                }
            });
        }
        queue.clear();
    };
    grow();
    for (int i = 0; i < size; ++i) {
        if (cells[i].region < 0) {
            add(i);
            grow();
        }
    }
}
void Planet::claim(int center, int country) {
    int region = cells[center].region;
    for (auto& c : cells)
        if (c.region == region)
            c.owner = country;
}
void Planet::found(bool grand) {
    constexpr std::string_view names[]{"Aster",  "Varin", "Kesh",  "Luma",  "Orra",  "Neris",
                                       "Talem",  "Sova",  "Dara",  "Miren", "Enna",  "Rian",
                                       "Altora", "Vesk",  "Korin", "Ophra", "Aldis", "Canto",
                                       "Brava",  "Dalun", "Sarin", "Korva", "Lydor", "Esan"};
    int spacing = grand ? 27 : 38;
    std::vector<int> choice(centers.size(), -1), score(size);
    for (int i = 0; i < size; ++i) {
        auto& c = cells[i];
        if (!c.land())
            continue;
        score[i] = c.population + c.soil + int(mix(seed + U(i)) % 73);
        int& best = choice[c.region];
        if (best < 0 || score[i] > score[best])
            best = i;
    }
    std::erase(choice, -1);
    std::sort(choice.begin(), choice.end(),
              [&](int a, int b) { return score[a] != score[b] ? score[a] > score[b] : a < b; });
    for (int i : choice) {
        if (!countries.empty() && score[i] < 100)
            break;
        if (std::any_of(countries.begin(), countries.end(),
                        [&](const Country& p) { return distance(i, p.capital) < spacing * spacing; }))
            continue;
        claim(i, int(countries.size()));
        settle(cells[i]);
        cells[i].market = true;
        cells[i].knowledge = 20 + int(mix(seed ^ U(i)) % 22);
        centers[cells[i].region] = i;
        countries.push_back({std::string(names[countries.size()]), i, 100});
        if (grand)
            countries.back().emblem = int(countries.size()) - 1;
        if (countries.size() == (grand ? std::size(names) : 12u))
            break;
    }
    // Expand by whole neighboring regions. Adjacent owners share a border,
    // but no province can be split between two states.
    for (int pass = 0; pass < 2; ++pass) {
        std::vector<int> owner(centers.size(), -1);
        for (int i = 0; i < size; ++i) {
            if (cells[i].owner < 0)
                continue;
            adjacent(i, [&](int j) {
                if (cells[j].land() && cells[j].owner == -1)
                    owner[cells[j].region] = cells[i].owner;
            });
        }
        for (auto& c : cells)
            if (c.owner == -1)
                c.owner = owner[c.region];
    }
    std::vector<int> towns(countries.size());
    for (int i : choice) {
        int p = cells[i].owner;
        if (p < 0 || towns[p] >= 3 || distance(i, countries[p].capital) < 25)
            continue;
        settle(cells[i]);
        ++towns[p];
        connect(i);
    }
}
bool Planet::connect(int origin) {
    // A breadth-first search picks the nearest new market by land. Preserve
    // the actual contiguous route for rendering and monthly exchanges.
    std::vector<int> previous(size, -1), queue{origin};
    previous[origin] = origin;
    for (std::size_t k = 0; k < queue.size(); ++k) {
        int i = queue[k];
        if (i != origin && cells[i].settled &&
            std::none_of(routes.begin(), routes.end(), [&](const auto& route) {
                return (route.from == i && route.to == origin) || (route.from == origin && route.to == i);
            })) {
            Route route{origin, i, 0, {}};
            for (int j = i;; j = previous[j]) {
                cells[j].road = true;
                route.path.push_back(j);
                if (j == origin)
                    break;
            }
            std::reverse(route.path.begin(), route.path.end());
            routes.push_back(std::move(route));
            return true;
        }
        adjacent(i, [&](int j) {
            if (previous[j] < 0 && cells[j].land()) {
                previous[j] = i;
                queue.push_back(j);
            }
        });
    }
    return false;
}
void Planet::totals() {
    for (auto& country : countries)
        country.population = country.trade = 0;
    for (auto& c : cells)
        if (c.owner >= 0)
            countries[c.owner].population += c.population;
    for (auto& route : routes) {
        auto& a = cells[route.from];
        auto& b = cells[route.to];
        int supply = std::min(a.population, b.population) / 80;
        bool complementary =
            a.resource != b.resource && a.resource != Resource::None && b.resource != Resource::None;
        int demand = 1 + complementary + a.market + b.market;
        route.volume = std::max(1, supply * demand * 8 / (8 + int(route.path.size())));
        countries[a.owner].trade += route.volume;
        if (a.owner != b.owner)
            countries[b.owner].trade += route.volume;
    }
}
void Planet::economy() {
    migrants = 0;
    for (auto& c : cells) {
        if (!c.population)
            continue;
        int capacity =
            c.soil * 4 + 30 + 480 * c.settled + 360 * c.farm + 140 * c.market + 80 * c.road + 3 * c.knowledge;
        if (c.weather == Weather::Storm || c.temperature < -12 || c.temperature > 40)
            capacity = capacity * 3 / 4;
        int change = capacity - c.population;
        c.population += std::clamp(change / 18, -18, 12);
        if (c.school)
            c.knowledge = percent(c.knowledge + 3);
        if (c.farm)
            c.forest = std::max(0, c.forest - 2);
    }
    for (const auto& route : routes) {
        auto& from = cells[route.from];
        auto& to = cells[route.to];
        if (!managedMigration) {
            auto appeal = [](const Cell& c) {
                return c.soil + 20 * c.market + 25 * c.farm + 15 * c.school + c.knowledge - c.population / 10;
            };
            int gap = appeal(to) - appeal(from);
            Cell& source = gap > 0 ? from : to;
            Cell& target = gap > 0 ? to : from;
            int count = std::min({source.population / 18, std::abs(gap) / 5, route.volume + 1,
                                  std::max(0, 3000 - target.population)});
            source.population -= count;
            target.population += count;
            migrants += count;
        }
        int insight = std::max(from.knowledge, to.knowledge);
        for (int i : route.path) {
            auto& c = cells[i];
            if (c.population && c.knowledge < insight)
                c.knowledge += std::min(2, insight - c.knowledge);
        }
    }
    for (auto& country : countries)
        country.gold = std::min(1000000, country.gold + 2 + country.trade / 3);
    // Rivals develop their capitals and settle a productive border each year.
    for (int p = 1; p < int(countries.size()); ++p) {
        auto& capital = cells[countries[p].capital];
        if (!capital.school)
            act(Action::School, countries[p].capital, p);
        else if (!capital.farm)
            act(Action::Farm, countries[p].capital, p);
    }
    if (ticks % year == 0) {
        std::vector<int> best(countries.size(), -1);
        for (int i = 0; i < size; ++i) {
            if (!cells[i].land() || cells[i].owner >= 0)
                continue;
            adjacent(i, [&](int j) {
                int p = cells[j].owner;
                if (p > 0 && (best[p] < 0 || cells[i].soil > cells[best[p]].soil))
                    best[p] = i;
            });
        }
        for (int p = 1; p < int(countries.size()); ++p) {
            int i = best[p];
            if (i >= 0 && cells[i].owner < 0 && act(Action::Settle, i, p).empty())
                act(Action::Road, i, p);
        }
    }
    totals();
}
std::string Planet::act(Action a, int i, int p) {
    if (a < Action::Settle || a > Action::Capital)
        return "Unknown action";
    if (i < 0 || i >= size || p < 0 || p >= int(countries.size()))
        return "Choose a country and a location";
    auto& c = cells[i];
    auto& state = countries[p];
    if (!c.land())
        return "Choose land";
    if (c.owner >= 0 && c.owner != p)
        return "Another country owns this region";
    if (state.gold < cost(a))
        return "Not enough gold";
    if (c.owner < 0 && a != Action::Settle && a != Action::Claim)
        return "Claim this region first";
    switch (a) {
    case Action::Settle:
        if (c.settled)
            return "Already settled";
        if (c.owner < 0)
            claim(i, p);
        settle(c);
        break;
    case Action::Claim: {
        if (c.owner == p)
            return "Already owned";
        bool border = false;
        for (int j = 0; j < size && !border; ++j)
            if (cells[j].region == c.region)
                adjacent(j, [&](int k) { border |= cells[k].owner == p; });
        if (!border)
            return "Choose a bordering region or found a colony";
        claim(i, p);
        break;
    }
    case Action::Road:
        if (!c.settled)
            return "Start at a settlement";
        if (!connect(i))
            return "No new settlement reachable by land";
        break;
    case Action::Farm:
        if (c.farm)
            return "Farm already built";
        c.farm = true;
        c.population += 30;
        break;
    case Action::Market:
        if (!c.settled || c.market)
            return "Choose a settlement without a market";
        c.market = true;
        break;
    case Action::School:
        if (!c.settled || c.school)
            return "Choose a settlement without a school";
        c.school = true;
        break;
    case Action::Capital:
        if (!c.settled || i == state.capital)
            return "Choose another settlement";
        centers[c.region] = state.capital = i;
        break;
    }
    state.gold -= cost(a);
    totals();
    return {};
}
Planet::Date Planet::date() const {
    return {int(ticks / year) + 1, int(ticks / month % 12) + 1, int(ticks / day % 30) + 1,
            int(ticks % day / 6), int(ticks % 6) * 10};
}
void Planet::advance(std::uint64_t count) {
    constexpr auto maxTicks = std::uint64_t(std::numeric_limits<int>::max()) * year - 1;
    if (ticks > maxTicks || count > maxTicks - ticks)
        throw std::overflow_error("Planet date out of range");
    // Weather is a function of the date. Only month boundaries and the
    // requested final day are observable, so long steps need no daily loop.
    auto finish = ticks + count;
    while (ticks / month < finish / month) {
        ticks = (ticks / month + 1) * month;
        weather();
        economy();
    }
    auto previous = ticks;
    ticks = finish;
    if (ticks / day != previous / day)
        weather();
}
namespace {
constexpr int rates[]{1, 2, 4, 8, 12, 24, 48, 72, 144, 288, 432, 720, 1440, 2160, 4320};
}
int Planet::nextTickMs() const {
    if (speed < 0 || speed >= int(std::size(rates)))
        return -1;
    return (1000 - remainder + rates[speed] - 1) / rates[speed];
}
std::uint64_t Planet::elapsedTicks(int elapsedMs) {
    if (speed < 0 || speed >= int(std::size(rates)) || elapsedMs <= 0)
        return false;
    auto total = std::uint64_t(elapsedMs) * rates[speed] + remainder;

    remainder = int(total % 1000);
    return total / 1000;
}
bool Planet::update(int elapsedMs) {
    auto delta = elapsedTicks(elapsedMs);
    if (delta)
        advance(delta);
    return delta != 0;
}
} // namespace globe
