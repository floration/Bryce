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
float cloudDensity(vec3 p, bool cheap) {
    float h = (p.y - CLOUD_BOT) / (CLOUD_TOP - CLOUD_BOT);
    if (h < 0.0 || h > 1.0) return 0.0;
    float cov = cloudCoverage(p.xz);
    if (cov <= 0.0) return 0.0;
    // Cumulus profile: flat-ish base, rounded top that rises where coverage is thick.
    float top = 0.35 + 0.65 * cov;
    float shape = smoothstep(0.0, 0.08, h) * smoothstep(top, top * 0.55, h);
    float d = cov * shape;
    if (d <= 0.0) return 0.0;
    vec3 q = p + vec3(cloudWind().x, 0.0, cloudWind().y) + vec3(0.0, u.atmo.w * 0.6, 0.0);
    float n = vnoise3(q * 0.0045) * 0.6 + vnoise3(q * 0.011) * 0.3;
    if (!cheap) n += vnoise3(q * 0.027) * 0.12;
    d = clamp(d * 1.4 - (n - 0.15) * 0.75 * (1.0 - h * 0.3), 0.0, 1.0);
    return d;
}

vec4 renderClouds(vec3 ro, vec3 rd, vec3 L, vec3 lightCol, vec3 skyAmb, vec3 groundAmb) {
    if (rd.y < 0.015) return vec4(0.0, 0.0, 0.0, 1.0);
    float t0 = max((CLOUD_BOT - ro.y) / rd.y, 0.0), t1 = (CLOUD_TOP - ro.y) / rd.y;
    if (t1 <= 0.0) return vec4(0.0, 0.0, 0.0, 1.0);
    t1 = min(t1, t0 + 9000.0);
    const int STEPS = 40;
    float dt = (t1 - t0) / float(STEPS);
    float t = t0 + dt * hash12(gl_FragCoord.xy + fract(u.params.x * 7.13) * 97.0);
    float T = 1.0;
    vec3 Lsum = vec3(0.0);
    float mu = dot(rd, L);
    float phase = mix(phaseHG(mu, 0.65), phaseHG(mu, -0.2), 0.35) * 4.0 * PI_;  // silver lining forward lobe
    const float sigma = 0.012;
    for (int i = 0; i < STEPS; i++) {
        vec3 p = ro + rd * t;
        float d = cloudDensity(p, false);
        if (d > 0.005) {
            float od = 0.0;
            for (int j = 0; j < 4; j++) od += cloudDensity(p + L * (90.0 * (float(j) + 0.5)), true) * 90.0;
            float beer = exp(-od * sigma);
            float powder = 1.0 - exp(-od * sigma * 2.0);
            float h = (p.y - CLOUD_BOT) / (CLOUD_TOP - CLOUD_BOT);
            // Sky light from above, warm light bounced off the ground onto the underside.
            vec3 amb = mix(groundAmb, skyAmb, clamp(h * 1.3 + 0.15, 0.0, 1.0));
            vec3 lum = lightCol * beer * phase * mix(0.6, 1.0, powder) + amb;
            float dT = exp(-d * sigma * dt);
            Lsum += T * lum * (1.0 - dT);
            T *= dT;
            if (T < 0.02) break;
        }
        t += dt;
    }
    // Distant clouds fade into the atmosphere.
    float fade = exp(-max(t0 - 1500.0, 0.0) * 0.00012);
    return vec4(Lsum * fade, mix(1.0, T, fade));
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

    // Galaxy band: a great circle with a bright core, dust lanes and star clouds.
    vec3 gN = normalize(vec3(0.35, 0.25, 0.9));
    vec3 gC = normalize(cross(gN, vec3(0.0, 1.0, 0.0)));  // galactic centre direction
    float b = dot(sd, gN);
    vec3 gB = cross(gN, gC);
    vec2 guv = vec2(atan(dot(sd, gB), dot(sd, gC)), b);
    float band = exp(-b * b / 0.012);
    float coreW = exp(-pow(guv.x, 2.0) * 7.0) * exp(-b * b / 0.006);
    float clouds = galaxyDust(vec2(guv.x * 4.0, b * 16.0));
    float lanes = smoothstep(0.45, 0.65, galaxyDust(vec2(guv.x * 5.0 + 4.0, b * 22.0)));
    float glow = band * (0.3 + 0.9 * clouds) + coreW * 0.9;
    glow *= 1.0 - lanes * exp(-b * b / 0.004) * 0.85;
    vec3 gcol = mix(vec3(0.55, 0.62, 0.85), vec3(1.0, 0.82, 0.62), clamp(coreW * 1.4, 0.0, 1.0));
    col += gcol * glow * 0.09;

    // Stars: three layers, denser inside the galaxy band.
    float dense = band * 0.04;
    col += starLayer(sd, 90.0, 0.965 - dense, 2.2);
    col += starLayer(sd, 220.0, 0.93 - dense * 2.0, 1.0);
    col += starLayer(sd, 520.0, 0.84 - dense * 3.0, 0.55);
    col += starLayer(sd, 1100.0, 0.8 - dense * 4.0, 0.3);  // faint dust of distant stars

    // Nebulae: soft glowing gas clouds in a few directions.
    vec3 nebDir[3] = vec3[3](normalize(vec3(0.6, 0.55, 0.2)), normalize(vec3(-0.5, 0.35, 0.75)), normalize(vec3(0.1, 0.9, -0.4)));
    vec3 nebCol[3] = vec3[3](vec3(1.0, 0.3, 0.55), vec3(0.2, 0.85, 0.8), vec3(0.95, 0.55, 0.25));
    for (int i = 0; i < 3; i++) {
        float k = dot(sd, nebDir[i]);
        if (k < 0.9) continue;
        vec3 t1 = normalize(cross(nebDir[i], vec3(0.0, 1.0, 0.0) + 0.01)), t2 = cross(nebDir[i], t1);
        vec2 q = vec2(dot(sd, t1), dot(sd, t2)) * 9.0;
        float warp = galaxyDust(q * 1.5 + float(i) * 11.0);
        float m = exp(-dot(q, q) * 1.2) * smoothstep(0.3, 0.8, warp + 0.25);
        col += nebCol[i] * m * 0.35 + nebCol[(i + 1) % 3] * m * m * 0.12;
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
    if (c < 0.99985) return vec3(0.0);
    vec3 t1 = normalize(cross(md, vec3(0.0, 1.0, 0.0))), t2 = cross(md, t1);
    vec2 q = vec2(dot(d, t1), dot(d, t2)) / 0.0155;  // unit disc
    float r = length(q);
    if (r > 1.0) return vec3(0.0);
    float mare = smoothstep(0.45, 0.7, galaxyDust(q * 2.2 + 3.0));
    float crater = smoothstep(0.75, 0.85, vnoise(q * 9.0)) * 0.25;
    float limb = sqrt(1.0 - r * r);
    return vec3(0.95, 0.97, 1.0) * (0.85 - mare * 0.35 - crater) * (0.55 + 0.45 * limb) * 2.2;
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
    col += atmosphere(dd, M, 0.35, transM) * vec3(0.75, 0.85, 1.1);
    col += vec3(0.0015, 0.002, 0.004);  // airglow

    // Sun disc with limb darkening.
    float sd = dot(d, S);
    if (sd > 0.99996) col += u.sunCol.rgb * 40.0 * (0.6 + 0.4 * smoothstep(0.99996, 0.99999, sd));

    // Night sky behind the atmosphere.
    float nightVis = night * smoothstep(-0.02, 0.15, d.y);
    float tLum = dot(trans, vec3(0.3, 0.5, 0.2));
    vec3 stars = (nightSky(d) * trans + moonDisc(d, M) * tLum) * nightVis;

    // Clouds lit by sun or moon.
    vec3 lightDir = S.y > -0.05 ? S : M;
    vec3 lightCol = S.y > -0.05 ? u.sunCol.rgb * 3.0 : vec3(0.08, 0.1, 0.15);
    vec3 skyAmb = u.skyTop.rgb * 1.6 + vec3(0.003, 0.004, 0.006);
    vec3 groundAmb = u.sunCol.rgb * max(S.y, 0.0) * vec3(0.32, 0.26, 0.18) + vec3(0.004, 0.004, 0.005);
    vec4 cl = renderClouds(u.cam.xyz, d, lightDir, lightCol, skyAmb, groundAmb);
    col = col * cl.a + stars * cl.a + cl.rgb;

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
        col += u.sunCol.rgb * phaseHG(mu, 0.75) * lit * 1.2 * smoothstep(0.35, 0.0, d.y);
    }
    // Below the horizon (over the sea), blend to the horizon tint.
    if (d.y < 0.0) col = mix(col, horizonColor(d) * 0.6, clamp(-d.y * 6.0, 0.0, 1.0));
    o = vec4(tonemap(col), 1.0);
}
