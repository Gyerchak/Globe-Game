#pragma once
#include "planet.hpp"
#include "strategy.hpp"
#include "dynasty.hpp"
#include "society.hpp"
#include "provinces.hpp"
#include "dispatch.hpp"
#include "academy.hpp"
#include "treasury.hpp"
#include <filesystem>
#include <memory>
#include <array>
#include <map>

namespace globe {
struct Sandbox {
    struct Move {
        uint64_t time;
        int id;
        int action;
    };
    bool earth;
    std::vector<uint8_t> original;
    Planet planet;
    Strategy strategy;
    Dynasty dynasty;
    Society society;
    Provinces provinces;
    // v1/v2 use year one and their original 100-year horizon.
    int opening = 0, crown = 0, netGold = 0;
    int year() const { return opening ? opening + int(planet.ticks / Planet::year) : planet.date().year; }
    bool grand() const { return opening != 0; }
    bool canChoose() const { return grand() && planet.ticks == 0 && moves.empty(); }
    void choose(int country);
    bool canEditBorders() const { return canChoose() && planet.speed == 15; }
    int changedProvinces() const { return int(founding.size()); }
    std::string paintProvince(int cellId, int owner);
    std::string setCenter(int cellId);
    enum class Office : int {
        Society = 40,
        Court = 60,
        Province = 80,
        Decision = 100,
        Academy = 120,
        Treasury = 140
    };
    std::string decree(Office office, int index);
    Dispatch petition;
    Academy academy;
    Treasury treasury;
    std::string dispatch;
    struct Record {
        int year, month;
        std::string text;
        bool operator==(const Record&) const = default;
    };
    std::vector<Record> chronicle;
    void record(std::string text);
    void council();
    void monthly();
    void step(uint64_t ticks);
    std::string command(Strategy::Command order);
    std::string issue(int code, int id);
    int selected = -1, layer = 1, rate = 9;
    bool dirty = true, changed = true;
    std::vector<uint8_t> pixels;
    std::vector<Move> moves;
    std::vector<int> towns;
    uint64_t limit = Planet::year * 100ULL;
    static constexpr int endYear = 2036;
    Sandbox(bool earth, uint32_t seed, int level, int age = 50, int core = 50, int radius = 50,
            std::vector<uint8_t> terrain = {}, int openingYear = 0);
    double milliseconds = 0;
    struct Stats {
        int towns{}, markets{}, schools{}, regions{};
        int64_t education{};
        std::array<int, 5> merit{};
        int score = 0, rank = 0;
        bool operator==(const Stats&) const = default;
    };
    std::vector<Stats> stats;
    std::array<int, 3> progress{};
    void measure();
    bool save(const std::filesystem::path&) const;
    static std::unique_ptr<Sandbox> restore(const std::filesystem::path&);
    std::string apply(Planet::Action action);
    void update(double seconds);
    void select(int cell);

  private:
    // Only the founding changes survive later capital moves and conquests.
    // Owners are stored by emblem because choosing a crown swaps country slots.
    struct Boundary {
        int center, emblem;
        bool operator==(const Boundary&) const = default;
    };
    struct Revision {
        Boundary original, current;
    };
    std::map<int, Revision> founding;
    std::string redraw(std::span<const Boundary> edits, bool restoring);
};
} // namespace globe
