#pragma once
#include "planet.hpp"
#include <array>
#include <string>
namespace globe {
// Keep names stable through succession, annexation and switching countries.
// They are presentation labels. The one-based numbers remain authoritative.
inline std::string placeName(const Planet& p, int cell) {
    auto h = (p.seed ^ ((std::uint32_t(cell) + 1u) * 0x9e3779b9u));
    h ^= h >> 16;
    h *= 0x7feb352du;
    h ^= h >> 15;
    constexpr const char* first[]{"Ar",   "Bell", "Cor", "Dun",  "El",  "Fer", "Gal", "Har",
                                  "Is",   "Jun",  "Kes", "Lor",  "Mir", "Nor", "Or",  "Pel",
                                  "Quin", "Ros",  "Sel", "Tur",  "Ul",  "Val", "Wen", "Yar",
                                  "Zan",  "Al",   "Ber", "Carr", "Dov", "Er",  "Fol", "Len"};
    constexpr const char* middle[]{"a",  "en", "i",  "ou", "ar", "es", "in", "e",
                                   "an", "on", "al", "ia", "el", "u",  "o",  "ir"};
    constexpr const char* last[]{"vale", "mere", "ford",   "holm", "wick", "mouth", "haven",  "fell",
                                 "ton",  "bay",  "gate",   "well", "port", "den",   "crest",  "mar",
                                 "dor",  "len",  "star",   "ria",  "wyn",  "gard",  "mont",   "reth",
                                 "dale", "wood", "bridge", "ren",  "view", "sby",   "brough", "heim"};
    std::string name = first[h % 32];
    if ((h >> 16) % 3 == 0)
        name += middle[h >> 10 & 15];
    name += last[h >> 5 & 31];
    return name;
}
inline int illustration(const Planet& p, int cell, int era) {
    const auto& c = p.cells[cell];
    if (c.settled && c.owner >= 0 && (c.market || p.countries[c.owner].capital == cell)) {
        if (era >= 2)
            return 11;
        if (era == 1)
            return 10;
        return c.resource == Planet::Resource::Fish ? 9 : 8;
    }
    return int(c.biome);
}
} // namespace globe
