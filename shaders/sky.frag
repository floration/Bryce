#version 450
// Sky: physically based atmosphere, five cloud types, god rays, and a celestial-sphere night sky.
// Mirrors tools/sky_editor.html; settings arrive in u.skyP / u.cloudA-C (see src/sky.cpp).
#define FRAG_SHADER 1
#include "common.glsl"
layout(location = 0) in vec2 ndc;
layout(location = 0) out vec4 o;

// settings
#define S_RAY u.skyP[0].x
#define S_MIE u.skyP[0].y
#define S_MIEG u.skyP[0].z
#define S_SUNDISC u.skyP[1].x
#define S_SUNGLOW u.skyP[1].y
#define S_STEPS u.skyP[1].z
#define S_FWDG u.skyP[1].w
#define S_BACKG u.skyP[2].x
#define S_SILVER u.skyP[2].y
#define S_MULTI u.skyP[2].z
#define S_AMBSKY u.skyP[2].w
#define S_GROUND u.skyP[3].x
#define S_POWDER u.skyP[3].y
#define S_STARD u.skyP[4].x
#define S_STARB u.skyP[4].y
#define S_STARC u.skyP[4].z
#define S_TWINKLE u.skyP[4].w
#define S_BANDW u.skyP[5].x
#define S_BANDTILT u.skyP[5].y
#define S_BANDSTARS u.skyP[5].z
#define S_BANDGLOW u.skyP[5].w
#define S_MOTTLE u.skyP[6].x
#define S_LANES u.skyP[6].y
#define S_CORE u.skyP[6].z
#define S_COREWARM u.skyP[6].w
#define S_NEBN u.skyP[7].x
#define S_NEBSIZE u.skyP[7].y
#define S_NEBI u.skyP[7].z
#define S_NEBFIL u.skyP[7].w
#define S_MOONSIZE u.skyP[8].x
#define S_MOONHALO u.skyP[8].y
#define S_AIRGLOW u.skyP[8].z
#define S_SHOOT u.skyP[8].w

// ---------------- atmosphere ----------------
const float Rg = 6360e3, Ra = 6420e3;
float sphereFar(vec3 ro, vec3 rd, float r) { float b = dot(ro, rd), c = dot(ro, ro) - r * r, h = b * b - c; return h < 0.0 ? -1.0 : -b + sqrt(h); }
float sphereNear(vec3 ro, vec3 rd, float r) { float b = dot(ro, rd), c = dot(ro, ro) - r * r, h = b * b - c; if (h < 0.0) return -1.0; float t = -b - sqrt(h); return t > 0.0 ? t : -1.0; }

vec3 atmosphere(vec3 rd, vec3 L, float intensity, out vec3 transmit) {
    vec3 betaR = vec3(5.8e-6, 13.5e-6, 33.1e-6) * S_RAY;
    float betaM = 21e-6 * S_MIE;
    vec3 ro = vec3(0.0, Rg + max(u.cam.y, 0.0) + 2.0, 0.0);
    float tMax = sphereFar(ro, rd, Ra);
    float tg = sphereNear(ro, rd, Rg);
    if (tg > 0.0) tMax = tg;
    const int N = 14, NL = 5;
    float seg = tMax / float(N), t = 0.0, odR = 0.0, odM = 0.0;
    vec3 sumR = vec3(0.0), sumM = vec3(0.0);
    for (int i = 0; i < N; i++) {
        vec3 p = ro + rd * (t + seg * 0.5);
        float h = length(p) - Rg;
        float hr = exp(-h / 7994.0) * seg, hm = exp(-h / 1200.0) * seg;
        odR += hr; odM += hm;
        float tL = sphereFar(p, L, Ra), segL = tL / float(NL), lR = 0.0, lM = 0.0;
        bool lit = true;
        for (int j = 0; j < NL; j++) {
            vec3 q = p + L * (segL * (float(j) + 0.5));
            float hl = length(q) - Rg;
            if (hl < 0.0) { lit = false; break; }
            lR += exp(-hl / 7994.0) * segL; lM += exp(-hl / 1200.0) * segL;
        }
        if (lit) { vec3 att = exp(-(betaR * (odR + lR) + betaM * 1.1 * (odM + lM))); sumR += att * hr; sumM += att * hm; }
        t += seg;
    }
    transmit = exp(-(betaR * odR + betaM * 1.1 * odM));
    float mu = dot(rd, L), g = S_MIEG;
    float pR = 3.0 / (16.0 * PI_) * (1.0 + mu * mu);
    float pM = 3.0 / (8.0 * PI_) * ((1.0 - g * g) * (1.0 + mu * mu)) / ((2.0 + g * g) * pow(1.0 + g * g - 2.0 * g * mu, 1.5));
    return intensity * (sumR * betaR * pR + sumM * betaM * pM);
}

