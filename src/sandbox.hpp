#pragma once
#include "planet.hpp"
#include <filesystem>
#include <memory>
#include <array>

namespace globe {
struct Sandbox {
    struct Move {
        uint64_t time;
        int id;
        Planet::Action action;
    };
    bool earth;
    Planet planet;
    int selected = -1, layer = 1, rate = 9;
    bool dirty = true, changed = true;
    std::vector<uint8_t> pixels;
    std::vector<Move> moves;
    std::vector<int> towns;
    static constexpr uint64_t limit = Planet::year * 100ULL;
    Sandbox(bool earth, uint32_t seed, int level, int age = 50, int core = 50, int radius = 50);
    double milliseconds = 0;
    std::array<int, 3> progress{};
    void measure();
    bool save(const std::filesystem::path&) const;
    static std::unique_ptr<Sandbox> restore(const std::filesystem::path&);
    std::string apply(Planet::Action action);
    void update(float seconds);
    void select(int cell);
};
} // namespace globe
