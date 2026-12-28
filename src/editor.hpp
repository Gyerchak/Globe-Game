#pragma once
#include "planet.hpp"
#include <deque>
#include <filesystem>

namespace globe {
struct Editor {
    enum class Brush { Raise, Lower, Sea, Land, Hills, Blend };
    explicit Editor(const Planet&);
    explicit Editor(int level = 126);
    std::vector<std::uint8_t> heights;
    int seaLevel, radius = 5, strength = 16;
    Brush brush = Brush::Land;

    // A standalone stamp is one undo step. Surround a drag with begin/end.
    void begin();
    bool paint(int cell);
    void end();
    bool clear();
    bool canUndo() const { return !past.empty(); }
    bool canRedo() const { return !future.empty(); }
    bool undo();
    bool redo();

    // Binary PGM, one north-first 512 x 256 image. External maps without
    // the optional Globe comment retain the current sea level.
    bool save(const std::filesystem::path&) const;
    bool load(const std::filesystem::path&);
    void preview(std::span<std::uint8_t> rgba, int hovered = -1) const;

  private:
    struct State {
        std::vector<std::uint8_t> heights;
        int seaLevel;
    };
    std::deque<State> past, future;
    int previous = -1;
    bool drawing = false, recorded = false;
    bool stamp(int cell);
    void remember();
    bool transfer(std::deque<State>& from, std::deque<State>& to);
};
} // namespace globe
