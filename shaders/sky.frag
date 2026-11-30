#version 450
// Sky: physically based atmosphere, raymarched volumetric clouds, god rays, and a detailed night sky.
#define FRAG_SHADER 1
#include "common.glsl"
layout(location = 0) in vec2 ndc;
layout(location = 0) out vec4 o;

// ---------------- atmosphere (single scattering, Rayleigh + Mie) ----------------
const float Rg = 6360e3, Ra = 6420e3;
const vec3 betaR = vec3(5.8e-6, 13.5e-6, 33.1e-6);
const float betaM = 21e-6, HR = 7994.0, HM = 1200.0;

float sphereFar(vec3 ro, vec3 rd, float r) {
    float b = dot(ro, rd), c = dot(ro, ro) - r * r, h = b * b - c;
    return h < 0.0 ? -1.0 : -b + sqrt(h);
}
float sphereNear(vec3 ro, vec3 rd, float r) {
    float b = dot(ro, rd), c = dot(ro, ro) - r * r, h = b * b - c;
    if (h < 0.0) return -1.0;
    float t = -b - sqrt(h);
    return t > 0.0 ? t : -1.0;
}

vec3 atmosphere(vec3 rd, vec3 L, float intensity, out vec3 transmit) {
    vec3 ro = vec3(0.0, Rg + max(u.cam.y, 0.0) + 2.0, 0.0);
    float tMax = sphereFar(ro, rd, Ra);
    float tg = sphereNear(ro, rd, Rg);
    if (tg > 0.0) tMax = tg;
    const int N = 14, NL = 5;
    float seg = tMax / float(N), t = 0.0;
    float odR = 0.0, odM = 0.0;
    vec3 sumR = vec3(0.0), sumM = vec3(0.0);
    for (int i = 0; i < N; i++) {
        vec3 p = ro + rd * (t + seg * 0.5);
        float h = length(p) - Rg;
        float hr = exp(-h / HR) * seg, hm = exp(-h / HM) * seg;
        odR += hr;
        odM += hm;
        float tL = sphereFar(p, L, Ra), segL = tL / float(NL), odLR = 0.0, odLM = 0.0;
        bool lit = true;
        for (int j = 0; j < NL; j++) {
            vec3 q = p + L * (segL * (float(j) + 0.5));
            float hl = length(q) - Rg;
            if (hl < 0.0) { lit = false; break; }
            odLR += exp(-hl / HR) * segL;
            odLM += exp(-hl / HM) * segL;
        }
        if (lit) {
            vec3 tau = betaR * (odR + odLR) + betaM * 1.1 * (odM + odLM);
            vec3 att = exp(-tau);
            sumR += att * hr;
            sumM += att * hm;
        }
        t += seg;
    }
    transmit = exp(-(betaR * odR + betaM * 1.1 * odM));
    float mu = dot(rd, L);
    float pR = 3.0 / (16.0 * PI_) * (1.0 + mu * mu);
    float g = 0.76;
    float pM = 3.0 / (8.0 * PI_) * ((1.0 - g * g) * (1.0 + mu * mu)) / ((2.0 + g * g) * pow(1.0 + g * g - 2.0 * g * mu, 1.5));
    return intensity * (sumR * betaR * pR + sumM * betaM * pM);
}

// ---------------- volumetric clouds ----------------
const float PLANET = 60000.0;  // exaggerated curvature so the deck bends down at the horizon

float worley3(vec3 p) {
    vec3 i = floor(p), f = fract(p);
    float md = 1.0;
    for (int z = -1; z <= 1; z++)
        for (int y = -1; y <= 1; y++)
            for (int x = -1; x <= 1; x++) {
                vec3 g = vec3(x, y, z);
                vec3 o = hash33(i + g);
                vec3 r = g + o - f;
                md = min(md, dot(r, r));
            }
    return sqrt(md);
}

float galaxyDust(vec2 uv);

float worley2(vec2 p) {
    vec2 i = floor(p), f = fract(p);
    float md = 1.0;
    for (int y = -1; y <= 1; y++)
        for (int x = -1; x <= 1; x++) {
            vec2 g = vec2(x, y);
            vec2 o = hash33(vec3(i + g, 3.7)).xy;
            vec2 r = g + o - f;
            md = min(md, dot(r, r));
        }
    return sqrt(md);
}

float altitudeOf(vec3 p) { return length(p - vec3(u.cam.x, -PLANET, u.cam.z)) - PLANET; }

