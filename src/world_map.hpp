#pragma once
#include "planet.hpp"
#include "strategy.hpp"

namespace globe {
// Same RRGGBBAA convention as the interface. Negative owners are unclaimed.
constexpr std::uint32_t countryTint(int owner) {
    constexpr std::uint32_t tints[]{0x55dfc8ff, 0xff8063ff, 0xf5c15bff, 0xc395fcff, 0xeb769cff, 0x76b7ffff,
                                    0xa6d878ff, 0xefa277ff, 0x79d2efff, 0xf3db88ff, 0x9d9cf5ff, 0xd98972ff,
                                    0xa2cae4ff, 0xddaabfff, 0xbfab78ff, 0xcd9762ff, 0xa7cca3ff, 0xc3bbecff,
                                    0x79c6abff, 0xecaa9cff, 0x9caaddff, 0xfbc56fff, 0xc1db7aff, 0xd990cfff};
    return owner < 0 ? 0xe0d5afff : tints[owner % 24];
}

// Call when the displayed data, layer, or selected cell changes. Row zero faces north.
// Layers: 0 terrain, 1 countries, 2 weather, 3 resources, 4 population and knowledge, 5 march supply.
// Pass -1 for no selection. The destination needs at least four bytes per cell.
struct MapRect {
    int x, y, w, h;
};
// The returned mask lists region IDs modulo 64. Collisions can only cause an extra repaint.
std::uint64_t paintRect(const Planet&, int layer, std::span<std::uint8_t> rgba, int selected, MapRect,
                        std::span<std::uint8_t> features = {}, Strategy::SupplyProfile supply = {});
void paintWorld(const Planet&, int layer, std::span<std::uint8_t> rgba, int selected);
} // namespace globe
