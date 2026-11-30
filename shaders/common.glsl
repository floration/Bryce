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
} u;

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

// ---------------- clouds ----------------
vec2 cloudWind() { return vec2(u.atmo.w * 9.0, u.atmo.w * 3.5); }

// Large-scale coverage (0..1) at a horizontal position.
float cloudCoverage(vec2 xz) {
    vec2 q = (xz + cloudWind()) * 0.00032;
    float c = vnoise(q) * 0.55 + vnoise(q * 2.1 + 5.3) * 0.28 + vnoise(q * 4.7 + 1.7) * 0.17;
    return clamp((c - (1.0 - u.atmo.z)) * 2.2, 0.0, 1.0);
}

// Fraction of sunlight reaching a point after passing the cloud layer.
float cloudShadow(vec3 p) {
    vec3 L = u.sunDir.xyz;
    if (L.y < 0.03) return 1.0;
    float t = ((CLOUD_BOT + CLOUD_TOP) * 0.5 - p.y) / L.y;
    if (t < 0.0) return 1.0;
    vec2 q = p.xz + L.xz * t;
    return mix(1.0, 0.25, smoothstep(0.08, 0.35, cloudCoverage(q)));
}

// ---------------- sky colours ----------------
vec3 horizonColor(vec3 d) {
    float a = atan(d.z, d.x) / (2.0 * PI_) + 0.5;  // 0..1
    float f = a * 16.0;
    int i0 = int(floor(f)) & 15, i1 = (i0 + 1) & 15;
    return mix(u.horizon[i0].rgb, u.horizon[i1].rgb, fract(f));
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
        lit += shadowAt(p, vec3(0.0), false) * cloudShadow(p);
    }
    return lit / float(N);
}
// Distance fog with god rays: light shafts where the haze is lit through cloud gaps.
vec3 applyFog(vec3 col, vec3 wp) {
    vec3 dv = wp - u.cam.xyz;
    float dist = length(dv);
    vec3 d = dv / max(dist, 0.001);
    float hmean = max(0.5 * (wp.y + u.cam.y), 0.0);
    float density = u.params.y * mix(0.25, 1.0, exp(-hmean * 0.012));
    float f = 1.0 - exp(-dist * density);
    f = max(f, smoothstep(u.cam.w * 0.82, u.cam.w, dist));
    vec3 fogc = fogColor(d);
    if (u.sun.y > 0.02) {
        float span;
        float lit = shaftLight(d, dist, span);
        float mu = dot(d, u.sun.xyz);
        float shaft = phaseHG(mu, 0.72) * 5.0 + 0.15;
        fogc *= mix(0.8, 1.0, cloudShadow(u.cam.xyz));
        // In-scattered light only where the ray is actually lit: shadows carve visible shafts.
        // Limit the forward glow so terrain toward the sun keeps its contrast.
        col += u.sunCol.rgb * min(shaft, 1.2) * lit * (1.0 - exp(-span * 0.0035)) * 0.3;
    }
    return mix(col, fogc, clamp(f, 0.0, 1.0));
}

#endif

// ACES filmic curve with exposure.
vec3 tonemapRaw(vec3 c) {
    c *= u.moon.w;
    const float a = 2.51, b = 0.03, cc = 2.43, dd = 0.59, e = 0.14;
    return clamp((c * (a * c + b)) / (c * (cc * c + dd) + e), 0.0, 1.0);
}
vec3 tonemap(vec3 c) {
    c *= u.moon.w;
    // Night vision: the moonlit scene fades toward a cool blue-grey (the sky keeps its colour).
    float lum = dot(c, vec3(0.2126, 0.7152, 0.0722));
    c = mix(c, lum * vec3(0.7, 0.85, 1.15), u.atmo.y * 0.55);
    const float a = 2.51, b = 0.03, cc = 2.43, dd = 0.59, e = 0.14;
    return clamp((c * (a * c + b)) / (c * (cc * c + dd) + e), 0.0, 1.0);
}