vec2 shellHit(vec3 ro, vec3 rd, float r) {
    vec3 c = vec3(ro.x, -PLANET, ro.z);
    vec3 oc = ro - c;
    float b = dot(oc, rd), cc = dot(oc, oc) - r * r, hh = b * b - cc;
    if (hh < 0.0) return vec2(-1.0);
    hh = sqrt(hh);
    return vec2(-b - hh, -b + hh);
}

// Each cloud type has its own slowly changing weather (0 = absent, 1 = full).
float layerCover(float phase, float base, float amp) {
    float t = u.atmo.w;
    return clamp(base + amp * sin(t * 0.0021 + phase) + amp * 0.6 * sin(t * 0.0067 + phase * 2.3) + (u.atmo.z - 0.45) * 0.6, 0.0, 1.0);
}

// --- low, volumetric: fair-weather cumulus (1000-1600) and stratocumulus (650-900) ---
const float CU_BOT = 1000.0, CU_TOP = 1600.0, SC_BOT = 650.0, SC_TOP = 900.0;
float lowDensity(vec3 p, bool cheap) {
    float alt = altitudeOf(p);
    vec3 q = p + vec3(cloudWind().x, u.atmo.w * 0.6, cloudWind().y);
    float d = 0.0;
    if (alt > CU_BOT && alt < CU_TOP) {
        float h = (alt - CU_BOT) / (CU_TOP - CU_BOT);
        float cov = cloudCoverage(p.xz) * layerCover(0.0, 0.55, 0.3);
        if (cov > 0.0) {
            float top = 0.35 + 0.65 * cov;
            float prof = smoothstep(0.0, 0.1, h) * smoothstep(top, top * 0.5, h);
            float wor = 1.0 - worley3(q * 0.0026);
            float base = clamp((cov * prof - (1.0 - (wor * 0.65 + vnoise3(q * 0.004) * 0.35)) * 0.6) / 0.4, 0.0, 1.0);
            if (base > 0.0 && !cheap) {
                float det = vnoise3(q * 0.016) * 0.6 + (1.0 - worley3(q * 0.011)) * 0.4;
                base = clamp(base - det * 0.4 * (1.0 - h * 0.5), 0.0, 1.0);
            }
            d = base * 0.55;
        }
    } else if (alt > SC_BOT && alt < SC_TOP) {
        float h = (alt - SC_BOT) / (SC_TOP - SC_BOT);
        vec2 sq = (p.xz + cloudWind() * 0.7) * 0.0009;
        float cov = layerCover(2.1, 0.3, 0.35);
        float patchy = smoothstep(0.35, 0.7, vnoise(sq * 0.25) * 0.6 + vnoise(sq * 0.6) * 0.4);
        float lumps = 1.0 - worley2(sq * 3.0);
        float prof = smoothstep(0.0, 0.25, h) * smoothstep(1.0, 0.45 + lumps * 0.3, h);
        float base = clamp(patchy * cov * prof * (0.55 + lumps * 0.7) - 0.25, 0.0, 1.0);
        if (base > 0.0 && !cheap) base = clamp(base - vnoise3(q * 0.02) * 0.25, 0.0, 1.0);
        d = base * 0.45;
    }
    return d;
}