// ---------------- clouds ----------------
vec2 shellHit(vec3 ro, vec3 rd, float r) {
    vec3 c = vec3(ro.x, -planetR(), ro.z);
    vec3 oc = ro - c;
    float b = dot(oc, rd), cc = dot(oc, oc) - r * r, hh = b * b - cc;
    if (hh < 0.0) return vec2(-1.0);
    hh = sqrt(hh);
    return vec2(-b - hh, -b + hh);
}

vec4 cloudLayer(vec4 A, vec4 B, vec4 C, vec3 ro, vec3 rd, vec3 L, vec3 lc, vec3 skyAmb, vec3 gAmb) {
    if (A.x <= 0.0 || rd.y < -0.02) return vec4(0.0, 0.0, 0.0, 1.0);
    float P = planetR();
    float t0 = shellHit(ro, rd, P + A.z).y, t1 = shellHit(ro, rd, P + A.z + A.w).y;
    if (t0 <= 0.0 || t1 <= t0) return vec4(0.0, 0.0, 0.0, 1.0);
    t1 = min(t1, t0 + max(A.w * 3.0, 7000.0));
    bool volumetric = C.w > 1.5 && C.w < 4.5;  // cumulus, nimbostratus, cumulonimbus
    float n = volumetric ? S_STEPS : max(6.0, S_STEPS * 0.3);
    float dt = (t1 - t0) / n;
    float t = t0 + dt * hash12(gl_FragCoord.xy + fract(u.params.x * 7.13) * 97.0);
    float T = 1.0;
    vec3 S = vec3(0.0);
    float mu = dot(rd, L);
    float sigma = 0.03 * C.z;
    for (int k = 0; k < 64; k++) {
        if (float(k) >= n) break;
        vec3 p = ro + rd * t;
        float d = layerDensity(A, B, C, p, false);
        if (d > 0.002) {
            float od = 0.0, prev = 0.0;
            for (int j = 0; j < 3; j++) {
                float s = A.w * (j == 0 ? 0.15 : (j == 1 ? 0.45 : 1.1));
                od += layerDensity(A, B, C, p + L * s, true) * (s - prev);
                prev = s;
            }
            float h = clamp((altitudeOf(p) - A.z) / A.w, 0.0, 1.0);
            vec3 direct = vec3(0.0);
            float a = 1.0, bb = 1.0, c = 1.0;
            for (int oc = 0; oc < 3; oc++) {
                float ph = mix(phaseHG(mu, S_FWDG * c), phaseHG(mu, S_BACKG * c), 0.3) * 4.0 * PI_;
                direct += lc * a * exp(-od * sigma * bb) * ph;
                a *= S_MULTI; bb *= 0.5; c *= 0.5;
            }
            direct += lc * phaseHG(mu, 0.9) * exp(-od * sigma * 0.3) * (1.0 - min(d, 1.0)) * S_SILVER;
            float powder = 1.0 - exp(-d * 5.0);
            vec3 amb = mix(gAmb, skyAmb, smoothstep(0.0, 0.8, h));
            vec3 lum = direct * mix(1.0 - S_POWDER, 1.0, powder) + amb * (0.65 + 0.35 * h);
            float dT = exp(-d * sigma * dt);
            S += T * lum * (1.0 - dT);
            T *= dT;
            if (T < 0.02) break;
        }
        t += dt;
    }
    // Aerial perspective: distant clouds fade into the horizon haze.
    float aer = 1.0 - exp(-max(t0 - 2500.0, 0.0) * 0.00006);
    S = mix(S, horizonColor(rd) * (1.0 - T), aer);
    return vec4(S, T);
}

