layout(set = 0, binding = 0) uniform FrameU {
    mat4 vp;
    mat4 ivp;
    vec4 cam;      // xyz position, w view distance
    vec4 sun;      // xyz direction to the main light (sun by day, moon by night)
    vec4 sunCol;   // light colour after passing through the atmosphere
    vec4 fogCol;   // average horizon colour
    vec4 skyTop;   // zenith colour (sky ambient)
    vec4 params;   // x time, y fog density, z width, w height
    vec4 sunDir;   // xyz true sun direction, w sun intensity for the sky
    vec4 moon;     // xyz moon direction, w exposure
    vec4 atmo;     // x time of day, y night 0..1, z cloud coverage 0..1, w cloud drift time
    vec4 horizon[16];  // horizon radiance around the compass
    mat4 lightVP;      // shadow map projection
    vec4 shadow;       // x enabled, y half extent, z texel size
    vec4 cloudSun;     // light colour at cloud altitude
    vec4 cloudA[10];    // cover, density, altitude, thickness
    vec4 cloudB[10];    // scale, erosion, warp, softness
    vec4 cloudC[10];    // stretch, wind, light absorption, type
    vec4 skyP[9];      // sky settings
    vec4 lightPos[32]; // point lights: xyz, radius
    vec4 lightCol[32]; // colour * intensity
    vec4 lightInfo;    // x count, y camera sky visibility (0 underground)
    mat4 vpFar;        // projection for the distant terrain
    vec4 org;          // render origin: every position here is relative to it. xy: its world x, z; zw: wrapped to 0..4095
    vec4 access;       // x colour filter (0 off, 1 red-weak, 2 green-weak, 3 blue-weak), y strength
} u;
// World x, z of a position (for patterns that must stay put in the world: clouds).
vec2 worldXZ(vec3 p) { return p.xz + u.org.xy; }

const float PI_ = 3.14159265;
const float CLOUD_BOT = 900.0;
const float CLOUD_TOP = 1900.0;

float hash12(vec2 p) {
    vec3 p3 = fract(vec3(p.xyx) * 0.1031);
    p3 += dot(p3, p3.yzx + 33.33);
    return fract((p3.x + p3.y) * p3.z);
}
float hash13(vec3 p3) {
    p3 = fract(p3 * 0.1031);
    p3 += dot(p3, p3.zyx + 31.32);
    return fract((p3.x + p3.y) * p3.z);
}
vec3 hash33(vec3 p3) {
    p3 = fract(p3 * vec3(0.1031, 0.1030, 0.0973));
    p3 += dot(p3, p3.yxz + 33.33);
    return fract((p3.xxy + p3.yxx) * p3.zyx);
}
float vnoise(vec2 p) {
    vec2 i = floor(p), f = fract(p);
    vec2 w = f * f * (3.0 - 2.0 * f);
    float a = hash12(i), b = hash12(i + vec2(1, 0)), c = hash12(i + vec2(0, 1)), d = hash12(i + vec2(1, 1));
    return mix(mix(a, b, w.x), mix(c, d, w.x), w.y);
}
float vnoise3(vec3 p) {
    vec3 i = floor(p), f = fract(p);
    vec3 w = f * f * (3.0 - 2.0 * f);
    float n000 = hash13(i), n100 = hash13(i + vec3(1, 0, 0)), n010 = hash13(i + vec3(0, 1, 0)), n110 = hash13(i + vec3(1, 1, 0));
    float n001 = hash13(i + vec3(0, 0, 1)), n101 = hash13(i + vec3(1, 0, 1)), n011 = hash13(i + vec3(0, 1, 1)), n111 = hash13(i + vec3(1, 1, 1));
    return mix(mix(mix(n000, n100, w.x), mix(n010, n110, w.x), w.y), mix(mix(n001, n101, w.x), mix(n011, n111, w.x), w.y), w.z);
}
float fbm2(vec2 p) {
    float s = 0.0, a = 0.5;
    for (int i = 0; i < 5; i++) { s += a * vnoise(p); p = p * 2.03 + vec2(17.1, 9.3); a *= 0.5; }
    return s;
}

