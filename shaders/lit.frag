#version 450
#define FRAG_SHADER 1
#include "common.glsl"
layout(location = 0) in vec3 wp;
layout(location = 1) in vec3 wn;
layout(location = 2) in vec3 wc;
layout(location = 3) in vec4 mat;
layout(location = 4) in float alpha;
layout(location = 5) in vec3 tuv;
layout(location = 6) in vec3 lnrm;
layout(set = 0, binding = 4) uniform sampler2DArray atlas;
layout(location = 0) out vec4 o;
// 0 for solid terrain: no discard anywhere in the shader, so the GPU can reject hidden pixels before shading them.
layout(constant_id = 0) const int CUTOUT = 1;

// One 16x16 texture per array layer, each with its own mip chain; uv repeats every block (merged faces span
// several), and distant faces read the smaller mips instead of shimmering.
vec4 tileTex(float tile, vec2 uv) {
    return texture(atlas, vec3(uv, floor(tile + 0.5)));
}

// The atlas is an sRGB image (full colours on the GPU), so samples come back linear; the swapchain encodes to sRGB.

// Material types (mat.w):
//   0  plain coloured object         1  water surface
//   2  terrain (chunk mesh): tuv.xy = uv in blocks, tuv.z = tile + 1, the normal slot = {sky, block} light 0..1;
//      distant terrain (lod.vert) sets mat.x to its column size, for a speckle per column
//   100 + tile: a textured cube (stations, drops, held blocks), uv from the unit cube; mat.x = top tile + 1 (0: same)
// Light for everything but terrain: mat.y = sky * 16 + block, of the cell the object is in.
// Moving lights (a held torch, glowing things on the ground): u.lightPos[i] xyz where, w its light level; they light
// the way block light does, level falling 1 a block, but smoothly and per pixel. n: the surface normal (0: any side).
float movingLight(vec3 p, vec3 n, out vec3 tint) {
    float best = 0.0;
    tint = vec3(1.0, 0.85, 0.66);
    int cnt = int(u.lightInfo.x + 0.5);
    for (int i = 0; i < cnt; i++) {
        vec3 L = u.lightPos[i].xyz - p;
        float d = length(L);
        float lvl = u.lightPos[i].w - d;
        if (lvl <= 0.0) continue;
        float facing = dot(n, n) > 0.5 ? 0.55 + 0.45 * max(dot(n, L / max(d, 1e-3)), 0.0) : 1.0;  // (faces turned away get less)
        lvl -= (1.0 - facing) * 4.0;
        if (lvl > best) { best = lvl; tint = u.lightCol[i].rgb; }
    }
    return best;
}
float lightCurve(float level) { return 0.02 + 0.98 * pow(pow(0.8, 15.0 - level), 1.6); }

