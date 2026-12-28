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
    static constexpr int reliefW = 4320, reliefH = 2160;
    std::vector<uint16_t> relief;
    int elevation(vec2 ll) const {
        int x = int((ll.x / 360 + .5f) * reliefW) % reliefW;
        int y = std::clamp(int((.5f - ll.y / 180) * reliefH), 0, reliefH - 1);
        return int(relief[y * reliefW + x]) - 32768;
    }
    static constexpr int atlasW = 8192, atlasH = 4096;
    static constexpr char path[] = ".data/earth.map";
    static constexpr char version[] = "GlobeMap02";
    static constexpr size_t length = sizeof(version) + w * h * sizeof(Cell) + Hex::stride * Hex::rows +
                                     reliefW * reliefH * 2 + atlasW * atlasH * 4;
    Geography() : cells(w * h), land(Hex::stride * Hex::rows), relief(reliefW * reliefH) {}
    explicit Geography(const Game& game);
    Cell at(vec2 lonlat) const;
};
static_assert(sizeof(Geography::Cell) == 4);
} // namespace globe