// ---------------- clouds (shared by the sky and the terrain's cloud shadows) ----------------
float fbm6(vec2 p) { float s = 0.0, a = 0.5; for (int i = 0; i < 6; i++) { s += a * vnoise(p); p = p * 2.07 + vec2(3.1, 1.7); a *= 0.5; } return s; }
float galaxyDust(vec2 uv) { return fbm6(uv); }
float worley2(vec2 p) {
    vec2 i = floor(p), f = fract(p);
    float md = 1.0;
    for (int y = -1; y <= 1; y++)
        for (int x = -1; x <= 1; x++) {
            vec2 g = vec2(x, y);
            vec2 r = g + hash33(vec3(i + g, 3.7)).xy - f;
            md = min(md, dot(r, r));
        }
    return sqrt(md);
}
float worley3(vec3 p) {
    vec3 i = floor(p), f = fract(p);
    float md = 1.0;
    for (int z = -1; z <= 1; z++)
        for (int y = -1; y <= 1; y++)
            for (int x = -1; x <= 1; x++) {
                vec3 g = vec3(x, y, z);
                vec3 r = g + hash33(i + g) - f;
                md = min(md, dot(r, r));
            }
    return sqrt(md);
}
float planetR() { return u.skyP[3].w * 1000.0; }
float altitudeOf(vec3 p) { return length(p - vec3(u.cam.x, -planetR(), u.cam.z)) - planetR(); }

// Nearest of a sparse set of storm cells: returns distance (world units) and the cell's random id.
vec2 stormCell(vec2 xz, float cellSize) {
    vec2 g0 = floor(xz / cellSize);
    float best = 1e9, id = 0.0;
    for (int y = -1; y <= 1; y++)
        for (int x = -1; x <= 1; x++) {
            vec2 g = g0 + vec2(x, y);
            vec3 h = hash33(vec3(g, 91.0));
            vec2 c = (g + 0.2 + h.xy * 0.6) * cellSize;
            float d = length(xz - c);
            if (d < best) { best = d; id = h.z; }
        }
    return vec2(best, id);
}

