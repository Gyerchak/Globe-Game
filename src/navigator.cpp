#include "app.hpp"
#include <algorithm>
#include <cmath>

namespace globe {
void App::navigator() {
    Box chart{width - 219, height - 201, 197, 98};
    realmBox({chart.x - 7, chart.y - 7, chart.w + 14, chart.h + 14});
    ui.overview(chart);
    for (int i = 1; i < 6; ++i)
        ui.rect({chart.x + i * chart.w / 6, chart.y, 1, chart.h}, alpha(paper, 18));
    ui.rect({chart.x, chart.center().y, chart.w, 1}, alpha(paper, 39));
    auto mapPos = [&](vec2 ll) {
        return vec2(chart.x + chart.w * std::clamp(ll.x / 360 + .5f, 0.f, 1.f),
                    chart.y + chart.h * std::clamp(.5f - ll.y / 180, 0.f, 1.f));
    };
    // Trace the smaller of the camera's visible horizon and the screen edges.
    // The projected equirectangular inset breaks at the date line.
    std::optional<vec2> last;
    constexpr int steps = 48;
    vec2 d{1, 0};
    constexpr float angle = 6.28318530718f / steps;
    vec2 rot{std::cos(angle), std::sin(angle)};
    for (int i = 0; i <= steps; i++) {
        float distance = cam.radius() * .9998f;
        if (std::abs(d.x) > .0001f)
            distance = std::min(distance, ((d.x > 0 ? width : 0) - cam.center.x) / d.x);
        if (std::abs(d.y) > .0001f)
            distance = std::min(distance, ((d.y > 0 ? height : 0) - cam.center.y) / d.y);
        auto n = cam.pick(cam.center + d * distance);
        if (n) {
            auto point = mapPos(coords(*n));
            if (last && std::abs(last->x - point.x) < chart.w * .48f) {
                ui.line(*last, point, alpha(ink, 162), 2.6f);
                ui.line(*last, point, rgb(0xffedb5), 1.2f);
            }
            last = point;
        } else
            last.reset();
        d = {d.x * rot.x - d.y * rot.y, d.x * rot.y + d.y * rot.x};
    }
    auto pos = mapPos(cellDegrees(sim->planet.countries[0].capital));
    ui.diamond(pos, 4, ink);
    ui.diamond(pos, 2.7f, gold);
    auto focus = mapPos({cam.lon, cam.lat});
    ui.circle(focus, 2.6f, ink);
    ui.circle(focus, 1.7f, paper);
    ui.stroke(chart, deepGold);
    if (chart.has(mouse)) {
        hint = "Click to move the globe   /   Gold marks your capital";
        ui.line({mouse.x, chart.y}, {mouse.x, chart.y + chart.h}, alpha(paper, 148));
        ui.line({chart.x, mouse.y}, {chart.x + chart.w, mouse.y}, alpha(paper, 148));
    }
    registerBox(chart, [this, chart] {
        cam.lon = (mouse.x - chart.x) * 360 / chart.w - 180;
        cam.lat = std::clamp(90 - (mouse.y - chart.y) * 180 / chart.h, -89.99f, 89.99f);
        cam.pan = {};
        wheelAnchor.reset();
    });
}
} // namespace globe
