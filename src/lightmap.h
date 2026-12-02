#pragma once
// Classic block lighting (self-contained: no game types, just a grid of bytes).
//
// Two light values per cell, 0..15:
//   sky   - 15 in open air under the sky. It falls straight down through open cells without losing anything,
//           and spreads sideways (and up/down) into shade and caves, losing 1 per step.
//   block - from light sources (torch 14, lamp 15, lava 15...), losing 1 per step.
// The renderer combines them per face: brightness = curve(max(sky * daylight, block)), so day and night only
// change one uniform, never the meshes.
#include <cstdint>

// Grid is sx * sy * sz cells, index = (y * sz + z) * sx + x (x fastest, then z, then y).
// opaque[i] != 0: the cell blocks light. emit[i]: block-light source level (0 = none).
// The top layer (y = sy - 1) is treated as open sky above unless opaque.
// sky / block receive the result (same size as the grid).
void computeLight(int sx, int sy, int sz, const uint8_t* opaque, const uint8_t* emit, uint8_t* sky, uint8_t* block);
// The same for a slice of a taller world: skyTop[z * sx + x] is the grid y of the highest light-blocking cell in
// that column (anything above it is open sky; -1: sky all the way down, >= sy: none of the slice sees the sky).
void computeLightSeeded(int sx, int sy, int sz, const uint8_t* opaque, const uint8_t* emit, const int* skyTop, uint8_t* sky, uint8_t* block);

// Brightness for a light level 0..15 (the classic 0.8^(15-level) curve with a small floor), 0..1.
float lightBrightness(float level);