vec4 renderLowClouds(vec3 ro, vec3 rd, vec3 L, vec3 lightCol, vec3 skyAmb, vec3 groundAmb) {
    if (rd.y < -0.02) return vec4(0.0, 0.0, 0.0, 1.0);
    float t0 = shellHit(ro, rd, PLANET + SC_BOT).y, t1 = shellHit(ro, rd, PLANET + CU_TOP).y;
    if (t0 <= 0.0 || t1 <= t0) return vec4(0.0, 0.0, 0.0, 1.0);
    t1 = min(t1, t0 + 7000.0);
    const int STEPS = 40;
    float dt = (t1 - t0) / float(STEPS);
    float t = t0 + dt * hash12(gl_FragCoord.xy + fract(u.params.x * 7.13) * 97.0);
    float T = 1.0;
    vec3 Lsum = vec3(0.0);
    float mu = dot(rd, L);
    const float sigma = 0.018;
    float lsteps[4] = float[4](40.0, 110.0, 230.0, 480.0);
    for (int i = 0; i < STEPS; i++) {
        vec3 p = ro + rd * t;
        float d = lowDensity(p, false);
        if (d > 0.003) {
            float od = 0.0, prev = 0.0;
            for (int j = 0; j < 4; j++) {
                od += lowDensity(p + L * lsteps[j], true) * (lsteps[j] - prev);
                prev = lsteps[j];
            }
            float alt = altitudeOf(p);
            float h = clamp((alt - SC_BOT) / (CU_TOP - SC_BOT), 0.0, 1.0);
            vec3 direct = vec3(0.0);
            float a = 1.0, bb = 1.0, c = 1.0;
            for (int k = 0; k < 3; k++) {
                float ph = mix(phaseHG(mu, 0.85 * c), phaseHG(mu, -0.3 * c), 0.3) * 4.0 * PI_;
                direct += lightCol * a * exp(-od * sigma * bb) * ph;
                a *= 0.5; bb *= 0.5; c *= 0.5;
            }
            direct += lightCol * phaseHG(mu, 0.9) * exp(-od * sigma * 0.3) * (1.0 - d) * 2.0;  // silver lining
            float powder = 1.0 - exp(-d * 5.0);
            vec3 amb = mix(groundAmb, skyAmb, smoothstep(0.0, 0.8, h));
            vec3 lum = direct * mix(0.6, 1.0, powder) + amb * (0.65 + 0.35 * h);
            float dT = exp(-d * sigma * dt);
            Lsum += T * lum * (1.0 - dT);
            T *= dT;
            if (T < 0.02) break;
        }
        t += dt;
    }
    float aer = 1.0 - exp(-max(t0 - 1200.0, 0.0) * 0.0001);
    Lsum = mix(Lsum, horizonColor(rd) * (1.0 - T), aer);
    return vec4(Lsum, T);
}

// --- mid/high thin layers, evaluated as slabs (one lookup each) ---
// kind 0: altocumulus (2300, small cells), 1: altostratus (3000, grey veil), 2: cirrus (6000, wispy ice streaks)
float slabDensity(int kind, vec2 xz) {
    vec2 w = cloudWind();
    if (kind == 0) {
        vec2 q = (xz + w * 1.3) * 0.0035;
        q += vec2(vnoise(q * 0.6), vnoise(q * 0.6 + 5.0)) * 1.4;  // warp the cells into irregular rows
        float cells = 1.0 - worley2(q);
        float sz = vnoise(q * 0.35) * 0.3;
        float patchy = smoothstep(0.5, 0.8, vnoise(xz * 0.00022 + 3.0) * 0.7 + vnoise(xz * 0.0007) * 0.3);
        float puff = smoothstep(0.6 - sz, 0.92 - sz, cells) * (0.45 + 0.55 * vnoise(q * 2.3));
        return puff * patchy * layerCover(4.0, 0.25, 0.4);
    } else if (kind == 1) {
        vec2 q = (xz + w * 1.8) * 0.00012;
        float v = vnoise(q) * 0.55 + vnoise(q * 2.3) * 0.3 + vnoise(q * 9.0) * 0.15;
        return smoothstep(0.42, 0.8, v) * layerCover(1.3, 0.2, 0.35);
    }
    // cirrus: streaks stretched along the high-altitude wind
    vec2 dir = normalize(vec2(0.8, 0.35));
    vec2 r = vec2(dot(xz, dir), dot(xz, vec2(-dir.y, dir.x))) + vec2(u.atmo.w * 25.0, 0.0);
    vec2 q = r * vec2(0.00011, 0.0011);
    q += vec2(vnoise(q * 0.4) * 2.0, 0.0);
    float v = galaxyDust(q);
    float hooks = vnoise(r * vec2(0.0004, 0.0004));
    return smoothstep(0.52, 0.8, v) * smoothstep(0.3, 0.6, hooks) * layerCover(5.2, 0.4, 0.35);
}