// ---------------- night sky (a rotating celestial sphere) ----------------
mat3 rotAxis(vec3 a, float ang) {
    float s = sin(ang), c = cos(ang), oc = 1.0 - c;
    return mat3(oc * a.x * a.x + c, oc * a.x * a.y + a.z * s, oc * a.z * a.x - a.y * s,
                oc * a.x * a.y - a.z * s, oc * a.y * a.y + c, oc * a.y * a.z + a.x * s,
                oc * a.z * a.x + a.y * s, oc * a.y * a.z - a.x * s, oc * a.z * a.z + c);
}
vec3 starLayer(vec3 d, float scale, float thr, float bright) {
    vec3 p = d * scale, cell = floor(p);
    vec3 h = hash33(cell);
    if (h.x < thr) return vec3(0.0);
    vec3 cen = cell + 0.25 + h * 0.5;
    float dist = length(p - cen);
    float core = exp(-dist * dist * 60.0);
    float tp = hash13(cell + 7.7);
    vec3 col = tp < 0.25 ? vec3(1.0, 0.72, 0.5) : tp < 0.55 ? vec3(1.0, 0.95, 0.88) : tp < 0.85 ? vec3(0.82, 0.9, 1.0) : vec3(0.65, 0.78, 1.0);
    col = mix(vec3(1.0), col, S_STARC);
    float tw = 1.0 - S_TWINKLE + S_TWINKLE * sin(u.params.x * (2.0 + h.y * 4.0) + h.z * 60.0);
    float mag = pow((h.x - thr) / (1.0 - thr), 2.5);
    return col * core * mag * bright * tw * S_STARB;
}
// World direction -> fixed celestial frame. One full turn per day around a tilted pole, so
// the stars, galaxy and nebulae all wheel across the sky together.
vec3 celestial(vec3 d) {
    vec3 pole = normalize(vec3(0.0, 0.8, -0.6));
    return rotAxis(pole, -u.atmo.x * 2.0 * PI_) * d;
}
vec3 nightSky(vec3 d) {
    vec3 sd = celestial(d);
    vec3 col = vec3(0.0);
    float tilt = radians(S_BANDTILT);
    vec3 gN = normalize(vec3(0.35 * cos(tilt), 0.25 + sin(tilt), 0.9));
    vec3 gC = normalize(cross(gN, vec3(0.0, 1.0, 0.0))), gB = cross(gN, gC);
    float b = dot(sd, gN), ga = atan(dot(sd, gB), dot(sd, gC));
    float w2 = S_BANDW * S_BANDW;
    float band = exp(-b * b / w2), bulge = exp(-ga * ga * 4.0) * exp(-b * b / (w2 * 2.2));
    float clump = fbm6(vec2(ga * 3.0, b * 9.0) + 2.0);
    float lane = smoothstep(0.5, 0.72, fbm6(vec2(ga * 2.5 + 7.0, b * 8.0))) * exp(-b * b / (w2 * 0.2)) * S_LANES;
    float dens = clamp((band * (0.35 + 0.9 * clump) + bulge * 0.8 * S_CORE) * (1.0 - 0.85 * lane), 0.0, 1.5);
    vec3 gcol = mix(vec3(0.6, 0.72, 1.0), vec3(1.0, 0.8, 0.55), clamp(bulge * 1.8 * S_COREWARM, 0.0, 1.0));
    col += gcol * dens * 0.09 * S_BANDGLOW;
    col += gcol * dens * smoothstep(0.35, 0.85, fbm6(vec2(ga * 70.0, b * 95.0))) * 0.09 * S_MOTTLE;
    float sdn = S_STARD, bs = S_BANDSTARS;
    col += starLayer(sd, 90.0, 1.0 - 0.035 * sdn - band * 0.03, 2.2);
    col += starLayer(sd, 220.0, 1.0 - 0.07 * sdn - dens * 0.25 * bs, 1.0);
    col += starLayer(sd, 480.0, 1.0 - 0.14 * sdn - dens * 0.45 * bs, 0.6 + dens * 0.4) * mix(vec3(1.0), gcol, dens * 0.5);
    col += starLayer(sd, 900.0, 1.0 - 0.12 * sdn - dens * 0.65 * bs, 0.42 + dens * 0.4) * mix(vec3(1.0), gcol, dens * 0.6);
    col += starLayer(sd, 1300.0, 1.0 - 0.04 * sdn - dens * 0.75 * bs, 0.3 + dens * 0.35) * mix(vec3(1.0), gcol, dens * 0.7);
    for (int i = 0; i < 40; i++) {
        if (float(i) >= S_NEBN) break;
        vec3 h = hash33(vec3(float(i) * 7.3, 2.1, 9.4));
        float a2 = (h.x * 2.0 - 1.0) * PI_;
        vec3 nd = normalize(gC * cos(a2) + gB * sin(a2) + gN * (h.y - 0.5) * S_BANDW * 1.9);
        float size = (0.025 + h.z * 0.035) * S_NEBSIZE;
        if (dot(sd, nd) < cos(size * 3.0)) continue;
        vec3 t1 = normalize(cross(nd, gN)), t2 = cross(nd, t1);
        vec2 q = vec2(dot(sd, t1), dot(sd, t2)) / size;
        q.y *= 0.6;
        vec2 w = q + vec2(fbm6(q * 1.6 + float(i) * 5.0), fbm6(q * 1.6 + 11.0)) * 1.3 - 0.65;
        float fil = 1.0 - abs(fbm6(w * 2.5 + float(i)) * 2.0 - 1.0);
        float env = exp(-dot(q, q) * 1.1);
        float m = env * (smoothstep(0.35, 0.95, fil) * S_NEBFIL + smoothstep(0.3, 0.8, fbm6(w * 1.2 + 3.0)) * (1.0 - S_NEBFIL + 0.1));
        int ci = int(h.z * 3.99);
        vec3 c1 = ci == 0 ? vec3(1.0, 0.25, 0.4) : ci == 1 ? vec3(0.15, 0.85, 0.8) : ci == 2 ? vec3(1.0, 0.5, 0.2) : vec3(0.6, 0.35, 1.0);
        col += c1 * m * 0.12 * S_NEBI;
    }
    // Distant galaxies (fixed on the celestial sphere).
    for (int i = 0; i < 5; i++) {
        vec3 gd = normalize(hash33(vec3(float(i) * 13.1, 4.2, 7.7)) * 2.0 - 1.0);
        if (dot(sd, gd) < 0.995) continue;
        vec3 t1 = normalize(cross(gd, vec3(0.3, 1.0, 0.1))), t2 = cross(gd, t1);
        vec2 q = vec2(dot(sd, t1), dot(sd, t2)) * 160.0;
        float ang = float(i) * 1.3;
        q = mat2(cos(ang), -sin(ang), sin(ang), cos(ang)) * q;
        q.y *= 2.6;
        float r = length(q);
        col += vec3(0.9, 0.85, 1.0) * (exp(-r * r * 0.5) * 0.6 + exp(-r * 0.9) * 0.12 * (0.6 + 0.4 * sin(atan(q.y, q.x) * 2.0 - r * 2.5)));
    }
    // Shooting stars happen in the atmosphere, so they stay in world space.
    if (S_SHOOT > 0.5)
        for (int i = 0; i < 4; i++) {
            float per = 6.0 + float(i) * 3.7, ph = u.params.x / per + float(i) * 0.37, seed = floor(ph), tt = fract(ph);
            vec3 h = hash33(vec3(seed, float(i), 1.0));
            if (h.x < 0.45 || tt > 0.1) continue;
            float s = tt / 0.1;
            vec3 st = normalize(vec3(h.y * 2.0 - 1.0, 0.45 + h.z * 0.5, hash13(vec3(seed, 5.0, float(i))) * 2.0 - 1.0));
            vec3 dr = normalize(cross(st, normalize(vec3(h.z - 0.5, -1.0, h.y - 0.5))));
            vec3 hd = normalize(st + dr * s * 0.45), tl = normalize(st + dr * max(s - 0.25, 0.0) * 0.45), ab = hd - tl;
            float k = clamp(dot(d - tl, ab) / max(dot(ab, ab), 1e-6), 0.0, 1.0);
            float dist = length(d - (tl + ab * k));
            col += vec3(0.9, 0.95, 1.0) * exp(-dist * dist * 4e5) * k * sin(PI_ * s) * 3.0;
        }
    return col;
}

