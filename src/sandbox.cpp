#include "sandbox.hpp"
#include "earth_cache.hpp"
#include <array>
#include <fstream>
#include <mutex>
#include <algorithm>
#include <stdexcept>
namespace globe {
namespace {
std::vector<uint8_t> heights() {
    // Only read one row per simulation latitude. The cached atlas counts
    // mixed coast texels separately from their averaged height code.
    std::ifstream in(EarthCache::path, std::ios::binary);
    constexpr auto w = EarthCache::atlasW, h = EarthCache::atlasH;
    in.seekg(0, std::ios::end);
    auto end = in.tellg();
    if (end < std::streampos(w * h * 4))
        throw std::runtime_error("Earth cache missing");
    auto offset = std::streamoff(end) - w * h * 4;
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
                 std::vector<uint8_t> terrain, int openingYear)
    : earth(real), original(std::move(terrain)),
      planet(seed, real ? 0 : level, real ? heights() : original, age, core, radius, openingYear != 0),
      pixels(Planet::size * 4) {
    if (planet.countries.empty())
        throw std::runtime_error("No habitable region. Try a lower sea level.");
    if (openingYear != 0 && openingYear != 1444 && openingYear != 1836 && openingYear != 1936)
        throw std::runtime_error("Unknown campaign date");
    opening = openingYear;
    if (grand()) {
        limit = uint64_t(endYear - opening) * Planet::year;
        planet.managedMigration = strategy.active = strategy.grand = true;
        strategy.era = (opening >= 1836) + (opening >= 1936);
        strategy.inventions = strategy.era ? 3 : 0;
        academy.initialise(opening);
        strategy.works = strategy.era;
        strategy.materiel = 12 * strategy.era;
        for (auto& nation : planet.countries)
            nation.gold += strategy.era * 40;
        dynasty.initialise(planet);
        society.initialise(planet);
        provinces.initialise(planet);
        council();
        rate = 12;
    }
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
    if (!grand())
        return;
    // A broad country is only one possible route to first place. Relative
    // output and reach use the same scale as wellbeing and education.
    int population = 1, trade = 1, territory = 1;
    for (size_t i = 0; i < stats.size(); ++i) {
        population = std::max(population, planet.countries[i].population);
        trade = std::max(trade, planet.countries[i].trade);
        territory = std::max(territory, stats[i].regions);
    }
    for (size_t i = 0; i < stats.size(); ++i) {
        const auto& country = planet.countries[i];
        auto& data = stats[i];
        data.merit = {int(100LL * country.population / population), 100 * data.regions / territory,
                      int(100LL * country.trade / trade),
                      int(data.education / std::max(1, country.population)), society.states[i].wellbeing};
        for (int component : data.merit)
            data.score += component;
    }
    for (auto& nation : stats)
        nation.rank = 1 + int(std::count_if(stats.begin(), stats.end(),
                                            [&](const Stats& other) { return other.score > nation.score; }));
}
void Sandbox::select(int i) {
    if (i < 0 || i >= Planet::size)
        return;
    if (selected != i)
        changed = true;
    selected = i; // Rendering tracks both sides of selection changes.
}
std::string Sandbox::apply(Planet::Action a) {
    if (planet.ticks >= limit)
        return "The campaign is complete";
    if (moves.size() >= 32000)
        return "Order limit reached";
    auto result = planet.act(a, selected);
    if (result.empty()) {
        if (grand() &&
            (a == Planet::Action::Claim || a == Planet::Action::Settle || a == Planet::Action::Capital))
            provinces.sync(planet);
        moves.push_back({planet.ticks, selected, int(a)});
        dirty = changed = true;
        measure();
    }
    return result;
}
std::string Sandbox::command(Strategy::Command order) {
    if (planet.ticks >= limit || moves.size() >= 32000)
        return "Order limit reached";
    auto message = strategy.act(planet, order, selected);
    if (message.empty()) {
        if (grand()) {
            if (order == Strategy::Command::Annex)
                provinces.sync(planet);
            if (order != Strategy::Command::Next)
                record(strategy.event);
        }
        moves.push_back({planet.ticks, selected, 8 + int(order)});
        dirty = changed = true;
        measure();
    }
    return message;
}
std::string Sandbox::issue(int code, int id) {
    if (id < 0 || id >= Planet::size || code < 0 || code == 7 || (!grand() && code > 15))
        return "Invalid order";
    int previous = selected;
    selected = id;
    std::string error;
    if (code < 7)
        error = apply(Planet::Action(code));
    else if (code < 8 + int(Strategy::Command::Count))
        error = command(Strategy::Command(code - 8));
    else if (code >= 40 && code < 160)
        error = decree(Office(code / 20 * 20), code % 20);
    else
        error = "Unknown world order";
    if (!error.empty())
        selected = previous;
    return error;
}
void Sandbox::choose(int country) {
    if (!canChoose() || country <= 0 || country >= int(planet.countries.size()))
        return;
    // Undo the preceding choice first. Only the original founding index
    // needs to be recorded even if the player previews every realm.
    int next = country == crown ? 0 : country;
    auto exchange = [&](int i) {
        if (!i)
            return;
        for (auto& c : planet.cells) {
            if (c.owner == 0)
                c.owner = i;
            else if (c.owner == i)
                c.owner = 0;
        }
        std::swap(planet.countries[0], planet.countries[i]);
        std::swap(society.states[0], society.states[i]);
        std::swap(dynasty.courts[0], dynasty.courts[i]);
    };
    exchange(crown);
    exchange(next);
    crown = next;
    dirty = true;
    provinces.initialise(planet);
    council();
    measure();
    select(planet.countries[0].capital);
}
std::string Sandbox::paintProvince(int cellId, int owner) {
    if (cellId < 0 || cellId >= Planet::size || !planet.cells[cellId].land())
        return "Choose a land province";
    if (owner < -1 || owner >= int(planet.countries.size()))
        return "Choose a founding country or free land";
    const Boundary edit{planet.centers[planet.cells[cellId].region], planet.emblem(owner)};
    return redraw({&edit, 1}, false);
}
std::string Sandbox::setCenter(int cellId) {
    if (cellId < 0 || cellId >= Planet::size)
        return "Select a province centre";
    const Boundary edit{cellId, planet.emblem(planet.cells[cellId].owner)};
    return redraw({&edit, 1}, false);
}
std::string Sandbox::redraw(std::span<const Boundary> edits, bool restoring) {
    if (!canEditBorders())
        return "Pause before the first order to edit the map";
    auto& p = planet;
    // Validate the entire batch before touching any cells. A journal with many
    // edits still performs one census and one update of the trade network.
    std::vector<int> owners(p.centers.size(), -2);
    bool transfer = false;
    for (auto edit : edits) {
        if (edit.center < 0 || edit.center >= Planet::size || edit.emblem < -1 ||
            edit.emblem >= int(p.countries.size()))
            return "Invalid province or founding country";
        auto& cell = p.cells[edit.center];
        int id = cell.region;
        if (owners[id] != -2)
            return "Duplicate founding province";
        int owner = -1;
        for (int i = 0; i < int(p.countries.size()); ++i) {
            if (p.emblem(i) == edit.emblem)
                owner = i;
            if (p.cells[p.countries[i].capital].region == id)
                return "Capital provinces are fixed";
        }
        if (p.emblem(owner) != edit.emblem || (owner >= 0 && !cell.land()))
            return "Invalid founding owner";
        if (owner == cell.owner && edit.center == p.centers[id])
            return restoring ? "Unchanged founding province" : "";
        owners[id] = owner;
        transfer |= owner != cell.owner;
    }
    if (transfer) {
        for (int town : towns)
            if (owners[p.cells[town].region] == -1)
                return "A town needs an owner";
        for (const auto& route : p.routes)
            if (owners[p.cells[route.from].region] == -1 || owners[p.cells[route.to].region] == -1)
                return "A trade route needs owned endpoints";
    }
    for (auto edit : edits) {
        const auto& cell = p.cells[edit.center];
        int id = cell.region;
        Boundary before{p.centers[id], p.emblem(cell.owner)};
        auto& revision = founding.try_emplace(id, Revision{before, edit}).first->second;
        revision.current = edit;
        if (edit == revision.original)
            founding.erase(id);
        p.centers[id] = edit.center;
    }
    if (transfer) {
        for (auto& cell : p.cells)
            if (owners[cell.region] != -2)
                cell.owner = owners[cell.region];
        p.totals();
        society.initialise(p);
        provinces.initialise(p);
        council();
        measure();
    }
    dirty = changed = true;
    return {};
}
void Sandbox::record(std::string text) {
    if (text.empty())
        return;
    if (chronicle.size() >= 24)
        chronicle.erase(chronicle.begin());
    chronicle.push_back({year(), planet.date().month, std::move(text)});
}
void Sandbox::council() {
    auto& court = dynasty.courts.front();
    strategy.ally = court.ally;
    strategy.commandBonus = court.effects().command;
    for (size_t i = 0; i < society.states.size(); ++i)
        society.states[i].support = dynasty.courts[i].effects().support;
}
std::string Sandbox::decree(Office office, int index) {
    if (!grand() || planet.ticks >= limit || moves.size() >= 32000)
        return "Campaign order unavailable";
    std::string error;
    if (office == Office::Court) {
        int seat = planet.cells[selected].owner;
        if (!index && seat >= 0 && seat == strategy.enemy)
            return "Make peace before arranging a marriage";
        error = dynasty.act(planet, index, seat);
        if (error.empty()) {
            council();
            dispatch = dynasty.event;
        }
    } else if (office == Office::Society) {
        auto label = society.label(index);
        error = society.act(planet, index, selected);
        if (error.empty())
            dispatch = std::move(label);
    } else if (office == Office::Province) {
        error = provinces.act(planet, index, selected);
        if (error.empty())
            dispatch = std::string(Provinces::label(index)) + " in province " +
                       std::to_string(planet.cells[selected].region + 1);
    } else if (office == Office::Treasury) {
        error = treasury.act(planet, society, provinces, strategy, index);
        if (error.empty())
            dispatch = treasury.event;
    } else if (office == Office::Academy) {
        error = academy.act(planet, strategy, provinces, index, year());
        if (error.empty())
            dispatch = academy.event;
    } else if (office == Office::Decision) {
        error = petition.act(planet, dynasty, society, strategy, index);
        if (error.empty()) {
            dispatch = petition.event;
            council();
        }
    } else
        return "Unknown order";
    if (error.empty()) {
        record(dispatch);
        moves.push_back({planet.ticks, selected, int(office) + index});
        measure();
        dirty = changed = true;
    }
    return error;
}
void Sandbox::monthly() {
    int era = (year() >= 1836) + (year() >= 1936);
    if (era != strategy.era) {
        strategy.era = era;
        record(era == 1 ? "Arsenals, artillery and battle plans available"
                        : "Armour and third corps available");
    }
    int previous = dynasty.courts[0].generation;
    dynasty.month(planet);
    if (previous != dynasty.courts[0].generation)
        record(dynasty.event);
    council();
    for (size_t i = 0; i < planet.countries.size(); ++i) {
        auto& balance = planet.countries[i].gold;
        balance = std::min(1000000, balance + dynasty.courts[i].effects().income);
    }
    society.month(planet, strategy.pact, strategy.enemy);
    record(society.event);
    const auto& home = society.states[0];
    provinces.month(planet, home.legitimacy, strategy.pact, strategy.enemy);
    record(provinces.event);
    academy.month(planet, strategy, society, provinces, year());
    record(academy.event);
    strategy.foodPrice = home.grainPrice;
    strategy.toolsPrice = home.toolsPrice;
    strategy.discontent = home.unrest;
    auto last = strategy.event;
    strategy.month(planet);
    if (last != strategy.event)
        record(strategy.event);
    int deadline = petition.remaining;
    petition.month(planet, dynasty, society, strategy);
    if ((deadline > 0) != (petition.remaining > 0)) {
        record(petition.event);
        council();
    }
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
            int before = planet.countries.front().gold;
            planet.advance(delta);
            if (planet.ticks % Planet::month == 0) {
                if (grand()) {
                    monthly();
                    treasury.month(planet, society, provinces, strategy, before);
                    record(treasury.event);
                    netGold = treasury.net;
                } else
                    strategy.month(planet);
            }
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
void Sandbox::update(double seconds) {
    uint64_t then = planet.ticks;
    if (then >= limit) {
        planet.speed = 15;
        return;
    }
    if (planet.speed == 15)
        return;
    milliseconds += std::clamp(seconds, 0., 1.05) * 1000;
    int dt = int(milliseconds);
    milliseconds -= dt;
    step(planet.elapsedTicks(dt));
}
bool Sandbox::save(const std::filesystem::path& path) const {
    // Separate snapshots can autosave to the same path concurrently.
    static std::mutex writes;
    const std::lock_guard lock(writes);
    auto tmp = path;
    tmp += ".tmp";
    std::ofstream out(tmp, std::ios::binary);
    out << (!founding.empty() ? "GLOBE-WORLD-4 "
            : grand()         ? "GLOBE-WORLD-3 "
                              : "GLOBE-WORLD-2 ")
        << (earth              ? 1
            : original.empty() ? 0
                               : 2)
        << ' ' << planet.seed << ' ' << planet.seaLevel << ' ' << planet.age << ' ' << planet.core << ' '
        << planet.radius << ' ' << planet.ticks << ' ' << selected << ' ' << rate << ' ' << layer << ' '
        << moves.size();
    if (grand())
        out << ' ' << opening << ' ' << crown;
    if (!founding.empty())
        out << ' ' << founding.size();
    out << '\n';
    if (!original.empty())
        out.write(reinterpret_cast<const char*>(original.data()), original.size());
    for (const auto& [id, revision] : founding)
        out << revision.current.center << ' ' << revision.current.emblem << '\n';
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
        (version != "GLOBE-WORLD-1" && version != "GLOBE-WORLD-2" && version != "GLOBE-WORLD-3" &&
         version != "GLOBE-WORLD-4") ||
        kind < 0 || kind > 2 || count < 0 || count > 32000 || cell < 0 || cell >= Planet::size || speed < 0 ||
        speed > 14 || mode < 0 || mode > 4)
        throw std::runtime_error("Invalid sandbox file");
    int openingYear = 0, seat = 0;
    bool edited = version == "GLOBE-WORLD-4";
    bool modern = edited || version == "GLOBE-WORLD-3";
    if (modern && (!(in >> openingYear >> seat) || openingYear == 0))
        throw std::runtime_error("Missing campaign settings");
    int revisions = 0;
    if (edited && (!(in >> revisions) || revisions <= 0 || revisions > Planet::size))
        throw std::runtime_error("Invalid founding changes");
    std::vector<uint8_t> terrain;
    if (kind == 2) {
        terrain.resize(Planet::size);
        if (version == "GLOBE-WORLD-1" || in.get() != '\n' ||
            !in.read(reinterpret_cast<char*>(terrain.data()), terrain.size()))
            throw std::runtime_error("Missing edited terrain");
    }
    auto next =
        std::make_unique<Sandbox>(kind == 1, seed, level, age, core, radius, std::move(terrain), openingYear);
    if (end > next->limit || seat < 0 || seat >= int(next->planet.countries.size()))
        throw std::runtime_error("Campaign outside its bounds");
    if (modern)
        next->choose(seat);
    auto& p = next->planet;
    if (edited) {
        if (revisions > int(p.centers.size()))
            throw std::runtime_error("Too many founding changes");
        std::vector<Boundary> edits(revisions);
        for (auto& edit : edits)
            if (!(in >> edit.center >> edit.emblem))
                throw std::runtime_error("Incomplete founding changes");
        auto error = next->redraw(edits, true);
        if (!error.empty())
            throw std::runtime_error(error);
    }
    for (int i = 0; i < count; i++) {
        uint64_t t;
        int id, a;
        if (!(in >> t >> id >> a) || t < p.ticks || t > end || id < 0 || id >= Planet::size || a < 0 ||
            (a == 7 || (!modern && a > 15) || (a >= 8 && version == "GLOBE-WORLD-1")))
            throw std::runtime_error("Invalid sandbox order");
        next->step(t - p.ticks);
        if (!next->issue(a, id).empty())
            throw std::runtime_error("World replay differs from saved game");
    }
    if (!(in >> version) || version != "END" || (edited && !(in >> std::ws).eof()))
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
