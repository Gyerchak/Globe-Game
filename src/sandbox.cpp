#include "sandbox.hpp"
#include "render/geography.hpp"
#include <array>
#include <fstream>
#include <algorithm>
#include <stdexcept>
namespace globe {
namespace {
std::vector<uint8_t> heights() {
    // Only read one row per simulation latitude. The cached atlas counts
    // mixed coast texels separately from their averaged height code.
    std::ifstream in(Geography::path, std::ios::binary);
    constexpr auto w = Geography::atlasW, h = Geography::atlasH;
    constexpr size_t offset = Geography::length - w * h * 4;
    std::array<uint8_t, w * 4> row;
    std::vector<uint8_t> result(Planet::size);
    for (int y = 0; y < Planet::h; y++) {
        in.seekg(offset + size_t((2 * y + 1) * h / (2 * Planet::h)) * w * 4);
        if (!in.read(reinterpret_cast<char*>(row.data()), row.size()))
            throw std::runtime_error("Earth cache missing");
        for (int x = 0; x < Planet::w; x++) {
            int i = ((2 * x + 1 + (y & 1)) * w / (2 * Planet::w) % w) * 4;
            result[y * Planet::w + x] = row[i + 2] >= 128 ? std::max(1, int(row[i])) : 0;
        }
    }
    return result;
}
} // namespace
Sandbox::Sandbox(bool real, uint32_t seed, int level, int age, int core, int radius,
                 std::vector<uint8_t> terrain)
    : earth(real), original(std::move(terrain)),
      planet(seed, real ? 0 : level, real ? heights() : original, age, core, radius),
      pixels(Planet::size * 4) {
    if (planet.countries.empty())
        throw std::runtime_error("No habitable region. Try a lower sea level.");
    selected = planet.countries.front().capital;
    measure();
}
void Sandbox::measure() {
    progress = {};
    stats.assign(planet.countries.size(), {});
    for (auto center : planet.centers) {
        int f = planet.cells[center].owner;
        if (f >= 0)
            ++stats[f].regions;
    }
    towns.clear();
    for (int id = 0; id < Planet::size; id++) {
        auto& c = planet.cells[id];
        if (c.settled)
            towns.push_back(id);
        if (c.owner >= 0) {
            auto& data = stats[c.owner];
            data.towns += c.settled;
            data.schools += c.school;
            data.markets += c.market;
            data.education += int64_t(c.knowledge) * c.population;
        }
        if (c.owner == 0) {
            progress[0] += c.school;
            progress[1] += c.market;
        }
    }
    for (auto& r : planet.routes)
        progress[2] += planet.cells[r.from].owner == 0;
}
void Sandbox::select(int i) {
    if (i < 0 || i >= Planet::size)
        return;
    if (selected != i)
        changed = true;
    selected = i;
    dirty = true;
}
std::string Sandbox::apply(Planet::Action a) {
    if (planet.ticks >= limit)
        return "The century is complete";
    if (moves.size() >= 20000)
        return "Order limit reached";
    auto result = planet.act(a, selected);
    if (result.empty()) {
        moves.push_back({planet.ticks, selected, int(a)});
        dirty = changed = true;
        measure();
    }
    return result;
}
std::string Sandbox::command(Strategy::Command order) {
    if (planet.ticks >= limit || moves.size() >= 20000)
        return "Order limit reached";
    auto message = strategy.act(planet, order, selected);
    if (message.empty()) {
        moves.push_back({planet.ticks, selected, 8 + int(order)});
        dirty = changed = true;
        measure();
    }
    return message;
}
void Sandbox::step(uint64_t ticks) {
    if (!ticks || planet.ticks >= limit)
        return;
    const auto start = planet.ticks;
    auto finish = start + std::min(ticks, limit - start);
    if (!strategy.active)
        planet.advance(finish - start);
    else
        while (planet.ticks < finish) {
            auto delta = std::min(finish - planet.ticks, Planet::month - planet.ticks % Planet::month);
            planet.advance(delta);
            if (planet.ticks % Planet::month == 0)
                strategy.month(planet);
        }
    changed = true;
    if (planet.ticks / Planet::month != start / Planet::month) {
        measure();
        dirty = true;
    }
    if (layer == 2 && planet.ticks / Planet::day != start / Planet::day)
        dirty = true;
    if (planet.ticks >= limit)
        planet.speed = 15;
}
void Sandbox::update(float seconds) {
    uint64_t then = planet.ticks;
    if (then >= limit) {
        planet.speed = 15;
        return;
    }
    if (planet.speed == 15)
        return;
    milliseconds += std::clamp(seconds, 0.f, .1f) * 1000;
    int dt = int(milliseconds);
    milliseconds -= dt;
    step(planet.elapsedTicks(dt));
}
bool Sandbox::save(const std::filesystem::path& path) const {
    auto tmp = path;
    tmp += ".tmp";
    std::ofstream out(tmp, std::ios::binary);
    out << "GLOBE-WORLD-2 "
        << (earth              ? 1
            : original.empty() ? 0
                               : 2)
        << ' ' << planet.seed << ' ' << planet.seaLevel << ' ' << planet.age << ' ' << planet.core << ' '
        << planet.radius << ' ' << planet.ticks << ' ' << selected << ' ' << rate << ' ' << layer << ' '
        << moves.size() << '\n';
    if (!original.empty())
        out.write(reinterpret_cast<const char*>(original.data()), original.size());
    for (auto m : moves)
        out << m.time << ' ' << m.id << ' ' << int(m.action) << '\n';
    out << "END\n";
    out.close();
    if (!out)
        return false;
    std::error_code ec;
    std::filesystem::rename(tmp, path, ec);
    return !ec;
}
std::unique_ptr<Sandbox> Sandbox::restore(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    std::string version;
    int kind;
    uint32_t seed;
    uint64_t end;
    int level, cell, speed, mode, count, age, core, radius;
    if (!(in >> version >> kind >> seed >> level >> age >> core >> radius >> end >> cell >> speed >> mode >>
          count) ||
        (version != "GLOBE-WORLD-1" && version != "GLOBE-WORLD-2") || kind < 0 || kind > 2 ||
        end > limit + Planet::month || count < 0 || count > 20000 || cell < 0 || cell >= Planet::size ||
        speed < 0 || speed > 14 || mode < 0 || mode > 4)
        throw std::runtime_error("Invalid sandbox file");
    std::vector<uint8_t> terrain;
    if (kind == 2) {
        terrain.resize(Planet::size);
        if (version != "GLOBE-WORLD-2" || in.get() != '\n' ||
            !in.read(reinterpret_cast<char*>(terrain.data()), terrain.size()))
            throw std::runtime_error("Missing edited terrain");
    }
    auto next = std::make_unique<Sandbox>(kind == 1, seed, level, age, core, radius, std::move(terrain));
    auto& p = next->planet;
    for (int i = 0; i < count; i++) {
        uint64_t t;
        int id, a;
        if (!(in >> t >> id >> a) || t < p.ticks || t > end || id < 0 || id >= Planet::size || a < 0 ||
            (a == 7 || a > 15 || (a >= 8 && version == "GLOBE-WORLD-1")))
            throw std::runtime_error("Invalid sandbox order");
        next->step(t - p.ticks);
        next->select(id);
        if (!(a < 8 ? next->apply(Planet::Action(a)) : next->command(Strategy::Command(a - 8))).empty())
            throw std::runtime_error("World replay differs from saved game");
    }
    if (!(in >> version) || version != "END")
        throw std::runtime_error("Incomplete world save");
    next->step(end - p.ticks);
    next->measure();
    next->rate = speed;
    next->layer = mode;
    next->select(cell);
    next->changed = false;
    return next;
}
} // namespace globe
