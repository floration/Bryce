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
    vec3 N = normalize(wn);
    vec3 V = normalize(u.cam.xyz - wp);
    vec3 L = u.sun.xyz;
    vec3 base = wc;
    float gloss = mat.x, refl = mat.y, emis = mat.z;
    int type = int(mat.w + 0.5);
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

    // Simple lighting: one shadow-map lookup (the sampler filters it) and an overall dimming under heavy cloud.
    float shadow = shadowAt(wp, N, false) * u.lightInfo.z;
    float ndl = max(dot(N, L), 0.0) * shadow * skyVis;
    // Ambient follows the actual sky: bright blue by day, dim and cool at night.
    float sunLum = dot(u.sunCol.rgb, vec3(0.3, 0.5, 0.2));
    vec3 skyAmb = u.skyTop.rgb * 1.1 + vec3(0.003, 0.004, 0.007);
    vec3 gndAmb = vec3(0.2, 0.17, 0.13) * clamp(sunLum * 0.55, 0.008, 1.0);
    // Underground: terrain dims with its own sky visibility, everything else with the camera's.
    float objSky = type == 2 ? 1.0 : mix(0.08, 1.0, u.lightInfo.y);
    vec3 amb = mix(gndAmb, skyAmb, N.y * 0.5 + 0.5) * mix(0.03, 1.0, skyVis) * objSky;
    vec3 H = normalize(L + V);
    float sp = pow(max(dot(N, H), 0.0), mix(6.0, 400.0, gloss)) * gloss * 1.6;
    vec3 col = base * (amb + ndl * u.sunCol.rgb * 1.1) + sp * u.sunCol.rgb * shadow * step(0.0, ndl);

    float fres = pow(1.0 - max(dot(N, V), 0.0), 5.0);
    if (type == 1) {
        vec3 R = reflect(-V, N);
        vec3 env = skyColor(R, false);
        float fr = 0.04 + 0.96 * fres;
        col = mix(base * (amb + ndl * 0.5), env, clamp(fr + 0.25, 0.0, 1.0)) + sp * u.sunCol.rgb * 2.0;
        a = mix(0.55, 0.97, clamp(fr * 2.0 + 0.2, 0.0, 1.0));
    } else if (refl > 0.0) {
        vec3 R = reflect(-V, N);
        vec3 env = skyColor(R, false);
        if (R.y < 0.0) env = mix(env, vec3(0.25, 0.22, 0.18), clamp(-R.y * 4.0, 0.0, 1.0));
        float fr = refl + (1.0 - refl) * fres * 0.6;
        col = mix(col, env * mix(vec3(1.0), base, 0.65), clamp(fr, 0.0, 1.0)) + sp * u.sunCol.rgb * 0.5;
    }
    // Point lights (campfires, lamps, forges...): soft falloff to zero at their radius.
    int nl = int(u.lightInfo.x);
    for (int i = 0; i < 32; i++) {
        if (i >= nl) break;
        vec3 lv = u.lightPos[i].xyz - wp;
        float dist = length(lv), r = u.lightPos[i].w;
        if (dist >= r) continue;
        vec3 ld = lv / max(dist, 1e-3);
        float f = 1.0 - dist / r;
        float att = f * f / (1.0 + dist * dist * 0.025);  // gentle falloff so torches light a room
        float wrap = type == 2 ? max(dot(N, ld), 0.0) : max(dot(N, ld) * 0.8 + 0.2, 0.0);
        vec3 Hl = normalize(ld + V);
        float spl = pow(max(dot(N, Hl), 0.0), mix(6.0, 300.0, gloss)) * gloss;
        col += u.lightCol[i].rgb * att * (base * wrap + spl * 0.6);
    }
    col += base * emis * 2.2;
    col = applyFog(col, wp);
    o = vec4(tonemap(col), a);
}
