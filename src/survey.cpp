#include "app.hpp"
#include "atmosphere.hpp"
#include <algorithm>
#include <cmath>
#include <format>

namespace globe {
using std::format;
using std::string;

vec2 App::surveyed() const {
    int i = sim->selected;
    if (surveyPin && cellAt(*surveyPin) == i)
        return *surveyPin;
    return cellDegrees(i);
}
void App::focusSurvey(vec2 ll, float distance) {
    cam.lon = ll.x;
    cam.lat = std::clamp(ll.y, -89.99f, 89.99f);
    cam.pan = {};
    cam.target = distance;
    wheelAnchor.reset();
}
void App::surveyUI() {
    const auto& p = sim->planet;
    int id = sim->selected;
    const auto& cell = p.cells[id];
    auto point = surveyed();
    auto local = observe(p, id);
    auto hex = Hex::at(point);
    bool land = sim->earth ? map.isLand(hex) : cell.land();
    Color tint = land ? gold : rgb(0x82c9f1);
    float x = width - 232, l = x + 16, end = x + 201;
    realmBox({x, 75, 217, 546});
    ui.text(Small, {l, 97}, sim->earth ? "EARTH SURVEY" : "LOCAL SURVEY", gold, 0, 1.3);
    button({end - 22, 85, 24, 24}, "X", [this] { gridMode(); }, "Close survey   [L]");
    ui.rect({l, 116, 185, 1}, lineColor);
    ui.text(Label, {l, 139}, format("{}   #{}", land ? "Land" : "Sea", sim->earth ? hex.id() : id + 1), tint,
            0, 0, 186);
    ui.text(Mono, {l, 163},
            format("{:.3f}{}   {:.3f}{}", std::abs(point.y), point.y < 0 ? 'S' : 'N', std::abs(point.x),
                   point.x < 0 ? 'W' : 'E'),
            paper, 0, 0, 186);
    auto row = [&](float y, string_view label, string value, Color accent = paper) {
        ui.text(Body, {l, y}, label, dim, 0, 0, 82);
        ui.text(Bold, {end, y}, value, accent, 1, 0, 100);
    };
    if (sim->earth)
        row(190, "GEBCO", format("{:+} m", map.elevation(point)), tint);
    else
        row(190, "Relief", format("{:+} units", local.altitude), tint);
    row(216, "Province", format("{}   #{}", cell.land() ? "Land" : "Sea", cell.region + 1));
    row(242, "Terrain", string(local.terrain));
    row(268, "Biome", string(Planet::name(cell.biome)));
    ui.rect({l, 287, 185, 1}, lineColor);
    ui.text(Small, {l, 307}, "LOCAL CONDITIONS", gold, 0, 1.1);
    ui.text(Heading, {l, 338}, format("{:02}:{:02}", local.hour, local.minute), paper);
    ui.text(Bold, {end, 339}, local.phase, local.daylight ? gold : sea, 1, 0, 96);
    row(372, string(local.season), string(Planet::name(local.weather)), sea);
    row(398, "Air", format("{} C", local.temperature));
    row(424, "Humidity", format("{}%", local.humidity));
    row(450, "Pressure", format("{} hPa", local.pressure));
    row(476, "Wind from", format("{}   {}", local.windFrom, local.windSpeed));
    row(502, "River", cell.river ? format("{} / 100", cell.river) : "None");
    button(
        {l, 526, 89, 35}, "Region", [this, point] { focusSurvey(point, .76f); },
        "Survey the surrounding region");
    button(
        {l + 96, 526, 89, 35}, "Detail", [this, point] { focusSurvey(point, .032f); },
        "Zoom to the pinned coordinates", true);
    int next = cell.downstream;
    button(
        {l, 570, 185, 35}, "Follow water",
        [this, next] {
            sim->select(next);
            surveyPin.reset();
            focusSurvey(surveyed(), std::clamp(cam.target, .06f, .55f));
        },
        "Follow the drainage path one hex toward the sea", false, next >= 0 && cell.land());
}
} // namespace globe
