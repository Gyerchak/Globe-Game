#include "app.hpp"
#include "render/emblems.hpp"
#include <algorithm>
#include <format>
#include <numeric>
namespace globe {
using std::format;
using std::string;
using std::to_string;
void App::registerBox(Box b, std::function<void()> fire) {
    spots.push_back({b, std::move(fire)});
}
void App::panelBox(Box b, bool frame) {
    registerBox(b);
    if (frame)
        ui.frame(b);
    else
        ui.gradient(b, rgb(0x223946), rgb(0x0b141f), true);
}
bool App::button(Box b, string_view s, std::function<void()> fire, string_view tip, bool accent,
                 bool enabled) {
    registerBox(b, enabled ? std::move(fire) : std::function<void()>{});
    bool hovered = b.has(mouse);
    if (hovered && !tip.empty())
        hint = tip;
    ui.faceplate(b, accent, hovered, enabled);
    auto face = b.h >= 46 ? Label : Bold;
    if (enabled && !accent)
        ui.text(face, b.center() + vec2(0, 1), s, alpha(ink, 185), .5f, 0, b.w - 14);
    ui.text(face, b.center(), s, enabled ? (accent ? ink : paper) : dim, .5f, 0, b.w - 14);
    return hovered;
}
void App::title() {
    float x = width * .063f, y = height * .5f - 301, w = 357;
    auto& nation = game.nations[choice];
    auto tint = flag(choice);
    float mid = x + w * .5f;
    // A brass-bound frontispiece. The globe, route and nation selector
    // are still the live views used by the voyage on the right.
    ui.frame({x - 24, y - 36, w + 48, 614});
    ui.gradient({x - 16, y - 28, w + 32, 177}, rgb(0x243849), rgb(0x101e2a), true);
    ui.rect({x + 5, y + 7, 139, 1}, gilt);
    ui.rect({mid + 34, y + 7, 139, 1}, gilt);
    ui.medallion({mid, y + 8}, 26, rgb(0x411927));
    emblem(ui, {mid, y + 8}, 35, Emblem::Crown, shell);
    ui.text(Small, {mid, y + 51}, "CROWNS & COUNTRIES", gold, .5f, 3.8f);
    ui.text(Display, {mid + 2, y + 109}, "GLOBE", ink, .5f, 6, w);
    ui.text(Display, {mid, y + 105}, "GLOBE", gilt, .5f, 6, w);
    ui.text(Display, {mid, y + 103}, "GLOBE", paper, .5f, 6, w);
    ui.rect({x, y + 158, w, 1}, gilt);
    ui.ornament({mid, y + 158}, 14);
    ui.text(Inscription, {mid, y + 184}, "Choose a realm and shape its future.", paper, .5f, .34f);
    button(
        {x, y + 208, w, 48}, "Grand campaign", [this] { showSetup(); },
        "Earth, generated planets, editor and saved worlds   [Enter]", true);
    for (int i = 0; i < 3; i++) {
        int year = std::array{1444, 1836, 1936}[i];
        Box hit{x + 121.f * i, y + 263, 115, 45};
        if (hit.has(mouse))
            ui.rect(hit, alpha(gold, 23));
        ui.text(Legend, hit.center() - vec2(0, 7), to_string(year), hit.has(mouse) ? paper : gold, .5f, 1);
        ui.text(Small, hit.center() + vec2(0, 12), std::array{"CROWNS", "INDUSTRY", "ARMOUR"}[i], dim, .5f,
                1.3f);
        registerBox(hit, [this, year] {
            openingYear = year;
            showSetup();
        });
    }
    for (float gap : {118.f, 239.f})
        ui.diamond({x + gap, y + 287}, 3.5f, gilt);
    ui.rect({x, y + 314, w, 1}, deepGold);
    ui.text(Small, {x, y + 333}, "AGE OF SAIL    /    1500 - 1550", gold, 0, 1.65f);
    ui.text(Mono, {x + w, y + 333}, format("0{}  /  06", choice + 1), dim, 1);
    Box b{x, y + 352, w, 82};
    panelBox(b);
    Box scene{b.x + 5, b.y + 5, b.w - 10, b.h - 10};
    ui.picture(scene, 0);
    ui.gradient(scene, alpha(ink, 126), alpha(ink, 226));
    ui.rect({x + 4, b.y + 5, 2, b.h - 10}, tint);
    for (int dir : {-1, 1}) {
        Box edge{dir < 0 ? x : x + w - 44, b.y, 44, b.h};
        registerBox(edge, [this, dir] { choice = (choice + dir + 6) % 6; });
        vec2 p = edge.center();
        Color c = edge.has(mouse) ? paper : gold;
        ui.line(p + vec2(-dir * 4, -7), p + vec2(dir * 3, 0), c, 2);
        ui.line(p + vec2(-dir * 4, 7), p + vec2(dir * 3, 0), c, 2);
    }
    ui.text(Heading, {mid + 1, b.y + 28}, nation.name, ink, .5f);
    ui.text(Heading, {mid, b.y + 26}, nation.name, paper, .5f);
    ui.text(Bold, {mid, b.y + 58}, nation.perk, shell, .5f, 0, w - 85);
    float yy = y + 445;
    button(
        {x, yy, canResume ? 173.f : w, 43}, "New voyage", [this] { start(); },
        "Lead a maritime power to 160 prestige");
    if (canResume)
        button(
            {x + 184, yy, 173, 43}, "Continue voyage", [this] { load(false); }, "Resume Age of Sail   [V]");
    yy += 53;
#ifdef GLOBE_OFFLINE
    button({x, yy, 173, 42}, "Touch controls", [this] { panel = Panel::Help; });
#else
    button(
        {x, yy, 173, 42}, "Multiplayer", [this] { multiplayer(); },
        "Host or join a council or an Age of Sail room   [M]");
#endif
    button({x + 184, yy, 173, 42}, "Explore Earth", [this] { atlas(); });
    for (int i = 0; i < 3; i++) {
        Box link{x + float(133 * i), height - 56, 115, 36};
        ui.text(Small, {link.x, link.y + 18},
                i == 0   ? "HOW TO PLAY"
                : i == 1 ? "SETTINGS"
                         : "QUIT",
                link.has(mouse) ? gold : dim, 0, 1.4);
        registerBox(link, [this, i] {
            if (i == 0)
                panel = Panel::Help;
            else if (i == 1)
                panel = Panel::Menu;
            else
                quit = true;
        });
    }
    auto r = cam.radius();
    for (int i = 0; i < 180; i++) {
        float a = i * .034906585f;
        vec2 d(std::cos(a), std::sin(a));
        ui.line(cam.center + d * (r + 20), cam.center + d * (r + (i % 5 == 0 ? 31.f : 24.f)),
                alpha(gold, i % 5 == 0 ? 158 : 89));
    }
    ui.circle(cam.center, r + 15, alpha(gold, 117), 1);
    ui.circle(cam.center, r + 19, alpha(gold, 151), 1.2f);
    ui.circle(cam.center, r + 34, alpha(gold, 110), 1);
    ui.circle(cam.center, r + 37, alpha(gilt, 102), 1.2f);
    for (int i = 0; i < 4; i++) {
        vec2 d(std::cos(i * 1.570796f), std::sin(i * 1.570796f));
        auto pin = cam.center + d * (r + 27);
        ui.medallion(pin, 11, rgb(0x152531));
        ui.text(Small, pin, std::array{"E", "S", "W", "N"}[i], shell, .5f);
    }
    ui.text(Mono, {cam.center.x, height - 24}, "EARTH    /    WORLD GENERATOR    /    TERRAIN EDITOR", dim,
            .5f, .8f);
}
// Routes share the same fixed map across all campaigns. Only the camera,
// ownership and navigation level change between frames.
struct Arc {
    std::vector<vec3> points;
    vec3 center;
    float radius = 0;

