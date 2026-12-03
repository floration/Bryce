#pragma once
#include <cstdint>
// One inventory cell: an item id (-1 empty), how many, and (tools) how many uses it has had.
struct Slot { int16_t item = -1; int16_t count = 0; uint16_t wear = 0; };
