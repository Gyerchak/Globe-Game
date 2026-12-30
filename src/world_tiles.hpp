#pragma once
#include "map.hpp"
#include "world_map.hpp"
#include <bitset>
#include <array>

namespace globe {
// Table-driven positions for labels, roads, drainage and troops.
vec2 cellDegrees(int id);
vec3 cellNormal(int id);
// One cache for the displayed world, never serialized or duplicated on the server.
class WorldTiles {
    static constexpr int side = 16, columns = Planet::w / side, rows = Planet::h / side,
                         count = columns * rows;
    static_assert(Planet::w % side == 0 && Planet::h % side == 0);
    std::bitset<count> valid;
    std::array<std::uint64_t, count> membership{};
    std::vector<MapRect> patches, visible;
    std::vector<uint8_t> detail;
    int layer = -1, selected = -1;
    Strategy::SupplyProfile supply;
    vec2 center{}, screen{};
    vec3 out{}, north{}, east{};
    float altitude = 0, focal = 0;
    void invalidateSelection(const Planet&, int id);

  public:
    // Repaint only missing sections and return non-overlapping upload rectangles.
    std::span<const MapRect> update(const Planet&, int mode, int focus, const Camera&, vec2 viewport,
                                    std::span<std::uint8_t> rgba, bool changed,
                                    Strategy::SupplyProfile forecast = {});
    std::span<const uint8_t> features() const {
        return layer <= 1 ? std::span<const uint8_t>(detail) : std::span<const uint8_t>{};
    }
    std::span<const MapRect> visibleBlocks() const { return visible; }
    static constexpr int total = count;
    int resident() const { return int(valid.count()); }
};
} // namespace globe
