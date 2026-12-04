#version 450
#include "common.glsl"
// where this chunk or tile sits relative to the render origin (its vertices are local to it)
layout(push_constant) uniform Place { vec4 off; } place;
// Terrain: 20-byte vertices (see TVertex in vkr.h). Light is constant over a merged face, so it is worked out
// here per vertex and the fragment shader only samples the texture.
layout(location = 0) in vec3 pos;
layout(location = 1) in uint pk;
layout(location = 2) in uint tl;
layout(location = 0) out vec3 wp;
layout(location = 1) out vec3 wn;
layout(location = 2) out vec3 wc;
layout(location = 3) out vec4 mat;
layout(location = 4) out float alpha;
layout(location = 5) out vec3 tuv;
layout(location = 6) out vec3 lnrm;
void main() {
    float uu = float(pk & 511u) / 16.0, vv = float((pk >> 9) & 1023u) / 16.0, tile = float(tl & 4095u);
    float sky = float((pk >> 19) & 15u), blk = float((pk >> 23) & 15u);
    // Smooth lighting and ambient occlusion (mesh.cpp vxPatch): each corner carries the light averaged over the
    // open cells around it (quarter levels) and how many solid blocks crowd it.
    float aoF = 1.0;
    if ((tl & 4096u) != 0u) {
        sky = float((tl >> 15) & 63u) * 0.25;
        blk = float((tl >> 21) & 63u) * 0.25;
        uint ao = (tl >> 13) & 3u;
        aoF = ao == 0u ? 0.5 : ao == 1u ? 0.67 : ao == 2u ? 0.84 : 1.0;
    }
    uint si = (pk >> 27) & 7u;
    // si: the face direction 0 +x, 1 -x, 2 +y, 3 -y, 4 +z, 5 -z; 6 sprites and flat cover
    float shade = si <= 1u ? 0.6 : si == 2u ? 1.0 : si == 3u ? 0.5 : si <= 5u ? 0.8 : 0.85;
    vec3 n = si == 0u ? vec3(1, 0, 0) : si == 1u ? vec3(-1, 0, 0) : si == 2u ? vec3(0, 1, 0) : si == 3u ? vec3(0, -1, 0) :
             si == 4u ? vec3(0, 0, 1) : si == 5u ? vec3(0, 0, -1) : vec3(0, 1, 0);
    // Classic block light: the brighter of sky (scaled by daylight) and block light, on a 0.8^n curve.
    float day = u.lightInfo.z;
    float sl = sky * day, bl = blk;
    // Block light (torches, lamps, lava...) counts twice as bright as the same sky level (BLOCK_GAIN, common.glsl).
    float bs = 0.02 + 0.98 * pow(pow(0.8, 15.0 - max(sl, u.lightInfo.w * 15.0)), 1.6);
    float bb = bl > 0.0 ? BLOCK_GAIN * pow(pow(0.8, 15.0 - bl), 1.6) : 0.0;
    float bright = max(bs, bb);
    vec3 tint = bb > bs ? vec3(1.0, 0.85, 0.66) : mix(vec3(0.62, 0.7, 0.95), vec3(1.0), clamp(day * 1.5 - 0.2, 0.0, 1.0));
    float faceMul = pow(shade, 1.5) * 1.2 * aoF;  // softer face shade than full display terms
    wc = tint * (bright * faceMul) * sunShade(n, sky / 15.0);
    wp = pos + place.off.xyz;
    wn = si <= 5u ? n : vec3(0.0);  // (for the moving lights in lit.frag; 0: sprites, lit from any side)
    tuv = vec3(uu, vv, tile + 1.0);
    lnrm = vec3(faceMul, 0.0, 0.0);
    mat = vec4(0.0, 0.0, 0.0, 2.0);
    alpha = 1.0;
    gl_Position = u.vp * vec4(pos + place.off.xyz, 1.0);
}