vec3 renderSlab(vec3 col, int kind, vec3 ro, vec3 rd, vec3 L, vec3 lightCol, vec3 skyAmb) {
    float alt = kind == 0 ? 2300.0 : (kind == 1 ? 3000.0 : 6000.0);
    float th = kind == 0 ? 140.0 : (kind == 1 ? 350.0 : 250.0);
    float t = shellHit(ro, rd, PLANET + alt).y;
    if (t <= 0.0 || rd.y < -0.02) return col;
    vec3 p = ro + rd * t;
    float d = slabDensity(kind, p.xz);
    if (d <= 0.001) return col;
    float path = max(shellHit(ro, rd, PLANET + alt + th).y - t, th);
    path = min(path, th * 12.0);
    float sigma = kind == 0 ? 0.0035 : (kind == 1 ? 0.0012 : 0.0016);
    float T = exp(-d * sigma * path);
    // Self-shadowing toward the light, and a phase function per cloud type.
    float dl = slabDensity(kind, p.xz + L.xz * (th / max(L.y, 0.12)));
    float beer = exp(-dl * sigma * th * 1.5);
    float mu = dot(rd, L);
    float g = kind == 2 ? 0.75 : 0.6;
    float ph = mix(phaseHG(mu, g), phaseHG(mu, -0.2), 0.3) * 4.0 * PI_;
    vec3 lum = lightCol * beer * ph * (kind == 1 ? 0.7 : 1.0) + skyAmb * (kind == 2 ? 1.3 : 1.0);
    // Fade into the horizon haze far away.
    float aer = 1.0 - exp(-max(t - 3000.0, 0.0) * 0.00005);
    lum = mix(lum, horizonColor(rd), aer);
    float a = (1.0 - T) * (1.0 - aer * 0.7);
    return col * (1.0 - a) + lum * a;
}

// ---------------- night sky ----------------
mat3 rotAxis(vec3 a, float ang) {
    float s = sin(ang), c = cos(ang), oc = 1.0 - c;
    return mat3(oc * a.x * a.x + c, oc * a.x * a.y + a.z * s, oc * a.z * a.x - a.y * s,
                oc * a.x * a.y - a.z * s, oc * a.y * a.y + c, oc * a.y * a.z + a.x * s,
                oc * a.z * a.x + a.y * s, oc * a.y * a.z - a.x * s, oc * a.z * a.z + c);
}

vec3 starLayer(vec3 d, float scale, float threshold, float bright) {
    vec3 p = d * scale;
    vec3 cell = floor(p);
    vec3 h = hash33(cell);
    if (h.x < threshold) return vec3(0.0);
    vec3 centre = cell + 0.25 + h * 0.5;
    float dist = length(p - centre);
    float core = exp(-dist * dist * 60.0);
    float temp = hash13(cell + 7.7);
    vec3 col = temp < 0.25 ? vec3(1.0, 0.72, 0.5) : temp < 0.55 ? vec3(1.0, 0.95, 0.88) : temp < 0.85 ? vec3(0.82, 0.9, 1.0) : vec3(0.65, 0.78, 1.0);
    float tw = 0.75 + 0.25 * sin(u.params.x * (2.0 + h.y * 4.0) + h.z * 60.0);
    float mag = pow((h.x - threshold) / (1.0 - threshold), 2.5);
    return col * core * mag * bright * tw;
}

float galaxyDust(vec2 uv) {
    float s = 0.0, a = 0.5;
    for (int i = 0; i < 6; i++) { s += a * vnoise(uv); uv = uv * 2.07 + vec2(3.1, 1.7); a *= 0.5; }
    return s;
}

