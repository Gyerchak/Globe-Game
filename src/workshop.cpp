#include "app.hpp"
#include "world_map.hpp"
#include "render/miniatures.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <format>

namespace globe {
using std::format;
using std::string;
namespace {
constexpr string_view advice[] = {"Recruit up to 24 people at your town",
                                  "Improve battle strength by 8 per training level",
                                  "Select a land destination. Roads speed movement.",
                                  "Schools and knowledge speed up research",
                                  "Share trade and knowledge with a foreign country",
                                  "Declare war on the selected country",
                                  "Settle for gold based on the war score",
                                  "Take an occupied province instead of gold"};
} // namespace
void App::openEditor() {
    if (councilRoom())
        return message("The terrain editor is for solo worlds");
    if (!sim)
        return;
    sim->planet.speed = 15;
    editor = std::make_unique<Editor>(sim->planet);
    if (!sim->original.empty())
        editor->heights = sim->original;
    brushDirty = true;
    painting = hidden = false;
    panel = Panel::None;
    world();
}
void App::paintAt(vec2 pos) {
    if (std::ranges::any_of(spots, [&](auto& s) { return s.box.has(pos); }))
        return;
    if (auto p = cam.pick(pos))
        brushDirty |= editor->paint(cellAt(coords(*p)));
}
void App::buildMap() {
    try {
        auto& p = sim->planet;
        auto candidate = std::make_unique<Sandbox>(false, p.seed, editor->seaLevel, p.age, p.core, p.radius,
                                                   editor->heights, sim->opening);
        offlineWorld = std::move(candidate);
        sim = offlineWorld.get();
        overviewDirty = true;
        editor.reset();
        painting = false;
        grid = 0;
        place(sim->selected);
        message("New societies founded on your terrain");
    } catch (const std::exception& e) {
        message(e.what());
    }
}
void App::editorUI() {
    auto& e = *editor;
    panelBox({0, 0, width, 67}, false);
    ui.compass({39, 34}, 27, gold, cam.roll);
    ui.text(Heading, {81, 31}, "Map editor");
    ui.text(Mono, {275, 34},
            format("512 x 256    /    SEA LEVEL {}    /    SEED {}", e.seaLevel, sim->planet.seed), dim);
    button(
        {width - 453, 13, 113, 41}, "Cancel", [this] { key(SDLK_ESCAPE); },
        "Discard this draft and return to the paused world");
    button({width - 327, 13, 113, 41}, "Reset view", [this] { world(); });
    button(
        {width - 201, 13, 182, 41}, "Build new world", [this] { buildMap(); },
        "Start a fresh simulation from this terrain. Resets all countries.", true);
    float x = 19, y = 88;
    panelBox({x, y, 279, 497});
    ui.text(Small, {x + 18, y + 24}, "TERRAIN BRUSH", gold, 0, 1.8);
    constexpr string_view names[] = {"Raise", "Lower", "Sea", "Land", "Hills", "Blend"};
    constexpr string_view help[] = {"Lift the terrain", "Lower the terrain", "Paint open water",
                                    "Paint lowlands",   "Raise mountains",   "Smooth local slopes"};
    for (int i = 0; i < 6; i++)
        button(
            {x + 16 + (i % 2) * 127.f, y + 48 + (i / 2) * 49.f, 119, 41}, names[i],
            [this, i] { editor->brush = Editor::Brush(i); }, help[i], int(e.brush) == i);
    auto stepper = [&](float top, string_view label, int& field, int step, int min, int max, bool live) {
        ui.text(Body, {x + 18, top}, label, live ? paper : dim);
        button(
            {x + 127, top - 16, 36, 33}, "-", [&field, step, min] { field = std::max(min, field - step); },
            {}, false, live && field > min);
        ui.text(Mono, {x + 194, top}, std::to_string(field), live ? gold : dim, .5f);
        button(
            {x + 226, top - 16, 36, 33}, "+", [&field, step, max] { field = std::min(max, field + step); },
            {}, false, live && field < max);
    };
    stepper(y + 221, "Radius", e.radius, 1, 0, 48, true);
    stepper(y + 265, "Strength", e.strength, 4, 1, 64, int(e.brush) < 2);
    ui.rect({x + 16, y + 298, 247, 1}, lineColor);
    button(
        {x + 16, y + 320, 119, 39}, "Undo",
        [this] {
            editor->undo();
            brushDirty = true;
        },
        "Ctrl + Z", false, e.canUndo());
    button(
        {x + 143, y + 320, 119, 39}, "Redo",
        [this] {
            editor->redo();
            brushDirty = true;
        },
        "Ctrl + Y", false, e.canRedo());
    button(
        {x + 16, y + 373, 119, 39}, "Load map",
        [this] {
            bool ok = editor->load(storage / "saves/terrain.pgm");
            brushDirty |= ok;
            message(ok ? "Heightmap restored" : "Expected a 512 x 256 P5 file in saves/terrain.pgm");
        },
        "Import saves/terrain.pgm. Undo reverts this change.");
    button(
        {x + 143, y + 373, 119, 39}, "Save map",
        [this] {
            message(editor->save(storage / "saves/terrain.pgm") ? "Saved terrain.pgm"
                                                                : "Could not export heightmap");
        },
        "Export a PGM heightmap to saves/terrain.pgm");
    button(
        {x + 16, y + 428, 246, 43}, "Clear to ocean",
        [this] {
            editor->clear();
            brushDirty = true;
        },
        "Undo to restore the previous terrain");
    float left = width / 2 - 174;
    panelBox({left, height - 72, 348, 54});
    button({left + 8, height - 64, 62, 38}, "-", [this] { cam.zoom(.35f); });
    button({left + 79, height - 64, 91, 38}, grid ? "Grid on" : "Grid off", [this] { grid = !grid; });
    button({left + 178, height - 64, 91, 38}, "Center", [this] { place(sim->selected); });
    button({left + 278, height - 64, 62, 38}, "+", [this] { cam.zoom(-.35f); });
    ui.text(Body, {width / 2, height - 102},
            "Drag to paint   /   Right drag to rotate   /   Pinch or scroll to zoom", paper, .5f);
    if (auto n = cam.pick(mouse);
        n && !std::ranges::any_of(spots, [&](const auto& b) { return b.box.has(mouse); })) {
        float angle = (e.radius + .5f) * 3.14159265f / Planet::h;
        vec3 a = glm::normalize(glm::cross(*n, cam.east)), b = glm::cross(*n, a);
        std::optional<vec2> prev;
        for (int i = 0; i <= 64; i++) {
            float t = i * .09817477f;
            auto next =
                cam.project(*n * std::cos(angle) + (a * std::cos(t) + b * std::sin(t)) * std::sin(angle));
            if (prev && next) {
                ui.line(*prev, *next, alpha(ink, 185), 3);
                ui.line(*prev, *next, paper, 1.3);
            }
            prev = next;
        }
    }
}
void App::command(Strategy::Command order) {
    if (councilRoom())
        return councilOrder(8 + int(order));
    auto error = sim->command(order);
    if (error.empty()) {
        message(sim->strategy.event);
        sound(true);
        checkpoint();
    } else
        message(error);
}
void App::strategyUI() {
    auto& p = sim->planet;
    auto& gameState = sim->strategy;
    std::array<Box, 4> counters{};
    int count = 0;
    auto force = [&](const Strategy::Army& army, Color c, int index) {
        if (!army.strength || army.cell < 0)
            return;
        auto anchor = cam.project(cellNormal(army.cell));
        auto previous = anchor;
        for (int cell : army.path) {
            auto next = cam.project(cellNormal(cell));
            if (next && previous) {
                ui.line(*previous, *next, alpha(ink, 219), 4.6f);
                ui.line(*previous, *next, c, 2.1f);
                vec2 d = *next - *previous;
                if (glm::dot(d, d) > 29 * 29) {
                    vec2 u = glm::normalize(d), n = {u.y, -u.x}, m = (*next + *previous) * .5f;
                    ui.triangle(m + u * 5.f, m - u * 4.f + n * 4.f, m - u * 4.f - n * 4.f, c);
                }
            }
            previous = next;
        }
        if (!anchor || anchor->x < 10 || anchor->x > width - 12 || anchor->y < 84 || anchor->y > height - 76)
            return;
        bool enemy = index < 0, focus = index == gameState.selectedForce;
        float dx = (anchor->x + 131 > width - 232) ? -132 : 41;
        Box b{anchor->x + dx, std::clamp(anchor->y - 54, 124.f, height - 173), 91, 39};
        auto hits = [&] {
            for (int j = 0; j < count; ++j)
                if (b.hits(counters[j]))
                    return true;
            return false;
        };
        float initial = b.y;
        for (int j = 1; hits() && j < 9; ++j)
            b.y = std::clamp(initial + (j % 2 ? 1.f : -1.f) * ((j + 1) / 2) * 43.f, 124.f, height - 173);
        counters[count++] = b;
        auto origin = vec2(dx > 0 ? b.x : b.x + b.w, b.y + b.h * .5f);
        ui.line(*anchor, origin, ink, 3.8f);
        ui.line(*anchor, origin, c, 1.3f);
        ui.diamond(*anchor, 5, ink);
        ui.diamond(*anchor, 3, c);
        ui.rect({b.x + 2, b.y + 3, b.w, b.h}, alpha(ink, 137));
        ui.gradient(b, enemy ? rgb(0x743635) : focus ? rgb(0x295a5d) : rgb(0x394857), rgb(0x0b1621), true);
        ui.stroke(b, focus ? shell : c);
        unitMiniature(ui, {b.x + 19, b.y + 18}, 29, gameState.era, army.model, c);
        ui.text(Small, {b.x + 39, b.y + 15}, enemy ? "FOE" : std::array{"I", "II", "III"}[index], c, 0, .4f);
        ui.text(Bold, {b.x + 83, b.y + 15}, std::to_string(army.strength), paper, 1);
        if (!enemy && gameState.grand) {
            ui.rect({b.x + 38, b.y + 26, 45, 4}, ink);
            ui.rect({b.x + 38, b.y + 26, 45.f * army.supply / 100, 4},
                    army.supply < 25 ? rgb(0xff9372) : sea);
            ui.rect({b.x + 38, b.y + 32, 45, 2}, ink);
            ui.rect({b.x + 38, b.y + 32, 45.f * army.organization / 100, 2}, gold);
        }
        if (b.has(mouse))
            hint = enemy ? format("Enemy   /   {} troops   /   Training {}", army.strength, army.training)
                         : format("Corps {}   /   {}   /   Supply {}%   /   Cohesion {}%", index + 1,
                                  Strategy::modelName(army.model), army.supply, army.organization);
        if (gameState.grand && grid != 2)
            registerBox(b, [this, id = army.cell, enemy, index] {
                sim->select(id);
                desk = enemy ? 4 : 5;
                if (enemy || index == sim->strategy.selectedForce)
                    return;
                if (councilRoom()) {
                    message("The council shares command. Use Next corps on your turn.");
                    return;
                }
                // Record exactly the same switches as Next corps to keep old
                // journals deterministic. Never send a multiplayer order here.
                int steps =
                    (index + sim->strategy.slots() - sim->strategy.selectedForce) % sim->strategy.slots();
                for (int n = 0; n < steps; ++n) {
                    auto error = sim->command(Strategy::Command::Next);
                    if (!error.empty()) {
                        message(error);
                        break;
                    }
                }
                checkpoint();
            });
    };
    for (int i = 0; i < gameState.slots(); ++i) {
        const auto& unit = gameState.formation(i);
        if (unit.target >= 0 && !unit.assault && unit.cell >= 0) {
            vec3 a = cellNormal(unit.cell), b = cellNormal(unit.target);
            for (int j = 0; j < 40; j += 2) {
                vec3 u = glm::mix(a, b, float(j) / 40), v = glm::mix(a, b, float(j + 1) / 40);
                if (glm::dot(u, u) < .00001f || glm::dot(v, v) < .00001f)
                    continue;
                auto from = cam.project(glm::normalize(u)), to = cam.project(glm::normalize(v));
                if (from && to) {
                    ui.line(*from, *to, ink, 4);
                    ui.line(*from, *to, gold, 2.2f);
                }
            }
            if (auto goal = cam.project(b)) {
                ui.circle(*goal, 18, ink, 4);
                ui.circle(*goal, 18, gold, 2);
            }
        }
    }
    for (int i = 0; i < gameState.slots(); ++i)
        force(gameState.formation(i), i == gameState.selectedForce ? sea : paper, i);
    force(gameState.rival, rgb(0xff9073), -1);
    if (sim->grand())
        return;
    float l = width - 245, top = 270;
    panelBox({l, top, 227, 362});
    ui.text(Small, {l + 14, top + 22}, "STATE ORDERS", gold, 0, 1.35);
    if (gameState.army.strength)
        button({l + 151, top + 9, 62, 26}, "Locate", [this] { place(sim->strategy.army.cell); });
    ui.text(Body, {l + 14, top + 54},
            format("Army  {}    /    Training  {}", gameState.army.strength, gameState.army.training), paper,
            0, 0, 200);
    ui.text(Body, {l + 14, top + 79},
            format("{}    {}%", gameState.invention(), gameState.inventions == 3 ? 100 : gameState.research),
            dim, 0, 0, 201);
    ui.rect({l + 14, top + 96, 199, 4}, lineColor);
    ui.rect({l + 14, top + 96, 199.f * (gameState.inventions == 3 ? 100 : gameState.research) / 100, 4}, sea);
    for (int i = 0; i < 8; i++) {
        auto id = Strategy::Command(i);
        auto reason = gameState.reason(p, id, sim->selected);
        int cost = gameState.cost(id);
        auto label = i == 4 && gameState.pact >= 0 ? string("End pact") : string(Strategy::name(id));
        if (cost > 0)
            label += format(" {}g", cost);
        button(
            {l + 12 + (i % 2) * 104.f, top + 114 + 42.f * (i / 2), 99, 36}, label,
            [this, id] { command(id); }, reason.empty() ? advice[i] : string_view(reason), false,
            reason.empty() && p.ticks < sim->limit);
    }
    auto synopsis = gameState.enemy >= 0
                        ? format("War with {}   {:+}", p.countries[gameState.enemy].name, gameState.score)
                    : gameState.truce     ? format("Truce   {} months", gameState.truce)
                    : gameState.pact >= 0 ? "Pact with " + p.countries[gameState.pact].name
                                          : "At peace";
    ui.text(Body, {l + 14, top + 304}, synopsis, gameState.enemy >= 0 ? gold : sea, 0, 0, 198);
    ui.text(Small, {l + 14, top + 333},
            gameState.event.empty() ? "Select a realm to negotiate" : gameState.event, dim, 0, 0, 198);
}
} // namespace globe