void main() {
    int type = int(mat.w + 0.5);
    if (type == 3) {  // distant terrain: plain colour, lit per vertex (lod.vert)
        o = vec4(tonemap(applyFog(wc, wp)), 1.0);
        return;
    }
    if (type == 2) {  // terrain: light already worked out per vertex (terrain.vert)
        vec4 t = tileTex(tuv.z - 1.0, tuv.xy);
        if (CUTOUT != 0 && t.a < 0.5) discard;  // cut-out plants
        vec3 lc = wc;
        if (mat.x > 0.5) {  // distant terrain: a little variety column to column (three steps), like block speckle
            // (the column's whole-number index: the wrapped origin keeps the sum exact far from the world's centre)
            vec2 cw = floor((wp.xz + u.org.zw) / mat.x) + (u.org.xy - u.org.zw) / mat.x;
            uvec2 ci = uvec2(ivec2(cw));
            uint h = ci.x * 73856093u ^ ci.y * 19349663u;
            h ^= h >> 13; h *= 0x5bd1e995u; h ^= h >> 15;
            lc *= 0.94 + 0.05 * float(h % 3u);
        }
        if (u.lightInfo.x > 0.5) {
            vec3 mt;
            float ml = movingLight(wp, wn, mt);
            if (ml > 0.0) lc = max(lc, mt * (BLOCK_GAIN * lightCurve(ml) * lnrm.x));
        }
        o = vec4(tonemap(applyFog(lc * t.rgb, wp)), 1.0);
        return;
    }
    vec3 base = pow(max(wc, vec3(0.0)), vec3(2.2));  // colours and face shades are authored in display (sRGB) terms
    float a = alpha, sky, blk, shade = 1.0;
    {
        float pk = floor(mat.y + 0.5);
        sky = floor(pk / 16.0) / 15.0; blk = mod(pk, 16.0) / 15.0;
        vec3 n = normalize(wn);
        shade = n.y > 0.5 ? 1.0 : n.y < -0.5 ? 0.5 : mix(0.8, 0.6, abs(n.x) / max(abs(n.x) + abs(n.z), 1e-3));
        if (type >= 100) {
            vec3 an = abs(lnrm);
            vec3 q = tuv * 0.5 + 0.5;
            vec2 uv = an.x > 0.5 ? vec2(q.z, 1.0 - q.y) : an.y > 0.5 ? q.xz : vec2(q.x, 1.0 - q.y);
            float tile = float(type - 100);
            if (an.y > 0.5 && mat.x > 0.5) tile = mat.x - 1.0;
            vec4 t = tileTex(tile, clamp(uv, 0.001, 0.999));
            if (CUTOUT != 0 && t.a < 0.5) discard;
            base *= t.rgb;
        }
    }
    // Classic block light: the brighter of sky (scaled by daylight) and block light, on a 0.8^n curve.
    float day = u.lightInfo.z;
    float sl = sky * 15.0 * day, bl = blk * 15.0;
    vec3 btint = vec3(1.0, 0.85, 0.66);
    if (u.lightInfo.x > 0.5) {  // a held torch lights mobs and things too
        vec3 mt;
        float ml = movingLight(wp, vec3(0.0), mt);
        if (ml > bl) { bl = ml; btint = mt; }
    }
    // the classic curve, in display terms; block light twice as bright (BLOCK_GAIN)
    float bs = 0.02 + 0.98 * pow(pow(0.8, 15.0 - max(sl, u.lightInfo.w * 15.0)), 1.6);
    float bb = bl > 0.0 ? BLOCK_GAIN * pow(pow(0.8, 15.0 - bl), 1.6) : 0.0;
    float bright = max(bs, bb);
    vec3 tint = bb > bs ? btint : mix(vec3(0.62, 0.7, 0.95), vec3(1.0), clamp(day * 1.5 - 0.2, 0.0, 1.0));
    vec3 col = base * bright * tint * shade * 1.2;
    if (type == 1) {  // water: tinted, with a little sky reflection
        vec3 V = normalize(u.cam.xyz - wp);
        float t = u.params.x;
        vec2 wq = wp.xz + u.org.zw;  // (small detail: the origin wrapped, so floats stay fine-grained)
        vec3 N = normalize(vec3(sin(wq.x * 0.9 + t * 1.3) * 0.04, 1.0, sin(wq.y * 0.8 - t * 1.1) * 0.04));
        if (u.cam.y < wp.y) N = -N;
        float fres = pow(1.0 - max(dot(N, V), 0.0), 5.0);
        vec3 env = skyColor(reflect(-V, N), false);
        // murky liquids (muddy, mud pools, hot springs: browner than blue) reflect little and hide their bed; the blue sky
        // over brown water read as a lilac ground from above
        float clear = clamp((base.b - base.r) * 6.0 + 0.5, 0.0, 1.0);
        col = mix(col, env * max(day, 0.15), clamp(0.02 + 0.7 * fres, 0.0, 0.85) * mix(0.25, 1.0, clear));  // mostly its own colour; reflection at grazing angles
        a = mix(mix(0.88, 0.6, clear), 0.95, clamp(fres * 2.0 + 0.2, 0.0, 1.0));
    }
    col += base * mat.z * 2.2;  // glow (kiln fire)
    col = applyFog(col, wp);
    o = vec4(tonemap(col), a);
}
