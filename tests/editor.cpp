#include "editor.hpp"
#include <algorithm>
#include <fstream>
#include <iostream>
#include <stdexcept>

namespace {
void require(bool ok, const char* text) {
    if (!ok)
        throw std::runtime_error(text);
}
} // namespace

int main(int argc, char** argv) {
    using namespace globe;
    using Brush = Editor::Brush;
    if (argc != 2)
        throw std::invalid_argument("Provide a scratch directory for the map round trip");
    auto path = std::filesystem::path(argv[1]) / "editor-test.pgm";
    Editor e;
    constexpr int row = 128 * Planet::w;
    e.radius = 0;
    require(!e.paint(-1) && !e.paint(Planet::size) && !e.canUndo(), "selection bounds");
    e.begin();
    e.paint(row + 510);
    e.paint(row + 2);
    e.end();
    require(std::count(e.heights.begin(), e.heights.end(), 141) == 5 && e.heights[row] == 141,
            "short wrap across the date line");
    require(e.undo() && !e.canUndo() && e.canRedo(), "one stroke, one undo");
    e.brush = Brush::Lower;
    require(!e.paint(row) && e.canRedo(), "no-op retains redo");
    require(e.redo() && e.undo(), "redo and undo");
    e.brush = Brush::Hills;
    require(e.paint(0) && e.heights[0] == 206 && !e.canRedo(), "branch from undo");
    e.brush = Brush::Blend;
    require(e.paint(0) && e.heights[0] == 69, "smooth pole using only existing neighbors");
    e.brush = Brush::Sea;
    e.paint(0);
    require(e.heights[0] == 91, "sea");
    e.brush = Brush::Raise;
    e.strength = 64;
    for (int i = 0; i < 4; ++i)
        e.paint(0);
    require(e.heights[0] == 255, "raise saturation");
    e.brush = Brush::Lower;
    for (int i = 0; i < 4; ++i)
        e.paint(0);
    require(e.heights[0] == 0, "lower saturation");

    e.brush = Brush::Land;
    e.radius = 8;
    require(e.paint(row) && e.heights[row + 511] > e.seaLevel && e.heights[row + 9] == 0, "wrapped brush");
    require(e.paint(Planet::size - 1) && e.heights[Planet::size - 256] > e.seaLevel && e.heights[0] == 0,
            "polar brush spans longitudes, never wraps latitude");
    e.radius = 48;
    std::vector<std::uint8_t> pixels(4 * Planet::size + 2, 33);
    auto dest = std::span(pixels).subspan(1, 4 * Planet::size);
    for (int i : {0, 511, row, Planet::size - 1}) {
        e.preview(dest, i);
        require(dest[i * 4] == 255 && dest[i * 4 + 3] == 255, "hovered cell");
    }
    require(pixels.front() == 33 && pixels.back() == 33, "pixel bounds");
    bool caught = false;
    try {
        e.preview(dest.subspan(1));
    } catch (const std::invalid_argument&) {
        caught = true;
    }
    require(caught, "short span");
    e.clear();
    e.radius = 0;
    for (int i = 0; i < 50; ++i)
        require(e.paint(i), "paint distinct cells");
    int n = 0;
    while (e.undo())
        ++n;
    require(n == 32, "bounded history");

    Planet original(123);
    Editor map(original);
    map.brush = Brush::Hills;
    map.paint(row);
    require(map.save(path), "save");
    Editor loaded(0);
    require(loaded.load(path) && loaded.heights == map.heights && loaded.seaLevel == map.seaLevel,
            "round trip");
    require(loaded.undo() && loaded.seaLevel == 0 && loaded.redo(), "undoable import");
    Planet custom(123, loaded.seaLevel, loaded.heights);
    Planet replay(123, map.seaLevel, map.heights);
    require(custom.cells == replay.cells && custom.cells != original.cells, "custom planet deterministic");
    auto raw = [&](std::string_view header, int bytes) {
        std::ofstream out(path, std::ios::binary);
        out << header;
        out.write(reinterpret_cast<const char*>(map.heights.data()), bytes);
    };
    for (auto header : {"P5\n511 256\n255\n", "P5\n512 256\n256\n", "P2\n512 256\n255\n",
                        "P5\n# Globe sea-level 300\n512 256\n255\n", "P5\n512 256\n255\nX"}) {
        raw(header, Planet::size);
        require(!loaded.load(path) && loaded.heights == map.heights, "reject malformed file atomically");
    }
    raw("P5\n512 256\n255\n", Planet::size - 1);
    require(!loaded.load(path), "truncated data");
    raw(std::string(4097, 'X'), Planet::size);
    require(!loaded.load(path), "header size limit");
    map.heights[0] = '#';
    map.heights[1] = '\n';
    raw("P5\r\n# external editor\r\n512 256\r\n255\r\n", Planet::size);
    require(loaded.load(path) && loaded.heights == map.heights && loaded.seaLevel == map.seaLevel,
            "external PGM preserves binary bytes");
    std::cout << "Editor tests passed\n";
}