// Density of one cloud type at a point. Types follow the classic chart:
// 0 stratus, 1 stratocumulus, 2 cumulus, 3 nimbostratus, 4 cumulonimbus,
// 5 altocumulus, 6 altostratus, 7 cirrocumulus, 8 cirrostratus, 9 cirrus.
float layerDensity(vec4 A, vec4 B, vec4 C, vec3 p, bool cheap) {
    float h = (altitudeOf(p) - A.z) / A.w;
    if (h < 0.0 || h > 1.0 || A.x <= 0.0) return 0.0;
    float type = C.w, sc = B.x, soft = B.w, cloudT = u.atmo.w;
    vec2 wind = vec2(cloudT * 9.0, cloudT * 3.5) * C.y;
    vec3 q = vec3(p.x + u.org.x, p.y, p.z + u.org.y) + vec3(wind.x, cloudT * 0.6, wind.y);
    vec2 dir = normalize(vec2(0.8, 0.35));
    vec2 xz = vec2(dot(q.xz, dir), dot(q.xz, vec2(-dir.y, dir.x)) * C.x);
    float d = 0.0;
    if (type < 0.5) {            // stratus: low, smooth, featureless grey sheet
        vec2 s = xz * 0.00008 * sc; s += vec2(vnoise(s * 3.0), 0.0) * B.z * 0.3;
        float cov = smoothstep(1.0 - A.x, 1.0 - A.x + soft, fbm6(s));
        d = cov * smoothstep(0.0, 0.3, h) * smoothstep(1.0, 0.75, h);
        if (!cheap) d *= 1.0 - B.y * vnoise3(q * 0.008 * sc);
    } else if (type < 1.5) {     // stratocumulus: patches of rounded lumps
        vec2 s = xz * 0.0009 * sc; s += vec2(vnoise(s * 0.5), vnoise(s * 0.5 + 5.0)) * B.z;
        float patchy = smoothstep(0.5 - A.x * 0.5, 0.5 - A.x * 0.5 + soft, fbm6(s * 0.18));
        float lumps = 1.0 - worley2(s * 2.2);
        float prof = smoothstep(0.0, 0.25, h) * smoothstep(1.0, 0.4 + lumps * 0.3, h);
        d = clamp(patchy * prof * (0.5 + lumps * 0.7) - 0.2, 0.0, 1.0);
        if (!cheap) d = clamp(d - vnoise3(q * 0.02 * sc) * B.y, 0.0, 1.0);
    } else if (type < 2.5) {     // cumulus: detached puffs with flat bases and cauliflower tops
        vec2 s = xz * 0.00032 * sc; s += vec2(vnoise(s), vnoise(s + 3.0)) * B.z * 0.6;
        float cov = clamp((fbm6(s) - (1.0 - A.x)) * 2.2, 0.0, 1.0);
        float top = 0.35 + 0.65 * cov;
        float prof = smoothstep(0.0, 0.1, h) * smoothstep(top, top * 0.5, h);
        float wor = cheap ? vnoise3(q * 0.0035 * sc) : 1.0 - worley3(q * 0.0026 * sc);
        float base = clamp((cov * prof - (1.0 - (wor * 0.65 + vnoise3(q * 0.004 * sc) * 0.35)) * 0.6) / max(soft, 0.05), 0.0, 1.0);
        if (base > 0.0 && !cheap) {
            float det = vnoise3(q * 0.016 * sc) * 0.6 + (1.0 - worley3(q * 0.011 * sc)) * 0.4;
            base = clamp(base - det * B.y * (1.0 - h * 0.5), 0.0, 1.0);
        }
        d = base;
    } else if (type < 3.5) {     // nimbostratus: thick dark rain layer with a ragged base
        vec2 s = xz * 0.00006 * sc;
        float cov = smoothstep(1.0 - A.x, 1.0 - A.x + soft, fbm6(s + vec2(vnoise(s * 4.0) * B.z, 0.0)));
        float hb = 0.18 * fbm6(xz * 0.0006);
        d = cov * smoothstep(hb, hb + 0.12, h) * smoothstep(1.0, 0.7, h);
        if (!cheap) d *= 0.75 + 0.5 * vnoise3(q * 0.003 * sc) - B.y * 0.4 * vnoise3(q * 0.012 * sc);
    } else if (type < 4.5) {     // cumulonimbus: rare towering cells with a flat anvil on top
        float cellSize = 9000.0 / sc;
        vec2 cell = stormCell(xz, cellSize);
        if (cell.y > A.x) return 0.0;  // only some cells grow into storms
        float tower = mix(1300.0, 1900.0, h) * (0.8 + 0.4 * cell.y / max(A.x, 0.01));
        float anvil = smoothstep(0.72, 0.86, h) * (2600.0 + 2200.0 * smoothstep(0.86, 1.0, h));
        float r = max(tower * smoothstep(0.92, 0.75, h), anvil);
        float billow = (cheap ? vnoise3(q * 0.0015 * sc) : worley3(q * 0.0011 * sc)) - 0.5;
        billow *= 700.0;
        if (!cheap) billow += (vnoise3(q * 0.004 * sc) - 0.5) * 300.0 * (1.0 + B.y);
        d = smoothstep(r, r * (1.0 - soft * 0.6), cell.x + billow);
        d *= smoothstep(0.0, 0.04, h) * smoothstep(1.0, 0.94, h);
        d *= mix(1.0, 0.45, smoothstep(0.8, 0.95, h));  // thinner, icy anvil
    } else if (type < 5.5) {     // altocumulus: rounded masses in patches and rolls
        vec2 s = xz * 0.0035 * sc; s += vec2(vnoise(s * 0.6), vnoise(s * 0.6 + 5.0)) * B.z;
        float cells = 1.0 - worley2(s), sz = vnoise(s * 0.35) * 0.3;
        float patchy = smoothstep(1.0 - A.x, 1.0 - A.x + 0.3, fbm6(xz * 0.00022 + 3.0));
        d = smoothstep(0.6 - sz, 0.6 - sz + soft, cells) * (1.0 - B.y + B.y * vnoise(s * 2.3)) * patchy * smoothstep(0.0, 0.3, h) * smoothstep(1.0, 0.6, h);
    } else if (type < 6.5) {     // altostratus: greyish sheet, sun shows as through frosted glass
        vec2 s = xz * 0.00012 * sc; s += vec2(vnoise(s * 2.0), 0.0) * B.z;
        d = smoothstep(1.0 - A.x, 1.0 - A.x + soft, fbm6(s)) * (1.0 - B.y * vnoise(s * 30.0));
    } else if (type < 7.5) {     // cirrocumulus: tiny grains and ripples in rows
        vec2 s = xz * 0.012 * sc; s.y *= 0.55; s += vec2(vnoise(s * 0.3), vnoise(s * 0.3 + 2.0)) * B.z;
        float grains = 1.0 - worley2(s);
        float ripple = 0.5 + 0.5 * sin(s.y * 2.2 + vnoise(s * 0.2) * 4.0);
        float patchy = smoothstep(1.0 - A.x, 1.0 - A.x + 0.35, fbm6(xz * 0.0003 + 7.0));
        d = smoothstep(0.55, 0.55 + soft, grains * (0.7 + 0.3 * ripple)) * patchy * (1.0 - B.y * 0.5 * vnoise(s * 3.0));
    } else if (type < 8.5) {     // cirrostratus: smooth, transparent veil with faint fibres
        vec2 s = xz * 0.00005 * sc;
        float veil = smoothstep(1.0 - A.x, 1.0 - A.x + soft, fbm6(s + 11.0));
        float fib = fbm6(xz * vec2(0.0001, 0.0012) * sc + vec2(fbm6(s * 3.0) * B.z, 0.0));
        d = veil * (0.75 + 0.5 * fib * B.y);
    } else {                     // cirrus: thin hair-like strands
        vec2 s = xz * vec2(0.0011, 0.0011) * sc; s += vec2(fbm6(s * 0.5) * B.z, 0.0);
        float v = fbm6(s * vec2(0.1, 1.0));
        float hooks = vnoise(xz * 0.0004 * sc);
        d = smoothstep(0.5, 0.5 + soft, v) * smoothstep(1.0 - A.x, 1.0 - A.x + 0.3, hooks) * (1.0 - B.y * vnoise(s * 8.0)) * smoothstep(0.0, 0.3, h) * smoothstep(1.0, 0.6, h);
    }
    return max(d, 0.0) * A.y;
}