vec3 nightSky(vec3 d) {
    // Celestial sphere turns with the time of day around a tilted pole.
    vec3 pole = normalize(vec3(0.0, 0.8, -0.6));
    vec3 sd = rotAxis(pole, -u.atmo.x * 2.0 * PI_) * d;
    vec3 col = vec3(0.0);

    // Galaxy band: made of stars and nebulae, not a painted smear.
    vec3 gN = normalize(vec3(0.35, 0.25, 0.9));
    vec3 gC = normalize(cross(gN, vec3(0.0, 1.0, 0.0)));  // galactic centre direction
    vec3 gB = cross(gN, gC);
    float b = dot(sd, gN);
    float ga = atan(dot(sd, gB), dot(sd, gC));
    float band = exp(-b * b / 0.009);
    float bulge = exp(-ga * ga * 4.0) * exp(-b * b / 0.02);
    // Clumpy star clouds along the band, thinned by soft dark lanes.
    float clump = galaxyDust(vec2(ga * 3.0, b * 9.0) + 2.0);
    float lane = smoothstep(0.5, 0.72, galaxyDust(vec2(ga * 2.5 + 7.0, b * 8.0))) * exp(-b * b / 0.0018);
    float dens = clamp((band * (0.35 + 0.9 * clump) + bulge * 0.8) * (1.0 - 0.85 * lane), 0.0, 1.2);
    vec3 arms = vec3(0.6, 0.72, 1.0), core = vec3(1.0, 0.8, 0.55);
    vec3 gcol = mix(arms, core, clamp(bulge * 1.8, 0.0, 1.0));
    col += gcol * dens * 0.09;  // unresolved glow underneath the stars
    // Star clouds: fine, smooth mottling of countless faint stars inside the band.
    col += gcol * dens * smoothstep(0.35, 0.85, galaxyDust(vec2(ga * 70.0, b * 95.0))) * 0.09;

    // Stars everywhere, far denser inside the band.
    col += starLayer(sd, 90.0, 0.965 - band * 0.03, 2.2);
    {   // a few very bright stars with soft diffraction spikes
        vec3 p = sd * 28.0, cell = floor(p);
        vec3 h = hash33(cell + 51.0);
        if (h.x > 0.975) {
            vec3 cdir = normalize(cell + 0.25 + h * 0.5);
            vec3 t1 = normalize(cross(cdir, vec3(0.0, 1.0, 0.0))), t2 = cross(cdir, t1);
            vec2 q = vec2(dot(sd, t1), dot(sd, t2)) * 900.0;
            float spikes = exp(-abs(q.x) * 0.5) * exp(-q.y * q.y * 2.0) + exp(-abs(q.y) * 0.5) * exp(-q.x * q.x * 2.0);
            float core2 = exp(-dot(q, q) * 0.5) * 6.0 + exp(-length(q) * 0.6) * 0.6;
            vec3 sc = h.y < 0.5 ? vec3(0.75, 0.85, 1.0) : vec3(1.0, 0.85, 0.65);
            col += sc * (core2 + spikes * 0.15) * (0.8 + 0.2 * sin(u.params.x * 3.0 + h.z * 40.0));
        }
    }
    col += starLayer(sd, 220.0, 0.93 - dens * 0.25, 1.0);
    col += starLayer(sd, 480.0, 0.86 - dens * 0.45, 0.6 + dens * 0.4) * mix(vec3(1.0), gcol, dens * 0.5);
    col += starLayer(sd, 900.0, 0.88 - dens * 0.65, 0.42 + dens * 0.4) * mix(vec3(1.0), gcol, dens * 0.6);
    col += starLayer(sd, 1300.0, 0.96 - dens * 0.75, 0.3 + dens * 0.35) * mix(vec3(1.0), gcol, dens * 0.7);

    // Emission nebulae scattered along the band: H-alpha pink, OIII teal, orange and violet.
    vec3 nebCols[4] = vec3[4](vec3(1.0, 0.25, 0.4), vec3(0.15, 0.85, 0.8), vec3(1.0, 0.5, 0.2), vec3(0.6, 0.35, 1.0));
    for (int i = 0; i < 24; i++) {
        vec3 h = hash33(vec3(float(i) * 7.3, 2.1, 9.4));
        float a2 = (h.x * 2.0 - 1.0) * PI_;
        vec3 nd = normalize(gC * cos(a2) + gB * sin(a2) + gN * (h.y - 0.5) * 0.18);
        float k = dot(sd, nd);
        float size = 0.025 + h.z * 0.035;
        if (k < cos(size * 3.0)) continue;
        vec3 t1 = normalize(cross(nd, gN)), t2 = cross(nd, t1);
        vec2 q = vec2(dot(sd, t1), dot(sd, t2)) / size;
        q.y *= 0.6;  // stretched along the band
        vec2 w = q + vec2(galaxyDust(q * 1.6 + float(i) * 5.0), galaxyDust(q * 1.6 + 11.0)) * 1.3 - 0.65;
        float fil = 1.0 - abs(galaxyDust(w * 2.5 + float(i)) * 2.0 - 1.0);
        float env = exp(-dot(q, q) * 1.1);
        float m = env * (smoothstep(0.35, 0.95, fil) * 0.55 + smoothstep(0.3, 0.8, galaxyDust(w * 1.2 + 3.0)) * 0.6);
        vec3 c1 = nebCols[int(h.z * 3.99)], c2 = nebCols[(int(h.z * 3.99) + 1) % 4];
        col += (c1 * m + c2 * env * env * smoothstep(0.6, 0.95, fil) * 0.4) * 0.12;
    }

    // Distant galaxies: small tilted ellipses with bright cores.
    for (int i = 0; i < 5; i++) {
        vec3 gd = normalize(hash33(vec3(float(i) * 13.1, 4.2, 7.7)) * 2.0 - 1.0);
        if (dot(sd, gd) < 0.995) continue;
        vec3 t1 = normalize(cross(gd, vec3(0.3, 1.0, 0.1))), t2 = cross(gd, t1);
        vec2 q = vec2(dot(sd, t1), dot(sd, t2)) * 160.0;
        float ang = float(i) * 1.3;
        q = mat2(cos(ang), -sin(ang), sin(ang), cos(ang)) * q;
        q.y *= 2.6;
        float r = length(q);
        float spiral = 0.6 + 0.4 * sin(atan(q.y, q.x) * 2.0 - r * 2.5);
        col += vec3(0.9, 0.85, 1.0) * (exp(-r * r * 0.5) * 0.6 + exp(-r * 0.9) * 0.12 * spiral);
    }

    // Asteroid belt: faint drifting specks along a band.
    vec3 aN = normalize(vec3(-0.25, 0.95, 0.15));
    float ab = dot(sd, aN);
    if (abs(ab) < 0.04) {
        vec3 aT = normalize(cross(aN, vec3(1.0, 0.0, 0.0))), aB = cross(aN, aT);
        float ang = atan(dot(sd, aB), dot(sd, aT));
        float x = ang * 260.0 + u.params.x * 0.15;
        float cell = floor(x), fx = fract(x);
        vec3 h = hash33(vec3(cell, 3.0, 9.0));
        float yOff = (h.y - 0.5) * 0.06;
        float dy = (ab - yOff) * 900.0, dx = (fx - h.z) * 5.0;
        col += vec3(0.85, 0.75, 0.6) * step(0.55, h.x) * exp(-(dx * dx + dy * dy)) * 0.6 * (1.0 - abs(ab) / 0.04);
    }

    // Shooting stars (in sky space, not rotating).
    for (int i = 0; i < 4; i++) {
        float period = 6.0 + float(i) * 3.7;
        float ph = u.params.x / period + float(i) * 0.37;
        float seed = floor(ph);
        float tt = fract(ph);
        vec3 h = hash33(vec3(seed, float(i), 1.0));
        if (h.x < 0.45 || tt > 0.1) continue;
        float s = tt / 0.1;
        vec3 start = normalize(vec3(h.y * 2.0 - 1.0, 0.45 + h.z * 0.5, hash13(vec3(seed, 5.0, float(i))) * 2.0 - 1.0));
        vec3 dir = normalize(cross(start, normalize(vec3(h.z - 0.5, -1.0, h.y - 0.5))));
        vec3 head = normalize(start + dir * s * 0.45);
        vec3 tail = normalize(start + dir * max(s - 0.25, 0.0) * 0.45);
        vec3 ab2 = head - tail;
        float k = clamp(dot(d - tail, ab2) / max(dot(ab2, ab2), 1e-6), 0.0, 1.0);
        float dist = length(d - (tail + ab2 * k));
        col += vec3(0.9, 0.95, 1.0) * exp(-dist * dist * 4e5) * k * sin(PI_ * s) * 3.0;
    }
    return col;
}

