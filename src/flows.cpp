#include "app.hpp"
#include <algorithm>
#include <cmath>
#include <format>

namespace globe {
namespace {
void arrow(Ink& ui, vec2 origin, vec2 tip, Color fill) {
    auto displacement = tip - origin;
    if (glm::dot(displacement, displacement) < 2)
        return;
    vec2 dir = glm::normalize(displacement), across{-dir.y, dir.x};
    ui.line(origin, tip - dir * 3.f, alpha(ink, 175), 3.7f);
    ui.triangle(tip + dir * 2.f, tip - dir * 7.f + across * 5.f, tip - dir * 7.f - across * 5.f,
                alpha(ink, 190));
    ui.line(origin, tip - dir * 4.f, fill, 1.8f);
    ui.triangle(tip, tip - dir * 6.f + across * 3.1f, tip - dir * 6.f - across * 3.1f, fill);
}
} // namespace
void App::mapArrows() {
    auto& p = sim->planet;
    if (sim->layer == 2 && vectors) {
        bool currents = vectors == 2;
        // A sparse screen lattice remains legible from a global view to a
        // single valley. Project the east/south tangent through the camera.
        float spacing = std::max(64.f, width / 26.f);
        for (float y = 142; y < height - 123; y += spacing)
            for (float x = spacing * .5f; x < width - 25; x += spacing) {
                vec2 at{x, y};
                auto n = cam.pick(at);
                if (!n || glm::dot(*n, cam.out) * (1 + cam.altitude) < 1.f + .02f * cam.altitude)
                    continue;
                auto ll = coords(*n);
                auto& cell = p.cells[cellAt(ll)];
                if (currents && cell.land())
                    continue;
                int u = currents ? cell.currentX : cell.windX, v = currents ? cell.currentY : cell.windY;
                if (!u && !v)
                    continue;
                vec3 east = normal(ll.x + 90, 0);
                vec3 tangent = east * float(u) + glm::cross(east, *n) * float(v);
                float forward = glm::dot(tangent, cam.out) / (1 + cam.altitude - glm::dot(*n, cam.out));
                auto delta = tangent + (*n) * forward;
                vec2 bearing{glm::dot(delta, cam.east), -glm::dot(delta, cam.north)};
                if (glm::dot(bearing, bearing) < .00001f)
                    continue;
                vec2 d = glm::normalize(bearing) *
                         std::min(16.f, 5.f + std::hypot(float(u), float(v)) * (currents ? 1.8f : .85f));
                arrow(ui, at - d, at + d, currents ? sea : paper);
            }
    }
    if (sim->layer == 4 && migrations) {
        // Connections indicate actual departures and arrivals. The arc is a
        // geographic connector, not a reconstruction of every travelled road.
        for (auto trip : sim->society.movement) {
            vec3 a = cellNormal(trip.from), b = cellNormal(trip.to);
            bool local = !trip.international;
            bool active = sim->selected == trip.from || sim->selected == trip.to;
            Color tint = local ? gold : sea;
            int steps = std::clamp(int(glm::length(a - b) * 32), 4, 56);
            if (steps % 2)
                ++steps;
            auto prev = cam.project(a);
            auto first = prev;
            for (int i = 1; i <= steps; ++i) {
                auto n = glm::mix(a, b, float(i) / steps);
                if (glm::dot(n, n) < .000001f) {
                    prev.reset();
                    continue;
                }
                auto point = cam.project(glm::normalize(n));
                if (point && prev) {
                    ui.line(*prev, *point, alpha(ink, 200), active ? 5.5f : 3.5f);
                    ui.line(*prev, *point, tint, active ? 2.9f : 1.75f);
                }
                prev = point;
            }
            if (!first || !prev || glm::distance(*first, *prev) < 27.f)
                continue;
            vec2 unit = glm::normalize(*prev - *first);
            auto v = glm::mix(a, b, .8f);
            if (glm::dot(v, v) > .00001f)
                if (auto q = cam.project(glm::normalize(v)); q && glm::distance(*q, *prev) > 1)
                    unit = glm::normalize(*prev - *q);
            arrow(ui, *prev - unit * 24.f, *prev - unit * 12.f, tint);
            auto m = glm::mix(a, b, .5f);
            if (glm::dot(m, m) < .000001f)
                continue;
            auto center = cam.project(glm::normalize(m));
            if (!center || center->x < 5 || center->x >= width || center->y < 112 ||
                center->y >= height - 112)
                continue;
            if (active || glm::distance(*first, *prev) > 68) {
                auto tag = std::to_string(trip.count);
                float w = ui.width(Small, tag) + 12;
                Box box{center->x - w * .5f, center->y - 10, w, 20};
                ui.rect(box, alpha(ink, 233));
                ui.stroke(box, alpha(tint, 150));
                ui.text(Small, *center, tag, tint, .5f);
                if (box.has(mouse))
                    hint = std::format("{} migrants   /   Province {} to {}", trip.count,
                                       p.cells[trip.from].region + 1, p.cells[trip.to].region + 1);
                registerBox(box, [this, id = trip.to] { place(id); });
            }
        }
    }
    if (grid == 2 && sim->layer == 0) {
        int step = sim->selected;
        auto prev = cam.project(cellNormal(step));
        for (int i = 0; i < Planet::size && p.cells[step].land(); ++i) {
            step = p.cells[step].downstream;
            if (step < 0)
                break;
            auto point = cam.project(cellNormal(step));
            if (prev && point) {
                ui.line(*prev, *point, alpha(ink, 195), 4.6f);
                ui.line(*prev, *point, rgb(0x56e1f4), 2.3f);
                if (!i && glm::distance(*prev, *point) > 20.f)
                    arrow(ui, *prev, *point, sea);
            }
            prev = point;
        }
    }
}
} // namespace globe
