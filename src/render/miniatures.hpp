#pragma once
#include "ink.hpp"
#include "../planet.hpp"

namespace globe {
// Town bounds relative to ground are (-.50, -.94) to (.50, .06) times size.
// Unit bounds are a square of side size around centre. Era and model follow Strategy.
void townMiniature(Ink&, vec2 ground, float size, int era, const Planet::Cell&, Color faction, bool capital);
void unitMiniature(Ink&, vec2 centre, float size, int era, int model, Color faction);
} // namespace globe
