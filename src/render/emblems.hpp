#pragma once
#include "ink.hpp"

namespace globe {
enum class Emblem {
    Coin,
    People,
    Scales,
    Swords,
    Scroll,
    Crown,
    Fort,
    Leaf,
    Quill,
    Book,
    Anchor,
    Factory,
    Wheat,
    Fish,
    Timber,
    Iron,
    Copper,
    Salt,
    Sun,
    Flag,
    Shield,
    Compass,
    City,
    Hammer
};
void emblem(Ink&, vec2 centre, float diameter, Emblem, Color accent = gold);
} // namespace globe