vec3 moonDisc(vec3 d, vec3 md) {
    float c = dot(d, md), ang = acos(clamp(c, -1.0, 1.0)), R = 0.0155 * S_MOONSIZE;
    vec3 halo = vec3(0.6, 0.7, 0.9) * exp(-ang * 55.0 / S_MOONSIZE) * 0.25 * S_MOONHALO;
    if (ang > R) return halo;
    vec3 t1 = normalize(cross(md, vec3(0.0, 1.0, 0.0))), t2 = cross(md, t1);
    vec2 q = vec2(dot(d, t1), dot(d, t2)) / R;
    float r = length(q);
    float mare = smoothstep(0.42, 0.62, fbm6(q * 2.0 + 3.0)), cr = smoothstep(0.7, 0.8, vnoise(q * 11.0)) * 0.3;
    return halo + vec3(0.95, 0.96, 1.0) * (0.95 - mare * 0.5 - cr) * (0.6 + 0.4 * sqrt(max(1.0 - r * r, 0.0))) * 2.6 * smoothstep(1.0, 0.96, r);
}

// Simple flat clouds: one blocky layer at a fixed height (voxel-style cells), lit by the sun or moon.
vec4 flatClouds(vec3 d) {
    const float H = 380.0;
    if (d.y < 0.01 || u.cam.y > H) return vec4(0.0);
    float t = (H - u.cam.y) / d.y;
    vec2 p = u.cam.xz + d.xz * t + vec2(u.atmo.w * 6.0, u.atmo.w * 2.0);  // drifting with the wind
    vec2 cell = floor(p / 28.0);                                          // 28-unit blocks
    float n = vnoise(cell * 0.11) * 0.65 + vnoise(cell * 0.37 + 7.0) * 0.25 + hash12(cell) * 0.1;
    float stormy = clamp((u.params.y / 0.0008 - 1.0) / 3.0, 0.0, 1.0);  // the haze thickens with rain and overcast
    float cover = clamp(0.24 + (u.atmo.z - 0.45) * 0.5 + stormy * 0.65, 0.08, 0.95);  // fair weather: about a quarter of the sky
    float dens = step(1.0 - cover, n);
    if (dens <= 0.0) return vec4(0.0);
    vec3 S = u.sunDir.xyz;
    float day = clamp(S.y * 8.0 + 0.6, 0.0, 1.0);
    vec3 lit = mix(u.skyTop.rgb * 1.2 + vec3(0.004), u.sunCol.rgb * 1.0 + u.skyTop.rgb * 0.6, day);  // sunlit white by day, warm at dusk
    float edge = fract(p.x / 28.0) < 0.06 || fract(p.y / 28.0) < 0.06 ? 0.92 : 1.0;  // faint block seams
    float grey = mix(1.0, 0.55, stormy);                                          // storms darken them
    float fade = smoothstep(0.01, 0.12, d.y) * exp(-t * 0.00012);
    return vec4(lit * grey * edge, 0.85 * fade);
}

