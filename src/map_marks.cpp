#include "app.hpp"
#include "cartography.hpp"
#include "render/miniatures.hpp"
#include "render/emblems.hpp"
#include "world_map.hpp"
#include <algorithm>
#include <cmath>
#include <format>

namespace globe {
using std::format;
namespace {
constexpr Color seaInk = rgb(0x9dd1d6), soot = rgb(0x10121a);
void script(Ink& ui, Face face, vec2 center, string_view title, Color text, float spacing, float fit) {
    for (auto offset : {vec2(-1, 0), vec2(1, 0), vec2(0, 1.3f), vec2(0, -1)})
        ui.text(face, center + offset, title, alpha(soot, 212), .5f, spacing, fit);
    ui.text(face, center, title, text, .5f, spacing, fit);
}
void siteRing(Ink& ui, vec2 at, float radius) {
    ui.circle(at, radius + 2.5f, alpha(ink, 214), 3);
    ui.circle(at, radius + 1.5f, shell, 1.7f);
    for (auto d : {vec2(1, 0), vec2(-1, 0), vec2(0, -1), vec2(0, 1)}) {
        ui.diamond(at + d * (radius + 1.4f), 4.6f, ink);
        ui.diamond(at + d * (radius + 1.4f), 3.1f, gold);
    }
}
} // namespace
void App::mapMarks() {
    const auto& s = *sim;
    const auto& p = s.planet;
    const bool scenic = (s.layer <= 1 || logisticsMap()) && grid != 2;
    const bool fine = cam.altitude < .82f && scenic;
    const bool detailed = cam.altitude < 1.53f && scenic;
    const bool cities = detailed && cam.altitude > .055f;
    const bool political = s.layer == 1 && !logisticsMap();
    const float h = height;
    // Keep place names outside desks, announcements, or other labels.
    std::vector<Box> occupied;
    occupied.reserve(80);
    occupied.push_back({0, 0, width, 66});
    occupied.push_back({12, 65, 957, 52});
    if (desk >= 0)
        occupied.push_back({10, 117, 353, 522});
    occupied.push_back({width - 236, 69, 235, grid == 2 ? 561.f : 450.f});
    if (grid != 2)
        occupied.push_back({width - 229, height - 217, 223, 140});
    occupied.push_back({0, height - 82, width, 82});
    occupied.push_back({width * .5f - 254, height - 124, 508, 47});
    auto clear = [&](Box b) {
        return b.x >= 3 && b.x + b.w < width - 3 && b.y >= 65 && b.y + b.h < h - 65 &&
               std::ranges::none_of(occupied, [&](Box other) { return other.hits(b); });
    };
    auto point = [&](int id) { return cam.project(cellNormal(id)); };
    auto visible = [&](vec2 v) { return v.x >= 0 && v.x < width && v.y > 62 && v.y < h - 70; };

    // Bronze double-case roads at the regional scale. The illuminated line
    // follows the exact trade path, including any bends at the meridian.
    if (routes && cam.altitude < 1.6f && !(s.layer == 2 && vectors) && !(s.layer == 4 && migrations) &&
        !(grid == 2 && s.layer == 0)) {
        for (const auto& route : p.routes) {
            bool chosen = route.from == s.selected || route.to == s.selected;
            std::optional<vec2> prev;
            float road = std::clamp(.95f / cam.altitude, .92f, 3.8f);
            for (int id : route.path) {
                auto xy = point(id);
                if (prev && xy) {
                    auto a = *prev, b = *xy;
                    if (std::max(a.x, b.x) >= 0 && std::max(a.y, b.y) > 60 && std::min(a.x, b.x) < width &&
                        std::min(a.y, b.y) < h) {
                        ui.line(a, b, alpha(soot, 186), road + (chosen ? 3.2f : 1.9f));
                        ui.line(a, b, chosen ? rgb(0xffdb83) : rgb(0xd0a76e), road + (chosen ? 1.55f : 0.f));
                        if (chosen)
                            ui.line(a, b, paper, 1);
                        if (s.strategy.era > 0 && cam.altitude < .44f) {
                            vec2 d = b - a;
                            float length = glm::length(d);
                            if (length > 0.1f) {
                                vec2 side = vec2(-d.y, d.x) * (3.f / length);
                                for (float t = 4; t < length; t += 8) {
                                    vec2 q = a + d * (t / length);
                                    ui.line(q - side, q + side, alpha(soot, 163), 1.2f);
                                }
                            }
                        }
                    }
                }
                prev = xy;
            }
        }
    }

    auto drawPlace = [&](int id, bool capital) {
        auto pos = point(id);
        if (!pos || !visible(*pos))
            return;
        auto at = *pos;
        const auto& city = p.cells[id];
        int owner = city.owner;
        if (owner < 0)
            return;
        auto tint = countryTint(p.emblem(owner));
        bool chosenSite = s.selected == id;
        float size = std::clamp(29.f / cam.altitude, 22.f, 56.f) + (capital ? 12 : 0);
        float extent = cities ? size * .51f : capital ? 14 : 7;
        if (chosenSite && grid != 2)
            siteRing(ui, at, extent + 2);
        // Keep the ground anchor on the selectable hex; the pick box expands
        // only as far as the drawn silhouette.
        if (cities) {
            townMiniature(ui, at + vec2(0, 3), size, s.strategy.era, city, tint, capital);
            if (capital)
                crest(at + vec2(-size * .47f, -size * .53f), std::clamp(size * .27f, 10.f, 16.f),
                      p.emblem(owner));
        } else if (capital) {
            crest(at, owner == 0 ? 16 : 12, p.emblem(owner));
        } else {
            ui.diamond(at, 6, ink);
            ui.diamond(at, 4, tint);
            if (city.school)
                ui.circle(at, 8, paper, 1);
        }
        Box hit{at.x - extent, at.y - (cities ? size * .92f : extent), extent * 2,
                cities ? size + 5 : extent * 2};
        if (cities && capital) {
            hit.x -= size * .25f;
            hit.w += size * .25f;
        }
        if (grid != 2) {
            registerBox(hit, [this, id, capital] {
                if (capital)
                    place(id);
                else {
                    sim->select(id);
                    surveyPin.reset();
                }
            });
            if (hit.has(mouse))
                hint = format("{}   /   {} people   /   {}% knowledge", placeName(p, id), city.population,
                              city.knowledge);
        }
        if (!labels || grid == 2)
            return;
        if (!capital && (!fine || !clear({at.x - 6, at.y - 6, 12, 12})))
            return;
        if (!cities && !capital)
            return;
        if (capital && cam.altitude > 2.65f && owner != 0)
            return;
        bool realm = political && capital && cam.altitude > .34f;
        std::string name = realm || !cities ? p.countries[owner].name : placeName(p, id);
        if (realm)
            for (auto& ch : name)
                if (ch >= 'a' && ch <= 'z')
                    ch -= 32;
        float tracking = realm ? std::clamp(5.f / cam.altitude, 2.f, 8.f) : .35f;
        auto face = realm && cities ? Heading : capital ? Inscription : Small;
        float w = std::min(realm ? 172.f : 118.f, ui.width(face, name, tracking));
        float bottom = chosenSite ? extent + 19 : cities ? 19 : 31;
        for (float offset : {bottom, -(cities ? size : extent) - 16.f}) {
            vec2 where = at + vec2(0, offset);
            Box area{where.x - w / 2 - 5, where.y - 12, w + 10, 25};
            if (!clear(area))
                continue;
            occupied.push_back(area);
            script(ui, face, where, name, chosenSite ? shell : paper, tracking, w + 1);
            break;
        }
    };
    for (int id = 0; id < int(p.countries.size()); id++)
        drawPlace(p.countries[id].capital, true);
    if (cam.altitude < 1.62f && grid != 2) {
        for (int id : s.towns) {
            auto& town = p.cells[id];
            if (town.owner >= 0 && p.countries[town.owner].capital != id)
                drawPlace(id, false);
        }
    }
    if (s.earth && labels && scenic && cam.altitude < 1.63f && cam.altitude > .13f) {
        for (auto& water : seas) {
            auto at = cam.project(normal(water.lon, water.lat));
            if (!at || !visible(*at))
                continue;
            float spacing = std::clamp(2.f / cam.altitude, 1.f, 4.f);
            float w = ui.width(Inscription, water.name, spacing) + 6;
            Box b{at->x - w * .5f, at->y - 12, w, 24};
            if (!clear(b))
                continue;
            bool open = true;
            for (float frac : {-.45f, 0.f, .45f}) {
                auto pin = cam.pick(*at + vec2(frac * w, 0));
                if (!pin || p.cells[cellAt(coords(*pin))].land()) {
                    open = false;
                    break;
                }
            }
            if (open) {
                ui.text(Inscription, *at + vec2(0, 1), water.name, ink, .5f, spacing);
                ui.text(Inscription, *at, water.name, alpha(seaInk, 208), .5f, spacing);
                occupied.push_back(b);
            }
        }
    }
    if (!logisticsMap() && s.layer == 3 && cam.altitude < 1.55f && grid != 2) {
        // Sample actual goods at the projection scale. Each marker and
        // its action belong to the same accessible simulation cell.
        constexpr Emblem goods[]{Emblem::Leaf, Emblem::Fish,   Emblem::Wheat, Emblem::Timber,
                                 Emblem::Iron, Emblem::Copper, Emblem::Salt};
        for (float y = 142; y < height - 118; y += 76)
            for (float x = 43; x < width - 38; x += 78) {
                auto pin = cam.pick({x, y});
                if (!pin)
                    continue;
                int id = cellAt(coords(*pin));
                const auto& c = p.cells[id];
                auto at = point(id);
                if (c.resource == Planet::Resource::None || c.settled || !at)
                    continue;
                Box b{at->x - 15, at->y - 15, 30, 30};
                if (!clear(b))
                    continue;
                occupied.push_back(b);
                ui.medallion(*at, 12, rgb(0x1c2a31));
                emblem(ui, *at, 17, goods[int(c.resource)]);
                registerBox(b, [this, id] { sim->select(id); });
                if (b.has(mouse))
                    hint = format("{}   /   Province {}", Planet::name(c.resource), c.region + 1);
            }
    }
}
} // namespace globe
