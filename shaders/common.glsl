layout(set = 0, binding = 0) uniform FrameU {
    mat4 vp;
    mat4 ivp;
    vec4 cam;     // xyz position, w view distance
    vec4 sun;     // direction to sun
    vec4 sunCol;
    vec4 fogCol;  // horizon
    vec4 skyTop;
    vec4 params;  // x time, y fog density, z width, w height
} u;

float hash12(vec2 p) {
    vec3 p3 = fract(vec3(p.xyx) * 0.1031);
    p3 += dot(p3, p3.yzx + 33.33);
    return fract((p3.x + p3.y) * p3.z);
}
float vnoise(vec2 p) {
    vec2 i = floor(p), f = fract(p);
    vec2 w = f * f * (3.0 - 2.0 * f);
    float a = hash12(i), b = hash12(i + vec2(1, 0)), c = hash12(i + vec2(0, 1)), d = hash12(i + vec2(1, 1));
    return mix(mix(a, b, w.x), mix(c, d, w.x), w.y);
}
float fbm2(vec2 p) {
    float s = 0.0, a = 0.5;
    for (int i = 0; i < 5; i++) { s += a * vnoise(p); p = p * 2.03 + vec2(17.1, 9.3); a *= 0.5; }
    return s;
}

vec3 skyColor(vec3 d, bool clouds) {
    vec3 hor = u.fogCol.rgb;
    float t = clamp(d.y, 0.0, 1.0);
    vec3 col = mix(hor, u.skyTop.rgb, pow(t, 0.45));
    if (d.y < 0.0) col = mix(hor, hor * vec3(0.62, 0.58, 0.55), clamp(-d.y * 3.0, 0.0, 1.0));
    float s = max(dot(d, u.sun.xyz), 0.0);
    if (clouds && d.y > 0.005) {
        vec2 cp = d.xz / (d.y + 0.06) * 1.2 + vec2(u.params.x * 0.012, u.params.x * 0.005);
        float c = fbm2(cp);
        float c2 = fbm2(cp * 0.35 + 7.0);
        c = smoothstep(0.42, 0.78, c * 0.7 + c2 * 0.45);
        vec3 lit = mix(vec3(0.92, 0.9, 0.88), u.sunCol.rgb * 1.15, pow(s, 3.0) * 0.6);
        vec3 shade = mix(lit * 0.62, lit, smoothstep(0.4, 0.9, c2));
        col = mix(col, shade, c * smoothstep(0.0, 0.2, d.y) * 0.9);
    }
    col += u.sunCol.rgb * (pow(s, 900.0) * 12.0 + pow(s, 30.0) * 0.35 + pow(s, 4.0) * 0.12);
    return col;
}

vec3 fogColor(vec3 d) {
    float s = pow(max(dot(d, u.sun.xyz), 0.0), 6.0);
    return mix(u.fogCol.rgb, u.sunCol.rgb * 0.95, s * 0.35);
}

vec3 applyFog(vec3 col, vec3 wp) {
    vec3 dv = wp - u.cam.xyz;
    float dist = length(dv);
    vec3 d = dv / max(dist, 0.001);
    float hmean = max(0.5 * (wp.y + u.cam.y), 0.0);
    float density = u.params.y * mix(0.35, 1.0, exp(-hmean * 0.008));
    float f = 1.0 - exp(-dist * density);
    f = max(f, smoothstep(u.cam.w * 0.7, u.cam.w, dist));
    return mix(col, fogColor(d), clamp(f, 0.0, 1.0));
}

vec3 tonemap(vec3 c) { return vec3(1.0) - exp(-c * 1.15); }