    Arc(vec3 a, vec3 b, int segments) : center((a + b) * .5f) {
        points.reserve(segments + 1);
        for (int i = 0; i <= segments; ++i) {
            auto n = glm::normalize(glm::mix(a, b, float(i) / segments));
            points.push_back(n);
            radius = std::max(radius, glm::distance(n, center));
        }
    }
    bool behindHorizon(const Camera& cam) const {
        // Upper bound on the depth of every sample, with a rounding margin.
        return (glm::dot(center, cam.out) + radius + .00001f) * (1 + cam.altitude) <= 1;
    }
};
void App::ports() {
    bool intro = mode == Mode::Title;
    auto visible = [&](vec2 p) { return p.x > -25 && p.y > -25 && p.x < width + 25 && p.y < height + 25; };
    if (intro) {
        // Decorative voyage in the title view. Interpolate stops on the sphere.
        static const auto voyage = [] {
            std::array<vec2, 24> path = {
                {{18.65, 54.35}, {15, 55},  {12, 56},        {10, 58},  {5, 57},   {0, 52},
                 {-7, 49},       {-11, 44}, {-9.14, 38.72},  {-18, 29}, {-20, 13}, {-13, 1},
                 {5, -10},       {12, -30}, {18.42, -33.92}, {26, -36}, {40, -21}, {40, -6},
                 {52, 11},       {62, 13},  {76, 10},        {82, 5},   {91, 3},   {103, 1}}};
            std::vector<Arc> arcs;
            for (size_t j = 1; j < path.size(); j++)
                arcs.emplace_back(normal(path[j - 1].x, path[j - 1].y), normal(path[j].x, path[j].y), 36);
            return arcs;
        }();
        float travel = 0;
        for (const auto& arc : voyage) {
            if (arc.behindHorizon(cam))
                continue;
            std::optional<vec2> last;
            for (auto n : arc.points) {
                auto p = cam.project(n);
                if (p && last) {
                    travel += glm::distance(*p, *last);
                    if (std::fmod(travel, 8.f) < 4.f)
                        ui.line(*p, *last, alpha(paper, 220), 1.6f);
                }
                last = p;
            }
        }
        for (int i : {0, 13, 28, 34, 48, 23, 61, 79}) {
            auto p = cam.project(map.ports[i]);
            if (!p)
                continue;
            if (i == game.nations[choice].home) {
                ui.circle(*p, 12, ink);
                ui.circle(*p, 12, flag(choice), 1.5f);
                ui.ship(*p, 8, flag(choice));
                float w = ui.width(Small, game.ports[i].name) + 20;
                ui.rect({p->x - w / 2, p->y - 41, w, 23}, alpha(ink, 220));
                ui.text(Small, {p->x, p->y - 30}, game.ports[i].name, flag(choice), .5f);
            } else {
                ui.circle(*p, 6, ink);
                ui.circle(*p, 6, gold, 1.5f);
                ui.circle(*p, 2.5, gold);
            }
        }
        return;
    }
    auto& player = game.nations[game.human];
    if (routes) {
        static const auto arcs = [this] {
            std::vector<Arc> result;
            result.reserve(game.links.size());
            for (auto link : game.links) {
                auto a = map.ports[link.a], b = map.ports[link.b];
                result.emplace_back(a, b, std::clamp(int(glm::length(a - b) * 190), 12, 100));
            }
            return result;
        }();
        for (size_t i = 0; i < arcs.size(); ++i) {
            const auto& arc = arcs[i];
            if (arc.behindHorizon(cam))
                continue;
            auto link = game.links[i];
            auto &a = game.ports[link.a], &b = game.ports[link.b];
            bool active = link.a == selected || link.b == selected;
            bool owned = a.owner == game.human || b.owner == game.human;
            bool open = link.tech <= player.tech;
            if (!active && !owned && cam.altitude > 1.3f)
                continue;
            Color c = active ? (open ? gold : dim) : (owned && open ? sea : dim);
            std::optional<vec2> last;
            for (size_t j = 0; j < arc.points.size(); j++) {
                auto pos = cam.project(arc.points[j]);
                if (pos && last && (visible(*pos) || visible(*last)) && (open || j % 3 != 0)) {
                    if (active || owned)
                        ui.line(*last, *pos, alpha(ink, 151), active ? 3.5f : 2.5f);
                    ui.line(*last, *pos, alpha(c, active ? 240 : owned ? 165 : 103), active ? 1.9f : 1.15f);
                }
                last = pos;
            }
        }
    }
    // Place important labels first, keeping the port itself clickable even
    // when other names would overlap at world scale.
    struct Marker {
        int id, priority;
        vec2 point;
        bool near;
    };
    std::vector<Box> occupied;
    std::vector<Marker> order;
    occupied.reserve(game.ports.size() * 2);
    order.reserve(game.ports.size());
    for (int i = 0; i < int(game.ports.size()); i++)
        if (auto pt = cam.project(map.ports[i]); pt && visible(*pt)) {
            int owner = game.ports[i].owner;
            bool near = game.reachable(i);
            if (cam.altitude > 1.35f && owner < 0 && !near && i != selected)
                continue;
            int priority = i == selected ? 4 : owner == game.human ? 3 : near ? 2 : int(owner >= 0);
            order.push_back({i, priority, *pt, near});
            occupied.push_back({pt->x - 8, pt->y - 8, 16, 16});
        }
    std::ranges::sort(order, [](const Marker& a, const Marker& b) {
        return a.priority == b.priority ? a.id < b.id : a.priority > b.priority;
    });
    for (const auto& marker : order) {
        int i = marker.id;
        auto p = marker.point;
        auto& port = game.ports[i];
        bool active = i == selected;
        bool near = marker.near;
        Color c = flag(port.owner);
        if (near && port.owner < 0)
            c = gold;
        float r = active ? 12.f : port.owner >= 0 ? 8.f : near ? 6.5f : 4.5f;
        Box target{p.x - r - 5, p.y - r - 5, r * 2 + 10, r * 2 + 10};
        markers.emplace_back(target, i);
        if (active || target.has(mouse)) {
            ui.circle(p, r + 6, ink, 3);
            ui.circle(p, r + 5, gold, 1.5f);
        }
        ui.circle(p, r + 2, ink);
        ui.circle(p, r, c, 1.5f);
        if (port.owner >= 0 && game.nations[port.owner].home == i)
            ui.star(p, r * .78f, c);
        else
            ui.diamond(p, r * .57f, c);
        if ((!labels || (!active && !near && port.owner < 0 && cam.altitude > .8f)) && !target.has(mouse))
            continue;
        auto font = active ? Bold : Small;
        float w = ui.width(font, port.name) + 19, h = active ? 30 : 24;
        for (auto offset : {vec2(-w * .5f, r + 7), vec2(-w * .5f, -r - h - 7), vec2(r + 6, -h * .5f),
                            vec2(-w - r - 6, -h * .5f)}) {
            Box b{p.x + offset.x, p.y + offset.y, w, h};
            if (!active && std::ranges::any_of(occupied, [&](auto other) { return b.hits(other); }))
                continue;
            occupied.push_back(b);
            markers.emplace_back(b, i);
            ui.rect(b, active ? ink : alpha(ink, 215));
            if (active)
                ui.stroke(b, gold);
            ui.text(font, b.center(), port.name, b.has(mouse) ? paper : c, .5);
            break;
        }
    }
    std::reverse(markers.begin(), markers.end());
}
void App::campaign() {
    auto& n = game.nations[game.human];
    auto& p = game.ports[selected];
    auto owner = p.owner;
    Color c = flag(owner);
    panelBox({0, 0, width, 67}, false);
    ui.rect({0, 66, width, 1}, alpha(gold, 120));
    ui.compass({39, 34}, 27, gold, cam.roll);
    ui.text(Heading, {82, 31}, n.name, flag(game.human));
    registerBox({0, 0, 269, 66}, [this] { cycle(1); });
    float gap = (width - 478) / 5;
    auto metric = [&](int i, string_view label, string value, Color tint) {
        float x = 265 + gap * i;
        ui.rect({x - 16, 14, 1, 39}, lineColor);
        ui.text(Small, {x, 20}, label, dim, 0, 1.6);
        ui.text(Label, {x, 44}, value, tint, 0, 0, gap - 20);
    };
    metric(0, "TREASURY", format("{}  (+{})", n.gold, game.income(game.human)), gold);
    metric(1, "FLEET", format("{} ships", n.fleet), paper);
    metric(2, "NAVIGATION", format("Level {}", n.tech), paper);
    metric(3, "PRESTIGE", format("{} / {}", game.score(game.human), Game::goal), sea);
    metric(4, "ORDERS", format("{} / 2", game.actions), game.actions ? gold : dim);
    button(
        {width - 215, 14, 110, 39}, "Standings", [this] { panel = Panel::Ledger; },
        "Compare powers and sign trade pacts   [Tab]");
    button(
        {width - 95, 14, 76, 39}, "Menu", [this] { panel = Panel::Menu; },
        client ? "Server and display settings   [Esc]" : "Save, restore or change settings   [Esc]");
    float x = 21, y = 88, w = 295;
    auto orders = game.orders(selected);
    if (client && !client->mayAct())
        for (auto& o : orders) {
            o.enabled = false;
            o.reason = !client->connected                      ? "Offline"
                       : client->match->active() != game.human ? "Please wait"
                                                               : "Sending...";
        }
    float bottom = y + 167 + orders.size() * 44;
    panelBox({x, y, w, bottom - y});
    ui.rect({x, y, 4, 52}, c);
    ui.text(Small, {x + 18, y + 23}, owner < 0 ? "INDEPENDENT" : game.nations[owner].name, c, 0, 1.5f, 182);
    ui.text(Mono, {x + w - 15, y + 23}, format("{:02} / 99", selected + 1), dim, 1);
    ui.text(Heading, {x + 18, y + 54}, p.name, paper, 0, 0, 185);
    button({x + w - 82, y + 40, 67, 30}, "Locate", [this] { focus(selected); }, "Center this port   [Home]");
    ui.text(Body, {x + 18, y + 90},
            format("{}   /   {}k people   /   {} defense", p.good, p.population, game.defense(selected)), dim,
            0, 0, w - 36);
    ui.rect({x + 18, y + 111, w - 36, 1}, lineColor);
    ui.text(Small, {x + 18, y + 132}, format("MARKET  {} / 3", p.market), gold, 0, 1);
    ui.text(Small, {x + w - 16, y + 132}, format("FORT  {} / 3", p.fort), gold, 1, 1);
    int num = 0;
    for (auto& o : orders) {
        Box box{x + 15, y + 154 + 44 * num, w - 30, 37};
        auto id = o.id;
        registerBox(box,
                    o.enabled ? std::function<void()>([this, id] { order(id); }) : std::function<void()>{});
        bool hover = box.has(mouse);
        Color tint = o.enabled ? paper : dim;
        ui.rect(box, hover && o.enabled ? rgb(0x284753) : o.enabled ? rgb(0x15313e) : rgb(0x0d202b));
        ui.stroke(box, hover && o.enabled ? gold : lineColor);
        ui.text(Mono, {box.x + 10, box.y + 18}, to_string(++num), dim);
        ui.text(Bold, {box.x + 33, box.y + 18}, o.label, tint, 0, 0, o.enabled ? 170 : 114);
        ui.text(o.enabled ? Bold : Small, {box.x + box.w - 10, box.y + 18}, o.enabled ? o.cost : o.reason,
                o.enabled ? gold : dim, 1, 0, o.enabled ? 65 : 108);
        if (hover) {
            constexpr string_view tips[] = {"Add a port and its exports to your realm",
                                            "Capture this port at the cost of 2 ships",
                                            "Raise yearly income and gain 3 prestige",
                                            "Add 2 defense and 1 prestige",
                                            "Increase fleet strength across your realm",
                                            "Both powers gain 4 gold per year and 8 prestige",
                                            "Attacks resume next year",
                                            "Unlock longer routes and gain 5 prestige"};
            hint = o.enabled ? string(tips[int(o.id)]) : o.reason + "   /   " + o.cost;
        }
    }
    std::vector<std::pair<int, int>> links;
    for (auto l : game.links)
        if (l.a == selected || l.b == selected)
            links.emplace_back(l.a == selected ? l.b : l.a, l.tech);
    y = bottom + 12;
    int rows = (links.size() + 1) / 2;
    panelBox({x, y, w, 52.f + rows * 37});
    ui.text(Small, {x + 17, y + 21}, "CONNECTED PORTS", dim, 0, 1.55);
    ui.text(Mono, {x + w - 17, y + 21}, to_string(links.size()), gold, 1);
    for (size_t i = 0; i < links.size(); i++) {
        auto [id, level] = links[i];
        auto& other = game.ports[id];
        Box b{x + 13 + (i % 2) * 137.f, y + 40 + (i / 2) * 37.f, 131, 31};
        bool valid = n.tech >= level;
        registerBox(b, [this, id] { focus(id); });
        ui.rect(b, b.has(mouse) ? rgb(0x24414a) : rgb(0x102733));
        ui.diamond({b.x + 12, b.y + 16}, 4, flag(other.owner));
        ui.text(Small, {b.x + 24, b.y + 16}, other.name, valid ? paper : dim, 0, 0, valid ? 99 : 76);
        if (!valid)
            ui.text(Mono, {b.x + 123, b.y + 16}, "L" + to_string(level), gold, 1);
        if (b.has(mouse))
            hint = valid ? other.good + "   /   Go to " + other.name
                         : format("Requires navigation level {}", level);
    }
    y = height - 93;
    panelBox({width - 257, y, 237, 73});
    ui.text(Heading, {width - 237, y + 34}, to_string(game.year), paper);
    if (client && !game.over) {
        int active = client->match->active();
        auto caption = !client->connected                    ? std::string("Reconnecting...")
                       : !(client->present & (1u << active)) ? game.nations[active].name + " away"
                       : active == game.human                ? std::string("Your turn")
                                                             : game.nations[active].name + " to play";
        panelBox({width - 257, y - 47, 237, 39});
        ui.text(Bold, {width - 138, y - 28}, caption, client->connected ? flag(active) : gold, .5f, 0, 220);
    }
    if (button(
            {width - 162, y + 12, 130, 49},
            game.over ? "Results"
            : client  ? client->mayAct() ? "End turn" : "Waiting"
                      : "End year",
            [this] {
                if (game.over)
                    panel = Panel::Result;
                else
                    advance();
            },
            {}, true, game.over || !client || client->mayAct()))
        hint = game.over ? "Review final scores"
               : client  ? "Pass control to the next power   [Space]"
                         : format("{} orders left   /   End year   [Space]", game.actions);
    if (!game.over && game.year == 1500 && game.actions == 2) {
        Box tip{width - 274, 88, 254, 123};
        panelBox(tip);
        ui.text(Small, {tip.x + 17, tip.y + 22}, "FIRST VOYAGE", gold, 0, 1.7);
        ui.text(Body, {tip.x + 17, tip.y + 51}, "Select a linked port and settle.", paper);
        ui.text(Body, {tip.x + 17, tip.y + 74}, "Invest in markets to earn gold.", paper);
        ui.text(Small, {tip.x + 17, tip.y + 101}, "H   /   Open the captain's guide", sea);
        registerBox(tip, [this] { panel = Panel::Help; });
    }
    if (!game.over && (game.year > 1500 || game.actions < 2)) {
        auto job = game.contract(game.human);
        float left = width - 255;
        panelBox({left, 88, 235, 136});
        ui.text(Small, {left + 15, 110}, format("DELIVER BY {}", job.due), gold, 0, 1.3);
        ui.text(Bold, {left + 220, 110}, "+20g", job.ready() ? sea : gold, 1);
        for (int i : {0, 1}) {
            int id = i ? job.second : job.first;
            auto& site = game.ports[id];
            bool supplied = i ? job.matched : job.supplied;
            Box b{left + 13, 128.f + i * 34, 209, 29};
            registerBox(b, [this, id] { focus(id); });
            ui.rect(b, b.has(mouse) ? rgb(0x24414a) : rgb(0x102733));
            ui.diamond({left + 25, b.y + 14}, 4, supplied ? sea : dim);
            ui.text(Small, {left + 36, b.y + 14}, site.good, supplied ? sea : paper);
            ui.text(Small, {left + 211, b.y + 14}, site.name, dim, 1, 0, 103);
            if (b.has(mouse))
                hint = (supplied ? "Supplied   /   " : "Visit a source   /   ") + site.name;
        }
        ui.text(Small, {left + 15, 207}, job.ready() ? "Ready for delivery" : "Own or trade for both goods",
                job.ready() ? sea : dim);
    }
    if (!game.log.empty()) {
        panelBox({20, height - 93, 296, 73});
        ui.text(Small, {37, height - 73}, "SHIP'S LOG", gold, 0, 1.8);
        ui.text(Body, {37, height - 46}, game.log.front(), paper, 0, 0, 262);
        registerBox({20, height - 93, 296, 73}, [this] { panel = Panel::Ledger; });
    }
}
void App::toolbar() {
    bool play = mode == Mode::Campaign;
    float x = (width - 484) / 2 + static_cast<float>(play) * 24, y = height - 68;
    if (!play) {
        ui.rect({0, 0, width, 77}, alpha(ink, 195));
        button({22, 22, 121, 41}, "Main menu", [this] { home(); });
        ui.text(Small, {width - 26, 32}, gpu.fullDetail ? "32K SURVEY" : "8K ATLAS", gold, 1, 2);
        ui.text(Mono, {width - 26, 57}, layer == 3 ? "GEBCO 2024" : "WGS 84", dim, 1);
        ui.text(Body, {width / 2, 40},
                "Right drag to rotate    /    Wheel to zoom    /    Middle drag to pan    /    H for help",
                paper, .5);
    }
    panelBox({x - 7, y - 7, 498, 54});
    const char* maps[] = {"Terrain", "Provinces", "Elevation", "Seafloor"};
    button({x, y, 114, 40}, maps[layer], [this] { layer = (layer + 1) % 4; }, "Switch map layer   [G]");
    button(
        {x + 119, y, 83, 40},
        grid == 0   ? "Grid off"
        : grid == 1 ? "Survey"
                    : "Hexes",
        [this] { gridMode(); }, "Cycle survey, legacy hexes and off   [L]   /   Zoom in for cells");
    if (play)
        button(
            {x + 207, y, 91, 40}, routes ? "Routes" : "Hidden", [this] { routes = !routes; },
            "Toggle routes   [T]");
    else
        button({x + 207, y, 91, 40}, "Help", [this] { panel = Panel::Help; });
    button({x + 303, y, 83, 40}, "World", [this] { world(); }, "Reset camera   [R]");
    button({x + 391, y, 44, 40}, "-", [this] { cam.zoom(.35f); }, "Zoom out   [X]");
    button({x + 440, y, 44, 40}, "+", [this] { cam.zoom(-.35f); }, "Zoom in   [Z]");
    if (std::ranges::any_of(spots, [&](auto& spot) { return spot.box.has(mouse); }))
        return;
    if (auto loc = location(); !loc.empty()) {
        float len = ui.width(Mono, loc) + 24;
        ui.rect({x + 242 - len / 2, y - 39, len, 27}, alpha(ink, 197));
        ui.text(Mono, {x + 242, y - 26}, loc, paper, .5f);
    }
}
void App::overlay() {
    hint.clear();
    spots.clear();
    registerBox({0, 0, width, height});
    ui.rect({0, 0, width, height}, 0x000913bc);
    float w = panel == Panel::Menu ? 468 : 792, h = 624, x = (width - w) * .5f, y = (height - h) * .5f;
    panelBox({x, y, w, h});
    ui.compass({x + 43, y + 44}, 24, gold);
    bool result = panel == Panel::Result;
    string titleText = panel == Panel::Menu   ? "Game menu"
                       : panel == Panel::Help ? "Captain's guide"
                       : result               ? (game.winner == game.human ? "Victory" : "Defeat")
                                              : "Standings";
    ui.text(Heading, {x + 82, y + 43}, titleText);
    button({x + w - 61, y + 23, 37, 37}, "X", [this] { panel = Panel::None; });
    ui.rect({x + 28, y + 84, w - 56, 1}, lineColor);
    if (panel == Panel::Menu) {
        float left = x + 32;
        button({left, y + 105, w - 64, 45}, "Resume", [this] { panel = Panel::None; }, {}, true);
        if (client) {
            button(
                {left, y + 163, 195, 40}, server ? "Copy invite" : "Server saves", [this] { copyInvite(); },
                "Server saves automatically", false, bool(server));
            button({left + 208, y + 163, 196, 40}, server ? "Stop hosting" : "Disconnect",
                   [this] { home(); });
        } else {
            button(
                {left, y + 163, 195, 40}, "Save   /   F5",
                [this] {
                    save(true);
                    panel = Panel::None;
                },
                "Keep a separate manual save", false, mode == Mode::Campaign);
            button(
                {left + 208, y + 163, 196, 40}, "Restore   /   F9", [this] { load(true); },
                "Open the manual save", false, hasSave);
        }
        button({left, y + 216, w - 64, 39}, "Captain's guide", [this] { panel = Panel::Help; });
        ui.text(Small, {left, y + 287}, "DISPLAY", gold, 0, 1.8);
        button({left, y + 308, 195, 41}, gpu.vsync ? "VSync on" : "VSync off",
               [this] { gpu.sync(!gpu.vsync); });
        button({left + 208, y + 308, 196, 41},
               cap         ? format("Limit   {} fps", cap)
               : gpu.vsync ? "Display refresh"
                           : "Uncapped",
               [this] { cap = cap == 60    ? 120
                              : cap == 120 ? 0
                                           : 60; });
        button({left, y + 362, 195, 41}, "Fullscreen   /   F", [this] { key(SDLK_F); });
        button(
            {left + 208, y + 362, 196, 41}, format("Relief   {:.1f}", relief),
            [this] {
                relief = relief < .5f ? 1.5f : relief < 2.f ? 2.9f : relief < 3 ? 4.5f : 0.f;
            },
            "Change hill shading");
        ui.text(Mono, {left, y + 431}, "Graphics   /   " + gpu.name, dim, 0, 0, w - 64);
        ui.text(Mono, {left, y + 455},
                client ? client->endpoint() + "   /   " + client->status
                       : "F3   Performance     F2   Hide interface",
                dim, 0, 0, w - 64);
        button(
            {left, y + 490, w - 64, 42}, "Main menu", [this] { home(); },
            client ? "Leave the hosted game" : "Your campaign autosaves after every order");
        button({left, y + 546, w - 64, 42}, "Quit game", [this] { quit = true; });
    } else if (panel == Panel::Help) {
        auto section = [&](float top, string_view heading, std::initializer_list<string_view> lines) {
            ui.text(Small, {x + 34, y + top}, heading, gold, 0, 1.8);
            for (auto s : lines)
                ui.text(Body, {x + 34, y + (top += 25)}, s, paper);
        };
        section(
            112, "THE RACE FOR 160 PRESTIGE",
            {"You have two orders each year. Gold carries over, unused orders expire. The highest score wins",
             client
                 ? "after 1550 if nobody reaches 160. Eliminated players can watch the remaining powers."
                 : "at the end of 1550 if nobody reaches 160. Lose your last port and your campaign ends."});
        section(
            197, "YOUR FIRST ORDERS",
            {"Choose a connected port, then Settle. Build a market to increase income. Navigation opens "
             "longer",
             client ? "routes. Players must accept your pact. You pay 35 gold to offer it. Acceptance costs "
                      "one order."
                    : "routes. Click a rival in Standings to propose a trade pact. Both powers gain 4 gold "
                      "each year.",
             "To capture a port, bring at least two ships and more strength than its defense. You lose two "
             "ships.",
             "Fulfill contracts for 20 gold. Control both goods or get them through pacts at the end of the "
             "due year."});
        section(333, "PRESTIGE",
                {"Port +6     New good +3     Market +3     Fort or ship +1     Navigation +5     Trade pact "
                 "+8"});
#if defined(GLOBE_OFFLINE) || defined(SDL_PLATFORM_ANDROID) || defined(SDL_PLATFORM_IOS)
        section(398, "TOUCH CONTROLS",
                {"Tap a port or its name to select it. Tap Locate to center the view.",
                 "Drag one finger to rotate the world. Pinch with two fingers to zoom.",
                 "Use the bottom bar to change layers or reset to World view.",
                 "Tap Standings to visit a rival. Tap Menu to save or return to the title."});
#else
        section(
            398, "NAVIGATION",
            {"Right drag or WASD    Orbit        Middle drag or Ctrl + WASD    Pan        Wheel or Z / X    "
             "Zoom",
             "Q / E    Roll        Shift    Faster        R    World view        Home    Selected port       "
             " F    Fullscreen",
             "Left click    Select        Double click    Center        Left / Right    Cycle your ports     "
             "   Tab    Standings",
             "G    Layers        L    Grid        T    Routes        N    Names        F2    Hide interface  "
             "      Esc    Menu",
             client ? "1 - 4    Order        Space    End turn        The host saves automatically.        H "
                      "   Guide"
                    : "1 - 4    Order        Space    End year        F5 / F9    Save / restore        H    "
                      "Guide"});
#endif
        button(
            {x + w - 213, y + h - 69, 181, 43}, "Back to the map", [this] { panel = Panel::None; }, {}, true);
    } else {
        std::array<int, 6> ranking{0, 1, 2, 3, 4, 5};
        std::stable_sort(ranking.begin(), ranking.end(),
                         [&](int a, int b) { return game.score(a) > game.score(b); });
        ui.text(Body, {x + 31, y + 111},
                game.over ? format("{} won in {}.", game.nations[game.winner].name, game.year)
                          : "Select a power to visit its ports. Reach 160 prestige to win.",
                sea);
        auto row = [&](float yy, string_view name, string s, string portsText, string fleet, string strength,
                       string score, Color c) {
            ui.text(Bold, {x + 50, y + yy}, name, c);
            ui.text(Body, {x + 249, y + yy}, s, dim);
            ui.text(Mono, {x + 421, y + yy}, portsText, paper, 1);
            ui.text(Mono, {x + 521, y + yy}, fleet, paper, 1);
            ui.text(Mono, {x + 621, y + yy}, strength, paper, 1);
            ui.text(Mono, {x + 737, y + yy}, score, gold, 1);
        };
        row(153, "Power", "Status", "Ports", "Ships", "Strength", "Prestige", dim);
        int k = 0;
        for (auto f : ranking) {
            auto& n = game.nations[f];
            int count = game.count(f);
            float yy = 192 + 41 * k++;
            Box b{x + 29, y + yy - 18, w - 58, 36};
            ui.rect(b, b.has(mouse) && count ? rgb(0x24414a) : rgb(0x102630));
            ui.diamond({x + 42, y + yy}, 4, flag(f));
            row(yy, n.name,
                !count            ? "Eliminated"
                : f == game.human ? "You"
                : client && (client->match->mask() & (1u << f)) && !(client->present & (1u << f)) ? "Away"
                : game.pact(f, game.human)                                                        ? "Trading"
                : client ? (client->match->mask() & (1u << f)) ? "Player" : "AI"
                         : "Rival",
                to_string(count), to_string(n.fleet), to_string(game.power(f)), to_string(game.score(f)),
                flag(f));
            if (count)
                registerBox(b, [this, f] {
                    int id = game.nations[f].home;
                    if (game.ports[id].owner != f)
                        for (int i = 0; i < int(game.ports.size()); i++)
                            if (game.ports[i].owner == f) {
                                id = i;
                                break;
                            }
                    focus(id);
                    panel = Panel::None;
                });
        }
        ui.text(Small, {x + 32, y + 441}, "SHIP'S LOG", gold, 0, 1.8);
        for (size_t i = 0; i < game.log.size(); i++)
            ui.text(Body, {x + 32 + (i / 4) * 363.f, y + 470 + (i % 4) * 22.f}, game.log[i], paper, 0, 0,
                    351);
        button(
            {x + w - 215, y + 561, 181, 40}, result ? "Main menu" : "Return",
            [this, result] {
                if (result)
                    home();
                else
                    panel = Panel::None;
            },
            {}, true);
    }
}
} // namespace globe
