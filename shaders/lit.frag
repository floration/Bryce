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
layout(set = 0, binding = 4) uniform sampler2D atlas;

vec3 tileTex(float tile, vec2 uv) {
    float t = floor(tile + 0.5);
    vec2 cell = vec2(mod(t, 16.0), floor(t / 16.0));
    vec2 f = clamp(fract(uv), 0.001, 0.999);
    vec4 c = texture(atlas, (cell + f) / 16.0);
    if (c.a < 0.5) discard;  // cut-out plants
    return c.rgb * 2.0;
}
layout(location = 0) out vec4 o;

void main() {
    vec3 base = wc;
    float gloss = mat.x, refl = mat.y, emis = mat.z;
    int type = int(mat.w + 0.5);
    vec3 N = type == 2 ? vec3(0.0, 1.0, 0.0) : normalize(wn);  // terrain's normal slot carries its light levels
    vec3 V = normalize(u.cam.xyz - wp);
    vec3 L = u.sun.xyz;
    float a = alpha;
    // Terrain faces carry how much open sky they see (0 deep in caves) in the fraction of their tile id.
    float skyVis = (type == 2 && tuv.z > 0.5) ? clamp((fract(tuv.z) - 0.05) / 0.4, 0.0, 1.0) : 1.0;

    if (type == 2 && tuv.z > 0.5) {
        // Block terrain: 8x8 pixel textures.
        base *= tileTex(tuv.z - 1.0, tuv.xy) * 0.85;
    } else if (type >= 10) {
        // Textured block cubes. 10..39: UVs from world position (grid-aligned blocks, slabs, stairs, trees);
        // 40+: UVs from the unit cube (held items, drops). Chests pick front/top tiles from the object normal.
        bool objUV = type >= 100;
        int tl = objUV ? type - 100 : type - 10;
        if (objUV && ((tl >= 23 && tl <= 31) || tl == 42) && dot(N, V) < 0.0) N = -N;  // two-sided plant sprites
        vec3 an = objUV ? abs(lnrm) : abs(N);
        vec3 q = objUV ? tuv * 0.5 + 0.5 : wp * 0.5;
        vec2 uv = an.x > 0.5 ? q.zy : (an.y > 0.5 ? q.xz : q.xy);
        uv.y = -uv.y;  // tile row 0 is the top
        float tile = float(tl);
        if ((tl == 9 || tl == 16 || tl == 83 || tl == 84) && abs(lnrm.y) > 0.5) tile = 10.0;  // log rings
        if (tl == 13) { if (abs(lnrm.y) > 0.5) tile = 15.0; else if (lnrm.z > 0.5) tile = 14.0; }
        if (tl == 32) { if (abs(lnrm.y) > 0.5) tile = 34.0; else if (lnrm.z > 0.5) tile = 33.0; }  // furnace
        if (tl == 63) { if (abs(lnrm.y) > 0.5) tile = 65.0; else if (lnrm.z > 0.5) tile = 64.0; }  // quarry
        if (tl >= 43 && tl <= 52 && (tl - 43) % 3 == 0) { if (lnrm.y > 0.5) tile = float(tl + 2); else if (lnrm.z > 0.5) tile = float(tl + 1); }  // machines
        base *= tileTex(tile, uv);
    } else if (type == 2) {
        // Terrain: layered noise breakup and soft strata on steep faces (Bryce-style procedural texture).
        float n = vnoise(wp.xz * 0.35) * 0.45 + vnoise(wp.xz * 1.9) * 0.25 + vnoise(wp.xz * 0.04) * 0.3;
        base *= (0.78 + 0.42 * n) * 0.82;
        float steep = clamp(1.0 - N.y, 0.0, 1.0);
        float strata = sin(wp.y * 0.6 + vnoise(wp.xz * 0.05) * 6.0) * 0.5 + 0.5;
        base *= 1.0 - steep * 0.12 * strata;
        if (dot(N, V) < -0.2) N = -N;
    }
    if (type == 1) {
        float t = u.params.x;
        vec2 q = wp.xz;
        vec3 wn2 = vec3(0.0, 1.0, 0.0);
        wn2.x += (sin(q.x * 0.21 + t * 1.3) + 0.5 * sin(q.x * 0.53 + q.y * 0.31 + t * 2.1) + 0.3 * sin(q.y * 1.7 - t * 3.0)) * 0.05;
        wn2.z += (sin(q.y * 0.19 - t * 1.1) + 0.5 * sin(q.y * 0.61 - q.x * 0.27 + t * 1.7) + 0.3 * sin(q.x * 1.9 + t * 2.6)) * 0.05;
        N = normalize(wn2);
        if (u.cam.y < wp.y) N = -N;
    }

    // Classic block lighting: every face carries a sky level and a block level (0..1 = 0..15). Daylight scales
    // the sky part (one uniform), the brighter of the two picks the brightness on the old 0.8^n curve.
    // Terrain gets its levels baked per face (and its face shade in the vertex colour); objects get the levels
    // of the cell they're in (packed in mat.y) and a fixed shade per facing.
    float day = u.lightInfo.z;
    float sky, blk, shadeF = 1.0;
    if (type == 2) { sky = wn.x; blk = wn.y; }
    else {
        float pk = floor(mat.y + 0.5);
        sky = floor(pk / 16.0) / 15.0; blk = mod(pk, 16.0) / 15.0;
        vec3 n = normalize(wn);
        shadeF = n.y > 0.0 ? mix(0.7, 1.0, n.y) : mix(0.7, 0.5, -n.y);
        if (abs(n.y) < 0.5) shadeF = mix(0.8, 0.6, abs(n.x) / max(abs(n.x) + abs(n.z), 1e-3));
    }
    float sl = sky * 15.0 * day, bl = blk * 15.0;
    float bright = 0.035 + 0.965 * pow(0.8, 15.0 - max(sl, bl));
    vec3 tint = bl > sl ? vec3(1.0, 0.85, 0.66) : mix(vec3(0.62, 0.7, 0.95), vec3(1.0), clamp(day * 1.5 - 0.2, 0.0, 1.0));
    vec3 col = base * bright * tint * shadeF * 1.2;  // 1.2: full light, matched to the old sun + sky brightness
    if (type == 1) {  // water: a little sky reflection on top
        float fres = pow(1.0 - max(dot(N, V), 0.0), 5.0);
        vec3 env = skyColor(reflect(-V, N), false);
        float fr = 0.04 + 0.96 * fres;
        col = mix(col, env * max(day, 0.15), clamp(fr + 0.2, 0.0, 1.0));
        a = mix(0.55, 0.97, clamp(fr * 2.0 + 0.2, 0.0, 1.0));
    }
    col += base * emis * 2.2;
    col = applyFog(col, wp);
    o = vec4(tonemap(col), a);
}