// Fraction of sunlight reaching a point after passing the low and rain cloud decks (types 0-4).
float cloudShadow(vec3 p) {
    vec3 L = u.sunDir.xyz;
    if (L.y < 0.03) return 1.0;
    float lit = 1.0;
    for (int i = 0; i < 5; i++) {
        vec4 A = u.cloudA[i];
        if (A.x <= 0.0) continue;
        float mid = A.z + A.w * (i == 4 ? 0.2 : 0.45);
        float t = (mid - p.y) / L.y;
        if (t < 0.0) continue;
        float d = layerDensity(A, u.cloudB[i], u.cloudC[i], p + L * t, true);
        lit *= exp(-d * 0.03 * u.cloudC[i].z * min(A.w, 1500.0) * 0.5);
    }
    return mix(0.35, 1.0, lit);
}

// legacy helpers
vec2 cloudWind() { return vec2(u.atmo.w * 9.0, u.atmo.w * 3.5); }
float cloudCoverage(vec2 xz) { return u.cloudA[1].x; }

// ---------------- sky colours ----------------
vec3 horizonColor(vec3 d) {
    float a = atan(d.z, d.x) / (2.0 * PI_) + 0.5;  // 0..1
    float f = a * 16.0;
    int i0 = int(floor(f)) & 15, i1 = (i0 + 1) & 15;
    return mix(u.horizon[i0].rgb, u.horizon[i1].rgb, fract(f));
}

// The drawn sky's gradient and sun glow (sky.frag adds the sun disc, stars and clouds on top). Fog at the view
// limit uses it too, so far land fades into exactly the colour the sky has behind it.
vec3 skyGradient(vec3 d) {
    vec3 hor = horizonColor(d);
    float bright = dot(u.skyTop.rgb, vec3(0.3, 0.5, 0.2));
    vec3 zen = mix(u.skyTop.rgb, vec3(0.16, 0.34, 0.78) * bright * 1.6, 0.65);
    vec3 col = mix(hor, zen, pow(smoothstep(0.0, 1.0, max(d.y, 0.0)), 0.5));
    float s = max(dot(d, u.sunDir.xyz), 0.0);
    col += u.sunCol.rgb * (pow(s, 8.0) * 0.18 + pow(s, 64.0) * 0.25) * step(-0.05, u.sunDir.y);
    return col;
}

