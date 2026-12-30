#pragma once
#include "dynasty.hpp"
#include "render/ink.hpp"

namespace globe {
void portrait(Ink&, Box, const Dynasty::Person&, Color accent, bool crown = false);
}
