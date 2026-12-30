#include "world_tiles.hpp"
#include <algorithm>
#include <cassert>
#include <chrono>
#include <iostream>

using namespace globe;
namespace {
constexpr MapRect whole{0, 0, Planet::w, Planet::h};

// Odd rows move one half-column east. Work in doubled x coordinates so
// the six direction vectors stay the same on odd and even rows.
int adjacent(int id, int edge) {
    constexpr int dx[]{-2, 2, -1, 1, -1, 1}, dy[]{0, 0, -1, -1, 1, 1};
    int row = id / Planet::w, y = row + dy[edge];
    if (y < 0 || y >= Planet::h)
        return -1;
    int x2 = 2 * (id % Planet::w) + (row & 1) + dx[edge];
    return Planet::index((x2 - (y & 1)) / 2, y);
}

void verifyFeatures(const Planet& p, int selected) {
    std::vector<uint8_t> color(4 * Planet::size), detail(color.size()), plain(color.size());
    paintRect(p, 1, color, selected, whole, detail);
    paintWorld(p, 1, plain, -1);
    int focus = p.cells[selected].region;
    assert(focus >= 0);
    assert(!std::equal(color.begin() + 4 * selected, color.begin() + 4 * selected + 3,
                       plain.begin() + 4 * selected));
    int frontiers = 0, coasts = 0, channels = 0;
    for (int id = 0; id < Planet::size; ++id) {
        const auto& c = p.cells[id];
        int k = id * 4, flow = c.river;
        assert((detail[k] >> 6) == ((c.owner >= 0) + 2 * c.farm));
        assert((detail[k + 1] >> 6) == (c.road + 2 * c.settled));
        assert(detail[k + 3] == c.forest);
        assert((color[k + 3] >> 6) == ((c.region == focus) + 2 * c.land()));
        assert(!(plain[k + 3] & 64));
        for (int edge = 0; edge < 6; ++edge) {
            int bit = 1 << edge;
            int other = adjacent(id, edge);
            if (other < 0) {
                assert(!((detail[k] | detail[k + 1] | detail[k + 2] | color[k + 3]) & bit));
                continue;
            }
            const auto& n = p.cells[other];
            bool coast = c.land() != n.land();
            bool frontier = !coast && c.owner != n.owner;
            bool river = (c.river && c.downstream == other) || (n.river && n.downstream == id);
            assert(bool(color[k + 3] & bit) == (c.region != n.region));
            assert(bool(detail[k] & bit) == frontier);
            assert(bool(detail[k + 1] & bit) == coast);
            assert(bool(detail[k + 2] & bit) == river);
            constexpr int opposite[]{1, 0, 5, 4, 3, 2};
            for (int plane = 0; plane < 3; ++plane)
                assert(bool(detail[k + plane] & bit) ==
                       bool(detail[4 * other + plane] & (1 << opposite[edge])));
            if (river)
                flow = std::max<int>(flow, n.river);
            if (frontier)
                frontiers |= bit;
            if (coast)
                coasts |= bit;
            if (river)
                channels |= bit;
        }
        assert((detail[k + 2] >> 6) == std::min(flow / 25, 3));
    }
    assert(frontiers == 63 && coasts == 63 && channels == 63);
    // All thematic layers also highlight the exact selected cell.
    for (int layer : {0, 2, 3, 4}) {
        paintWorld(p, layer, color, selected);
        paintWorld(p, layer, plain, -1);
        int k = 4 * selected;
        assert(!std::equal(color.begin() + k, color.begin() + k + 3, plain.begin() + k));
        std::copy_n(plain.begin() + k, 3, color.begin() + k);
        assert(color == plain);
    }
}

void featureFixtures() {
    Planet p(417);
    verifyFeatures(p, p.countries.front().capital);
    p.cells.assign(Planet::size, {});
    // Isolated islands at both poles and on both parities of the date line.
    // Each inland ring drains into its centre, including wrapped diagonals.
    for (int id : {0, Planet::size - 1, Planet::index(0, 100), Planet::index(Planet::w - 1, 121)}) {
        auto& c = p.cells[id];
        c.biome = Planet::Biome::Woodland;
        c.owner = 0;
        c.region = 7;
        c.forest = 93;
        c.farm = c.road = c.settled = true;
        for (int edge = 0; edge < 6; ++edge) {
            int other = adjacent(id, edge);
            if (other < 0)
                continue;
            auto& n = p.cells[other];
            n.biome = Planet::Biome::Grassland;
            n.owner = 1;
            n.region = 8;
            n.river = 16 * (edge + 1);
            n.downstream = id;
        }
    }
    verifyFeatures(p, 0);
    // Keep an isolated coast on both pole rows as well as land borders.
    p.cells[Planet::index(-1, 0)] = {};
    p.cells[Planet::index(0, Planet::h - 1)] = {};
    verifyFeatures(p, Planet::size - 1);
}

int verifyVisibleRay(const Camera& camera, vec2 point, const std::vector<uint8_t>& full,
                     const std::vector<uint8_t>& cached, const std::bitset<Planet::size>& visible) {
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
            assert(visible.test(k / 4));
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
    featureFixtures();
    for (int id = 0; id < Planet::size; ++id) {
        auto ll = cellDegrees(id);
        assert(glm::distance(cellNormal(id), normal(ll.x, ll.y)) < 1e-6f);
    }
    Planet p(417);
    WorldTiles tiles;
    std::vector<uint8_t> full(Planet::size * 4), pixels(full.size(), 131), device(full.size(), 227);
    std::vector<uint8_t> fullFeatures(full.size()), deviceFeatures(full.size(), 227);
    Camera c;
    int seen = 0, frames = 0;
    auto frame = [&](int layer, int selected, bool invalidate, vec2 view) {
        c.frame(view * .5f, view.y);
        auto dirty = tiles.update(p, layer, selected, c, view, pixels, invalidate);
        auto features = tiles.features();
        assert(features.size() == (layer <= 1 ? full.size() : 0));
        // Goods and terrain symbols use the current view, including blocks
        // retained from earlier frames that need no new texture upload.
        auto visibleCells = [&] {
            std::bitset<Planet::size> cells;
            for (auto block : tiles.visibleBlocks()) {
                assert(block.w == 16 && block.h == 16 && block.x % 16 == 0 && block.y % 16 == 0);
                assert(block.x >= 0 && block.x + block.w <= Planet::w &&
                       block.y >= 0 && block.y + block.h <= Planet::h);
                for (int y = block.y; y < block.y + block.h; ++y)
                    for (int x = block.x; x < block.x + block.w; ++x) {
                        assert(!cells.test(y * Planet::w + x));
                        cells.set(y * Planet::w + x);
                    }
            }
            return cells;
        };
        auto visible = visibleCells();
        int touched = 0;
        for (auto r : dirty) {
            assert(r.w > 0 && r.h > 0 && r.x >= 0 && r.y >= 0 && r.x + r.w <= Planet::w &&
                   r.y + r.h <= Planet::h);
            touched += r.w * r.h;
            for (int y = r.y; y < r.y + r.h; ++y) {
                for (int x = r.x; x < r.x + r.w; ++x)
                    assert(visible.test(y * Planet::w + x));
                int first = (y * Planet::w + r.x) * 4;
                std::copy_n(pixels.begin() + first, 4 * r.w, device.begin() + first);
                if (layer <= 1)
                    std::copy_n(features.begin() + first, 4 * r.w, deviceFeatures.begin() + first);
            }
        }
        assert(touched <= Planet::size);
        assert(tiles.update(p, layer, selected, c, view, pixels, false).empty());
        assert(visible == visibleCells());
        paintRect(p, layer, full, selected, whole,
                  layer <= 1 ? std::span<uint8_t>(fullFeatures) : std::span<uint8_t>{});
        for (float y = .5f; y < view.y; y += 11)
            for (float x = .5f; x < view.x; x += 13) {
                seen += verifyVisibleRay(c, {x, y}, full, device, visible);
                if (layer <= 1)
                    verifyVisibleRay(c, {x, y}, fullFeatures, deviceFeatures, visible);
            }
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
    Strategy::SupplyProfile routable{-1, -1, 2};
    assert(!tiles.update(p, 5, capital, c, screen, pixels, true, routable).empty());
    assert(tiles.update(p, 5, capital, c, screen, pixels, false, routable).empty());
    routable.penalty = 55;
    assert(!tiles.update(p, 5, capital, c, screen, pixels, false, routable).empty());
    assert(tiles.features().empty());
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