// Cheap sky for reflections and fog (the full atmosphere is in sky.frag).
vec3 envColor(vec3 d) {
    vec3 hor = horizonColor(d);
    vec3 col = mix(hor, u.skyTop.rgb, smoothstep(0.0, 0.55, d.y));
    if (d.y < 0.0) col = mix(hor, hor * 0.55, clamp(-d.y * 3.0, 0.0, 1.0));
    float s = max(dot(d, u.sunDir.xyz), 0.0);
    col += u.sunCol.rgb * (pow(s, 600.0) * 6.0 + pow(s, 12.0) * 0.12) * step(0.0, u.sunDir.y);
    return col;
}
vec3 skyColor(vec3 d, bool clouds) { return envColor(d); }

float phaseHG(float mu, float g) {
    float g2 = g * g;
    return (1.0 - g2) / (4.0 * PI_ * pow(1.0 + g2 - 2.0 * g * mu, 1.5));
}

vec3 fogColor(vec3 d) {
    vec3 c = horizonColor(vec3(d.x, 0.02, d.z));
    float s = max(dot(d, u.sunDir.xyz), 0.0);
    return c + u.sunCol.rgb * pow(s, 8.0) * 0.25 * step(0.0, u.sunDir.y);
}

// Sun-angle shading on top of the classic face shades: faces turned to the sun a little brighter, faces turned
// away darker, in daylight and only as far as the sky reaches the face (sky 0..1), so big slopes read in relief.
// How bright block light (torches, lamps, lava, a held torch) is against sky light of the same level.
const float BLOCK_GAIN = 2.0;
float sunShade(vec3 n, float sky) {
    float day = u.lightInfo.z;
    float ndl = dot(n, normalize(u.sun.xyz));
    float s = 0.7 + 0.45 * max(ndl, 0.0) - 0.08 * max(-ndl, 0.0);
    return mix(1.0, s, clamp(sky * day, 0.0, 1.0) * 0.8);
}
#ifdef FRAG_SHADER
layout(set = 0, binding = 2) uniform sampler2DShadow shadowMap;

// Sun/moon shadow from the shadow map (1 = lit). Soft 3x3 PCF, fades out at the map edge.
float shadowAt(vec3 wp, vec3 n, bool soft) {
    if (u.shadow.x < 0.5) return 1.0;
    vec3 p = wp + n * u.shadow.z * 1.5;
    vec4 c = u.lightVP * vec4(p, 1.0);
    vec2 uv = c.xy * 0.5 + 0.5;
    if (uv.x <= 0.0 || uv.x >= 1.0 || uv.y <= 0.0 || uv.y >= 1.0 || c.z >= 1.0) return 1.0;
    float s;
    if (soft) {
        s = 0.0;
        float tx = 1.0 / 4096.0;
        for (int y = -1; y <= 1; y++)
            for (int x = -1; x <= 1; x++) s += texture(shadowMap, vec3(uv + vec2(x, y) * tx * 1.5, c.z));
        s /= 9.0;
    } else s = texture(shadowMap, vec3(uv, c.z));
    vec2 e = abs(uv - 0.5) * 2.0;
    float fade = smoothstep(0.85, 1.0, max(e.x, e.y));
    return mix(s, 1.0, fade);
}

