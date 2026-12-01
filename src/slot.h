#pragma once
#include <cstdint>
// One inventory cell: an item id (-1 empty) and how many.
struct Slot { int16_t item = -1; int16_t count = 0; };
