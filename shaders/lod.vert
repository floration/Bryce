#version 450
#include "common.glsl"
// where this chunk or tile sits relative to the render origin (its vertices are local to it)
layout(push_constant) uniform Place { vec4 off; } place;
// Distant terrain (lod.cpp): position plus one packed word: top tile, side tile, a little variety, the face
// (0 top, 1 z wall, 2 x wall) and the level. Textured like block faces, one texture per coarse block, so a
// level's 2x2x2 (4x4x4, ...) blocks read as big blocks of the same material; the mips keep it from shimmering.
layout(location = 0) in vec3 pos;
layout(location = 1) in uint pk;
layout(location = 0) out vec3 wp;
layout(location = 1) out vec3 wn;
layout(location = 2) out vec3 wc;
layout(location = 3) out vec4 mat;
layout(location = 4) out float alpha;
layout(location = 5) out vec3 tuv;
layout(location = 6) out vec3 lnrm;
void main() {
    uint face = (pk >> 18) & 3u, var = (pk >> 16) & 3u;
    float tile = float(face == 0u ? ((pk & 255u) | (((pk >> 24) & 3u) << 8)) : (((pk >> 8) & 255u) | (((pk >> 26) & 3u) << 8)));  // (10-bit tiles: the top bits at 24 and 26)
    float cell = float(2u << ((pk >> 20) & 7u));
    vec2 uv = face == 0u ? pos.xz : face == 1u ? vec2(pos.x, -pos.y) : vec2(pos.z, -pos.y);
    float shade = face == 0u ? 1.0 : face == 1u ? 0.8 : 0.6;
    float sgn = ((pk >> 23) & 1u) != 0u ? -1.0 : 1.0;
    vec3 n = face == 0u ? vec3(0.0, 1.0, 0.0) : face == 1u ? vec3(0.0, 0.0, sgn) : vec3(sgn, 0.0, 0.0);
    float day = u.lightInfo.z;
    float bright = 0.02 + 0.98 * pow(pow(0.8, 15.0 - 15.0 * day), 1.6);
    vec3 tint = mix(vec3(0.62, 0.7, 0.95), vec3(1.0), clamp(day * 1.5 - 0.2, 0.0, 1.0));
    // (3: water, a little deeper; 1: land, whose speckle from column to column is made per pixel in lit.frag by
    // the column under it, so that level tops of one material merge into big quads; 0: ice)
    float v = var == 3u ? 0.7 : var == 1u ? 1.0 : 0.94;
    wc = tint * (bright * pow(shade, 1.5) * 1.2 * v) * sunShade(n, 1.0);  // as terrain.vert lights block faces
    wp = pos + place.off.xyz;
    wn = vec3(0.0, 1.0, 0.0);
    tuv = vec3(uv / cell, tile + 1.0);
    lnrm = vec3(0.0);
    mat = vec4(var == 1u ? cell : 0.0, 0.0, 0.0, 2.0);  // drawn as terrain; x: the column size for the speckle (0 none)
    alpha = 1.0;
    gl_Position = u.vpFar * vec4(pos + place.off.xyz, 1.0);
}
