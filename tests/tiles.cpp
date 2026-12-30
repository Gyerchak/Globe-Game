#include "world_tiles.hpp"
#include <algorithm>
#include <cassert>
#include <chrono>
#include <iostream>

using namespace globe;
namespace {
int sample(const Camera& camera, vec2 point, const std::vector<uint8_t>& full,
           const std::vector<uint8_t>& cached) {
    auto pick = camera.pick(point);
    if (!pick)
        return 0;
    vec2 ll = coords(*pick);
    float x = (ll.x / 360 + .5f) * Planet::w, y = (.5f - ll.y / 180) * Planet::h;
    // Include all four samples in the linear filter and every candidate
    // of the staggered odd-row nearest-hex shader.
    for (int row = int(y) - 1; row <= int(y) + 1; ++row)
        for (int col = int(x) - 1; col <= int(x) + 1; ++col) {
            int k = 4 * Planet::index(col, row);
            if (!std::equal(full.begin() + k, full.begin() + k + 4, cached.begin() + k)) {
                std::cerr << "Miss at " << ll.x << " " << ll.y << " alt " << camera.altitude << " row " << row
                          << " col " << col << '\n';
                throw std::runtime_error("Tile omitted a visible sample");
            }
        }
    return 1;
}
} // namespace
int main() {
    using namespace std::chrono;
    for (int id = 0; id < Planet::size; ++id) {
        auto ll = cellDegrees(id);
        assert(glm::distance(cellNormal(id), normal(ll.x, ll.y)) < 1e-6f);
    }
    Planet p(417);
    WorldTiles tiles;
    std::vector<uint8_t> full(Planet::size * 4), pixels(full.size(), 131), device(full.size(), 227);
    Camera c;
    int seen = 0, frames = 0;
    auto frame = [&](int layer, int selected, bool invalidate, vec2 view) {
        c.frame(view * .5f, view.y);
        auto dirty = tiles.update(p, layer, selected, c, view, pixels, invalidate);
        int touched = 0;
        for (auto r : dirty) {
            assert(r.w > 0 && r.h > 0 && r.x >= 0 && r.y >= 0 && r.x + r.w <= Planet::w &&
                   r.y + r.h <= Planet::h);
            touched += r.w * r.h;
            for (int y = r.y; y < r.y + r.h; ++y) {
                int first = (y * Planet::w + r.x) * 4;
                std::copy_n(pixels.begin() + first, 4 * r.w, device.begin() + first);
            }
        }
        assert(touched <= Planet::size);
        assert(tiles.update(p, layer, selected, c, view, pixels, false).empty());
        paintWorld(p, layer, full, selected);
        for (float y = .5f; y < view.y; y += 11)
            for (float x = .5f; x < view.x; x += 13)
                seen += sample(c, {x, y}, full, device);
        ++frames;
        return touched;
    };
    constexpr vec2 screen{1440, 900};
    int capital = p.countries[0].capital;
    int start = frame(1, capital, true, screen);
    assert(start > 0 && start < Planet::size);
    c.altitude = .04f;
    int near = frame(1, capital, true, screen);
    assert(near > 0 && near < Planet::size / 6);
    int change = frame(1, Planet::index(280, 105), false, screen);
    assert(change < near);
    int i = 0;
    for (float a : {28.f, 11.f, 2.4f, 1.5f, .69f, .22f, .01f, .0014f})
        for (float lat : {-89.99f, -58.f, 0.f, 64.f, 89.99f})
            for (float lon : {179.997f, -179.998f, 0.f}) {
                c.altitude = a;
                c.lon = lon;
                c.lat = lat;
                c.roll = .419f * i;
                c.pan = {.42f * std::sin(.1f * i), .43f * std::cos(.55f * i)};
                auto viewport = i % 2 ? screen : vec2(970, 1280);
                if (i % 12 == 0)
                    p.advance(Planet::month);
                frame((i / 12) % 5, Planet::index(i * 103, i * 17 % 256), i % 12 == 0, viewport);
                i++;
            }
    // A replacement world, same viewpoint. Off-screen pixels must be
    // repainted on the first frame that needs them.
    p = Planet(8);
    frame(1, capital, true, screen);
    c.altitude = 2.57f;
    c.lon = 55;
    c.lat = 17;
    frame(1, capital, false, screen);
    bool rejected = false;
    try {
        paintRect(p, 0, pixels, -1, {0, -1, Planet::w, 1});
    } catch (const std::invalid_argument&) {
        rejected = true;
    }
    assert(rejected);
    std::cout << frames << " frames, " << seen << " visible rays; full map " << Planet::size << ", orbit "
              << start << ", near " << near << ", selection " << change << " cells\n";
}
