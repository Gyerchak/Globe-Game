#pragma once
#include "../map.hpp"
#include "../game/game.hpp"
#include <cstdint>
namespace globe {
struct Geography {
    static constexpr int w = 2048, h = 1024;
    struct Cell {
        uint8_t port, sea, land, second;
    };
    std::vector<Cell> cells;
    std::vector<uint8_t> land;
    bool isLand(Hex hex) const { return land[hex.byte()] & hex.bit(); }
    std::vector<vec3> ports;
    static constexpr int atlasW = 8192, atlasH = 4096;
    static constexpr char path[] = ".data/earth.map";
    static constexpr char version[] = "GlobeMap01";
    static constexpr size_t length =
        sizeof(version) + w * h * sizeof(Cell) + Hex::stride * Hex::rows + atlasW * atlasH * 4;
    Geography() : cells(w * h), land(Hex::stride * Hex::rows) {}
    explicit Geography(const Game& game);
    Cell at(vec2 lonlat) const;
};
static_assert(sizeof(Geography::Cell) == 4);
} // namespace globe