void main() {
    vec4 a = u.ivp * vec4(ndc, 1.0, 1.0);
    vec4 b = u.ivp * vec4(ndc, 0.0, 1.0);
    vec3 d = normalize(a.xyz / a.w - b.xyz / b.w);
    vec3 S = u.sunDir.xyz, M = u.moon.xyz;
    float night = u.atmo.y;

    // Gradient sky: the CPU works out the horizon ring and zenith colour (src/sky.cpp); blend between them.
    vec3 hor = horizonColor(d);
    // the zenith is a deeper blue than the haze at the horizon (scaled by how bright the sky is now)
    float bright = dot(u.skyTop.rgb, vec3(0.3, 0.5, 0.2));
    vec3 zen = mix(u.skyTop.rgb, vec3(0.16, 0.34, 0.78) * bright * 1.6, 0.65);
    vec3 col = mix(hor, zen, pow(smoothstep(0.0, 1.0, max(d.y, 0.0)), 0.5));
    float s = max(dot(d, S), 0.0);
    col += u.sunCol.rgb * (pow(s, 8.0) * 0.18 + pow(s, 64.0) * 0.25) * step(-0.05, S.y);  // glow around the sun
    // Sun disc.
    float sAng = acos(clamp(dot(d, S), -1.0, 1.0)), sR = 0.0095 * S_SUNDISC;
    if (sAng < sR && S.y > -0.02) col += u.sunCol.rgb * 60.0;
    // Night: two cheap star layers and the moon.
    if (night > 0.01 && d.y > 0.0) {
        float skyLum = dot(col, vec3(0.2126, 0.7152, 0.0722));
        float nv = night * smoothstep(0.0, 0.15, d.y) * exp(-skyLum * 60.0);
        col += (starLayer(d, 220.0, 0.995, 1.0) + starLayer(d, 520.0, 0.99, 0.6) + moonDisc(d, M)) * nv;
    }
    vec4 c = flatClouds(d);
    col = mix(col, c.rgb, c.a);
    if (d.y < 0.0) col = mix(col, hor, clamp(-d.y * 6.0, 0.0, 1.0));
    o = vec4(tonemapRaw(col), 1.0);
}
