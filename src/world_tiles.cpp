#include "world_tiles.hpp"
#include <stdexcept>

namespace globe {
vec2 cellDegrees(int id) {
    const int row = id / Planet::w;
    return {(id % Planet::w + .5f + .5f * (row & 1)) * 360 / Planet::w - 180,
            90 - (row + .5f) * 180 / Planet::h};
}
vec3 cellNormal(int id) {
    // All longitudes repeat after two rows and all cells on a row share
    // latitude. Avoid a 3-float copy of every normal on every planet.
    static const auto longitude = [] {
        std::array<vec2, Planet::w * 2> values{};
        for (int i = 0; i < int(values.size()); ++i) {
            auto a = glm::radians(cellDegrees(i).x);
            values[i] = {std::sin(a), std::cos(a)};
        }
        return values;
    }();
    static const auto latitude = [] {
        std::array<vec2, Planet::h> values{};
        for (int i = 0; i < int(values.size()); ++i) {
            auto a = glm::radians(cellDegrees(i * Planet::w).y);
            values[i] = {std::sin(a), std::cos(a)};
        }
        return values;
    }();
    auto lon = longitude[id % (2 * Planet::w)], lat = latitude[id / Planet::w];
    return {lon.x * lat.y, lat.x, lon.y * lat.y};
}
namespace {
struct Cap {
    vec3 axis;
    float chord;
};
// Each projection bound is a plane through the eye. Test against a ball
// covering every hex in the section, including the linear sampling fringe.
struct Frustum {
    struct Plane {
        vec3 axis;
        float offset, scale;
        Plane(vec3 n, float d) : axis(n), offset(d), scale(glm::length(n)) {}
    };
    Plane planes[5];
    Frustum(const Camera& c, vec2 size)
        : planes{
              {c.out, 1.f / (1 + c.altitude)},
              {c.east * c.focal - c.out * c.center.x, -c.center.x * (1 + c.altitude)},
              {-c.east * c.focal - c.out * (size.x - c.center.x), -(size.x - c.center.x) * (1 + c.altitude)},
              {-c.north * c.focal - c.out * c.center.y, -c.center.y * (1 + c.altitude)},
              {c.north * c.focal - c.out * (size.y - c.center.y),
               -(size.y - c.center.y) * (1 + c.altitude)}} {}
    bool intersects(const Cap& cap) const {
        for (auto& p : planes)
            if (glm::dot(cap.axis, p.axis) + cap.chord * p.scale < p.offset)
                return false;
        return true;
    }
};
} // namespace
void WorldTiles::invalidateSelection(const Planet& p, int id) {
    if (id < 0 || id >= Planet::size)
        return;
    if (layer != 1) {
        valid.reset(id / Planet::w / side * columns + (id % Planet::w) / side);
        return;
    }
    auto bit = 1ULL << (p.cells[id].region & 63);
    for (int i = 0; i < count; ++i)
        if (membership[i] & bit)
            valid.reset(i);
}
std::span<const MapRect> WorldTiles::update(const Planet& p, int mode, int focus, const Camera& cam,
                                            vec2 viewport, std::span<std::uint8_t> rgba, bool changed,
                                            Strategy::SupplyProfile forecast) {
    if (p.cells.size() != Planet::size || rgba.size() != 4 * Planet::size || focus < -1 ||
        focus >= Planet::size)
        throw std::invalid_argument("Invalid world texture input");
    patches.clear();
    if (changed || layer != mode || (mode == 5 && forecast != supply))
        valid.reset();
    else if (selected != focus) {
        invalidateSelection(p, selected);
        invalidateSelection(p, focus);
    } else if ((center == cam.center && screen == viewport && altitude == cam.altitude &&
                focal == cam.focal && out == cam.out && east == cam.east && north == cam.north))
        return {};
    if (mode <= 1 && detail.empty())
        detail.resize(Planet::size * 4);
    layer = mode;
    supply = forecast;
    selected = focus;
    center = cam.center;
    screen = viewport;
    altitude = cam.altitude;
    focal = cam.focal;
    out = cam.out;
    east = cam.east;
    north = cam.north;
    static const auto bounds = [] {
        std::array<Cap, count> caps{};
        constexpr float cell = 180.f / Planet::h;
        constexpr float radius = (side * .5f + 2.f) * cell;
        for (int n = 0; n < count; ++n) {
            float lon = ((n % columns) * side + side * .5f) * cell - 180;
            float lat = 90 - ((n / columns) * side + side * .5f) * cell;
            // The spherical distance cannot exceed the length of the straight
            // lat/lon segment measured at its largest latitude circle.
            float scale = std::cos(glm::radians(std::max(0.f, std::abs(lat) - radius)));
            float angular = glm::radians(radius) * std::sqrt(1 + scale * scale);
            caps[n] = {normal(lon, lat), 2.f * std::sin(.5f * angular) + .0001f};
        }
        return caps;
    }();
    Frustum view(cam, viewport);
    visible.clear();
    for (int i = 0; i < count; ++i) {
        if (!view.intersects(bounds[i]))
            continue;
        MapRect rect{(i % columns) * side, (i / columns) * side, side, side};
        visible.push_back(rect);
        if (valid[i])
            continue;
        membership[i] = paintRect(p, layer, rgba, focus, rect,
                                  layer <= 1 ? std::span<uint8_t>(detail) : std::span<uint8_t>{}, supply);
        valid.set(i);
        if (!patches.empty() && patches.back().y == rect.y && patches.back().x + patches.back().w == rect.x)
            patches.back().w += side;
        else
            patches.push_back(rect);
    }
    return patches;
}
} // namespace globe
