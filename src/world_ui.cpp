#include "app.hpp"
#include "world_map.hpp"
#include <algorithm>
#include <array>
#include <format>
#include <cmath>

namespace globe {
using std::format;
using std::string;
namespace {
constexpr string_view layers[]{"Terrain", "Realms", "Weather", "Goods", "People"};
constexpr string_view tips[]{"Found a town and take unclaimed land",
                             "Connect to the nearest unlinked town by land",
                             "Grow the local population and clear forest",
                             "Increase demand and trade on connected roads",
                             "Teach the population and spread knowledge",
                             "Annex an adjacent unoccupied province",
                             "Move your capital and the center of this province"};
constexpr string_view legend[]{"Rivers in cyan   /   Roads in amber",
                               "Sovereign borders   /   Ivory marks your selection",
                               "Blue to red by heat   /   Cyan rain   /   Violet storms",
                               "Gold grain   /   Green timber   /   Orange copper",
                               "Amber population   /   Cyan knowledge   /   Ivory both"};
} // namespace
void App::showSetup() {
    panel = Panel::Create;
    canRestore = !quiet && std::filesystem::exists(storage / "saves/world.sav");
    notice.clear();
    noticeUntil = 0;
}
void App::createWorld(bool resume) {
    try {
        auto candidate = resume ? Sandbox::restore(storage / "saves/world.sav")
                                : std::make_unique<Sandbox>(useEarth, newSeed, seaLevel, age, core, radius,
                                                            std::vector<uint8_t>{}, openingYear);
        offlineWorld = std::move(candidate);
        sim = offlineWorld.get();
        overviewDirty = true;
    } catch (const std::exception& e) {
        panel = Panel::Create;
        notice = e.what();
        return;
    }
    mode = Mode::Sandbox;
    desk = countryPage = 0;
    if (sim->grand())
        openingYear = sim->opening;
    panel = Panel::None;
    hidden = false;
    grid = layer = 0;
    noticeUntil = 0;
    checkpointAfter = SDL_GetTicks() + 30000;
    place(sim->selected);
}
void App::checkpoint() {
    if (!quiet && !editor && !borderDraft && offlineWorld && sim->changed)
        saveWorld(true);
}
void App::saveWorld(bool silent) {
    if (borderDraft)
        return;
    if (councilRoom())
        return message("The server saves the council after every order");
    if (!sim || quiet)
        return;
    checkpointAfter = SDL_GetTicks() + 30000;
    if (sim->save(storage / "saves/world.sav")) {
        sim->changed = false;
        if (!silent)
            message("World saved");
    } else
        message("World save failed");
}
void App::place(int id) {
    surveyPin.reset();
    sim->select(id);
    auto v = cellDegrees(id);
    cam = {};
    cam.lat = v.y;
    cam.lon = v.x;
    cam.altitude = cam.target = sim->grand() ? .92f : .59f;
    wheelAnchor.reset();
}
int App::cellAt(vec2 ll) const {
    float x = (ll.x / 360 + .5f) * Planet::w, y = (.5f - ll.y / 180) * Planet::h;
    int id = 0;
    float best = 10;
    for (int k = -1; k <= 1; ++k) {
        int row = std::clamp(int(y) + k, 0, Planet::h - 1);
        float shift = (row & 1) * .5f;
        int col = int(std::floor(x - shift));
        float dx = x - col - .5f - shift, dy = y - row - .5f;
        float dist = dx * dx + .75f * dy * dy;
        if (dist < best) {
            best = dist;
            id = Planet::index(col, row);
        }
    }
    return id;
}
void App::selectCell(vec2 ll, bool center) {
    int id = cellAt(ll);
    if (grid == 2 && sim->grand()) {
        sim->select(id);
        surveyPin = ll;
        if (center)
            focusSurvey(ll, std::min(cam.target, .032f));
    } else if (center)
        place(id);
    else
        sim->select(id);
    sound();
}
void App::action(Planet::Action order) {
    if (councilRoom())
        return councilOrder(int(order));
    auto error = sim->apply(order);
    if (error.empty()) {
        message(format("{}   /   {} gold spent", Planet::name(order), Planet::cost(order)));
        sound(true);
        checkpoint();
    } else
        message(error);
}
void App::changeSpeed(int delta) {
    if (councilRoom())
        return message("Pass to finish your orders for this month");
    auto& p = sim->planet;
    if (p.ticks >= sim->limit) {
        message("The campaign has ended");
        return;
    }
    if (delta == 0)
        p.speed = p.speed == 15 ? sim->rate : 15;
    else {
        sim->rate = std::clamp(sim->rate + delta, 0, 14);
        sim->changed = true;
        if (p.speed != 15)
            p.speed = sim->rate;
    }
}
void App::worldDialog() {
    hint.clear();
    spots.clear();
    registerBox({0, 0, width, height});
    ui.rect({0, 0, width, height}, 0x000913c5);
    float w = 742, h = 613, x = (width - w) * .5f, y = (height - h) * .5f, l = x + 34;
    panelBox({x, y, w, h});
    ui.compass({x + 47, y + 44}, 23, gold);
    bool setup = panel == Panel::Create;
    ui.text(Heading, {x + 88, y + 43}, setup ? "Grand campaign" : "World almanac");
    button({x + w - 70, y + 24, 39, 39}, "X", [this] { panel = Panel::None; });
    ui.rect({l, y + 85, w - 68, 1}, lineColor);
    if (setup) {
        ui.text(Small, {l, y + 117}, "CHOOSE THE TERRAIN", gold, 0, 1.8);
        button(
            {l, y + 140, 109, 44}, "Earth", [this] { useEarth = true; },
            "Start from the recovered Earth elevation atlas", useEarth);
        button(
            {l + 119, y + 140, 189, 44}, "Generate planet", [this] { useEarth = false; },
            "Shape a new planet with moving tectonic plates", !useEarth);
        button(
            {l + 318, y + 140, 163, 44}, "Edit terrain",
            [this] {
                createWorld();
                if (sim)
                    openEditor();
            },
            "Paint the selected world before founding countries");
        button(
            {l + 491, y + 140, 183, 44}, "Draw borders",
            [this] {
                createWorld();
                if (sim)
                    openBorders();
            },
            "Edit starting borders and province centres");
        ui.text(Body, {l, y + 215},
                useEarth
                    ? "Earth relief with newly generated societies. The planet controls apply to new terrain."
                    : "The same seed and settings reproduce the same planet and founding countries.",
                dim, 0, 0, w - 68);
        auto adjust = [&](int row, string_view name, string_view help, int& value, int step, int min, int max,
                          bool enabled) {
            float top = y + 254 + row * 47.f;
            ui.text(Bold, {l, top}, name, enabled ? paper : dim);
            ui.text(Body, {l + 146, top}, help, dim, 0, 0, 314);
            button(
                {x + 508, top - 16, 38, 32}, "-",
                [&value, step, min] { value = std::max(min, value - step); }, {}, false,
                enabled && value > min);
            ui.text(Mono, {x + 606, top}, std::to_string(value), enabled ? gold : dim, .5);
            button(
                {x + 670, top - 16, 38, 32}, "+",
                [&value, step, max] { value = std::min(max, value + step); }, {}, false,
                enabled && value < max);
        };
        adjust(0, "Seed", "Changes climate and settlements", newSeed, 1, 1, 999999, true);
        adjust(1, "Sea level", "Higher water covers more land", seaLevel, 5, 85, 170, !useEarth);
        adjust(2, "Age", "Older landscapes have softer relief", age, 10, 0, 100, !useEarth);
        adjust(3, "Core activity", "Stronger uplift at converging plates", core, 10, 0, 100, !useEarth);
        adjust(4, "Radius", "Larger planets get more plates", radius, 10, 0, 100, !useEarth);
        for (int i = 0; i < 3; i++) {
            int date = std::array{1444, 1836, 1936}[i];
            button(
                {l + 229 * i, y + 468, 216, 39},
                std::array{"1444   /   Crowns", "1836   /   Industry", "1936   /   Armour"}[i],
                [this, date] { openingYear = date; }, "Play through 2035. The clock starts paused.",
                openingYear == date);
        }
        if (!notice.empty())
            ui.text(Small, {l, y + 520}, notice, gold, 0, 0, 665);
        button({l, y + 533, 157, 48}, "Random seed",
               [this] { newSeed = 1 + int(SDL_GetTicksNS() % 999999); });
        button(
            {l + 169, y + 533, 206, 48}, "Resume world", [this] { createWorld(true); },
            "Load your most recent world", false, canRestore);
        button(
            {l + 387, y + 533, 287, 48}, "Begin campaign", [this] { createWorld(); },
            canRestore ? "A new world replaces the previous world when saved" : "Enter your capital", true);
    } else {
        const auto& p = sim->planet;
        ui.text(Small, {l, y + 117},
                format("{}    /    SEED {}    /    {} PROVINCES",
                       sim->earth              ? "EARTH"
                       : sim->original.empty() ? "GENERATED"
                                               : "EDITED",
                       p.seed, p.centers.size()),
                gold, 0, 1.5);
        const string_view lines[] = {
            "Select a hex to develop it. Use Go home to return to the capital.",
            "Settle an unclaimed province or claim land along your border. Farms support growth.",
            "Build a road from a town to link it to another town. Schools spread knowledge.",
            "Markets increase trade. Income arrives at the start of each month.",
            councilRoom()
                ? "Each player has two orders a month. Pass when done. Time advances after every seat passes."
                : "Space starts or pauses time. The speed buttons change how quickly days pass.",
            "Drag to rotate and pinch or scroll to zoom. Select a tile and press Locate to focus.",
            "Visit a foreign capital to arrange a marriage, sign a pact or declare war."};
        for (int i = 0; i < 7; i++)
            ui.text(Body, {l, y + 157 + 31.f * i}, lines[i], paper, 0, 0, 670);
        ui.rect({l, y + 375, 674, 1}, lineColor);
        ui.text(Small, {l, y + 402}, "YOUR CHARTER", gold, 0, 1.6);
        ui.text(Body, {l, y + 436},
                sim->grand()
                    ? "Build three schools, five markets and six roads. Manage your realm until 2036."
                    : "Develop three schools, five markets and six roads within 100 years.",
                paper);
        ui.text(Body, {l, y + 467},
                councilRoom()  ? "The host saves every order. The council continues while this panel is open."
                : sim->grand() ? "Before your first order, use Countries to choose a different realm. Enter "
                                 "advances one month."
                               : "Closing this menu resumes the previous clock speed.",
                dim, 0, 0, 670);
        if (councilRoom()) {
            button(
                {l, y + 533, 157, 48}, "Copy invite", [this] { copyInvite(); }, "Share privately", false,
                bool(server));
            button(
                {l + 349, y + 533, 153, 48}, "Leave room", [this] { home(); },
                server ? "Close this host and leave" : "Disconnect and return to menu");
            button({l + 514, y + 533, 160, 48}, "Back to map", [this] { panel = Panel::None; }, {}, true);
            return;
        }
        button({l, y + 533, 157, 48}, "Save world", [this] {
            saveWorld();
            panel = Panel::None;
        });
        button(
            {l + 349, y + 533, 153, 48}, "Main menu", [this] { home(); }, "Autosave this world and return");
        button(
            {l + 169, y + 533, 169, 48}, "Edit terrain", [this] { openEditor(); },
            "Work on a copy of the current terrain");
        button({l + 514, y + 533, 160, 48}, "Resume", [this] { panel = Panel::None; }, {}, true);
    }
}
void App::inspectWorld() {
    auto& s = *sim;
    auto& p = s.planet;
    auto& country = p.countries[0];
    auto& cell = p.cells[s.selected];
    auto date = p.date();
    auto pt = [&](int id) { return cam.project(cellNormal(id)); };
    if (s.grand()) {
        if (!logisticsMap())
            mapArrows();
        mapMarks();
    } else {
        if (cam.altitude < 1.6f) {
            for (const auto& route : p.routes) {
                bool highlight = route.from == s.selected || route.to == s.selected;
                std::optional<vec2> prev;
                for (int id : route.path) {
                    auto xy = pt(id);
                    if (xy && prev) {
                        ui.line(*xy, *prev, alpha(ink, 155), highlight ? 4 : 2.5);
                        ui.line(*xy, *prev, highlight ? paper : gold, highlight ? 2.3f : 1.3f);
                    }
                    prev = xy;
                }
            }
            for (int id : s.towns) {
                auto& town = p.cells[id];
                if (town.owner < 0 || id == p.countries[town.owner].capital)
                    continue;
                if (auto xy = pt(id);
                    xy && xy->x >= 0 && xy->x < width && xy->y >= 75 && xy->y < height - 70) {
                    ui.diamond(*xy, 7, ink);
                    ui.diamond(*xy, 5, countryTint(p.emblem(town.owner)));
                    if (town.school)
                        ui.circle(*xy, 9, paper, 1);
                    registerBox({xy->x - 8, xy->y - 8, 16, 16}, [this, id] { sim->select(id); });
                }
            }
        }
        for (size_t i = 0; i < p.countries.size(); ++i) {
            auto& nation = p.countries[i];
            auto xy = pt(nation.capital);
            if (!xy || xy->x < 0 || xy->x >= width || xy->y < 70 || xy->y >= height - 65)
                continue;
            auto at = *xy;
            auto c = countryTint(p.emblem(int(i)));
            ui.circle(at, 9, ink);
            ui.circle(at, 9, c, 1.5f);
            ui.star(at, 6, c);
            if (cam.altitude < 1.6f || i == 0) {
                float length = ui.width(Small, nation.name) + 14;
                ui.rect({at.x - length * .5f, at.y + 15, length, 22}, alpha(ink, 218));
                ui.text(Small, at + vec2(0, 26), nation.name, c, .5f);
            }
            registerBox({at.x - 10, at.y - 10, 20, 20}, [this, id = nation.capital] { place(id); });
        }
    }
    if (grid == 2 && s.grand()) {
        auto ll = surveyed();
        if (auto pos = cam.project(normal(ll.x, ll.y))) {
            for (int i = 0; i < 4; i++) {
                vec2 d(i == 0 ? 1 : i == 1 ? -1 : 0, i == 2 ? 1 : i == 3 ? -1 : 0);
                ui.line(*pos + d * 8.f, *pos + d * 17.f, ink, 3.8f);
                ui.line(*pos + d * 8.f, *pos + d * 17.f, paper, 1.7f);
            }
            ui.circle(*pos, 6, ink, 3);
            ui.circle(*pos, 6, gold, 1.5);
        }
    } else if (auto pos = pt(s.selected); pos && (!s.grand() || !cell.settled)) {
        bool isCapital = cell.owner >= 0 && p.countries[cell.owner].capital == s.selected;
        float r = std::clamp(cam.focal * .007f / cam.altitude, s.grand() && isCapital ? 21.f : 12.f, 65.f);
        ui.circle(*pos, r + 2, ink, 3);
        ui.circle(*pos, r + 1, paper, 1.6f);
    }
    if (s.grand()) {
        strategyUI();
        realmUI();
    } else {
        panelBox({0, 0, width, 67}, false);
        ui.rect({0, 66, width, 1}, alpha(gold, 118));
        ui.compass({39, 34}, 27, gold, cam.roll);
        ui.text(Heading, {81, 31}, country.name, sea);
        auto field = [&](float x, string_view title, string value, Color tint) {
            ui.text(Small, {x, 20}, title, dim, 0, 1.35);
            ui.text(Label, {x, 44}, value, tint);
        };
        field(202, "GOLD", std::to_string(country.gold), gold);
        field(320, "PEOPLE", std::to_string(country.population), paper);
        field(459, "TRADE", std::to_string(country.trade), sea);
        field(568, "DATE",
              format("{:02}.{:02}.{:03}   {:02}:{:02}", date.day, date.month, date.year, date.hour,
                     date.minute),
              paper);
        float right = width - 439;
        button({right, 14, 39, 39}, "-", [this] { changeSpeed(-1); });
        ui.text(Mono, {right + 96, 34}, format("Speed {:02}", s.rate), dim, .5);
        button({right + 154, 14, 39, 39}, "+", [this] { changeSpeed(1); });
        button(
            {right + 205, 14, 100, 39}, p.speed == 15 ? "Play" : "Pause", [this] { changeSpeed(0); },
            "Space   /   Toggle clock", p.speed == 15);
        button(
            {right + 316, 14, 103, 39}, "Almanac", [this] { panel = Panel::WorldMenu; },
            "Guide, save and exit");
        float l = 35;
        panelBox({18, 87, 291, 536});
        Color owner = countryTint(cell.owner);
        ui.rect({18, 87, 4, 70}, owner);
        ui.text(Small, {l, 110},
                cell.owner >= 0 ? p.countries[cell.owner].name : (cell.land() ? "UNCLAIMED" : "SEA"), owner,
                0, 1.4);
        ui.text(Mono, {291, 110}, format("No. {}", cell.region + 1), dim, 1);
        ui.text(Heading, {l, 143}, Planet::name(cell.biome), paper, 0, 0, 170);
        button({218, 128, 73, 30}, "Locate", [this] { place(sim->selected); });
        auto ll = cellDegrees(s.selected);
        ui.text(Mono, {l, 177},
                format("{:.2f}{}   {:.2f}{}   /   {}", std::abs(ll.y), ll.y < 0 ? 'S' : 'N', std::abs(ll.x),
                       ll.x < 0 ? 'W' : 'E', Planet::name(cell.resource)),
                dim, 0, 0, 258);
        ui.rect({l, 197, 256, 1}, lineColor);
        auto stat = [&](float y, string_view label, string value) {
            ui.text(Body, {l, y}, label, dim);
            ui.text(Bold, {291, y}, value, paper, 1, 0, 138);
        };
        stat(219, Planet::name(cell.weather), format("{} C   {} hPa", cell.temperature, cell.pressure));
        stat(245, "Wind   /   current",
             format("{},{}   /   {},{}", cell.windX, cell.windY, cell.currentX, cell.currentY));
        stat(271, "Soil   /   forest", format("{}%   /   {}%", cell.soil, cell.forest));
        stat(297, "River   /   rain", format("{}   /   {}", cell.river, cell.rain));
        stat(323, "People   /   skill", format("{}   /   {}%", cell.population, cell.knowledge));
        ui.rect({l, 344, 256, 1}, lineColor);
        ui.text(Small, {l, 367}, cell.settled ? "TOWN ORDERS" : "LOCAL ORDERS", gold, 0, 1.5f);
        for (int i = 0; i < 7; ++i) {
            auto a = Planet::Action(i);
            bool built = i == 0   ? cell.settled
                         : i == 2 ? cell.farm
                         : i == 3 ? cell.market
                         : i == 4 ? cell.school
                         : i == 5 ? cell.owner == 0
                         : i == 6 ? s.selected == country.capital
                                  : false;
            bool legal = cell.land() && cell.owner <= 0 && !built && (cell.owner == 0 || i == 0 || i == 5) &&
                         (cell.settled || i == 0 || i == 2 || i == 5) && Planet::cost(a) <= country.gold;
            string label = string(Planet::name(a)) + (built ? "  +" : format("  {}g", Planet::cost(a)));
            button(
                {l + (i % 2) * 132.f, 389 + (i / 2) * 45.f, 124, 37}, label, [this, a] { action(a); },
                built ? "Already built or owned" : tips[i], false, legal);
        }
        button(
            {l + 132, 524, 124, 37}, "Go home", [this] { place(sim->planet.countries[0].capital); },
            "Find your capital");
        ui.text(Mono, {l, 592}, format("Road {}     Cloud {}%", cell.road ? "yes" : "no", cell.cloud), dim);
        float x = width - 245;
        panelBox({x, 87, 227, 169});
        ui.text(Small, {x + 16, 110}, "YOUR CHARTER", gold, 0, 1.55);
        int fulfilled = 0;
        for (int i = 0; i < 3; i++) {
            int goal = std::array{3, 5, 6}[i];
            int n = s.progress[i];
            if (n >= goal)
                ++fulfilled;
            ui.text(Body, {x + 16, 144 + i * 29.f}, std::array{"Schools", "Markets", "Road links"}[i], dim);
            ui.text(Bold, {x + 208, 144 + i * 29.f}, format("{} / {}", n, goal), n >= goal ? sea : paper, 1);
        }
        ui.text(Small, {x + 16, 234},
                fulfilled == 3          ? "CHARTER COMPLETE"
                : p.ticks >= sim->limit ? "CENTURY ENDED"
                                        : format("{} migrants this month", p.migrants),
                sea);
        strategyUI();
    }
    float bar = width * .5f - 322;
    panelBox({bar - 7, height - 74, 658, 55});
    for (int i = 0; i < 5; i++)
        button(
            {bar + 106 * i, height - 67, 101, 41}, layers[i],
            [this, i] {
                supplyLayer = false;
                sim->layer = i;
                sim->dirty = sim->changed = true;
            },
            {}, i == s.layer && !logisticsMap());
    button({bar + 531, height - 67, 54, 41}, "-", [this] { cam.zoom(.38f); });
    button({bar + 590, height - 67, 54, 41}, "+", [this] { cam.zoom(-.38f); });
    string_view label = grid == 2 ? s.earth ? "Fine survey   /   Click to pin   /   Orders use the larger hex"
                                            : "Local survey   /   Click to pin a point"
                                  : legend[s.layer];
    if (logisticsMap()) {
        const auto& forces = s.strategy;
        int estimate = forces.supplyProfile(forces.formation(forces.selectedForce), true).at(cell);
        float left = width * .5f - 222;
        panelBox({left - 7, height - 121, 458, 41});
        ui.text(Small, {left + 6, height - 101}, format("MARCH SUPPLY   {}%", estimate), paper, 0, .7f, 149);
        Color swatches[]{rgb(0xb33442), rgb(0xe0a14d), rgb(0x40b8a6)};
        for (int i = 0; i < 3; i++) {
            ui.diamond({left + 172 + i * 89.f, height - 101}, 6, swatches[i]);
            ui.text(Small, {left + 184 + i * 89.f, height - 101},
                    std::array{"Critical", "Limited", "Supplied"}[i], paper);
        }
    } else if (s.grand() && s.layer == 2) {
        float left = width * .5f - 238;
        panelBox({left - 7, height - 121, 490, 40});
        ui.text(Small, {left + 4, height - 101}, "Blue cold   /   Red warm", paper);
        for (int i = 0; i < 3; i++)
            button(
                {left + 173 + i * 102.f, height - 116, 97, 30}, std::array{"Weather", "Wind", "Currents"}[i],
                [this, i] { vectors = i; }, "Arrows show motion. Longer arrows mean stronger flow.",
                vectors == i);
    } else if (s.grand() && s.layer == 4) {
        float left = width * .5f - 245;
        panelBox({left - 7, height - 121, 504, 40});
        ui.text(Small, {left + 5, height - 101},
                migrations ? format("{} moved   /   Gold local   /   Aqua abroad", p.migrants)
                           : string(legend[4]),
                paper, 0, 0, 308);
        button(
            {left + 322, height - 116, 167, 30}, migrations ? "Hide migration" : "Show migration",
            [this] { migrations = !migrations; },
            "Transfers last month. Select a count to visit the destination.", migrations);
    } else {
        if (s.grand() && s.layer == 0 && grid == 2)
            label = "Cyan traces the selected drainage path";
        float span = ui.width(Small, label) + 28;
        ui.rect({(width - span) / 2, height - 112, span, 29}, alpha(ink, 210));
        ui.text(Small, {width / 2, height - 98}, label, paper, .5f);
    }
    button({18, height - 70, 106, 42}, "Orbit", [this] { world(); }, "Reset camera");
    button(
        {135, height - 70, 98, 42},
        grid == 2 ? "Survey"
        : grid    ? "Hex grid"
                  : "Grid off",
        [this] {
            if (sim->grand())
                gridMode();
            else
                grid = !grid;
        },
        s.grand() ? "Cycle strategic hexes, survey and off   [L]" : "Toggle grid", grid == 2);
    button(
        {width - 258, height - 70, 111, 42}, "Countries", [this] { panel = Panel::Census; },
        "World ledger   [Tab]");
    if (councilRoom()) {
        button(
            {width - 138, height - 70, 120, 42}, "Pass month", [this] { advanceMonth(); },
            "End your orders for this month   [Enter]", true, client->mayAct());
    } else if (s.grand())
        button(
            {width - 138, height - 70, 120, 42}, "Next month", [this] { advanceMonth(); },
            "Advance one month   [Enter]");
    else
        button({width - 138, height - 70, 120, 42}, "Next day", [this] {
            auto& worldSim = sim->planet;
            if (worldSim.ticks < sim->limit) {
                sim->step(Planet::day);
            }
        });
}
} // namespace globe