namespace globe {
void App::census() {
    const auto& p = sim->planet;
    const auto& s = sim->strategy;
    auto date = p.date();
    spots.clear();
    markers.clear();
    hint.clear();
    registerBox({0, 0, width, height});
    ui.rect({0, 0, width, height}, 0x000913c5);
    float w = 992, h = 641, x = (width - w) * .5f, y = (height - h) * .5f;
    panelBox({x, y, w, h});
    ui.compass({x + 47, y + 44}, 23, gold);
    bool final = sim->grand() && p.ticks >= sim->limit;
    ui.text(Heading, {x + 88, y + 43},
            final ? sim->stats[0].rank == 1 ? "Victory" : "Final standings" : "Countries");
    ui.text(Mono, {x + w - 91, y + 45},
            format("MONTH {:02}   /   YEAR {:03}     {}", date.month, sim->year(),
                   final           ? "ENDED"
                   : councilRoom() ? "COUNCIL"
                                   : "PAUSED"),
            sea, 1);
    button({x + w - 70, y + 24, 39, 39}, "X", [this] { panel = Panel::None; });
    ui.rect({x + 34, y + 84, w - 68, 1}, lineColor);
    ui.text(
        Body, {x + 34, y + 113},
        sim->canChoose() && !councilRoom()
            ? "Visit a capital, then select Rule here to change sides before your first order or clock tick."
        : sim->grand()
            ? "Score measures population, provinces, trade, knowledge and wellbeing. Lead in 2036 to win."
            : "Choose a country to visit its capital. Trade is the total volume carried by all its road "
              "links.",
        dim);
    const char* titles[] = {"Country", "Relations", "Provinces", "People", "Towns", "Markets",
                            "Schools", "Knowledge", "Trade",     "Gold",   "Score"};
    constexpr float stops[] = {53, 150, 316, 423, 489, 563, 639, 745, 804, 885, 956};
    for (int i = 0; i < (sim->grand() ? 11 : 10); i++)
        ui.text(Small, {x + stops[i], y + 150}, titles[i], gold, i < 2 ? 0.f : 1.f);
    std::vector<int> order;
    for (int f = 0; f < int(p.countries.size()); f++)
        order.push_back(f);
    std::stable_sort(order.begin(), order.end(), [&](int a, int b) {
        if (sim->grand() && sim->stats[a].score != sim->stats[b].score)
            return sim->stats[a].score > sim->stats[b].score;
        return p.countries[a].population > p.countries[b].population;
    });
    int pages = (int(order.size()) + 11) / 12;
    countryPage = std::clamp(countryPage, 0, pages - 1);
    int rank = 0;
    for (int index = countryPage * 12; index < std::min(int(order.size()), (countryPage + 1) * 12); ++index) {
        int f = order[index];
        const auto& n = p.countries[f];
        const auto& data = sim->stats[f];
        float row = y + 182 + rank++ * 34;
        Box b{x + 29, row - 15, w - 58, 31};
        ui.rect(b, b.has(mouse) ? rgb(0x24414a) : f == 0 ? rgb(0x15353f) : rgb(0x102630));
        ui.diamond({x + 41, row}, 4, countryTint(p.emblem(f)));
        ui.text(Bold, {x + stops[0], row}, n.name, countryTint(p.emblem(f)));
        ui.text(Body, {x + stops[1], row},
                f == 0         ? "You"
                : s.enemy == f ? "At war"
                : s.ally == f  ? "Dynastic ally"
                : s.pact == f  ? "Trade pact"
                               : "Neutral",
                s.enemy == f ? gold : dim);
        int values[] = {data.regions, n.population, data.towns,
                        data.markets, data.schools, int(data.education / std::max(1, n.population)),
                        n.trade,      n.gold};
        for (int i = 0; i < 8; i++)
            ui.text(Mono, {x + stops[i + 2], row}, std::to_string(values[i]) + (i == 5 ? "%" : ""),
                    i == 7 ? gold : paper, 1);
        if (sim->grand()) {
            ui.text(Bold, {x + stops[10], row}, std::to_string(data.score), sea, 1);
            if (b.has(mouse))
                hint = format("People {}   /   Land {}   /   Trade {}   /   Knowledge {}   /   Wellbeing {}",
                              data.merit[0], data.merit[1], data.merit[2], data.merit[3], data.merit[4]);
        }
        registerBox(b, [this, id = n.capital] {
            place(id);
            if (sim->grand() && sim->planet.cells[id].owner > 0)
                desk = 4;
            panel = Panel::None;
        });
    }
    ui.text(Small, {x + 34, y + h - 35},
            format("RANKED BY {}    /    PAGE {} OF {}", sim->grand() ? "SCORE" : "POPULATION",
                   countryPage + 1, pages),
            dim, 0, 1.3);
    if (pages > 1) {
        button(
            {x + 513, y + h - 58, 108, 40}, "Previous", [this] { --countryPage; }, {}, false,
            countryPage > 0);
        button(
            {x + 631, y + h - 58, 108, 40}, "Next", [this] { ++countryPage; }, {}, false,
            countryPage < pages - 1);
    }
    button({x + w - 210, y + h - 58, 180, 40}, "Back to map", [this] { panel = Panel::None; }, {}, true);
}
} // namespace globe