vec3 moonDisc(vec3 d, vec3 md) {
    float c = dot(d, md);
    float ang = acos(clamp(c, -1.0, 1.0));
    vec3 halo = vec3(0.6, 0.7, 0.9) * exp(-ang * 55.0) * 0.25;
    if (c < 0.99985) return halo;
    vec3 t1 = normalize(cross(md, vec3(0.0, 1.0, 0.0))), t2 = cross(md, t1);
    vec2 q = vec2(dot(d, t1), dot(d, t2)) / 0.0155;  // unit disc
    float r = length(q);
    float edge = smoothstep(1.0, 0.96, r);
    if (edge <= 0.0) return halo;
    float mare = smoothstep(0.42, 0.62, galaxyDust(q * 2.0 + 3.0));
    float crater = smoothstep(0.7, 0.8, vnoise(q * 11.0)) * 0.3 + smoothstep(0.8, 0.9, vnoise(q * 23.0 + 5.0)) * 0.2;
    float limb = sqrt(max(1.0 - r * r, 0.0));
    return halo + vec3(0.95, 0.96, 1.0) * (0.95 - mare * 0.5 - crater) * (0.6 + 0.4 * limb) * 2.6 * edge;
}

void main() {
    vec4 a = u.ivp * vec4(ndc, 1.0, 1.0);
    vec4 b = u.ivp * vec4(ndc, 0.0, 1.0);
    vec3 d = normalize(a.xyz / a.w - b.xyz / b.w);
    vec3 dd = normalize(vec3(d.x, max(d.y, 0.0) + 0.0005, d.z));
    vec3 S = u.sunDir.xyz, M = u.moon.xyz;
    float night = u.atmo.y;

    vec3 trans;
    vec3 col = atmosphere(dd, S, u.sunDir.w, trans);
    vec3 transM;
    col += atmosphere(dd, M, 0.12, transM) * vec3(0.75, 0.85, 1.1);
    // Airglow: a faint teal-to-navy band hugging the horizon at night.
    col += night * (vec3(0.008, 0.024, 0.022) * exp(-max(d.y, 0.0) * 7.0) + vec3(0.002, 0.003, 0.008) * exp(-max(d.y, 0.0) * 2.0));

    // Sun disc with limb darkening.
    float sd = dot(d, S);
    float sAng = acos(clamp(sd, -1.0, 1.0));
    vec3 sunDisc = vec3(0.0);
    if (sAng < 0.0095) sunDisc = u.sunCol.rgb * 120.0 * (0.4 + 0.6 * pow(max(1.0 - pow(sAng / 0.0095, 2.0), 0.0), 0.4));
    sunDisc += u.sunCol.rgb * (exp(-sAng * 160.0) * 0.8 + exp(-sAng * 22.0) * 0.12);  // tight bloom so the disc stays readable
    sunDisc *= step(0.0, S.y + 0.02);

    // Night sky behind the atmosphere.
    // Stars fade with the actual sky brightness, so they never leak into dusk or day.
    float skyLum = dot(col, vec3(0.2126, 0.7152, 0.0722));
    float nightVis = night * smoothstep(-0.02, 0.15, d.y) * exp(-skyLum * 60.0);
    float tLum = dot(trans, vec3(0.3, 0.5, 0.2));
    vec3 stars = (nightSky(d) * trans + moonDisc(d, M) * tLum) * nightVis;

    // Clouds lit by sun or moon.
    vec3 lightDir = S.y > -0.05 ? S : M;
    vec3 lightCol = u.cloudSun.rgb;
    vec3 skyAmb = u.skyTop.rgb * 2.2 + vec3(0.002, 0.003, 0.005);
    // Ground bounce: neutral, slightly green-warm, so undersides never go muddy brown.
    vec3 groundAmb = u.sunCol.rgb * max(S.y, 0.0) * vec3(0.3, 0.33, 0.28) + u.skyTop.rgb * 0.75 + vec3(0.002, 0.002, 0.003);
    // Composite from the top down: cirrus, altostratus, altocumulus, then the low volumetric deck.
    col += stars + sunDisc;
    col = renderSlab(col, 2, u.cam.xyz, d, lightDir, lightCol * 1.1, skyAmb);
    col = renderSlab(col, 1, u.cam.xyz, d, lightDir, lightCol, skyAmb);
    col = renderSlab(col, 0, u.cam.xyz, d, lightDir, lightCol, skyAmb);
    vec4 cl = renderLowClouds(u.cam.xyz, d, lightDir, lightCol, skyAmb, groundAmb);
    col = col * cl.a + cl.rgb + sunDisc * 0.06 * (1.0 - cl.a);

    // God rays in the low haze under the cloud deck.
    if (S.y > 0.0 && d.y > -0.05) {
        float lit = 0.0;
        float jit = hash12(gl_FragCoord.xy * 1.7 + fract(u.params.x) * 31.0);
        float tEnd = d.y > 0.02 ? min((CLOUD_BOT - u.cam.y) / d.y, 6000.0) : 6000.0;
        for (int i = 0; i < 10; i++) {
            vec3 p = u.cam.xyz + d * tEnd * ((float(i) + jit) / 10.0);
            lit += cloudShadow(p);
        }
        lit /= 10.0;
        float mu = dot(d, S);
        col *= mix(0.82, 1.0, lit);
        col += u.sunCol.rgb * phaseHG(mu, 0.75) * lit * 0.8 * smoothstep(0.35, 0.0, d.y);
    }
    // Below the horizon (over the sea), blend to the horizon tint.
    if (d.y < 0.0) col = mix(col, horizonColor(d), clamp(-d.y * 6.0, 0.0, 1.0));
    o = vec4(tonemapRaw(col), 1.0);
}