// Volumetric light shafts: fraction of the near view ray that is lit (shadow map + clouds).
float shaftLight(vec3 dir, float dist, out float span) {
    span = min(dist, u.shadow.y * 1.4);
    if (u.shadow.x < 0.5) return 1.0;
    float jit = hash12(gl_FragCoord.xy * 0.93 + fract(u.params.x * 3.1) * 41.0);
    float lit = 0.0;
    const int N = 16;
    for (int i = 0; i < N; i++) {
        vec3 p = u.cam.xyz + dir * span * ((float(i) + jit) / float(N));
        lit += shadowAt(p, vec3(0.0), false);
    }
    return lit / float(N);
}
// Distance fog (simple: exponential haze toward the horizon colour; fades to black underground).
vec3 applyFog(vec3 col, vec3 wp) {
    vec3 dv = wp - u.cam.xyz;
    float dist = length(dv);
    vec3 d = dv / max(dist, 0.001);
    float hmean = max(0.5 * (wp.y + u.cam.y), 0.0);
    float density = u.params.y * mix(0.4, 1.0, exp(-hmean * 0.004));  // (high ground hazes too: distant ranges read as far)
    float f = 1.0 - exp(-dist * density);
    float edge = smoothstep(u.cam.w * 0.7, u.cam.w * 0.97, dist);
    f = max(f, edge);
    if (f * mix(0.35, 1.0, u.lightInfo.y) < 0.004) return col;  // near: no haze worth the sky lookups
    // Haze is mostly the sky's horizon colour; towards the view limit it becomes the sky colour in that very
    // direction (hills above the horizon fade into blue sky, not into a grey band), so far land never ends in a cut-out.
    vec3 fogc = mix(fogColor(d), u.fogCol.rgb, 0.2);
    fogc = mix(fogc, skyGradient(d), edge) * u.lightInfo.y;
    f *= mix(0.35, 1.0, u.lightInfo.y);
    return mix(col, fogc, clamp(f, 0.0, 1.0));
}

#endif

// ACES filmic curve with exposure.
// Hearth & Wild grade (docs/THEME.md): gently muted colour, warm brown shadows, cream highlights.
// The colour filter for colour-blind players (Access tab; the same sums as vkr.h colourFilter for the interface).
vec3 colourFilter(vec3 c) {
    int mode = int(u.access.x + 0.5);
    if (mode == 0) return c;
    vec3 lms = vec3(dot(c, vec3(17.8824, 43.5161, 4.11935)), dot(c, vec3(3.45565, 27.1554, 3.86714)), dot(c, vec3(0.0299566, 0.184309, 1.46709)));
    vec3 s = lms;
    if (mode == 1) s.x = 2.02344 * lms.y - 2.52581 * lms.z;
    else if (mode == 2) s.y = 0.494207 * lms.x + 1.24827 * lms.z;
    else s.z = -0.395913 * lms.x + 0.801109 * lms.y;
    vec3 sim = vec3(dot(s, vec3(0.0809444479, -0.130504409, 0.116721066)), dot(s, vec3(-0.0102485335, 0.0540193266, -0.113614708)),
                    dot(s, vec3(-0.000365296938, -0.00412161469, 0.693511405)));
    vec3 e = c - sim;
    vec3 corr = mode == 3 ? vec3(e.r + 0.7 * e.b, e.g + 0.7 * e.b, 0.0) : vec3(0.0, 0.7 * e.r + e.g, 0.7 * e.r + e.b);
    return clamp(c + corr * u.access.y, 0.0, 1.0);
}
vec3 themeGrade(vec3 c) {
    float lum = dot(c, vec3(0.2126, 0.7152, 0.0722));
    c = mix(vec3(lum), c, 0.88);
    c *= mix(vec3(1.06, 1.0, 0.88), vec3(1.02, 1.0, 0.95), smoothstep(0.05, 0.7, lum));
    return colourFilter(clamp(c, 0.0, 1.0));
}
vec3 tonemapRaw(vec3 c) {
    c *= u.moon.w;
    const float a = 2.51, b = 0.03, cc = 2.43, dd = 0.59, e = 0.14;
    return themeGrade(clamp((c * (a * c + b)) / (c * (cc * c + dd) + e), 0.0, 1.0));
}
vec3 tonemap(vec3 c) {
    c *= u.moon.w;
    // Night vision: the moonlit scene fades toward a cool blue-grey (the sky keeps its colour).
    float lum = dot(c, vec3(0.2126, 0.7152, 0.0722));
    // Only dim areas lose colour; firelight and lamps keep their warmth.
    c = mix(c, lum * vec3(0.7, 0.85, 1.15), u.atmo.y * 0.55 * (1.0 - smoothstep(0.015, 0.12, lum)));
    const float a = 2.51, b = 0.03, cc = 2.43, dd = 0.59, e = 0.14;
    return themeGrade(clamp((c * (a * c + b)) / (c * (cc * c + dd) + e), 0.0, 1.0));
}
